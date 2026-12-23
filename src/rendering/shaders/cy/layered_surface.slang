// SPDX-License-Identifier: MIT
// A ground of many layers, at most four at a pixel. Part of the engine's Slang standard library.
//
// `terrain` — "Terrain material layers", "Material frequency separation", and `shader-system`'s
// material rule: this module returns a surface and never sees a light. It is the CONVENTIONAL TILED
// path `terrain` prescribes where virtual texturing is unavailable, evaluated in the pixel stage.
//
// THE PROCESSOR HALF IS cy/rendering/layered_surface/layered_surface.h, function for function and
// in this order; `render.layered_surface` runs both over the same bytes. Change one, change both.
//
// ================================================================================================
// WHAT IT COSTS, AND WHY IT DOES NOT GROW WITH THE REGION'S LAYERS
// ================================================================================================
//
// The layer map stores each texel's four dominant layers and their weights. Reading it is eight
// point fetches. A filtered read can name up to sixteen layers, so it is reduced to
// `kCyLayersPerPixel` again, and ONLY THOSE ARE SAMPLED: a region of twelve layers costs a pixel
// what a region of four does, plus eight comparisons.
//
// A TEXTURE SLOT IS NEVER INDEXED BY A PER-PIXEL VALUE. The sampling loop runs over the REGION's
// layers and skips the ones the pixel has not, so a slot is a function of the loop counter and is
// dynamically uniform. Slang's `NonUniformResourceIndex` is refused by the Metal target (see
// `surfaceOf` in cy/frame.slang), and indexing by the texel's layer would need it.
//
// GRADIENTS ARE THE CALLER'S. They are taken before the loop, once, because an implicit derivative
// inside a skipped iteration is undefined.
//
// ================================================================================================
// THE TABLE — pack_layer_table() writes it
// ================================================================================================
//
//   header (16 words)
//     0 magic 'CYLS'      1 version           2 layer count         3 words a layer
//     4 first layer word  5 index map slot    6 weight map slot     7 layer map edge, texels
//     8 region edge, m    9 height sharpness 10 features            11 tiling-break period, m
//    12 macro period, m  13 macro amplitude  14 meso period, m      15 meso amplitude
//   layers (8 words each)
//     0 colour and height slot   1 normal, roughness and occlusion slot   2 repeats a metre
//     3 normal strength          4..6 tint                                7 layer flags
//
//   colour and height     rgb albedo, a height in [0, 1]
//   normal and roughness  r, g the tangent normal's x and y remapped to [0, 1] — minus the height's
//                         slope along u and along v — b roughness, a occlusion

module layered_surface;

import cy.noise;

public static const uint kCyLayerTableMagic = 0x534C5943u;
public static const uint kCyLayerTableVersion = 1u;
/// The most layers one region may declare, and the most one pixel samples.
public static const uint kCyMaxRegionLayers = 16u;
public static const uint kCyLayersPerPixel = 4u;

/// `features`: what a tier switches off. All clear is the cheapest path this module has.
public static const uint kCyLayerNormalMaps = 1u;
public static const uint kCyLayerTilingBreak = 2u;
public static const uint kCyLayerSideProjection = 4u;

/// Layer flags. A furrowed field is a pattern with a direction, and shifting it shows the shift.
public static const uint kCyLayerKeepsPattern = 1u;

/// 1 / sqrt(3): below it, a normal's middle component contributes no projection.
static const float kCyProjectionFloor = 0.57735027;

/// Where the table's words and the textures come from. The frame reads both through its bindless
/// table; a probe reads them out of a storage buffer.
public interface ICyLayerSource
{
    uint word(uint index);
    /// One texel of a layer map, unfiltered, as the texture unit returns it: k / 255.
    float4 mapTexel(uint slot, uint2 texel);
    /// A filtered, wrapping sample with explicit gradients.
    float4 sampleGrad(uint slot, float2 uv, float2 ddx, float2 ddy);
};

/// The point to shade. `position` is metres from the region's corner, y up; the gradients are its
/// screen derivatives.
public struct CyLayerReceiver
{
    public float3 position;
    public float3 normal;
    public float3 positionDdx;
    public float3 positionDdy;
};

