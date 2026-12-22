#include <cy/rendering/gi/surface_cache.h>

#include <cy/core/math/scalar.h>

#include "ranked_selection.h"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace cy::rendering::gi {
namespace {

[[nodiscard]] Aabb page_bounds(const SurfacePage& page) noexcept {
    const f32 radius = std::sqrt(std::max(page.area, 1.0e-4F)) * 0.5F;
    const Vec3 extent{radius, radius, radius};
    return Aabb{page.position - extent, page.position + extent};
}

[[nodiscard]] f32 relative_change(Vec3 before, Vec3 after) noexcept {
    const f32 magnitude = length(before) + length(after);
    if (magnitude <= 1.0e-5F) {
        return 0.0F;
    }
    return length(after - before) / magnitude;
}

}  // namespace

void emitter_basis(Vec3 normal, Vec3& tangent, Vec3& bitangent) noexcept {
    tangent = std::abs(normal.y) < 0.99F ? cross(Vec3{0.0F, 1.0F, 0.0F}, normal)
                                         : cross(Vec3{1.0F, 0.0F, 0.0F}, normal);
    tangent = normalized_or(tangent, Vec3{1.0F, 0.0F, 0.0F});
    bitangent = cross(normal, tangent);
}

f32 emitter_form_factor(Vec3 centre, Vec3 emitter_normal, f32 area, Vec3 position,
                        Vec3 normal) noexcept {
    if (area <= 0.0F || dot(position - centre, emitter_normal) <= 0.0F) {
        return 0.0F;
    }
    Vec3 tangent;
    Vec3 bitangent;
    emitter_basis(emitter_normal, tangent, bitangent);
    const f32 half = std::sqrt(area) * 0.5F;
    const Vec3 u = tangent * half;
    const Vec3 v = bitangent * half;
    const Vec3 base = centre - position;
    const Vec3 corners[4] = {base - u - v, base + u - v, base + u + v, base - u + v};

    // Sutherland-Hodgman against the receiver's horizon: a square loses at most one corner to a
    // plane and gains two, so five vertices hold the clipped polygon.
    Vec3 polygon[5];
    u32 count = 0;
    for (u32 index = 0; index < 4; ++index) {
        const Vec3 a = corners[index];
        const Vec3 b = corners[(index + 1U) % 4U];
        const f32 height_a = dot(a, normal);
        const f32 height_b = dot(b, normal);
        if (height_a > 0.0F) {
            polygon[count++] = a;
        }
        if ((height_a > 0.0F) != (height_b > 0.0F)) {
            polygon[count++] = a + ((b - a) * (height_a / (height_a - height_b)));
        }
    }
    if (count < 3) {
        return 0.0F;
    }

    // Lambert: the cosine-weighted solid angle of a polygon is half the sum, over its edges, of the
    // angle each edge subtends times the cosine between the edge's plane normal and the receiver's.
    f32 sum = 0.0F;
    for (u32 index = 0; index < count; ++index) {
        const Vec3 from = normalized_or(polygon[index], normal);
        const Vec3 to = normalized_or(polygon[(index + 1U) % count], normal);
        const Vec3 edge = cross(from, to);
        const f32 sine = length(edge);
        if (sine <= 1.0e-12F) {
            continue;
        }
        sum += std::atan2(sine, dot(from, to)) * (dot(edge, normal) / sine);
    }
    return std::abs(sum) * (0.5F * math::kInvPi);
}

Vec3 shadow_target(const GiLight& light, Vec3 position) noexcept {
    // A directional light has no position; the shadow ray goes a long way along its reverse
    // direction instead, which is the same test with a different endpoint.
    if (light.directional) {
        return position - (normalized_or(light.direction, Vec3{0.0F, 1.0F, 0.0F}) * 1000.0F);
    }
    if (light.emitter_area > 0.0F) {
        return light.position + (light.emitter_normal * kEmitterShadowLiftMetres);
    }
    return light.position;
}

