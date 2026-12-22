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

/// `WorldPush` in world.slang, the same 128 bytes: the stage hands the water run the push block
/// every other run of the frame is drawn with.
struct WorldPush
{
    float4 row0;
    float4 row1;
    float4 row2;
    float4 row3;
    float4 light;
    float4 eye;
    float4 sun;
    float4 ambient;
};

/// The most wave trains the caustics sum. The stage keeps the ones that bend light the most.
static const uint kCausticTrains = 16;
static const uint kVisualRippleTrains = 48;

/// One element. Everything the surface needs that is not per vertex, as float4s so its layout is
/// the same on every target.
struct WaterParams
{
    /// Rows of the inverse of the frame's world-to-clip matrix: clip space back to world-relative.
    float4 inverse0;
    float4 inverse1;
    float4 inverse2;
    float4 inverse3;
    /// x, y: the target's size in pixels. z: how far, in pixels, a wave normal of slope one moves
    /// the refracted read. w: the same for the reflected read.
    float4 viewport;
    /// rgb: extinction per metre, absorption plus scattering. w: the depth, in metres, below which
    /// the shoreline foams; zero draws no shoreline foam.
    float4 extinction;
    /// rgb: the in-scattered colour a column returns as it becomes opaque, the single-scattering
    /// albedo times the body's scatter colour. w: the Fresnel reflectance at normal incidence.
    float4 inScatter;
    /// x: the water's mean level, world-relative metres. y: seconds, for the foam's breakup.
    /// z: caustic strength, zero for none. w: 1 - 1/n, how much a refracted ray bends per unit slope.
    float4 surface;
    /// x: wave trains. y: max caustic focus. z: opt-in detail. w: planar reflection roughness.
    float4 caustic;
    /// x: shallow transmission strength. yz: foam origin for camera-relative views.
    float4 opticalDetail;
    /// Scene-linear directional sky radiance in the frame exposure. Horizon.w enables the probe.
    float4 probeHorizon;
    float4 probeZenith;
    float4 probeGround;
    /// Per train: xy its direction of travel, z its wavenumber, w its amplitude.
    float4 trains[kCausticTrains];
    /// Per train, four to an element: its phase at this frame's time and at the world-relative
    /// origin, reduced on the processor so that no large number reaches the device.
    float4 phases[kCausticTrains / 4];
    /// The sea's visual detail spectrum: wavevector x/z, wrapped phase and amplitude in metres.
    float4 ripples[kVisualRippleTrains];
    float4 dive;
    /// The water mesh's resolution: x its innermost cell, y four over its quads per ring side,
    /// z the horizon grid's half-extent (zero: its waves never fade), w the detail strength.
    float4 mesh;
    /// x: the sea's significant height. y: its choppiness.
    float4 sea;
};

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

/// The sample uses encoded targets (ambient.w == 0). A linear HDR caller supplies
/// scene units per unit radiance, leaving the final exposure to its resolve.
float3 tonemap(float3 radiance)
{
    if (push.ambient.w > 0.0)
    {
        return min(radiance * push.ambient.w, 65504.0);
    }
    let mapped = radiance / (1.0 + radiance);
    return pow(saturate(mapped), 1.0 / 2.2);
}

/// The inverse of `tonemap()`: a value world.slang stored, back to the radiance it was given.
/// Clamped short of one, where Reinhard's inverse has its pole.
float3 untonemap(float3 display)
{
    if (push.ambient.w > 0.0)
    {
        return display / push.ambient.w;
    }
    let mapped = min(pow(saturate(display), 2.2), 0.999);
    return mapped / (1.0 - mapped);
}

float sunThroughClouds(float3 world)
{
    const float4 placement = cloudShadow.placement[0];
    if (placement.z < 0.5)
    {
        return 1.0;
    }
    CyFieldImage image;
    image.words = cloudShadow.field;
    return cyCloudShadowAtImage(image, world.x + placement.x, world.y, world.z + placement.y);
}

/// The bed's radiance as it was lit, from the refraction picture's, which world.slang drew through
/// the air over the whole line to the bed. See the header comment.
float3 bedBeforeAir(CyAerialPerspectiveTable table, float3 stored, float3 bed)
{
    let air = cyAerialPerspectiveAt(table, bed - push.eye.xyz);
    return max(stored - air.inScattering, float3(0.0)) / max(air.transmittance, float3(1e-4));
}

/// The surface as the eye receives it through the air in front of it, the reflected picture's
/// own air left as it was drawn. See the header comment.
float3 seenThroughAir(CyAerialPerspectiveTable table, float3 world, float3 refracted,
                      float3 reflected, float fresnel, float3 glitter, float3 foamRadiance,
                      float foam)
{
    let air = cyAerialPerspectiveAt(table, world - push.eye.xyz);
    let own = ((1.0 - fresnel) * refracted) + glitter;
    let surface = (fresnel * reflected) + (own * air.transmittance) +
                  ((1.0 - fresnel) * air.inScattering);
    let foamSeen = (foamRadiance * air.transmittance) + air.inScattering;
    return lerp(surface, foamSeen, foam);
}

