// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_GRASS_H
#define CY_SAMPLE_THIRD_PERSON_GRASS_H
// grass.h — the hillside's grass: `cy::foliage`'s patches laid where the level is painted with
// grass or meadow, expanded and drawn on the device by `foliage::GrassRenderer`, and trodden by the
// hero.
//
// None grows on the roads, the rock, the shore or the courtyard's stone — the layer map says so —
// nor under the kit's buildings, on slopes past thirty-eight degrees, or below the pond's surface.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/foliage/grass_cover.h>
#include <cy/foliage/grass_renderer.h>
#include <cy/foliage/interaction.h>
#include <cy/rendering/pipeline/frame_pipelines.h>

namespace sample::rts::map {
struct MapContent;
}

namespace sample::tps {

/// What one frame shows the grass.
struct GrassView {
    cy::Vec3 eye{0.0F, 0.0F, 0.0F};
    /// Camera-relative to clip, for the frustum's planes.
    cy::Mat4 relative_to_clip = cy::Mat4::identity();
    cy::f32 fov_y_radians = 1.0F;
    cy::u32 render_height = 1080;
    /// The run's own frame number: the wind is a function of it, so two runs draw one picture.
    cy::u64 frame = 0;
    cy::Vec3 hero_feet{0.0F, 0.0F, 0.0F};
};

/// The run's grass in numbers, over the frames `count` was called for.
struct GrassTotals {
    cy::u64 frames = 0;
    cy::u64 blades = 0;
    cy::u32 most_blades = 0;
    /// Frames whose plan the ceiling stopped.
    cy::u64 over_budget = 0;
    /// Planning the view and writing its patches, on the CPU.
    cy::f64 plan_ms = 0.0;
    cy::f64 expand_ms = 0.0;
    cy::f64 prepass_ms = 0.0;
    cy::f64 opaque_ms = 0.0;
};

class HillsideGrass {
public:
    explicit HillsideGrass(cy::Allocator& allocator) noexcept;

    /// Lay the patches and make the renderer. A device that cannot draw grass is not an error: the
    /// tier becomes Off and `print` says why.
    [[nodiscard]] cy::Status start(cy::rhi::Device& device,
                                   const cy::rendering::pipeline::FramePipelines& pipelines,
                                   const sample::rts::map::MapContent& content, cy::u32 ground_slot,
                                   cy::foliage::GrassTier wanted) noexcept;
    void destroy() noexcept { renderer_.destroy(); }
    [[nodiscard]] bool on() const noexcept { return renderer_.ready(); }

    /// Tread the hero's path and plan the view: nothing the device reads is written.
    [[nodiscard]] cy::Status plan(const GrassView& view) noexcept;
    /// Upload the last plan and declare the expansion.
    [[nodiscard]] cy::Status prepare(cy::rendering::RenderGraph& graph, cy::u32 slot) noexcept;
    [[nodiscard]] cy::foliage::GrassRenderer& renderer() noexcept { return renderer_; }

    /// Add the last finished frame to the totals.
    void count() noexcept;
    void print() const noexcept;

private:
    [[nodiscard]] cy::Status tread(const cy::Vec3& feet) noexcept;

    cy::foliage::GrassField field_;
    cy::foliage::InteractionField interaction_;
    cy::foliage::GrassRenderer renderer_;
    const sample::rts::map::MapContent* content_ = nullptr;
    cy::foliage::GrassChoice choice_;
    cy::foliage::GrassFrameInput input_;
    cy::foliage::GrassCoverReport cover_;
    GrassTotals totals_;
    cy::f64 plan_ms_ = 0.0;
};

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_GRASS_H
