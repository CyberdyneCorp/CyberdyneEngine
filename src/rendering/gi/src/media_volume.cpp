// SPDX-License-Identifier: MIT
#include <cy/rendering/gi/media_volume.h>

#include <cy/core/math/scalar.h>
#include <cy/rendering/gi/system.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cy::rendering::gi {
namespace {

/// A point's light is the mean of this many answers, where nothing changes. A probe gathers a few
/// rays and others the next time, so one answer may be far off.
constexpr f32 kMostAnswers = 16.0F;
/// How fast the two things that tell a change from that noise follow the answers, and from what
/// quotient of them on it is a change. Noise is over it one time in fifteen.
constexpr f32 kAstrayStep = 0.35F;
constexpr f32 kChanged = 0.8F;
/// How many points a frame are asked what the GI's volumes make of their light: all of them in an
/// eighth of a second.
constexpr u32 kIntensities = 512;
/// How much of the way to its answer the light goes in a frame.
constexpr f32 kFrameStep = 0.0625F;
/// A point whose light the probes know looks at the sky again once in so many turns.
constexpr u32 kOpenTurns = 8;

[[nodiscard]] f32 largest(Vec3 value) noexcept {
    return std::max({std::fabs(value.x), std::fabs(value.y), std::fabs(value.z)});
}

[[nodiscard]] Vec3 mean_sky(const SkyTerm& sky) noexcept {
    return (sky.radiance(Vec3{1.0F, 0.0F, 0.0F}) + sky.radiance(Vec3{0.0F, 1.0F, 0.0F}) +
            sky.radiance(Vec3{0.0F, 0.0F, 1.0F}) + sky.radiance(Vec3{-1.0F, 0.0F, 0.0F}) +
            sky.radiance(Vec3{0.0F, -1.0F, 0.0F}) + sky.radiance(Vec3{0.0F, 0.0F, -1.0F})) /
           6.0F;
}

/// What rays from a point find, the same rays every time.
struct Gathered {
    /// What a probe standing there would hold.
    Vec3 light{0.0F, 0.0F, 0.0F};
    /// The share of the rays that met nothing.
    f32 open = 0.0F;
};

[[nodiscard]] Gathered gather(const IlluminationSystem& system, Vec3 position, u32 rays) noexcept {
    Gathered found;
    for (u32 index = 0; index < rays; ++index) {
        const Vec3 direction = probe_ray_direction(index, rays, 0);
        SceneHit hit;
        if (!system.world_tracer().trace(position, direction,
                                         system.settings().max_ray_distance_metres, hit)) {
            found.light = found.light + system.sky_term().radiance(direction);
            found.open += 1.0F;
            continue;
        }
        Vec3 surface{0.0F, 0.0F, 0.0F};
        u32 age = 0;
        if (system.surfaces().radiance_at(hit.position, hit.normal, surface, age)) {
            found.light = found.light + surface;
        }
    }
    found.light = found.light / static_cast<f32>(rays);
    found.open /= static_cast<f32>(rays);
    return found;
}

}  // namespace

Vec3 MediaVolume::position(u32 index) const noexcept {
    const u32 x = index % dimensions_[0];
    const u32 y = (index / dimensions_[0]) % dimensions_[1];
    const u32 z = index / (dimensions_[0] * dimensions_[1]);
    return origin_ +
           (Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * spacing_);
}