/// The world-relative position a pixel of the refraction picture holds, from its stored depth.
float3 worldAt(WaterParams params, float2 pixelCentre, float depth)
{
    let ndc = float4((pixelCentre.x * 2.0 / params.viewport.x) - 1.0,
                     1.0 - (pixelCentre.y * 2.0 / params.viewport.y), depth, 1.0);
    let point = float4(dot(params.inverse0, ndc), dot(params.inverse1, ndc),
                       dot(params.inverse2, ndc), dot(params.inverse3, ndc));
    return point.xyz / point.w;
}

int2 clampPixel(WaterParams params, int2 pixel)
{
    return clamp(pixel, int2(0, 0), int2(params.viewport.xy) - int2(1, 1));
}

/// Filter refracted bed radiance in linear light, rejecting opaque geometry in front of the
/// water and discontinuities in bed height. Ordinary bilinear filtering blends the bank into
/// nearby water at exactly the angle where that contamination is most visible.
float3 shallowBedFilter(WaterParams params, float2 projected, float waterZ, float bedY,
                        float footprint, float3 safeRadiance)
{
    let centre = clamp(projected, float2(0.0), params.viewport.xy - 1.0);
    let lo = int2(floor(centre));
    let f = frac(centre);
    let tolerance = clamp(0.35 + footprint, 0.35, 1.3);
    float3 sum = 0.0;
    float total = 0.0;
    for (int y = 0; y < 2; ++y)
    {
        for (int x = 0; x < 2; ++x)
        {
            let p = clampPixel(params, lo + int2(x, y));
            let d = water.refractionDepth.Load(int3(p, 0));
            if (d <= 0.0 || d > waterZ)
                continue;
            let height = worldAt(params, float2(p) + 0.5, d).y;
            if (height > params.surface.x + 0.06)
                continue;
            let nearBed = 1.0 - smoothstep(0.10, tolerance, abs(height - bedY));
            let weight = (x == 0 ? 1.0 - f.x : f.x) * (y == 0 ? 1.0 - f.y : f.y) * nearBed;
            sum += weight * untonemap(water.refraction.Load(int3(p, 0)).rgb);
            total += weight;
        }
    }
    return total > 0.01 ? sum / total : safeRadiance;
}

/// How much the surface above `xz` concentrates the sun on a bed `depth` metres below it.
///
/// SURFACE-DERIVED, the tier `water` makes the default: a refracted ray leaves a surface of slope
/// grad(h) displaced by depth * (1 - 1/n) * grad(h) by the time it reaches the bed, so the bed's
/// area element is scaled by the Jacobian 1 + depth * (1 - 1/n) * laplacian(h) and the light on it
/// by the reciprocal. A crest's negative curvature focuses; a trough's spreads. The Laplacian is the
/// analytic one of the very trains `water::evaluate_trains` displaces the surface by.
///
/// FILTERED BY THE PIXEL'S FOOTPRINT ON THE BED. A train whose wavelength is under two pixels of bed
/// cannot be drawn, only aliased — the shortest trains curve the surface most and would otherwise
/// turn a distant shallow into moire. Each train fades out between a quarter and a half of a
/// wavelength per pixel, which is what a band-limited evaluation of the same sum would keep.
float causticFocus(WaterParams params, float2 xz, float depth, float footprint)
{
    float laplacian = 0.0;
    const uint count = min(uint(params.caustic.x), kCausticTrains);
    for (uint index = 0; index < count; ++index)
    {
        let train = params.trains[index];
        let phase = params.phases[index / 4][index % 4];
        let theta = dot(train.xy, xz) * train.z + phase;
        let resolved = saturate(2.0 - (train.z * footprint * (2.0 / 3.14159265)));
        laplacian -= resolved * train.w * train.z * train.z * cos(theta);
    }
    let jacobian = 1.0 + depth * params.surface.w * laplacian;
    return min(1.0 / max(abs(jacobian), 1e-4), params.caustic.y);
}

/// Foam's breakup: two octaves of value noise drifting slowly, never below half. A band of
/// shoreline foam of one uniform white reads as a painted stripe.
float foamBreakup(float2 xz, float seconds)
{
    let coarse = valueNoise(float3(xz * 0.35, seconds * 0.15));
    let fine = valueNoise(float3(xz * 1.3 + 17.0, seconds * 0.4));
    return 0.5 + 0.5 * saturate(coarse * 0.65 + fine * 0.35);
}

/// The sea between the mesh's vertices, evaluated per pixel.
struct SurfaceDetail
{
    /// The shading normal: the mesh's, with the slopes of the waves it cannot carry added.
    float3 normal;
    /// How strongly the resolved detail compresses the surface at its crests: Q a k cos summed,
    /// the share of the Gerstner Jacobian's fall below one that the mesh's breaking misses.
    float folding;
    /// Mean-square slope of the waves too short for this pixel, which a reflection and the sun's
    /// highlight see as roughness rather than as waves.
    float unresolvedSlope;
};

