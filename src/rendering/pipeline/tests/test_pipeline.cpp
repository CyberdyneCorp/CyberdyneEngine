// THE LAYER, WITH NO GPU AT ALL. M8.c tasks 1b.1 and 1b.2.
//
// What this suite asks is what was DECIDED rather than what was drawn: how many stages the sinks
// carry a callback for, how many of them ran, how many draws each recorded, and how many bytes the
// Prepare transfer moved. Every one of those is answerable on a machine with no device, which is
// most continuous-integration machines — and design.md §1's argument for the null backend is that a
// rendering milestone whose only gate is a photograph is not gated on the machines that build it.
//
// THE CONTROL IS THE FIRST CASE AND IT IS THE POINT. `RecordMode::None` is the identical frame with
// an empty `FrameSinks`, which is what every caller in the tree supplied before this milestone.
// If the layer's callbacks were removed, the two would agree — so the assertion that they DISAGREE
// is what this milestone's task 1b.2 is.
//
// It is `integration` and not `unit`, deliberately: every case builds a spatial index, a material
// table, a device and a render graph, and the taxonomy names all of those as what does not belong
// in `unit`.

#include "../shaders/frame_spirv.h"
#include "frame_scene.h"

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <iterator>

using namespace cy;
using namespace cy::pipeline_test;

namespace {

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

/// A null device per case. The null backend records nothing to a driver but runs the whole
/// derivation — compile, realise, schedule, record — so a record callback that was never attached
/// shows here exactly as it would on a GPU.
class NullFixture {
public:
    NullFixture() noexcept : allocator_(system_allocator(MemoryDomain::Gpu)) {
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "cy_test_render_pipeline";
        device_ = rhi::create_device(allocator_, "null", description, selection_);
    }

    ~NullFixture() {
        if (device_.has_value()) {
            (void)device_.value()->wait_idle();
            rhi::destroy_device(allocator_, device_.value());
        }
    }

    NullFixture(const NullFixture&) = delete;
    NullFixture& operator=(const NullFixture&) = delete;

    [[nodiscard]] bool ok() const noexcept { return device_.has_value(); }
    [[nodiscard]] rhi::Device& device() const noexcept { return *device_.value(); }

private:
    Allocator& allocator_;
    rhi::BackendSelection selection_{};
    Expected<rhi::Device*, Error> device_ = fail(ErrorCode::Unavailable, "not created");
};

[[nodiscard]] u32 attached_callbacks(const rendering::assembly::FrameSinks& sinks) noexcept {
    u32 count = 0;
    for (const rendering::FramePassCallback& callback : sinks.passes) {
        count += callback.record != nullptr ? 1U : 0U;
    }
    return count;
}

struct PipelineProbe {
    const FramePipelines* pipelines = nullptr;
    u32 opaque_draws = 0;
    u32 last_material = 0;
};

bool choose_opaque_variant(FramePipelineKind kind, const render::DrawItem&,
                           const rendering::GpuDrawInstance& instance, void* user,
                           DrawPipelineSelection& out) noexcept {
    if (kind != FramePipelineKind::Opaque) {
        return false;
    }
    auto& probe = *static_cast<PipelineProbe*>(user);
    ++probe.opaque_draws;
    probe.last_material = instance.material;
    out.pipeline = probe.pipelines->pipeline(FramePipelineKind::Transparent);
    out.layout = probe.pipelines->layout();
    return true;
}

u32 bindings_of(Span<const rhi::null::RecordedCommand> commands,
                rhi::GraphicsPipelineHandle pipeline) noexcept {
    u32 count = 0;
    for (const auto& command : commands) {
        count += command.kind == rhi::null::CommandKind::BindGraphicsPipeline &&
                         command.handle_bits == pipeline.bits()
                     ? 1U
                     : 0U;
    }
    return count;
}

/// How many graphics pipelines are bound by one of their two programs.
u32 bindings_of_program(Span<const rhi::null::RecordedCommand> commands, u32 program) noexcept {
    u32 count = 0;
    for (const auto& command : commands) {
        count +=
            command.kind == rhi::null::CommandKind::BindGraphicsPipeline && command.a == program
                ? 1U
                : 0U;
    }
    return count;
}

/// A light with a size in the frame's block, of the kind `user` says.
Status give_a_light_a_size(FrameUpload& upload, void* user) noexcept {
    switch (*static_cast<const u32*>(user)) {
        case 1:
            upload.view.sun_cascade_blend[2] = 0.05F;
            break;
        case 2:
            upload.view.spot_shadow_sizes[7] = 0.1F;
            break;
        case 3:
            upload.view.lamp_shadow_control[1] = 1U;
            break;
        default:
            break;
    }
    return ok();
}

bool choose_depth_with_uv(FramePipelineKind kind, const render::DrawItem&,
                          const rendering::GpuDrawInstance&, void* user,
                          DrawPipelineSelection& out) noexcept {
    if (kind != FramePipelineKind::Depth) {
        return false;
    }
    const auto& probe = *static_cast<const PipelineProbe*>(user);
    out.pipeline = probe.pipelines->pipeline(FramePipelineKind::Depth);
    out.layout = probe.pipelines->layout();
    out.vertex_streams = 3;
    return true;
}

u32 three_stream_bindings(Span<const rhi::null::RecordedCommand> commands) noexcept {
    u32 count = 0;
    for (const auto& command : commands) {
        count +=
            command.kind == rhi::null::CommandKind::BindVertexBuffers && command.b == 3U ? 1U : 0U;
    }
    return count;
}

}  // namespace

