// SPDX-License-Identifier: MIT
#pragma once
// The indirect light a frame's fog takes from the caches, kept from frame to frame.
//
// `build_media_indirect` (media.h) samples a grid once. A frame needs one every frame, over a cache
// that changes a few probes at a time and holds none far from the camera. This keeps it:
//
//   * THE GRID STANDS IN THE WORLD, on the box of what the GI lights, and never moves. A point that
//     the camera walks away from keeps its light, and a walk alone changes nothing in the fog.
//   * A FEW POINTS A FRAME are asked again, in an order that shows no sweep, and what the fog reads
//     goes to the new answer over several frames. A probe's light is noise from one gather to the
//     next: a point holds the mean of its answers, and begins again when they agree that it
//     changed.
//   * A POINT NO PROBE REACHES is lit by rays of its own, always the same ones, through the same
//     tracer, surface cache and sky as a probe's. Rooms far from the camera are not lit by the open
//     sky for want of a probe.
//   * THE SKY'S SHARE FOLLOWS THE FRAME. What the fog is lit by outside the grid is the frame's own
//     ambient light, which may be brighter than the GI's sky or change faster than the caches do. A
//     point is given the difference by how much of the sky it SEES, which its rays measure and its
//     brightness does not tell: a closed room with a lamp in it is bright and has none.
//   * WHAT IS GONE IS GONE AT ONCE. A point near a light or an object that has left the GI
//     (`IlluminationSystem::departures`) waits for no turn and keeps nothing of its mean.
//
// The answers replace the ambient light and are never added to it: they hold the sky, what the
// surfaces send on and what they emit, and not the lamps or the sun, which a medium is lit by
// itself.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>

namespace cy::rendering::gi {

class IlluminationSystem;

struct MediaVolumeSettings {
    /// The most points the grid may have: `fog::kMaxFogIndirectPoints`.
    u32 max_points = 4096;
    /// What one `update` may spend, in points answered by probes. A point that sends rays costs
    /// `kMediaRayPointCost` of them.
    u32 budget = 128;
    /// The rays of a point: for the sky it sees, and for its light where no probe answers.
    u32 rays = 32;
};

inline constexpr u32 kMediaRayPointCost = 8;

class MediaVolume {
public:
    explicit MediaVolume(Allocator& allocator = current_allocator()) noexcept
        : points_(allocator), radiance_(allocator) {}

    /// Lay the grid over `bounds` and answer every point of it. The spacing is the least that fits
    /// `settings.max_points`, and not under half of the cache's own. Outside a frame: it takes the
    /// time of `max_points` answers.
    [[nodiscard]] Status build(const IlluminationSystem& system, const Aabb& bounds,
                               const MediaVolumeSettings& settings) noexcept;
    /// Answer the points whose turn it is. After `system`'s own update.
    void update(const IlluminationSystem& system) noexcept;
    /// Forget everything.
    void clear() noexcept;

    /// What a medium is lit by at every point, x fastest, in a frame whose open air has `ambient`.
    /// Valid until the next call.
    [[nodiscard]] Span<const Vec3> light(Vec3 ambient) noexcept;

    [[nodiscard]] bool empty() const noexcept { return points_.empty(); }
    [[nodiscard]] Vec3 origin() const noexcept { return origin_; }
    [[nodiscard]] f32 spacing() const noexcept { return spacing_; }
    [[nodiscard]] u32 dimension(u32 axis) const noexcept { return dimensions_[axis]; }
    /// How many points the last `build` or `update` lit by rays of their own.
    [[nodiscard]] u32 rayed() const noexcept { return rayed_; }

private:
    struct Point {
        /// What the caches last answered, and the sky it was answered under.
        Vec3 answer{0.0F, 0.0F, 0.0F};
        Vec3 answer_sky{0.0F, 0.0F, 0.0F};
        /// On their way there.
        Vec3 held{0.0F, 0.0F, 0.0F};
        Vec3 sky{0.0F, 0.0F, 0.0F};
        /// Which way the last answers were from the mean, and by how much whichever way.
        Vec3 astray{0.0F, 0.0F, 0.0F};
        f32 spread = 0.0F;
        /// How many answers the mean is of.
        f32 answers = 1.0F;
        /// How much of the sky it sees, 0 to 1.
        f32 open = 1.0F;
        /// What the GI's volumes make of its light.
        f32 intensity = 1.0F;
        /// On the grid's outside, where the light is the frame's.
        bool edge = false;
        /// In something solid. Its light is that of the points about it.
        bool solid = false;
    };

    [[nodiscard]] Vec3 position(u32 index) const noexcept;
    /// Asks the caches. The answer's cost in the budget's points.
    u32 answer(const IlluminationSystem& system, u32 index, bool first) noexcept;
    /// How much of the way to an answer that is `away` from a point's mean the mean goes.
    [[nodiscard]] static f32 step_for(Point& point, Vec3 away) noexcept;
    /// Answers anew every point in what the system's last update took light from.
    void forget(const IlluminationSystem& system) noexcept;
    /// The mean of the open points about a solid one.
    void answer_solid(u32 index) noexcept;

    Array<Point> points_;
    Array<Vec3> radiance_;
    MediaVolumeSettings settings_;
    Vec3 origin_{0.0F, 0.0F, 0.0F};
    f32 spacing_ = 1.0F;
    u32 dimensions_[3] = {0, 0, 0};
    u32 stride_ = 1;
    u32 next_ = 0;
    u32 next_intensity_ = 0;
    /// Whole rounds of the points since `build`.
    u32 turn_ = 0;
    u32 rayed_ = 0;
};

}  // namespace cy::rendering::gi