Status MediaVolume::build(const IlluminationSystem& system, const Aabb& bounds,
                          const MediaVolumeSettings& settings) noexcept {
    clear();
    // Two points beyond the box each way at the least: one to be lit, one to be the open air.
    constexpr u32 kSmallest = 4;
    if (bounds.is_empty() || settings.rays == 0U ||
        settings.max_points < kSmallest * kSmallest * kSmallest) {
        return fail(ErrorCode::InvalidArgument,
                    "the media volume needs a box, rays, and room for 64 points");
    }
    const Vec3 size = bounds.size();
    f32 spacing = system.radiance().level_spacing(0) * 0.5F;
    u32 dimensions[3] = {};
    const auto fits = [&] {
        u64 points = 1;
        for (u32 axis = 0; axis < 3; ++axis) {
            const f32 cells = std::ceil(size[axis] / spacing);
            if (!(cells < static_cast<f32>(settings.max_points))) {
                return false;
            }
            dimensions[axis] = std::max(static_cast<u32>(cells) + 3U, kSmallest);
            points *= dimensions[axis];
        }
        return points <= settings.max_points;
    };
    if (!(spacing > 0.0F) || !std::isfinite(largest(size))) {
        return fail(ErrorCode::InvalidArgument, "the media volume's box or spacing is no number");
    }
    while (!fits()) {
        spacing *= 1.05F;
    }
    settings_ = settings;
    spacing_ = spacing;
    std::copy_n(dimensions, 3, dimensions_);
    for (u32 axis = 0; axis < 3; ++axis) {
        origin_[axis] =
            bounds.center()[axis] - (static_cast<f32>(dimensions[axis] - 1U) * spacing * 0.5F);
    }
    const u32 count = dimensions[0] * dimensions[1] * dimensions[2];
    if (Status sized = points_.resize(count); !sized) {
        return sized;
    }
    if (Status sized = radiance_.resize(count); !sized) {
        clear();
        return sized;
    }
    // The golden section of the points, and without a factor in common: every one has its turn, and
    // points that follow each other are far apart.
    stride_ = std::max(static_cast<u32>(static_cast<f32>(count) * 0.61803399F), 1U);
    while (std::gcd(stride_, count) != 1U) {
        ++stride_;
    }
    next_ = 0;
    next_intensity_ = 0;
    turn_ = 0;
    rayed_ = 0;
    for (u32 index = 0; index < count; ++index) {
        const u32 at[3] = {index % dimensions[0], (index / dimensions[0]) % dimensions[1],
                           index / (dimensions[0] * dimensions[1])};
        for (u32 axis = 0; axis < 3; ++axis) {
            points_[index].edge =
                points_[index].edge || at[axis] == 0U || at[axis] + 1U == dimensions[axis];
        }
        points_[index].intensity = system.region_settings(position(index)).diffuse_intensity;
        (void)answer(system, index, true);
    }
    for (u32 index = 0; index < count; ++index) {
        if (points_[index].solid) {
            answer_solid(index);
            points_[index].held = points_[index].answer;
            points_[index].sky = points_[index].answer_sky;
        }
    }
    return ok();
}

u32 MediaVolume::answer(const IlluminationSystem& system, u32 index, bool first) noexcept {
    Point& point = points_[index];
    if (point.edge) {
        return 0;
    }
    const Vec3 at = position(index);
    point.solid = system.field().distance(at) < 0.0F;
    if (point.solid) {
        answer_solid(index);
        return 1;
    }
    Vec3 light{0.0F, 0.0F, 0.0F};
    const bool probed = system.radiance().sample_medium(at, system.world_tracer(), light);
    // A software trace knows nothing beyond its field: what was known there stands.
    const bool known = system.world_tracer().tier() == RadianceSource::HardwareTrace ||
                       system.field().reach_bounds().contains(at);
    if (!known && !probed) {
        if (!first) {
            return 1;
        }
        light = mean_sky(system.sky_term());
    }
    u32 cost = 1;
    // What a point sees changes when something moves, which is seldom: every eighth turn.
    if (known && (first || !probed || (turn_ + index) % kOpenTurns == 0U)) {
        const Gathered found = gather(system, at, settings_.rays);
        point.open = found.open;
        light = probed ? light : found.light;
        rayed_ += probed ? 0U : 1U;
        cost = kMediaRayPointCost;
    }
    const f32 step = first ? 1.0F : step_for(point, light - point.answer);
    point.answer = lerp(point.answer, light, step);
    point.answer_sky = lerp(point.answer_sky, mean_sky(system.sky_term()), step);
    if (first) {
        point.held = point.answer;
        point.sky = point.answer_sky;
    }
    return cost;
}