public struct CyLayeredSurface
{
    public float3 albedo;
    public float roughness;
    public float occlusion;
    /// The shading normal, in the receiver normal's space.
    public float3 normal;
};

/// The two planes a point is projected onto. `weight.y` is zero on ground flatter than about 35
/// degrees from its main axis, so a second projection is paid for only on a slope.
public struct CyLayerProjection
{
    public uint2 axis;
    public float2 weight;
};

float cyLayerFloat<S : ICyLayerSource>(S source, uint index)
{
    return asfloat(source.word(index));
}

float cyLayerSmoothstep(float from, float to, float value)
{
    let t = saturate((value - from) / (to - from));
    return t * t * (3.0 - 2.0 * t);
}

/// Each region layer's weight at a point: the layer map, bilinear per LAYER rather than per
/// channel, because two neighbouring texels may hold different layers in the same channel.
public void cyLayerWeights<S : ICyLayerSource>(S source, float2 position,
                                               out float weights[kCyMaxRegionLayers])
{
    for (uint clear = 0u; clear < kCyMaxRegionLayers; ++clear)
    {
        weights[clear] = 0.0;
    }
    let count = min(source.word(2), kCyMaxRegionLayers);
    let edge = source.word(7);
    let last = float(edge - 1u);
    let at = clamp(position / cyLayerFloat(source, 8) * float(edge) - 0.5, 0.0, last);
    let base = min(uint2(at), uint2(edge - 2u));
    let blend = at - float2(base);
    for (uint corner = 0u; corner < 4u; ++corner)
    {
        let offset = uint2(corner & 1u, corner >> 1u);
        let indices = source.mapTexel(source.word(5), base + offset);
        let shares = source.mapTexel(source.word(6), base + offset);
        let area = (offset.x == 1u ? blend.x : 1.0 - blend.x) *
                   (offset.y == 1u ? blend.y : 1.0 - blend.y);
        for (uint channel = 0u; channel < 4u; ++channel)
        {
            let layer = uint(indices[channel] * 255.0 + 0.5);
            if (layer < count)
            {
                weights[layer] += shares[channel] * area;
            }
        }
    }
}

/// Keep the four strongest and make them sum to one. The fifth's weight is taken OFF the four, so a
/// layer leaves the set at weight zero and the boundary where it does draws no line.
public void cyLayerBound(inout float weights[kCyMaxRegionLayers])
{
    float strongest[kCyLayersPerPixel + 1u];
    for (uint clear = 0u; clear <= kCyLayersPerPixel; ++clear)
    {
        strongest[clear] = 0.0;
    }
    for (uint layer = 0u; layer < kCyMaxRegionLayers; ++layer)
    {
        var carried = weights[layer];
        for (uint rank = 0u; rank <= kCyLayersPerPixel; ++rank)
        {
            let held = strongest[rank];
            strongest[rank] = max(held, carried);
            carried = min(held, carried);
        }
    }
    let fifth = strongest[kCyLayersPerPixel];
    var total = 0.0;
    for (uint index = 0u; index < kCyMaxRegionLayers; ++index)
    {
        weights[index] = max(weights[index] - fifth, 0.0);
        total += weights[index];
    }
    if (total <= 1.0e-5)
    {
        // Nothing painted, or five layers exactly level: the base layer, as an unpainted texel is.
        for (uint reset = 0u; reset < kCyMaxRegionLayers; ++reset)
        {
            weights[reset] = reset == 0u ? 1.0 : 0.0;
        }
        return;
    }
    for (uint scaled = 0u; scaled < kCyMaxRegionLayers; ++scaled)
    {
        weights[scaled] /= total;
    }
}

/// The largest component's plane, and the middle one's where it passes 1 / sqrt(3). The weights
/// reach zero there, which is where the middle and the smallest change places.
public CyLayerProjection cyLayerProject(float3 normal, bool sides)
{
    CyLayerProjection projection;
    projection.axis = uint2(1u, 1u);
    projection.weight = float2(1.0, 0.0);
    if (!sides)
    {
        return projection;
    }
    let size = abs(normal);
    uint major = size.x > size.y ? 0u : 1u;
    major = size.z > size[major] ? 2u : major;
    let first = (major + 1u) % 3u;
    let second = (major + 2u) % 3u;
    let middle = size[first] >= size[second] ? first : second;
    let raw = saturate((float2(size[major], size[middle]) - kCyProjectionFloor) /
                       (1.0 - kCyProjectionFloor));
    let total = raw.x + raw.y;
    projection.axis = uint2(major, middle);
    projection.weight = total > 1.0e-5 ? raw / total : float2(1.0, 0.0);
    return projection;
}

