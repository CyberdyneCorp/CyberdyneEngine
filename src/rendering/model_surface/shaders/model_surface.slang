// SPDX-License-Identifier: MIT
// An imported model in the frame's passes, for what the frame's own shaders do not draw: a surface
// cut out by its alpha, seen from both sides, or whose textures do not repeat.
//
// THE SURFACE IS THE STANDARD ONE, read as `cy.frame`'s `surfaceOf` reads it, and lit by
// `cyShadeForward`. What is added is three things a glTF material says: `alphaCutoff`,
// `doubleSided` and a sampler's wrap. The frame's shaders are untouched, so a model that says none
// of them is drawn by them and costs what it did.
//
// A SEE-THROUGH ONE is drawn in the transparent pass, back to front: `cyModelSeeThroughFragment`
// adds its own light, after `cyModelTintFragment` has dimmed what is behind it where it is glass.
//
// THE DEPTH PREPASS AND THE SHADOW PASS CUT. The opaque pass tests depth EQUAL against the prepass,
// so it shades exactly the texels the prepass kept.
//
// THE FOURTH STREAM of a skinned draw is last frame's positions in the depth pass, and the lightmap
// coordinates in the opaque one, as a rigid draw has them in every pass.
//
// src/rendering/model_surface/shaders/regenerate.py compiles it.

// First, so set 0 is laid out globals, textures, sampler: in the other order Slang reports the
// globals block and the unbounded texture array as overlapping.
import cy.globals;
import cy.frame;
import cy.brdf;
import cy.light;
import cy.material;
import cy.packing;

/// `SurfaceRow` in model_surface.cpp.
struct ModelSurfaceRow
{
    /// Zero cuts nothing out. Of a blended material, how opaque casts a shadow.
    float cutoff;
    /// Two bits a map and axis, base colour's u lowest: 0 repeats, 1 clamps, 2 mirrors.
    uint wrap;
    uint twoSided;
    /// How much light goes through, 0 to 1. Without a cutoff, times the base colour's alpha.
    float transmission;
    /// Each map's texels, the width in the low half.
    uint4 texels;
};

struct ModelSurfaceSet
{
    /// By the material's slot in the frame's table.
    StructuredBuffer<ModelSurfaceRow> rows;
    /// Zenith, horizon and ground, for glass to reflect.
    StructuredBuffer<float4> surroundings;
};

[[vk::binding(0, 3)]]
ParameterBlock<ModelSurfaceSet> modelSurface;

#define cyFrame cyFrameView.frame

static const uint kBaseColour = 0u;
static const uint kNormal = 1u;
static const uint kPacked = 2u;
static const uint kEmissive = 3u;

uint materialWord(uint material, uint word)
{
    return cyFrameView.materialWords[material * cyFrame.counts.y + word];
}

float3 materialColour(uint material, uint word)
{
    return float3(asfloat(materialWord(material, word)), asfloat(materialWord(material, word + 1u)),
                  asfloat(materialWord(material, word + 2u)));
}

/// The slot of the global table a material's map is in, as `materialTextureSlot` answers.
uint mapSlot(uint material, uint map)
{
    let word = cyFrame.materialTextures[map];
    return word == kCyNoMaterialTexture ? kCyNoMaterialTexture : materialWord(material, word);
}

// --- Wrap ----------------------------------------------------------------------------------------

/// One coordinate folded into the image by `mode`. The frame's sampler repeats, so a coordinate that
/// does not is held `half` a texel off the edge, or the filter would mix in the far one.
float foldCoordinate(float at, uint mode, float half)
{
    if (mode == 0u)
    {
        return at;
    }
    let folded = mode == 1u ? at : abs(at - 2.0 * round(at * 0.5));
    return clamp(folded, half, 1.0 - half);
}

