// SPDX-License-Identifier: MIT
#include <cy/rendering/pipeline/lamp_shadows.h>

#include <cy/core/math/scalar.h>
#include <cy/core/memory/hash.h>
#include <cy/rendering/lighting/lights.h>

#include <algorithm>
#include <bit>
#include <numbers>

namespace cy::rendering::pipeline {
namespace {

/// How much more than the one it puts out a lamp has to matter, and than one with larger tiles to
/// get them. Two lamps as far from the eye as each other must not take turns.
constexpr f32 kMattersMore = 1.3F;
/// A lamp whose light does not reach the picture matters this much of what it would.
constexpr f32 kUnseen = 0.1F;
/// Seconds a shadow takes to go or to come.
constexpr f32 kFadeSeconds = 0.5F;

/// The axes of a face: right, up and along. Right is the wrong way round: `spot_shadow_of` says
/// why a map is mirrored.
struct FaceAxes {
    Vec3 right;
    Vec3 up;
    Vec3 along;
};

/// How deep in a cube's face its corner is, for one metre from the middle of the cube.
constexpr f32 kCornerDepth = std::numbers::inv_sqrt3_v<f32>;

[[nodiscard]] FaceAxes face_axes(u32 face) noexcept {
    const f32 sign = (face & 1U) == 0U ? 1.0F : -1.0F;
    Vec3 along{sign, 0.0F, 0.0F};
    if (face >= 4U) {
        along = Vec3{0.0F, 0.0F, sign};
    } else if (face >= 2U) {
        along = Vec3{0.0F, sign, 0.0F};
    }
    const Vec3 up = face == 2U || face == 3U ? Vec3{0.0F, 0.0F, 1.0F} : Vec3{0.0F, 1.0F, 0.0F};
    return {cross(up, along), up, along};
}

[[nodiscard]] Vec4 row_about(Vec3 axis, f32 scale, Vec3 origin) noexcept {
    return Vec4{axis.x * scale, axis.y * scale, axis.z * scale, -dot(axis, origin) * scale};
}

[[nodiscard]] Mat4 from_rows(Vec4 r0, Vec4 r1, Vec4 r2, Vec4 r3) noexcept {
    return Mat4::from_columns(Vec4{r0.x, r1.x, r2.x, r3.x}, Vec4{r0.y, r1.y, r2.y, r3.y},
                              Vec4{r0.z, r1.z, r2.z, r3.z}, Vec4{r0.w, r1.w, r2.w, r3.w});
}

[[nodiscard]] u64 content_of(const void* data, usize size) noexcept {
    return hash_bytes(data, size, 1U);
}

[[nodiscard]] f32 size_of(const render::LightDescription& light) noexcept {
    return light.source_width;
}

[[nodiscard]] bool meets(Span<const Aabb> boxes, const Frustum& frustum) noexcept {
    return std::ranges::any_of(boxes,
                               [&frustum](const Aabb& box) { return frustum.intersects(box); });
}

[[nodiscard]] bool before(const Caster& a, const Caster& b) noexcept {
    return a.key != b.key ? a.key < b.key : a.content < b.content;
}
[[nodiscard]] bool same(const Caster& a, const Caster& b) noexcept {
    return a.key == b.key && a.content == b.content;
}

}  // namespace

bool casts_lamp_shadow(const render::LightDescription& light) noexcept {
    return light.kind == render::LightKind::Point && light.casts_shadow && size_of(light) > 0.0F &&
           light.mobility != render::LightMobility::Static && light.intensity > 0.0F &&
           light.range > kLampShadowNear * 2.0F;
}

Status lamps_without_map(Span<const render::LightDescription> lights, const Frustum& view,
                         Span<const LampShadow> placed, Array<u32>& out) noexcept {
    out.clear();
    usize next = 0;
    for (u32 index = 0; index < lights.size(); ++index) {
        // Both lists are in the order of the lights.
        if (next < placed.size() && placed[next].light == index) {
            ++next;
            continue;
        }
        const render::LightDescription& light = lights[index];
        if (!casts_lamp_shadow(light) ||
            !view.intersects(Sphere{light.transform.translation, light.range})) {
            continue;
        }
        if (Status added = out.push_back(index); !added) {
            return added;
        }
    }
    return ok();
}

Mat4 lamp_face_clip(Vec3 origin, f32 range, u32 face) noexcept {
    const FaceAxes axes = face_axes(face);
    constexpr f32 focal = 1.0F - (2.0F * kLampShadowGuard);
    const f32 depth = kLampShadowNear / (range - kLampShadowNear);
    // Reversed Z: 1 at the near plane and 0 at the lamp's range.
    Vec4 toward = row_about(axes.along, -depth, origin);
    toward.w += depth * range;
    return from_rows(row_about(axes.right, focal, origin), row_about(axes.up, focal, origin),
                     toward, row_about(axes.along, 1.0F, origin));
}

// --- What changed
// ---------------------------------------------------------------------------------

void CasterWatch::begin() noexcept {
    std::swap(now_, before_);
    now_.clear();
    changed_.clear();
    restless_.clear();
}

Status CasterWatch::add(const Caster& caster) noexcept {
    if (caster.restless) {
        if (Status kept = restless_.push_back(caster.bounds); !kept) {
            return kept;
        }
    }
    return now_.push_back(caster);
}

Status CasterWatch::note(const Caster& caster) noexcept {
    return caster.bounds.is_empty() ? ok() : changed_.push_back(caster.bounds);
}

Status CasterWatch::finish() noexcept {
    // The same things in the same order, as a rule: only what differs is looked for.
    const usize shared = math::min(now_.size(), before_.size());
    usize first = 0;
    while (first < shared && same(now_[first], before_[first])) {
        ++first;
    }
    if (first == now_.size() && first == before_.size()) {
        return ok();
    }
    came_.clear();
    went_.clear();
    if (Status kept = came_.append(now_.span().subspan(first)); !kept) {
        return kept;
    }
    if (Status kept = went_.append(before_.span().subspan(first)); !kept) {
        return kept;
    }
    std::ranges::sort(came_, before);
    std::ranges::sort(went_, before);
    usize a = 0;
    usize b = 0;
    while (a < came_.size() || b < went_.size()) {
        const bool both = a < came_.size() && b < went_.size();
        if (both && same(came_[a], went_[b])) {
            ++a;
            ++b;
            continue;
        }
        const bool gone = both ? before(went_[b], came_[a]) : b < went_.size();
        if (Status noted = note(gone ? went_[b] : came_[a]); !noted) {
            return noted;
        }
        (gone ? b : a) += 1;
    }
    return ok();
}

// --- Who has a cell
// -------------------------------------------------------------------------------

void LampShadowMaps::set_cells(u32 cells) noexcept {
    if (cells != cells_) {
        cells_ = math::min(cells, kMaxLampShadows);
        for (u32 cell = cells_; cell < kMaxLampShadows; ++cell) {
            owners_[cell] = {};
        }
        forget();
    }
}

void LampShadowMaps::forget() noexcept {
    for (Tile& tile : tiles_) {
        tile = {};
    }
    holds_ = false;
}

Status LampShadowMaps::rank(Span<const render::LightDescription> lights,
                            const ShadowMoment& moment) noexcept {
    ranked_.clear();
    for (u32 index = 0; index < lights.size(); ++index) {
        const render::LightDescription& light = lights[index];
        if (!casts_lamp_shadow(light)) {
            continue;
        }
        Ranked lamp;
        lamp.light = index;
        lamp.seen = moment.view.intersects(Sphere{light.transform.translation, light.range});
        lamp.rank =
            light_importance(light, moment.eye, light.intensity) * (lamp.seen ? 1.0F : kUnseen);
        if (Status kept = ranked_.push_back(lamp); !kept) {
            return kept;
        }
    }
    return ok();
}

void LampShadowMaps::keep_owners(Span<const render::LightDescription> lights) noexcept {
    for (Owner& owner : owners_) {
        if (!owner.taken) {
            continue;
        }
        auto* const found = std::ranges::find_if(ranked_, [&](const Ranked& lamp) {
            return !lamp.placed && lights[lamp.light].stable_id == owner.light;
        });
        if (found == ranked_.end()) {
            owner = {};
            continue;
        }
        found->placed = true;
        owner.rank = found->rank;
        owner.index = found->light;
    }
}

void LampShadowMaps::place_newcomers(Span<const render::LightDescription> lights,
                                     const ShadowMoment& moment) noexcept {
    for (u32 cell = 0; cell < cells_; ++cell) {
        if (owners_[cell].taken) {
            continue;
        }
        // The one that matters most, and of equals the first in the list.
        Ranked* best = nullptr;
        for (Ranked& lamp : ranked_) {
            if (!lamp.placed && (best == nullptr || lamp.rank > best->rank)) {
                best = &lamp;
            }
        }
        if (best == nullptr) {
            return;
        }
        best->placed = true;
        Owner& owner = owners_[cell];
        // Only where a lamp shone without its shadow in the frame before is there one to fade in.
        const bool shone = holds_ && !moment.cut && best->seen && ranked_.size() > cells_;
        owner = {lights[best->light].stable_id, true,       false, best->rank,
                 shone ? 0.0F : 1.0F,           best->light};
    }
}

void LampShadowMaps::put_out_the_least(const ShadowMoment& moment) noexcept {
    const Span<Owner> cells{owners_, cells_};
    if (!std::ranges::all_of(cells, &Owner::taken)) {
        // There is room: nobody has to go, nor goes on going.
        for (Owner& owner : cells) {
            owner.leaving = false;
        }
        return;
    }
    const Ranked* best = nullptr;
    for (const Ranked& lamp : ranked_) {
        if (!lamp.placed && (best == nullptr || lamp.rank > best->rank)) {
            best = &lamp;
        }
    }
    Owner* least = nullptr;
    for (Owner& owner : owners_) {
        if (owner.taken && (least == nullptr || owner.rank < least->rank)) {
            least = &owner;
        }
    }
    for (Owner& owner : owners_) {
        // One at a time, and not one that has come to matter again.
        owner.leaving = &owner == least && best != nullptr &&
                        best->rank > least->rank * (owner.leaving ? 1.0F : kMattersMore);
    }
    const bool at_once = moment.cut || !holds_;
    if (least != nullptr && least->leaving && (at_once || least->strength <= 0.0F)) {
        *least = {};
    }
}

void LampShadowMaps::trade_sizes() noexcept {
    Owner* large = nullptr;
    Owner* small = nullptr;
    for (u32 cell = 0; cell < cells_; ++cell) {
        Owner& owner = owners_[cell];
        if (!owner.taken) {
            continue;
        }
        if (cell < kLargeLampCells) {
            large = large == nullptr || owner.rank < large->rank ? &owner : large;
        } else {
            small = small == nullptr || owner.rank > small->rank ? &owner : small;
        }
    }
    if (large != nullptr && small != nullptr && small->rank > large->rank * kMattersMore) {
        std::swap(*large, *small);
    }
}

void LampShadowMaps::fade(const ShadowMoment& moment) noexcept {
    const f32 step = math::max(moment.seconds, 0.0F) / kFadeSeconds;
    for (Owner& owner : owners_) {
        if (moment.cut) {
            owner.strength = 1.0F;
        } else {
            owner.strength = math::saturate(owner.strength + (owner.leaving ? -step : step));
        }
    }
}

Status LampShadowMaps::list_lamps(Span<const render::LightDescription> lights) noexcept {
    lamps_.clear();
    for (u32 cell = 0; cell < cells_; ++cell) {
        const Owner& owner = owners_[cell];
        if (!owner.taken) {
            continue;
        }
        const render::LightDescription& light = lights[owner.index];
        if (Status kept = lamps_.push_back({owner.index, cell, light.transform.translation,
                                            light.range, size_of(light), owner.strength});
            !kept) {
            return kept;
        }
    }
    std::ranges::sort(lamps_, {}, &LampShadow::light);
    return ok();
}

// --- What is drawn
// --------------------------------------------------------------------------------

Status LampShadowMaps::list_views(Span<const render::LightDescription> lights,
                                  Span<const SpotShadow> spots,
                                  const ShadowMoment& moment) noexcept {
    views_.clear();
    for (u32 index = 0; index < spots.size() && index < kMaxSpotShadows; ++index) {
        View view;
        view.tile = index;
        view.rect = spot_shadow_tile(index);
        view.content = content_of(spots[index].world_to_clip.data(), sizeof(Mat4));
        view.relative_to_clip = spots[index].relative_to_clip;
        view.casters = spot_shadow_casters(spots[index]);
        // They are chosen by whether they reach the picture.
        view.wanted = true;
        if (Status kept = views_.push_back(view); !kept) {
            return kept;
        }
    }
    for (const LampShadow& lamp : lamps_) {
        const LampCell cell = lamp_cell(lamp.cell);
        const f32 stands[4] = {lamp.position.x, lamp.position.y, lamp.position.z, lamp.range};
        const u64 content =
            hash_combine(content_of(stands, sizeof(stands)), lights[lamp.light].stable_id);
        for (u32 face = 0; face < kLampShadowFaces; ++face) {
            View view;
            view.tile = kMaxSpotShadows + (lamp.cell * kLampShadowFaces) + face;
            view.rect = lamp_tile(cell, face);
            view.content = content;
            view.relative_to_clip = lamp_face_clip(lamp.position - moment.eye, lamp.range, face);
            view.casters.shadow_frustum =
                Frustum::from_view_projection(lamp_face_clip(lamp.position, lamp.range, face));
            view.casters.tight = false;
            // What is smaller than a texel, which covers the least angle in the tile's corners. The
            // camera has no say in it: a tile is kept while the camera moves.
            view.casters.eye = lamp.position;
            view.casters.least_angle = 2.0F * kCornerDepth / static_cast<f32>(view.rect.width);
            // The pyramid's box: the lamp, and the square its sides reach at the range.
            const FaceAxes axes = face_axes(face);
            const Vec3 far_corner = (axes.along + axes.right + axes.up) * lamp.range;
            const Vec3 near_corner = (axes.along - axes.right - axes.up) * lamp.range;
            Aabb reach = Aabb::from_point(lamp.position);
            reach = merge(reach, Aabb::from_point(lamp.position + far_corner));
            reach = merge(reach, Aabb::from_point(lamp.position + near_corner));
            view.wanted = moment.view.intersects(reach);
            if (Status kept = views_.push_back(view); !kept) {
                return kept;
            }
        }
    }
    // The turns of what moves by itself go round by tile, and the lamps are in the lights' order.
    std::ranges::sort(views_, {}, &View::tile);
    return ok();
}

void LampShadowMaps::find_stale(const View& view, Span<const Aabb> changed,
                                Span<const Aabb> restless) noexcept {
    Tile& tile = tiles_[view.tile];
    if (tile.content != view.content) {
        tile.content = view.content;
        tile.stale = true;
    }
    tile.stale = tile.stale || meets(changed, view.casters.shadow_frustum);
    if (tile.stale) {
        // Whatever moves by itself came with a change, or was there when the tile was first drawn.
        tile.restless = meets(restless, view.casters.shadow_frustum);
    }
}

Status LampShadowMaps::draw(const View& view) noexcept {
    if (Status kept = casters_.push_back(view.casters); !kept) {
        return kept;
    }
    if (Status kept = clips_.push_back(view.relative_to_clip); !kept) {
        return kept;
    }
    tiles_[view.tile].stale = false;
    return drawn_.push_back(view.rect);
}

Status LampShadowMaps::draw_stale(Span<const Aabb> changed, Span<const Aabb> restless) noexcept {
    for (Tile& tile : tiles_) {
        tile.held = false;
    }
    for (const View& view : views_) {
        tiles_[view.tile].held = true;
        find_stale(view, changed, restless);
        if (view.wanted && tiles_[view.tile].stale) {
            if (Status drawn = draw(view); !drawn) {
                return drawn;
            }
        }
    }
    for (Tile& tile : tiles_) {
        tile.stale = tile.stale || !tile.held;
    }
    return ok();
}

Status LampShadowMaps::draw_restless() noexcept {
    // From the tile after the last one that had its turn, round to it again.
    const auto* const from =
        std::ranges::find_if(views_, [this](const View& view) { return view.tile >= turn_; });
    const auto first = static_cast<usize>(from - views_.begin());
    u32 left = kRestlessTiles;
    for (usize step = 0; step < views_.size() && left > 0U; ++step) {
        const View& view = views_[(first + step) % views_.size()];
        if (!view.wanted || !tiles_[view.tile].restless || drawn_this_frame(view)) {
            continue;
        }
        if (Status drawn = draw(view); !drawn) {
            return drawn;
        }
        turn_ = view.tile + 1U;
        --left;
    }
    return ok();
}

bool LampShadowMaps::drawn_this_frame(const View& view) const noexcept {
    return std::ranges::any_of(drawn_, [&view](const rhi::Rect2D& rect) {
        return rect.x == view.rect.x && rect.y == view.rect.y;
    });
}

Status LampShadowMaps::plan(Span<const render::LightDescription> lights,
                            Span<const SpotShadow> spots, Span<const Aabb> changed,
                            Span<const Aabb> restless, const ShadowMoment& moment) noexcept {
    casters_.clear();
    clips_.clear();
    drawn_.clear();
    if (Status ranked = rank(lights, moment); !ranked) {
        return ranked;
    }
    keep_owners(lights);
    fade(moment);
    put_out_the_least(moment);
    place_newcomers(lights, moment);
    trade_sizes();
    if (Status listed = list_lamps(lights); !listed) {
        return listed;
    }
    if (Status listed = list_views(lights, spots, moment); !listed) {
        return listed;
    }
    if (Status drawn = draw_stale(changed, restless); !drawn) {
        return drawn;
    }
    if (Status drawn = draw_restless(); !drawn) {
        return drawn;
    }
    holds_ = holds_ || !drawn_.empty();
    return ok();
}

void write_lamp_shadows(rhi::BindlessIndex texture_slot, const LampShadowMaps& maps,
                        FrameViewData& view) noexcept {
    const Span<const LampShadow> lamps = maps.lamps();
    view.lamp_shadow_control[0] = lamps.empty() ? kNoMaterialTexture : texture_slot;
    view.lamp_shadow_control[1] = lamps.empty() ? 0U : maps.cells();
    for (const LampShadow& lamp : lamps) {
        const LampCell cell = lamp_cell(lamp.cell);
        u32(&record)[4] = view.lamp_shadows[lamp.cell];
        record[0] = cell.x | (cell.y << 16U);
        record[1] = cell.side;
        record[2] = std::bit_cast<u32>(lamp.size);
        record[3] = std::bit_cast<u32>(lamp.strength);
    }
}

}  // namespace cy::rendering::pipeline
