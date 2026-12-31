// SPDX-License-Identifier: MIT
// The water surface samples/10-world draws when water shading is on: reflection, refraction with
// absorption over the water column, shoreline foam and caustics on the bed.
//
// ================================================================================================
// WHAT THIS SHADER IS, AND WHAT IT READS
// ================================================================================================
//
// `water` — "Water surface shading": the closure "SHALL account for: reflection, refraction,
// wavelength-dependent absorption and scattering through the water column, surface roughness,
// normals, and foam coverage", and "Colour with depth SHALL follow physically-inspired attenuation
// over the water column thickness". This is the fragment stage that evaluates those terms for the
// one water body the world has. Its inputs are two pictures the stage draws before the frame's
// opaque pass, with `world.slang`'s own pipeline, and one block of numbers:
//
//   the refraction   the terrain alone, drawn with the frame's camera, colour and depth. What lies
//                    under the surface at every pixel, and how far below it lies.
//   the reflection   the sky, the terrain, the stars and the plants drawn MIRRORED in the water
//                    plane, with a near plane moved onto the water so nothing below it is drawn.
//   the parameters   the body's optics from `water::WaterOptics` — extinction and in-scatter per
//                    channel and the Fresnel reflectance at normal incidence — the inverse of the
//                    frame's world-to-clip matrix, and the wave trains the caustics are derived from.
//
// Both pictures are written by `world.slang`'s fragment stage, which tonemaps before it stores. So
// every read is taken back to radiance through `untonemap()` before any light is added, and the
// result goes through the same `tonemap()` on the way out: absorption is multiplicative on
// radiance, not on a display value.
//
// ================================================================================================
// WHY THE REFLECTION IS PLANAR AND NOT SCREEN-SPACE
// ================================================================================================
//
// The one body this frame draws is a sea at one mean level, which is the case a planar reflection
// is exact for: every reflected ray is the eye's ray mirrored in one plane. A screen-space trace
// cannot reflect what is off the top of the screen — the hilltops and the sky above the frame,
// which is most of what a fjord reflects from a low camera — and would need the opaque pass's depth,
// which this frame's transparent stage has no way to read without a copy the assembly does not
// declare. The mirrored picture costs one extra draw of the world and needs no fallback: the sky
// dome is in it, so wherever no hill is reflected the sky already is.
//
// ================================================================================================
// THE AIR IN FRONT OF THE WATER, APPLIED ONCE
// ================================================================================================
//
// `atmosphere-sky-and-clouds` — "Aerial perspective": distance attenuation "SHALL be produced by
// the atmosphere model" and "applied to opaque shading". The sea is read through the same table
// the land is, `sky::AerialPerspectiveTable` through `cy/aerial_perspective.slang`, bound as the
// third binding of set 0 exactly as world.slang binds it. What makes the water different from the
// land is that two of its three terms were ALREADY drawn through the air by world.slang's lit path,
// so applying the table to the finished colour would haze them twice:
//
//   the refraction   the bed was hazed over the whole line from the eye to the bed, but the only
//                    air on that line is in front of the surface; below it is water. So the stored
//                    bed is taken back to the radiance it was lit with — the table's own
//                    transmittance and in-scattering at the bed's position, inverted — before the
//                    column is laid over it, and the column's result is then seen through the air
//                    between the eye and the surface, once.
//   the reflection   a reflected hill was hazed over its distance from the eye, which is the
//                    length of the mirrored ray eye -> surface -> hill short by a fraction
//                    2 h e / r^2 for a hill h metres up, an eye e metres up and r metres away:
//                    already the air of the whole reflected path, the part in front of the surface
//                    included. The mirrored
//                    dome is the sky itself, which is the in-scattering of the whole path to space.
//                    So the reflected picture is NOT attenuated again, and only the rest of the
//                    surface's in-scattering is added, weighted by what the mirror does not cover.
//
// With T and S the table's transmittance and in-scattering between the eye and the surface, and F
// the Fresnel weight, the eye then receives
//
//   F reflected + T ((1 - F) refracted + glitter) + (1 - F) S
//
// which is `T L + S` for the surface's own light L when the reflected picture holds T R + S for
// the reflected light R — the land's rule, term for term — and foam, which covers the surface,
// takes `T foam + S`. With the table's `enabled` word zero nothing is read and the colour is the
// one this shader drew before the air was applied, operation for operation.
//
// ================================================================================================
// REGENERATING
// ================================================================================================
//
//   slangc water.slang -I ../../../src/rendering/shaders -target spirv -profile spirv_1_5 \
//          -entry waterVertex -stage vertex   -o water_vertex.spv
//   slangc water.slang -I ../../../src/rendering/shaders -target spirv -profile spirv_1_5 \
//          -entry waterFragment -stage fragment -o water_fragment.spv
//   python3 embed_spirv.py water_spirv.h \
//          kWaterVertexSpirv=water_vertex.spv \
//          kWaterFragmentSpirv=water_fragment.spv
//   slangc water.slang -I ../../../src/rendering/shaders -target metal \
//          -entry waterVertex -stage vertex -o water_vertex.metal
//   slangc water.slang -I ../../../src/rendering/shaders -target metal \
//          -entry waterFragment -stage fragment -o water_fragment.metal
//   python3 embed_msl.py water_msl.h \
//          kWaterVertexMsl=water_vertex.metal \
//          kWaterFragmentMsl=water_fragment.metal
//   clang-format -i water_spirv.h water_msl.h

