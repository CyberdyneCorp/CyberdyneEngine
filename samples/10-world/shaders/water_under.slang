// SPDX-License-Identifier: MIT
// What an eye in the water sees: the water itself between it and what is in it, and the surface over
// it from below. For the ocean, the lakes and the rivers of an authored world.
//
// THE LINE. A pixel whose place on the near plane is under the surface begins in the water, and only those are drawn here: the rest
// of a half sunk picture is what it was. The line between is as sharp as the pixel, and dark for a
// little below, where the water climbs the glass.
//
// TWO DRAWS. `mediumFragment` covers the picture: it takes back what the waters drew where the pixel
// begins under them, from the picture kept from before, and puts the water before that. Then the
// surface's own mesh is drawn over it from below by `undersideFragment`.
//
// THE LIGHT IN IT falls with the depth, `underwater[1]` a metre, for the eye, for what it looks at,
// and along the way between. So red goes first, and looking down is darker than looking up.
//
// `water_under_spirv.h` and `water_under_msl.h` are made of this by
//   python3 tools/shaders/embedded_headers.py regenerate --slangc <slangc> --group sample_water_under

import cy.aerial_perspective;
import cy.cloud_shadow;
import cy.field;
import cy.noise;
import cy.volumetric_fog;

#include "water_params.slang"

/// Set 0, as water.slang has it.
struct WaterCloudShadow
{
    StructuredBuffer<uint> field;
    StructuredBuffer<float4> placement;
    StructuredBuffer<float4> aerial;
};

/// As water_body.slang has it, and the eye's place in the water.
struct UnderWaterInputs
{
    /// The frame before any water was drawn.
    Texture2D<float4> refraction;
    Texture2D<float> refractionDepth;
    Texture2D<float4> fog;
    StructuredBuffer<WaterParams> params;
    Texture2D<float> sunMap;
    StructuredBuffer<float4> sun;
    /// 0: the surface over the eye, how much it rises along x and along z, and how high it is.
    /// 1: how much of the light goes in a metre of depth; one for an inland water, whose ripples
    ///    are the wind's.
    /// 2: how wide the line is, in pixels; how many triangles of the surface there are about the eye;
    ///    one where all of the picture begins under it.
    /// 3 and on: their corners, from the eye.
    StructuredBuffer<float4> underwater;
};

[[vk::binding(0, 0)]]
ParameterBlock<WaterCloudShadow> cloudShadow;

[[vk::binding(0, 1)]]
ParameterBlock<UnderWaterInputs> water;

[[vk::push_constant]]
ConstantBuffer<WorldPush> push;

struct VertexOutput
{
    float4 clip : SV_Position;
    float3 world : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float3 color : TEXCOORD2;
};

static float surfaceLevel;
#define WATER_LEVEL surfaceLevel
#define WATER_NO_PLANAR_REFLECTION
#include "water_shading.slang"
#include "water_sun.slang"
#include "water_air.slang"
#include "water_picture.slang"
#include "water_ripples.slang"

struct VertexInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
};

[shader("vertex")]
VertexOutput undersideVertex(VertexInput input)
{
    let point = float4(input.position, 1.0);
    VertexOutput output;
    output.clip = float4(dot(push.row0, point), dot(push.row1, point), dot(push.row2, point),
                         dot(push.row3, point));
    output.world = input.position;
    output.normal = input.normal;
    output.color = float3(0.0);
    return output;
}

/// So little of what is behind the water that it is not looked for.
static const float kNothing = 0.0005;

/// How far a place is under the surface, in the level sense, metres.
float depthOf(float3 place)
{
    let surface = water.underwater[0];
    return surface.z + dot(surface.xy, place.xz) - place.y;
}

/// The same of a place on the glass, by the triangle of the surface that is over it: about an eye at
/// the edge of one the surface is no plane, and the line would leave it.
float depthAtGlass(float3 place)
{
    let count = uint(water.underwater[2].y);
    for (uint i = 0u; i < count; ++i)
    {
        let a = water.underwater[3u + 3u * i].xyz;
        let ab = water.underwater[4u + 3u * i].xyz - a;
        let ac = water.underwater[5u + 3u * i].xyz - a;
        let area = ab.x * ac.z - ab.z * ac.x;
        if (abs(area) < 1e-9)
            continue;
        let to = place.xz - a.xz;
        let u = (to.x * ac.z - to.y * ac.x) / area;
        let v = (ab.x * to.y - ab.z * to.x) / area;
        if (min(u, v) >= -1e-4 && u + v <= 1.0001)
            return a.y + u * ab.y + v * ac.y - place.y;
    }
    return depthOf(place);
}

