// SPDX-License-Identifier: MIT
// The water of an authored world that is not its ocean: lakes and pools.
//
// It is shaded with the ocean's terms, water_shading.slang: the bed seen through the column, the
// waves of the wind, caustics, Fresnel, the sun and the foam of the shore. What differs is what is
// around it. Its surface is flat between its shores, so every wave is drawn by the pixel. There can
// be many, each at its own height, so none has a mirrored picture of the world: what it reflects is
// traced through the picture and the depth of the frame, and where that leaves the picture it is
// the sky. And the air is the world's volumetric fog, `cy.volumetric_fog`, if there is any.
//
// `opticalDetail.w` is one where there is fog, and `sea.w` is how much foam there is, 0 to 1.
//
// `water_body_spirv.h` and `water_body_msl.h` are made of this by
//   python3 tools/shaders/embedded_headers.py regenerate --slangc <slangc> --group sample_water_body

import cy.aerial_perspective;
import cy.underwater;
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

struct WaterBodySurface
{
    /// The frame before these waters were drawn.
    Texture2D<float4> refraction;
    Texture2D<float> refractionDepth;
    /// `fog::FogPass`'s texture, read only where there is fog.
    Texture2D<float4> fog;
    /// One for each water, `push.eye.w` which.
    StructuredBuffer<WaterParams> params;
};

[[vk::binding(0, 0)]]
ParameterBlock<WaterCloudShadow> cloudShadow;

[[vk::binding(0, 1)]]
ParameterBlock<WaterBodySurface> water;

[[vk::push_constant]]
ConstantBuffer<WorldPush> push;

struct VertexInput
{
    [[vk::location(0)]] float3 position : POSITION;
};

struct VertexOutput
{
    float4 clip : SV_Position;
    float3 world : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float3 color : TEXCOORD2;
};

#define WATER_NO_PLANAR_REFLECTION
#include "water_shading.slang"

[shader("vertex")]
VertexOutput bodyVertex(VertexInput input)
{
    let point = float4(input.position, 1.0);
    VertexOutput output;
    output.clip = float4(dot(push.row0, point), dot(push.row1, point), dot(push.row2, point),
                         dot(push.row3, point));
    output.world = input.position;
    output.normal = float3(0.0, 1.0, 0.0);
    // No crest of the mesh breaks here.
    output.color = float3(0.02, 0.0, 0.0);
    return output;
}

struct BodyFog : ICyFogVolumeSource
{
    float4 texel(int2 coordinate) { return water.fog.Load(int3(coordinate, 0)); }
};

CyFogAtPoint fogTo(WaterParams params, float3 world)
{
    CyFogAtPoint clear;
    clear.transmittance = float3(1.0);
    clear.inScattering = float3(0.0);
    if (params.opticalDetail.w < 0.5)
        return clear;
    BodyFog fog;
    var air = cyFogAt(fog, world);
    air.inScattering = untonemap(air.inScattering);
    return air;
}

/// The fog in front of the sky along `ray`. There is fog only for what is in the picture, so a ray
/// that goes up and out of it, or back, has the fog of the nearest that does not.
CyFogAtPoint fogBeforeSky(WaterParams params, float3 ray)
{
    if (params.opticalDetail.w < 0.5)
        return fogTo(params, ray);
    let forward = water.fog.Load(int3(0, 0, 0)).xyz;
    let ahead = dot(ray, forward);
    return fogTo(params, (ray + forward * max(0.3 - ahead, 0.0)) * 9000.0);
}

/// The bed's own light: the picture has it through the air of the whole way to it, and there is
/// none under the surface.
float3 withoutAir(WaterParams params, float3 stored, float3 point)
{
    let air = fogTo(params, point);
    return max(stored - air.inScattering, float3(0.0)) / max(air.transmittance, float3(0.02));
}

// WHAT IT REFLECTS. A ray across the picture in steps that grow with their distance from the
// surface, so that a shore close by is met and a hill far off is reached, and then halved onto the
// surface it went behind.
static const uint kTraceSteps = 28;
static const uint kTraceHalvings = 5;
/// How far a ray goes, metres.
static const float kTraceMetres = 4000.0;

struct Traced
{
    /// In pixels.
    float2 at;
    /// 0 where the sky is reflected that is not in the picture, to 1.
    float seen;
};

float3 projected(WaterParams params, float3 world, out float w)
{
    let p = float4(world, 1.0);
    w = dot(push.row3, p);
    let ndc = float3(dot(push.row0, p), dot(push.row1, p), dot(push.row2, p)) / w;
    return float3((ndc.xy * float2(0.5, -0.5) + 0.5) * params.viewport.xy, ndc.z);
}

