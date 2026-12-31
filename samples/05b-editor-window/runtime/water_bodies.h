// SPDX-License-Identifier: MIT
#pragma once
// Draws the waters of an authored world that are not its ocean, shaders/water_body.slang: every
// lake and river that is in the picture, over the frame's surfaces, its sky and its ocean, and
// before what is seen through.
//
// A frame with none in the picture has no pass of it, and a world with none has nothing made.

#include "authored_lakes.h"
#include "authored_wind.h"
#include "sea_change.h"
#include "water_body.h"

#include <cy/backends/rhi/device.h>
#include <cy/core/math/shapes.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/pipeline/frame_bindings.h>

#include <optional>
#include <vector>

namespace cy::sample::editor_window {

/// The most waters one picture has: the nearest.
inline constexpr u32 kMostBodies = 64;

/// The sky that water shows where the picture does not hold what it reflects, scene radiance.
struct ReflectedSky {
    Vec3 zenith;
    Vec3 horizon;
    Vec3 ground;
};

/// Put `sky` where a water's shader has it.
void reflect_sky(world::WaterParams& params, const ReflectedSky& sky) noexcept;

/// The frame as the waters see it, and its matrix in the push block.
[[nodiscard]] world::WaterView water_view(const rendering::pipeline::FrameUpload& data,
                                          cy::world::WorldVec3d camera, u32 width, u32 height,
                                          world::WorldPush& push) noexcept;

class WaterBodies {
public:
    explicit WaterBodies(rhi::Device& device) noexcept : device_(device) {}
    ~WaterBodies();
    WaterBodies(const WaterBodies&) = delete;
    WaterBodies& operator=(const WaterBodies&) = delete;

    /// What the world has of them, `seconds` into the frame's time, beside a sea at `sea_level` if
    /// it has one.
    void read(const scene::serialization::World& world, const AuthoredWindSettings& wind,
              std::optional<f32> sea_level, f64 seconds);
    [[nodiscard]] const std::vector<AuthoredLake>& lakes() const noexcept { return lakes_; }
    [[nodiscard]] const std::vector<AuthoredRiver>& rivers() const noexcept { return rivers_; }
    /// Everything that was authored, for telling one frame's from the last one's.
    void append_to(std::vector<f32>& out) const;

    /// Which of them `frustum` holds. Makes what they need of the device the first time that any
    /// is in the picture. Outside of the frame's graph.
    [[nodiscard]] Status choose(const Frustum& frustum, Vec3 eye,
                                const rendering::assembly::AssemblyDescription& frame) noexcept;
    [[nodiscard]] bool drawn() const noexcept { return !drawn_.empty(); }

    /// Draw them after whatever `sinks` has for the ocean.
    void attach(rendering::assembly::FrameSinks& sinks) noexcept;
    /// The fog they are seen through, or none.
    void see_through(rendering::ResourceId fog) noexcept { fog_ = fog; }
    /// The sun's shadow maps, or none.
    void shade_by(const rendering::fog::FogShadow& shadow, rendering::ResourceId map) noexcept {
        shadow_ = shadow;
        shadow_.enabled = shadow.enabled && map != rendering::kInvalidResource;
        shadow_map_ = map;
    }
    [[nodiscard]] Status prepare(const rendering::pipeline::FrameUpload& data,
                                 const ReflectedSky& sky,
                                 Span<const render::LightDescription> lights,
                                 cy::world::WorldVec3d camera) noexcept;

    /// The lakes', and then the rivers'.
    [[nodiscard]] const std::vector<WaterBody>& bodies() const noexcept { return bodies_; }
    /// What `body` is drawn with in the frame `view` is of.
    [[nodiscard]] Expected<world::WaterParams, Error> parameters(
        const WaterBody& body, const world::WaterView& view,
        const ReflectedSky& sky) const noexcept;

    Status recorded = ok();

private:
    enum class Screen { Copy, Unmoved };
    enum class Surface { Lake, River };

