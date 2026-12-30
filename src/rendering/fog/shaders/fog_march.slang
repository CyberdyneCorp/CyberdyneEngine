// SPDX-License-Identifier: MIT
// Volumetric fog: the froxel volume filled with the medium, lit by the sun through the shadow map
// and by the ambient term, and integrated front to back. `rendering-post-processing` — "Volumetric
// fog".
//
// ================================================================================================
// WHAT THIS COMPUTES
// ================================================================================================
//
// One thread per (x, y) column of the volume, marching its ray from the eye through every slice
// and `steps` sub-steps a slice. At each sub-step's midpoint: the medium (the height fog and the
// authored volumes, `fog/medium.h`), the shadow map's visibility of the sun, the source term
// `J = sun_scattering * E_sun * V + scattering * L_ambient + emission`, what the lamps of the point's
// cluster add (`fog/lamps.h`), and one step of
// `rendering-post-processing`'s analytic integral. At each slice's far edge the column writes the
// transmittance and the in-scattering it has accumulated from the eye. `fog/volume.h` says why the
// four stages the requirement names are one loop, and `integrate_fog_column` in
// src/rendering/fog/src/volume.cpp is this function on the processor, statement for statement.
//
// ================================================================================================
// OUTPUT
// ================================================================================================
//
//   row 0                 the header, six texels: forward and enabled, right and tan x, up and
//                         tan y, (W, H, D, exponent), (near, far, steps, 0), the eye — written by
//                         column (0, 0), copied from the constants
//   row 1 + slice H + y   texel x: transmittance.rgb, 1;  texel W + x: in-scattering.rgb, 1
//
// `cy/volumetric_fog.slang` reads it.
//
// ================================================================================================
// THE SECOND OUTPUT: THE ATMOSPHERE'S OWN TABLE, WITH THE FOG IN IT
// ================================================================================================
//
// Compiled again with `CY_FOG_AIR_TABLE`, the march writes `sky::pack_aerial_perspective`'s layout
// instead — five header words, then (transmittance, in-scattering) per froxel, slice-major then
// row-major — into a buffer, so a consumer that already applies aerial perspective through
// `cy/aerial_perspective.slang` applies the fog with it and changes nothing else. "Aerial
// perspective from the physical atmosphere SHALL be composited consistently with fog rather than
// applied separately": when the atmosphere's table is bound (`words[4].w`), each slice's stretch of
// air is read out of it — what it transmits and what it adds between the slice's two edges — and
// marched WITH the fog as one more homogeneous medium, per channel. The air is then in front of
// the fog and behind it in the proportion they share each slice, rather than all of one in front of
// all of the other.
//
// ================================================================================================
// THE THIRD VARIANT: A HISTORY
// ================================================================================================
//
// Compiled with `CY_FOG_HISTORY`, a slice holds ONE sample, moved about inside its froxel from frame
// to frame (`volume_jitter`), averaged with what the frames before found in the same place: a
// froxel then says what is in it rather than what is at its middle, which is what a cone narrower
// than a froxel or a shadow's edge needs. What is kept is each froxel's own source and extinction
// and not the integral, because that belongs to one eye; the integral is taken afresh from them.
//
// A second sample, the PROBE, stays at the froxel's middle, and is what says whether the history
// still holds: it is not moved about, so between two frames it changes only with the light and the
// medium. Where it did, the history gives way to it. `fog/history.h` is the rule on the processor.
//
// `CY_FOG_HISTORY` is 1 for a camera that stands still, whose froxels are where they were, and 2 for
// one that moves, which has to read what is kept from between them and to look for a change at the
// place it was kept for. That is twice the work, and is not to be paid for by a still picture.
//
// ================================================================================================
// REGENERATING
// ================================================================================================
//
//   python3 src/rendering/fog/shaders/regenerate.py --slangc <build>/Development/bin/slangc
//
// which runs, from the repository root:
//
//   slangc src/rendering/fog/shaders/fog_march.slang -I src/rendering/shaders \
//          -entry cyVolumetricFog -stage compute -target spirv -profile spirv_1_5 -o fog.spv
//   slangc ... -target metal -o fog.metal
//
// and the same two again with `-D CY_FOG_AIR_TABLE=1` for the table variant and with
// `-D CY_FOG_HISTORY=1` and `=2` for the two with a history, then embed_spirv.py and embed_msl.py
// into ../src/fog_spirv.h and ../src/fog_msl.h, and clang-format over both.

import cy.cluster;
import cy.light;
import cy.noise;
#if defined(CY_FOG_AIR_TABLE)
import cy.aerial_perspective;
#endif

static const float kCyFogPi = 3.14159265358979;
static const uint kCyFogHeaderWords = 18u;
static const uint kCyFogVolumeWords = 7u;
/// `fog::kMaxFogVolumes`.
static const uint kCyFogMaxVolumes = 16u;
static const uint kCyFogHeaderTexels = 6u;
/// Where the lamps' words start, and the indirect grid's: after the header, the volumes and the lamps
/// (`fog::kFogConstantWords`). `fog::pack_fog_indirect` is the layout.
static const uint kCyFogLampBase = kCyFogHeaderWords + (kCyFogVolumeWords * kCyFogMaxVolumes);
/// `fog::kFogLampHeaderWords`, `kFogLampShadowWords`, `kMaxFogLampShadows`.
static const uint kCyFogLampHeaderWords = 4u;
static const uint kCyFogLampShadowWords = 5u;
static const uint kCyFogMaxLampShadows = 8u;
/// `fog::kMaxFogPointShadows`, `kFogPointNear`, `kFogPointGuard`, and `FogLampShadow::bias`'s default.
static const uint kCyFogMaxPointShadows = 32u;
static const float kCyFogPointNear = 0.1;
static const float kCyFogPointGuard = 4.0;
static const float kCyFogPointBias = 0.05;
static const uint kCyFogPointBase =
    kCyFogLampBase + kCyFogLampHeaderWords + (kCyFogLampShadowWords * kCyFogMaxLampShadows);
/// `fog::kMaxFogLampsPerFroxel`: no walk is longer, whatever a buffer says.
static const uint kCyFogMaxLamps = 64u;
/// `fog::kFogLampRadius`.
static const float kCyFogLampRadius = 0.05;
/// `fog::kMaxFogLampChanges`.
static const uint kCyFogMaxLampChanges = 16u;
/// The history's words, after the lamps': last frame's forward and whether there is a history, right
/// and tan x, up and tan y, what takes a relative position to last frame's from its eye and whether
/// the view is the same one, this frame's place in the froxel and how many lamps changed, last frame's planes, and for each of
/// those lamps, as it was and as it is, where it stands and how far it reaches, its axis and the cosine
/// of its cone's edge.
static const uint kCyFogHistoryBase =
    kCyFogPointBase + kCyFogMaxPointShadows;
/// The sun's cascades' words, after the history's: how many, their blend, how much of the last is used
/// and their side; the corner of the world's map; and for each its scale, offset and reach, and its
/// corner. `fog::kFogSunBase`, `kMaxFogShadowCascades`.
static const uint kCyFogSunBase =
    kCyFogHistoryBase + 6u + (2u * kCyFogMaxLampChanges);
