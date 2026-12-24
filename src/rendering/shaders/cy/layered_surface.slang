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
// THE REPEAT IS BROKEN IN CELLS. The texture's plane is divided into hexagons, each reads the texture
// at its own shift and its own turn, and neighbours cross-fade in a band along their edge by the same
// height blend two layers meet with. Inside a cell one tap is taken, in the band two or three.
//
// GRADIENTS ARE THE CALLER'S. They are taken before the loop, once, because an implicit derivative
// inside a skipped iteration is undefined.
//
// ================================================================================================
// THE TABLE — pack_layer_table() writes it
// ================================================================================================
//
//   header (28 words)
//     0 magic 'CYLS'      1 version           2 layer count         3 words a layer
//     4 first layer word  5 index map slot    6 weight map slot     7 layer map edge, texels
//     8 region edge, m    9 height sharpness 10 features            11 tiling-break cell, repeats
//    12 macro period, m  13 macro amplitude  14 meso period, m      15 meso amplitude
//    16 wet reach, m     17 shallows, m      18..20 water colour    21 water roughness
//    22 first height word, zero for none      23 heights an edge     24 metres between heights
//    25 height of a stored zero, m            26 metres a stored step
//    27 how far up a mesh the ground climbs, m
//   layers (9 words each)
//     0 colour slot       1 normal slot    2 data slot     3 repeats a metre   4 normal strength
//     5..7 tint           8 layer flags
//   heights (one 16-bit height each, two a word, the first in the low half, row after row along x)
//
//   colour  rgb albedo
//   normal  r, g the tangent normal's x and y remapped to [0, 1], which are minus the height's slope
//           along u and along v
//   data    r roughness, g occlusion, b height in [0, 1]
//
// THREE TEXTURES, because each is what one block format holds well: BC7 fits a line through a
// block's colours, and a height or a normal in the same block bends it. The normal has BC5's two
// independent channels.

module layered_surface;

import cy.noise;

public static const uint kCyLayerTableMagic = 0x534C5943u;
public static const uint kCyLayerTableVersion = 4u;
/// The most layers one region may declare, and the most one pixel samples.
public static const uint kCyMaxRegionLayers = 16u;
public static const uint kCyLayersPerPixel = 4u;

/// `features`: what a tier switches off. All clear is the cheapest path this module has.
public static const uint kCyLayerNormalMaps = 1u;
public static const uint kCyLayerTilingBreak = 2u;
public static const uint kCyLayerSideProjection = 4u;
public static const uint kCyLayerWetShore = 8u;
public static const uint kCyLayerMeetsMeshes = 16u;

/// Layer flags. A furrowed field is a pattern with a direction, and turning a piece of it shows.
public static const uint kCyLayerKeepsPattern = 1u;

/// 1 / sqrt(3): below it, a normal's middle component contributes no projection.
static const float kCyProjectionFloor = 0.57735027;

/// How far above the water the wet edge can stray, in reaches: past it nothing is evaluated.
static const float kCyShoreLimit = 3.0;
/// What water takes from a colour: more of the red than of the blue. `cy/terrain_shade.slang`'s.
static const float3 kCyWetDarkening = float3(0.45, 0.42, 0.30);

/// How far up a mesh the ground can stray, in reaches: past it nothing is evaluated. The inverse of
/// the least `cyLayerClimb` can scale a height by.
static const float kCyClimbLimit = 4.0;

/// How far a neighbouring cell reaches into this one, in the cells' barycentric weight.
static const float kCyCellBand = 0.25;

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
    /// The height of the water beside the ground, in `position`'s space; far below it for none.
    public float water;
};

