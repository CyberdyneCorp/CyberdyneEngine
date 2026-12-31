// SPDX-License-Identifier: MIT
// The graded resolve: exposure, the tone curve and the grading lookup, straight into the frame's
// output. `rendering-post-processing` — "Exposure", "Tonemapping", "Colour grading", and steps 10,
// 11, 12 and 13 of "Chain order and colour space".
//
// ================================================================================================
// WHAT IT IS, AND WHAT IT IS NOT
// ================================================================================================
//
// It is `cy/fullscreen.slang`'s `fullscreenResolve` with two things added, and with everything that
// function does done by the SAME library calls in the same order — `applyExposure`, then the curve
// the specialization constant selects — so that with the metered exposure off and no table bound it
// draws the frame's resolve byte for byte, which render.grading asserts:
//
//   * THE EXPOSURE CAN BE METERED. With `exposure.y` set, the stops come from the state the metering
//     chain wrote (exposure_adapt.slang): EV100 x, turned into stops by `exposure_stops_for_ev100` —
//     `-EV100 - log2(1.2)`, the saturation-based multiplier `1 / (1.2 * 2^EV100)`. Otherwise the stops
//     are pushed, which is how a manual EV100 or a camera's aperture, shutter and ISO arrive.
//   * THE GRADE IS ONE LOOKUP, after the curve, on display-referred colour — step 12. The table is
//     indexed and stored in `display_log_encode` (src/rendering/post/include/cy/rendering/post/lut.h):
//     `log2(1 + 4096 x) / log2(4097)`, a base-two log with a linear toe, so the shadows get the
//     resolution the specification's log-space scenario asks for and black is a lattice point.
//   * THE FILM: a vignette and grain, on the graded colour as the display shows it (sRGB-encoded), so
//     that a strength looks the same in every picture — step 13, before the dither.
//
// The vertex stage is the library's own `fullscreenVertex`, compiled from cy/fullscreen.slang; this
// file's input struct matches its output (position, then TEXCOORD0) rather than importing the module,
// whose own parameter blocks would claim this pipeline's set 0.
//
// See exposure_histogram.slang for how this file is compiled.

import cy.color;
import cy.tonemap;

/// `cy::rendering::grading::GradedResolvePush`, 64 bytes.
struct CyGradedResolvePush
{
    /// x: the stops to expose by when not metered. y: 1 to read the metered EV100 instead.
    /// z: log2(1.2), the saturation constant's stops. w: the eight-bit steps to dither over, 0 for none.
    float4 exposure;
    /// x: 1 when a grading table is applied. y: the table's edge. zw: unused.
    float4 lut;
    /// The vignette: x how much it darkens a corner, y where it begins, from 0 in the middle of the
    /// picture to 1 in its corners; zw: the way to a corner, of length 1.
    float4 vignette;
    /// The grain: x its strength, y the pixels of one grain, z the picture's number. w: unused.
    float4 grain;
};

struct CyGradedResolveSet
{
    Texture2D<float4> sceneColor;
    SamplerState linearClamp;
    /// The grade, `display_log_encode`d in and out. A 2³ identity when no grade is bound, so the
    /// descriptor is always valid; `lut.x` is what decides whether it is read.
    Texture3D<float4> lut;
    /// exposure_adapt.slang's state: x is the EV100 in force.
    StructuredBuffer<float4> exposureState;
};

[[vk::binding(0, 0)]] ParameterBlock<CyGradedResolveSet> cyGradedSet;
[[vk::push_constant]] ConstantBuffer<CyGradedResolvePush> cyGradedPush;

/// The curve, as `fullscreenResolve`'s `kTonemapOperator`: 0 none, 1 Reinhard, 2 the ACES fit.
[SpecializationConstant]
const int kGradedTonemapOperator = 1;

static const float kCyDisplayToe = 4096.0;
/// log2(4097): display-linear 1 encodes to exactly 1.
static const float kCyDisplaySpan = 12.000352177480302;