/// A map at `uv`, wrapped as its material says. The gradients are of the coordinate BEFORE it was
/// folded: across a fold they would name the smallest mip.
float4 sampleMap(ModelSurfaceRow row, uint map, uint slot, float2 uv)
{
    let across = ddx(uv);
    let down = ddy(uv);
    let modes = (row.wrap >> (map * 4u)) & 0xFu;
    var at = uv;
    if (modes != 0u)
    {
        let size = float2(float(row.texels[map] & 0xFFFFu), float(row.texels[map] >> 16u));
        let covered = max(dot(across * size, across * size), dot(down * size, down * size));
        // The larger of the two mips the filter reads: 2^ceil(log2(texels a pixel)).
        let texel = exp2(ceil(max(0.5 * log2(max(covered, 1.0)), 0.0)));
        let half = min(0.5 * texel / max(size, 1.0), 0.5);
        at = float2(foldCoordinate(uv.x, modes & 3u, half.x),
                    foldCoordinate(uv.y, modes >> 2u, half.y));
    }
    return cyMaterialSampleTextureGrad(slot, at, across, down);
}

// --- The surface ---------------------------------------------------------------------------------

float alphaAt(uint material, float2 uv)
{
    let row = modelSurface.rows[material];
    // Sampled whatever the cutoff, because a derivative may not sit under a varying branch.
    let slot = mapSlot(material, kBaseColour);
    var alpha = asfloat(materialWord(material, cyFrame.materialOffsets.x + 3u));
    if (slot != kCyNoMaterialTexture)
    {
        alpha *= sampleMap(row, kBaseColour, slot, uv).a;
    }
    return alpha;
}

bool cutOut(uint material, float2 uv)
{
    return alphaAt(material, uv) < modelSurface.rows[material].cutoff;
}

/// `surfaceOf`, with each map wrapped its own way.
Surface surfaceAt(uint material, float3 tint, float2 uv)
{
    let row = modelSurface.rows[material];
    let words = cyFrame.materialOffsets;
    var surface = defaultSurface();
    surface.albedo = materialColour(material, words.x) * tint;
    surface.roughness = clamp(asfloat(materialWord(material, words.y)), 0.02, 1.0);
    surface.metallic = saturate(asfloat(materialWord(material, words.z)));
    surface.emission = materialColour(material, words.w);
    let base = mapSlot(material, kBaseColour);
    if (base != kCyNoMaterialTexture)
    {
        surface.albedo *= sampleMap(row, kBaseColour, base, uv).rgb;
    }
    let packed = mapSlot(material, kPacked);
    if (packed != kCyNoMaterialTexture)
    {
        let orm = sampleMap(row, kPacked, packed, uv).rgb;
        surface.occlusion = orm.r;
        surface.roughness = clamp(surface.roughness * orm.g, 0.02, 1.0);
        surface.metallic *= orm.b;
    }
    let emissive = mapSlot(material, kEmissive);
    if (emissive != kCyNoMaterialTexture)
    {
        surface.emission *= sampleMap(row, kEmissive, emissive, uv).rgb;
    }
    return surface;
}

/// The shading normal on the side that is seen. The map is applied to the front, as
/// `surfaceNormalOf` applies it, and the whole of it turned round for the back: a bump is a dent
/// from behind.
float3 normalAt(uint material, CyForwardVertex input, bool front)
{
    let side = front ? 1.0 : -1.0;
    let normal = normalize(input.normal);
    let slot = mapSlot(material, kNormal);
    if (slot == kCyNoMaterialTexture)
    {
        return normal * side;
    }
    let texel = sampleMap(modelSurface.rows[material], kNormal, slot, input.uv).rgb * 2.0 - 1.0;
    let acrossX = ddx(input.relativePosition);
    let acrossY = ddy(input.relativePosition);
    let uvX = ddx(input.uv);
    let uvY = ddy(input.uv);
    let alongX = cross(acrossY, normal);
    let alongY = cross(normal, acrossX);
    let facing = dot(acrossX, alongX) < 0.0 ? -1.0 : 1.0;
    let towardsU = (alongX * uvX.x + alongY * uvY.x) * facing;
    let towardsV = (alongX * uvX.y + alongY * uvY.y) * facing;
    let longest = max(dot(towardsU, towardsU), dot(towardsV, towardsV));
    if (longest <= 0.0)
    {
        return normal * side;
    }
    let scale = rsqrt(longest);
    return normalize(towardsU * (texel.x * scale) - towardsV * (texel.y * scale) +
                     normal * texel.z) *
           side;
}