Vec3 direct_radiance(const GiLight& light, Vec3 position, Vec3 normal) noexcept {
    if (light.directional) {
        const Vec3 to_light = -normalized_or(light.direction, Vec3{0.0F, 1.0F, 0.0F});
        const f32 cosine = std::max(0.0F, dot(normal, to_light));
        return light.colour * (light.intensity * cosine);
    }
    const Vec3 offset = light.position - position;
    const f32 distance_squared_metres = std::max(length_squared(offset), 1.0e-6F);
    if (light.range > 0.0F && distance_squared_metres > light.range * light.range) {
        return Vec3{0.0F, 0.0F, 0.0F};
    }
    if (light.emitter_area > 0.0F) {
        return light.colour *
               (light.intensity * emitter_form_factor(light.position, light.emitter_normal,
                                                      light.emitter_area, position, normal));
    }
    const Vec3 to_light = offset / std::sqrt(distance_squared_metres);
    const f32 cosine = std::max(0.0F, dot(normal, to_light));
    return light.colour * (light.intensity * cosine / distance_squared_metres);
}

Vec3 shaded_direct(Span<const GiLight> lights, Vec3 position, Vec3 normal,
                   const Occluder* occluder) noexcept {
    Vec3 total{0.0F, 0.0F, 0.0F};
    for (const GiLight& light : lights) {
        const Vec3 contribution = direct_radiance(light, position, normal);
        if (contribution.x <= 0.0F && contribution.y <= 0.0F && contribution.z <= 0.0F) {
            continue;
        }
        if (occluder != nullptr) {
            if (occluder->occluded(position + (normal * 1.0e-2F), shadow_target(light, position))) {
                continue;
            }
        }
        total = total + contribution;
    }
    return total;
}

f32 card_light_visibility(const GiLight& light, Vec3 position, Vec3 normal, f32 area,
                          const Occluder& occluder) noexcept {
    const Vec3 lift = normal * 1.0e-2F;
    if (!(area > 0.0F)) {
        return occluder.occluded(position + lift, shadow_target(light, position)) ? 0.0F : 1.0F;
    }
    Vec3 tangent;
    Vec3 bitangent;
    emitter_basis(normal, tangent, bitangent);
    const f32 side = std::sqrt(area);
    // The share of an n x n lattice of sample centres over the square that sees the light.
    const auto lit_share = [&](u32 edge) noexcept {
        u32 lit = 0;
        for (u32 row = 0; row < edge; ++row) {
            for (u32 column = 0; column < edge; ++column) {
                const f32 u = ((static_cast<f32>(column) + 0.5F) / static_cast<f32>(edge)) - 0.5F;
                const f32 v = ((static_cast<f32>(row) + 0.5F) / static_cast<f32>(edge)) - 0.5F;
                const Vec3 at = position + (tangent * (u * side)) + (bitangent * (v * side));
                lit += occluder.occluded(at + lift, shadow_target(light, at)) ? 0U : 1U;
            }
        }
        return lit;
    };
    const u32 coarse = lit_share(kCardShadowCoarse);
    if (coarse == 0U || coarse == kCardShadowCoarse * kCardShadowCoarse) {
        return coarse == 0U ? 0.0F : 1.0F;
    }
    return static_cast<f32>(lit_share(kCardShadowFine)) /
           static_cast<f32>(kCardShadowFine * kCardShadowFine);
}

Vec3 shaded_card_direct(Span<const GiLight> lights, Vec3 position, Vec3 normal, f32 area,
                        const Occluder* occluder) noexcept {
    Vec3 total{0.0F, 0.0F, 0.0F};
    for (const GiLight& light : lights) {
        const Vec3 contribution = direct_radiance(light, position, normal);
        if (contribution.x <= 0.0F && contribution.y <= 0.0F && contribution.z <= 0.0F) {
            continue;
        }
        const f32 visibility = occluder != nullptr
                                   ? card_light_visibility(light, position, normal, area, *occluder)
                                   : 1.0F;
        if (visibility <= 0.0F) {
            continue;
        }
        total = total + (contribution * visibility);
    }
    return total;
}

SurfaceCache::SurfaceCache() noexcept = default;
SurfaceCache::~SurfaceCache() = default;

