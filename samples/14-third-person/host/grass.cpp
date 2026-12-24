// SPDX-License-Identifier: MIT
// grass.cpp — the hillside's grass. See grass.h.

#include "grass.h"

#include <cy/core/math/shapes.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "breeze.h"
#include "level.h"
#include "map_format.h"

namespace sample::tps {
namespace {

namespace foliage = cy::foliage;
namespace map = sample::rts::map;
using cy::f32;
using cy::f64;
using cy::u32;
using cy::u8;
using cy::Vec3;

constexpr f32 kTick = 1.0F / 60.0F;
/// How far from a building's walls the first blade stands.
constexpr f32 kClearance = 0.2F;

/// A box on the plane, turned about +Y, that no grass grows under.
struct Footprint {
    f32 x = 0.0F;
    f32 z = 0.0F;
    f32 cos_yaw = 1.0F;
    f32 sin_yaw = 0.0F;
    f32 low_x = 0.0F;
    f32 low_z = 0.0F;
    f32 high_x = 0.0F;
    f32 high_z = 0.0F;

    [[nodiscard]] bool covers(f32 at_x, f32 at_z) const noexcept {
        const f32 dx = at_x - x;
        const f32 dz = at_z - z;
        const f32 local_x = (dx * cos_yaw) - (dz * sin_yaw);
        const f32 local_z = (dx * sin_yaw) + (dz * cos_yaw);
        return local_x > low_x - kClearance && local_x < high_x + kClearance &&
               local_z > low_z - kClearance && local_z < high_z + kClearance;
    }
};

[[nodiscard]] std::vector<Footprint> footprints(const map::MapContent& content) {
    std::vector<Footprint> out;
    for (const map::Placement& placement : content.layout.placements) {
        const map::MeshRange& mesh = content.props.meshes[placement.mesh];
        // Grass stands up against a boulder, and the pond's surface stands on nothing.
        if (placement.kind == map::PlacementKind::Water ||
            placement.kind == map::PlacementKind::Resource) {
            continue;
        }
        out.push_back({placement.position.x, placement.position.z, std::cos(placement.yaw),
                       std::sin(placement.yaw), mesh.min.x * placement.scale.x,
                       mesh.min.z * placement.scale.z, mesh.max.x * placement.scale.x,
                       mesh.max.z * placement.scale.z});
    }
    for (const LevelPiece& piece : level_pieces()) {
        out.push_back({piece.centre.x, piece.centre.z, 1.0F, 0.0F, -piece.half.x, -piece.half.z,
                       piece.half.x, piece.half.z});
    }
    return out;
}

/// The cooked level as the ground grass is laid over.
class HillsideGround final : public foliage::GrassGround {
public:
    explicit HillsideGround(const map::MapContent& content)
        : content_(&content), footprints_(footprints(content)) {
        for (const map::LayerSurface& layer : content.layers.layers) {
            grows_.push_back(layer.name == "grass" || layer.name == "meadow");
        }
    }

    [[nodiscard]] foliage::GrassGroundSample at(f64 x, f64 z) const noexcept override {
        const auto at_x = static_cast<f32>(x);
        const auto at_z = static_cast<f32>(z);
        const bool built = std::ranges::any_of(
            footprints_,
            [at_x, at_z](const Footprint& footprint) { return footprint.covers(at_x, at_z); });
        return {content_->terrain.height_at(at_x, at_z), built ? 0.0F : painted(at_x, at_z), true};
    }

private:
    /// The share of the ground at a place painted with a layer grass grows on.
    [[nodiscard]] f32 painted(f32 x, f32 z) const noexcept {
        const map::LayerSet& layers = content_->layers;
        const u32 width = layers.indices.width;
        const auto texel = [&layers, width](f32 at, f32 origin) noexcept {
            const f32 place = (at - origin) / layers.metres * static_cast<f32>(width);
            return static_cast<cy::usize>(std::clamp(place, 0.0F, static_cast<f32>(width) - 1.0F));
        };
        const cy::usize first =
            ((texel(z, layers.origin_z) * width) + texel(x, layers.origin_x)) * 4U;
        u32 share = 0;
        for (cy::usize channel = first; channel < first + 4U; ++channel) {
            const u8 layer = layers.indices.pixels[channel];
            share += layer < grows_.size() && grows_[layer] ? layers.weights.pixels[channel] : 0U;
        }
        return static_cast<f32>(share) / 255.0F;
    }

