// SPDX-License-Identifier: MIT
// Plants in the frame's passes: a cut-out surface with two sides, moved by the wind, which light
// comes through.
//
// THREE PASSES, ONE SURFACE. The depth prepass and the shadow pass cut the leaf out; the opaque pass
// tests depth EQUAL against the prepass, so it shades exactly the texels the prepass kept and needs
// no cut-out of its own. All three place a vertex through `placedVertex`.
//
// THE FRAME'S OWN SHADERS ARE UNTOUCHED: these are pipelines a draw selects
// (`FrameRecorder::set_draw_pipeline`), so an opaque draw costs what it did.
//
// A DRAW IS A RUN OF PLANTS. The record is at the push constant plus the instance, and its index goes
// on to the fragment stage, so plants that share a mesh and a material are one call
// (`DrawPipelineSelection::instanced`). Everything that differs between them — the placement, the
// tint, the phase, the fade — is read through that record.
//
// THE STREAMS are the frame's four with two of them read differently, which `pack_place` in
// foliage_surface.h writes:
//
//   normal   xy  the octahedral normal, as every mesh has it
//            zw  how open the vertex is to the sky, and its wind phase, where a rigid mesh keeps the
//                tangent: a leaf's tangent frame comes from its texture coordinates' derivatives
//   uv2      x   height on the plant, y distance from its axis, as fractions, where a rigid mesh
//                keeps its lightmap coordinates: a plant is not lightmapped
//
// src/rendering/foliage_surface/shaders/regenerate.py compiles it.

// First, so set 0 is laid out globals, textures, sampler: in the other order Slang reports the
// globals block and the unbounded texture array as overlapping.
import cy.globals;
import cy.frame;
import cy.brdf;
import cy.foliage_wind;
import cy.light;
import cy.material;
import cy.packing;

struct FoliageFrame
{
    /// xyz metres a second, w the phase; then the same for the frame before.
    float4 wind;
    float4 previousWind;
    /// Seconds now and at the frame before.
    float2 seconds;
    /// Words into a material: `alpha_cutoff`, `subsurface_color`, `normal_texture`,
    /// `detail_texture`.
    uint cutoffWord;
    uint transmissionWord;
    uint normalWord;
    uint opennessWord;
    uint unused0;
    uint unused1;
};

struct FoliageSpecies
{
    float amplitude;
    float stiffness;
    uint terms;
    uint unused;
};

struct FoliageSet
{
    StructuredBuffer<FoliageFrame> frame;
    /// By the material's slot in the frame's table.
    StructuredBuffer<FoliageSpecies> species;
};

[[vk::binding(0, 3)]]
ParameterBlock<FoliageSet> foliage;

#define cyFrame cyFrameView.frame
#define FRAME foliage.frame[0]

uint materialWord(uint material, uint word)
{
    return cyFrameView.materialWords[material * cyFrame.counts.y + word];
}

// --- Vertices ------------------------------------------------------------------------------------

struct FoliagePlace
{
    float3 relative;
    float3 previousRelative;
};

/// Where a vertex is, relative to this frame's eye, now and at the frame before.
FoliagePlace placedVertex(CyDrawInstance draw, float3 modelPosition, float4 packed, float2 place)
{
    let instance = cyFrameView.instances[draw.instanceSlot];
    let species = foliage.species[draw.material];
    CyWindResponse response;
    response.amplitude = species.amplitude;
    response.stiffness = species.stiffness;
    response.terms = species.terms;
    CyWindVertex at;
    at.height = place.x;
    at.radial = place.y;
    at.phase = packed.w;
    // The tint's fourth component, which no other surface reads, is the plant's phase.
    at.instancePhase = instance.tint.w;

    CyWindState now;
    now.wind = FRAME.wind.xyz;
    now.phase = FRAME.wind.w;
    now.seconds = FRAME.seconds.x;
    CyWindState before;
    before.wind = FRAME.previousWind.xyz;
    before.phase = FRAME.previousWind.w;
    before.seconds = FRAME.seconds.y;

    FoliagePlace placed;
    placed.relative = transformToRelative(instance, modelPosition) +
                      cyWindDisplacement(now, response, at);
    let base = cyFrame.motionControl.x;
    var previous = instance;
    if (base != kCyNoPreviousInstances)
    {
        previous = cyFrameView.instances[base + draw.instanceSlot];
    }
    placed.previousRelative = transformToRelative(previous, modelPosition) +
                              cyWindDisplacement(before, response, at);
    return placed;
}

