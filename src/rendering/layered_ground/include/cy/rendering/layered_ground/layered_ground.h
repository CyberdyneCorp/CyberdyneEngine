// SPDX-License-Identifier: MIT
#pragma once
// A ground drawn from its layers (`cy/layered_surface.slang`) in the forward frame, and which tier
// of it a frame is drawn with. The RTS map's ground and the editor viewport's terrain are both
// this.
//
// The renderer owns the frame and the textures. This owns what the ground adds to it: the pipeline
// variant of the opaque pass, set 3 with the layer table's words, and the ground's place relative
// to the eye. The place changes every frame, and the frame before may still be reading its own, so
// there is a buffer and a set FOR EACH FRAME SLOT. The table is written by `create` and by
// `set_table`, which an editor calls when its layers change, with the device idle.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/rendering/layered_surface/layered_surface.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>

namespace cy::rendering::layered {

/// How the ground is shaded. A picture setting: nothing a game decides reads it.
enum class GroundTier : u8 {
    /// The mesh's own material, whatever the renderer gave it: no layers. What every device draws.
    Baked = 0,
    /// Four layers a pixel, planar, blended by height.
    Low,
    /// And normal maps, slopes textured from the side, ground wet beside water, and ground that
    /// climbs the foot of a mesh standing on it.
    Medium,
    /// And the tiling break.
    High,
};

[[nodiscard]] const char* ground_tier_name(GroundTier tier) noexcept;
/// False, leaving `out` alone, for a name no tier has.
[[nodiscard]] bool parse_ground_tier(const char* name, GroundTier& out) noexcept;
/// The layer table's feature bits; zero for `Low`, and for `Baked`, which reads none.
[[nodiscard]] u32 ground_tier_features(GroundTier tier) noexcept;

/// The tier a frame can be drawn at, and why it is not the one asked for (null when it is).
struct GroundChoice {
    GroundTier tier = GroundTier::Baked;
    const char* reason = nullptr;
};

/// `free_slots` is how many of the frame's texture slots the layers may take, and `needed` how many
/// they would.
[[nodiscard]] GroundChoice choose_ground(GroundTier wanted, u32 needed, u32 free_slots,
                                         u32 max_descriptor_sets) noexcept;

/// Whether the device samples the block formats a layer's textures are kept in: BC7 for colour,
/// sRGB, and for data, linear, and BC5 for normals. Most mobile GPUs do not, and take them decoded.
[[nodiscard]] bool samples_layer_blocks(const rhi::DeviceCapabilities& capabilities) noexcept;

/// What a frame drawing its ground at `tier` sets `PipelineSetup::material_anisotropy` to: eight at
/// High and one below. Ground is nearly always seen at a slant, where one sample reads a level far
/// coarser than the texture's.
[[nodiscard]] f32 ground_anisotropy(GroundTier tier) noexcept;

/// The eye in metres from the ground's corner, subtracted in double precision: what the shader adds
/// to a camera-relative position. The corner stands at height zero.
[[nodiscard]] Vec3 eye_from_corner(Vec3 eye, f64 corner_x, f64 corner_z) noexcept;

class LayeredGround {
public:
    LayeredGround() = default;
    ~LayeredGround();
    LayeredGround(const LayeredGround&) = delete;
    LayeredGround& operator=(const LayeredGround&) = delete;

    /// `table` is `pack_layer_table`'s words, over slots of the frame's texture table that hold the
    /// layers for as long as this lives.
    [[nodiscard]] Status create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                                Span<const u32> table) noexcept;
    /// Rewrite the table: the layers, their tints or their textures changed. Call with the device
    /// idle. A table that is not valid is refused and the one before it kept, and so is one with
    /// more heights than the first. Meshes meet the ground only if the first table let them.
    [[nodiscard]] Status set_table(Span<const u32> table) noexcept;
    /// Call with the device idle.
    void destroy() noexcept;
    [[nodiscard]] bool ready() const noexcept { return !pipeline_.is_null(); }

    /// Place the ground for the frame recorded in `slot` — `Device::begin_frame`'s answer, whose
    /// last use of it the device has finished. `water` is the height of the water beside the
    /// ground, above its corner.
    void place(u32 slot, Vec3 eye_from_corner, f32 water = kNoWater) noexcept;
    /// What `slot`'s frame reads.
    [[nodiscard]] Vec3 placed(u32 slot) const noexcept;
    [[nodiscard]] f32 placed_water(u32 slot) const noexcept;

    /// The opaque pass's selection for a draw of the ground, in the frame placed last.
    void select(pipeline::DrawPipelineSelection& out) const noexcept;
    /// The same for a rigid draw of a mesh standing on the ground, which is how one opts in: its
    /// own material, turning into the ground's look at its foot. False, leaving `out` alone, where
    /// the table has no heights or the tier does not meet meshes; the draw is then the frame's own.
    [[nodiscard]] bool select_standing(pipeline::DrawPipelineSelection& out) const noexcept;

private:
    [[nodiscard]] Status create_layout(const pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] Status create_variant(const pipeline::FramePipelines& pipelines, const char* name,
                                        Span<const u32> spirv, rhi::ShaderModuleHandle& fragment,
                                        rhi::GraphicsPipelineHandle& out) noexcept;
    void select(rhi::GraphicsPipelineHandle pipeline,
                pipeline::DrawPipelineSelection& out) const noexcept;
    [[nodiscard]] Status create_buffer(const char* name, u64 bytes,
                                       rhi::BufferHandle& out) noexcept;
    [[nodiscard]] Status create_sets() noexcept;

    rhi::Device* device_ = nullptr;
    rhi::ShaderModuleHandle fragment_;
    rhi::ShaderModuleHandle standing_fragment_;
    rhi::DescriptorSetLayoutHandle set_layout_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle pipeline_;
    rhi::GraphicsPipelineHandle standing_pipeline_;
    rhi::BufferHandle table_;
    usize table_words_ = 0;
    bool meets_ = false;
    rhi::BufferHandle places_[rhi::kMaxFramesInFlight];
    rhi::DescriptorSetHandle sets_[rhi::kMaxFramesInFlight];
    u32 slot_ = 0;
};

}  // namespace cy::rendering::layered
