// The shading samples/10-world draws with: one pipeline, two vertex bindings, one push block.
//
// ================================================================================================
// WHAT THIS SHADER IS AND IS NOT
// ================================================================================================
//
// IT IS NOT THE ENGINE'S MATERIAL SYSTEM. Nothing here is compiled by `cy::material` and nothing
// samples a virtual texture page. The compute module beside it samples environment field images and
// prepares the colour stream; this raster pipeline only consumes that stream.
//
// WHAT IT IS: a Lambert term over a per-vertex colour. Device compute passes produce terrain, sky,
// and water colours; the processor still produces foliage colours. This shader interpolates those
// streams and applies one light, attenuated per fragment by the cloud shadow field, and then the
// atmosphere between the surface and the eye.
//
// ================================================================================================
// WHY THE MATRIX IS FOUR EXPLICIT ROWS
// ================================================================================================
//
// tests/render/shaders/conventions.slang's argument, which samples/09b-animated-character also only
// obeys: a `float4x4` in a push-constant block has a matrix layout that is a property of the
// compiler's flags rather than of either side, and `mul(M, v)` against `mul(v, M)` silently
// transposes the result. Four rows and four dot products have no convention in between for the two
// sides to disagree about.
//
// ================================================================================================
// ONE PIPELINE, AND THE SKY IS GEOMETRY
// ================================================================================================
//
// The sky is a dome of real triangles at a fixed radius around the eye, drawn first and depth-tested
// like everything else. In detailed ocean views the host maps background depth to zero so distant
// geometry still wins against the dome, clouded or not, and the stars, including in the reflected
// view. `push.eye.w` switches the fragment stage between lit (0), emissive (1) and the dome marched
// through the GPU clouds (2, or 3 sent linear); the values are `sky_run.h`'s. Each is one branch
// over a uniform and therefore free.
//
// ================================================================================================
// CLOUD SHADOWS ATTENUATE THE SUN AND NOTHING ELSE
// ================================================================================================
//
// `atmosphere-sky-and-clouds` — "Cloud shadows": the coarse field is "consumed by terrain, foliage,
// water, and illumination". All four are drawn by the one lit path below, so the field is sampled
// once per fragment, at the fragment's own world position, through `cy/cloud_shadow.slang` — the
// same line of arithmetic every consumer of the field shares. The field `sky::CloudShadowField`
// writes is packed by `environment::build_field_image` and bound in set 0 beside where it sits.
//
// The DIRECT sun is what it multiplies: the Lambert term and water's specular lobe. The ambient
// term is the sky's own mean radiance, already computed from the same cloud deck, and the sky dome
// is emissive — neither is touched, because a cloud redistributes skylight rather than removing it
// and multiplying it again would darken an overcast day twice. `placement.z` of zero reads no field
// at all and multiplies the sun by exactly one, which is what keeps a frame with cloud shadows off
// byte-identical to the frame before they existed.
//
// ================================================================================================
// AERIAL PERSPECTIVE IS THE SKY'S OWN ATMOSPHERE, APPLIED LAST
// ================================================================================================
//
// `atmosphere-sky-and-clouds` — "Aerial perspective": distance attenuation "SHALL be produced by
// the atmosphere model", "consistent with the sky". The lit path's radiance is multiplied by the
// transmittance between the fragment and the eye and the in-scattered light is added, both read
// from `sky::AerialPerspectiveTable` through `cy/aerial_perspective.slang`. That table is
// integrated from the same `Atmosphere` and the same tables as the clear sky the dome is drawn
// with when this is on, and its in-scattering is divided by the dome's own exposure, so a surface
// far enough away fades into the colour of the sky beside it rather than into a tuned fog colour.
// The emissive path is not touched: the dome already IS the sky. With the table's `enabled` word
// zero nothing is read and `lit` is returned as it was, which keeps a frame with aerial
// perspective off byte-identical to the frame before it existed.
//
// ================================================================================================
// DECALS CHANGE THE GROUND BEFORE IT IS LIT
// ================================================================================================
//
// `rendering-lighting-and-shadows` — "Decals": projected boxes writing into the surface BEFORE
// lighting. This path's surface is the per-vertex colour and the normal, so those are what a decal
// writes, through `cy/decal.slang`, from `decals::pack_decal_table`'s words in binding 3 — with the
// lists the frame's assembly assigned, because this pipeline binds no cluster buffers. The result
// is lit by the same sun, through the same cloud shadow, and seen through the same air as the
// ground under it. Water is not a receiver: its colour is the ocean's, and a marker painted on a
// wave would be drawn somewhere the wave is not. A table with no decals in it, which is what the
// binding holds until a frame uploads one, reads one word and leaves every surface as it was.
//
// ================================================================================================
// REGENERATING
// ================================================================================================
//
//   slangc world.slang -I ../../../src/rendering/shaders -target spirv -profile spirv_1_5 \
//          -entry worldVertex -stage vertex   -o world_vertex.spv
//   slangc world.slang -I ../../../src/rendering/shaders -target spirv -profile spirv_1_5 \
//          -entry worldFragment -stage fragment -o world_fragment.spv
//   python3 embed_spirv.py world_spirv.h \
//          kWorldVertexSpirv=world_vertex.spv \
//          kWorldFragmentSpirv=world_fragment.spv
//   slangc world.slang -I ../../../src/rendering/shaders -target metal \
//          -entry worldVertex -stage vertex -o world_vertex.metal
//   slangc world.slang -I ../../../src/rendering/shaders -target metal \
//          -entry worldFragment -stage fragment -o world_fragment.metal
//   python3 embed_msl.py world_msl.h \
//          kWorldVertexMsl=world_vertex.metal \
//          kWorldFragmentMsl=world_fragment.metal
//   clang-format -i world_spirv.h world_msl.h
//   Repeat the fragment command for world_dive.slang and embed its single module as
//   kWorldDiveFragmentSpirv / kWorldDiveFragmentMsl in world_dive_spirv.h / world_dive_msl.h.