Expected<u32, Error> SurfaceCache::allocate(const Surfel& surfel) noexcept {
    u32 handle = ~0U;
    if (!free_pages_.empty()) {
        handle = free_pages_.back();
        free_pages_.pop_back();
    } else {
        SurfacePage fresh;
        if (Status pushed = pages_.push_back(fresh); !pushed) {
            return make_unexpected(pushed.error());
        }
        if (Status pushed = proxies_.push_back(0); !pushed) {
            return make_unexpected(pushed.error());
        }
        handle = static_cast<u32>(pages_.size() - 1);
    }

    SurfacePage& page = pages_[handle];
    // The revision survives the reset: a slot that is released and allocated again is a different
    // card, and a mirror or an in-flight result keyed on the old revision must see that it moved.
    const u32 revision = page.revision + 1U;
    page = SurfacePage{};
    page.revision = revision;
    page.position = surfel.position;
    page.normal = surfel.normal;
    page.albedo = surfel.albedo;
    page.emission = surfel.emission;
    page.roughness = surfel.roughness;
    page.area = surfel.area;
    page.instance_id = surfel.instance_id;
    page.material_id = surfel.material_id;
    page.live = true;
    page.valid = false;

    Expected<u32, Error> proxy = index_.insert(page_bounds(page), handle);
    if (!proxy) {
        page.live = false;
        (void)free_pages_.push_back(handle);
        return make_unexpected(proxy.error());
    }
    proxies_[handle] = proxy.value();
    live_pages_ += 1;
    account();
    return handle;
}

Status SurfaceCache::allocate_from(const GiScene& scene, const Aabb& region) noexcept {
    Status result = ok();
    scene.query_box(region, [&](const Surfel& surfel, u32 /*index*/) {
        if (!result) {
            return;
        }
        Expected<u32, Error> allocated = allocate(surfel);
        if (!allocated) {
            result = make_unexpected(allocated.error());
        }
    });
    return result;
}

bool SurfaceCache::set_emission(u32 handle, Vec3 emission) noexcept {
    if (handle >= pages_.size() || !pages_[handle].live) {
        return false;
    }
    SurfacePage& page = pages_[handle];
    if (page.emission.x == emission.x && page.emission.y == emission.y &&
        page.emission.z == emission.z) {
        return false;
    }
    page.emission = emission;
    page.revision += 1U;
    return true;
}

void SurfaceCache::release(u32 handle) noexcept {
    if (handle >= pages_.size() || !pages_[handle].live) {
        return;
    }
    (void)index_.remove(proxies_[handle]);
    pages_[handle].live = false;
    pages_[handle].valid = false;
    pages_[handle].revision += 1U;
    (void)free_pages_.push_back(handle);
    live_pages_ -= 1;
    account();
}

u32 SurfaceCache::invalidate(const Aabb& region) noexcept {
    u32 count = 0;
    index_.query_aabb(region, [&](u32 /*proxy*/, u64 user_data) {
        const u32 handle = static_cast<u32>(user_data);
        if (handle < pages_.size() && pages_[handle].live &&
            region.contains(pages_[handle].position)) {
            pages_[handle].valid = false;
            pages_[handle].error = 1.0F;
            pages_[handle].revision += 1U;
            count += 1;
        }
        return true;
    });
    account();
    return count;
}

u32 SurfaceCache::mark_visible(const Aabb& region, bool visible) noexcept {
    u32 count = 0;
    index_.query_aabb(region, [&](u32 /*proxy*/, u64 user_data) {
        const u32 handle = static_cast<u32>(user_data);
        if (handle < pages_.size() && pages_[handle].live &&
            region.contains(pages_[handle].position)) {
            pages_[handle].visible = visible;
            count += 1;
        }
        return true;
    });
    return count;
}

Vec3 SurfaceCache::outgoing(const SurfacePage& page) noexcept {
    // `direct` is the IRRADIANCE arriving at the card and `accumulated` the indirect already
    // multiplied by the albedo, so the albedo appears once here and once there. Leaving it off the
    // direct term is what makes a red wall light its neighbours white, which is the one thing the
    // colour-bleeding scenario is about.
    //
    // Emission is illumination: an emissive surface lights its surroundings through this term and
    // through no explicitly placed light, which is what `rendering-global-illumination`'s
    // "Emissive surfaces as illumination" requirement asks the cache to carry.
    const Vec3 reflected{page.albedo.x * page.direct.x, page.albedo.y * page.direct.y,
                         page.albedo.z * page.direct.z};
    return page.emission + reflected + page.accumulated;
}

