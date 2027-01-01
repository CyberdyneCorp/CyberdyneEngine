// SPDX-License-Identifier: MIT
#pragma once
// Draws what an eye in a water of an authored world sees, shaders/water_under.slang: over the
// frame's surfaces, its sky and its waters, and before what is seen through.
//
// A frame whose eye is in none has no pass of it, and a world where none ever was has nothing made.

#include "ocean_preview.h"
#include "under_water.h"
#include "water_bodies.h"

#include <cy/backends/rhi/device.h>
#include <cy/rendering/assembly/frame_assembly.h>

namespace cy::sample::editor_window {

class UnderWater {
public:
    explicit UnderWater(rhi::Device& device) noexcept : device_(device) {}
    ~UnderWater();
    UnderWater(const UnderWater&) = delete;
    UnderWater& operator=(const UnderWater&) = delete;

    /// Draw it after whatever `sinks` has for the waters. That is not drawn at all where the whole
    /// picture is `wholly` in one, and the ocean's sky has to be told where to go then.
    [[nodiscard]] Status attach(rendering::assembly::FrameSinks& sinks, bool wholly,
                                OceanPreview* ocean,
                                const rendering::assembly::AssemblyDescription& frame) noexcept;
    void see_through(rendering::ResourceId fog) noexcept { fog_ = fog; }
    void shade_by(const rendering::fog::FogShadow& shadow, rendering::ResourceId map) noexcept {
        shadow_ = shadow;
        shadow_.enabled = shadow.enabled && map != rendering::kInvalidResource;
        shadow_map_ = map;
    }

    /// The water that the eye is in, for the frame that `params` and `push` are of.
    struct Water {
        world::WaterParams params;
        world::WorldPush push;
        water::WaterOptics optics;
        /// From the eye.
        SurfaceThere surface;
        /// Its ripples are the wind's on an inland water.
        bool inland = false;
        /// All of the picture begins in it.
        bool wholly = false;
        SurfaceMesh mesh;
    };
    [[nodiscard]] Status prepare(const Water& water, const std::vector<Vec3>& about) noexcept;
    /// Leave the frame as it is: no pixel of it begins in the water after all.
    void stay_dry() noexcept { dry_ = true; }
    /// The mesh of an inland water, from the eye, for `Water::mesh`.
    [[nodiscard]] Expected<SurfaceMesh, Error> put_mesh(const WaterBody& body, Vec3 eye) noexcept;

    Status recorded = ok();

private:
    [[nodiscard]] Status make() noexcept;
    [[nodiscard]] Status make_layouts() noexcept;
    [[nodiscard]] Status make_buffers() noexcept;
    [[nodiscard]] Status make_medium() noexcept;
    [[nodiscard]] Status make_underside() noexcept;
    [[nodiscard]] Status make_screen(bool copies, rhi::GraphicsPipelineHandle& result) noexcept;
    [[nodiscard]] Status room(rhi::BufferHandle& handle, u64& held, u64 bytes,
                              rhi::BufferUsage usage) noexcept;

    static rendering::PassId declare(rendering::RenderGraph& graph,
                                     const rendering::ScreenSpaceStageInputs& inputs,
                                     void* user) noexcept;
    static void copy(const rendering::PassContext& context, void* user) noexcept;
    static void draw(const rendering::PassContext& context, void* user) noexcept;
    static void unmoved(const rendering::PassContext& context, void* user) noexcept;
    void begin(const rendering::PassContext& context, rendering::ResourceId colour,
               rendering::ResourceId depth, rhi::LoadOp load) const noexcept;
    /// Cover the picture with `pipeline`, which reads two pictures.
    void cover(const rendering::PassContext& context, rhi::GraphicsPipelineHandle pipeline,
               rendering::ResourceId first, rendering::ResourceId second) noexcept;
    [[nodiscard]] Expected<rhi::DescriptorSetHandle, Error> inputs(
        const rendering::PassContext& context) const noexcept;

    rhi::Device& device_;
    u32 width_ = 0;
    u32 height_ = 0;
    bool wholly_ = false;
    bool dry_ = false;
    OceanPreview* ocean_ = nullptr;
    rendering::FrameStageDeclaration waters_;
    world::WorldPush push_;
    SurfaceMesh mesh_;

    rendering::ResourceId colour_ = rendering::kInvalidResource;
    rendering::ResourceId depth_ = rendering::kInvalidResource;
    rendering::ResourceId velocity_ = rendering::kInvalidResource;
    rendering::ResourceId before_ = rendering::kInvalidResource;
    rendering::ResourceId before_depth_ = rendering::kInvalidResource;
    rendering::ResourceId fog_ = rendering::kInvalidResource;
    rendering::fog::FogShadow shadow_;
    rendering::ResourceId shadow_map_ = rendering::kInvalidResource;

    bool made_ = false;
    rhi::DescriptorSetLayoutHandle atmosphere_layout_;
    rhi::DescriptorSetHandle atmosphere_;
    rhi::DescriptorSetLayoutHandle input_layout_;
    rhi::DescriptorSetLayoutHandle picture_layout_;
    rhi::PipelineLayoutHandle water_layout_;
    rhi::PipelineLayoutHandle screen_layout_;
    rhi::GraphicsPipelineHandle medium_;
    rhi::GraphicsPipelineHandle underside_;
    rhi::GraphicsPipelineHandle copy_pipeline_;
    rhi::GraphicsPipelineHandle unmoved_pipeline_;
    rhi::BufferHandle neutral_;
    rhi::BufferHandle parameters_;
    rhi::BufferHandle sun_;
    rhi::BufferHandle eye_;
    rhi::BufferHandle corners_;
    rhi::BufferHandle triangles_;
    u64 corner_bytes_ = 0;
    u64 triangle_bytes_ = 0;
};

}  // namespace cy::sample::editor_window
