// SPDX-License-Identifier: MIT
#include "surface_programs.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace cy::sample::editor_window {
namespace {

using rendering::pipeline::FramePipelineKind;

/// Slang compacts entry-point MSL buffers even when their Vulkan sets are fixed. The Metal RHI
/// binds argument buffers at set indices 0-3, followed by draw push constants at index 4.
Status remap_scene_metal_buffer(std::string& source, std::string_view from,
                                std::string_view to) noexcept {
    const usize position = source.find(from);
    if (position == std::string::npos ||
        source.find(from, position + from.size()) != std::string::npos) {
        return fail(ErrorCode::InvalidArgument, "scene material MSL buffer layout changed");
    }
    source.replace(position, from.size(), to.data(), to.size());
    return ok();
}

Status unwrap_scene_metal_textures(std::string& source) noexcept {
    constexpr std::string_view prefix = "(&kernelContext_";
    constexpr std::string_view suffix = "->cyFrameGlobals_0->textures_0)->data_0[";
    usize cursor = 0;
    u32 replaced = 0;
    usize end = source.find(suffix, cursor);
    while (end != std::string::npos) {
        const usize begin = source.rfind(prefix, end);
        if (begin == std::string::npos) {
            return fail(ErrorCode::InvalidArgument, "scene material MSL texture access changed");
        }
        const std::string context = source.substr(begin + 2, end - begin - 2);
        if (context.find_first_not_of("kernelContext_0123456789") != std::string::npos ||
            context.substr(0, sizeof("kernelContext_") - 1) != "kernelContext_") {
            return fail(ErrorCode::InvalidArgument, "scene material MSL texture access changed");
        }
        const std::string direct = context + "->cyFrameGlobals_0->textures_0[";
        source.replace(begin, end + suffix.size() - begin, direct);
        cursor = begin + direct.size();
        ++replaced;
        end = source.find(suffix, cursor);
    }
    return replaced != 0
               ? ok()
               : fail(ErrorCode::InvalidArgument, "scene material MSL texture access missing");
}

Status fix_scene_metal_global_table(std::string& source) noexcept {
    const auto replace = [&](std::string_view from, std::string_view to) -> Status {
        return remap_scene_metal_buffer(source, from, to);
    };
    if (Status status =
            replace("_Array_default_Texture2D128_0 textures_0;",
                    "array<texture2d<float, access::sample>, 128> textures_0 [[id(1)]];");
        !status) {
        return status;
    }
    if (Status status = replace("CyGlobalsData_0 constant* globals_0;",
                                "CyGlobalsData_0 constant* globals_0 [[id(0)]];");
        !status) {
        return status;
    }
    if (Status status = replace("sampler sampler_0;", "sampler sampler_0 [[id(129)]];"); !status) {
        return status;
    }
    if (Status status = unwrap_scene_metal_textures(source); !status) {
        return status;
    }
    if (Status status =
            replace("CyFrameGlobalSet_default_0 constant* cyFrameGlobals_1 [[buffer(0)]]",
                    "CyFrameGlobalSet_default_0 constant& cyFrameGlobals_1 [[buffer(0)]]");
        !status) {
        return status;
    }
    return replace("cyFrameGlobals_0 = cyFrameGlobals_1;", "cyFrameGlobals_0 = &cyFrameGlobals_1;");
}

}  // namespace

Status bind_scene_metal(std::string& source, rhi::ShaderStage stage) noexcept {
    struct Edit {
        const char* from;
        const char* to;
    };
    constexpr Edit kEveryStage[] = {
        {"float3 positionRelativeToCamera_0;", "packed_float3 positionRelativeToCamera_0;"},
        {"float3 direction_0;", "packed_float3 direction_0;"},
        {"float3 color_0;", "packed_float3 color_0;"},
        {"uint3 dimensions_0;", "packed_uint3 dimensions_0;"},
        {"cyMaterialDraw_1 [[buffer(0)]]", "cyMaterialDraw_1 [[buffer(3)]]"},
        {"cyFrameGlobals_1 [[buffer(2)]]", "cyFrameGlobals_1 [[buffer(0)]]"},
    };
    for (const Edit& edit : kEveryStage) {
        if (Status status = remap_scene_metal_buffer(source, edit.from, edit.to); !status) {
            return status;
        }
    }
    if (stage == rhi::ShaderStage::Vertex) {
        return remap_scene_metal_buffer(source, "cyDraw_1 [[buffer(3)]]", "cyDraw_1 [[buffer(4)]]");
    }
    return fix_scene_metal_global_table(source);
}

SurfacePrograms::SurfacePrograms(Allocator& allocator, rhi::Device& device,
                                 const rendering::pipeline::FramePipelines& pipelines) noexcept
    : allocator_(&allocator), device_(&device), pipelines_(&pipelines) {}

SurfacePrograms::~SurfacePrograms() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        queue_.clear();
    }
    wake_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
    for (const auto& program : programs_) {
        release(*program);
    }
}

shader::Target SurfacePrograms::target() const noexcept {
    return device_->capabilities().native_shader_format() == rhi::ShaderFormat::Msl
               ? shader::Target::Msl
               : shader::Target::SpirV;
}

std::shared_ptr<const SurfacePrograms::Program> SurfacePrograms::find(
    std::string_view source) noexcept {
    for (const auto& program : programs_) {
        if (program->source == source) {
            program->used = true;
            return program;
        }
    }
    auto program = std::make_shared<Program>(*allocator_);
    program->source = source;
    programs_.push_back(program);
    ++compiles_;
    if (!background_) {
        adopt(*program, compile_scene_program({program->source, project_, target()}, *allocator_));
        return program;
    }
    ++outstanding_;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(program);
    }
    if (!thread_.joinable()) {
        thread_ = std::thread([this] { work(); });
    }
    wake_.notify_one();
    return program;
}