CY_TEST_CASE("compiled material vertex shaders can use every scene geometry pass") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());
    const FramePipelines& frame = scene.pipelines();

    rhi::ShaderModuleDescription description;
    description.name = "material vertex variant";
    description.stage = rhi::ShaderStage::Vertex;
    description.entry_point = "main";
    description.spirv = Span<const u32>(kFrameForwardVertexSpirv);
    auto vertex = fixture.device().create_shader_module(description);
    CY_REQUIRE(vertex.has_value());
    const u32 standard_count = frame.created();
    for (FramePipelineKind kind : {FramePipelineKind::Depth, FramePipelineKind::Opaque,
                                   FramePipelineKind::Transparent, FramePipelineKind::Shadow}) {
        auto variant = frame.create_vertex_variant(kind, *vertex, frame.layout());
        CY_REQUIRE(variant.has_value());
        CY_CHECK_FALSE(variant->is_null());
        CY_CHECK_NE(variant->bits(), frame.pipeline(kind).bits());
        fixture.device().destroy_graphics_pipeline(*variant);
    }
    CY_CHECK_EQ(frame.created(), standard_count);
    CY_CHECK_FALSE(
        frame.create_vertex_variant(FramePipelineKind::Resolve, *vertex, frame.layout()));

    description.name = "material fragment variant";
    description.stage = rhi::ShaderStage::Fragment;
    description.spirv = Span<const u32>(kFrameForwardFragmentSpirv);
    auto fragment = fixture.device().create_shader_module(description);
    CY_REQUIRE(fragment.has_value());
    for (FramePipelineKind kind : {FramePipelineKind::Opaque, FramePipelineKind::Transparent}) {
        auto variant = frame.create_vertex_variant(kind, *vertex, frame.layout(), *fragment);
        CY_REQUIRE(variant.has_value());
        fixture.device().destroy_graphics_pipeline(*variant);
    }
    CY_CHECK_FALSE(
        frame.create_vertex_variant(FramePipelineKind::Depth, *vertex, frame.layout(), *fragment));
    CY_CHECK_FALSE(
        frame.create_vertex_variant(FramePipelineKind::Shadow, *vertex, frame.layout(), *fragment));
    // A surface variant is the one that may: it says what the pass keeps, and which sides it has.
    for (FramePipelineKind kind :
         {FramePipelineKind::Depth, FramePipelineKind::Opaque, FramePipelineKind::Shadow}) {
        auto variant = frame.create_surface_variant(kind, *vertex, frame.layout(), *fragment,
                                                    rhi::CullMode::None);
        CY_REQUIRE(variant.has_value());
        fixture.device().destroy_graphics_pipeline(*variant);
        CY_CHECK_FALSE(
            frame.create_surface_variant(kind, *vertex, frame.layout(), {}, rhi::CullMode::None));
    }
    CY_CHECK_FALSE(frame.create_surface_variant(FramePipelineKind::Transparent, *vertex,
                                                frame.layout(), *fragment, rhi::CullMode::None));
    fixture.device().destroy_shader_module(*fragment);
    fixture.device().destroy_shader_module(*vertex);
}

CY_TEST_CASE("the layer's sinks carry a record callback and an empty FrameSinks does not") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());

    // The state of the tree before M8.c: `FrameSinks{}` is what `samples/08-vertical-slice`,
    // `src/rendering/assembly/tests/` and everything else handed the assembly.
    CY_CHECK_EQ(attached_callbacks(rendering::assembly::FrameSinks{}), 0U);

    rendering::assembly::AssemblyReport report;
    CY_REQUIRE(scene.render(RecordMode::None, report).has_value());
    // Six stages: Prepare, DepthPrepass, Opaque, Transparent, Temporal, PostProcess.
    auto& recorder = scene.recorder();
    CY_CHECK_EQ(attached_callbacks(recorder.sinks()), 6U);
}