/// How far the short detail is carried by the longer detail's orbits, in multiples of the
/// Gerstner displacement itself. The physical carry moves a 10 cm ripple a fraction of its own
/// length; three times it is what breaks the crossings into short-crested patches.
static const float kOrbitCarry = 3.0;

/// THE DETAIL SPECTRUM PER PIXEL. The mesh's vertices carry every wave of at least five of its
/// cells (the CPU's `evaluate_filtered_trains` fade between three and five), and the horizon grid
/// fades even those over the outer half of its extent. The pixel adds each detail train in the
/// share the mesh leaves, so a wave is drawn once whether by geometry or by normal: near the eye
/// the short slopes, toward the horizon the whole sea. A train is faded before it reaches half a
/// cycle per pixel along either screen axis, and what is faded becomes roughness instead of
/// vanishing, which is what makes a distant sea read rough rather than mirror-flat.
SurfaceDetail detailSurface(WaterParams params, float3 normal, float2 worldXZ)
{
    let footprintX = ddx(worldXZ);
    let footprintY = ddy(worldXZ);
    let radius = length(worldXZ - push.eye.xz);
    let meshCell = max(params.mesh.x, params.mesh.y * radius);
    let edge = params.mesh.z > 0.0 ? 1.0 - smoothstep(0.5 * params.mesh.z, params.mesh.z, radius)
                                   : 1.0;
    float2 slope = 0.0;
    // Short waves ride the orbits of the longer ones: each train is evaluated where the longer
    // detail before it has carried the surface, which bends a few crossing plane waves out of the
    // regular lattice their plain sum draws.
    float2 carried = worldXZ;
    SurfaceDetail result;
    result.folding = 0.0;
    result.unresolvedSlope = 0.0;
    // The quality tier keeps every stride-th train; each stands for the stride it skips, so its
    // amplitude carries their summed slope variance.
    let stride = max(uint(params.sea.z), 1u);
    let standsFor = sqrt(float(stride));
    for (uint n = 0u; n < kVisualRippleTrains; n += stride)
    {
        let i = kVisualRippleTrains - 1u - n;
        var train = params.ripples[i];
        train.w *= standsFor;
        let k = length(train.xy);
        let wavelength = 6.2831853 / max(k, 1e-4);
        let byMesh = edge * smoothstep(3.0, 5.0, wavelength / meshCell);
        let radiansPerPixel = max(abs(dot(train.xy, footprintX)), abs(dot(train.xy, footprintY)));
        let keep = 1.0 - smoothstep(0.85, 2.8, radiansPerPixel);
        // A wave too fine for the pixel roughens it whether the mesh or the detail carries it:
        // counting only the detail's share brightened the sea where the mesh hands its waves
        // over to the detail.
        let carriedAmplitude = train.w * lerp(params.mesh.w, 1.0, byMesh);
        result.unresolvedSlope +=
            (1.0 - keep) * 0.5 * carriedAmplitude * carriedAmplitude * k * k;
        // The mesh draws it, or the pixel cannot: either way nothing is left to add.
        if (byMesh >= 1.0 || keep <= 0.0)
            continue;
        let amplitude = train.w * (1.0 - byMesh) * params.mesh.w;
        let phase = dot(train.xy, carried) + train.z;
        let resolved = amplitude * keep;
        let sine = sin(phase);
        slope -= train.xy * (resolved * sine);
        carried -= train.xy * (kOrbitCarry * params.sea.y * amplitude * sine / max(k, 1e-4));
        // Ripples shorter than 30 cm do not break into whitecaps.
        if (wavelength > 0.3)
        {
            result.folding +=
                params.sea.y * resolved * k * cos(phase) * smoothstep(0.3, 1.0, wavelength);
        }
    }
    // Keep the perturbation on the face that survived the view-facing geometric normal selection.
    let facing = normal.y < 0.0 ? -1.0 : 1.0;
    let up = normal * facing;
    let meshSlope = -up.xz / max(up.y, 0.05);
    let total = meshSlope + slope;
    result.normal = normalize(float3(-total.x, 1.0, -total.y)) * facing;
    return result;
}

/// Preserve unit response until the offset consumes half the available pixels. Beyond that
/// join a hyperbola with matching slope, asymptotically reaching the edge instead of dragging
/// the last column across a wave. Only compress the component moving towards that edge.
float2 boundedReflectionOffset(float2 pixel, float2 extent, float2 offset)
{
    let room = select(offset < 0.0, pixel, extent - 1.0 - pixel);
    let t = min(1.0, 0.5 * room / max(abs(offset), 1e-5));
    return offset * (t * (2.0 - t));
}