// --- Vertices ------------------------------------------------------------------------------------

struct ModelDepthVertex
{
    float4 position : SV_Position;
    float3 normal : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float4 currentClip : TEXCOORD2;
    float4 previousClip : TEXCOORD3;
    nointerpolation uint material : TEXCOORD4;
};

struct ModelShadowVertex
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation uint material : TEXCOORD1;
};

/// A skinned frame's octahedral pair in the range the rigid stream keeps it in.
float2 skinnedNormal(float4 frame)
{
    return frame.xy * 0.5 + 0.5;
}

ModelDepthVertex depthVertex(float3 modelPosition, float3 previousPosition, float2 octahedral,
                             float2 uv)
{
    let draw = cyFrameView.drawInstances[cyDraw.drawIndex];
    let instance = cyFrameView.instances[draw.instanceSlot];
    ModelDepthVertex output;
    let relative = transformToRelative(instance, modelPosition);
    output.position = transformToClip(relative);
    output.currentClip = output.position;
    var previous = instance;
    let base = cyFrame.motionControl.x;
    if (base != kCyNoPreviousInstances)
    {
        previous = cyFrameView.instances[base + draw.instanceSlot];
    }
    let point = float4(transformToRelative(previous, previousPosition), 1.0);
    output.previousClip = float4(dot(cyFrame.previousRelativeToClipRow0, point),
                                 dot(cyFrame.previousRelativeToClipRow1, point),
                                 dot(cyFrame.previousRelativeToClipRow2, point),
                                 dot(cyFrame.previousRelativeToClipRow3, point));
    output.normal = rotateToRelative(instance, decodeOctahedral(octahedral));
    output.uv = uv;
    output.material = draw.material;
    return output;
}

ModelShadowVertex shadowVertex(float3 modelPosition, float2 uv)
{
    let draw = cyFrameView.drawInstances[cyDraw.drawIndex];
    ModelShadowVertex output;
    output.position = transformToShadowClip(
        transformToRelative(cyFrameView.instances[draw.instanceSlot], modelPosition));
    output.uv = uv;
    output.material = draw.material;
    return output;
}

CyForwardVertex forwardVertex(float3 modelPosition, float2 octahedral, float2 uv, float2 lightmapUv)
{
    let draw = cyFrameView.drawInstances[cyDraw.drawIndex];
    let instance = cyFrameView.instances[draw.instanceSlot];
    CyForwardVertex output;
    output.relativePosition = transformToRelative(instance, modelPosition);
    output.position = transformToClip(output.relativePosition);
    output.normal = rotateToRelative(instance, decodeOctahedral(octahedral));
    output.uv = uv;
    output.drawIndex = cyDraw.drawIndex;
    output.lightmapUv = lightmapUv;
    return output;
}

[shader("vertex")]
ModelDepthVertex cyModelDepthVertex(float3 modelPosition : POSITION, float4 packed : NORMAL,
                                    float2 uv : TEXCOORD0, float2 lightmapUv : TEXCOORD1)
{
    return depthVertex(modelPosition, modelPosition, packed.xy, uv);
}

[shader("vertex")]
ModelDepthVertex cyModelSkinnedDepthVertex(float3 modelPosition : POSITION, float4 frame : NORMAL,
                                           float2 uv : TEXCOORD0,
                                           float3 previousPosition : PREVIOUS_POSITION)
{
    return depthVertex(modelPosition, previousPosition, skinnedNormal(frame), uv);
}

[shader("vertex")]
ModelShadowVertex cyModelShadowVertex(float3 modelPosition : POSITION, float4 packed : NORMAL,
                                      float2 uv : TEXCOORD0)
{
    return shadowVertex(modelPosition, uv);
}