CY_TEST_CASE("a prepared material pipeline can be selected for each opaque draw") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());
    auto& recorder = scene.recorder();
    const auto variant = scene.pipelines().pipeline(FramePipelineKind::Transparent);
    CY_REQUIRE_FALSE(variant.is_null());

    rendering::assembly::AssemblyReport report;
    rhi::null::clear_command_log(fixture.device());
    CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
    const u32 standard_bindings = bindings_of(rhi::null::command_log(fixture.device()), variant);

    PipelineProbe probe{&scene.pipelines()};
    recorder.set_draw_pipeline(&choose_opaque_variant, &probe);
    rhi::null::clear_command_log(fixture.device());
    CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
    CY_CHECK_EQ(probe.opaque_draws, scene.recorded().opaque_draws);
    CY_CHECK_GT(probe.opaque_draws, 0U);
    CY_CHECK_LT(probe.last_material, scene.assembly().materials().capacity());
    CY_CHECK_GT(bindings_of(rhi::null::command_log(fixture.device()), variant), standard_bindings);
}

CY_TEST_CASE(
    "a frame without a light that has a size draws with the programs that are without it") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());
    u32 kind = 0;
    FrameSceneHooks hooks;
    hooks.user = &kind;
    hooks.before_upload = &give_a_light_a_size;
    scene.set_hooks(hooks);

    rendering::assembly::AssemblyReport report;
    u32 unsized_binds = 0;
    for (kind = 0; kind < 4U; ++kind) {
        rhi::null::clear_command_log(fixture.device());
        CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
        const auto log = rhi::null::command_log(fixture.device());
        CY_CHECK_EQ(scene.bindings().sized_lights(), kind != 0U);
        unsized_binds = kind == 0U ? bindings_of_program(log, 1) : unsized_binds;
        CY_CHECK_EQ(bindings_of_program(log, 1), kind == 0U ? unsized_binds : 0U);
    }
    CY_CHECK_GT(unsized_binds, 0U);
}

/// The frame's own opaque pipeline, as one whose vertex stage reads the instance index.
bool choose_instanced(FramePipelineKind kind, const render::DrawItem&,
                      const rendering::GpuDrawInstance&, void* user,
                      DrawPipelineSelection& out) noexcept {
    if (kind != FramePipelineKind::Opaque) {
        return false;
    }
    auto& probe = *static_cast<PipelineProbe*>(user);
    ++probe.opaque_draws;
    out.pipeline = probe.pipelines->pipeline(FramePipelineKind::Transparent);
    out.layout = probe.pipelines->layout();
    out.instanced = true;
    return true;
}

struct IndexedCalls {
    u32 calls = 0;
    u32 instances = 0;
    u32 most = 0;
};

IndexedCalls indexed_calls(Span<const rhi::null::RecordedCommand> commands) noexcept {
    IndexedCalls found;
    for (const auto& command : commands) {
        if (command.kind == rhi::null::CommandKind::DrawIndexed) {
            ++found.calls;
            found.instances += command.b;
            found.most = std::max(found.most, command.b);
        }
    }
    return found;
}

CY_TEST_CASE("neighbouring draws that agree are one call when their pipeline is instanced") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());
    auto& recorder = scene.recorder();
    PipelineProbe probe{&scene.pipelines()};
    recorder.set_draw_pipeline(&choose_instanced, &probe);
    const auto draw = [&](bool instancing) {
        recorder.set_instancing(instancing);
        probe.opaque_draws = 0;
        rendering::assembly::AssemblyReport report;
        rhi::null::clear_command_log(fixture.device());
        CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
        return indexed_calls(rhi::null::command_log(fixture.device()));
    };
    const IndexedCalls apart = draw(false);
    CY_CHECK_EQ(apart.most, 1U);
    CY_CHECK_EQ(scene.recorded().draw_calls, apart.calls);

    // The scene's boxes share one mesh and four materials: a run a material, and no draw lost.
    const IndexedCalls together = draw(true);
    CY_CHECK_EQ(probe.opaque_draws, 4U);
    CY_CHECK_EQ(together.calls + scene.recorded().opaque_draws - 4U, apart.calls);
    CY_CHECK_EQ(together.instances, apart.instances);
    CY_CHECK_GT(together.most, 1U);
    CY_CHECK_EQ(scene.recorded().draw_calls, together.calls);

    // One of them deformed reads vertices of its own, and is a call of its own — in the half of its
    // buffer that begins where the others' vertices do as well as in the other half.
    for (const bool current_second : {true, false}) {
        CY_REQUIRE(scene.deform_box(5, Vec3{0.1F, 0.0F, 0.0F}, current_second).has_value());
        const IndexedCalls deformed = draw(true);
        CY_CHECK_EQ(deformed.instances, apart.instances);
        CY_CHECK_GT(deformed.calls, together.calls);
    }
}