struct FoliageVertex
{
    float4 position : SV_Position;
    float3 relative : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float openness : TEXCOORD3;
    nointerpolation uint drawIndex : TEXCOORD4;
};

[shader("vertex")]
FoliageVertex cyFoliageForwardVertex(float3 modelPosition : POSITION, float4 packed : NORMAL,
                                     float2 uv : TEXCOORD0, float2 place : TEXCOORD1,
                                     uint instanceId : SV_InstanceID)
{
    let index = cyDraw.drawIndex + instanceId;
    let draw = cyFrameView.drawInstances[index];
    let placed = placedVertex(draw, modelPosition, packed, place);
    FoliageVertex output;
    output.relative = placed.relative;
    output.position = transformToClip(placed.relative);
    output.normal = rotateToRelative(cyFrameView.instances[draw.instanceSlot],
                                     decodeOctahedral(packed.xy));
    output.uv = uv;
    output.drawIndex = index;
    output.openness = packed.z;
    return output;
}

struct FoliageDepthVertex
{
    float4 position : SV_Position;
    float3 relative : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float4 currentClip : TEXCOORD3;
    float4 previousClip : TEXCOORD4;
    nointerpolation uint drawIndex : TEXCOORD5;
};

[shader("vertex")]
FoliageDepthVertex cyFoliageDepthVertex(float3 modelPosition : POSITION, float4 packed : NORMAL,
                                        float2 uv : TEXCOORD0, float2 place : TEXCOORD1,
                                     uint instanceId : SV_InstanceID)
{
    let index = cyDraw.drawIndex + instanceId;
    let draw = cyFrameView.drawInstances[index];
    let placed = placedVertex(draw, modelPosition, packed, place);
    FoliageDepthVertex output;
    output.relative = placed.relative;
    output.position = transformToClip(placed.relative);
    output.normal = rotateToRelative(cyFrameView.instances[draw.instanceSlot],
                                     decodeOctahedral(packed.xy));
    output.uv = uv;
    output.drawIndex = index;
    output.currentClip = output.position;
    let point = float4(placed.previousRelative, 1.0);
    output.previousClip = float4(dot(cyFrame.previousRelativeToClipRow0, point),
                                 dot(cyFrame.previousRelativeToClipRow1, point),
                                 dot(cyFrame.previousRelativeToClipRow2, point),
                                 dot(cyFrame.previousRelativeToClipRow3, point));
    return output;
}

struct FoliageShadowVertex
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation uint drawIndex : TEXCOORD1;
};

[shader("vertex")]
FoliageShadowVertex cyFoliageShadowVertex(float3 modelPosition : POSITION, float4 packed : NORMAL,
                                          float2 uv : TEXCOORD0, float2 place : TEXCOORD1,
                                     uint instanceId : SV_InstanceID)
{
    let index = cyDraw.drawIndex + instanceId;
    let draw = cyFrameView.drawInstances[index];
    let placed = placedVertex(draw, modelPosition, packed, place);
    FoliageShadowVertex output;
    output.position = transformToShadowClip(placed.relative);
    output.uv = uv;
    output.drawIndex = index;
    return output;
}

// --- The surface ---------------------------------------------------------------------------------

/// The share of a pixel a leaf's alpha is averaged over.
static const float kAlphaFootprint = 0.3;

/// One number a pixel, evenly spread over [0, 1): what a cross-fade compares its progress with.
float fadeNoise(float2 pixel)
{
    return frac(52.9829189 * frac(dot(floor(pixel), float2(0.06711056, 0.00583715))));
}

/// The leaf's alpha, from a sharper mip than its colour's. Where a pixel spans several texels a
/// needle is thinner than the pixel, and cutting the average turns a spray of them into a solid
/// flake. A sample finer than the pixel lands on a needle or between two, and the jittered frames
/// the temporal pass averages make a spray the sky shows through.
///
/// The footprint is made square, as wide as its longer side, so a frame whose materials are sampled
/// anisotropically takes one sample here. The cut is in or out, and in the shadow map, where most
/// leaves are cut, eight samples of it cost as much as the rest of the pass.
float leafAlpha(uint slot, float2 uv)
{
    let across = ddx(uv) * kAlphaFootprint;
    let down = ddy(uv) * kAlphaFootprint;
    let side = dot(across, across) > dot(down, down) ? across : down;
    return cyMaterialSampleTextureGrad(slot, uv, side, float2(-side.y, side.x)).a;
}

