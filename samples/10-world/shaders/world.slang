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
// like everything else. That removes the second pipeline state a depth-write-disabled background
// pass would need, and it costs nothing: the dome's radius is inside the far plane and every piece
// of terrain is nearer than it. `push.eye.w` switches the fragment stage between lit and emissive,
// which is one branch over a uniform and therefore free.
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

import cy.aerial_perspective;
import cy.cloud_shadow;
import cy.decal;
import cy.field;

struct WorldPush
{
    // Rows of the world-to-clip matrix. See the header comment.
    float4 row0;
    float4 row1;
    float4 row2;
    float4 row3;
    // xyz is the direction light TRAVELS; w is unused and keeps the block 16-byte aligned.
    float4 light;
    // xyz is the eye in world-relative space; w selects the fragment path: 0 lit, 1 emissive.
    float4 eye;
    // rgb is the sun's colour after the atmosphere and the clouds, already divided by the frame's
    // exposure; a is the specular strength, which is non-zero only for water.
    float4 sun;
    // rgb is the ambient term, which is the sky's own mean radiance divided by the same exposure;
    // a is unused.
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
    /// One element. xy: metres from the world-relative origin to the image's origin corner, the f64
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

/// Binding 3 contains decals in lit draws and this camera-local density brick only in
/// the opt-in sky draw. A zero width is the empty volume.
float densityWord(uint3 p, uint width, uint height, uint base)
{
    return asfloat(cloudShadow.decals[base + (p.z * height + p.y) * width + p.x]);
}

/// Convert world metres to the two-rate lattice sampled from the CPU's exact CloudField.
float brickAxis(float position, float nearRadius, float farRadius, float nearCells, float halfWidth)
{
    let metres = abs(position);
    let cells = metres <= nearRadius
                    ? metres * (nearCells / nearRadius)
                    : nearCells + (metres - nearRadius) *
                                      ((halfWidth - nearCells) / (farRadius - nearRadius));
    return halfWidth + (position < 0.0 ? -cells : cells);
}

struct CloudBrick
{
    uint width;
    uint height;
    uint base;
    float bottom;
    float top;
    float radius;
    float eyeAltitude;
    float planetRadius;
    float nearRadius;
    float nearCells;
};

float brickDensity(float3 point, CloudBrick brick)
{
    if (abs(point.x) > brick.radius || abs(point.z) > brick.radius ||
        point.y < brick.bottom || point.y > brick.top)
        return 0.0;
    let width = brick.width;
    let height = brick.height;
    let base = brick.base;
    let halfWidth = float(width - 1u) * 0.5;
    let limit = uint3(width - 1u, height - 1u, width - 1u);
    let q = clamp(float3(brickAxis(point.x, brick.nearRadius, brick.radius, brick.nearCells, halfWidth),
                         (point.y - brick.bottom) * (float(height - 1u) / (brick.top - brick.bottom)),
                         brickAxis(point.z, brick.nearRadius, brick.radius, brick.nearCells, halfWidth)),
                  0.0, float3(limit));
    let lo = uint3(floor(q));
    let hi = min(lo + 1u, limit);
    let f = frac(q);
    let a = lerp(densityWord(lo, width, height, base),
                 densityWord(uint3(hi.x, lo.y, lo.z), width, height, base), f.x);
    let b = lerp(densityWord(uint3(lo.x, hi.y, lo.z), width, height, base),
                 densityWord(uint3(hi.xy, lo.z), width, height, base), f.x);
    let c = lerp(densityWord(uint3(lo.xy, hi.z), width, height, base),
                 densityWord(uint3(hi.x, lo.y, hi.z), width, height, base), f.x);
    let d = lerp(densityWord(uint3(lo.x, hi.yz), width, height, base),
                 densityWord(hi, width, height, base), f.x);
    return lerp(lerp(a, b, f.y), lerp(c, d, f.y), f.z);
}

/// Stable roots in metres for an altitude shell. Factor the difference of squared radii
/// and divide for the small root, so a reference height near the planet is not rounded away.
float2 cloudShell(float altitude, float eyeAltitude, float planetRadius, float vertical)
{
    let b = (planetRadius + eyeAltitude) * vertical;
    let c = (eyeAltitude - altitude) * (2.0 * planetRadius + eyeAltitude + altitude);
    let discriminant = b * b - c;
    if (discriminant < 0.0)
        return float2(1.0, -1.0);
    let radical = sqrt(discriminant);
    let q = -b - (b < 0.0 ? -radical : radical);
    let second = abs(q) > 1e-6 ? c / q : -b;
    return float2(min(q, second), max(q, second));
}

/// Henyey-Greenstein without the common 1/(4*pi) factor: the two lobes share the demo's
/// existing irradiance scale. Forward scattering lights the rim; a weaker back lobe keeps
/// sunlit faces readable when the sun is behind the camera.
float cloudPhase(float cosine, float anisotropy)
{
    let g2 = anisotropy * anisotropy;
    let denominator = max(1.0 + g2 - 2.0 * anisotropy * cosine, 0.025);
    return (1.0 - g2) / (denominator * sqrt(denominator));
}

float3 marchCloudBrick(float3 direction, float3 clear)
{
    CloudBrick brick;
    brick.width = cloudShadow.decals[0];
    if (brick.width == 0u)
        return clear;
    brick.height = cloudShadow.decals[1];
    brick.base = cloudShadow.decals[2];
    brick.bottom = asfloat(cloudShadow.decals[3]);
    brick.top = asfloat(cloudShadow.decals[4]);
    brick.radius = asfloat(cloudShadow.decals[5]);
    brick.eyeAltitude = asfloat(cloudShadow.decals[6]);
    brick.planetRadius = asfloat(cloudShadow.decals[7]);
    brick.nearRadius = asfloat(cloudShadow.decals[8]);
    brick.nearCells = float(cloudShadow.decals[9]);

    let ground = cloudShell(0.0, brick.eyeAltitude, brick.planetRadius, direction.y);
    // Ground can occlude the back of the shell, not the cloud between an aircraft and the planet.
    let groundLimit = ground.x >= 0.0 && ground.x <= ground.y ? ground.x : brick.radius;
    let inner = cloudShell(brick.bottom, brick.eyeAltitude, brick.planetRadius, direction.y);
    let outer = cloudShell(brick.top, brick.eyeAltitude, brick.planetRadius, direction.y);
    if (outer.y <= 0.0)
        return clear;
    float nearDistance = 0.0;
    float farDistance = outer.y;
    if (brick.eyeAltitude < brick.bottom)
        nearDistance = max(inner.y, 0.0);
    else if (brick.eyeAltitude > brick.top)
    {
        if (outer.x < 0.0)
            return clear;
        nearDistance = outer.x;
        if (inner.x >= 0.0 && inner.x <= inner.y)
            farDistance = inner.x;
    }
    farDistance = min(farDistance, min(groundLimit, brick.radius));
    if (farDistance <= nearDistance)
        return clear;

    let sun = normalize(-push.light.xyz);
    let sunCosine = dot(direction, sun);
    let phase = 0.69 * cloudPhase(sunCosine, 0.48) +
                0.21 * cloudPhase(sunCosine, -0.18);
    // The fine region is a square in x/z, so a diagonal ray spends longer in it.
    let horizontal = max(abs(direction.x), abs(direction.z));
    let fineExit = brick.nearRadius / max(horizontal, 1e-5);
    let split = clamp(fineExit, nearDistance, farDistance);
    let skyBlendScale = 1.0 / brick.radius;
    let nearCount = split >= farDistance ? 40u : (split <= nearDistance ? 0u : 26u);
    let nearStep = (split - nearDistance) / float(max(nearCount, 1u));
    let farStep = (farDistance - split) / float(max(40u - nearCount, 1u));
    let eyeRadius = brick.planetRadius + brick.eyeAltitude;
    float transmittance = 1.0;
    float3 scatter = 0.0;
    for (uint i = 0u; i < 40u; ++i)
    {
        let near = i < nearCount;
        let step = near ? nearStep : farStep;
        let distance = near ? nearDistance + (float(i) + 0.5) * step
                            : split + (float(i - nearCount) + 0.5) * step;
        float3 point = direction * distance;
        let squaredDelta = (2.0 * eyeRadius * direction.y + distance) * distance;
        point.y = brick.eyeAltitude +
                  squaredDelta / (sqrt(eyeRadius * eyeRadius + squaredDelta) + eyeRadius);
        let density = brickDensity(point, brick)
                      * (1.0 - smoothstep(0.74, 1.0, distance / brick.radius));
        if (density < 1e-6)
            continue;
        // Two midpoint samples approximate optical depth over short and broad segments.
        // A broad, less-extinguished scattering term fills the core without flattening
        // the shadowed base. The density response is angle-independent; only direct light
        // receives the directional lobe.
        let tau = brickDensity(point + sun * 110.0, brick) * 220.0
                  + brickDensity(point + sun * 500.0, brick) * 560.0;
        let broad = exp(-0.24 * tau);
        let direct = 0.72 * phase * exp(-tau);
        let localFill = 0.30 * broad * (1.0 - 0.25 * exp(-220.0 * density));
        let source = push.ambient.rgb * (1.22 + 0.40 * broad)
                     + push.sun.rgb * (direct + localFill);
        let stepTransmission = exp(-density * step);
        let aerialBlend = smoothstep(0.26, 1.0, distance * skyBlendScale) * 0.86;
        scatter += lerp(source, clear, aerialBlend) * (transmittance * (1.0 - stepTransmission));
        transmittance *= stepTransmission;
        if (transmittance < 0.005)
            break;
    }
    return clear * transmittance + scatter;
}

[shader("fragment")]
float4 worldFragment(VertexOutput input) : SV_Target
{
    if (push.eye.w > 1.5)
    {
        let ray = normalize(input.world - push.eye.xyz);
        return float4(tonemap(marchCloudBrick(ray, input.color)), 1.0);
    }
    if (push.eye.w > 0.5)
    {
        // The sky dome is already scene-linear output from its device producer. Nothing is lit,
        // because a sky is not a surface.
        return float4(tonemap(input.color), 1.0);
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

    return float4(tonemap(throughAir(lit, input.world)), 1.0);
}