    [[nodiscard]] Status make() noexcept;
    [[nodiscard]] Status make_layouts() noexcept;
    [[nodiscard]] Status make_surface(Surface surface,
                                      rhi::GraphicsPipelineHandle& result) noexcept;
    [[nodiscard]] Status make_screen(Screen pass, rhi::GraphicsPipelineHandle& result) noexcept;
    [[nodiscard]] Status make_atmosphere() noexcept;
    [[nodiscard]] Status room(rhi::BufferHandle& handle, u64& held, u64 bytes,
                              rhi::BufferUsage usage) noexcept;
    [[nodiscard]] Status put_meshes(Vec3 eye) noexcept;

    static rendering::PassId declare(rendering::RenderGraph& graph,
                                     const rendering::ScreenSpaceStageInputs& inputs,
                                     void* user) noexcept;
    static void copy(const rendering::PassContext& context, void* user) noexcept;
    static void draw(const rendering::PassContext& context, void* user) noexcept;
    static void unmoved(const rendering::PassContext& context, void* user) noexcept;
    void begin(const rendering::PassContext& context, rendering::ResourceId colour,
               rendering::ResourceId depth, rhi::LoadOp load) const noexcept;
    [[nodiscard]] Expected<rhi::DescriptorSetHandle, Error> pictures(
        const rendering::PassContext& context, rendering::ResourceId first,
        rendering::ResourceId second) const noexcept;
    [[nodiscard]] Expected<rhi::DescriptorSetHandle, Error> surface_set(
        const rendering::PassContext& context) const noexcept;

    rhi::Device& device_;
    std::vector<AuthoredLake> lakes_;
    std::vector<AuthoredRiver> rivers_;
    std::optional<f32> sea_level_;
    /// The lakes', and then the rivers'.
    std::vector<WaterBody> bodies_;
    /// Indices of `bodies_`, and where each has its triangles.
    struct Drawn {
        usize body = 0;
        u32 first = 0;
        u32 count = 0;
    };
    std::vector<Drawn> drawn_;
    [[nodiscard]] bool is_river(const Drawn& drawn) const noexcept {
        return drawn.body >= lakes_.size();
    }
    SeaChange change_;

    u32 width_ = 0;
    u32 height_ = 0;
    world::WorldPush push_;
    rendering::FrameStageDeclaration ocean_;
    rendering::ResourceId colour_ = rendering::kInvalidResource;
    rendering::ResourceId depth_ = rendering::kInvalidResource;
    rendering::ResourceId velocity_ = rendering::kInvalidResource;
    rendering::ResourceId behind_ = rendering::kInvalidResource;
    rendering::ResourceId behind_depth_ = rendering::kInvalidResource;
    rendering::ResourceId fog_ = rendering::kInvalidResource;
    rendering::fog::FogShadow shadow_;
    rendering::ResourceId shadow_map_ = rendering::kInvalidResource;

    bool made_ = false;
    rhi::DescriptorSetLayoutHandle atmosphere_layout_;
    rhi::DescriptorSetHandle atmosphere_;
    rhi::DescriptorSetLayoutHandle surface_layout_;
    rhi::DescriptorSetLayoutHandle picture_layout_;
    rhi::PipelineLayoutHandle surface_pipeline_layout_;
    rhi::PipelineLayoutHandle screen_pipeline_layout_;
    rhi::GraphicsPipelineHandle lake_pipeline_;
    rhi::GraphicsPipelineHandle river_pipeline_;
    rhi::GraphicsPipelineHandle copy_pipeline_;
    rhi::GraphicsPipelineHandle unmoved_pipeline_;
    rhi::BufferHandle neutral_;
    rhi::BufferHandle parameters_;
    rhi::BufferHandle sun_;
    rhi::BufferHandle corners_;
    rhi::BufferHandle triangles_;
    u64 corner_bytes_ = 0;
    u64 triangle_bytes_ = 0;
};

}  // namespace cy::sample::editor_window