import cy.aerial_perspective;
import cy.cloud_shadow;
import cy.decal;
import cy.volumetric_cloud;
import cy.field;
#ifdef CY_WORLD_DIVE_SHADER
import cy.underwater;
#endif

struct WorldPush
{
    // Rows of the world-to-clip matrix. See the header comment.
    float4 row0;
    float4 row1;
    float4 row2;
    float4 row3;
    // xyz is the direction light TRAVELS; w enables wet sand for the terrain run.
    float4 light;
    // xyz is the eye in world-relative space; w selects the fragment path: 0 lit, 1 emissive.
    float4 eye;
    // rgb is the sun's colour after the atmosphere and the clouds, already divided by the frame's
    // exposure; a is the specular strength, which is non-zero only for water.
    float4 sun;
    // rgb is the ambient term, which is the sky's own mean radiance divided by the same exposure;
    // a selects eye-ray extinction (+1), the outward dive clip (-1), or neither (0).
    float4 ambient;
};

/// The cloud shadow field, where it sits, and the aerial perspective table. Set 0, fragment stage
/// only. The name is the cloud shadow's because it was the set's first occupant.
///
/// DECLARED BEFORE THE PUSH BLOCK, and the order is the Metal binding rather than taste: Slang
/// numbers Metal buffer slots in declaration order, and the Metal backend puts set N at buffer N
/// and the push block after the last set. The compute module beside this one declares its set
/// first for the same reason.
struct WorldCloudShadow
{
    /// `cy/field.slang`'s image of the `cloud-shadow` field at its regional level.
    StructuredBuffer<uint> field;
    /// Element zero, followed by optional packed sand coverage. xy: metres from the world-relative origin to the image's origin corner, the f64
    /// subtraction `environment::image_local()` makes done once on the processor. z: 1 when this
    /// frame reads the field, 0 when cloud shadows are off. w: unused.
    StructuredBuffer<float4> placement;
    /// `sky::pack_aerial_perspective()`'s words for this frame's camera, or its header alone with
    /// the `enabled` word zero when aerial perspective is off.
    StructuredBuffer<float4> aerial;
    /// `decals::pack_decal_table()`'s words for this frame, with the assembly's cluster lists in
    /// them, or zeroes — no table, and no decal — when the frame has none. APPENDED, so the three
    /// bindings above keep their numbers.
    StructuredBuffer<uint> decals;
};