import cy.aerial_perspective;
import cy.underwater;
import cy.cloud_shadow;
import cy.field;
import cy.noise;

#include "water_params.slang"

/// Set 0: the cloud shadow field, exactly as world.slang declares it, so the water's sun is the one
/// the rest of the world is lit by. DECLARED FIRST, for the Metal buffer order world.slang explains.
struct WaterCloudShadow
{
    StructuredBuffer<uint> field;
    StructuredBuffer<float4> placement;
    /// `sky::pack_aerial_perspective()`'s words for this frame's camera, world.slang's binding 2.
    StructuredBuffer<float4> aerial;
};

/// Set 1: what only the water reads.
struct WaterSurface
{
    Texture2D<float4> refraction;
    Texture2D<float> refractionDepth;
    Texture2D<float4> reflection;
    StructuredBuffer<WaterParams> params;
};

[[vk::binding(0, 0)]]
ParameterBlock<WaterCloudShadow> cloudShadow;

[[vk::binding(0, 1)]]
ParameterBlock<WaterSurface> water;

[[vk::push_constant]]
ConstantBuffer<WorldPush> push;

struct VertexInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float3 color : COLOR;
};

struct VertexOutput
{
    float4 clip : SV_Position;
    float3 world : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float3 color : TEXCOORD2;
};

[shader("vertex")]
VertexOutput waterVertex(VertexInput input)
{
    let point = float4(input.position, 1.0);
    VertexOutput output;
    output.clip = float4(dot(push.row0, point), dot(push.row1, point), dot(push.row2, point),
                         dot(push.row3, point));
    output.world = input.position;
    output.normal = input.normal;
    output.color = input.color;
    return output;
}

#include "water_shading.slang"

/// The water's colour, with the air in front of it when `kAir` and exactly as it was drawn before
/// aerial perspective when not. Copies chosen once in the entry point, the off copy the body from
/// before operation for operation. One body branching on the table's word as it went — with the
/// same arithmetic on the off path — moved one sea pixel by one 8-bit step on 14 of 192 frames of
/// the sample's day with aerial perspective off, which is the driver's code generation and not
/// the arithmetic; these copies compare 192 of 192 (`evidence/frame-identity.txt`).
float4 shadeWater<let kAir : bool, let kDetail : bool>(VertexOutput input,
                                                       CyAerialPerspectiveTable table)
{
    let params = water.params[0];

    float3 normal = normalize(input.normal);
    let toEye = normalize(push.eye.xyz - input.world);
    let away = dot(normal, toEye);
    if (away < 0.0)
    {
        // From in the water, its underside. From above it, the slope behind a wave, which a mesh of
        // long triangles shows past where the smoothed normal has turned from the eye: bent back to
        // edge on, for turned about it would mirror what is under the water.
        normal = push.eye.y < input.world.y ? -normal : normalize(normal - (away - 1e-3) * toEye);
    }
    // The detail spectrum perturbs the reflection, Fresnel, the sun and the glow; the mesh's own
    // normal keeps the refraction's guard and the foam's light.
    SurfaceDetail detail;
    detail.normal = normal;
    detail.folding = 0.0;
    detail.unresolvedSlope = 0.0;
    if (kDetail)
    {
        detail = detailSurface(params, normal, input.world.xz);
    }
    let opticalNormal = detail.normal;
    let direct = push.sun.rgb * sunThroughClouds(input.world);
    let lambert = saturate(dot(normal, -push.light.xyz));
    // The light the column scatters back towards the eye: the sky's and the sun's, as they reach the
    // surface. The column's in-scatter colour is an albedo, like the colour it replaces was.
    let columnLight = push.ambient.rgb + direct * saturate(-push.light.y);

    let bed = findWaterBed<kDetail>(input, params, normal, opticalNormal);
    float3 refracted =
        refractedRadiance<kAir, kDetail>(input, params, table, bed, direct, columnLight);
    if (kDetail)
    {
        refracted += crestTransmission(input, params, opticalNormal, toEye, direct);
    }

    // --- THE SURFACE: Schlick's Fresnel between the refracted column and the mirrored world.
    float3 reflected;
    if (kDetail)
    {
        reflected = detailedReflection(input, params, bed.pixel, normal, opticalNormal, toEye,
                                       detail.unresolvedSlope);
    }
    else
    {
        let reflectedPixel =
            clampPixel(params, bed.pixel + int2(round(normal.xz * params.viewport.w)));
        reflected = untonemap(water.reflection.Load(int3(reflectedPixel, 0)).rgb);
    }
    let fresnel = waterFresnel<kDetail>(params, opticalNormal, toEye);
    let glitter = direct *
                  sunHighlight<kDetail>(params, normal, opticalNormal, toEye, detail.unresolvedSlope) *
                  push.sun.a;

    let foam = waterFoam<kDetail>(input, params, bed, detail.folding);
    float coverage = 1.0;
    // The film thins to nothing at the waterline, per pixel: the edge follows the smoothed bed,
    // not the mesh's triangles where they cut the terrain.
    if (kDetail && bed.hasBed && toEye.y > 0.0)
    {
        coverage = swashCoverage(foam.filmColumn, saturate(foam.total));
    }
    let foamLight = foamRadiance<kDetail>(foam, direct, lambert);
    if (kAir)
    {
        return float4(tonemap(seenThroughAir(table, input.world, refracted, reflected, fresnel,
                                             glitter, foamLight, foam.total)),
                      coverage);
    }
    let lit = lerp(refracted, reflected, fresnel) + glitter;
    return float4(tonemap(lerp(lit, foamLight, foam.total)), coverage);
}