/// How far behind the picture's surface a point of the ray is, metres; negative before it.
float behind(WaterParams params, float3 point, out bool sky)
{
    let pixel = clampPixel(params, int2(point.xy));
    let depth = water.refractionDepth.Load(int3(pixel, 0));
    sky = depth <= 0.0;
    let ndc = float3((float2(pixel) + 0.5) / params.viewport.xy * float2(2.0, -2.0) +
                         float2(-1.0, 1.0),
                     0.0);
    let held = 1.0 / dot(params.inverse3, float4(ndc.xy, max(depth, 1e-7), 1.0));
    let ray = 1.0 / dot(params.inverse3, float4(ndc.xy, max(point.z, 1e-7), 1.0));
    return sky ? -1.0 : ray - held;
}

static const uint kColumnSteps = 6;

/// How steeply `pixel` is seen up from `from`, and nothing where it is sky.
bool climbs(WaterParams params, float3 from, float2 pixel, out float climb)
{
    let at = clampPixel(params, int2(pixel));
    let depth = water.refractionDepth.Load(int3(at, 0));
    let up = worldAt(params, float2(at) + 0.5, max(depth, 1e-7)) - from;
    climb = up.y / max(length(up.xz), 0.1);
    return depth > 0.0;
}

/// What a ray that leaves the picture at `at` meets. The slope that stands at the edge of it goes
/// on past it, so the ray meets what climbs as steeply as itself in that column of the picture.
/// Where even the top of the picture does not, the slope most likely ends a little above.
Traced goesOn(WaterParams params, float3 from, float3 ray, float2 at)
{
    Traced result;
    result.at = at;
    result.seen = 0.0;
    let wanted = ray.y / max(length(ray.xz), 0.05);
    float before = -1.0e3;
    for (uint i = 0u; i <= kColumnSteps; ++i)
    {
        let pixel = float2(at.x, at.y * (1.0 - float(i) / float(kColumnSteps)));
        float climb;
        if (!climbs(params, from, pixel, climb))
            break;
        if (climb >= wanted)
        {
            let back = saturate((climb - wanted) / max(climb - before, 1e-4));
            result.at.y = i == 0u ? pixel.y : pixel.y + back * at.y / float(kColumnSteps);
            result.seen = 1.0;
            return result;
        }
        before = climb;
        result.at = pixel;
        result.seen = 1.0 - smoothstep(0.05, 0.6, wanted - climb);
    }
    return result;
}

Traced trace(WaterParams params, float3 from, float3 ray)
{
    Traced result;
    result.at = float2(0.0);
    result.seen = 0.0;
    float w0;
    float w1;
    // Up to where the ray would come past the eye.
    let towards = dot(push.row3.xyz, ray);
    let wFrom = dot(push.row3, float4(from, 1.0));
    let far = towards < 0.0 ? min(kTraceMetres, 0.95 * wFrom / -towards) : kTraceMetres;
    let start = projected(params, from, w0);
    let end = projected(params, from + ray * far, w1);
    float past = 0.0;
    float met = -1.0;
    let size = params.viewport.xy;
    // The share of the way at which it leaves the picture.
    let way = end.xy - start.xy;
    let side = select(way > 0.0, (size - 1.0 - start.xy) / max(way, 1e-4),
                      -start.xy / min(way, -1e-4));
    let leaves = saturate(min(side.x, side.y));
    for (uint i = 1u; i <= kTraceSteps; ++i)
    {
        let t = float(i) / float(kTraceSteps);
        let share = t * t * leaves;
        let point = lerp(start, end, share);
        bool sky;
        let deep = behind(params, point, sky);
        // What stands in front of the ray's whole step does not stop it.
        let before = lerp(start, end, past);
        let reach = abs(1.0 / dot(params.inverse3, float4(0.0, 0.0, max(point.z, 1e-7), 1.0)) -
                        1.0 / dot(params.inverse3, float4(0.0, 0.0, max(before.z, 1e-7), 1.0)));
        if (deep > 0.0 && deep < 2.0 * reach + 1.0)
        {
            met = share;
            break;
        }
        past = share;
    }
    if (met < 0.0)
    {
        // Nothing in its way.
        let last = lerp(start, end, leaves).xy;
        let depth = water.refractionDepth.Load(int3(clampPixel(params, int2(last)), 0));
        if (leaves < 1.0 || depth > 0.0)
            return goesOn(params, from, ray, last);
        result.at = last;
        result.seen = 1.0;
        return result;
    }
    for (uint i = 0u; i < kTraceHalvings; ++i)
    {
        let middle = 0.5 * (past + met);
        bool sky;
        if (behind(params, lerp(start, end, middle), sky) > 0.0)
            met = middle;
        else
            past = middle;
    }
    result.at = lerp(start, end, met).xy;
    result.seen = 1.0;
    return result;
}

/// The picture around a point of it, wider where the water is rough.
float3 pictureAround(WaterParams params, float2 at, float roughness)
{
    let base = at - 0.5;
    let radius = 0.5 + 2.5 * roughness * params.viewport.y / 1080.0;
    float3 sum = 0.0;
    const float2 taps[4] = {float2(0.35, 0.94), float2(-0.94, 0.35), float2(-0.35, -0.94),
                            float2(0.94, -0.35)};
    for (uint i = 0u; i < 4u; ++i)
    {
        let pixel = clampPixel(params, int2(round(base + taps[i] * radius)));
        // One spark must not paint the water.
        sum += min(untonemap(water.refraction.Load(int3(pixel, 0)).rgb), float3(8.0));
    }
    return sum * 0.25;
}