/// Evaluate a bounded reflection footprint instead of an integer point sample. At radius one
/// this is bilinear; at grazing angles the wider tent softens the reflected scene without blurring
/// the refraction or altering Fresnel. The outer tap goes to zero when the grid centre changes,
/// so small camera movements don't snap the base reflection to the grid. A second symmetric
/// footprint approximates the unresolved rough lobe, with a wider spread at grazing angles.
float3 filteredWaterReflection(WaterParams params, float2 projected, float grazing,
                               float roughness)
{
    let centre = clamp(projected, float2(0.0), params.viewport.xy - 1.0);
    let base = int2(floor(centre + 0.5));
    let inverseRadius = 1.0 / (1.0 + params.caustic.z * grazing * float2(0.50, 0.42));
    let offset = centre - float2(base);
    float3 radiance = 0.0;
    float total = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            let delta = int2(x, y);
            let weight = saturate(1.0 - abs(float2(delta) - offset) * inverseRadius);
            let w = weight.x * weight.y;
            let p = clampPixel(params, base + delta);
            radiance += w * untonemap(water.reflection.Load(int3(p, 0)).rgb);
            total += w;
        }
    }
    let nearRadiance = radiance / max(total, 1e-4);

    // Fixed symmetric offsets avoid screen-space noise or per-frame shimmer. Mix in linear
    // radiance and keep the primary footprint for resolved streaks and the bright horizon.
    let spread = (3.0 + 39.0 * roughness) * (0.35 + 0.65 * grazing);
    let radius = spread * (params.viewport.y / 720.0) * float2(1.08, 0.70);
    const float2 taps[4] = {float2(0.20, 0.92), float2(-0.80, 0.55),
                            float2(0.98, 0.15), float2(0.62, -0.70)};
    float3 farRadiance = 0.0;
    for (uint i = 0u; i < 4u; ++i)
    {
        let d = taps[i] * radius;
        let a = clampPixel(params, int2(round(centre + d)));
        let b = clampPixel(params, int2(round(centre - d)));
        farRadiance += untonemap(water.reflection.Load(int3(a, 0)).rgb);
        farRadiance += untonemap(water.reflection.Load(int3(b, 0)).rgb);
    }
    let blend = params.caustic.z * smoothstep(0.05, 0.43, roughness) * (0.52 + 0.43 * grazing);
    return lerp(nearRadiance, farRadiance * 0.125, blend);
}

/// A compact environment probe from the same cloud/atmosphere result as the world lighting.
float3 oceanSkyProbe(WaterParams params, float3 reflectionDirection, float roughness)
{
    let y = clamp(reflectionDirection.y, -1.0, 1.0);
    let resolvedY = lerp(y, 0.27, roughness * roughness);
    let up = lerp(params.probeHorizon.rgb, params.probeZenith.rgb,
                  sqrt(max(0.0, resolvedY)));
    return lerp(up, params.probeGround.rgb, saturate(-resolvedY));
}

/// Peak-normalized GGX-shaped highlight. A bounded lobe is used here because the legacy sun
/// multiplier is art-directed, not a measure of the solar disc's solid angle.
float boundedWaterHighlight(float normalDotHalf, float roughness)
{
    let alpha2 = roughness * roughness;
    let denominator = 1.0 - (1.0 - alpha2) * normalDotHalf * normalDotHalf;
    let lobe = alpha2 / max(alpha2, denominator);
    return lobe * lobe;
}

#include "swash_coverage.slang"

/// What lies under one water pixel: the bed straight behind it, which the shoreline and the foam
/// are measured against, and the bed the wave's slope bends the ray to.
struct WaterBed
{
    int2 pixel;
    bool hasBed;
    /// The terrain straight behind the pixel, world-relative.
    float3 straightBed;
    /// Metres of water between the surface and the straight bed; 1e4 over open sea.
    float column;
    /// Metres of bed one pixel covers.
    float footprint;
    /// 0 on a flat or sloping bed, 1 on a wall: how vertical the terrain behind the pixel is.
    float wall;
    /// 0..1, how much of the coastal shallow-water optics applies.
    float shallow;
    float2 bend;
    int2 bentPixel;
    float bentDepth;
    float3 bed;
    /// The refracted path's length through the water.
    float path;
};