[shader("vertex")]
CyForwardVertex cyModelForwardVertex(float3 modelPosition : POSITION, float4 packed : NORMAL,
                                     float2 uv : TEXCOORD0, float2 lightmapUv : TEXCOORD1)
{
    return forwardVertex(modelPosition, packed.xy, uv, lightmapUv);
}

[shader("vertex")]
CyForwardVertex cyModelSkinnedForwardVertex(float3 modelPosition : POSITION, float4 frame : NORMAL,
                                            float2 uv : TEXCOORD0, float2 lightmapUv : TEXCOORD1)
{
    return forwardVertex(modelPosition, skinnedNormal(frame), uv, lightmapUv);
}

// --- Fragments -----------------------------------------------------------------------------------

/// How many shadow texels further from the light a surface with two sides is written. The frame
/// culls the faces the light meets, so what it lights is never what it wrote; a sheet has no other
/// face to write, and unmoved it would shade itself. Wider than the frame's 3x3 filter reaches.
static const float kSheetTexels = 3.0;

[shader("fragment")]
float cyModelShadowFragment(ModelShadowVertex input) : SV_Target
{
    let slope = abs(ddx(input.position.z)) + abs(ddy(input.position.z));
    if (cutOut(input.material, input.uv))
    {
        discard;
    }
    if (modelSurface.rows[input.material].twoSided != 0u)
    {
        // Nearer the light is greater.
        return input.position.z - slope * kSheetTexels;
    }
    return input.position.z;
}

[shader("fragment")]
CyDepthOutput cyModelDepthFragment(ModelDepthVertex input, bool front : SV_IsFrontFace)
{
    if (cutOut(input.material, input.uv))
    {
        discard;
    }
    let normal = normalize(input.normal) * (front ? 1.0 : -1.0);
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

[shader("fragment")]
float4 cyModelForwardFragment(CyForwardVertex input, bool front : SV_IsFrontFace) : SV_Target
{
    let draw = cyFrameView.drawInstances[input.drawIndex];
    var shaded = input;
    shaded.normal = normalAt(draw.material, input, front);
    let tint = cyFrameView.instances[draw.instanceSlot].tint.rgb;
    return cyShadeForward(surfaceAt(draw.material, tint, input.uv), shaded);
}

// --- See-through ---------------------------------------------------------------------------------

CySeenThrough seenThrough(CyForwardVertex input, bool front)
{
    let draw = cyFrameView.drawInstances[input.drawIndex];
    let row = modelSurface.rows[draw.material];
    var shaded = input;
    shaded.normal = normalAt(draw.material, input, front);
    let tint = cyFrameView.instances[draw.instanceSlot].tint.rgb;
    // One alpha for two things: of a blended material how much of it there is, and of glass how much
    // a place lets through.
    let alpha = saturate(alphaAt(draw.material, input.uv));
    let blended = row.cutoff > 0.0;
    CySurroundings about;
    about.zenith = modelSurface.surroundings[0].rgb;
    about.horizon = modelSurface.surroundings[1].rgb;
    about.ground = modelSurface.surroundings[2].rgb;
    return cySeeThrough(surfaceAt(draw.material, tint, input.uv), shaded, blended ? alpha : 1.0,
                        row.transmission * (blended ? 1.0 : alpha), about);
}

/// The light, and in alpha how much of what is behind is hidden. The blend that follows a tint takes
/// no notice of the alpha.
[shader("fragment")]
float4 cyModelSeeThroughFragment(CyForwardVertex input, bool front : SV_IsFrontFace) : SV_Target
{
    let seen = seenThrough(input, front);
    return float4(seen.light, 1.0 - seen.through.g);
}

/// What the picture behind is multiplied by.
[shader("fragment")]
float4 cyModelTintFragment(CyForwardVertex input, bool front : SV_IsFrontFace) : SV_Target
{
    return float4(seenThrough(input, front).through, 1.0);
}
