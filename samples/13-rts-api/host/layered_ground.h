// SPDX-License-Identifier: MIT
// layered_ground.h — the map's ground drawn from its layers (`cy/layered_surface.slang`) rather
// than from the albedo the cook baked, and which of the two a frame is drawn with.
//
// The renderer (map_render.cpp) owns the frame. This owns what the ground adds to it: the pipeline
// variant of the opaque pass, set 3 with the layer table's words, and the ground's place relative
// to the eye. The place changes every frame, and the frame before may still be reading its own, so
// there is a buffer and a set FOR EACH FRAME SLOT. Nothing else here is written after `create`.
#ifndef CY_SAMPLE_RTS_API_LAYERED_GROUND_H
#define CY_SAMPLE_RTS_API_LAYERED_GROUND_H

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>

namespace sample::rts {

/// How the ground is shaded. A picture setting: nothing the game decides reads it.
enum class GroundTier : cy::u8 {
    /// The albedo the cook baked: one fetch, no relief. What every device can draw.
    Baked = 0,
    /// Four layers a pixel, planar, blended by height.
    Low,
    /// And normal maps, and slopes textured from the side.
    Medium,
    /// And the tiling break.
    High,
};

[[nodiscard]] const char* ground_tier_name(GroundTier tier) noexcept;
/// False, leaving `out` alone, for a name no tier has.
[[nodiscard]] bool parse_ground_tier(const char* name, GroundTier& out) noexcept;
/// `cy::rendering::layered`'s feature bits; zero for `Low`, and for `Baked`, which reads none.
[[nodiscard]] cy::u32 ground_tier_features(GroundTier tier) noexcept;

/// The tier a frame can be drawn at, and why it is not the one asked for (null when it is).
struct GroundChoice {
    GroundTier tier = GroundTier::Baked;
    const char* reason = nullptr;
};

/// `free_slots` is how many of the frame's texture slots the layers may take, and `needed` how many
/// they would.
[[nodiscard]] GroundChoice choose_ground(GroundTier wanted, cy::u32 needed, cy::u32 free_slots,
                                         cy::u32 max_descriptor_sets) noexcept;

/// The eye in metres from the ground's corner, subtracted in double precision: what the shader adds
/// to a camera-relative position. The corner stands at height zero.
[[nodiscard]] cy::Vec3 eye_from_corner(cy::Vec3 eye, cy::f64 corner_x, cy::f64 corner_z) noexcept;

class LayeredGround {
public:
    LayeredGround() = default;
    ~LayeredGround();
    LayeredGround(const LayeredGround&) = delete;
    LayeredGround& operator=(const LayeredGround&) = delete;

    /// `table` is `map::pack_layers`' words, over slots of the frame's texture table that hold the
    /// layers for as long as this lives.
    [[nodiscard]] cy::Status create(cy::rhi::Device& device,
                                    const cy::rendering::pipeline::FramePipelines& pipelines,
                                    cy::Span<const cy::u32> table) noexcept;
    /// Call with the device idle.
    void destroy() noexcept;
    [[nodiscard]] bool ready() const noexcept { return !pipeline_.is_null(); }

    /// Place the ground for the frame recorded in `slot` — `Device::begin_frame`'s answer, whose
    /// last use of it the device has finished.
    void place(cy::u32 slot, cy::Vec3 eye_from_corner) noexcept;
    /// What `slot`'s frame reads.
    [[nodiscard]] cy::Vec3 placed(cy::u32 slot) const noexcept;

    /// The opaque pass's selection for a draw of the ground, in the frame placed last.
    void select(cy::rendering::pipeline::DrawPipelineSelection& out) const noexcept;

private:
    [[nodiscard]] cy::Status create_pipeline(
        const cy::rendering::pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] cy::Status create_buffer(const char* name, cy::u64 bytes,
                                           cy::rhi::BufferHandle& out) noexcept;
    [[nodiscard]] cy::Status create_sets() noexcept;

    cy::rhi::Device* device_ = nullptr;
    cy::rhi::ShaderModuleHandle fragment_;
    cy::rhi::DescriptorSetLayoutHandle set_layout_;
    cy::rhi::PipelineLayoutHandle layout_;
    cy::rhi::GraphicsPipelineHandle pipeline_;
    cy::rhi::BufferHandle table_;
    cy::rhi::BufferHandle places_[cy::rhi::kMaxFramesInFlight];
    cy::rhi::DescriptorSetHandle sets_[cy::rhi::kMaxFramesInFlight];
    cy::u32 slot_ = 0;
};

}  // namespace sample::rts

#endif  // CY_SAMPLE_RTS_API_LAYERED_GROUND_H