float3 reflectedWorld(WaterParams params, float3 world, float3 normal, float3 toEye,
                      float unresolvedSlope)
{
    var ray = reflect(-toEye, normal);
    // A ripple that turns it down would see the water beside it, which sees the sky.
    ray = normalize(float3(ray.x, max(abs(ray.y), 0.02), ray.z));
    let roughness = min(sqrt(params.caustic.w * params.caustic.w + unresolvedSlope), 1.0);
    float3 sky = oceanSkyProbe(params, ray, roughness);
    let air = fogBeforeSky(params, ray);
    sky = sky * air.transmittance + air.inScattering;
    let traced = trace(params, world, ray);
    if (traced.seen <= 0.0)
        return sky;
    return lerp(sky, pictureAround(params, traced.at, roughness), traced.seen);
}

/// The ripples of so little water are nearly all of one length, and a few plane waves of one length
/// are a lattice. No wind blows as evenly as that: bend their crests over a few metres, and let them
/// be higher where it touches down and lower between.
SurfaceDetail windRipples(WaterParams params, float3 flat, float2 xz)
{
    let place = xz + params.opticalDetail.yz;
    let seconds = params.surface.y;
    let near = float3(place * 0.31, seconds * 0.05);
    let wide = float3(place * 0.083, seconds * 0.02);
    let bent = 0.9 * (float2(valueNoise(near), valueNoise(near + 19.0)) - 0.5) +
               4.0 * (float2(valueNoise(wide), valueNoise(wide + 43.0)) - 0.5);
    var detail = detailSurface(params, flat, xz + bent);
    let gust = 0.5 * valueNoise(float3(place * 0.035, seconds * 0.06)) +
               0.5 * valueNoise(float3(place * 0.11 + 7.0, seconds * 0.11));
    let height = lerp(0.35, 1.25, smoothstep(0.25, 0.75, gust));
    detail.normal = normalize(float3(detail.normal.x * height, detail.normal.y,
                                     detail.normal.z * height));
    detail.unresolvedSlope *= height * height;
    return detail;
}

/// The surface as the eye has it through the fog before it, `seenThroughAir`'s sums.
float3 throughFog(WaterParams params, float3 world, float3 own, float3 reflected, float fresnel,
                  float3 foamLight, float foam)
{
    let air = fogTo(params, world);
    let surface = fresnel * reflected + own * air.transmittance + (1.0 - fresnel) * air.inScattering;
    return lerp(surface, foamLight * air.transmittance + air.inScattering, foam);
}

[shader("fragment")]
float4 lakeFragment(VertexOutput input) : SV_Target
{
    let params = water.params[uint(push.eye.w)];
    let toEye = normalize(push.eye.xyz - input.world);
    let detail = windRipples(params, input.normal, input.world.xz);
    let normal = detail.normal;
    let direct = push.sun.rgb * sunThroughClouds(input.world);
    let columnLight = push.ambient.rgb + direct * saturate(-push.light.y);
    CyAerialPerspectiveTable noTable;
    noTable.words = cloudShadow.aerial;

    // There is no wave of the mesh to bend what is seen through it, so half of the ripples does.
    let bending = normalize(lerp(input.normal, normal, 0.5));
    let bed = findWaterBed<true>(input, params, bending, normal);
    float3 refracted = refractedRadiance<false, true>(input, params, noTable, bed, direct, columnLight);
    if (params.opticalDetail.w > 0.5 && bed.bentDepth > 0.0)
    {
        // What the air added on the way below the surface, taken off what came through the water.
        let stored = untonemap(water.refraction.Load(int3(bed.bentPixel, 0)).rgb);
        let transmittance = exp(-params.extinction.rgb * bed.path);
        refracted = max(refracted + (withoutAir(params, stored, bed.bed) - stored) * transmittance,
                        float3(0.0));
    }
    let fresnel = waterFresnel<true>(params, normal, toEye);
    let glitter = direct * push.sun.a *
                  sunHighlight<true>(params, input.normal, normal, toEye, detail.unresolvedSlope);
    let reflected = reflectedWorld(params, input.world, normal, toEye, detail.unresolvedSlope);

    var foam = waterFoam<true>(input, params, bed, 0.0);
    foam.total *= params.sea.w;
    foam.base *= params.sea.w;
    let foamLight = foamRadiance<true>(foam, direct, saturate(dot(input.normal, -push.light.xyz)));
    let coverage = bed.hasBed ? swashCoverage(foam.filmColumn, saturate(foam.total)) : 1.0;
    let own = (1.0 - fresnel) * refracted + glitter;
    return float4(tonemap(throughFog(params, input.world, own, reflected, fresnel, foamLight,
                                     foam.total)),
                  coverage);
}