static const uint kCyFogMaxCascades = 4u;
static const uint kCyFogIndirectBase = kCyFogSunBase + 2u + (2u * kCyFogMaxCascades);
/// `fog::kFogHistoryFrames`, `kFogHistoryMovingFrames`, `kFogHistoryTolerance`, `kFogHistoryLag`,
/// `kFogHistoryCeiling`.
static const float kCyFogHistoryFrames = 256.0;
static const float kCyFogHistoryMovingFrames = 10.0;
static const float kCyFogHistoryTolerance = 0.0015;
static const float kCyFogHistoryLag = 0.06;
static const float kCyFogHistoryCeiling = 2.0;
/// Within so many of a froxel's half widths of a lamp with a cone, the light is narrower than a
/// froxel or nearly, and a sample or two miss it more often than not. There the lamps are looked at
/// from so many places of the froxel every frame. Those are few froxels, about each lamp.
static const float kCyFogCloseWidths = 16.0;
static const uint kCyFogCloseSamples = 18u;
/// Froxels whose light, for as much medium, differs by no more than this share are alike.
static const float kCyFogEvenShare = 0.05;

struct CyFogSet
{
    /// The directional shadow map's stored depths, reversed Z. A one-texel placeholder when the
    /// frame has none, and then never read: `words[7].w` is zero.
    Texture2D<float> shadowMap;
    /// `fog::FogConstants`, word for word — `pack_fog_constants` is the layout.
    StructuredBuffer<float4> words;
#if defined(CY_FOG_AIR_TABLE)
    /// `sky::pack_aerial_perspective`'s layout, with the fog in it.
    RWStructuredBuffer<float4> table;
    /// The atmosphere's own table, read when `words[4].w` is one.
    StructuredBuffer<float4> air;
#else
    [format("rgba32f")] RWTexture2D<float4> output;
#endif
    /// The spot shadow atlas, reversed Z, and the frame's lights and cluster lists. Stand-ins when
    /// the frame gives the march no lamps, and then never read: `words[8].w` is zero.
    Texture2D<float> lampShadows;
    StructuredBuffer<Light> lights;
    StructuredBuffer<uint2> clusterHeaders;
    StructuredBuffer<uint> clusterIndices;
#if defined(CY_FOG_HISTORY)
    /// Per froxel, at (x, slice H + y): the square roots of the averaged source and extinction, and
    /// of the probe's source in two mixtures of its channels, its extinction, and how many frames
    /// the average holds. Square roots because a half float then covers the range of both.
    Texture2D<float4> previousMean;
    Texture2D<float4> previousProbe;
    [format("rgba16f")] RWTexture2D<float4> nextMean;
    [format("rgba16f")] RWTexture2D<float4> nextProbe;
#endif
};

[[vk::binding(0, 0)]] ParameterBlock<CyFogSet> cyFogSet;

float4 fogWord(uint index)
{
    return cyFogSet.words[index];
}

/// `fog_indirect_at`: the radiance cache's mean radiance on its grid, trilinear and clamped, each
/// lerp written `a + (b - a) t` as the host writes it.
float3 fogIndirectPoint(uint3 cell, float4 dims)
{
    const uint index = (cell.z * uint(dims.y) + cell.y) * uint(dims.x) + cell.x;
    return fogWord(kCyFogIndirectBase + 2u + index).xyz;
}

float3 fogIndirectAt(float3 world)
{
    const float4 origin = fogWord(kCyFogIndirectBase);
    const float4 dims = fogWord(kCyFogIndirectBase + 1u);
    const float3 local = (world - origin.xyz) / max(origin.w, 1e-6);
    const float3 coordinate = clamp(local, float3(0.0), dims.xyz - 1.0);
    const float3 lowF = floor(coordinate);
    const uint3 low = uint3(lowF);
    const uint3 high = min(low + 1u, uint3(dims.xyz) - 1u);
    const float3 t = coordinate - lowF;
    const float3 a00 = fogIndirectPoint(uint3(low.x, low.y, low.z), dims);
    const float3 b00 = fogIndirectPoint(uint3(high.x, low.y, low.z), dims);
    const float3 a10 = fogIndirectPoint(uint3(low.x, high.y, low.z), dims);
    const float3 b10 = fogIndirectPoint(uint3(high.x, high.y, low.z), dims);
    const float3 a01 = fogIndirectPoint(uint3(low.x, low.y, high.z), dims);
    const float3 b01 = fogIndirectPoint(uint3(high.x, low.y, high.z), dims);
    const float3 a11 = fogIndirectPoint(uint3(low.x, high.y, high.z), dims);
    const float3 b11 = fogIndirectPoint(uint3(high.x, high.y, high.z), dims);
    const float3 x00 = a00 + (b00 - a00) * t.x;
    const float3 x10 = a10 + (b10 - a10) * t.x;
    const float3 x01 = a01 + (b01 - a01) * t.x;
    const float3 x11 = a11 + (b11 - a11) * t.x;
    const float3 y0 = x00 + (x10 - x00) * t.y;
    const float3 y1 = x01 + (x11 - x01) * t.y;
    return y0 + (y1 - y0) * t.z;
}

/// `froxel_slice_depth`: slice i's far edge, metres along the forward axis.
float fogSliceDepth(float4 shape, float4 planes, uint slice)
{
    const float t = min(float(slice) + 1.0, shape.z) / shape.z;
    return lerp(planes.x, planes.y, pow(t, max(shape.w, 1.0)));
}

/// `henyey_greenstein`, with its clamp.
float fogPhase(float g, float cosTheta)
{
    const float clamped = clamp(g, -0.99, 0.99);
    const float squared = clamped * clamped;
    const float denominator = 1.0 + squared - (2.0 * clamped * cosTheta);
    return (1.0 - squared) / (4.0 * kCyFogPi * denominator * sqrt(max(denominator, 1e-6)));
}

/// The quaternion's rotation of a vector, as cy/core/math/quat.h writes it.
float3 fogRotate(float4 q, float3 v)
{
    const float3 t = cross(q.xyz, v) * 2.0;
    return v + t * q.w + cross(q.xyz, t);
}

/// `inside_distance` in medium.cpp.
float fogInsideDistance(float shape, float3 size, float3 local)
{
    const float radial = sqrt(local.x * local.x + local.z * local.z);
    if (shape < 0.5)
    {
        return min(size.x - abs(local.x), min(size.y - abs(local.y), size.z - abs(local.z)));
    }
    if (shape < 1.5)
    {
        return size.x - length(local);
    }
    if (shape < 2.5)
    {
        return min(size.x - radial, size.y - abs(local.y));
    }
    const float height = max(size.y, 1e-6);
    const float radius = size.x * (1.0 - (local.y / height));
    return min(min(local.y, height - local.y), radius - radial);
}

/// `value_noise` in medium.cpp: the lattice comes round after `fog::kFogNoisePeriod`.
float fogValueNoise(float3 at)
{
    const float3 cell = floor(at);
    const float3 t = at - cell;
    const float3 weight = t * t * (3.0 - (2.0 * t));
    const uint3 low = uint3(int3(cell));
    float sum = 0.0;
    for (uint corner = 0u; corner < 8u; ++corner)
    {
        const uint3 step = uint3(corner & 1u, (corner >> 1u) & 1u, corner >> 2u);
        const float3 share = select(step != 0u, weight, 1.0 - weight);
        const uint value = hashPcg3d((low + step) & 255u).x >> 8u;
        sum += float(value) * (1.0 / 16777216.0) * share.x * share.y * share.z;
    }
    return sum;
}

/// `fog_noise_factor`, of a word (drift, scale).
float fogNoiseFactor(float strength, float4 noise, float3 world)
{
    if (strength <= 0.0)
    {
        return 1.0;
    }
    const float3 moved = (world - noise.xyz) / noise.w;
    const float3 at = float3(moved.x, moved.y * 2.0, moved.z);
    float mixed = 0.0;
    [loop]
    for (uint octave = 0u; octave < 2u; ++octave)
    {
        mixed += fogValueNoise(at * float(octave + 1u)) * (float(2u - octave) / 3.0);
    }
    return 1.0 + (strength * clamp((mixed - 0.5) * 3.2, -1.0, 1.0));
}

