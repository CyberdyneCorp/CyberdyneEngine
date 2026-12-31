// SPDX-License-Identifier: MIT
#pragma once
// The viewport's painted foliage: `editor::FoliagePreview`'s plants and grass, drawn as the games
// draw theirs — the cooked plants through `cy::rendering-foliage-surface` and the grass through
// `cy::foliage-grass`.
//
// The plants' vertices are in the frame's own streams, after its meshes, and their rows after its
// instances. Nothing here is loaded until a plant is painted.

#include "authored_wind.h"

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/memory/array.h>
#include <cy/foliage/grass_renderer.h>
#include <cy/foliage/painting.h>
#include <cy/rendering/culling/lod.h>
#include <cy/rendering/culling/spatial.h>
#include <cy/rendering/foliage_surface/foliage_surface.h>
#include <cy/rendering/forward/draw_list.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/pipeline/frame_bindings.h>
#include <cy/rendering/pipeline/frame_recorder.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/servers/render/server.h>

#include <plant_look.h>
#include <plant_set.h>

#include <string>
#include <vector>

namespace cy::sample::editor_window {

/// What the last frame drew of what is painted.
struct FoliageDrawn {
    /// Plants painted, of species this viewport has.
    u32 plants = 0;
    /// Placed in the frame: near enough to see, and the nearest when the frame holds no more.
    u32 placed = 0;
    /// Near enough to see, and left out for want of room.
    u32 over_capacity = 0;
    u32 grass_patches = 0;
};

/// The frame's vertex streams, appended to.
struct PlantStreams {
    Array<f32>* positions = nullptr;
    Array<u16>* normals = nullptr;
    Array<f32>* uvs = nullptr;
    /// Where each vertex is on its plant, in the lightmap-coordinate stream.
    Array<f32>* places = nullptr;
    Array<u32>* indices = nullptr;
};

/// The frame's tables a plant's materials and textures go into.
struct PlantTables {
    render::RenderServer* server = nullptr;
    rendering::pipeline::MaterialTextureTable* textures = nullptr;
    rendering::MaterialTable* materials = nullptr;
    const rendering::MaterialProgram* program = nullptr;
    const rendering::pipeline::FramePipelines* pipelines = nullptr;
    /// Material slots kept for the plants.
    u32 first_material = 0;
    u32 material_count = 0;
    /// The frame binds its own textures from here up.
    u32 texture_limit = 0;
};

/// Where the frame looks from.
struct FoliageView {
    Vec3 eye;
    Frustum frustum;
    Mat4 relative_to_clip = Mat4::identity();
    f32 fov_y_radians = 1.0F;
    u32 height = 1080;
    f32 seconds = 0.0F;
    /// Now and in the frame before.
    Vec3 wind = kWorldWind;
    Vec3 previous_wind = kWorldWind;
};

class PaintedPlants {
public:
    /// The rows a frame keeps for plants.
    static constexpr u32 kCapacity = 6144;

    PaintedPlants(Allocator& allocator, rhi::Device& device, const PlantTables& tables) noexcept;
    /// Call with the device idle.
    ~PaintedPlants();
    PaintedPlants(const PaintedPlants&) = delete;
    PaintedPlants& operator=(const PaintedPlants&) = delete;

    /// Read the cooked plants from `path` instead of looking for them. Before the first `set`.
    void set_file(std::string path) { file_ = std::move(path); }

    /// What is painted, or null for nothing; read until the next call. True when the plants were
    /// loaded by this call, and the frame's streams have to be uploaded with them.
    [[nodiscard]] bool set(const foliage::PaintedFoliage* painted,
                           Span<const std::string> keys) noexcept;
    [[nodiscard]] bool loaded() const noexcept { return surface_.ready(); }

    /// The plants' vertices and indices, after whatever the streams hold.
    [[nodiscard]] Status append(const PlantStreams& streams) noexcept;

    /// Places the plants in `index` and `rows`, whose next row is `first_row`, on the terrain that
    /// `terrain` places. A plant's row changes as others come within reach; its entry in
    /// `identities`, which is parallel to `rows`, does not.
    [[nodiscard]] Status place(const FoliageView& view, const Mat4& terrain, u32 first_row,
                               rendering::SpatialIndex& index,
                               Array<rendering::pipeline::InstanceTransform>& rows,
                               Array<u64>& identities) noexcept;
    /// The air and the grass of the frame recorded in `slot`, before its graph is built.
    [[nodiscard]] Status prepare(u32 slot, const FoliageView& view, const Mat4& terrain,
                                 rendering::pipeline::FrameRecorder& recorder) noexcept;
    [[nodiscard]] Status declare(rendering::RenderGraph& graph) noexcept;
    /// What the depth and opaque passes read of the grass.
    [[nodiscard]] Span<const rendering::FrameResourceRead> reads() const noexcept;
    /// The draw whose lighting record the grass is lit by: any of the terrain's.
    void light_grass_as(u32 draw) noexcept { grass_.set_receiver(draw); }
    [[nodiscard]] bool grass_grows() const noexcept { return grass_grows_; }