public struct CyLayeredSurface
{
    public float3 albedo;
    public float roughness;
    public float occlusion;
    /// The shading normal, in the receiver normal's space.
    public float3 normal;
    /// The layers' own height where they were sampled, in [0, 1].
    public float height;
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

/// The height's slope a tangent normal encodes, in metres a metre along u and v.
float2 cyLayerSlope(float2 encoded, float strength)
{
    let xy = encoded * 2.0 - 1.0;
    let z = sqrt(max(1.0 - dot(xy, xy), 0.01));
    return -xy / z * strength;
}

/// One layer at one place in its textures, or a blend of several.
struct CyLayerTap
{
    float3 colour;
    /// Roughness, occlusion, height.
    float3 data;
    /// The height's slope along the plane's u and v.
    float2 slope;
};

/// Where a layer is read: its record, and the plane's coordinate and gradients in repeats.
struct CyLayerCoordinate
{
    uint record;
    float2 uv;
    float2 ddx;
    float2 ddy;
};

/// Turn a plane's vector into a cell's texture, whose cosine and sine are `turn`.
float2 cyLayerTurn(float2 value, float2 turn)
{
    return float2(value.x * turn.x - value.y * turn.y, value.x * turn.y + value.y * turn.x);
}

CyLayerTap cyLayerFetch<S : ICyLayerSource>(S source, CyLayerCoordinate at, uint features,
                                            float2 offset, float2 turn)
{
    let uv = cyLayerTurn(at.uv, turn) + offset;
    let ddx = cyLayerTurn(at.ddx, turn);
    let ddy = cyLayerTurn(at.ddy, turn);
    CyLayerTap tap;
    tap.colour = source.sampleGrad(source.word(at.record), uv, ddx, ddy).rgb;
    tap.data = source.sampleGrad(source.word(at.record + 2u), uv, ddx, ddy).rgb;
    tap.slope = float2(0.0);
    if ((features & kCyLayerNormalMaps) != 0u)
    {
        let normal = source.sampleGrad(source.word(at.record + 1u), uv, ddx, ddy).rg;
        // Back out of the cell's turn, whose inverse is its mirror.
        tap.slope = cyLayerTurn(cyLayerSlope(normal, cyLayerFloat(source, at.record + 4u)),
                                float2(turn.x, -turn.y));
    }
    return tap;
}

/// The three cells round a point: their centres on the skewed lattice, and what each weighs. The
/// weights sum to one, and one of them is all of it further than the band from a cell's edge.
void cyLayerCells(float2 at, out int2 cells[3], out float weights[3])
{
    let skewed = float2(at.x - at.y * 0.57735027, at.y * 1.15470054);
    let base = int2(floor(skewed));
    let within = skewed - floor(skewed);
    let rest = 1.0 - within.x - within.y;
    let upper = rest < 0.0;
    cells[0] = upper ? base + int2(1, 1) : base;
    cells[1] = base + int2(1, 0);
    cells[2] = base + int2(0, 1);
    let raw = upper ? float3(-rest, 1.0 - within.y, 1.0 - within.x)
                    : float3(rest, within.x, within.y);
    let reach = max(raw.x, max(raw.y, raw.z)) - kCyCellBand;
    let kept = max(raw - reach, float3(0.0));
    let total = kept.x + kept.y + kept.z;
    for (uint cell = 0u; cell < 3u; ++cell)
    {
        weights[cell] = kept[cell] / total;
    }
}

/// One layer on one plane, its repeat broken unless the tier or the layer keeps it.
CyLayerTap cyLayerSample<S : ICyLayerSource>(S source, CyLayerCoordinate at, uint features,
                                             uint lane)
{
    let breaks = (features & kCyLayerTilingBreak) != 0u &&
                 (source.word(at.record + 8u) & kCyLayerKeepsPattern) == 0u;
    if (!breaks)
    {
        return cyLayerFetch(source, at, features, float2(0.0), float2(1.0, 0.0));
    }
    int2 cells[3];
    float weights[3];
    cyLayerCells(at.uv / cyLayerFloat(source, 11), cells, weights);
    let sharpness = cyLayerFloat(source, 9);
    CyLayerTap mixed;
    mixed.colour = float3(0.0);
    mixed.data = float3(0.0);
    mixed.slope = float2(0.0);
    var total = 0.0;
    for (uint cell = 0u; cell < 3u; ++cell)
    {
        if (weights[cell] <= 0.0)
        {
            continue;
        }
        let hash = hashPcg3d(uint3(uint2(cells[cell] + 1024), lane));
        // The tangent of half the angle, which needs no sine: a device's is only nearly one.
        let tangent = float(hash.z >> 8) * (2.0 / 16777216.0) - 1.0;
        let turn = float2(1.0 - tangent * tangent, 2.0 * tangent) / (1.0 + tangent * tangent);
        let tap = cyLayerFetch(source, at, features, float2(hash.xy >> 8) * (1.0 / 16777216.0),
                               (hash.x & 1u) == 0u ? turn : -turn);
        let claim = weights[cell] * exp2(sharpness * tap.data.z);
        mixed.colour += tap.colour * claim;
        mixed.data += tap.data * claim;
        mixed.slope += tap.slope * claim;
        total += claim;
    }
    mixed.colour /= total;
    mixed.data /= total;
    mixed.slope /= total;
    return mixed;
}

/// The broad variation tiled detail cannot carry: macro and meso, around one.
float cyLayerBroad<S : ICyLayerSource>(S source, float2 plane)
{
    let macro = valueNoise(float3(plane / cyLayerFloat(source, 12), 31.5)) * 2.0 - 1.0;
    let meso = valueNoise(float3(plane / cyLayerFloat(source, 14), 57.5)) * 2.0 - 1.0;
    return 1.0 + macro * cyLayerFloat(source, 13) + meso * cyLayerFloat(source, 15);
}

/// The ground's own values where water meets it.
struct CyLayerGround
{
    float3 albedo;
    float roughness;
    /// The height's slope, and the normal it will tilt.
    float3 slope;
    float3 normal;
};

/// Wet the ground beside the water, and take it to the water's own look under it.
///
/// THE EDGE FOLLOWS THE WATER'S HEIGHT and is never a line: noise carries it further up in places,
/// and what stands highest in the layer dries first. AT THE WATER IT IS WET WHATEVER THE NOISE SAYS,
/// because the noise scales the height above the water and that is zero there.
///
/// THE SHALLOWS are for water drawn as an opaque surface: it is drawn that much lower, and the
/// ground between turns into it. Water that shows the ground through it has none.
void cyLayerShore<S : ICyLayerSource>(S source, CyLayerReceiver receiver, float height,
                                      inout CyLayerGround ground)
{
    let above = receiver.position.y - receiver.water;
    let reach = cyLayerFloat(source, 16);
    if (above >= reach * kCyShoreLimit)
    {
        return;
    }
    let broad = valueNoise(float3(receiver.position.xz / 1.7, 83.5)) * 2.0 - 1.0;
    let fine = valueNoise(float3(receiver.position.xz / 0.43, 19.5)) * 2.0 - 1.0;
    let strays = 1.0 + (height * 2.0 - 1.0) * 0.25 - broad * 0.3 - fine * 0.1;
    let wet = 1.0 - smoothstep(reach * 0.4, reach, above * strays);
    ground.albedo *= 1.0 - kCyWetDarkening * wet;
    ground.roughness *= 1.0 - 0.65 * wet;
    // A film of water fills the finest relief.
    ground.slope *= 1.0 - 0.5 * wet;
    let shallows = cyLayerFloat(source, 17);
    if (shallows <= 0.0 || above >= 0.0)
    {
        return;
    }
    // Water takes the red first, so a shallow is greener than the deep and the sand still shows.
    let left = 1.0 - saturate(-above / shallows);
    let cover = 1.0 - left * left;
    let colour = float3(1.0 - left * left * left * left, cover, 1.0 - left * left * left);
    let water = float3(cyLayerFloat(source, 18), cyLayerFloat(source, 19), cyLayerFloat(source, 20));
    ground.albedo = lerp(ground.albedo, water, colour);
    // The surface is smooth as soon as there is one.
    ground.roughness = lerp(ground.roughness, cyLayerFloat(source, 21), saturate(-above / 0.02));
    ground.slope *= 1.0 - cover;
    ground.normal = normalize(lerp(ground.normal, float3(0.0, 1.0, 0.0), cover));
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

    var albedo = float3(0.0);
    var roughness = 0.0;
    var occlusion = 0.0;
    var height = 0.0;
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
        let repeats = cyLayerFloat(source, record + 3u);
        var colour = float3(0.0);
        var data = float3(0.0);
        var layerSlope = float3(0.0);
        for (uint side = 0u; side < 2u; ++side)
        {
            let share = projection.weight[side];
            if (share <= 0.0)
            {
                continue;
            }
            let axis = projection.axis[side];
            CyLayerCoordinate at;
            at.record = record;
            at.uv = cyLayerPlane(receiver.position, axis) * repeats;
            at.ddx = cyLayerPlane(receiver.positionDdx, axis) * repeats;
            at.ddy = cyLayerPlane(receiver.positionDdy, axis) * repeats;
            let tap = cyLayerSample(source, at, features, layer * 3u + axis);
            colour += tap.colour * share;
            data += tap.data * share;
            layerSlope += cyLayerUnplane(tap.slope, axis) * share;
        }
        // HEIGHT DECIDES WHO SHOWS WHERE TWO LAYERS MEET, and an exponential decides it without an
        // edge: a layer at weight zero contributes zero whatever its height, sharpness zero is the
        // plain linear blend, and a mip that has averaged the heights away tends back to it.
        let claim = weights[layer] * exp2(sharpness * data.z);
        let tint = float3(cyLayerFloat(source, record + 5u), cyLayerFloat(source, record + 6u),
                          cyLayerFloat(source, record + 7u));
        albedo += colour * tint * claim;
        roughness += data.x * claim;
        occlusion += data.y * claim;
        height += data.z * claim;
        slope += layerSlope * claim;
        total += claim;
    }