struct FogMediumSample
{
    float extinction;
    float3 scattering;
    float3 sunScattering;
    float3 emission;
    /// `MediumSample::scattered` and `scattered_anisotropy`.
    float scattered;
    float scatteredAnisotropy;
};

void fogAddMedium(inout FogMediumSample sample, float extinction, float3 albedo, float g,
                  float3 emission, float cosToSun)
{
    sample.emission += emission;
    if (extinction <= 0.0)
    {
        return;
    }
    const float3 scattering = albedo * extinction;
    sample.extinction += extinction;
    sample.scattering += scattering;
    sample.sunScattering += scattering * fogPhase(g, cosToSun);
    const float scattered = (scattering.x + scattering.y + scattering.z) / 3.0;
    sample.scattered += scattered;
    sample.scatteredAnisotropy += scattered * g;
}

/// `sample_medium`.
FogMediumSample fogSampleMedium(float3 world, float cosToSun)
{
    FogMediumSample sample;
    sample.extinction = 0.0;
    sample.scattering = float3(0.0);
    sample.sunScattering = float3(0.0);
    sample.emission = float3(0.0);
    sample.scattered = 0.0;
    sample.scatteredAnisotropy = 0.0;

    // The global fog, and then each volume. One loop, so that the noise is in the program once: it is
    // the longest thing in it, and as long as that a program costs time where it is not even run.
    const float4 height = fogWord(15u);
    const uint count = min(uint(fogWord(6u).w), kCyFogMaxVolumes);
    for (uint entry = height.x > 0.0 ? 0u : 1u; entry <= count; ++entry)
    {
        float density = 1.0;
        float strength = 0.0;
        float4 noise = float4(0.0, 0.0, 0.0, 1.0);
        float4 medium = float4(0.0);
        float4 emission = float4(0.0);
        if (entry == 0u)
        {
            const float above = max(world.y - height.y, 0.0);
            const float4 albedo = fogWord(16u);
            density = exp(-above / max(height.z, 1e-3));
            medium = float4(albedo.xyz, height.x);
            emission.w = height.w;
            strength = albedo.w;
            noise = fogWord(17u);
        }
        else
        {
            const uint base = kCyFogHeaderWords + ((entry - 1u) * kCyFogVolumeWords);
            const float4 v0 = fogWord(base);
            const float4 v1 = fogWord(base + 1u);
            const float3 local = fogRotate(fogWord(base + 4u), world - v0.xyz);
            const float inside = fogInsideDistance(v0.w, v1.xyz, local);
            if (inside <= 0.0)
            {
                continue;
            }
            density = v1.w <= 0.0 ? 1.0 : saturate(inside / v1.w);
            medium = fogWord(base + 2u);
            emission = fogWord(base + 3u);
            noise = fogWord(base + 5u);
            strength = fogWord(base + 6u).x;
        }
        // Told to branch: flattened, the even fog of the march without a history pays a quarter more.
        [branch]
        if (strength > 0.0)
        {
            density *= fogNoiseFactor(strength, noise, world);
        }
        fogAddMedium(sample, medium.w * density, medium.xyz, emission.w, emission.xyz * density,
                     cosToSun);
    }
    return sample;
}

float fogLit(float reference, int2 corner, int2 texel, int extent)
{
    const int2 clamped = clamp(texel, int2(0, 0), int2(extent - 1, extent - 1));
    return reference >= cyFogSet.shadowMap.Load(int3(corner + clamped, 0)) ? 1.0 : 0.0;
}

/// `map_visibility`: one of the sun's maps, `index == count` being the world's. `place` is where in
/// the world's map the point is, and its depth there.
float fogMapVisibility(uint index, uint count, float3 place)
{
    float2 corner = fogWord(kCyFogSunBase + 1u).xy;
    float size = fogWord(14u).y;
    float bias = fogWord(14u).x;
    float2 uv = place.xy;
    if (index < count)
    {
        const float4 cascade = fogWord(kCyFogSunBase + 2u + (2u * index));
        const float side = fogWord(kCyFogSunBase).w;
        bias *= size / (side * cascade.x);
        size = side;
        corner = fogWord(kCyFogSunBase + 3u + (2u * index)).xy;
        uv = (uv * cascade.x) + cascade.yz;
    }
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
    {
        return 1.0;
    }
    const float reference = place.z + bias;
    const int extent = int(size);
    const int2 first = int2(corner);
    const float2 t = (uv * size) - 0.5;
    const float2 f = floor(t);
    const int2 base = int2(f);
    const float2 a = t - f;
    const float top = lerp(fogLit(reference, first, base, extent),
                           fogLit(reference, first, base + int2(1, 0), extent), a.x);
    const float bottom = lerp(fogLit(reference, first, base + int2(0, 1), extent),
                              fogLit(reference, first, base + int2(1, 1), extent), a.x);
    return lerp(top, bottom, a.y);
}

/// `fog_shadow_visibility`: a bilinear blend of four comparisons, 1 outside the map.
float fogShadowVisibility(float3 relative)
{
    if (fogWord(7u).w < 0.5)
    {
        return 1.0;
    }
    const float4 p = float4(relative, 1.0);
    const float4 q = float4(dot(fogWord(10u), p), dot(fogWord(11u), p), dot(fogWord(12u), p),
                            dot(fogWord(13u), p));
    if (q.w <= 0.0)
    {
        return 1.0;
    }
    const float3 place = q.xyz / q.w;
    const float4 cascades = fogWord(kCyFogSunBase);
    const uint count = min(uint(cascades.x), kCyFogMaxCascades);
    const float away = length(relative);
    uint index = 0u;
    while (index < count && away >= fogWord(kCyFogSunBase + 2u + (2u * index)).w)
    {
        ++index;
    }
    float own = 1.0;
    if (index < count)
    {
        const float reach = fogWord(kCyFogSunBase + 2u + (2u * index)).w;
        const float band = max(reach * cascades.y, 1e-3);
        own = 1.0 - saturate((away - (reach - band)) / band);
        own *= index + 1u == count ? cascades.z : 1.0;
    }
    float visible = 0.0;
    // The next map only in the band between the two. A loop, so that the lookup is in the program
    // once.
    for (uint step = 0u; step < 2u; ++step)
    {
        const float share = step == 0u ? own : 1.0 - own;
        if (share > 0.0)
        {
            visible += share * fogMapVisibility(index + step, count, place);
        }
    }
    return visible;
}

/// Which cluster's lights a column's point takes, as `clusterCoordOf` answers a fragment: the tiles
/// count from the top of the picture. False past what the frame's buffer holds.
bool fogLampList(float2 ndc, float viewDepth, out uint first, out uint count)
{
    const float4 counts = fogWord(kCyFogLampBase);
    const float4 dims = fogWord(kCyFogLampBase + 1u);
    const float4 depths = fogWord(kCyFogLampBase + 2u);
    const float4 lengths = fogWord(kCyFogLampBase + 3u);
    ClusterGrid grid;
    grid.dimensions = uint3(dims.xyz);
    grid.maxLightsPerCluster = uint(counts.z);
    grid.nearPlane = depths.x;
    grid.farPlane = depths.y;
    grid.sliceScale = depths.z;
    grid.sliceBias = depths.w;
    first = 0u;
    count = 0u;
    const float2 across = float2((ndc.x * 0.5) + 0.5, 0.5 - (ndc.y * 0.5));
    const uint2 tile = min(uint2(across * dims.xy), grid.dimensions.xy - 1u);
    const uint3 coord = uint3(tile, clusterSliceOf(grid, viewDepth));
    const uint header = clusterIndexOf(grid, coord) * uint(counts.w);
    if (header >= uint(lengths.x))
    {
        return false;
    }
    const uint2 list = cyFogSet.clusterHeaders[header];
    first = list.x;
    count = min(list.y, min(grid.maxLightsPerCluster, kCyFogMaxLamps));
    return count > 0u && first < uint(lengths.y);
}

