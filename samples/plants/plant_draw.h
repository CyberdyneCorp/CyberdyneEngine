// SPDX-License-Identifier: MIT
// plant_draw.h — a cooked plant set drawn in a sample game's forward frame.
//
// The game owns the frame, its material table, its vertex streams and its instances. This owns
// what a plant needs of them that a rigid mesh does not: its materials and pipelines, its levels
// and which of them a frame draws, its draws' identities, and the wind.
//
//     load              the set, before the frame is sized: `material_count` slots are wanted
//     create            the materials, once the set's images are resident, and the pipelines
//     append            a species' geometry into the game's streams, a `Mesh` a shape
//     choose_draws      a visible plant's draws for this frame
//     place_wind        the air, once a frame
//     select            the pipeline a plant's draw is made with

#pragma once

#include <cy/rendering/culling/lod.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/pipeline/frame_recorder.h>

#include <string>
#include <vector>

#include "plant_set.h"

namespace sample::plants {

/// What a map's species is drawn as, and how it stands in the wind.
struct Kind {
    const char* species;
    const char* plant;
    cy::Vec3 leaf_colour;
    /// The light a leaf lets through, a channel at a time.
    cy::Vec3 transmission;
    cy::rendering::foliage::WindResponse wind;
};

/// Null for a species drawn as the map kit's mesh: the boulders.
[[nodiscard]] const Kind* kind_of(const std::string& species) noexcept;

struct DrawPart {
    cy::u32 first_index = 0;
    cy::u32 index_count = 0;
    /// A slot in the frame's material table.
    cy::u32 material = 0;
    /// Cut out, and seen from both sides.
    bool leaf = false;
};

/// One shape of a species, all its levels in one mesh.
struct Mesh {
    cy::i32 vertex_offset = 0;
    /// Every level's parts, a level after another; `level_parts` is where each begins, with the end
    /// after the last.
    std::vector<DrawPart> parts;
    std::vector<cy::u32> level_parts;
    std::vector<cy::render::MeshLod> chain;
    cy::Vec3 low{0.0F, 0.0F, 0.0F};
    cy::Vec3 high{0.0F, 0.0F, 0.0F};
    /// Its first draw identity, one for each of its parts and then one for each as a caster. The
    /// draws of one part of one shape are then neighbours in the sorted list, and the recorder
    /// draws them instanced.
    cy::u32 first_identity = 0;
};

/// The game's vertex streams and its indices.
struct Streams {
    std::vector<cy::Vec3>* positions;
    std::vector<cy::u16>* normals;
    std::vector<cy::Vec2>* uvs;
    /// Height and radius on the plant: the frame's lightmap-coordinate stream.
    std::vector<cy::Vec2>* places;
    std::vector<cy::u32>* indices;
};

/// How finely the plants are drawn.
struct Detail {
    /// What the screen coverage a level is chosen by is multiplied by: less is coarser, sooner.
    cy::f32 coverage_scale = 1.0F;
    /// Levels coarser than the one on screen that a plant casts its shadow with.
    cy::u32 shadow_coarser = 1;
    /// The coarsest level in the picture, whatever the distance. The last is upright cards, which
    /// from overhead are a star: a camera that looks down stops at the one before. A caster has no
    /// such limit.
    cy::u32 coarsest = ~0U;
};

/// Whether a plant is in the picture, and whether its shadow is in the sun's map.
struct Sight {
    bool on_screen = true;
    bool casts = true;
};

/// `mesh`'s draws at the level it covers the screen for, in the picture and in the sun's map.
/// `level` is the plant's own, kept between frames, and zero before the first.
void choose_draws(const Mesh& mesh, cy::f32 coverage, Sight sight, const Detail& detail,
                  cy::u32& level, std::vector<cy::rendering::DrawSurface>& out);

/// The scale at which a plant from `low` to `high` is as tall as another mesh and covers as much
/// ground as its bounds do: its height apart from its breadth.
[[nodiscard]] cy::Vec3 scale_to_fill(cy::Vec3 low, cy::Vec3 high, cy::Vec3 other_low,
                                     cy::Vec3 other_high) noexcept;

class PlantDraw {
public:
    [[nodiscard]] cy::Status load(const std::string& path);
    [[nodiscard]] const PlantSet& set() const noexcept { return set_; }
    [[nodiscard]] cy::u32 material_count() const noexcept;
    /// The cooked species a map's `species` is drawn as, or null.
    [[nodiscard]] const Species* drawn_as(const std::string& species) const noexcept;

    /// `images` are the table slots of `set().images`, in their order.
    [[nodiscard]] cy::Status create(cy::rhi::Device& device,
                                    const cy::rendering::pipeline::FramePipelines& pipelines,
                                    const cy::rendering::MaterialProgram& program,
                                    cy::rendering::MaterialTable& table,
                                    cy::Span<const cy::u32> images) noexcept;
    /// Whether `device` can draw plants. A game without them draws its map kit's meshes.
    [[nodiscard]] static bool supported(const cy::rhi::Device& device) noexcept {
        return cy::rendering::foliage::FoliageSurface::supported(device);
    }
    /// Call with the device idle.
    void destroy() noexcept { surface_.destroy(); }

    /// The shapes of what `species` is drawn as, appended to `streams`.
    [[nodiscard]] std::vector<Mesh> append(const std::string& species, const Streams& streams);

    /// The air at `frame`, for the frame recorded in `slot`.
    void place_wind(cy::u32 slot, cy::u64 frame) noexcept;

    [[nodiscard]] bool select(cy::rendering::pipeline::FramePipelineKind kind, bool leaf,
                              cy::rendering::pipeline::DrawPipelineSelection& out) const noexcept {
        return surface_.select(kind, leaf, out);
    }

private:
    [[nodiscard]] Mesh make_mesh(const Species& species, const Shape& shape,
                                 cy::Span<const cy::u32> materials, cy::i32 vertex_offset,
                                 const Streams& streams);

    PlantSet set_;
    /// The material slots of each of the set's species, zero until `create`.
    std::vector<std::vector<cy::u32>> materials_;
    cy::rendering::foliage::FoliageSurface surface_;
    cy::u32 next_identity_ = 0x4000U;
};

}  // namespace sample::plants
