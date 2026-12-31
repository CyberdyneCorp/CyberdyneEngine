// SPDX-License-Identifier: MIT
#pragma once

#include "../../10-world/water_surface.h"
#include "sea_change.h"
#include "under_water.h"

#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/pipeline/frame_bindings.h>

#include <vector>

namespace cy::sample::editor_window {

/// The camera-relative mesh sections used for planar reflections, including off-screen objects.
struct ReflectedSection {
    Mat4 transform;
    Vec3 albedo;
    u32 first = 0;
    u32 count = 0;
    i32 offset = 0;
};

/// The frame's ambient light and its sun, as a water's shader takes them.
void light_water(world::WorldPush& push, const rendering::pipeline::FrameUpload& data,
                 Span<const render::LightDescription> lights) noexcept;

/// The mesh of a water's surface, `world::WaterVertex` from the eye, and three indices a triangle.
struct SurfaceMesh {
    rhi::BufferHandle corners;
    rhi::BufferHandle triangles;
    u32 count = 0;
};

class OceanPreview {
public:
    OceanPreview(Allocator& allocator, rhi::Device& device) noexcept;
    ~OceanPreview();
    OceanPreview(const OceanPreview&) = delete;
    OceanPreview& operator=(const OceanPreview&) = delete;

    [[nodiscard]] Status initialize(const rendering::assembly::AssemblyDescription& desc) noexcept;
    /// Whether it was made for a scene of this extent.
    [[nodiscard]] bool fits(u32 width, u32 height) const noexcept {
        return width == width_ && height == height_;
    }
    void attach(rendering::assembly::FrameSinks& sinks) noexcept;
    [[nodiscard]] Status prepare(const rendering::pipeline::FrameUpload& data,
                                 const rendering::sky::SkyViewTable& sky,
                                 Span<const render::LightDescription> lights,
                                 cy::world::WorldVec3d camera) noexcept;

    /// The most that its surface is over or under its level.
    [[nodiscard]] Expected<f32, Error> highest_wave() const noexcept;
    /// What the frame was prepared with: the surface about the eye, and what it is drawn with.
    [[nodiscard]] SurfaceNear surface_about_eye(f32 reach) const;
    [[nodiscard]] SurfaceMesh mesh() const noexcept;
    [[nodiscard]] const world::WaterParams& drawn_with() const noexcept { return params_; }
    [[nodiscard]] const world::WorldPush& pushed() const noexcept { return push_; }
    /// A frame that draws its sky and not its water.
    void draw_sky_on(const rendering::ScreenSpaceStageInputs& inputs) noexcept;

    water::OceanAuthoring actor;
    /// Whether its wind is the `Ocean`'s own, for the world has no other.
    bool own_wind = true;
    std::vector<ReflectedSection> sections;
    rhi::BufferHandle positions;
    rhi::BufferHandle indices;
    Status recorded = ok();
    /// Nothing of this frame's water is seen from above.
    bool covered = false;

private:
    struct ScenePush {
        Vec4 rows[4];
        Vec4 horizon;
        Vec4 zenith;
    };

    [[nodiscard]] Status setup_atmosphere() noexcept;
    [[nodiscard]] Status setup_pictures() noexcept;
    enum class Picture { Sky, Snapshot, Mirror, Motion };
    [[nodiscard]] Status make_pipeline(Picture picture,
                                       rhi::GraphicsPipelineHandle& result) noexcept;
    static void background(const rendering::PassContext& context, void* user) noexcept;
    /// The surface under the sea there is, or under both of a sea that changes.
    [[nodiscard]] Status prepare_mesh(const world::WaterView& view) noexcept;
    /// One vertex of the drawn surface, and how far the wave there breaks, 0 to 1.
    [[nodiscard]] Vec3 position_at(usize vertex, Vec3 offset) const noexcept;
    [[nodiscard]] world::WaterVertex surface_at(usize vertex, Vec3 offset,
                                                f32& breaking) const noexcept;
    [[nodiscard]] Status build(water::OceanSurface& surface, const water::OceanParams& sea,
                               const world::WaterView& view) const noexcept;
    [[nodiscard]] Expected<world::WaterParams, Error> parameters(
        const water::OceanParams& sea, const world::WaterView& view) const noexcept;
    [[nodiscard]] Status buffer(rhi::BufferHandle& handle, u64 bytes,
                                rhi::BufferUsage usage) noexcept;
    void begin(const rendering::PassContext& context, rendering::ResourceId colour,
               rendering::ResourceId depth, bool snapshot, bool clear_depth) const noexcept;
    static rendering::PassId declare(rendering::RenderGraph& graph,
                                     const rendering::ScreenSpaceStageInputs& inputs,
                                     void* user) noexcept;
    static void snapshot(const rendering::PassContext& context, void* user) noexcept;
    static void reflect(const rendering::PassContext& context, void* user) noexcept;
    static void draw(const rendering::PassContext& context, void* user) noexcept;
    static void motion(const rendering::PassContext& context, void* user) noexcept;
    /// The two pictures `set` is read through, for the frame being recorded.
    [[nodiscard]] Status bind_pictures(const rendering::PassContext& context,
                                       rhi::DescriptorSetHandle set, rendering::ResourceId first,
                                       rendering::ResourceId second) const noexcept;

    rhi::Device& device_;
    water::OceanSurface ocean_;
    /// The sea that goes, while `change_` is on its way.
    water::OceanSurface leaving_;
    SeaChange change_;
    world::WaterSurface surface_;
    world::WaterTargets targets_;
    world::WorldPush push_;
    world::WaterParams params_;
    /// The mesh's origin from the eye.
    Vec3 offset_;
    ScenePush sky_;
    Mat4 mirrored_;
    u32 width_ = 0;
    u32 height_ = 0;
    rendering::ResourceId colour_ = rendering::kInvalidResource;
    rendering::ResourceId depth_ = rendering::kInvalidResource;
    /// Invalid when the frame keeps no history.
    rendering::ResourceId velocity_ = rendering::kInvalidResource;
    rhi::DescriptorSetLayoutHandle atmosphere_layout_;
    rhi::DescriptorSetHandle atmosphere_;
    rhi::DescriptorSetLayoutHandle scene_layout_;
    rhi::DescriptorSetHandle scene_;
    rhi::DescriptorSetHandle depths_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle background_;
    rhi::GraphicsPipelineHandle snapshot_;
    rhi::GraphicsPipelineHandle reflection_;
    rhi::GraphicsPipelineHandle motion_pipeline_;
    rhi::BufferHandle neutral_;
    rhi::BufferHandle vertices_;
    rhi::BufferHandle colours_;
    rhi::BufferHandle triangles_;
};

}  // namespace cy::sample::editor_window