float fogLampLit(float reference, float2 texel, float4 tile)
{
    const int2 at = int2(tile.xy + clamp(texel, float2(0.0), float2(tile.z - 1.0)));
    return reference >= cyFogSet.lampShadows.Load(int3(at, 0)) ? 1.0 : 0.0;
}

/// `fog_lamp_visibility`: a point is moved towards the lamp by the bias and compared in its tile.
float fogLampVisibility(uint slot, float3 relative, float3 toLamp, float distance)
{
    if (slot >= min(uint(fogWord(kCyFogLampBase).y), kCyFogMaxLampShadows))
    {
        return 1.0;
    }
    const uint base = kCyFogLampBase + kCyFogLampHeaderWords + (slot * kCyFogLampShadowWords);
    const float4 tile = fogWord(base + 4u);
    const float4 p = float4(relative + (toLamp * (tile.w / max(distance, 1e-4))), 1.0);
    const float4 q = float4(dot(fogWord(base), p), dot(fogWord(base + 1u), p),
                            dot(fogWord(base + 2u), p), dot(fogWord(base + 3u), p));
    if (q.w <= 0.0)
    {
        return 1.0;
    }
    const float2 uv = q.xy / q.w;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
    {
        return 1.0;
    }
    const float reference = q.z / q.w;
    const float2 t = (uv * tile.z) - 0.5;
    const float2 f = floor(t);
    const float2 a = t - f;
    const float top = lerp(fogLampLit(reference, f, tile),
                           fogLampLit(reference, f + float2(1.0, 0.0), tile), a.x);
    const float bottom = lerp(fogLampLit(reference, f + float2(0.0, 1.0), tile),
                              fogLampLit(reference, f + float2(1.0, 1.0), tile), a.x);
    return lerp(top, bottom, a.y);
}

/// Where a direction from a point lamp is on the face it points at: `cyLampFace` in cy/frame.slang. xy
/// the place, z how far along the face's axis, w the face.
float4 fogPointFace(float3 from)
{
    const float3 size = abs(from);
    if (size.x >= size.y && size.x >= size.z)
    {
        return from.x >= 0.0 ? float4(-from.z, from.y, size.x, 0.0)
                             : float4(from.z, from.y, size.x, 1.0);
    }
    if (size.y >= size.z)
    {
        return from.y >= 0.0 ? float4(-from.x, from.z, size.y, 2.0)
                             : float4(from.x, from.z, size.y, 3.0);
    }
    return from.z >= 0.0 ? float4(from.x, from.y, size.z, 4.0)
                         : float4(-from.x, from.y, size.z, 5.0);
}

/// `fog_lamp_visibility` for a point lamp.
float fogPointVisibility(Light lamp, float3 toLamp, float distance)
{
    if (lamp.shapeWord >= min(uint(fogWord(kCyFogLampBase + 3u).z), kCyFogMaxPointShadows))
    {
        return 1.0;
    }
    const float4 cell = fogWord(kCyFogPointBase + lamp.shapeWord);
    const float4 face = fogPointFace(-toLamp * (1.0 - (kCyFogPointBias / max(distance, 1e-4))));
    if (cell.z == 0.0 || distance <= kCyFogPointBias || face.z <= kCyFogPointNear)
    {
        return 1.0;
    }
    const float focal = 1.0 - ((2.0 * kCyFogPointGuard) / cell.z);
    const float reference = (kCyFogPointNear / (lamp.range - kCyFogPointNear)) *
                            ((lamp.range / face.z) - 1.0);
    const float2 place = face.xy * (focal / face.z);
    const float2 t = ((float2(place.x, -place.y) * 0.5) + 0.5) * cell.z - 0.5;
    const float2 f = floor(t);
    const float2 a = t - f;
    const float index = face.w;
    const float row = index >= 3.0 ? 1.0 : 0.0;
    const float4 tile = float4(cell.xy + (float2(index - (3.0 * row), row) * cell.z), cell.z, 0.0);
    const float top = lerp(fogLampLit(reference, f, tile),
                           fogLampLit(reference, f + float2(1.0, 0.0), tile), a.x);
    const float bottom = lerp(fogLampLit(reference, f + float2(0.0, 1.0), tile),
                              fogLampLit(reference, f + float2(1.0, 1.0), tile), a.x);
    return lerp(1.0, lerp(top, bottom, a.y), cell.w);
}

/// `mean_inverse_square`: 1 / d^2 averaged over a stretch, `towards` from its middle to the lamp.
float fogMeanInverseSquare(float3 towards, float3 direction, float length, float radius)
{
    const float along = dot(towards, direction);
    const float across = max(dot(towards, towards) - (along * along), 0.0);
    const float h = max(sqrt(across), radius);
    const float s = max(length, 1e-4);
    const float a = (-0.5 * s) - along;
    const float b = (0.5 * s) - along;
    return atan2(h * s, (h * h) + (a * b)) / (h * s);
}

/// How much of a cone falls on what is `blur` of its distance across: the cone's own edge, or one as
/// wide as that about the same middle where that is wider.
float fogConeEdge(Light lamp, float cosine, float blur)
{
    const float scale = lamp.spotScaleBias.x;
    if (blur * scale <= 1.0)
    {
        return saturate((cosine * scale) + lamp.spotScaleBias.y);
    }
    const float middle = (0.5 - lamp.spotScaleBias.y) / scale;
    return saturate(0.5 + ((cosine - middle) / blur));
}

/// One lamp's illuminance times the phase function: `fog_lamp_light`'s loop body. `across` is how far
/// about it the sample speaks for, metres: near a lamp its cone is narrower than a froxel, and a
/// sample would be all of it or nothing.
float3 fogLampAt(Light lamp, float3 middle, float3 direction, float length, float radius, float g,
                 float across)
{
    const bool cone = lamp.kind == kLightSpot || lamp.kind == kLightEmitter;
    if (!cone && lamp.kind != kLightPoint)
    {
        return float3(0.0);
    }
    const float3 towards = lamp.positionRelativeToCamera - middle;
    const float squared = dot(towards, towards);
    const float3 toLamp = towards * rsqrt(max(squared, 1e-8));
    const float factor = squared / max(lamp.range * lamp.range, 1e-6);
    const float window = saturate(1.0 - (factor * factor));
    float shape = window * window;
    if (cone)
    {
        const float blur = across * rsqrt(max(squared + (across * across), 1e-8));
        const float edge = fogConeEdge(lamp, -dot(toLamp, lamp.direction), blur);
        shape *= lamp.kind == kLightSpot ? edge * edge : edge;
    }
    if (shape <= 0.0)
    {
        return float3(0.0);
    }
    const float strength = lamp.intensity * shape *
                           fogMeanInverseSquare(towards, direction, length, radius) *
                           fogPhase(g, dot(direction, toLamp)) *
                           (cone ? fogLampVisibility(lamp.shapeWord, middle, towards, sqrt(squared))
                                 : fogPointVisibility(lamp, towards, sqrt(squared)));
    return lamp.color * strength;
}