    [[nodiscard]] bool owns(u32 row) const noexcept {
        return row >= first_row_ && row - first_row_ < placed_.size();
    }
    [[nodiscard]] Span<const rendering::DrawSurface> surfaces(
        const rendering::VisibleInstance& visible) noexcept;
    [[nodiscard]] bool geometry(const render::DrawItem& item, rhi::BufferHandle indices,
                                rendering::pipeline::DrawGeometry& out) const noexcept;
    [[nodiscard]] bool select(rendering::pipeline::FramePipelineKind kind,
                              const render::DrawItem& item,
                              rendering::pipeline::DrawPipelineSelection& out) const noexcept;

    [[nodiscard]] const FoliageDrawn& drawn() const noexcept { return drawn_; }
    /// Round every plant placed.
    [[nodiscard]] const Aabb& bounds() const noexcept { return bounds_; }
    /// Changes with what is painted.
    [[nodiscard]] u64 signature() const noexcept { return revision_; }

private:
    struct Part {
        u32 material = 0;
        u32 first_index = 0;
        u32 index_count = 0;
        bool leaf = false;
    };
    /// One shape of one species, every level of it.
    struct Model {
        u32 species = 0;
        /// In the draws' order: a part of the picture's, then the same part of the shadow map's.
        u32 first_identity = 0;
        i32 vertex_offset = 0;
        Aabb bounds;
        std::vector<Part> parts;
        std::vector<render::MeshLod> chain;
        /// Where each level's parts begin, and the last's end.
        std::vector<u32> level_parts;
    };
    struct Standing {
        u32 model = 0;
        Mat4 world = Mat4::identity();
        Aabb bounds;
        f32 radius = 0.0F;
        f32 wind_phase = 0.0F;
        /// The level drawn last frame.
        u32 level = rendering::kInvalidLod;
    };

    [[nodiscard]] Status load() noexcept;
    [[nodiscard]] Status load_textures(std::vector<u32>& slots) noexcept;
    [[nodiscard]] Status load_materials(Span<const u32> textures) noexcept;
    [[nodiscard]] Status set_material(u32 slot, const ::sample::plants::PlantLook& look,
                                      const ::sample::plants::Material& material,
                                      Span<const u32> textures) const noexcept;
    void build_models() noexcept;
    void stand(const Mat4& terrain) noexcept;
    void stand_cluster(const foliage::PaintedFoliage::Cluster& cluster,
                       const std::vector<u32>& first_model, const Mat4& terrain) noexcept;
    /// The rows of `standing_` the frame draws, into `placed_`.
    void choose(Vec3 eye) noexcept;
    void add_surfaces(const Model& model, u32 level, u32 fade, bool shadow) noexcept;
    void report(const char* what, const char* why) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    PlantTables tables_;

    const foliage::PaintedFoliage* painted_ = nullptr;
    std::vector<std::string> keys_;
    u64 revision_ = 0;
    bool refused_ = false;
    /// Each problem is said once.
    std::vector<std::string> reported_;

    std::string file_;
    ::sample::plants::PlantSet set_;
    std::vector<u32> first_material_;
    std::vector<Model> models_;
    /// Where the plants' indices begin in the frame's.
    u32 appended_at_ = 0;
    std::vector<render::TextureHandle> textures_;
    rendering::foliage::FoliageSurface surface_;

    /// What `standing_` was made from.
    u64 stood_revision_ = ~u64{0};
    Mat4 stood_on_ = Mat4::identity();
    std::vector<Standing> standing_;
    std::vector<u32> placed_;
    u32 first_row_ = 0;
    FoliageView view_;
    Aabb bounds_ = Aabb::empty();
    std::vector<rendering::DrawSurface> surfaces_;

    foliage::GrassRenderer grass_;
    foliage::GrassFrameInput grass_input_;
    bool grass_grows_ = false;
    bool grass_refused_ = false;
    FoliageDrawn drawn_;
};

}  // namespace cy::sample::editor_window