void SurfacePrograms::work() noexcept {
    const shader::Target compiled_for = target();
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
        if (stopping_) {
            return;
        }
        std::shared_ptr<Program> program = std::move(queue_.front());
        queue_.pop_front();
        lock.unlock();
        auto compiled =
            compile_scene_program({program->source, project_, compiled_for}, *allocator_);
        lock.lock();
        finished_.push_back(Finished{std::move(program), std::move(compiled)});
        finished_one_.notify_all();
    }
}

void SurfacePrograms::collect() noexcept {
    if (outstanding_ == 0) {
        return;
    }
    std::vector<Finished> finished;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        finished.swap(finished_);
    }
    for (Finished& entry : finished) {
        adopt(*entry.program, std::move(entry.compiled));
        --outstanding_;
    }
}

void SurfacePrograms::finish() noexcept {
    while (outstanding_ != 0) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            finished_one_.wait(lock, [this] { return !finished_.empty(); });
        }
        collect();
    }
}

void SurfacePrograms::release_unused() noexcept {
    std::erase_if(programs_, [this](const std::shared_ptr<Program>& program) {
        const bool kept = std::exchange(program->used, false) || program.use_count() > 1 ||
                          program->state == State::Compiling;
        if (!kept) {
            release(*program);
        }
        return !kept;
    });
}

void SurfacePrograms::adopt(Program& program, Expected<SceneProgram, Error> compiled) noexcept {
    Status ready = ok();
    if (compiled) {
        program.compiled = std::move(*compiled);
        ready = create(program);
    } else {
        ready = make_unexpected(compiled.error());
    }
    if (!ready) {
        release(program);
        program.error = ready.error();
    }
    program.state = ready ? State::Ready : State::Failed;
}

Status SurfacePrograms::create_shader(const char* name, const char* entry, rhi::ShaderStage stage,
                                      const shader::TargetArtefact& artefact,
                                      rhi::ShaderModuleHandle& out) noexcept {
    rhi::ShaderModuleDescription description;
    description.name = name;
    description.stage = stage;
    std::string metal;
    std::vector<u32> words;
    if (target() == shader::Target::Msl) {
        metal.assign(reinterpret_cast<const char*>(artefact.bytes().data()),
                     artefact.bytes().size());
        if (Status bound = bind_scene_metal(metal, stage); !bound) {
            return bound;
        }
        description.entry_point = entry;
        description.native = {reinterpret_cast<const u8*>(metal.data()), metal.size()};
        description.native_format = rhi::ShaderFormat::Msl;
    } else {
        if (artefact.bytes().size() % sizeof(u32) != 0) {
            return fail(ErrorCode::InvalidArgument, "the graph's SPIR-V has an incomplete word");
        }
        words.resize(artefact.bytes().size() / sizeof(u32));
        std::memcpy(words.data(), artefact.bytes().data(), artefact.bytes().size());
        description.entry_point = "main";
        description.spirv = words;
    }
    auto created = device_->create_shader_module(description);
    if (!created) {
        return make_unexpected(created.error());
    }
    out = *created;
    return ok();
}

Status SurfacePrograms::create(Program& program) noexcept {
    const SceneMaterialArtefacts& stages = program.compiled.stages;
    if (Status status =
            create_shader("scene material surface", "cySceneMaterialFragment",
                          rhi::ShaderStage::Fragment, stages.fragment, program.fragment_shader);
        !status) {
        return status;
    }
    struct Pass {
        const char* name;
        const char* entry;
        FramePipelineKind kind;
        const shader::TargetArtefact& artefact;
        rhi::ShaderModuleHandle& shader;
        rhi::GraphicsPipelineHandle& pipeline;
    };
    const Pass passes[] = {
        {"scene material visible", "cySceneMaterialVertex", FramePipelineKind::Opaque,
         stages.visible, program.visible_shader, program.visible_pipeline},
        {"scene material depth", "cySceneMaterialDepthVertex", FramePipelineKind::Depth,
         stages.depth, program.depth_shader, program.depth_pipeline},
        {"scene material shadow", "cySceneMaterialShadowVertex", FramePipelineKind::Shadow,
         stages.shadow, program.shadow_shader, program.shadow_pipeline},
    };
    for (const Pass& pass : passes) {
        const bool visible = pass.kind == FramePipelineKind::Opaque;
        if (stages.standard_vertex && !visible) {
            continue;
        }
        if (!stages.standard_vertex) {
            if (Status status = create_shader(pass.name, pass.entry, rhi::ShaderStage::Vertex,
                                              pass.artefact, pass.shader);
                !status) {
                return status;
            }
        }
        auto pipeline = pipelines_->create_vertex_variant(
            pass.kind, stages.standard_vertex ? pipelines_->forward_vertex() : pass.shader, layout_,
            visible ? program.fragment_shader : rhi::ShaderModuleHandle{});
        if (!pipeline) {
            return make_unexpected(pipeline.error());
        }
        pass.pipeline = *pipeline;
    }
    return ok();
}

void SurfacePrograms::release(Program& program) noexcept {
    for (rhi::GraphicsPipelineHandle* pipeline :
         {&program.depth_pipeline, &program.visible_pipeline, &program.shadow_pipeline}) {
        if (!pipeline->is_null()) {
            device_->destroy_graphics_pipeline(*pipeline);
            *pipeline = {};
        }
    }
    for (rhi::ShaderModuleHandle* shader : {&program.depth_shader, &program.visible_shader,
                                            &program.shadow_shader, &program.fragment_shader}) {
        if (!shader->is_null()) {
            device_->destroy_shader_module(*shader);
            *shader = {};
        }
    }
}

}  // namespace cy::sample::editor_window