/// A plane's u and v, out of a position or a gradient: x reads (z, y), y reads (x, z), z (x, y).
float2 cyLayerPlane(float3 value, uint axis)
{
    return axis == 0u ? value.zy : (axis == 1u ? value.xz : value.xy);
}

/// `cyLayerPlane`'s inverse for a gradient: the world vector whose plane components are `slope`.
float3 cyLayerUnplane(float2 slope, uint axis)
{
    return axis == 0u ? float3(0.0, slope.y, slope.x)
                      : (axis == 1u ? float3(slope.x, 0.0, slope.y) : float3(slope, 0.0));
}

struct CyLayerTap
{
    float4 colourHeight;
    float4 normalRoughness;
};

CyLayerTap cyLayerFetch<S : ICyLayerSource>(S source, uint record, float2 uv, float2 ddx,
                                            float2 ddy)
{
    CyLayerTap tap;
    tap.colourHeight = source.sampleGrad(source.word(record), uv, ddx, ddy);
    tap.normalRoughness = source.sampleGrad(source.word(record + 1u), uv, ddx, ddy);
    return tap;
}

/// Where in its texture a patch of ground reads: a shift per patch index, from an integer hash.
float2 cyLayerPatchOffset(uint patch, uint layer)
{
    let hash = hashPcg3d(uint3(patch, layer, 0x4C59u));
    return float2(hash.xy >> 8) * (1.0 / 16777216.0);
}

/// One layer on one plane. The ground is divided into patches by a slow noise, each patch reads the
/// texture at its own shift, and the shifts cross-fade: the repeat has no lattice left for the eye.
/// `patch` is the noise times the patch count, and most of the ground is inside one patch, where it
/// costs one tap.
CyLayerTap cyLayerSample<S : ICyLayerSource>(S source, uint layer, uint record, uint features,
                                             float2 uv, float2 ddx, float2 ddy, float patch)
{
    let breaks = (features & kCyLayerTilingBreak) != 0u &&
                 (source.word(record + 7u) & kCyLayerKeepsPattern) == 0u;
    if (!breaks)
    {
        return cyLayerFetch(source, record, uv, ddx, ddy);
    }
    let here = floor(patch);
    let fade = cyLayerSmoothstep(0.3, 0.7, patch - here);
    let index = uint(here);
    if (fade <= 0.0)
    {
        return cyLayerFetch(source, record, uv + cyLayerPatchOffset(index, layer), ddx, ddy);
    }
    let next = cyLayerFetch(source, record, uv + cyLayerPatchOffset(index + 1u, layer), ddx, ddy);
    if (fade >= 1.0)
    {
        return next;
    }
    var mixed = cyLayerFetch(source, record, uv + cyLayerPatchOffset(index, layer), ddx, ddy);
    mixed.colourHeight = lerp(mixed.colourHeight, next.colourHeight, fade);
    mixed.normalRoughness = lerp(mixed.normalRoughness, next.normalRoughness, fade);
    return mixed;
}

/// The tiling break's patch coordinate on a plane.
float cyLayerPatch(float2 plane, float period, uint axis)
{
    return valueNoise(float3(plane / period, float(axis) * 7.0 + 0.5)) * 8.0;
}

/// The height's slope a tangent normal encodes, in metres a metre along u and v.
float2 cyLayerSlope(float2 encoded, float strength)
{
    let xy = encoded * 2.0 - 1.0;
    let z = sqrt(max(1.0 - dot(xy, xy), 0.01));
    return -xy / z * strength;
}

/// The broad variation tiled detail cannot carry: macro and meso, around one.
float cyLayerBroad<S : ICyLayerSource>(S source, float2 plane)
{
    let macro = valueNoise(float3(plane / cyLayerFloat(source, 12), 31.5)) * 2.0 - 1.0;
    let meso = valueNoise(float3(plane / cyLayerFloat(source, 14), 57.5)) * 2.0 - 1.0;
    return 1.0 + macro * cyLayerFloat(source, 13) + meso * cyLayerFloat(source, 15);
}