/// Whether a texel is cut out: outside the leaf, or given to the other level of a cross-fade. THE
/// TWO LEVELS KEEP COMPLEMENTARY PIXELS, so the pair covers what one does.
bool cutOut(uint material, uint fadeWord, float2 uv, float2 pixel)
{
    let cutoff = asfloat(materialWord(material, FRAME.cutoffWord));
    let slot = materialWord(material, cyFrame.materialTextures.x);
    // Sampled whatever the cutoff, because a derivative may not sit under a varying branch.
    let alpha = slot == kCyNoMaterialTexture ? 1.0 : leafAlpha(slot, uv);
    if (cutoff > 0.0 && alpha < cutoff)
    {
        return true;
    }
    if ((fadeWord & 0x200u) == 0u)
    {
        return false;
    }
    let arriving = fadeNoise(pixel) < float(fadeWord & 0xFFu) / 255.0;
    return arriving != ((fadeWord & 0x100u) != 0u);
}

/// The normal on the side of the leaf that is seen: the stored one, reflected through the leaf's
/// plane when the back faces the eye. A normal that stands on its leaf comes out NEGATED, and one
/// that leans along it — a crown's, shared by every leaf there — keeps its lean.
float3 facingNormal(float3 normal, float3 plane, bool front)
{
    return front ? normal : normal - 2.0 * dot(normal, plane) * plane;
}

float3 leafPlane(float3 relative)
{
    return normalize(cross(ddx(relative), ddy(relative)));
}

/// `normal` bent by the leaf's own relief. The tangent frame is the texture coordinates'.
float3 reliefNormal(float3 normal, float3 relative, float2 uv, float2 slope)
{
    let pdx = ddx(relative);
    let pdy = ddy(relative);
    let udx = ddx(uv);
    let udy = ddy(uv);
    let determinant = udx.x * udy.y - udy.x * udx.y;
    if (abs(determinant) < 1e-14)
    {
        return normal;
    }
    let along = (pdx * udy.y - pdy * udx.y) * sign(determinant);
    // Texture rows run down, and the relief was written with up positive.
    let up = (pdx * udy.x - pdy * udx.x) * sign(determinant);
    let bent = normal + (normalize(along) * slope.x + normalize(up) * slope.y) * 0.6;
    return dot(bent, bent) > 1e-6 ? normalize(bent) : normal;
}

// --- Fragments -----------------------------------------------------------------------------------

[shader("fragment")]
float cyFoliageShadowFragment(FoliageShadowVertex input) : SV_Target
{
    let draw = cyFrameView.drawInstances[input.drawIndex];
    if (cutOut(draw.material, draw.parameterOffset, input.uv, input.position.xy))
    {
        discard;
    }
    return input.position.z;
}

[shader("fragment")]
CyDepthOutput cyFoliageDepthFragment(FoliageDepthVertex input, bool front : SV_IsFrontFace)
{
    let draw = cyFrameView.drawInstances[input.drawIndex];
    let plane = leafPlane(input.relative);
    if (cutOut(draw.material, draw.parameterOffset, input.uv, input.position.xy))
    {
        discard;
    }
    let normal = facingNormal(normalize(input.normal), plane, front);
    CyDepthOutput output;
    output.normalRoughness = float4(encodeOctahedral(normal), 1.0, 1.0);
    // The jitter removed as `cyDepthFragment` removes it.
    let currentNdc = input.currentClip.xy / input.currentClip.w -
                     cyFrame.temporalJitter.xy * 2.0 * cyFrame.extentAndInverse.zw;
    let previousNdc = input.previousClip.xy / input.previousClip.w;
    output.velocity = float2((previousNdc.x - currentNdc.x) * 0.5,
                             (currentNdc.y - previousNdc.y) * 0.5);
    return output;
}

/// How deep in its crown a leaf lies without being shaded by it, metres.
static const float kLeafDepth = 0.4;