f32 SurfaceCache::priority_of(const SurfacePage& page, u64 frame) noexcept {
    const u64 age = frame > page.last_update_frame ? frame - page.last_update_frame : 0;
    // Visible, then recently invalidated, then high error, then old. The weights are the
    // specification's own order of mention and the magnitudes keep them separable: a visible page
    // outranks any invisible one, an invalid page outranks any valid one below that, and error and
    // age break the remaining ties.
    f32 priority = 0.0F;
    if (page.visible) {
        priority += 1000.0F;
    }
    if (!page.valid) {
        priority += 100.0F;
    }
    priority += page.error * 10.0F;
    priority += std::min(static_cast<f32>(age), 1000.0F) * 0.01F;
    return priority;
}

void SurfaceCache::shade(
    SurfacePage& page,
    const SurfaceUpdateContext&
        context) noexcept {  // NOLINT(readability-convert-member-functions-to-static)
    const Vec3 before = outgoing(page);
    page.direct =
        shaded_card_direct(context.lights, page.position, page.normal, page.area, context.occluder);
    if (context.indirect != nullptr) {
        // The one line multi-bounce lives in. `gather` reads the radiance cache, which was built
        // from these pages last frame, so each update adds a bounce.
        const Vec3 incoming = context.indirect->gather(page.position, page.normal);
        page.accumulated = Vec3{page.albedo.x * incoming.x, page.albedo.y * incoming.y,
                                page.albedo.z * incoming.z};
    }
    page.last_update_frame = context.frame;
    page.valid = true;
    page.error = relative_change(before, outgoing(page));
}

Status SurfaceCache::select(Span<const SurfacePage> pages, const SurfaceUpdateContext& context,
                            bool all, Array<u32>& selected, SurfaceUpdateReport& report) noexcept {
    const u64 frame = context.frame;
    const auto age_of = [frame](const SurfacePage& page) {
        return frame > page.last_update_frame ? frame - page.last_update_frame : 0;
    };
    Array<detail::RankedEntry> ranked(selected.allocator());
    if (Status sized = ranked.reserve(pages.size()); !sized) {
        return sized;
    }
    for (u32 handle = 0; handle < pages.size(); ++handle) {
        const SurfacePage& page = pages[handle];
        if (!page.live) {
            continue;
        }
        if (!page.valid) {
            report.pages_invalid += 1;
        }
        // The progress guarantee first: a page older than the cap outranks everything, so no valid
        // page is starved indefinitely by higher-priority work.
        detail::RankedEntry entry;
        entry.starved = age_of(page) >= context.max_age_frames;
        entry.priority = priority_of(page, frame);
        entry.handle = handle;
        entry.in_flight = page.awaits_backend();
        if (Status pushed = ranked.push_back(entry); !pushed) {
            return pushed;
        }
    }
    report.queue_depth = static_cast<u32>(ranked.size());

    const usize limit = all ? ranked.size() : std::min<usize>(ranked.size(), context.budget);
    if (Status taken = detail::take_ranked(ranked, limit, selected); !taken) {
        return taken;
    }
    for (usize index = limit; index < ranked.size(); ++index) {
        report.oldest_unserviced_age =
            std::max(report.oldest_unserviced_age, age_of(pages[ranked[index].handle]));
    }
    return ok();
}

u32 SurfaceCache::collect() noexcept {
    if (backend_ == nullptr) {
        return 0;
    }
    const u32 written = backend_->retire(pages_.span());
    if (written != 0) {
        account();
    }
    return written;
}

SurfaceUpdateReport SurfaceCache::service(const SurfaceUpdateContext& context, bool all) noexcept {
    SurfaceUpdateReport report;
    current_frame_ = context.frame;
    // A backend's previous submission lands before this one is chosen, so the selection below sees
    // its errors and ages — which is what makes the device path schedule as the host one does.
    (void)collect();

    Array<u32> selected;
    if (Status chosen = select(pages_.span(), context, all, selected, report); !chosen) {
        diagnostics_.last_update = report;
        return report;
    }
    if (selected.empty()) {
        diagnostics_.last_update = report;
        return report;
    }

    if (backend_ != nullptr) {
        // The mean error of this selection is not known until it is retired; the one reported is
        // what the pages carried when they were chosen, which is what the scheduler ranked on.
        report.pages_updated = backend_->submit(pages_.span(), selected.span(), context);
        f32 error_total = 0.0F;
        for (usize index = 0; index < report.pages_updated; ++index) {
            error_total += pages_[selected[index]].error;
        }
        detail::note_in_flight(pages_, selected.span().subspan(0, report.pages_updated),
                               backend_->frames_ahead());
        report.mean_error =
            report.pages_updated == 0 ? 0.0F : error_total / static_cast<f32>(report.pages_updated);
        diagnostics_.last_update = report;
        return report;
    }

    f32 error_total = 0.0F;
    for (const u32 handle : selected) {
        shade(pages_[handle], context);
        error_total += pages_[handle].error;
        report.pages_updated += 1;
    }
    report.mean_error =
        report.pages_updated == 0 ? 0.0F : error_total / static_cast<f32>(report.pages_updated);

    diagnostics_.last_update = report;
    account();
    return report;
}