    CyLayeredSurface surface;
    let scale = 1.0 / total;
    CyLayerGround ground;
    ground.albedo = saturate(albedo * scale * cyLayerBroad(source, receiver.position.xz));
    ground.roughness = roughness * scale;
    ground.slope = slope * scale;
    ground.normal = receiver.normal;
    if ((features & kCyLayerWetShore) != 0u)
    {
        cyLayerShore(source, receiver, height * scale, ground);
    }
    surface.albedo = ground.albedo;
    surface.roughness = clamp(ground.roughness, 0.02, 1.0);
    surface.occlusion = saturate(occlusion * scale);
    surface.height = height * scale;
    surface.normal = ground.normal;
    if ((features & kCyLayerNormalMaps) != 0u)
    {
        // The part of the slope along the surface tilts the normal; the rest would only move the
        // surface along it (Mikkelsen's surface gradient, as cy/decal.slang does).
        let along = ground.slope - ground.normal * dot(ground.normal, ground.slope);
        surface.normal = normalize(ground.normal - along);
    }
    return surface;
}

// --- A mesh standing on the ground ---------------------------------------------------------------

/// The ground under a point: its height, and the way it faces.
public struct CyGroundUnder
{
    public float height;
    public float3 normal;
};

/// One stored height, in metres.
float cyLayerStoredHeight<S : ICyLayerSource>(S source, uint2 at)
{
    let index = at.y * source.word(23) + at.x;
    let pair = source.word(source.word(22) + (index >> 1));
    let stored = (index & 1u) == 0u ? pair & 0xFFFFu : pair >> 16;
    return cyLayerFloat(source, 25) + float(stored) * cyLayerFloat(source, 26);
}