/// How much of the pixel begins under water, and how far below the line it is, in pixels.
float beginsUnder(WaterParams params, float2 pixel, out float below)
{
    below = 1.0e6;
    if (water.underwater[2].z > 0.5)
        return 1.0;
    // Near the eye the surface is a plane and so is the glass, and the depth a line across it.
    let here = depthAtGlass(worldAt(params, pixel, 1.0));
    let step = float2(depthAtGlass(worldAt(params, pixel + float2(1.0, 0.0), 1.0)),
                      depthAtGlass(worldAt(params, pixel + float2(0.0, 1.0), 1.0))) - here;
    below = here / max(length(step), 1e-7);
    return saturate(below + 0.5);
}

/// The water that climbs the glass.
float3 climbing(float3 light, float below)
{
    let along = saturate(below / max(water.underwater[2].x, 1.0));
    return light * lerp(0.35, 1.0, along * along * (3.0 - 2.0 * along));
}

/// The sun that reaches the water about the eye, which stands for all the water it sees.
float3 sunAbout()
{
    const float3 around[4] = {float3(1.5, 0.0, 0.6), float3(-0.6, 0.0, 1.5), float3(-1.5, 0.0, -0.6),
                              float3(0.6, 0.0, -1.5)};
    float lit = 0.0;
    for (uint i = 0u; i < 4u; ++i)
        lit += 0.25 * sunReaches(around[i]);
    return push.sun.rgb * sunThroughClouds(float3(0.0)) * lit;
}

static float3 sunHere;

/// The light that the water itself gives along `metres` of `ray` from `depth` metres under, by the
/// light that is left at each depth on the way.
float3 waterLight(WaterParams params, float depth, float3 ray, float metres)
{
    let column = push.ambient.rgb + sunHere * saturate(-push.light.y);
    let extinction = max(params.extinction.rgb, float3(1e-4));
    let falls = water.underwater[1].rgb;
    let rate = max(extinction - falls * ray.y, extinction * 0.05);
    return params.inScatter.rgb * column * exp(-falls * max(depth, 0.0)) * (extinction / rate) *
           (1.0 - exp(-rate * metres));
}

/// The net that the waves draw. The strongest waves of one wind run side by side, and drew a comb:
/// their crests are bent over a few metres, and what is finer than the depth lets through is gone.
float netOfLight(WaterParams params, float3 place, float depth, float footprint)
{
    let at = place.xz + params.opticalDetail.yz;
    let seconds = params.surface.y;
    let near = float3(at * 0.55, seconds * 0.15);
    let wide = float3(at * 0.17 + 5.0, seconds * 0.06);
    let bent = 1.1 * (float2(valueNoise(near), valueNoise(near + 29.0)) - 0.5) +
               3.2 * (float2(valueNoise(wide), valueNoise(wide + 61.0)) - 0.5);
    let least = 0.12 + 0.06 * depth;
    return causticFocus(params, place.xz + bent, depth, max(footprint, least));
}

/// What the picture has of a thing in the water, as the light there leaves it: no air before it,
/// what is left of the light at its depth, and the net that the waves draw on it.
float3 sunkenLight(WaterParams params, float3 stored, float3 place, float footprint, float upright)
{
    let own = withoutAir(params, stored, place);
    let depth = max(depthOf(place), 0.0);
    let direct = push.sun.rgb * saturate(-push.light.y);
    float net = 1.0;
    if (params.surface.z > 0.0 && upright > 0.0)
    {
        let share = dot(direct, 1.0) / max(dot(direct + push.ambient.rgb, 1.0), 1e-6);
        let focus = netOfLight(params, place, depth, footprint);
        net += params.surface.z * share * exp(-params.extinction.g * depth) * (focus - 1.0) *
               sunReaches(place) * upright * smoothstep(0.0, 0.15, depth);
    }
    return own * exp(-water.underwater[1].rgb * depth) * max(net, 0.0);
}

struct MediumOutput
{
    float4 colour : SV_Target;
    float depth : SV_Depth;
};