    const map::MapContent* content_;
    std::vector<Footprint> footprints_;
    std::vector<bool> grows_;
};

[[nodiscard]] foliage::InteractionBounds tread_bounds() noexcept {
    foliage::InteractionBounds bounds;
    bounds.extent_metres = 24.0F;
    bounds.trail_cells = 256;
    bounds.trail_lifetime_seconds = 12.0F;
    return bounds;
}

}  // namespace

HillsideGrass::HillsideGrass(cy::Allocator& allocator) noexcept
    : field_(allocator), interaction_(allocator, tread_bounds()), renderer_(allocator) {}

cy::Status HillsideGrass::start(cy::rhi::Device& device,
                                const cy::rendering::pipeline::FramePipelines& pipelines,
                                const map::MapContent& content, u32 ground_slot,
                                foliage::GrassTier wanted) noexcept {
    choice_ = foliage::choose_grass(wanted, device.capabilities());
    if (choice_.tier != foliage::GrassTier::Off && content.layers.layers.empty()) {
        choice_ = {foliage::GrassTier::Off, "the level was cooked without its painted layers"};
    }
    if (choice_.tier == foliage::GrassTier::Off) {
        return cy::ok();
    }
    content_ = &content;
    foliage::ClusterBounds bounds;
    bounds.min_x = static_cast<f64>(content.layout.origin_x);
    bounds.min_z = static_cast<f64>(content.layout.origin_z);
    bounds.max_x = bounds.min_x + static_cast<f64>(content.layout.size);
    bounds.max_z = bounds.min_z + static_cast<f64>(content.layout.size);
    bounds.min_y = content.terrain.height_min;
    bounds.max_y = content.terrain.height_max;
    foliage::GrassCoverRules rules;
    rules.seed = content.layout.seed;
    rules.density = 560;
    rules.water_level = content.layout.water_level;
    const HillsideGround ground(content);
    const auto cover = foliage::cover_ground(field_, foliage::ClusterId{1}, bounds, rules, ground);
    if (!cover) {
        return cy::make_unexpected(cover.error());
    }
    cover_ = *cover;

    input_.field = &field_;
    input_.interaction = &interaction_;
    input_.tier = foliage::grass_tier_settings(choice_.tier);
    input_.ground.slot = ground_slot;
    input_.ground.corner_x = bounds.min_x;
    input_.ground.corner_z = bounds.min_z;
    input_.ground.metres = content.layout.size;
    foliage::GrassRendererDescription description;
    description.max_blades = input_.tier.budget.max_blades;
    return renderer_.create(device, pipelines, description);
}

/// The hero lays the grass under the feet flat, where it stays down for a while, and pushes aside
/// what the legs brush.
cy::Status HillsideGrass::tread(const Vec3& feet) noexcept {
    const cy::world::WorldVec3d at{static_cast<f64>(feet.x), static_cast<f64>(feet.y),
                                   static_cast<f64>(feet.z)};
    if (cy::Status moved = interaction_.recentre(at); !moved) {
        return moved;
    }
    constexpr f32 kOffGround = 0.25F;
    if (feet.y < content_->terrain.height_at(feet.x, feet.z) + kOffGround) {
        foliage::InteractionPrimitive feet_down;
        feet_down.source = 1;
        feet_down.effect = foliage::InteractionEffect::Flatten;
        feet_down.position = at;
        feet_down.radius_metres = 0.42F;
        feet_down.strength = 1.0F;
        feet_down.deposits_trail = true;
        if (cy::Status added = interaction_.register_primitive(feet_down); !added) {
            return added;
        }
        foliage::InteractionPrimitive legs = feet_down;
        legs.source = 2;
        legs.effect = foliage::InteractionEffect::Bend;
        legs.radius_metres = 0.8F;
        legs.deposits_trail = false;
        if (cy::Status added = interaction_.register_primitive(legs); !added) {
            return added;
        }
    }
    const auto resolved = interaction_.resolve(kTick);
    return resolved ? cy::ok() : cy::make_unexpected(resolved.error());
}

cy::Status HillsideGrass::plan(const GrassView& view) noexcept {
    if (!on()) {
        return cy::ok();
    }
    if (cy::Status trodden = tread(view.hero_feet); !trodden) {
        return trodden;
    }
    foliage::CullView& cull = input_.view;
    cull.eye = cy::world::WorldVec3d{static_cast<f64>(view.eye.x), static_cast<f64>(view.eye.y),
                                     static_cast<f64>(view.eye.z)};
    const cy::Frustum frustum = cy::Frustum::from_view_projection(view.relative_to_clip);
    cull.plane_count = cy::Frustum::kCount;
    for (u32 plane = 0; plane < cull.plane_count; ++plane) {
        const Vec3 normal = frustum.planes[plane].normal;
        cull.planes[plane][0] = static_cast<f64>(normal.x);
        cull.planes[plane][1] = static_cast<f64>(normal.y);
        cull.planes[plane][2] = static_cast<f64>(normal.z);
        cull.planes[plane][3] =
            static_cast<f64>(frustum.planes[plane].d) - (static_cast<f64>(normal.x) * cull.eye.x) -
            (static_cast<f64>(normal.y) * cull.eye.y) - (static_cast<f64>(normal.z) * cull.eye.z);
    }
    const plants::Breeze breeze = plants::breeze_at(view.frame);
    input_.wind = breeze.wind;
    input_.time_seconds = breeze.seconds;
    const plants::Breeze before = plants::breeze_at(view.frame > 0 ? view.frame - 1 : 0);
    input_.previous_wind = before.wind;
    input_.previous_time_seconds = before.seconds;
    input_.pixel_at_one_metre =
        2.0F * std::tan(view.fov_y_radians * 0.5F) / static_cast<f32>(view.render_height);
    const auto started = std::chrono::steady_clock::now();
    cy::Status planned = renderer_.plan(input_);
    plan_ms_ =
        std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - started).count();
    return planned;
}