CY_TEST_CASE("a depth material variant can read the UV stream") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());
    auto& recorder = scene.recorder();
    rendering::assembly::AssemblyReport report;

    rhi::null::clear_command_log(fixture.device());
    CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
    const u32 standard = three_stream_bindings(rhi::null::command_log(fixture.device()));
    PipelineProbe probe{&scene.pipelines()};
    recorder.set_draw_pipeline(&choose_depth_with_uv, &probe);
    rhi::null::clear_command_log(fixture.device());
    CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
    CY_CHECK_GT(scene.recorded().prepass_draws, 0U);
    CY_CHECK_GT(three_stream_bindings(rhi::null::command_log(fixture.device())), standard);
}

CY_TEST_CASE(
    "a frame WITH the layer's callbacks records, and the identical frame WITHOUT does not") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());

    // --- The control: the frame every caller in the tree assembled before this milestone.
    rendering::assembly::AssemblyReport blank;
    CY_REQUIRE(scene.render(RecordMode::None, blank).has_value());
    CY_CHECK(blank.executed);
    CY_CHECK_GT(blank.passes_declared, 0U);
    CY_CHECK_GT(blank.draws, 0U);
    // The frame is real and nothing recorded into it. THIS is the wall M8.b's gate named.
    CY_CHECK_EQ(scene.recorded().passes, 0U);
    CY_CHECK_EQ(scene.recorded().draws(), 0U);

    // --- The same frame, with the layer.
    rendering::assembly::AssemblyReport recorded;
    CY_REQUIRE(scene.render(RecordMode::Callbacks, recorded).has_value());
    CY_CHECK(recorded.executed);
    // The same frame: the assembly's own numbers are unchanged, because the layer decides nothing
    // the assembly decides. Only the recording differs.
    CY_CHECK_EQ(recorded.draws, blank.draws);
    CY_CHECK_EQ(recorded.passes_declared, blank.passes_declared);
    CY_CHECK_EQ(recorded.lights, blank.lights);

    CY_CHECK_EQ(scene.recorded().passes, 6U);
    CY_CHECK_EQ(scene.recorded().temporal_resolves, 1U);
    // Every visible instance drawn twice — once into the depth prepass and once shaded — and the
    // prepass draws are not counted in `opaque_draws`, so this is the shaded count.
    CY_CHECK_EQ(scene.recorded().opaque_draws, recorded.draws);
    // Every visible instance is drawn TWICE — once into the depth prepass and once shaded — which
    // is what `rendering-forward-clustered`'s prepass is, and the two counts say so separately.
    CY_CHECK_EQ(scene.recorded().prepass_draws, recorded.draws);
    CY_CHECK_EQ(scene.recorded().skipped_draws, 0U);
    // The Prepare stage moved bytes: `ForwardFrame` calls it "the only pass that writes them" and
    // before this milestone nothing wrote them.
    CY_CHECK_GT(scene.recorded().uploaded_bytes, 0U);
}

CY_TEST_CASE("the particle renderer reaches the frame through the layer's own seam") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());

    rendering::assembly::AssemblyReport without;
    CY_REQUIRE(scene.render(RecordMode::Callbacks, without).has_value());
    CY_CHECK_EQ(scene.recorded().extensions_run, 0U);
    CY_CHECK_EQ(scene.particle_report().draws, 0U);

    rendering::assembly::AssemblyReport with;
    CY_REQUIRE(scene.render(RecordMode::CallbacksAndParticles, with).has_value());
    // The extension ran inside the frame's transparent stage, and it issued ONE draw for the whole
    // effect. Neither number can move without the seam existing.
    CY_CHECK_EQ(scene.recorded().extensions_run, 1U);
    CY_CHECK_EQ(scene.particle_report().draws, 1U);
    CY_CHECK_EQ(scene.particle_report().particles, kParticleCount);
    CY_CHECK_EQ(scene.particle_report().dropped, 0U);
    // The particles changed nothing about the frame the assembly built. `vfx-system`'s firewall is
    // section 1's subject; this is the rendering half of the same statement.
    CY_CHECK_EQ(with.draws, without.draws);
}

