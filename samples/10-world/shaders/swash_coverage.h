// SPDX-License-Identifier: MIT
#pragma once

// Shared by the fragment shader and the CPU regression test. The straight
// column is in metres. Foam can cover a thinner film than clear water.
#ifdef __cplusplus
#    include <algorithm>
namespace cy::sample::world {
inline
#endif
    float swashCoverage(float column, float foam) {
#ifdef __cplusplus
    const float t = std::clamp(column * 5.0F, 0.0F, 1.0F);
#else
    float t = saturate(column * 5.0);
#endif
    float film = t * t * (3.0F - (2.0F * t));
    return film + ((1.0F - film) * foam * (t < 0.1F ? t * 10.0F : 1.0F));
}

// Thin the last centimetres in gaps between foam clusters. The remap is
// monotone and meets the original film at 20 cm with matching slope.
#ifdef __cplusplus
inline
#endif
    float shoreFilm(float column, float grain) {
    float tip = column < 0.2F ? 1.0F - (5.0F * column) : 0.0F;
    return column * (1.0F - (0.85F * tip * tip * (1.0F - grain)));
}

// The depth and foam inputs are measured at different resolutions. A crest
// between two mesh samples can still reach the bed at this fragment.
#ifdef __cplusplus
inline float shoreRamp(float lo, float hi, float x) {
    const float t = std::clamp((x - lo) / (hi - lo), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
}
inline
#else
float shoreRamp(float lo, float hi, float x) {
    return smoothstep(lo, hi, x);
}
#endif
    float shoreFoam(float depth, float crest, float grain, float coastalTag) {
    // Normalized by the material's foam depth. Vary the width as well as the
    // density so shallow intersections do not become a solid white outline.
    float front = 0.035F + (0.12F * grain);
    float wet = shoreRamp(0.0F, 0.025F, depth);
    float edge = 1.0F - shoreRamp(front, front + 0.18F + (0.20F * crest), depth);
    float lace = shoreRamp(0.28F, 0.76F, grain + (0.15F * crest) - (0.40F * depth));
    float source = 0.48F + (0.52F * crest);
    if (coastalTag >= 0.9999F) {
        float breaker = coastalTag > 1.0F ? coastalTag - 1.0F : 0.0F;
        source = breaker + ((1.0F - breaker) * 0.78F * crest);
    }
    return wet * edge * source * (0.10F + (0.90F * lace));
}

// SHORE SMOOTHING. The bed the water reads is the terrain's triangle mesh, so a contour of constant
// column bends at every triangle edge it crosses. The shader averages the bed over the centre and
// six taps on a hexagon of this radius before the foam and the film read the column.
#ifdef __cplusplus
inline constexpr float kShoreSmoothMetres = 1.4F;
inline constexpr int kShoreTaps = 6;
inline
#else
static const float kShoreSmoothMetres = 1.4;
static const int kShoreTaps = 6;
#endif
    float shoreTapX(int i) {
    if (i == 0) {
        return 1.0F;
    }
    if (i == 3) {
        return -1.0F;
    }
    return (i == 1 || i == 5) ? 0.5F : -0.5F;
}

#ifdef __cplusplus
inline
#endif
    float shoreTapZ(int i) {
    if (i == 0 || i == 3) {
        return 0.0F;
    }
    return i < 3 ? 0.8660254F : -0.8660254F;
}

// A tap is the shore's bed only when it continues the centre's bed: within one smoothing radius of
// its height (no steeper than 45 degrees) and within four radii of it across. A wall or pier
// standing over the water, its submerged face seen beside a deeper bed, or a bed point across a
// silhouette is not averaged in; a pier's face once raised the bed of the water pixels beside it
// and drew upright bands of foam either side of the pier.
#ifdef __cplusplus
inline
#endif
    bool shoreTapUsable(float tapHeight, float centreBedHeight, float apartMetres) {
    float rise = tapHeight - centreBedHeight;
    return rise <= kShoreSmoothMetres && rise >= -kShoreSmoothMetres &&
           apartMetres <= 4.0F * kShoreSmoothMetres;
}

// FOAM LACE. Inside a hole of the lace (lace 0) a sheet keeps 30% of its foam; between holes
// (lace 1) the filaments are denser than the smooth sheet they replace. Coverage is a fraction
// of the pixel, so it saturates: an unbounded gain pushed the foam blend past the foam colour into
// negative radiance at the rim of every hole over a full sheet.
#ifdef __cplusplus
inline
#endif
    float lacedFoam(float foam, float lace) {
    float laced = foam * (0.3F + (0.95F * lace));
#ifdef __cplusplus
    return std::clamp(laced, 0.0F, 1.0F);
#else
    return saturate(laced);
#endif
}

#ifdef __cplusplus
}  // namespace cy::sample::world
#endif