cy::Status HillsideGrass::prepare(cy::rendering::RenderGraph& graph, u32 slot) noexcept {
    const auto started = std::chrono::steady_clock::now();
    if (cy::Status uploaded = renderer_.upload(slot, input_); !uploaded) {
        return uploaded;
    }
    plan_ms_ +=
        std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - started).count();
    return renderer_.declare(graph);
}

void HillsideGrass::count() noexcept {
    const foliage::GrassDeviceReport& drew = renderer_.device_report();
    if (!on() || !drew.timed) {
        return;
    }
    const u32 blades = drew.near_blades + drew.far_blades;
    totals_.frames += 1;
    totals_.blades += blades;
    totals_.most_blades = std::max(totals_.most_blades, blades);
    totals_.over_budget += renderer_.planned().patches_over_budget > 0 ? 1U : 0U;
    totals_.plan_ms += plan_ms_;
    totals_.expand_ms += drew.expand_ms;
    totals_.prepass_ms += drew.prepass_ms;
    totals_.opaque_ms += drew.opaque_ms;
}

void HillsideGrass::print() const noexcept {
    const f64 frames = static_cast<f64>(std::max<cy::u64>(totals_.frames, 1));
    std::printf(
        "tps render grass tier=%s path=%s reason=\"%s\" patches=%u bytes=%llu blades=%.0f "
        "most_blades=%u ceiling=%u ceiling_frames=%llu plan_ms=%.3f expand_ms=%.3f prepass_ms=%.3f "
        "opaque_ms=%.3f\n",
        foliage::grass_tier_name(choice_.tier),
        choice_.tier == foliage::GrassTier::Off ? "none" : "compute",
        choice_.reason != nullptr ? choice_.reason : "", cover_.patches,
        static_cast<unsigned long long>(field_.bytes()), static_cast<f64>(totals_.blades) / frames,
        totals_.most_blades,
        choice_.tier == foliage::GrassTier::Off ? 0U : input_.tier.budget.max_blades,
        static_cast<unsigned long long>(totals_.over_budget), totals_.plan_ms / frames,
        totals_.expand_ms / frames, totals_.prepass_ms / frames, totals_.opaque_ms / frames);
}

}  // namespace sample::tps