[shader("fragment")]
MediumOutput mediumFragment(float4 clip : SV_Position)
{
    let params = water.params[0];
    surfaceLevel = water.underwater[0].z;
    let pixel = int2(clip.xy);
    let depth = water.refractionDepth.Load(int3(pixel, 0));
    let place = worldAt(params, clip.xy, max(depth, 1e-7));
    // Where derivatives are.
    let across = ddx(place);
    let down = ddy(place);
    let faces = cross(across, down);
    let upright = smoothstep(0.2, 0.7, abs(faces.y) / max(length(faces), 1e-9));

    float below;
    let covered = beginsUnder(params, clip.xy, below);
    if (covered <= 0.0)
        discard;
    sunHere = sunAbout();
    let away = length(place);
    let ray = place / away;
    let under = max(depthOf(float3(0.0)), 0.0);
    // No further than up to the surface, where that is not drawn.
    let slope = ray.y - dot(water.underwater[0].xy, ray.xz);
    let metres = min(away, slope > 1e-4 ? under / slope + 0.05 : 1.0e5);
    float3 light = waterLight(params, under, ray, metres);
    let washed = exp(-params.extinction.rgb * metres);
    if (depth > 0.0 && any(washed >= kNothing))
    {
        let stored = untonemap(water.refraction.Load(int3(pixel, 0)).rgb);
        let footprint = max(length(across.xz), length(down.xz));
        light += sunkenLight(params, stored, place, footprint, upright) * washed;
    }
    else if (slope > 1e-4 && metres < 1.0)
    {
        // The surface's mesh ends or is cut by the glass there.
        light += untonemap(water.refraction.Load(int3(pixel, 0)).rgb) * washed;
    }
    MediumOutput output;
    output.colour = float4(tonemap(climbing(light, below)), covered);
    output.depth = depth;
    return output;
}

static const uint kLookSteps = 16u;
static const uint kLookHalvings = 4u;

struct Looked
{
    float3 light;
    float3 place;
    /// 0 at the picture's edge, past which it is what stands at the edge, to 1.
    float seen;
    bool sky;
};

/// What of the picture lies along `ray`, no further than `metres`. What it goes behind stops it
/// where that is no more than `thick` metres thick.
Looked lookAlong(WaterParams params, float3 from, float3 ray, float metres, float thick)
{
    Looked result;
    result.light = float3(0.0);
    result.place = from;
    result.seen = 0.0;
    result.sky = false;
    let towards = dot(push.row3.xyz, ray);
    let wFrom = dot(push.row3, float4(from, 1.0));
    let far = towards < 0.0 ? min(metres, 0.95 * wFrom / -towards) : metres;
    float w;
    let start = projected(params, from, w);
    let whole = projected(params, from + ray * far, w);
    // It ends where it leaves the picture.
    let way = whole.xy - start.xy;
    let side = select(way > 0.0, (params.viewport.xy - 1.0 - start.xy) / max(way, 1e-4),
                      -start.xy / min(way, -1e-4));
    let end = lerp(start, whole, saturate(min(side.x, side.y)));
    float past = 0.0;
    float met = -1.0;
    for (uint i = 1u; i <= kLookSteps && met < 0.0; ++i)
    {
        let t = float(i) / float(kLookSteps);
        let point = lerp(start, end, t * t);
        bool sky;
        let deep = behind(params, point, sky);
        let reach =
            abs(1.0 / dot(params.inverse3, float4(0.0, 0.0, max(point.z, 1e-7), 1.0)) -
                1.0 / dot(params.inverse3, float4(0.0, 0.0, max(lerp(start, end, past).z, 1e-7), 1.0)));
        if (deep > 0.0 && deep < 2.0 * reach + thick)
            met = t * t;
        else
            past = t * t;
    }
    for (uint i = 0u; i < kLookHalvings && met >= 0.0; ++i)
    {
        let middle = 0.5 * (past + met);
        bool sky;
        if (behind(params, lerp(start, end, middle), sky) > 0.0)
            met = middle;
        else
            past = middle;
    }
    let at = lerp(start, end, met < 0.0 ? 1.0 : met).xy;
    let share = at / params.viewport.xy;
    let edge = min(min(share.x, 1.0 - share.x), min(share.y, 1.0 - share.y));
    let pixel = clampPixel(params, int2(at));
    let depth = water.refractionDepth.Load(int3(pixel, 0));
    result.sky = depth <= 0.0;
    // What stands before the ray's end hides what the ray meets, and is most likely more of it.
    result.seen = smoothstep(0.0, 0.2, edge);
    result.light = untonemap(water.refraction.Load(int3(pixel, 0)).rgb);
    result.place = worldAt(params, float2(pixel) + 0.5, max(depth, 1e-7));
    return result;
}