WaterBed findWaterBed<let kDetail : bool>(VertexOutput input, WaterParams params, float3 normal,
                                          float3 opticalNormal)
{
    WaterBed result;
    result.pixel = int2(input.clip.xy);
    let straightDepth = water.refractionDepth.Load(int3(result.pixel, 0));
    result.hasBed = straightDepth > 0.0;
    let straightBed = worldAt(params, float2(result.pixel) + 0.5, straightDepth);
    result.straightBed = straightBed;
    result.column = result.hasBed ? max(input.world.y - straightBed.y, 0.0) : 1.0e4;
    // Taken here in uniform control flow where derivatives exist.
    let bedDx = ddx(straightBed);
    let bedDy = ddy(straightBed);
    result.footprint = max(length(bedDx.xz), length(bedDy.xz));
    let bedNormal = cross(bedDx, bedDy);
    let upright = abs(bedNormal.y) / max(length(bedNormal), 1e-6);
    result.wall = result.hasBed ? 1.0 - smoothstep(0.35, 0.75, upright) : 0.0;
    result.shallow = kDetail && result.hasBed
                         ? params.opticalDetail.x * (1.0 - smoothstep(2.6, 7.0, result.column))
                         : 0.0;
    // Refraction keeps the geometric slope and its depth guard; filtered ripples add a little.
    let geometricBend = normal.xz * params.viewport.z * saturate(result.column * 0.5);
    let rippleBend = (opticalNormal.xz - normal.xz) * (result.shallow * 0.26 * params.viewport.z);
    result.bend = kDetail ? geometricBend + rippleBend : geometricBend;
    result.bentPixel = clampPixel(params, result.pixel + int2(round(result.bend)));
    result.bentDepth = water.refractionDepth.Load(int3(result.bentPixel, 0));
    // A bent read that lands on something in front of the water, a bank, keeps the straight one.
    if (result.bentDepth > input.clip.z || (result.hasBed && result.bentDepth <= 0.0))
    {
        result.bentPixel = result.pixel;
        result.bentDepth = straightDepth;
    }
    result.bed = worldAt(params, float2(result.bentPixel) + 0.5, result.bentDepth);
    result.path = result.bentDepth > 0.0 ? length(result.bed - input.world) : 1.0e4;
    return result;
}

/// Caustics move only the SUN's share of the bed's light, weakened by the water the sun came down
/// through — `water::underwater_state()`'s strength, on green for luminance.
float causticGain<let kDetail : bool>(WaterParams params, WaterBed bed, float3 direct)
{
    let bedDepth = max(params.surface.x - bed.bed.y, 0.0);
    let sunOnBed = direct * saturate(-push.light.y);
    let share = dot(sunOnBed, 1.0) / max(dot(sunOnBed + push.ambient.rgb, 1.0), 1e-6);
    let reach = exp(-params.extinction.g * bedDepth);
    // A single caustics evaluation: widen its footprint at a shallow bed to avoid a sharp
    // periodic comb, and retain the legacy analytic result outside the optional path.
    let detailed = kDetail && bed.shallow > 0.0;
    let filterFootprint =
        detailed ? lerp(bed.footprint, max(bed.footprint, 0.35 + 0.16 * bedDepth), bed.shallow)
                 : bed.footprint;
    float focus = causticFocus(params, bed.bed.xz, bedDepth, filterFootprint);
    if (detailed)
    {
        focus = 1.0 + (focus - 1.0) * (1.0 - 0.46 * bed.shallow);
    }
    return 1.0 + params.surface.z * share * reach * (focus - 1.0);
}

/// WAVE-SCALE SUBSURFACE GLOW: sunlight scattered forward through a crest thin enough to pass it,
/// seen against the light. The shape is the empirical one ocean renderers use (Atlas, GDC 2019):
/// the crest's height over the sea's typical crest, times the eye looking toward the sun (to the
/// fourth), times the face turned away from the sun (cubed, the thin back of a wave), plus a
/// small term for the face toward the eye. Its colour is the body's own single-scattering albedo
/// leaned to the green a thin water layer transmits, and it goes through the same cloud shadow as
/// the sun. A flat, unlit or night sea is never tinted.
float3 crestTransmission(VertexOutput input, WaterParams params, float3 normal, float3 toEye,
                         float3 direct)
{
    let toSun = -push.light.xyz;
    let crest = max(0.5 * params.sea.x, 0.2);
    let height = saturate((input.world.y - params.surface.x) / crest);
    let towardSun = pow(saturate(dot(toEye, push.light.xyz)), 4.0);
    let awayFace = pow(saturate(0.5 - 0.5 * dot(toSun, normal)), 3.0);
    let facing = pow(saturate(dot(toEye, normal)), 2.0);
    let daylight = smoothstep(0.0, 0.12, toSun.y);
    let albedo = params.inScatter.rgb / max(max(params.inScatter.r, params.inScatter.g),
                                            max(params.inScatter.b, 1e-4));
    let tint = lerp(float3(0.05, 0.62, 0.46), albedo, 0.35);
    let thin = 1.0 + 0.6 * params.opticalDetail.x;
    let glow = (2.4 * towardSun * awayFace + 0.06 * facing) * height * thin;
    return tint * direct * (glow * daylight * params.caustic.z);
}