/// `fog_lamp_light`, over the lights of the point's cluster.
float3 fogLampLight(FogMediumSample medium, float2 ndc, float viewDepth, float3 middle,
                    float3 direction, float length, float radius, float across, inout bool close)
{
    uint first = 0u;
    uint count = 0u;
    if (medium.scattered <= 0.0 || !fogLampList(ndc, viewDepth, first, count))
    {
        return float3(0.0);
    }
    const float g = medium.scatteredAnisotropy / max(medium.scattered, 1e-9);
    const uint lightCount = uint(fogWord(kCyFogLampBase).x);
    const uint indexCount = uint(fogWord(kCyFogLampBase + 3u).y);
    float3 arriving = float3(0.0);
    for (uint entry = 0u; entry < kCyFogMaxLamps; ++entry)
    {
        if (entry >= count || first + entry >= indexCount)
        {
            break;
        }
        const uint index = cyFogSet.clusterIndices[first + entry];
        if (index < lightCount)
        {
            const Light lamp = cyFogSet.lights[index];
            const float3 light = fogLampAt(lamp, middle, direction, length, radius, g, across);
            arriving += light;
            const float reach = length + (kCyFogCloseWidths * radius);
            close = close || (lamp.kind != kLightPoint &&
                              distance(lamp.positionRelativeToCamera, middle) < reach);
        }
    }
    return medium.scattering * arriving;
}

#if defined(CY_FOG_AIR_TABLE)
/// The air between two distances along a column's ray, out of the atmosphere's table: an
/// extinction per channel and a source term such that a homogeneous medium of the two over the
/// stretch transmits and adds exactly what the table says it does.
///
///   T = T(far) / T(near),   S = (S(far) - S(near)) / T(near),
///   sigma = -ln(T) / length,   J = S / (length * (1 - T) / (sigma * length))
///
/// with `(1 - exp(-x)) / x` taken as `1 - x / 2` below 1e-3, where the quotient loses its digits.
void fogAirStretch(float3 direction, float nearDistance, float farDistance, out float3 extinction,
                   out float3 source)
{
    CyAerialPerspectiveTable table;
    table.words = cyFogSet.air;
    const CyAerialPerspective nearAir = cyAerialPerspectiveAt(table, direction * nearDistance);
    const CyAerialPerspective farAir = cyAerialPerspectiveAt(table, direction * farDistance);
    const float length = max(farDistance - nearDistance, 1e-6);
    const float3 nearT = max(nearAir.transmittance, float3(1e-6));
    const float3 transmitted = saturate(farAir.transmittance / nearT);
    const float3 added = max(farAir.inScattering - nearAir.inScattering, float3(0.0)) / nearT;
    extinction = -log(max(transmitted, float3(1e-6))) / length;
    const float3 x = extinction * length;
    const float3 fraction = float3(x.x < 1e-3 ? 1.0 - (0.5 * x.x) : (1.0 - exp(-x.x)) / x.x,
                                   x.y < 1e-3 ? 1.0 - (0.5 * x.y) : (1.0 - exp(-x.y)) / x.y,
                                   x.z < 1e-3 ? 1.0 - (0.5 * x.z) : (1.0 - exp(-x.z)) / x.z);
    source = added / (length * fraction);
}
#endif

/// What one column's samples share.
struct FogColumn
{
    float2 ndc;
    float3 direction;
    float forwardCosine;
    float cosToSun;
};

FogColumn fogColumn(float2 cell, float4 forward, float4 right, float4 up, float4 shape)
{
    FogColumn column;
    const float ndcX = ((cell.x / float(uint(shape.x))) * 2.0) - 1.0;
    const float ndcY = ((cell.y / float(uint(shape.y))) * 2.0) - 1.0;
    column.ndc = float2(ndcX, ndcY);
    column.direction =
        normalize(forward.xyz + (right.xyz * (ndcX * right.w)) + (up.xyz * (ndcY * up.w)));
    column.forwardCosine = max(dot(column.direction, forward.xyz), 1.0e-3);
    column.cosToSun = dot(column.direction, fogWord(7u).xyz);
    return column;
}

/// The frame's light, read once a column.
struct FogFrameLight
{
    float3 eye;
    float3 worldOffset;
    float3 sunIlluminance;
    float3 ambient;
    /// The radiance cache's indirect light on its grid, where the frame gave one (`words[9].w`).
    bool indirect;
    bool lamps;
    float froxelHalfWidth;
};

struct FogLitSample
{
    float extinction;
    float3 source;
    /// Whether a lamp is so near that a sample of the froxel may well miss what others are full of.
    bool close;
};

/// The medium `along` the column's ray and the source term there, for a sub-step of length `step` that
/// speaks for `across` metres about it.
/// What a point of that medium sends to the eye: what it scatters without the lamps, and theirs.
FogLitSample fogLitBy(FogFrameLight frame, FogColumn column, float along, float step, float across,
                      FogMediumSample medium, float3 unlit)
{
    FogLitSample sample;
    sample.extinction = medium.extinction;
    sample.source = unlit;
    sample.close = false;
    if (frame.lamps)
    {
        sample.source +=
            fogLampLight(medium, column.ndc, along * column.forwardCosine,
                         frame.eye + (column.direction * along), column.direction, step,
                         max(along * frame.froxelHalfWidth, kCyFogLampRadius), across, sample.close);
    }
    return sample;
}

/// The medium at a point, and what it scatters there but for the lamps.
FogMediumSample fogMediumAt(FogFrameLight frame, FogColumn column, float along, out float3 unlit)
{
    const float3 point = frame.eye + (column.direction * along);
    const FogMediumSample medium = fogSampleMedium(point + frame.worldOffset, column.cosToSun);
    const float visibility = fogShadowVisibility(point);
    const float3 lit = frame.indirect ? fogIndirectAt(point + frame.worldOffset) : frame.ambient;
    unlit = (medium.sunScattering * frame.sunIlluminance * visibility) +
            (medium.scattering * lit) + medium.emission;
    return medium;
}

FogLitSample fogLitAt(FogFrameLight frame, FogColumn column, float along, float step, float across)
{
    float3 unlit;
    const FogMediumSample medium = fogMediumAt(frame, column, along, unlit);
    return fogLitBy(frame, column, along, step, across, medium, unlit);
}

#if defined(CY_FOG_HISTORY)
float4 fogHistoryWord(uint index)
{
    return fogWord(kCyFogHistoryBase + index);
}

/// `fog_probe_of`.
float3 fogProbeOf(FogLitSample sample)
{
    const float3 source = sample.source;
    return float3(source.x + (0.5 * source.y), source.z + (0.5 * source.y), sample.extinction);
}

/// What the frames before found in a froxel. `count` is zero where they found nothing.
struct FogKept
{
    float4 mean;
    /// Last frame's probe, as it was between the froxels about this one.
    float3 probe;
    float count;
#if CY_FOG_HISTORY == 2
    /// The probe of the nearest of them, and which that is.
    float3 nearest;
    int3 place;
    /// The brightest of their probes.
    float2 brightest;
    /// Whether they are all but alike.
    bool even;
#endif
};