/// The ground under a point, bilinear over the table's heights: two words, or four where a pair
/// straddles two.
public CyGroundUnder cyLayerGroundUnder<S : ICyLayerSource>(S source, float2 position)
{
    let edge = source.word(23);
    let spacing = cyLayerFloat(source, 24);
    let at = clamp(position / spacing, 0.0, float(edge - 1u));
    let base = min(uint2(at), uint2(edge - 2u));
    let blend = at - float2(base);
    let near = float2(cyLayerStoredHeight(source, base),
                      cyLayerStoredHeight(source, base + uint2(1u, 0u)));
    let far = float2(cyLayerStoredHeight(source, base + uint2(0u, 1u)),
                     cyLayerStoredHeight(source, base + uint2(1u, 1u)));
    let across = lerp(near, far, blend.y);
    CyGroundUnder ground;
    ground.height = lerp(across.x, across.y, blend.x);
    let alongZ = lerp(far.x - near.x, far.y - near.y, blend.x);
    ground.normal = normalize(float3(across.x - across.y, spacing, -alongZ));
    return ground;
}

/// How much of a mesh's surface is ground, `above` metres over it: all of it where the two touch,
/// none a reach further up, and never a contour, because noise carries the edge up and down.
float cyLayerClimb(float3 position, float above, float reach)
{
    if (above >= reach * kCyClimbLimit)
    {
        return 0.0;
    }
    // At the mesh's own point and not the ground's, or the edge would run straight up a wall.
    let broad = valueNoise(position / 0.61 + float3(0.0, 41.5, 0.0)) * 2.0 - 1.0;
    let fine = valueNoise(position / 0.13 + float3(0.0, 77.5, 0.0)) * 2.0 - 1.0;
    let strays = 1.0 - broad * 0.5 - fine * 0.25;
    return 1.0 - smoothstep(0.0, reach, above * strays);
}

