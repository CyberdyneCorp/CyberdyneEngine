#pragma once
// SPDX-License-Identifier: MIT
// A small frame to lose a device in, the same on the null device and on Vulkan: three compute
// passes, one of which binds two pipelines, with a buffer and an image between them.

#include <cy/backends/rhi/device.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/graph/graph.h>

namespace cy::rendering::test {

class LossFrame {
public:
    /// A name with somebody's home in it, which no report may repeat.
    static constexpr const char* kPrivateName = "/home/somebody/secret-game/foliage.slang";

    explicit LossFrame(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device), executor_(allocator, device) {}
    ~LossFrame() {
        executor_.release();
        for (const rhi::ComputePipelineHandle pipeline : pipelines_) {
            if (!pipeline.is_null()) {
                device_->destroy_compute_pipeline(pipeline);
            }
        }
        if (!layout_.is_null()) {
            device_->destroy_pipeline_layout(layout_);
        }
        if (!shader_.is_null()) {
            device_->destroy_shader_module(shader_);
        }
    }
    LossFrame(const LossFrame&) = delete;
    LossFrame& operator=(const LossFrame&) = delete;
    LossFrame(LossFrame&&) = delete;
    LossFrame& operator=(LossFrame&&) = delete;

    [[nodiscard]] Status create() noexcept {
        // `void main() {}` for a 1x1x1 compute shader, as SPIR-V 1.3.
        static constexpr u32 kEmpty[] = {
            0x07230203, 0x00010300, 0x00000000, 0x00000005, 0x00000000, 0x00020011, 0x00000001,
            0x0003000e, 0x00000000, 0x00000001, 0x0005000f, 0x00000005, 0x00000001, 0x6e69616d,
            0x00000000, 0x00060010, 0x00000001, 0x00000011, 0x00000001, 0x00000001, 0x00000001,
            0x00020013, 0x00000002, 0x00030021, 0x00000003, 0x00000002, 0x00050036, 0x00000002,
            0x00000001, 0x00000000, 0x00000003, 0x000200f8, 0x00000004, 0x000100fd, 0x00010038};
        rhi::ShaderModuleDescription module;
        module.name = "empty.slang";
        module.stage = rhi::ShaderStage::Compute;
        module.spirv = Span<const u32>(kEmpty, sizeof(kEmpty) / sizeof(kEmpty[0]));
        const Expected<rhi::ShaderModuleHandle, Error> shader =
            device_->create_shader_module(module);
        if (!shader) {
            return make_unexpected(shader.error());
        }
        shader_ = *shader;
        const Expected<rhi::PipelineLayoutHandle, Error> layout =
            device_->create_pipeline_layout(rhi::PipelineLayoutDescription{});
        if (!layout) {
            return make_unexpected(layout.error());
        }
        layout_ = *layout;
        constexpr const char* kNames[] = {"cull instances", "light opaque", kPrivateName};
        for (u32 index = 0; index < 3; ++index) {
            rhi::ComputePipelineDescription description;
            description.name = kNames[index];
            description.layout = layout_;
            description.shader = shader_;
            const Expected<rhi::ComputePipelineHandle, Error> made =
                device_->create_compute_pipeline(description);
            if (!made) {
                return make_unexpected(made.error());
            }
            pipelines_[index] = *made;
        }
        return ok();
    }

    /// One whole device frame. Two submissions with an async-compute queue, one without.
    [[nodiscard]] Status run(const ExecuteOptions& options = {}) noexcept {
        if (const Expected<u32, Error> began = device_->begin_frame(); !began) {
            return make_unexpected(began.error());
        }
        RenderGraph graph(*allocator_);
        BufferRequest list;
        list.name = "visible instances";
        list.size = 4096;
        const ResourceId visible = graph.create_buffer(list);
        TextureRequest image;
        image.name = "lit";
        image.format = rhi::Format::R32Uint;
        image.width = 64;
        image.height = 32;
        const ResourceId lit = graph.create_texture(image);
        const rhi::QueueKind first = device_->has_queue(rhi::QueueKind::AsyncCompute)
                                         ? rhi::QueueKind::AsyncCompute
                                         : rhi::QueueKind::Graphics;
        graph.add_pass("cull", first)
            .write(visible, rhi::Access::ComputeStorageWrite)
            .record(&record_cull, this);
        graph.add_pass("light", rhi::QueueKind::Graphics)
            .read(visible, rhi::Access::ComputeStorageRead)
            .write(lit, rhi::Access::ComputeStorageWrite)
            .record(&record_light, this);
        graph.add_pass("resolve", rhi::QueueKind::Graphics)
            .read(lit, rhi::Access::TransferRead)
            .side_effect();
        const Expected<ExecutionResult, Error> ran =
            executor_.execute(graph, CompileOptions{}, options);
        const Status ended = device_->end_frame();
        return ran ? ended : Status(make_unexpected(ran.error()));
    }

private:
    static void record_cull(const PassContext& context, void* user) noexcept {
        context.commands->bind_compute_pipeline(static_cast<LossFrame*>(user)->pipelines_[0]);
        context.commands->dispatch(1, 1, 1);
    }
    static void record_light(const PassContext& context, void* user) noexcept {
        for (const u32 index : {1U, 2U}) {
            context.commands->bind_compute_pipeline(
                static_cast<LossFrame*>(user)->pipelines_[index]);
            context.commands->dispatch(1, 1, 1);
        }
    }

    Allocator* allocator_;
    rhi::Device* device_;
    GraphExecutor executor_;
    rhi::ShaderModuleHandle shader_;
    rhi::PipelineLayoutHandle layout_;
    rhi::ComputePipelineHandle pipelines_[3];
};

}  // namespace cy::rendering::test