/// `fog_history_coordinate`: where in last frame's volume a point of this one is, in froxels with a
/// froxel's own values at its whole number. False outside it.
bool fogHistoryCoordinate(float3 relative, float4 shape, out float3 coordinate)
{
    const float4 forward = fogHistoryWord(0u);
    const float4 right = fogHistoryWord(1u);
    const float4 up = fogHistoryWord(2u);
    const float4 planes = fogHistoryWord(5u);
    const float3 offset = relative + fogHistoryWord(3u).xyz;
    const float depth = dot(offset, forward.xyz);
    coordinate = float3(0.0);
    if (depth <= planes.x || depth >= planes.y)
    {
        return false;
    }
    const float2 uv = float2(((dot(offset, right.xyz) / (depth * right.w)) * 0.5) + 0.5,
                             ((dot(offset, up.xyz) / (depth * up.w)) * 0.5) + 0.5);
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
    {
        return false;
    }
    const float along = pow((depth - planes.x) / max(planes.y - planes.x, 1e-6), 1.0 / shape.w);
    coordinate = clamp(float3(uv * shape.xy, along * shape.z) - 0.5, float3(0.0), shape.xyz - 1.0);
    return true;
}

float4 fogKeptMean(int3 froxel, int height)
{
    const float4 stored =
        cyFogSet.previousMean.Load(int3(froxel.x, (froxel.z * height) + froxel.y, 0));
    return stored * stored;
}

/// The probe, and how many frames the mean holds.
float4 fogKeptProbe(int3 froxel, int height)
{
    const float4 stored =
        cyFogSet.previousProbe.Load(int3(froxel.x, (froxel.z * height) + froxel.y, 0));
    return float4(stored.xyz * stored.xyz, stored.w);
}

#if CY_FOG_HISTORY == 1
/// The volume stands where it stood: a froxel's own.
FogKept fogKept(uint3 froxel, float3 relative, float4 shape)
{
    const float4 probe = fogKeptProbe(int3(froxel), int(shape.y));
    FogKept kept;
    kept.mean = fogKeptMean(int3(froxel), int(shape.y));
    kept.probe = probe.xyz;
    kept.count = probe.w;
    return kept;
}
#else
/// How far a cubic through four froxels in a row is from the straight line between the middle two,
/// along each axis, `t` past `low`. `near` is the eight about the place, with x, y and z the bits of
/// their numbers. Read again every frame of a camera's turn, a mean taken between eight in straight
/// lines is soon froxels wide; with this it keeps its edges.
float4 fogKeptBent(float4 near[8], int3 low, float3 t, int3 size)
{
    const float3 bend = 0.5 * t * (1.0 - t);
    float4 bent = float4(0.0);
    for (uint corner = 0u; corner < 8u; ++corner)
    {
        const int3 side = int3(int(corner & 1u), int((corner >> 1u) & 1u), int(corner >> 2u));
        const float3 share = lerp(1.0 - t, t, float3(side));
        for (uint axis = 0u; axis < 3u; ++axis)
        {
            int3 place = low + side;
            place[axis] += side[axis] == 1 ? 1 : -1;
            const float4 beyond = fogKeptMean(clamp(place, int3(0), size - 1), size.y);
            bent += (beyond - (2.0 * near[corner]) + near[corner ^ (1u << axis)]) *
                    (share.x * share.y * share.z * bend[axis]);
        }
    }
    return bent;
}

FogKept fogKept(uint3 froxel, float3 relative, float4 shape)
{
    FogKept kept;
    kept.mean = float4(0.0);
    kept.probe = float3(0.0);
    kept.count = 0.0;
    kept.nearest = float3(0.0);
    kept.place = int3(froxel);
    kept.brightest = float2(0.0);
    kept.even = false;
    float3 coordinate;
    if (fogHistoryWord(0u).w < 0.5 || !fogHistoryCoordinate(relative, shape, coordinate))
    {
        return kept;
    }
    const int3 size = int3(shape.xyz);
    const int3 low = int3(coordinate);
    const float3 t = coordinate - float3(low);
    float4 near[8];
    float most = -1.0;
    float4 least = float4(1.0e30);
    float4 greatest = float4(0.0);
    float3 dimmest = float3(1.0e30);
    float3 lightest = float3(0.0);
    for (uint corner = 0u; corner < 8u; ++corner)
    {
        const int3 step = int3(int(corner & 1u), int((corner >> 1u) & 1u), int(corner >> 2u));
        const int3 place = min(low + step, size - 1);
        const float4 mean = fogKeptMean(place, size.y);
        const float4 probe = fogKeptProbe(place, size.y);
        const float3 share = lerp(1.0 - t, t, float3(step));
        const float weight = share.x * share.y * share.z;
        near[corner] = mean;
        kept.mean += mean * weight;
        kept.probe += probe.xyz * weight;
        kept.count += probe.w * weight;
        kept.brightest = max(kept.brightest, probe.xy);
        least = min(least, mean);
        greatest = max(greatest, mean);
        const float3 light = mean.xyz / max(mean.w, 1.0e-9);
        dimmest = min(dimmest, light);
        lightest = max(lightest, light);
        if (weight > most)
        {
            most = weight;
            kept.nearest = probe.xyz;
            kept.place = place;
        }
    }
    kept.even = all(lightest - dimmest <= kCyFogEvenShare * lightest);
    if (!kept.even)
    {
        // No brighter and no darker than the eight, which a cubic through an edge is.
        kept.mean = clamp(kept.mean - fogKeptBent(near, low, t, size), least, greatest);
    }
    return kept;
}
#endif

/// `fog_history_change`: how far the light at a place is from what it was there, as a share of the
/// larger of the two.
float fogHistoryChange(float2 now, float2 before)
{
    const float2 change = abs(now - before) / max(max(now, before), float2(1.0e-12));
    return max(change.x, change.y);
}

#if CY_FOG_HISTORY == 2
/// Where last frame's probe of a froxel was, seen along the ray it was seen along then. `frame` gets
/// last frame's eye for it, and `ndc` and the depth are this frame's, which its lamps are found by.
/// False where this frame does not see the place, and has no lamps listed for it.
bool fogProbePlace(int3 froxel, float4 shape, inout FogFrameLight frame, out FogColumn column,
                   out float along, out float over)
{
    const float4 planes = fogHistoryWord(5u);
    const float3 slice = pow((float3(float(froxel.z)) + float3(0.0, 0.5, 1.0)) / shape.z,
                             float3(max(shape.w, 1.0)));
    const float3 depths = lerp(float3(planes.x), float3(planes.y), slice);
    column = fogColumn(float2(froxel.xy) + 0.5, fogHistoryWord(0u), fogHistoryWord(1u),
                       fogHistoryWord(2u), shape);
    // The nearest slice begins at the eye.
    over = (depths.z - (froxel.z == 0 ? 0.0 : depths.x)) / column.forwardCosine;
    along = froxel.z == 0 ? 0.5 * over : (depths.x / column.forwardCosine) + (0.5 * over);
    const float3 offset = (column.direction * along) - fogHistoryWord(3u).xyz - frame.eye;
    frame.eye = -fogHistoryWord(3u).xyz;
    const float4 right = fogWord(1u);
    const float4 up = fogWord(2u);
    const float depth = dot(offset, fogWord(0u).xyz);
    column.ndc = float2(dot(offset, right.xyz) / right.w, dot(offset, up.xyz) / up.w) /
                 max(depth, 1.0e-4);
    column.forwardCosine = depth / max(along, 1.0e-6);
    return depth > 0.0 && all(abs(column.ndc) < float2(1.0));
}
#endif

/// `fog_history_thicker`: how many times as dense the medium is as it was, one where that is within
/// the rounding, and zero where it is another medium.
float fogHistoryThicker(float now, float before)
{
    if (abs(now - before) <= kCyFogHistoryTolerance * max(now, before))
    {
        return 1.0;
    }
    const float ratio = now / max(before, 1.0e-12);
    return ratio >= 0.25 && ratio <= 4.0 ? ratio : 0.0;
}

