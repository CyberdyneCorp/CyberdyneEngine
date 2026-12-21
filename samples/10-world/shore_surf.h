// SPDX-License-Identifier: MIT
#pragma once
// The shore's waves on the water mesh: `water::surf`'s shoaling, breaking, bore and swash laid
// over the spectral sea wherever the resolved bed is shallow. Presentation only: the vertices the
// stage draws move, and nothing a physics or gameplay query reads does.
//
// ================================================================================================
// WHAT ONE VERTEX GETS
// ================================================================================================
//
// The bed under a vertex is read on the shore's hexagon of seven taps, which both smooths the
// terrain's triangles out of the crests (the phase follows the depth, so a creased bed would
// crease every crest) and gives the bed's slope, whose downhill direction is where the wave is
// going. From there:
//
//   offshore      deeper than three breaking depths, the spectral sea is left exactly as built.
//   the shoal     between three and one and a half breaking depths the surf wave fades in over
//                 the spectral sea, which fades to a fifth: the crests turn to the contours.
//   the surf      the wave's travel-time phase picks a point on `water::surf_profile()`: peaked
//                 and leaning before the break, a bore after it, whitewater on the face.
//   the beach     the swash sheet runs up to Hunt's run-up and drains; a vertex it does not reach
//                 stays under the terrain, so the waterline is where the sheet meets the sand.
//
// Wave groups: the height swells and falls over sets of seven waves, travelling with them, and
// varies by a sixth along the shore, so no two breakers are the same.

#include <cy/core/base/types.h>
#include <cy/water/ocean.h>
#include <cy/water/surf.h>

#include "shaders/swash_coverage.slang"

#include <cmath>
#include <limits>

namespace cy::sample::world {

/// The bed under one vertex, smoothed over the shore's hexagon of taps, and its slope.
struct ShoreBed {
    /// Depth below still water, metres; negative on the beach. NaN where the terrain is not
    /// resolved, which leaves the vertex to the spectral sea.
    f32 depth = std::numeric_limits<f32>::quiet_NaN();
    /// The depth's gradient, metres per metre: the wave travels against it.
    f32 slope_x = 0.0F;
    f32 slope_z = 0.0F;
};

/// Read the bed around (x, z) on the centre and the hexagon of taps water.slang smooths the
/// shore's foam with (`shaders/swash_coverage.slang`). `bed(x, z)` returns the depth below still
/// water, NaN where unresolved. A centre deeper than `deep` metres, or standing more than `dry`
/// metres above still water, is returned unsmoothed: offshore and inland need one read, not
/// seven. A tap that does not continue the centre's bed (a wall, an
/// unresolved patch) leaves the centre unsmoothed and flat.
template <class Bed>
[[nodiscard]] ShoreBed sample_shore_bed(const Bed& bed, f64 x, f64 z, f32 deep, f32 dry) noexcept {
    ShoreBed out;
    const f32 centre = bed(x, z);
    out.depth = centre;
    if (!std::isfinite(centre) || centre > deep || centre < -dry) {
        return out;
    }
    f32 sum = centre;
    f32 along_x = 0.0F;
    f32 along_z = 0.0F;
    for (int i = 0; i < kShoreTaps; ++i) {
        const f32 tx = shoreTapX(i);
        const f32 tz = shoreTapZ(i);
        const f32 tap = bed(x + static_cast<f64>(kShoreSmoothMetres * tx),
                            z + static_cast<f64>(kShoreSmoothMetres * tz));
        if (!std::isfinite(tap) || !shoreTapUsable(tap, centre, kShoreSmoothMetres)) {
            return out;
        }
        sum += tap;
        along_x += (tap - centre) * tx;
        along_z += (tap - centre) * tz;
    }
    // The hexagon's taps give sum(tx^2) = sum(tz^2) = 3: the least-squares plane's gradient.
    out.depth = sum / static_cast<f32>(kShoreTaps + 1);
    out.slope_x = along_x / (3.0F * kShoreSmoothMetres);
    out.slope_z = along_z / (3.0F * kShoreSmoothMetres);
    return out;
}

/// The surf one frame lays over the shore: the wave, where it breaks, and the clock.
class ShoreSurf {
public:
    /// The sea's wave on a beach of `beach_slope`, at the water's time `seconds`.
    void prepare(const water::OceanParams& sea, f32 beach_slope, f64 seconds) noexcept;

    /// Depth beyond which the spectral sea is left as built, metres; zero for a flat sea.
    [[nodiscard]] f32 reach() const noexcept { return reach_; }
    /// Height above still water beyond which the sand is never wet, metres: the highest set's
    /// run-up and the sheet's rise past its tip.
    [[nodiscard]] f32 dry_height() const noexcept { return dry_height_; }
    /// Whether a mesh cell of `cell` metres draws any of the surf.
    [[nodiscard]] bool resolves(f32 cell) const noexcept {
        return reach_ > 0.0F && cell < 0.33F * resolve_length_;
    }
    [[nodiscard]] const water::SurfWave& wave() const noexcept { return wave_; }
    [[nodiscard]] f32 breaking_depth() const noexcept { return breaking_depth_; }
    [[nodiscard]] f32 runup() const noexcept { return runup_; }

    struct Point {
        /// Height above still water, metres.
        f32 height = 0.0F;
        /// How far to carry the vertex toward the beach, scene metres.
        f32 forward_x = 0.0F;
        f32 forward_z = 0.0F;
        /// The height's slope the surf adds, metres per metre.
        f32 slope_x = 0.0F;
        f32 slope_z = 0.0F;
        /// The share of the spectral sea's own slope that survives, 1 offshore.
        f32 keep = 1.0F;
        /// Whitewater in [0, 1].
        f32 foam = 0.0F;
        /// The surf's share of the vertex, 0 offshore to 1 in the surf zone.
        f32 weight = 0.0F;
    };

    /// The surface at one vertex: the spectral height `sea` it was built with, the smoothed bed
    /// under it, its scene-local position for the wave groups along the shore, and the size of
    /// the mesh cell it stands in, metres.
    [[nodiscard]] Point at(const ShoreBed& bed, f32 sea, f32 local_x, f32 local_z,
                           f32 cell) const noexcept;

private:
    [[nodiscard]] Point surf_point(const ShoreBed& bed, f32 sea, f32 local_x,
                                   f32 local_z) const noexcept;
    /// Raise `out` to the swash sheet where the sheet stands above it; true when it does.
    bool lay_swash(const ShoreBed& bed, f32 gain, Point& out) const noexcept;

    water::SurfWave wave_;
    water::SurfPhaseTable phases_;
    f32 breaking_depth_ = 0.0F;
    f32 plunge_ = 0.0F;
    f32 runup_ = 0.0F;
    f32 reach_ = 0.0F;
    /// The breaker's wavelength at the breaking depth: a mesh cell must be a fifth of it to
    /// draw the surf.
    f32 resolve_length_ = 0.0F;
    f32 dry_height_ = 0.0F;
    /// The wave's angular frequency, radians per second.
    f32 omega_ = 0.0F;
    /// The waterline's phase, w t reduced over whole sets in f64.
    f32 clock_ = 0.0F;
};

}  // namespace cy::sample::world