/// The surface at a point. The caller has checked the table's magic and version on the processor.
public CyLayeredSurface cyLayeredSurface<S : ICyLayerSource>(S source, CyLayerReceiver receiver)
{
    float weights[kCyMaxRegionLayers];
    cyLayerWeights(source, receiver.position.xz, weights);
    cyLayerBound(weights);

    let count = min(source.word(2), kCyMaxRegionLayers);
    let features = source.word(10);
    let sharpness = cyLayerFloat(source, 9);
    let projection =
        cyLayerProject(receiver.normal, (features & kCyLayerSideProjection) != 0u);
    float2 patches = float2(0.0);
    if ((features & kCyLayerTilingBreak) != 0u)
    {
        let period = cyLayerFloat(source, 11);
        patches.x = cyLayerPatch(cyLayerPlane(receiver.position, projection.axis.x), period,
                                 projection.axis.x);
        patches.y = projection.weight.y > 0.0
                        ? cyLayerPatch(cyLayerPlane(receiver.position, projection.axis.y), period,
                                       projection.axis.y)
                        : 0.0;
    }

    var albedo = float3(0.0);
    var roughness = 0.0;
    var occlusion = 0.0;
    var slope = float3(0.0);
    var total = 0.0;
    // EVERY LAYER OF THE REGION, AND ONLY THE PIXEL'S ARE SAMPLED. See the header comment: the slot
    // read below depends on `layer` alone.
    for (uint layer = 0u; layer < count; ++layer)
    {
        if (weights[layer] <= 0.0)
        {
            continue;
        }
        let record = source.word(4) + layer * source.word(3);
        let repeats = cyLayerFloat(source, record + 2u);
        let strength = cyLayerFloat(source, record + 3u);
        var colourHeight = float4(0.0);
        var roughOcclusion = float2(0.0);
        var layerSlope = float3(0.0);
        for (uint side = 0u; side < 2u; ++side)
        {
            let share = projection.weight[side];
            if (share <= 0.0)
            {
                continue;
            }
            let axis = projection.axis[side];
            let tap = cyLayerSample(source, layer, record, features,
                                    cyLayerPlane(receiver.position, axis) * repeats,
                                    cyLayerPlane(receiver.positionDdx, axis) * repeats,
                                    cyLayerPlane(receiver.positionDdy, axis) * repeats,
                                    patches[side]);
            colourHeight += tap.colourHeight * share;
            roughOcclusion += tap.normalRoughness.ba * share;
            layerSlope +=
                cyLayerUnplane(cyLayerSlope(tap.normalRoughness.rg, strength), axis) * share;
        }
        // HEIGHT DECIDES WHO SHOWS WHERE TWO LAYERS MEET, and an exponential decides it without an
        // edge: a layer at weight zero contributes zero whatever its height, sharpness zero is the
        // plain linear blend, and a mip that has averaged the heights away tends back to it.
        let claim = weights[layer] * exp2(sharpness * colourHeight.a);
        let tint = float3(cyLayerFloat(source, record + 4u), cyLayerFloat(source, record + 5u),
                          cyLayerFloat(source, record + 6u));
        albedo += colourHeight.rgb * tint * claim;
        roughness += roughOcclusion.x * claim;
        occlusion += roughOcclusion.y * claim;
        slope += layerSlope * claim;
        total += claim;
    }

    CyLayeredSurface surface;
    let scale = 1.0 / total;
    surface.albedo = saturate(albedo * scale * cyLayerBroad(source, receiver.position.xz));
    surface.roughness = clamp(roughness * scale, 0.02, 1.0);
    surface.occlusion = saturate(occlusion * scale);
    surface.normal = receiver.normal;
    if ((features & kCyLayerNormalMaps) != 0u)
    {
        // The part of the slope along the surface tilts the normal; the rest would only move the
        // surface along it (Mikkelsen's surface gradient, as cy/decal.slang does).
        let gradient = slope * scale;
        let along = gradient - receiver.normal * dot(receiver.normal, gradient);
        surface.normal = normalize(receiver.normal - along);
    }
    return surface;
}
