// SPDX-License-Identifier: MIT
// Bloom: a soft-thresholded, progressive downsample and upsample chain, and the energy-conserving
// composite that puts it back. Part of the engine's shader library (`shader-system`), recorded by
// `cy::rendering::pipeline::BloomRenderer` into the passes `forward/bloom_chain.h` declares.
//
// ================================================================================================
// WHAT EACH ENTRY POINT IS, AGAINST `rendering-post-processing`'s BLOOM REQUIREMENT
// ================================================================================================
//
//   bloomPrefilter   the first downsample: the SOFT THRESHOLD KNEE on every tap, then the 13-tap
//                    filter with a KARIS AVERAGE over its five groups — "to suppress fireflies"
//   bloomDownsample  every later level: the same 13 taps, plainly averaged
//   bloomUpsample    a 3x3 TENT over the coarser level, "to avoid blocky artifacts", blended over
//                    this level's own downsample by `scatter`
//   bloomComposite   scene + intensity * (bloom - prefilter(scene)) — the energy moved, not added.
//                    The optional LENS DIRT scales the bloom term by (1 + dirt * lensDirt); at
//                    its default of zero it is absent. The ANAMORPHIC stretch widens every tent.
//   bloomSteady      level 0 blended with the last frame's, moved along the motion vectors, so that
//                    a glow does not pulse as a small light covers a texel more or a texel less
//
// Every expression that decides what bloom LOOKS like has a processor twin in
// `src/rendering/post/src/effects.cpp` — `bloom_prefilter`, `karis_weight`, `bloom_level_weight`,
// `bloom_composite` — and the two are kept expression for expression, so a unit test of one is a
// statement about the other.
//
// ================================================================================================
// COORDINATES COME FROM THE PIXEL, NOT FROM THE VERTEX
// ================================================================================================
//
// The vertex stage is `cy/fullscreen.slang`'s `fullscreenVertex`, bound unchanged. Each fragment
// derives its texture coordinate from `SV_Position` and the target's reciprocal extent rather than
// from the interpolated one, so the thirteen taps land on the same source texels on every backend,
// and the composite reads the scene with `Load` — the exact texel, no filter — which is what makes
// an intensity of zero return the scene bit for bit.
//
// ================================================================================================
// THE DESCRIPTOR SET CONVENTION
// ================================================================================================
//
// Pass resources, so set 2 (`cy/backends/shader/reflection.h`). Sets 0 and 1 are the frame's and
// are neither read nor bound by these passes; the pipeline layout names them so that it is the same
// shape as every other pass in the frame. The per-pass numbers are one push constant block.
//
// The compiled modules are checked in. `src/rendering/pipeline/shaders/embed_bloom.py` regenerates
// them: it runs slangc for SPIR-V and Metal and applies the Metal slot rule its header explains.

module bloom;

import cy.color;

public struct BloomPush
{
    /// xy: reciprocal of the source extent. zw: reciprocal of the target extent.
    public float4 extents;
    /// xy: reciprocal of the detail extent (the coarser level, or the bloom). zw: unused.
    public float4 detail;
    /// x: threshold, scene units. y: the knee's half width, scene units. z: 1 / threshold, which
    /// normalises the Karis weight. w: 1 when the Karis average is on.
    public float4 threshold;
    /// x: intensity. y: scatter. z: anamorphic stretch. w: lens dirt intensity (0 is none).
    /// `bloomSteady` takes the last frame's share in x, 0 when there is none, and no other.
    public float4 blend;
};

[[vk::push_constant]]
public ConstantBuffer<BloomPush> bloomPush;

struct BloomPassSet
{
    Texture2D<float4> source;
    Texture2D<float4> detail;
    SamplerState linearClamp;
    /// The lens dirt mask, sampled over the whole frame. Bound to the source when there is none, and
    /// to the frame's motion vectors for `bloomSteady`.
    Texture2D<float4> lensDirt;
    /// The frame's depth, for `bloomSteady`; bound to the source for every other step.
    Texture2D<float4> depth;
};

[[vk::binding(0, 2)]] ParameterBlock<BloomPassSet> bloomSet;

public struct BloomFragment
{
    public float4 position : SV_Position;
    public float2 uv : TEXCOORD0;
};

/// The most a half holds. A light brighter than that is infinite in the scene's colour, and an
/// infinity here is a share of infinity over infinity in every texel the chain spreads it to.
static const float kMostLight = 65504.0;