/// THE COLUMN: Beer-Lambert over the refracted path plus what the column scatters back. The same
/// arithmetic as `water::water_column_colour()`, with the body's own coefficients.
float3 refractedRadiance<let kAir : bool, let kDetail : bool>(
    VertexOutput input, WaterParams params, CyAerialPerspectiveTable table, WaterBed bed,
    float3 direct, float3 columnLight)
{
    let detailedShallow = kDetail && bed.shallow > 0.0;
    // Clear coastal water transmits more green and red over short paths. Keep the same law and
    // return to the open-ocean coefficients with depth.
    let extinction = detailedShallow
                         ? params.extinction.rgb * (1.0 - bed.shallow * float3(0.32, 0.58, 0.05))
                         : params.extinction.rgb;
    let transmittance = exp(-extinction * bed.path);
    float3 bedRadiance = untonemap(water.refraction.Load(int3(bed.bentPixel, 0)).rgb);
    if (bed.bentDepth > 0.0)
    {
        if (detailedShallow)
        {
            let filtered = shallowBedFilter(params, float2(bed.pixel) + bed.bend, input.clip.z,
                                            bed.bed.y, bed.footprint, bedRadiance);
            bedRadiance = lerp(bedRadiance, filtered, bed.shallow);
        }
        if (kAir)
        {
            bedRadiance = bedBeforeAir(table, bedRadiance, bed.bed);
        }
        if (params.surface.z > 0.0)
        {
            bedRadiance *= causticGain<kDetail>(params, bed, direct);
        }
    }
    return bedRadiance * transmittance + (1.0 - transmittance) * params.inScatter.rgb * columnLight;
}

/// The detailed reflection: the planar picture read along the yaw-aligned slope, band-limited by
/// the ripples, and replaced by the sky probe where the read would leave the picture.
float3 detailedReflection(VertexOutput input, WaterParams params, int2 pixel, float3 normal,
                          float3 opticalNormal, float3 toEye, float unresolvedSlope)
{
    let roughness = min(sqrt(params.caustic.w * params.caustic.w + unresolvedSlope), 1.0);
    let grazing = 1.0 - saturate(dot(normal, toEye));
    // A grazing reflection stretches across several ripple facets. Use their band-limited slopes
    // to break up silhouettes, leaving the bed and Fresnel alone.
    let ripple = opticalNormal.xz - normal.xz;
    // Limit the extra shift to 1/7 of the slope-one offset (12.4 px at 1080p).
    let shift = ripple * (6.0 * params.caustic.w * grazing);
    let rippleOffset = ripple * 0.46 + shift * rsqrt(1.0 + 49.0 * dot(shift, shift));
    // The horizontal projection row points right. Rotate both wave scales into the camera's yaw
    // frame so orbiting does not turn cross-view ripples into depth ripples.
    let right = normalize(push.row0.xz);
    let slope = normal.xz + rippleOffset;
    let offset =
        float2(dot(slope, right), dot(slope, float2(-right.y, right.x))) * params.viewport.w;
    let projected =
        float2(pixel) + boundedReflectionOffset(float2(pixel), params.viewport.xy, offset);
    let reflected = filteredWaterReflection(params, projected, grazing, roughness);
    if (params.probeHorizon.w <= 0.5)
    {
        return reflected;
    }
    // Prefer resolved silhouettes close to the camera. A displaced read beyond the viewport
    // otherwise stretches its last texel into a bright or dark streak. Confidence follows the
    // requested ray, even when the local read was limited.
    let requested = float2(pixel) + offset;
    let room = min(requested, params.viewport.xy - 1.0 - requested);
    let edge = min(room.x, room.y) / params.viewport.y;
    let confidence = smoothstep(-0.025, 0.040, edge);
    let distance = length(push.eye.xyz - input.world);
    let farRough =
        smoothstep(105.0, 620.0, distance) * smoothstep(0.05, 0.46, roughness);
    let fallback = 1.0 - confidence * (1.0 - 0.65 * farRough);
    let probe = oceanSkyProbe(params, reflect(-toEye, opticalNormal), roughness);
    return lerp(reflected, probe, fallback * params.caustic.z);
}

/// Schlick's Fresnel. A planar image treats every microfacet as visible at grazing incidence;
/// the detailed path approximates the loss of coherent sheen on rough water.
float waterFresnel<let kDetail : bool>(WaterParams params, float3 opticalNormal, float3 toEye)
{
    let f0 = params.inScatter.w;
    let edge = 1.0 - saturate(dot(opticalNormal, toEye));
    float sheen = pow(edge, 5.0);
    if (kDetail)
    {
        sheen /= 1.0 + 2.6 * params.caustic.z * params.caustic.w * edge * edge;
    }
    return f0 + (1.0 - f0) * sheen;
}

/// world.slang's glitter lobe, so the sun's path on the sea is the one it always was; the detailed
/// path replaces it with a bounded two-lobe highlight on the rippled normal.
float sunHighlight<let kDetail : bool>(WaterParams params, float3 normal, float3 opticalNormal,
                                       float3 toEye, float unresolvedSlope)
{
    let half = normalize(-push.light.xyz + toEye);
    let originalHighlight = pow(saturate(dot(normal, half)), 120.0);
    if (!kDetail)
    {
        return originalHighlight;
    }
    let reflectedSun = saturate(dot(opticalNormal, half));
    // Slopes too short to draw widen both lobes, conserving their energy: the glitter path that
    // stretches to a rough horizon instead of a mirror's point of sun.
    let narrowWidth = sqrt(0.0081 + 0.5 * unresolvedSlope);
    let wideWidth = sqrt(0.0484 + 0.5 * unresolvedSlope);
    let narrow = boundedWaterHighlight(reflectedSun, narrowWidth) * (0.0081 / (narrowWidth * narrowWidth));
    let wide = boundedWaterHighlight(reflectedSun, wideWidth) * (0.0484 / (wideWidth * wideWidth));
    let visibleSun = smoothstep(0.0, 0.06, -push.light.y);
    // The original sun multiplier is deliberately large. Keep the wide skirt subtle so it does
    // not bleach the water's absorption colour off the sun path.
    return lerp(originalHighlight, (0.94 * narrow + 0.06 * wide) * visibleSun, params.caustic.z);
}

