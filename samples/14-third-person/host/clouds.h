// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_CLOUDS_H
#define CY_SAMPLE_THIRD_PERSON_CLOUDS_H
// clouds.h — the hillside's sky: the engine's volumetric clouds over a clear day.
//
// The engine keeps the clouds' density (`sky::CloudDensityPass`, a compute pass that fills a volume
// round the eye) and the march through it (`cy.volumetric_cloud`), and leaves what is behind them
// and how they are bound to the game. This is that half: the sky pass's callback, drawing
// shaders/hillside_sky.slang wherever the level left the depth clear.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/sky/clouds.h>
#include <cy/rendering/sky_gpu/cloud_density_pass.h>

namespace sample::tps {

/// Where the sky is seen from, and when.
struct SkyView {
    cy::Vec3 eye;
    cy::Vec3 forward;
    cy::Vec3 to_sun;
    cy::f32 fov_y = 1.0F;
    cy::f32 aspect = 1.0F;
    cy::f64 seconds = 0.0;
};

class CloudSky {
public:
    explicit CloudSky(cy::Allocator& allocator) noexcept : map_(allocator) {}
    ~CloudSky();

    CloudSky(const CloudSky&) = delete;
    CloudSky& operator=(const CloudSky&) = delete;
    CloudSky(CloudSky&&) = delete;
    CloudSky& operator=(CloudSky&&) = delete;

    /// Whether `device` can fill the volume. One that cannot keeps the painted dome.
    [[nodiscard]] static bool supported(const cy::rhi::Device& device) noexcept {
        return cy::rendering::sky::CloudDensityPass::supported(device);
    }

    /// `color` is the format of the frame's scene colour.
    [[nodiscard]] cy::Status create(cy::rhi::Device& device, cy::rhi::Format color) noexcept;

    /// Fill the volume for this frame and put the sky in `sinks`. `frame` outlives the graph's
    /// execution, and so does this object.
    [[nodiscard]] cy::Status declare(cy::rendering::RenderGraph& graph,
                                     const cy::rendering::assembly::FrameAssembly& frame,
                                     const SkyView& view,
                                     cy::rendering::assembly::FrameSinks& sinks) noexcept;

private:
    struct Push {
        cy::f32 forward[4];
        cy::f32 right[4];
        cy::f32 up[4];
        cy::f32 to_sun[4];
        cy::f32 eye[4];
    };
    static_assert(sizeof(Push) == 80);

    [[nodiscard]] cy::Status create_shaders() noexcept;
    [[nodiscard]] cy::Status create_layout() noexcept;
    [[nodiscard]] cy::Status create_pipeline(cy::rhi::Format color) noexcept;
    static void record(const cy::rendering::PassContext& context, void* user) noexcept;

    cy::rhi::Device* device_ = nullptr;
    cy::rendering::sky::CloudWeatherMap map_;
    cy::rendering::sky::CloudField field_;
    cy::rendering::sky::CloudDensityPass density_;
    cy::rhi::ShaderModuleHandle vertex_;
    cy::rhi::ShaderModuleHandle fragment_;
    cy::rhi::DescriptorSetLayoutHandle set_layout_;
    cy::rhi::PipelineLayoutHandle layout_;
    cy::rhi::GraphicsPipelineHandle pipeline_;
    cy::rhi::DescriptorSetHandle set_;
    cy::rendering::FrameResourceRead read_;
    const cy::rendering::assembly::FrameAssembly* frame_ = nullptr;
    Push push_{};
};

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_CLOUDS_H