namespace {

/// Box 3 of the scene drawn as a SKINNED draw — its positions and frames from two buffers of its
/// own, the way `skinning::SkinnedScene`'s output is drawn — and the pipelines created with or
/// without the skinned variants.
struct SkinnedProbe {
    bool pipelines = true;
    bool skinned_box = true;
    rhi::BufferHandle positions;
    rhi::BufferHandle frames;
    rhi::BufferHandle indices;
};

/// An index count no cube draw has, so the skinned draws can be told apart in the command log.
constexpr u32 kSkinnedIndexCount = 30;
constexpr u32 kSkinnedBox = 3;

void skinned_setup(PipelineSetup& setup, void* user) noexcept {
    setup.skinned = static_cast<SkinnedProbe*>(user)->pipelines;
}

bool skinned_geometry(u32 which, DrawGeometry& out, void* user) noexcept {
    const auto& probe = *static_cast<SkinnedProbe*>(user);
    if (!probe.skinned_box || which != kSkinnedBox) {
        return false;
    }
    out.indices = probe.indices;
    out.index_count = kSkinnedIndexCount;
    out.vertex_offset = 24;
    out.has_previous_vertices = true;
    out.previous_vertex_offset = 0;
    out.skinned_positions = probe.positions;
    out.skinned_frames = probe.frames;
    out.static_vertex_offset = 0;
    return true;
}

[[nodiscard]] rhi::BufferHandle probe_buffer(rhi::Device& device, rhi::BufferUsage usage) noexcept {
    rhi::BufferDescription description;
    description.name = "skinned probe";
    description.size = u64{48U} * 12U;
    description.usage = usage;
    description.memory = rhi::MemoryUse::Upload;
    Expected<rhi::BufferHandle, Error> made = device.create_buffer(description);
    return made.has_value() ? *made : rhi::BufferHandle{};
}

/// Draws of `kSkinnedIndexCount` indices, and how many of them were recorded from vertex zero.
struct SkinnedDraws {
    u32 draws = 0;
    u32 from_zero = 0;
};

[[nodiscard]] SkinnedDraws skinned_draws(Span<const rhi::null::RecordedCommand> commands) noexcept {
    SkinnedDraws out;
    for (const rhi::null::RecordedCommand& command : commands) {
        if (command.kind == rhi::null::CommandKind::DrawIndexed &&
            command.a == kSkinnedIndexCount) {
            ++out.draws;
            out.from_zero += command.handle_bits == 0 ? 1U : 0U;
        }
    }
    return out;
}

/// A scene whose box 3 is a skinned draw, built on the null device.
class SkinnedFrame {
public:
    SkinnedFrame(NullFixture& fixture, bool pipelines, bool skinned_box)
        : device_(&fixture.device()), scene_(allocator()) {
        probe_.pipelines = pipelines;
        probe_.skinned_box = skinned_box;
        probe_.positions = probe_buffer(*device_, rhi::BufferUsage::Vertex);
        probe_.frames = probe_buffer(*device_, rhi::BufferUsage::Vertex);
        probe_.indices = probe_buffer(*device_, rhi::BufferUsage::Index);
        FrameSceneHooks hooks;
        hooks.user = &probe_;
        hooks.pipelines = &skinned_setup;
        hooks.geometry = &skinned_geometry;
        scene_.set_hooks(hooks);
        built_ = scene_.build(fixture.device()).has_value();
    }
    ~SkinnedFrame() {
        scene_.release();
        for (const rhi::BufferHandle buffer : {probe_.positions, probe_.frames, probe_.indices}) {
            if (!buffer.is_null()) {
                device_->destroy_buffer(buffer);
            }
        }
    }
    SkinnedFrame(const SkinnedFrame&) = delete;
    SkinnedFrame& operator=(const SkinnedFrame&) = delete;

    [[nodiscard]] bool built() const noexcept { return built_; }
    [[nodiscard]] FrameScene& scene() noexcept { return scene_; }

private:
    rhi::Device* device_;
    FrameScene scene_;
    SkinnedProbe probe_;
    bool built_ = false;
};

}  // namespace