/// `bloom_prefilter`: zero below the knee, the full excess above it, a quadratic ramp between.
float3 prefilter(float3 scene)
{
    // Written so that what is no number, which a filter makes of an infinity, is the most too.
    let colour = float3(scene.x < kMostLight ? scene.x : kMostLight,
                        scene.y < kMostLight ? scene.y : kMostLight,
                        scene.z < kMostLight ? scene.z : kMostLight);
    let threshold = bloomPush.threshold.x;
    let knee = bloomPush.threshold.y;
    let luma = luminance(colour);
    float contribution = 0.0;
    if (knee > 1e-6)
    {
        let soft = clamp(luma - threshold + knee, 0.0, 2.0 * knee);
        contribution = (soft * soft) / (4.0 * knee);
    }
    let above = max(luma - threshold, contribution);
    let scale = luma > 1e-6 ? above / luma : 0.0;
    return colour * scale;
}

float3 tap(Texture2D<float4> texture, float2 uv, bool thresholded)
{
    let colour = texture.SampleLevel(bloomSet.linearClamp, uv, 0.0).rgb;
    return thresholded ? prefilter(colour) : colour;
}

/// `karis_weight`, over luminance measured in thresholds so that it suppresses the same outlier in
/// a sun-lit scene as in a dim one.
float karisWeight(float3 group)
{
    return 1.0 / (1.0 + luminance(group) * bloomPush.threshold.z);
}

/// The weights of the 13-tap filter's five boxes.
struct BoxWeights
{
    float centre;
    float topLeft;
    float topRight;
    float bottomLeft;
    float bottomRight;
};

/// The 13-tap downsample: four overlapping 2x2 boxes and a centre one, each bilinear tap already a
/// 2x2 average. Weighted 0.5 for the centre and 0.125 for each corner box, which sums to one. On the
/// first downsample, with the Karis average on, each box is also weighted by its own Karis weight
/// and the result renormalised.
float3 downsample13(Texture2D<float4> texture, float2 uv, float2 texel, bool first)
{
    let a = tap(texture, uv + texel * float2(-2.0, -2.0), first);
    let b = tap(texture, uv + texel * float2(0.0, -2.0), first);
    let c = tap(texture, uv + texel * float2(2.0, -2.0), first);
    let d = tap(texture, uv + texel * float2(-1.0, -1.0), first);
    let e = tap(texture, uv + texel * float2(1.0, -1.0), first);
    let f = tap(texture, uv + texel * float2(-2.0, 0.0), first);
    let g = tap(texture, uv, first);
    let h = tap(texture, uv + texel * float2(2.0, 0.0), first);
    let i = tap(texture, uv + texel * float2(-1.0, 1.0), first);
    let j = tap(texture, uv + texel * float2(1.0, 1.0), first);
    let k = tap(texture, uv + texel * float2(-2.0, 2.0), first);
    let l = tap(texture, uv + texel * float2(0.0, 2.0), first);
    let m = tap(texture, uv + texel * float2(2.0, 2.0), first);

    let centre = (d + e + i + j) * 0.25;
    let topLeft = (a + b + f + g) * 0.25;
    let topRight = (b + c + g + h) * 0.25;
    let bottomLeft = (f + g + k + l) * 0.25;
    let bottomRight = (g + h + l + m) * 0.25;

    BoxWeights weights = { 0.5, 0.125, 0.125, 0.125, 0.125 };
    if (first && bloomPush.threshold.w > 0.5)
    {
        weights.centre *= karisWeight(centre);
        weights.topLeft *= karisWeight(topLeft);
        weights.topRight *= karisWeight(topRight);
        weights.bottomLeft *= karisWeight(bottomLeft);
        weights.bottomRight *= karisWeight(bottomRight);
    }
    let total = weights.centre + weights.topLeft + weights.topRight + weights.bottomLeft +
                weights.bottomRight;
    let sum = centre * weights.centre + topLeft * weights.topLeft + topRight * weights.topRight +
              bottomLeft * weights.bottomLeft + bottomRight * weights.bottomRight;
    return sum / max(total, 1e-6);
}

/// The 3x3 tent, 1-2-1 in each axis, one texel of `texture` out — horizontally, `anamorphic`
/// texels.
float3 tent(Texture2D<float4> texture, float2 uv, float2 texel)
{
    let offset = texel * float2(bloomPush.blend.z, 1.0);
    float3 sum = tap(texture, uv, false) * 4.0;
    sum += tap(texture, uv + float2(-offset.x, 0.0), false) * 2.0;
    sum += tap(texture, uv + float2(offset.x, 0.0), false) * 2.0;
    sum += tap(texture, uv + float2(0.0, -offset.y), false) * 2.0;
    sum += tap(texture, uv + float2(0.0, offset.y), false) * 2.0;
    sum += tap(texture, uv + float2(-offset.x, -offset.y), false);
    sum += tap(texture, uv + float2(offset.x, -offset.y), false);
    sum += tap(texture, uv + float2(-offset.x, offset.y), false);
    sum += tap(texture, uv + float2(offset.x, offset.y), false);
    return sum * (1.0 / 16.0);
}

float2 targetUv(BloomFragment input)
{
    return input.position.xy * bloomPush.extents.zw;
}