/// The surface from below is a mirror but for a window overhead, in which is all that is above it.
[shader("fragment")]
float4 undersideFragment(VertexOutput input) : SV_Target
{
    let params = water.params[0];
    surfaceLevel = input.world.y;
    let level = normalize(input.normal);
    SurfaceDetail detail;
    if (water.underwater[1].w > 0.5)
        detail = windRipples(params, level, input.world.xz);
    else
        detail = detailSurface(params, level, input.world.xz);
    float below;
    let covered = beginsUnder(params, input.clip.xy, below);
    if (covered <= 0.0)
        discard;

    sunHere = sunAbout();
    let away = length(input.world);
    let incoming = input.world / max(away, 1e-4);
    let washed = exp(-params.extinction.rgb * away);
    let between = waterLight(params, max(depthOf(float3(0.0)), 0.0), incoming, away);
    if (all(washed < kNothing))
        return float4(tonemap(climbing(between, below)), covered);

    // What of it leans away from the eye is behind what does not.
    float3 normal = detail.normal;
    normal = normalize(normal + incoming * max(0.02 - dot(normal, incoming), 0.0));
    let eta = 1.0 / (1.0 - params.surface.w);
    let cosIn = saturate(dot(normal, incoming));
    let leaves = 1.0 - eta * eta * (1.0 - cosIn * cosIn);

    // What it mirrors: the water below it, and what of that is in the picture.
    var mirrored = reflect(incoming, normal);
    mirrored = normalize(float3(mirrored.x, min(mirrored.y, -0.02), mirrored.z));
    let clear = 3.5 / max(min(params.extinction.r, min(params.extinction.g, params.extinction.b)),
                          0.02);
    let sunken = lookAlong(params, input.world, mirrored, min(clear, 60.0), 1.0e3);
    float3 mirror = waterLight(params, 0.0, mirrored, 1.0e4);
    if (sunken.seen > 0.0 && !sunken.sky)
    {
        let metres = length(sunken.place - input.world);
        let bed = waterLight(params, 0.0, mirrored, metres) +
                  sunkenLight(params, sunken.light, sunken.place, 0.1 + 0.02 * metres, 0.0) *
                      exp(-params.extinction.rgb * metres);
        // A shore that is above the water is not in its mirror.
        let sunk = smoothstep(0.0, 0.3, input.world.y - sunken.place.y);
        mirror = lerp(mirror, bed, sunken.seen * sunk);
    }

    float3 light = mirror;
    if (leaves > 0.0)
    {
        let cosOut = sqrt(leaves);
        let outgoing = normalize(eta * incoming + (cosOut - eta * cosIn) * normal);
        let up = normalize(float3(outgoing.x, max(outgoing.y, 0.01), outgoing.z));
        let roughness = min(sqrt(0.02 + detail.unresolvedSlope), 1.0);
        float3 above = oceanSkyProbe(params, up, roughness);
        let air = fogBeforeSky(params, up);
        above = above * air.transmittance + air.inScattering;
        let seen = lookAlong(params, input.world, up, 3000.0, 0.5);
        above = lerp(above, min(seen.light, float3(8.0)), seen.seen);
        let direct = push.sun.rgb * sunThroughClouds(input.world) * sunReaches(input.world);
        above += direct * push.sun.a *
                 boundedWaterHighlight(saturate(dot(outgoing, -push.light.xyz)), 0.12 + roughness * 0.3) *
                 step(0.0, -push.light.y);
        let rs = (eta * cosIn - cosOut) / max(eta * cosIn + cosOut, 1e-5);
        let rp = (cosIn - eta * cosOut) / max(cosIn + eta * cosOut, 1e-5);
        light = lerp(above, mirror, saturate(0.5 * (rs * rs + rp * rp)));
    }
    return float4(tonemap(climbing(light * washed + between, below)), covered);
}