[[vk::binding(0, 0)]]
ParameterBlock<WorldCloudShadow> cloudShadow;

[[vk::push_constant]]
ConstantBuffer<WorldPush> push;

struct VertexInput
{
    // Binding 0, stride 24: position then normal, both `Rgb32Sfloat`. Static for terrain, rewritten
    // every frame for water and foliage.
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    // Binding 1, stride 12: the per-vertex colour stream. A separate binding lets compute rewrite
    // terrain colours without resending a hundred and fifty thousand positions.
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
VertexOutput worldVertex(VertexInput input)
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

/// Reinhard, then the sRGB transfer function's gamma approximation.
///
/// A tone map is needed at all because the sky's radiance is in nits and spans four orders of
/// magnitude between a moonless midnight and the disc of the noon sun. The curve is the simplest one
/// that is monotonic and has no free parameters — this artefact is not claiming a grade, and
/// `rendering-post`'s real tone mapping is not in its link line.
float3 tonemap(float3 radiance)
{
    let mapped = radiance / (1.0 + radiance);
    return pow(saturate(mapped), 1.0 / 2.2);
}

/// The fraction of the sun that reaches this world-relative position through the cloud deck.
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

/// The decal table in binding 3. A storage buffer rather than the bindless table the engine's frame
/// reads it from, because this pipeline has no texture table; the words are the same words.
struct WorldDecalSource : ICyDecalSource
{
    uint word(uint index)
    {
        return cloudShadow.decals[index];
    }
    float mask(uint slot, float2 uv)
    {
        return 1.0;
    }
    float4 image(uint slot, float2 uv, float3 axisX, float3 axisY)
    {
        return float4(1.0);
    }
};

/// The lit radiance as the eye receives it, through the air between. See the header comment.
float3 throughAir(float3 lit, float3 world)
{
    CyAerialPerspectiveTable table;
    table.words = cloudShadow.aerial;
    if (!cyAerialPerspectiveEnabled(table))
    {
        return lit;
    }
    return cyApplyAerialPerspective(table, lit, world - push.eye.xyz);
}

// Four adjacent shelf values per float4 after the placement header.
float sandCell(uint2 cell)
{
    uint index = cell.y * 48u + cell.x;
    return cloudShadow.placement[3u + index / 4u][index % 4u];
}

float wetSand(float2 world)
{
    float2 p = world * 4.0 + float2(24.0, 80.0);
    float2 margin = min(p, float2(47.0, 159.0) - p);
    if (any(margin <= 0.0)) return 0.0;
    uint2 cell = uint2(p);
    float2 f = frac(p);
    float low = lerp(sandCell(cell), sandCell(cell + uint2(1, 0)), f.x);
    float high = lerp(sandCell(cell + uint2(0, 1)), sandCell(cell + uint2(1, 1)), f.x);
    return lerp(low, high, f.y) * smoothstep(0.0, 6.0, min(margin.x, margin.y));
}

#ifdef CY_WORLD_DIVE_SHADER
float3 viewMedium(float3 lit, float3 point, bool emissive)
{
    if (push.ambient.w > 0.5)
    {
        let medium = cloudShadow.placement[1];
        let water = cloudShadow.placement[2];
        let path = cySubmergedLength(push.eye.xyz, point, water.w);
        if (path > 0.0)
        {
            let daylight = push.sun.rgb * saturate(-push.light.y);
            let source = water.rgb * (push.ambient.rgb + 0.35 * daylight) * medium.w;
            return cyThroughWater(source, medium.xyz, lit, path);
        }
    }
    return emissive ? lit : throughAir(lit, point);
}
#endif

/// Binding 3 contains decals in lit draws and the density brick in the opt-in sky draw.
struct WorldCloudBrickSource : ICyCloudBrickSource
{
    uint word(uint index)
    {
        return cloudShadow.decals[index];
    }
};

[shader("fragment")]
float4 worldFragment(VertexOutput input) : SV_Target
{
#ifdef CY_WORLD_DIVE_SHADER
    // In a submerged view the second water lookup contains only the part above the wave plane.
    if (push.ambient.w < -0.5 && input.world.y < cloudShadow.placement[2].w)
        discard;
#endif
    if (push.eye.w > 1.5)
    {
        let ray = normalize(input.world - push.eye.xyz);
        WorldCloudBrickSource clouds;
        var clouded = cyMarchCloudBrickWithBudget(clouds, ray, input.color,
                                                  normalize(-push.light.xyz), push.sun.rgb,
                                                  push.ambient.rgb,
                                                  uint(push.light.w), push.eye.xz,
                                                  cyCloudRayOffset(input.clip.xy), uint(push.sun.w));
#ifdef CY_WORLD_DIVE_SHADER
        // Seen from under the surface, the clouded sky crosses the water like the plain dome.
        clouded = viewMedium(clouded, input.world, true);
#endif
        // Mode 3 (`kRunLinearCloudSky` in sky_run.h) is the showcase, which sends linear sky to
        // the frame resolve rather than a second display curve. `push.ambient.w` is the dive's.
        return float4(push.eye.w > 2.5 ? clouded : tonemap(clouded), 1.0);
    }
    if (push.eye.w > 0.5)
    {
        // The sky dome is already scene-linear output from its device producer. Nothing is lit,
        // because a sky is not a surface.
#ifdef CY_WORLD_DIVE_SHADER
        return float4(tonemap(viewMedium(input.color, input.world, true)), 1.0);
#else
        return float4(tonemap(input.color), 1.0);
#endif
    }

    float3 normal = normalize(input.normal);
    float3 toEye = normalize(push.eye.xyz - input.world);
    if (dot(normal, toEye) < 0.0)
    {
        // Turned towards the eye rather than trusted. A terrain tile's winding is the mesher's and
        // a water patch's is the ocean surface's, and a picture whose claim is "this is a world"
        // must not answer a back-facing triangle by shading it black.
        normal = -normal;
    }

    // DECALS, BEFORE THE LIGHT: on land only — see the header comment.
    float3 albedo = input.color;
    if (push.light.w > 0.5)
    {
        float wet = wetSand(input.world.xz);
        albedo *= lerp(float3(1.0), float3(0.35, 0.30, 0.24), wet);
    }
    WorldDecalSource decals;
    if (push.sun.a <= 0.0 && cyDecalCount(decals) > 0u)
    {
        CyDecalReceiver receiver;
        receiver.relativePosition = input.world;
        receiver.geometricNormal = normal;
        receiver.eyeDistance = length(input.world - push.eye.xyz);
        receiver.channels = 1u;
        CyDecalSurface decalled;
        decalled.albedo = albedo;
        decalled.roughness = 1.0;
        decalled.metallic = 0.0;
        decalled.emission = float3(0.0);
        decalled.normal = normal;
        cyApplyTableDecals(decals, receiver, input.clip.xy, decalled);
        albedo = decalled.albedo;
        normal = decalled.normal;
    }

    // The sun reaching this surface: the atmosphere's share is already in `push.sun`, and the
    // cloud deck's is the field's, sampled here. See the header comment for why only this term.
    let direct = push.sun.rgb * sunThroughClouds(input.world);
    let lambert = saturate(dot(normal, -push.light.xyz));
    float3 lit = albedo * (push.ambient.rgb + (direct * lambert));

    if (push.sun.a > 0.0)
    {
        // Water only. A Blinn-Phong lobe against the same sun, which is what puts the glitter path
        // on the sea under a low sun — and what makes the difference between the authoritative
        // surface and the rendered one visible at all, since the visual-only bands are exactly the
        // wavelengths this lobe picks up.
        let half = normalize(-push.light.xyz + toEye);
        let spec = pow(saturate(dot(normal, half)), 120.0) * push.sun.a;
        lit += direct * spec;
    }

#ifdef CY_WORLD_DIVE_SHADER
    return float4(tonemap(viewMedium(lit, input.world, false)), 1.0);
#else
    return float4(tonemap(throughAir(lit, input.world)), 1.0);
#endif
}