CY_TEST_CASE("a skinned draw binds the skinned pipelines and is recorded from vertex zero") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    SkinnedFrame frame(fixture, true, true);
    CY_REQUIRE(frame.built());
    const FramePipelines& pipelines = frame.scene().pipelines();
    CY_REQUIRE_FALSE(pipelines.skinned_pipeline(FramePipelineKind::Depth).is_null());
    CY_REQUIRE_FALSE(pipelines.skinned_pipeline(FramePipelineKind::Opaque).is_null());
    CY_CHECK(pipelines.skinned_pipeline(FramePipelineKind::Shadow) ==
             pipelines.pipeline(FramePipelineKind::Shadow));
    CY_CHECK(pipelines.skinned_pipeline(FramePipelineKind::Resolve).is_null());

    rhi::null::clear_command_log(fixture.device());
    rendering::assembly::AssemblyReport report;
    CY_REQUIRE(frame.scene().render(RecordMode::Callbacks, report).has_value());
    const Span<const rhi::null::RecordedCommand> log = rhi::null::command_log(fixture.device());
    // The prepass and the opaque pass each drew it once, through its own pipeline.
    CY_CHECK_EQ(frame.scene().recorded().skinned_draws, 2U);
    CY_CHECK_EQ(frame.scene().recorded().skipped_draws, 0U);
    CY_CHECK_GE(bindings_of(log, pipelines.skinned_pipeline(FramePipelineKind::Depth)), 1U);
    CY_CHECK_GE(bindings_of(log, pipelines.skinned_pipeline(FramePipelineKind::Opaque)), 1U);
    // EACH BINDING CARRIES ITS OWN OFFSET, so the draw itself starts at vertex zero.
    const SkinnedDraws draws = skinned_draws(log);
    CY_CHECK_EQ(draws.draws, 2U);
    CY_CHECK_EQ(draws.from_zero, 2U);
}

CY_TEST_CASE("without skinned pipelines a skinned draw is skipped and counted, not mis-drawn") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    SkinnedFrame frame(fixture, false, true);
    CY_REQUIRE(frame.built());
    CY_CHECK(frame.scene().pipelines().skinned_pipeline(FramePipelineKind::Opaque).is_null());
    rhi::null::clear_command_log(fixture.device());
    rendering::assembly::AssemblyReport report;
    CY_REQUIRE(frame.scene().render(RecordMode::Callbacks, report).has_value());
    CY_CHECK_EQ(frame.scene().recorded().skinned_draws, 0U);
    CY_CHECK_EQ(frame.scene().recorded().skipped_draws, 2U);
    CY_CHECK_EQ(skinned_draws(rhi::null::command_log(fixture.device())).draws, 0U);
}

CY_TEST_CASE("skinned pipelines and no skinned draw record exactly the frame without them") {
    // THE OFF CASE ON EVERY MACHINE: the same scene, with and without the skinned variants, and no
    // draw that uses them. The command logs must be the same commands — only the pipelines created
    // differ, and none of them is bound.
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    u64 hashes[2] = {};
    u32 commands[2] = {};
    for (u32 run = 0; run < 2U; ++run) {
        SkinnedFrame frame(fixture, run == 1U, false);
        CY_REQUIRE(frame.built());
        rhi::null::clear_command_log(fixture.device());
        rendering::assembly::AssemblyReport report;
        CY_REQUIRE(frame.scene().render(RecordMode::Callbacks, report).has_value());
        CY_CHECK_EQ(frame.scene().recorded().skinned_draws, 0U);
        commands[run] = static_cast<u32>(rhi::null::command_log(fixture.device()).size());
        u64 hash = 1469598103934665603ULL;
        for (const rhi::null::RecordedCommand& command : rhi::null::command_log(fixture.device())) {
            // Handles differ between two scenes; what was recorded, in what order, must not. A
            // draw's every argument is hashed, and of every other command its kind and first word.
            const bool draw = command.kind == rhi::null::CommandKind::Draw ||
                              command.kind == rhi::null::CommandKind::DrawIndexed;
            const u64 words[] = {static_cast<u64>(command.kind), command.a,
                                 draw ? command.b : 0U,          draw ? command.c : 0U,
                                 draw ? command.d : 0U,          draw ? command.handle_bits : 0U};
            for (const u64 word : words) {
                hash = (hash ^ word) * 1099511628211ULL;
            }
        }
        hashes[run] = hash;
    }
    CY_CHECK_EQ(commands[0], commands[1]);
    CY_CHECK_EQ(hashes[0], hashes[1]);
}