/// The way a mesh faces where `share` of it is ground.
///
/// AN OVERHANG TURNS LESS, for it is in the mesh's own shade and would be lit as open ground, until
/// it all but touches: there it is a hairline between ground and ground.
float3 cyLayerFacing(float3 own, float3 ground, float share)
{
    let turn = share * lerp(saturate(1.0 + dot(own, ground)), 1.0, smoothstep(0.7, 1.0, share));
    let turned = lerp(own, ground, turn);
    let size = length(turned);
    // Two that face opposite ways have no direction between them.
    return size > 1.0e-3 ? turned / size : ground;
}

/// Whether the table can say where the ground meets a mesh at all.
public bool cyLayerMeets<S : ICyLayerSource>(S source)
{
    return source.word(22) != 0u && (source.word(10) & kCyLayerMeetsMeshes) != 0u;
}

/// A mesh's surface where it stands on the ground: `standing`, its own, turning into the ground's
/// toward its foot. `share` is how much of it is ground, for what a layer has no value of: metal
/// and emission. Above the band this is the heights and one comparison, and no texture is read.
///
/// THE LAYERS ARE PROJECTED BY THE MESH'S OWN NORMAL, or a rock's side would stretch them; and the
/// result faces the way the ground does, which is what hides the crease.
public CyLayeredSurface cyLayerMeet<S : ICyLayerSource>(S source, CyLayerReceiver receiver,
                                                        CyLayeredSurface standing,
                                                        out float share)
{
    share = 0.0;
    if (!cyLayerMeets(source))
    {
        return standing;
    }
    let under = cyLayerGroundUnder(source, receiver.position.xz);
    let climb = cyLayerClimb(receiver.position, receiver.position.y - under.height,
                             cyLayerFloat(source, 27));
    if (climb <= 0.0)
    {
        return standing;
    }
    let ground = cyLayeredSurface(source, receiver);
    // What stands highest in the layer climbs furthest, so the edge is grass and grit.
    share = saturate(climb + (ground.height * 2.0 - 1.0) * 2.0 * climb * (1.0 - climb));
    CyLayeredSurface met;
    met.albedo = lerp(standing.albedo, ground.albedo, share);
    met.roughness = lerp(standing.roughness, ground.roughness, share);
    met.occlusion = lerp(standing.occlusion, ground.occlusion, share);
    met.height = ground.height;
    let facing = cyLayerFacing(standing.normal, under.normal, share);
    met.normal = normalize(facing + (ground.normal - receiver.normal) * share);
    return met;
}
