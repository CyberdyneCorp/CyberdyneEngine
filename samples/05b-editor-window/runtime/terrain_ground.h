// SPDX-License-Identifier: MIT
#pragma once
// The editor's terrain drawn from its painted layers, in the authored frame's opaque pass.
//
// The surface is `cy/layered_surface.slang`'s and the pipeline is
// `rendering::layered::LayeredGround`, the two the RTS map's ground is drawn with: nothing here
// blends a layer. This turns what the editor holds into what they read:
//
//   the layer map   the texels the engine evaluated (`terrain::RegionSnapshot::texels`), one a
//   quad,
//                   as the two textures the shader fetches: layer indices, and their weights
//   the layers      layer 0, the unpainted base, then the document's in its own order, each a
//   colour
//                   or a texture (`GroundLook`)
//
// A frame that cannot draw the layers draws the terrain's own material, as it always did, and says
// why once.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/layered_ground/layered_ground.h>
#include <cy/rendering/layered_surface/layered_surface.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/servers/render/server.h>
#include <cy/terrain/region.h>

#include <memory>
#include <string>
#include <vector>

namespace cy::sample::editor_window {

/// What one layer looks like, from the material the document gives it.
struct GroundLook {
    /// Linear. The whole colour without a texture, and a tint over one.
    Vec3 colour{1.0F, 1.0F, 1.0F};
    /// A PNG on disk. A `*_albedo.png` brings the `*_normal.png` and `*_data.png` beside it.
    std::string image;
    /// A resident colour texture, when `image` is empty.
    rhi::BindlessIndex texture = rhi::kInvalidBindlessIndex;
    /// `colour` is what the image averages to, and not what it is multiplied by.
    bool colour_is_average = false;
    /// Metres one repeat of the texture covers.
    f32 metres = 3.0F;
    /// The texture has a direction, which the ground must not vary.
    bool keeps_pattern = false;
};

/// The colour of a layer whose material says none: `order` counts from zero. The same tints the
/// Terrain panel's map draws, so a layer is one colour in both.
[[nodiscard]] Vec3 unassigned_layer_colour(u32 order) noexcept;
/// The unpainted ground's: neutral, so a painted layer reads against it.
[[nodiscard]] Vec3 base_layer_colour() noexcept;

class TerrainGround {
public:
    /// `slot_limit` is the first texture slot the frame keeps for itself.
    TerrainGround(Allocator& allocator, rhi::Device& device, render::RenderServer& server,
                  rendering::pipeline::MaterialTextureTable& textures,
                  const rendering::pipeline::FramePipelines& pipelines, u32 slot_limit) noexcept;
    ~TerrainGround();
    TerrainGround(const TerrainGround&) = delete;
    TerrainGround& operator=(const TerrainGround&) = delete;

    /// Take the region's texels as the layer map, over `metres` along an edge. Waits for the
    /// device, because the map before it is released.
    [[nodiscard]] Status set_region(const terrain::RegionSnapshot& snapshot, f32 metres) noexcept;
    /// Whether a layer map over `metres` along an edge is on the device.
    [[nodiscard]] bool covers(f32 metres) const noexcept {
        return map_edge_ != 0 && metres_ == metres;
    }
    /// The layers for the next frames, the base first. Does nothing when they have not changed,
    /// and waits for the device otherwise. False when the ground cannot be drawn from its layers.
    [[nodiscard]] bool set_layers(Span<const GroundLook> looks) noexcept;

    void set_tier(rendering::layered::GroundTier tier) noexcept;
    /// The tier the next frame draws, `Baked` for the terrain's own material, and why it is not the
    /// one asked for (null when it is).
    [[nodiscard]] const rendering::layered::GroundChoice& drawn() const noexcept { return drawn_; }
    /// Draw the terrain's own material until the next `set_layers`, for a reason of the caller's.
    void refuse(const char* reason) noexcept;

    /// How many layers' textures have been sent to the device. Painting sends none.
    [[nodiscard]] u32 texture_uploads() const noexcept { return texture_uploads_; }
    /// The bytes of every layer texture on the device, all their levels.
    [[nodiscard]] u64 texture_bytes() const noexcept { return texture_bytes_; }
    /// Send layers as a device that samples no BC5 or BC7 takes them, from the next one read.
    void set_uncompressed(bool uncompressed) noexcept { uncompressed_ = uncompressed; }

    /// Where the image a plain colour is varied by is found, instead of the installed materials'.
    void set_content_root(std::string root) { content_root_ = std::move(root); }

    /// `water` is the height of the water beside the terrain, above its corner.
    void place(u32 slot, Vec3 eye_from_corner, f32 water) noexcept {
        ground_.place(slot, eye_from_corner, water);
    }
    void select(rendering::pipeline::DrawPipelineSelection& out) const noexcept {
        ground_.select(out);
    }
    /// Changes when what the ground shades with does: the frame's temporal history is cut by it.
    [[nodiscard]] u64 signature() const noexcept { return signature_; }

private:
    /// One layer's textures: colour, normal, and roughness with occlusion and height.
    struct LayerTextures {
        std::string image;
        /// The image's mean colour, linear.
        Vec3 mean;
        render::TextureHandle colour;
        render::TextureHandle normal;
        render::TextureHandle data;
    };

    [[nodiscard]] Expected<const LayerTextures*, Error> textures_of(const std::string& image,
                                                                    bool grain) noexcept;
    /// One image as the device takes it: its bytes, level zero first.
    struct Pixels {
        const char* name = "";
        Span<const u8> bytes;
        u32 width = 0;
        u32 height = 0;
        u32 mips = 1;
        render::TextureFormat format = render::TextureFormat::Rgba8Unorm;
    };
    [[nodiscard]] Expected<render::TextureHandle, Error> upload(const Pixels& pixels) noexcept;
    void release(LayerTextures& layer) noexcept;
    [[nodiscard]] Status build(Span<const GroundLook> looks) noexcept;
    /// Say once that a layer's image cannot be drawn. A stroke builds the layers again each time.
    void report_image(const std::string& image, const char* why) noexcept;
    [[nodiscard]] Expected<rendering::layered::SurfaceLayer, Error> layer_of(
        const GroundLook& look) noexcept;
    void release(render::TextureHandle& texture) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    render::RenderServer* server_;
    rendering::pipeline::MaterialTextureTable* textures_;
    const rendering::pipeline::FramePipelines* pipelines_;
    u32 slot_limit_;

    rendering::layered::LayeredGround ground_;
    rendering::layered::GroundTier wanted_ = rendering::layered::GroundTier::High;
    rendering::layered::GroundChoice drawn_;
    std::vector<LayerTextures> layer_textures_;
    std::vector<std::string> reported_images_;
    /// Reads and compresses a layer's images. Asked for by the first that has any.
    std::shared_ptr<jobs::JobSystem> workers_;
    u32 texture_uploads_ = 0;
    u64 texture_bytes_ = 0;
    bool uncompressed_ = false;
    std::string content_root_;
    render::TextureHandle indices_;
    render::TextureHandle weights_;
    u32 map_edge_ = 0;
    f32 metres_ = 0.0F;
    /// What the table was built from, so an unchanged frame builds nothing.
    u64 built_from_ = 0;
    u64 map_generation_ = 0;
    u64 signature_ = 0;
    const char* reported_ = nullptr;
};

}  // namespace cy::sample::editor_window