CY_TEST_CASE("every procedural draw starts at vertex and instance zero") {
    // THE CONTRACT THAT MAKES `SV_VertexID` ONE NUMBER ON THREE TARGETS. `cy/fullscreen.slang` and
    // `cy/particle.slang` derive every position from the vertex index, and the targets do not agree
    // on what that index is once a draw has a base: Slang's SPIR-V is `VertexIndex - BaseVertex`,
    // Metal's `vertex_id` counts from the draw's first vertex. Zero is the one base on which they
    // agree, so every draw feeding those stages must pass zero — and this says so on a machine with
    // no device, from the null backend's command log: the pipeline bound at each draw, and the
    // draw's first vertex and first instance.
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());
    rhi::null::clear_command_log(fixture.device());
    rendering::assembly::AssemblyReport report;
    CY_REQUIRE(scene.render(RecordMode::CallbacksAndParticles, report).has_value());

    // The frame's mesh pipelines read vertex streams and instance data. Everything else this frame
    // binds draws its shape out of the vertex index alone.
    const FramePipelines& pipelines = scene.pipelines();
    const u64 mesh[] = {pipelines.pipeline(FramePipelineKind::Depth).bits(),
                        pipelines.pipeline(FramePipelineKind::Opaque).bits(),
                        pipelines.pipeline(FramePipelineKind::Transparent).bits(),
                        pipelines.pipeline(FramePipelineKind::Shadow).bits()};
    const auto is_mesh = [&mesh](u64 bits) {
        return std::ranges::find(mesh, bits) != std::end(mesh);
    };

    u64 bound = 0;
    u32 procedural = 0;
    u32 offset = 0;
    for (const rhi::null::RecordedCommand& command : rhi::null::command_log(fixture.device())) {
        if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline) {
            bound = command.handle_bits;
        } else if (command.kind == rhi::null::CommandKind::Draw && !is_mesh(bound)) {
            ++procedural;
            offset += (command.c != 0 || command.d != 0) ? 1U : 0U;
        }
    }
    // The resolve, the temporal resolve and the particles. Fewer would mean the walk above stopped
    // seeing the stages it is about, not that they passed.
    CY_CHECK_GE(procedural, 3U);
    CY_CHECK_EQ(offset, 0U);
}

CY_TEST_CASE("the ring turns over many frames and tears down with the device still busy") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    auto* scene = new FrameScene(allocator());
    CY_REQUIRE(scene->build(fixture.device()).has_value());

    // More than `frames_in_flight` turns of the ring, so a buffer or a descriptor set that was
    // recycled under a frame still reading it would be reached. M4's `render.frames` suite exists
    // because M3 shipped exactly that defect and a one-frame test could not see it.
    const u32 turns = (fixture.device().frames_in_flight() * 4U) + 1U;
    for (u32 frame = 0; frame < turns; ++frame) {
        rendering::assembly::AssemblyReport report;
        CY_REQUIRE(scene->render(RecordMode::CallbacksAndParticles, report).has_value());
        CY_CHECK_EQ(scene->recorded().passes, 6U);
        CY_CHECK_EQ(scene->recorded().temporal_resolves, 1U);
        CY_CHECK_EQ(scene->recorded().skipped_draws, 0U);
    }
    // TEARDOWN UNDER LOAD: destroyed without a `wait_idle` of its own from the case. `release()`
    // does one, which is the contract every device-owning object in this tree states, and the
    // fixture's destructor does another.
    delete scene;
}

CY_TEST_CASE("the frame writes Engine field images at cy.field's global binding") {
    NullFixture fixture;
    CY_REQUIRE(fixture.ok());
    FrameScene scene(allocator());
    CY_REQUIRE(scene.build(fixture.device()).has_value());

    rhi::BufferDescription description;
    description.name = "field image descriptor probe";
    description.size = 64;
    description.usage = rhi::BufferUsage::Storage;
    description.memory = rhi::MemoryUse::Upload;
    auto image = fixture.device().create_buffer(description);
    CY_REQUIRE(image.has_value());

    const EnvironmentFieldSlot valid{3, *image};
    const EnvironmentFieldSlot duplicate[] = {valid, valid};
    const EnvironmentFieldSlot out_of_range{kEnvironmentFieldSlots, *image};
    const EnvironmentFieldSlot missing{0, {}};
    CY_CHECK_FALSE(scene.set_frame_fields({duplicate, 2}).has_value());
    CY_CHECK_FALSE(scene.set_frame_fields({&out_of_range, 1}).has_value());
    CY_CHECK_FALSE(scene.set_frame_fields({&missing, 1}).has_value());
    CY_REQUIRE(scene.set_frame_fields({&valid, 1}).has_value());

    rendering::assembly::AssemblyReport report;
    CY_REQUIRE(scene.render(RecordMode::Callbacks, report).has_value());
    fixture.device().destroy_buffer(*image);

    // A stale handle is accepted by the setter, then rejected by the null device when set 0 is
    // written. If write_sets ever omits binding 3, this negative control starts passing.
    CY_CHECK_FALSE(scene.render(RecordMode::Callbacks, report).has_value());
    CY_CHECK(fixture.device().end_frame().has_value());
}