[shader("fragment")]
public float4 bloomPrefilter(BloomFragment input) : SV_Target
{
    let colour = downsample13(bloomSet.source, targetUv(input), bloomPush.extents.xy, true);
    return float4(colour, 1.0);
}

[shader("fragment")]
public float4 bloomDownsample(BloomFragment input) : SV_Target
{
    let colour = downsample13(bloomSet.source, targetUv(input), bloomPush.extents.xy, false);
    return float4(colour, 1.0);
}

/// `(1 - s) * own + s * tent(coarser)`: the level weights `(1 - s) s^k` that sum to one.
[shader("fragment")]
public float4 bloomUpsample(BloomFragment input) : SV_Target
{
    let uv = targetUv(input);
    let own = tap(bloomSet.source, uv, false);
    let coarser = tent(bloomSet.detail, uv, bloomPush.detail.xy);
    return float4(lerp(own, coarser, bloomPush.blend.y), 1.0);
}

/// `bloom_composite`. The scene is read with `Load`, so a zero intensity is the scene exactly.
[shader("fragment")]
public float4 bloomComposite(BloomFragment input) : SV_Target
{
    let scene = bloomSet.source.Load(int3(int2(input.position.xy), 0));
    let uv = targetUv(input);
    float3 bloom = tent(bloomSet.detail, uv, bloomPush.detail.xy);
    if (bloomPush.blend.w > 0.0)
    {
        let dirt = bloomSet.lensDirt.SampleLevel(bloomSet.linearClamp, uv, 0.0).rgb;
        bloom *= 1.0 + dirt * bloomPush.blend.w;
    }
    let moved = bloomPush.blend.x * (bloom - prefilter(scene.rgb));
    return float4(scene.rgb + moved, scene.a);
}

/// How many times brighter than anything near it now the kept light may be. A light that dims a
/// little with every texel it uncovers is steadied; one that has gone, or moved on, leaves nothing.
static const float kKeptOverPresent = 4.0;

/// The longest of `motion` and those of the four surfaces about `uv`. Gathered and not filtered: a
/// filter would mix in the texels that have none.
float2 longest(float2 motion, float2 uv)
{
    let depth = bloomSet.depth.GatherRed(bloomSet.linearClamp, uv);
    let across = bloomSet.lensDirt.GatherRed(bloomSet.linearClamp, uv);
    let down = bloomSet.lensDirt.GatherGreen(bloomSet.linearClamp, uv);
    float2 result = motion;
    for (int texel = 0; texel < 4; ++texel)
    {
        let moved = float2(across[texel], down[texel]);
        if (depth[texel] > 0.0 && dot(moved, moved) > dot(result, result))
        {
            result = moved;
        }
    }
    return result;
}

/// How many times the light about a texel may grow in a frame and still be the same light, moved by a
/// part of a texel, and how many times is certainly a light that was not there.
static const float2 kArrived = float2(2.0, 4.0);

/// Level 0, steadied. Its source is the prefilter's and its detail is what this wrote last frame.
[shader("fragment")]
public float4 bloomSteady(BloomFragment input) : SV_Target
{
    let uv = targetUv(input);
    let texel = bloomPush.extents.zw;
    let present = bloomSet.source.Load(int3(int2(input.position.xy), 0)).rgb;

    // A light's glow moves with the light, which may be beside this texel: the longest motion near
    // is its motion. Where no surface was drawn, depth is zero and there is no motion to read.
    float2 motion = float2(0.0, 0.0);
    float3 most = present;
    float now = 0.0;
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            let at = uv + float2(x, y) * texel;
            motion = longest(motion, at);
            let near = bloomSet.source.SampleLevel(bloomSet.linearClamp, at, 0.0).rgb;
            most = max(most, near);
            now += luminance(near) * float((3 - abs(x)) * (3 - abs(y)));
        }
    }
    let before = uv + motion;
    let inside = all(before >= float2(0.0, 0.0)) && all(before <= float2(1.0, 1.0));
    float share = inside ? bloomPush.blend.x : 0.0;
    if (share <= 0.0)
    {
        return float4(present, 1.0);
    }
    float then = 0.0;
    for (int row = -2; row <= 2; ++row)
    {
        for (int column = -2; column <= 2; ++column)
        {
            let at = before + float2(column, row) * texel;
            let near = bloomSet.detail.SampleLevel(bloomSet.linearClamp, at, 0.0).rgb;
            then += luminance(near) * float((3 - abs(column)) * (3 - abs(row)));
        }
    }
    // A light that was switched on or uncovered glows at once, however short it shines.
    share *= 1.0 - smoothstep(kArrived.x, kArrived.y, now / max(then, 1e-6));
    let kept = bloomSet.detail.SampleLevel(bloomSet.linearClamp, before, 0.0).rgb;
    return float4(lerp(present, min(kept, most * kKeptOverPresent), share), 1.0);
}