/// `fog_history_frames`: how many frames a froxel that changes by so much a frame is averaged over.
float fogHistoryFrames(float change, bool still)
{
    if (change <= kCyFogHistoryTolerance)
    {
        return still ? kCyFogHistoryFrames : kCyFogHistoryMovingFrames;
    }
    return clamp(kCyFogHistoryLag / change, 1.0, kCyFogHistoryMovingFrames);
}

/// `fog_lamp_changed`: whether a lamp that is not as it was shines, or shone, within `across` metres
/// of a point.
bool fogLampChanged(float3 relative, float across)
{
    const uint count = min(uint(fogHistoryWord(4u).w), kCyFogMaxLampChanges);
    for (uint index = 0u; index < count; ++index)
    {
        const float4 at = fogHistoryWord(6u + (index * 2u));
        const float4 axis = fogHistoryWord(7u + (index * 2u));
        const float3 away = relative - at.xyz;
        const float distance = length(away);
        if (distance <= at.w + across && dot(away, axis.xyz) >= (distance * axis.w) - across)
        {
            return true;
        }
    }
    return false;
}

#if CY_FOG_HISTORY == 2
/// Whether a probe is further from what lies between the kept ones than a moving camera's mean
/// forgives. A cone narrower than a froxel is in one probe and not in the next without anything
/// having changed, so that then the light is looked at again where the nearest of them was.
bool fogHistoryDoubtful(float3 now, float3 before)
{
    const float thicker = fogHistoryThicker(now.z, before.z);
    return thicker <= 0.0 || fogHistoryChange(now.xy, before.xy * thicker) >
                                 kCyFogHistoryLag / kCyFogHistoryMovingFrames;
}

/// What is kept, held to so many times the brightest that is or was seen about it. A froxel read
/// from between others takes a little of each, and a little more every frame, so that the light
/// beside a shadow's edge would creep into the shadow along the way the camera goes.
float3 fogHistoryHeld(float3 mean, float2 brightest)
{
    const float2 mixed = float2(mean.x, mean.z) + (0.5 * mean.y);
    const float2 share = (kCyFogHistoryCeiling * brightest) / max(mixed, float2(1.0e-12));
    return mean * min(1.0, min(share.x, share.y));
}
#endif

/// The froxel's source and extinction, from this frame's samples and the history, and what the next
/// frame is left. `nearer` is what the nearer slice saw change on the way in and this one on the way
/// out: a change that a froxel's middle does not see is often seen by its neighbour's.
FogLitSample fogResolve(uint3 froxel, FogFrameLight frame, FogColumn column, FogColumn moved,
                        float nearDepth, float farDepth, float middleDepth, float4 shape,
                        uint steps, inout float nearer)
{
    const bool still = CY_FOG_HISTORY == 1;
    const float length = max(farDepth - nearDepth, 0.0) / column.forwardCosine;
    const float start = nearDepth / column.forwardCosine;
    const float middle = start + (0.5 * length);
    const float width = middle * frame.froxelHalfWidth;
    // First, so that the wait for it is spent on the samples.
    FogKept kept = fogKept(
        froxel, frame.eye + (column.direction * (middleDepth / column.forwardCosine)), shape);
    // What a changed lamp's cone reached, or reaches, begins again.
    const float3 centre = frame.eye + (column.direction * middle);
    const bool ended = fogLampChanged(centre, width + (0.5 * length));
    const bool some = kept.count > 0.0 && !ended;
    const float3 offset = fogHistoryWord(4u).xyz;

    // The probe, and then what joins what is kept: one sample, or a cone's many beside its lamp, or
    // the froxel's sub-steps, as the march without a history takes them, where there is nothing to
    // build on or a camera that moves reads an edge. One loop, for the reason that `fogSampleMedium`
    // has one.
    FogLitSample probe;
    float4 mean = float4(0.0);
    bool close = false;
#if CY_FOG_HISTORY == 1
    uint samples = some ? 1u : steps;
#else
    uint samples = some && kept.even ? 1u : (some ? min(steps, 2u) : steps);
    // The light now where the nearest kept probe was, if that has to be known.
    FogLitSample there;
    bool doubtful = false;
    bool compared = false;
    FogFrameLight then = frame;
    FogColumn placed;
    float placedAt = 0.0;
    float placedOver = 0.0;
#endif
    uint last = samples;
    FogMediumSample medium;
    float3 unlit = float3(0.0);
    [loop]
    for (uint index = 0u; index <= last; ++index)
    {
        FogFrameLight light = frame;
        FogColumn along = column;
        float at = middle;
        float over = length;
        // The probe speaks for its whole froxel, so that a lamp in any part of it is seen to change.
        float across = max(width, 0.5 * length);
        if (index > 0u)
        {
            const float order = float(index - 1u);
            across = width;
            over = length / float(samples);
            at = start + ((order + 0.5) * over);
            if (close)
            {
                // The frame's place, and others that fill the froxel evenly.
                const float3 place =
                    frac(offset + (order * float3(0.8191725, 0.6710436, 0.5497005)));
                along = fogColumn(float2(froxel.xy) + place.xy, fogWord(0u), fogWord(1u),
                                  fogWord(2u), shape);
                const float whole = max(farDepth - nearDepth, 0.0) / along.forwardCosine;
                at = (nearDepth / along.forwardCosine) + (place.z * whole);
                over = whole / float(samples);
            }
            else if (some)
            {
                along = moved;
                const float whole = max(farDepth - nearDepth, 0.0) / moved.forwardCosine;
                at = (nearDepth / moved.forwardCosine) +
                     ((order + offset.z) * whole / float(samples));
                over = whole / float(steps);
            }
#if CY_FOG_HISTORY == 2
            if (index > samples)
            {
                light = then;
                along = placed;
                at = placedAt;
                over = placedOver;
                across = max(placedAt * frame.froxelHalfWidth, 0.5 * placedOver);
            }
#endif
        }
        // Within a froxel beside a lamp it is the lamp's light that differs, and not the medium's.
        if (!close || index > samples)
        {
            medium = fogMediumAt(light, along, at, unlit);
        }
        const FogLitSample sample = fogLitBy(light, along, at, over, across, medium, unlit);
        if (index == 0u)
        {
            probe = sample;
            close = sample.close;
            samples = close ? kCyFogCloseSamples : samples;
            last = samples;
#if CY_FOG_HISTORY == 2
            doubtful = some && fogHistoryDoubtful(fogProbeOf(sample), kept.probe);
            if (some && kept.even && !doubtful && !close)
            {
                // The froxel is like those about it: its middle is as good a sample as any.
                samples = 0u;
                last = 0u;
                mean = float4(sample.source, sample.extinction);
            }
            if (doubtful)
            {
                compared = fogProbePlace(kept.place, shape, then, placed, placedAt, placedOver);
                last += compared ? 1u : 0u;
            }
#endif
        }
#if CY_FOG_HISTORY == 2
        else if (index > samples)
        {
            there = sample;
        }
#endif
        else
        {
            mean += float4(sample.source, sample.extinction) / float(samples);
        }
    }

    float3 probed = fogProbeOf(probe);
    float count = 1.0;
    float own = ended ? 1.0 : 0.0;
    if (some)
    {
        float3 now = probed;
        float3 before = kept.probe;
        // Not where the place to look at is out of this frame's view.
        bool known = true;
#if CY_FOG_HISTORY == 2
        if (compared)
        {
            now = fogProbeOf(there);
            before = kept.nearest;
        }
        known = compared || !doubtful;
#endif
        // Mist that drifts by is as much denser or thinner in all of a froxel, and what is kept of it
        // goes along. What is looked at for a change is the light.
        const float thicker = known ? fogHistoryThicker(now.z, before.z) : 1.0;
        kept.mean *= thicker;
        if (known)
        {
            own = thicker <= 0.0 ? 1.0 : fogHistoryChange(now.xy, before.xy * thicker);
        }
#if CY_FOG_HISTORY == 2
        if (!close)
        {
            const float2 found = float2(mean.x, mean.z) + (0.5 * mean.y);
            kept.mean.xyz =
                fogHistoryHeld(kept.mean.xyz, max(max(kept.brightest * thicker, probed.xy), found));
        }
#endif
        const float change = max(own, nearer);
        // `fog_history_step`.
        const float gone = saturate((change - (0.5 * kCyFogHistoryLag)) / (2.0 * kCyFogHistoryLag));
        const float held =
            min(kept.count,
                min(fogHistoryFrames(change, still), fogHistoryWord(5u).z) - 1.0) *
            (1.0 - gone);
        const float4 blended = lerp(kept.mean, mean, 1.0 / (held + 1.0));
        mean = lerp(blended, float4(probe.source, probe.extinction), gone);
        count = held + 1.0;
        if (still && thicker == 1.0 && change <= kCyFogHistoryTolerance)
        {
            // Compared with the same probe until it differs, however slowly that comes about.
            probed = kept.probe;
        }
    }
    nearer = own;
    const uint2 texel = uint2(froxel.x, (froxel.z * uint(shape.y)) + froxel.y);
    cyFogSet.nextMean[texel] = sqrt(max(mean, float4(0.0)));
    cyFogSet.nextProbe[texel] = float4(sqrt(max(probed, float3(0.0))), count);
    FogLitSample resolved;
    resolved.source = mean.xyz;
    resolved.extinction = mean.w;
    resolved.close = close;
    return resolved;
}
#endif