int2 submergedLookup(WaterParams params, float3 point, int2 fallback)
{
    let p = float4(point, 1.0);
    let w = dot(push.row3, p);
    if (w <= 0.001)
        return fallback;
    let ndc = float2(dot(push.row0, p), dot(push.row1, p)) / w;
    let fraction = ndc * float2(0.5, -0.5) + 0.5;
    if (any(fraction < 0.0) || any(fraction >= 1.0))
        return fallback;
    return clampPixel(params, int2(fraction * params.viewport.xy));
}

/// Optics of the underside; a ray outside Snell's window reflects instead of tinting the sky.
float4 shadeSubmergedSurface(VertexOutput input, WaterParams params)
{
    let incoming = normalize(input.world - push.eye.xyz);
    float3 normal = normalize(input.normal);
    if (dot(normal, incoming) > 0.0)
        normal = -normal;
    let cosIn = saturate(-dot(normal, incoming));
    let eta = params.dive.w;
    let discriminant = 1.0 - eta * eta * (1.0 - cosIn * cosIn);
    let pixel = int2(input.clip.xy);
    let path = length(input.world - push.eye.xyz);
    let probe = max(12.0, path * 2.0);
    let direct = push.sun.rgb * sunThroughClouds(input.world) * saturate(-push.light.y);
    let medium = params.inScatter.rgb * (push.ambient.rgb + 0.35 * direct) * params.dive.z;

    let reflectedRay = reflect(incoming, normal);
    let reflectedPixel = submergedLookup(params, input.world + reflectedRay * probe, pixel);
    let reflectedDepth = water.refractionDepth.Load(int3(reflectedPixel, 0));
    float3 reflected = medium;
    if (reflectedDepth > 0.0)
    {
        let bed = worldAt(params, float2(reflectedPixel) + 0.5, reflectedDepth);
        if (bed.y < input.world.y)
        {
            let stored = untonemap(water.refraction.Load(int3(reflectedPixel, 0)).rgb);
            reflected = cyThroughWater(medium, params.extinction.rgb, stored, length(bed - input.world));
        }
    }

    float3 background = reflected;
    if (discriminant > 0.0)
    {
        let cosOut = sqrt(discriminant);
        let refractedRay = eta * incoming + (eta * cosIn - cosOut) * normal;
        let refractedPixel = submergedLookup(params, input.world + refractedRay * probe, pixel);
        let sky = untonemap(water.reflection.Load(int3(refractedPixel, 0)).rgb);
        let rs = (eta * cosIn - cosOut) / max(eta * cosIn + cosOut, 1e-5);
        let rp = (cosIn - eta * cosOut) / max(cosIn + eta * cosOut, 1e-5);
        let fresnel = saturate(0.5 * (rs * rs + rp * rp));
        background = lerp(sky, reflected, fresnel);
    }
    let washed = cyThroughWater(medium, params.extinction.rgb, background, path);
    // Fade the near-plane intersection continuously; the actual surface is still rasterized by
    // its displaced vertices, so sky above the interface is not a flat fullscreen overlay.
    let amount = smoothstep(0.0, 1.0, params.dive.x);
    return float4(tonemap(lerp(background, washed, amount)), 1.0);
}

[shader("fragment")]
float4 waterFragment(VertexOutput input) : SV_Target
{
    let frameParameters = water.params[0];
    if (frameParameters.dive.y > 0.0 && input.world.y >= push.eye.y)
        return shadeSubmergedSurface(input, frameParameters);
    // Build the buffer view in place, avoiding a Slang/Metal address-space conversion on return.
    CyAerialPerspectiveTable table;
    table.words = cloudShadow.aerial;
    let hasDetail = water.params[0].caustic.z > 0.0;
    if (cyAerialPerspectiveEnabled(table))
    {
        return hasDetail ? shadeWater<true, true>(input, table) : shadeWater<true, false>(input, table);
    }
    return hasDetail ? shadeWater<false, true>(input, table) : shadeWater<false, false>(input, table);
}