struct CyGradedFragment
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

/// `sample_display_lut`: encode, one trilinear fetch at the texel centres' lattice, decode.
float3 cyGradedLookup(float3 displayLinear, float edge)
{
    let encoded = log2(1.0 + saturate(displayLinear) * kCyDisplayToe) / kCyDisplaySpan;
    let uvw = encoded * ((edge - 1.0) / edge) + 0.5 / edge;
    let graded = cyGradedSet.lut.SampleLevel(cyGradedSet.linearClamp, uvw, 0.0).rgb;
    return (exp2(saturate(graded) * kCyDisplaySpan) - 1.0) / kCyDisplayToe;
}

/// Darker towards the corners, as far from the middle in every direction: a circle, not an ellipse.
float3 cyVignette(float3 encoded, float2 uv)
{
    let away = length((uv * 2.0 - 1.0) * cyGradedPush.vignette.zw);
    return encoded * (1.0 - cyGradedPush.vignette.x * smoothstep(cyGradedPush.vignette.y, 1.0, away));
}

/// A whole number for a grain of a picture, the same on every device (PCG, three to one).
uint cyGrainHash(uint3 at)
{
    uint3 v = at * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z;
    return v.x;
}

/// One grain, from -1 to 1 and most often near 0.
float cyGrainOf(int2 cell)
{
    let hash = cyGrainHash(uint3(uint2(cell), uint(cyGradedPush.grain.z)));
    return (float(hash & 0xFFFFu) + float(hash >> 16u)) / 65535.0 - 1.0;
}

/// The film's own noise: grey, the most in the middle tones, none in black and in white.
float3 cyGrain(float3 encoded, float2 pixel)
{
    let at = pixel / cyGradedPush.grain.y - 0.5;
    let cell = int2(floor(at)) + 1;
    let within = frac(at);
    let upper = lerp(cyGrainOf(cell), cyGrainOf(cell + int2(1, 0)), within.x);
    let lower = lerp(cyGrainOf(cell + int2(0, 1)), cyGrainOf(cell + int2(1, 1)), within.x);
    let level = dot(encoded, float3(0.2126, 0.7152, 0.0722));
    let shown = 4.0 * level * (1.0 - level);
    return encoded + lerp(upper, lower, within.y) * cyGradedPush.grain.x * shown;
}

[shader("fragment")]
float4 cyGradedResolve(CyGradedFragment input) : SV_Target
{
    let scene = cyGradedSet.sceneColor.Sample(cyGradedSet.linearClamp, input.uv).rgb;
    float stops = cyGradedPush.exposure.x;
    if (cyGradedPush.exposure.y > 0.5)
    {
        stops = -cyGradedSet.exposureState[0].x - cyGradedPush.exposure.z;
    }
    let exposed = applyExposure(scene, stops);

    float3 mapped = exposed;
    if (kGradedTonemapOperator == 1)
    {
        mapped = tonemapReinhard(exposed, 4.0);
    }
    else if (kGradedTonemapOperator == 2)
    {
        mapped = tonemapAcesApproximate(exposed);
    }
    if (cyGradedPush.lut.x > 0.5)
    {
        mapped = cyGradedLookup(mapped, cyGradedPush.lut.y);
    }
    if (cyGradedPush.vignette.x > 0.0 || cyGradedPush.grain.x > 0.0)
    {
        float3 encoded = cyVignette(linearToSrgb(saturate(mapped)), input.uv);
        if (cyGradedPush.grain.x > 0.0)
        {
            encoded = cyGrain(encoded, input.position.xy);
        }
        mapped = srgbToLinear(saturate(encoded));
    }
    if (cyGradedPush.exposure.w > 0.0)
    {
        mapped = ditherForSrgb8(mapped, input.position.xy, cyGradedPush.exposure.w);
    }
    return float4(mapped, 1.0);
}