/// The column under a shore pixel, measured on the bed averaged over a disc of `kShoreSmoothMetres`
/// (swash_coverage.slang). The bed the refraction picture holds is the terrain's triangle mesh, so
/// a contour of constant column — the foam's edge and the film's fade — bends at every triangle
/// edge it crosses: the angular sections of the shoreline. Averaging the bed over a metre-scale
/// disc spreads each bend over the foam's own scale.
float smoothedShoreColumn(VertexOutput input, WaterParams params, WaterBed bed, float pixelMetres)
{
    let radius = clamp(kShoreSmoothMetres / max(pixelMetres, 1e-3), 1.0, 24.0);
    float heightSum = bed.straightBed.y;
    float weight = 1.0;
    for (int i = 0; i < kShoreTaps; ++i)
    {
        let tap = float2(shoreTapX(i), shoreTapZ(i));
        let p = clampPixel(params, bed.pixel + int2(round(tap * radius)));
        let depth = water.refractionDepth.Load(int3(p, 0));
        if (depth <= 0.0)
            continue;
        let point = worldAt(params, float2(p) + 0.5, depth);
        if (!shoreTapUsable(point.y, bed.straightBed.y, length(point.xz - bed.straightBed.xz)))
            continue;
        heightSum += point.y;
        weight += 1.0;
    }
    // Down a wall the column grows with depth along the wall, which the eye sees through metres of
    // water in front of it: foam would hug the wall's submerged face as a tall slab. There the
    // band is measured horizontally, from the surface point to the wall.
    let column = max(input.world.y - heightSum / weight, 0.0);
    let toWall = length(bed.straightBed.xz - input.world.xz);
    return lerp(column, max(column, toWall), bed.wall);
}

/// Round holes of varying size on a jittered lattice, one per cell: one inside a hole, zero in the
/// foam between them. Circles rather than cell walls, so the lace has no straight segments.
float bubbleHoles(float2 p, float openness)
{
    let cell = floor(p);
    float hole = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            let neighbour = cell + float2(float(x), float(y));
            let hash = hashPcg3d(uint3(int3(int2(neighbour) + 4096, 7)));
            let random = float3(hash >> 8) * (1.0 / 16777216.0);
            let centre = neighbour + 0.15 + 0.7 * random.xy;
            let radius = openness * (0.35 + 0.45 * random.z);
            hole = max(hole, 1.0 - smoothstep(0.55 * radius, radius, length(p - centre)));
        }
    }
    return hole;
}

/// The lace of a foam sheet: foam around round holes at two scales, drifting slowly. A sheet of
/// one smooth value reads as fog over the water; surf foam is a network of filaments and clumps
/// around dark holes. A slow field opens the holes in some places and closes them in others, and
/// each scale fades to its mean before its holes fall under about three pixels.
float foamLace(float2 xz, float seconds, float pixelMetres)
{
    let slow = float3(xz * 0.9, seconds * 0.05);
    let warp = float2(valueNoise(slow), valueNoise(slow + 31.0)) - 0.5;
    let openness = smoothstep(0.15, 0.85, valueNoise(float3(xz * 0.45 + 57.0, seconds * 0.04)));
    float lace = 1.0;
    const float cellMetres[2] = {0.22, 0.75};
    for (uint i = 0u; i < 2u; ++i)
    {
        let drift = float2(0.11, -0.07) * seconds * (i == 0u ? 1.0 : 0.6);
        let p = (xz + warp * (0.8 * cellMetres[i])) / cellMetres[i] + drift + float(i) * 17.3;
        let foam = 1.0 - bubbleHoles(p, lerp(0.55, 1.15, openness));
        let resolved = 1.0 - smoothstep(0.18, 0.40, pixelMetres / cellMetres[i]);
        lace *= lerp(0.6, foam, resolved);
    }
    return lace;
}

/// Foam coverage and the column the swash film is measured on.
struct WaterFoam
{
    float base;
    float total;
    float filmColumn;
};

/// Carried foam stays in the water behind a crest. Its edges break up more strongly than the
/// freshly aerated crest; colour alone must not emit foam in an unseeded cell.
float trailFoam(VertexOutput input, WaterParams params, WaterBed bed, float breakup,
                float pixelMetres)
{
    let wake = smoothstep(0.08, 0.65, saturate(input.color.g));
    if (wake <= 0.0)
    {
        return 0.0;
    }
    let fine = valueNoise(float3(input.world.xz * 1.9, params.surface.y * 0.04));
    let strands = 1.0 - smoothstep(0.045, 0.19, abs(fine - 0.49));
    let resolved = 1.0 - smoothstep(0.25, 1.2, pixelMetres);
    let lace = lerp(0.30, strands, resolved);
    let islands = smoothstep(0.30, 0.80, (breakup - 0.5) * 2.0);
    let offshore = bed.hasBed ? smoothstep(0.35, 2.3, bed.column) : 1.0;
    return params.caustic.z * wake * (0.07 + 0.88 * lace * islands) * offshore;
}