/// The frame's shadow map in four taps: enough for light that has been through a leaf.
float throughShadow(uint light, float3 relative)
{
    if (cyFrame.shadowControl.w == 0u || cyFrame.shadowControl.x == kCyNoMaterialTexture ||
        cyFrame.shadowControl.y != light)
    {
        return 1.0;
    }
    if ((cyFrame.sunCascadeControl.x & kCySunShadowTiled) != 0u)
    {
        // A leaf's own neighbours are close behind it, and shade it no more than it does itself:
        // in metres here, because the depths' unit is as large as the world.
        let metre = length(cyFrame.shadowToClipRow2.xyz);
        return cySunThroughVisibility(relative, 1.0, min(0.0015, kLeafDepth * metre));
    }
    let clip = transformToShadowClip(relative);
    let ndc = clip.xyz / clip.w;
    let uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (any(uv < 0.0) || any(uv > 1.0))
    {
        return 1.0;
    }
    let texel = 1.0 / float(max(cyFrame.shadowControl.z, 1u));
    float visible = 0.0;
    for (uint tap = 0u; tap < 4u; ++tap)
    {
        let offset = float2((tap & 1u) != 0u ? 1.0 : -1.0, (tap & 2u) != 0u ? 1.0 : -1.0) * texel;
        let stored = cyMaterialSampleTextureLevel(cyFrame.shadowControl.x, uv + offset, 0.0).r;
        // A leaf's own neighbours are close behind it, and shade it no more than it does itself.
        visible += ndc.z + 0.002 >= stored ? 0.25 : 0.0;
    }
    return visible;
}

/// The sun coming THROUGH the leaf: what falls on the far side, less what the leaf keeps, brighter
/// looking toward the sun. A few instructions a light, for the frame's listed directional lights.
float3 transmitted(float3 albedo, float3 transmission, float3 normal, float3 relative)
{
    let listed = (cyFrame.directionalLights.w & kCyDirectionalListed) != 0u;
    if (!listed || all(transmission <= 0.0))
    {
        return float3(0.0);
    }
    let toEye = normalize(-relative);
    float3 through = float3(0.0);
    for (uint slot = 0u; slot < min(cyFrame.directionalLights.w & 0xFFu, 3u); ++slot)
    {
        let index = cyFrame.directionalLights[slot];
        let sample = evaluateLight(cyFrameView.lights[index], relative);
        let behind = saturate(-dot(normal, sample.direction));
        let toward = saturate(-dot(toEye, sample.direction));
        let lobe = toward * toward * toward * toward;
        through += sample.illuminance * (behind + 0.5 * lobe) * throughShadow(index, relative);
    }
    return albedo * transmission * through / 3.14159265;
}

[shader("fragment")]
float4 cyFoliageForwardFragment(FoliageVertex input, bool front : SV_IsFrontFace) : SV_Target
{
    let draw = cyFrameView.drawInstances[input.drawIndex];
    let material = draw.material;
    var normal = facingNormal(normalize(input.normal), leafPlane(input.relative), front);
    let relief = materialWord(material, FRAME.normalWord);
    if (relief != kCyNoMaterialTexture)
    {
        let slope = cyMaterialSampleTexture(relief, input.uv).xy * 2.0 - 1.0;
        normal = reliefNormal(normal, input.relative, input.uv, slope);
    }
    var openness = input.openness;
    let sky = materialWord(material, FRAME.opennessWord);
    if (sky != kCyNoMaterialTexture)
    {
        openness *= cyMaterialSampleTexture(sky, input.uv).r;
    }
    let words = cyFrame.materialOffsets;
    var surface = defaultSurface();
    surface.albedo = float3(asfloat(materialWord(material, words.x)),
                            asfloat(materialWord(material, words.x + 1u)),
                            asfloat(materialWord(material, words.x + 2u))) *
                     cyFrameView.instances[draw.instanceSlot].tint.rgb;
    let colour = materialWord(material, cyFrame.materialTextures.x);
    if (colour != kCyNoMaterialTexture)
    {
        surface.albedo *= cyMaterialSampleTexture(colour, input.uv).rgb;
    }
    surface.roughness = clamp(asfloat(materialWord(material, words.y)), 0.02, 1.0);
    surface.metallic = 0.0;
    surface.occlusion = openness;
    // THE CROWN SHADES ITSELF past the reach of any shadow map, so a far tree keeps its depth.
    surface.albedo *= lerp(0.6, 1.0, openness);
    let through = float3(asfloat(materialWord(material, FRAME.transmissionWord)),
                         asfloat(materialWord(material, FRAME.transmissionWord + 1u)),
                         asfloat(materialWord(material, FRAME.transmissionWord + 2u)));
    surface.emission = transmitted(surface.albedo, through, normal, input.relative);

    CyForwardVertex lit;
    lit.position = input.position;
    lit.relativePosition = input.relative;
    lit.normal = normal;
    lit.uv = input.uv;
    lit.drawIndex = input.drawIndex;
    lit.lightmapUv = float2(0.0);
    return cyShadeForward(surface, lit);
}