SurfaceUpdateReport SurfaceCache::update(const SurfaceUpdateContext& context) noexcept {
    return service(context, false);
}

SurfaceUpdateReport SurfaceCache::update_all(const SurfaceUpdateContext& context) noexcept {
    return service(context, true);
}

bool SurfaceCache::radiance_at(Vec3 position, Vec3 normal, Vec3& radiance,
                               u32& age_frames) const noexcept {
    diagnostics_.lookups += 1;
    const Vec3 extent{lookup_radius_, lookup_radius_, lookup_radius_};
    const Aabb box{position - extent, position + extent};
    u32 best = ~0U;
    f32 best_score = 1.0e9F;
    f32 best_alignment = 0.0F;
    const f32 radius_squared = lookup_radius_ * lookup_radius_;
    index_.query_aabb(box, [&](u32 /*proxy*/, u64 user_data) {
        const u32 handle = static_cast<u32>(user_data);
        if (handle >= pages_.size() || !pages_[handle].live || !pages_[handle].valid) {
            return true;
        }
        const SurfacePage& candidate = pages_[handle];
        // Alignment first, distance second — and the order matters at an EDGE, where two cards
        // facing different ways sit at the same point. Picking the nearest and breaking the tie
        // arbitrarily is what the first form did, and it made a hit on a wall next to a ceiling
        // read the ceiling's radiance about a third of the time. Which of two coincident cards a
        // spatial index happens to visit first is not a shading decision.
        const f32 alignment = dot(candidate.normal, normal);
        if (alignment <= kCardLookupAlignment) {
            return true;
        }
        const f32 squared = distance_squared(candidate.position, position);
        if (squared > radius_squared) {
            return true;
        }
        // A hit exactly ON two coincident cards scores zero against both, whatever their
        // alignment, so the tie falls to the better-aligned card and then to the lower handle —
        // never to the order the index happens to visit them in.
        const f32 score = squared / alignment;
        if (card_lookup_prefers(score, alignment, handle, best_score, best_alignment, best)) {
            best_score = score;
            best_alignment = alignment;
            best = handle;
        }
        return true;
    });

    if (best == ~0U) {
        diagnostics_.lookup_misses += 1;
        radiance = Vec3{0.0F, 0.0F, 0.0F};
        age_frames = 0;
        return false;
    }
    const SurfacePage& page = pages_[best];
    radiance = outgoing(page);
    // Staleness is what the tracer turns into a confidence: a page shaded twenty frames ago is a
    // less trustworthy answer than one shaded this frame, and "stale cache is distrusted" is that
    // sentence. `current_frame_` is the last frame an update ran, which is the only clock this
    // subsystem has and is exactly the right one — a lookup between two updates is not staler than
    // the update that preceded it.
    const u64 last = page.last_update_frame;
    age_frames = static_cast<u32>(
        std::min<u64>(current_frame_ > last ? current_frame_ - last : 0, 0xFFFFFFFFULL));
    return true;
}

const SurfaceCacheDiagnostics& SurfaceCache::diagnostics() const noexcept {
    if (counts_stale_) {
        u32 valid = 0;
        for (const SurfacePage& page : pages_) {
            if (page.live && page.valid) {
                valid += 1;
            }
        }
        diagnostics_.page_count = live_pages_;
        diagnostics_.valid_pages = valid;
        diagnostics_.bytes = static_cast<u64>(pages_.size()) * sizeof(SurfacePage);
        counts_stale_ = false;
    }
    return diagnostics_;
}

}  // namespace cy::rendering::gi