namespace {

/// Two frames of a camera standing at `first` and then at `second`, told to the temporal
/// framework the way `FrameAssembly::assemble` tells it, and the upload `upload_for` builds after
/// the second. The positions are camera-RELATIVE, exactly as the frame's instances are.
struct CameraAway {
    Mat4 projection = perspective_reversed_z(0.9F, 16.0F / 9.0F, 0.1F, 400.0F);
    Mat4 relative_view =
        look_at(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});

    [[nodiscard]] static Mat4 world_view(Vec3 eye) noexcept {
        return look_at(eye, eye + Vec3{0.0F, 0.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});
    }

    [[nodiscard]] FrameUpload upload(FrameAssembly& assembly, Vec3 first, Vec3 second) const {
        TemporalView view;
        view.width = kWidth;
        view.height = kHeight;
        view.projection = projection;
        view.view = world_view(first);
        view.camera_position = first;
        assembly.temporal().begin_frame(view);
        view.view = world_view(second);
        view.camera_position = second;
        assembly.temporal().begin_frame(view);
        // No jitter in the report, so `relative_to_clip` below is the unjittered matrix.
        const AssemblyReport report;
        const u32 offsets[4] = {0, 0, 0, 0};
        return upload_for(assembly, report, projection * relative_view, relative_view, {},
                          GlobalsData{}, offsets);
    }
};

/// One row-major matrix from the upload applied to a point.
[[nodiscard]] Vec4 apply_rows(const f32 rows[16], Vec3 point) noexcept {
    f32 out[4] = {};
    for (u32 row = 0; row < 4; ++row) {
        out[row] = (rows[(row * 4U) + 0] * point.x) + (rows[(row * 4U) + 1] * point.y) +
                   (rows[(row * 4U) + 2] * point.z) + rows[(row * 4U) + 3];
    }
    return Vec4{out[0], out[1], out[2], out[3]};
}

}  // namespace

CY_TEST_CASE("motion vectors are derived about THIS frame's camera, wherever that camera stands") {
    // THE REGRESSION. `upload_for` handed the prepass the framework's previous WORLD
    // view-projection and the prepass multiplied a camera-RELATIVE position by it, so every motion
    // vector was off by the camera's distance from the world origin. `FrameScene` stands its camera
    // at the origin, which is the one place the two agree, and that is why no picture in this suite
    // showed it.
    FrameAssembly assembly(allocator());
    AssemblyDescription description;
    description.width = kWidth;
    description.height = kHeight;
    description.near_plane = 0.1F;
    description.far_plane = 400.0F;
    description.clusters = ClusterGridConfig{16, 8, 16};
    description.post.temporal_antialiasing = true;
    description.gpu_culling = false;
    CY_REQUIRE(assembly.initialize(description).has_value());
    const CameraAway camera;

    // 1. A STILL CAMERA 120 m FROM THE ORIGIN HAS NO MOTION: last frame's matrix is this frame's.
    const Vec3 eye{120.0F, 8.0F, -40.0F};
    const FrameUpload still = camera.upload(assembly, eye, eye);
    const Vec3 point{1.5F, -0.5F, -10.0F};
    const Vec4 now = apply_rows(still.view.relative_to_clip, point);
    const Vec4 before = apply_rows(still.view.previous_relative_to_clip, point);
    CY_CHECK_NEAR(before.x / before.w, now.x / now.w, 1e-4F);
    CY_CHECK_NEAR(before.y / before.w, now.y / now.w, 1e-4F);

    // 2. A MOVING ONE: the previous matrix applied to a point RELATIVE TO THE CURRENT CAMERA lands
    //    where that world point was on last frame's screen.
    const Vec3 moved{120.25F, 8.0F, -40.5F};
    const FrameUpload walking = camera.upload(assembly, eye, moved);
    const Vec3 world{121.0F, 7.0F, -52.0F};
    const Vec4 reprojected = apply_rows(walking.view.previous_relative_to_clip, world - moved);
    const Vec4 expected =
        camera.projection * (camera.world_view(eye) * Vec4{world.x, world.y, world.z, 1.0F});
    CY_CHECK_NEAR(reprojected.x / reprojected.w, expected.x / expected.w, 1e-4F);
    CY_CHECK_NEAR(reprojected.y / reprojected.w, expected.y / expected.w, 1e-4F);
}