/// FOAM: the shoreline's, from the depth of the column under this pixel, and the open sea's
/// breaking foam carried in the vertex colour (the legacy path uses the device proxy).
WaterFoam waterFoam<let kDetail : bool>(VertexOutput input, WaterParams params, WaterBed bed,
                                        float folding)
{
    WaterFoam result;
    result.filmColumn = bed.column;
    float open = saturate((input.color.r - 0.02) / 0.83);
    float shore = 0.0;
    float trail = 0.0;
    if (!kDetail)
    {
        if (params.extinction.w > 0.0 && bed.hasBed)
        {
            shore = saturate(1.0 - bed.column / params.extinction.w) *
                    foamBreakup(input.world.xz, params.surface.y);
        }
        result.base = max(shore, open);
        result.total = result.base;
        return result;
    }
    // Use the actual wave-breaking mask: the noise only tears up sheets, it must never create
    // white caps in unbroken water. Both octaves are reused for the shore.
    // Whitecaps where the mesh's crest and the pixel's detail together fold the surface: the
    // Jacobian's fall below one, the mesh's share in the vertex colour and the detail's here.
    open = saturate(open + max(folding - 0.12, 0.0) * smoothstep(0.02, 0.2, open + folding));
    let foamXZ = input.world.xz + params.opticalDetail.yz;
    let breakup = foamBreakup(foamXZ * 1.7 + 2.0, params.surface.y);
    let pixelMetres = max(length(ddx(input.world.xz)), length(ddy(input.world.xz)));
    // The lace is only evaluated where foam can be: on a breaking crest or in the shore band.
    // The surf's whitewater, from the breaking model on the mesh: blue above one carries it.
    let surf = saturate(input.color.b - 1.0);
    let foamPossible =
        open > 0.06 || surf > 0.0 || (bed.hasBed && bed.column < 2.0 * params.extinction.w);
    // The low tier (stride four) draws the lace at its mean instead of its holes.
    let laceDrawn = foamPossible && params.sea.z < 4.0;
    let lace = laceDrawn ? foamLace(foamXZ, params.surface.y, pixelMetres)
                         : (foamPossible ? 0.5 : 0.0);
    let openDetail = lacedFoam(smoothstep(0.06, 0.44, open) * (0.55 + 0.45 * breakup), lace);
    trail = trailFoam(input, params, bed, breakup, pixelMetres);
    open = lerp(open, openDetail, params.caustic.z);
    let surfDetail = lacedFoam(surf * (0.7 + 0.3 * breakup), lace);
    open = max(open, lerp(surf, surfDetail, params.caustic.z));
    // The smoothed column only matters near the band; the open sea keeps the straight one.
    let column = bed.hasBed && bed.column < 2.0 * params.extinction.w
                     ? smoothedShoreColumn(input, params, bed, pixelMetres)
                     : bed.column;
    result.filmColumn = column;
    if (bed.hasBed && column < params.extinction.w)
    {
        let depth = column / params.extinction.w;
        let crest = smoothstep(0.01, 0.22, input.world.y - params.surface.x);
        // Unresolved grain tends to its mean. Use the water's own footprint, since the bed
        // derivative can cross a wall silhouette.
        let resolved = 1.0 - smoothstep(0.12, 0.60, pixelMetres);
        let grain = lerp(0.5, (breakup - 0.5) * 2.0, resolved);
        result.filmColumn = shoreFilm(column, grain);
        let swash = lacedFoam(shoreFoam(depth, crest, grain, input.color.b), lace);
        shore = lerp((1.0 - depth) * breakup, swash, params.caustic.z);
    }
    result.base = max(shore, open);
    result.total = max(result.base, trail);
    return result;
}

/// The foam's own radiance: diffuse under the sky and the sun; entrained air in a trail lightens
/// it as a diffuse material, not a copy of the terrain tint.
float3 foamRadiance<let kDetail : bool>(WaterFoam foam, float3 direct, float lambert)
{
    float3 radiance = 0.9 * (push.ambient.rgb + direct * lambert);
    if (kDetail)
    {
        let trailShare = saturate((foam.total - foam.base) / max(foam.total, 1e-4));
        let luminance = dot(radiance, float3(0.2126, 0.7152, 0.0722));
        let airyFoam = lerp(radiance, float3(luminance), 0.63) * 1.28;
        radiance = lerp(radiance, airyFoam, trailShare);
    }
    return radiance;
}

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
    if (dot(normal, toEye) < 0.0)
    {
        normal = -normal;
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