[shader("compute")]
[numthreads(8, 8, 1)]
void cyVolumetricFog(uint3 id : SV_DispatchThreadID)
{
    const float4 forward = fogWord(0u);
    const float4 right = fogWord(1u);
    const float4 up = fogWord(2u);
    const float4 shape = fogWord(3u);
    const float4 planes = fogWord(4u);
    const uint width = uint(shape.x);
    const uint height = uint(shape.y);
    const uint depth = uint(shape.z);
    if (id.x == 0u && id.y == 0u)
    {
#if defined(CY_FOG_AIR_TABLE)
        // The atmosphere table's five header words: the eye is not one of them, because its
        // sampler is handed offsets from the eye.
        for (uint word = 0u; word < 4u; ++word)
        {
            cyFogSet.table[word] = fogWord(word);
        }
        cyFogSet.table[4u] = float4(planes.x, planes.y, 1.0, 0.0);
#else
        for (uint texel = 0u; texel < kCyFogHeaderTexels; ++texel)
        {
            cyFogSet.output[uint2(texel, 0u)] = fogWord(texel);
        }
#endif
    }
    if (id.x >= width || id.y >= height)
    {
        return;
    }

    const FogColumn column = fogColumn(float2(id.xy) + 0.5, forward, right, up, shape);
    const float3 direction = column.direction;
    const float forwardCosine = column.forwardCosine;
    FogFrameLight frame;
    frame.eye = fogWord(5u).xyz;
    frame.worldOffset = fogWord(6u).xyz;
    frame.sunIlluminance = fogWord(8u).xyz;
    frame.ambient = fogWord(9u).xyz;
    frame.indirect = fogWord(9u).w > 0.5;
    frame.lamps = fogWord(8u).w > 0.5;
    frame.froxelHalfWidth = right.w / float(width);
    const uint steps = max(uint(planes.z), 1u);
#if defined(CY_FOG_HISTORY)
    const FogColumn moved =
        fogColumn(float2(id.xy) + fogHistoryWord(4u).xy, forward, right, up, shape);
    float nearer = 0.0;
    float nearDepth = 0.0;
#endif

    float previous = 0.0;
#if defined(CY_FOG_AIR_TABLE)
    const bool withAir = planes.w > 0.5;
    float3 carried = float3(1.0);
#else
    float carried = 1.0;
#endif
    float3 scattered = float3(0.0);
    for (uint slice = 0u; slice < depth; ++slice)
    {
        const float distance = fogSliceDepth(shape, planes, slice) / forwardCosine;
#if defined(CY_FOG_HISTORY)
        // The froxel's mean, integrated over its whole length.
        const uint substeps = 1u;
#else
        const uint substeps = steps;
#endif
        const float step = max(distance - previous, 0.0) / float(substeps);
#if defined(CY_FOG_AIR_TABLE)
        float3 airExtinction = float3(0.0);
        float3 airSource = float3(0.0);
        if (withAir)
        {
            fogAirStretch(direction, previous, distance, airExtinction, airSource);
        }
#endif
        for (uint sub = 0u; sub < substeps; ++sub)
        {
#if defined(CY_FOG_HISTORY)
            const float farDepth = fogSliceDepth(shape, planes, slice);
            const float middleDepth =
                lerp(planes.x, planes.y, pow((float(slice) + 0.5) / shape.z, max(shape.w, 1.0)));
            const FogLitSample medium =
                fogResolve(uint3(id.xy, slice), frame, column, moved, nearDepth, farDepth,
                           middleDepth, shape, steps, nearer);
            nearDepth = farDepth;
#else
            const float along = previous + ((float(sub) + 0.5) * step);
            const FogLitSample medium = fogLitAt(frame, column, along, step, 0.0);
#endif
#if defined(CY_FOG_AIR_TABLE)
            // Fog and air as one medium over the sub-step, per channel.
            const float3 extinction3 = (max(medium.extinction, 0.0) + airExtinction) * step;
            const float3 transmitted = exp(-extinction3);
            const float3 sigma = max(float3(medium.extinction) + airExtinction, float3(1e-6));
            const float3 integrated =
                float3(extinction3.x > 1e-6 ? (1.0 - transmitted.x) / sigma.x : step,
                       extinction3.y > 1e-6 ? (1.0 - transmitted.y) / sigma.y : step,
                       extinction3.z > 1e-6 ? (1.0 - transmitted.z) / sigma.z : step);
            scattered += (medium.source + airSource) * integrated * carried;
            carried *= transmitted;
#else
            // `integrate_froxel`: the analytic integral of a homogeneous sub-step.
            const float extinction = max(medium.extinction, 0.0) * step;
            const float sliceTransmittance = exp(-extinction);
            const float integrated = extinction > 1e-6
                                         ? (1.0 - sliceTransmittance) / max(medium.extinction, 1e-6)
                                         : step;
            scattered += medium.source * integrated * carried;
            carried *= sliceTransmittance;
#endif
        }
        previous = distance;
#if defined(CY_FOG_AIR_TABLE)
        const uint froxel = (slice * height * width) + (id.y * width) + id.x;
        cyFogSet.table[5u + (froxel * 2u)] = float4(carried, 0.0);
        cyFogSet.table[5u + (froxel * 2u) + 1u] = float4(scattered, 0.0);
#else
        const uint row = 1u + (slice * height) + id.y;
        cyFogSet.output[uint2(id.x, row)] = float4(carried, carried, carried, 1.0);
        cyFogSet.output[uint2(width + id.x, row)] = float4(scattered, 1.0);
#endif
    }
}