f32 MediaVolume::step_for(Point& point, Vec3 away) noexcept {
    // Noise is now on this side of the mean and now on that, and a change is on one side: there the
    // mean of the differences is as large as the mean of their sizes, and here it is not.
    point.astray = lerp(point.astray, away, kAstrayStep);
    point.spread = math::lerp(point.spread, largest(away), kAstrayStep);
    const f32 one_sided = point.spread > 0.0F ? largest(point.astray) / point.spread : 0.0F;
    const f32 changed = math::saturate((one_sided - kChanged) / (1.0F - kChanged));
    point.answers = std::min(point.answers + 1.0F, kMostAnswers);
    const f32 step = std::max(1.0F / point.answers, changed);
    point.answers = 1.0F / step;
    return step;
}

void MediaVolume::answer_solid(u32 index) noexcept {
    // Not on the edge, so every neighbour is there.
    const u32 row = dimensions_[0];
    const u32 layer = row * dimensions_[1];
    const u32 corner = index - 1U - row - layer;
    Vec3 light{0.0F, 0.0F, 0.0F};
    Vec3 sky{0.0F, 0.0F, 0.0F};
    f32 seen = 0.0F;
    f32 open = 0.0F;
    for (u32 at = 0; at < 27U; ++at) {
        const Point& near =
            points_[corner + (at % 3U) + ((at / 3U) % 3U * row) + (at / 9U * layer)];
        if (!near.solid && !near.edge) {
            light = light + near.answer;
            sky = sky + near.answer_sky;
            seen += near.open;
            open += 1.0F;
        }
    }
    if (open > 0.0F) {
        points_[index].answer = light / open;
        points_[index].answer_sky = sky / open;
        points_[index].open = seen / open;
    }
}

void MediaVolume::forget(const IlluminationSystem& system) noexcept {
    const Span<const Aabb> departures = system.departures();
    if (departures.empty()) {
        return;
    }
    for (u32 index = 0; index < points_.size(); ++index) {
        const Vec3 at = position(index);
        if (std::ranges::any_of(departures, [at](const Aabb& gone) { return gone.contains(at); })) {
            points_[index].answers = 1.0F;
            points_[index].astray = Vec3{};
            points_[index].spread = 0.0F;
            (void)answer(system, index, true);
        }
    }
}

void MediaVolume::update(const IlluminationSystem& system) noexcept {
    rayed_ = 0;
    forget(system);
    const u32 count = static_cast<u32>(points_.size());
    u32 spent = 0;
    for (u32 asked = 0; asked < count && spent < settings_.budget; ++asked) {
        spent += answer(system, next_, false);
        next_ = (next_ + stride_) % count;
        // The stride has no factor in common with the count: back at the first is a whole turn.
        turn_ += next_ == 0U ? 1U : 0U;
    }
    // What a volume makes of the light is known and no noise, so it waits for no turn of the
    // caches.
    for (u32 asked = 0; asked < std::min(count, kIntensities); ++asked) {
        next_intensity_ = (next_intensity_ + stride_) % count;
        points_[next_intensity_].intensity =
            system.region_settings(position(next_intensity_)).diffuse_intensity;
    }
    for (Point& point : points_) {
        point.held = lerp(point.held, point.answer, kFrameStep);
        point.sky = lerp(point.sky, point.answer_sky, kFrameStep);
    }
}

void MediaVolume::clear() noexcept {
    points_.clear();
    radiance_.clear();
}

Span<const Vec3> MediaVolume::light(Vec3 ambient) noexcept {
    for (usize index = 0; index < points_.size(); ++index) {
        const Point& point = points_[index];
        radiance_[index] =
            point.edge ? ambient
                       : cwise_max(point.held + ((ambient - point.sky) * point.open), Vec3{}) *
                             point.intensity;
    }
    return radiance_.span();
}

}  // namespace cy::rendering::gi
