// SPDX-License-Identifier: MIT
// The blades `grass_expand.slang` wrote, drawn in the forward frame's depth prepass and its opaque
// pass.
//
// A blade is a quadratic curve from its root to its tip with a tapering width: nine vertices near,
// five far. Its vertices come from the instance and the vertex number alone. ONE VERTEX SHADER for
// both passes, because the opaque pass compares depth for equality with what the prepass wrote; and
// regenerate.py decorates its position Invariant, so that two pipelines compute it alike.
//
// The frame lights it (`cyShadeForward`): the sun's shadows, the GI, ambient occlusion and fog are
// the ground's own. Added here is the sunlight that comes through a blade.

// First, so set 0 is laid out globals, textures, sampler.
import cy.globals;
import cy.frame;
import cy.light;
import cy.material;
import cy.packing;
import grass_common;
import grass_wind;

struct GrassDrawSet
{
    StructuredBuffer<GrassFrame> frame;
    StructuredBuffer<GrassBladeData> blades;
};

[[vk::binding(0, 3)]]
ParameterBlock<GrassDrawSet> grassDraw;

/// Vertex numbers from here up are a far blade's; `kGrassFarVertex` in grass_renderer.cpp.
static const uint kFarVertex = 16;
static const float kNearSegments = 4.0;
static const float kFarSegments = 2.0;

struct GrassVertex
{
    float4 position : SV_Position;
    float3 relativePosition : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float3 groundNormal : TEXCOORD2;
    /// Along the blade, 0 at the root; its phase; how far into the distance it is, 0..1.
    float3 along : TEXCOORD3;
    /// The root on the ground texture.
    nointerpolation float2 groundUv : TEXCOORD4;
    float4 currentClip : TEXCOORD5;
    float4 previousClip : TEXCOORD6;
};

struct Blade
{
    float3 root;
    float height;
    float width;
    float2 facing;
    float lean;
    float phase;
    float flatten;
    float2 push;
    float2 slope;
};

Blade readBlade(GrassBladeData data)
{
    let heightWidth = unpackHalves(data.heightWidth);
    let yawLean = unpackHalves(data.yawLean);
    let phaseFlatten = unpackHalves(data.phaseFlatten);
    Blade blade;
    blade.root = data.root;
    blade.height = heightWidth.x;
    blade.width = grassDraw.frame[0].blade.x * heightWidth.y * (0.75 + 0.5 * phaseFlatten.x);
    blade.facing = float2(cos(yawLean.x), sin(yawLean.x));
    blade.lean = yawLean.y;
    blade.phase = phaseFlatten.x;
    blade.flatten = saturate(phaseFlatten.y);
    blade.push = unpackHalves(data.push);
    blade.slope = unpackHalves(data.slope);
    return blade;
}

struct BladePoint
{
    float3 centre;
    float3 tangent;
};

/// The point `t` along a blade's curve at a time, in the air of that time. A blade bends; it does not stretch.
BladePoint bladeCurve(Blade blade, float t, float time, float2 air)
{
    let anchor = blade.root.xz + grassDraw.frame[0].anchor.xy;
    let wind = cyGrassWind(anchor, blade.phase, time, air);
    // A trodden blade has no wind to catch.
    let bend = blade.facing * (0.10 + blade.lean * 2.2) + wind * (1.0 - blade.flatten) +
               blade.push * (1.6 / max(blade.height, 0.05));
    let reach = max(length(bend), 1.0e-4);
    let direction = bend / reach;
    // Never past the ground: a blade lies down at most.
    let angle = lerp(min(atan(reach), 1.35), 1.48, blade.flatten);
    let tip = float3(direction.x * sin(angle), cos(angle), direction.y * sin(angle)) *
              blade.height;
    let low = angle * 0.35;
    let middle = float3(direction.x * sin(low), cos(low), direction.y * sin(low)) *
                 (blade.height * 0.55);
    let inverse = 1.0 - t;
    BladePoint point;
    point.centre = blade.root + middle * (2.0 * inverse * t) + tip * (t * t);
    point.tangent = normalize(middle * (inverse - t) + tip * t);
    return point;
}

/// The blade's width direction, turned a little towards the camera when it is seen edge on, so a
/// meadow is not missing the blades that happen to point at the eye.
float3 bladeSide(Blade blade)
{
    let side = float3(-blade.facing.y, 0.0, blade.facing.x);
    let toEye = normalize(-blade.root.xz + float2(1.0e-4, 0.0));
    let across = float3(-toEye.y, 0.0, toEye.x);
    let shown = dot(side, across);
    return normalize(side + across * ((shown < 0.0 ? -1.0 : 1.0) * 0.45 * (1.0 - abs(shown))));
}

[shader("vertex")]
GrassVertex cyGrassVertex(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    let far = vertexId >= kFarVertex;
    let corner = far ? vertexId - kFarVertex : vertexId;
    let settings = grassDraw.frame[0];
    let data = grassDraw.blades[instanceId];
    if (data.heightWidth == 0u || grassIsNear(settings.falloff, data.root) == far)
    {
        // No blade, or the other draw's: every vertex at one point outside the view.
        GrassVertex nothing = (GrassVertex)0;
        nothing.position = float4(2.0, 2.0, 2.0, 1.0);
        return nothing;
    }
    let blade = readBlade(data);

    let segments = far ? kFarSegments : kNearSegments;
    let t = float(corner >> 1u) / segments;
    let distance = length(blade.root);
    // At least so many pixels wide at the root: thinner is noise the temporal filter cannot hold.
    let width = max(blade.width, distance * settings.blade.y * settings.blade.z);
    let hand = (corner & 1u) == 0u ? -0.5 : 0.5;
    let taper = 1.0 - t * t;
    let side = bladeSide(blade);

    let point = bladeCurve(blade, t, settings.anchor.z, settings.wind.xy);
    let relative = point.centre + side * (hand * width * taper);
    let before = bladeCurve(blade, t, settings.anchor.w, settings.wind.zw);
    let previous = float4(before.centre + side * (hand * width * taper), 1.0);

    GrassVertex output;
    output.position = transformToClip(relative);
    output.relativePosition = relative;
    // Rounded across its width: a flat blade would flash whole as it turned.
    output.normal = normalize(cross(side, point.tangent)) + side * (hand * 1.1);
    output.groundNormal = normalize(float3(-blade.slope.x, 1.0, -blade.slope.y));
    output.along = float3(t, blade.phase, saturate(distance / settings.falloff.x));
    output.groundUv = (blade.root.xz - settings.ground.xy) * settings.ground.z;
    output.currentClip = output.position;
    output.previousClip = float4(dot(cyFrameView.frame.previousRelativeToClipRow0, previous),
                                 dot(cyFrameView.frame.previousRelativeToClipRow1, previous),
                                 dot(cyFrameView.frame.previousRelativeToClipRow2, previous),
                                 dot(cyFrameView.frame.previousRelativeToClipRow3, previous));
    return output;
}

/// The blade's own normal on the side that is seen.
float3 facingNormal(GrassVertex input)
{
    let normal = normalize(input.normal);
    return dot(normal, input.relativePosition) > 0.0 ? -normal : normal;
}

/// What it is lit with: its own, bent to the ground's, and the further off the more, since a pixel
/// that holds many blades is lit as the ground they stand on.
float3 shadingNormal(GrassVertex input)
{
    return normalize(lerp(facingNormal(input), input.groundNormal, 0.6 + 0.35 * input.along.z));
}

[shader("fragment")]
CyDepthOutput cyGrassDepthFragment(GrassVertex input)
{
    CyDepthOutput output;
    output.normalRoughness = float4(encodeOctahedral(shadingNormal(input)), 1.0, 1.0);
    let currentNdc = input.currentClip.xy / input.currentClip.w -
                     cyFrameView.frame.temporalJitter.xy * 2.0 *
                         cyFrameView.frame.extentAndInverse.zw;
    let previousNdc = input.previousClip.xy / input.previousClip.w;
    output.velocity = float2((previousNdc.x - currentNdc.x) * 0.5,
                             (currentNdc.y - previousNdc.y) * 0.5);
    return output;
}

/// The sun's visibility through its shadow map: four taps, for the light through a blade alone.
float sunThroughVisibility(float3 relative)
{
    let control = cyFrameView.frame.shadowControl;
    if (control.w == 0u || control.x == kCyNoMaterialTexture)
    {
        return 1.0;
    }
    if ((cyFrameView.frame.sunCascadeControl.x & kCySunShadowTiled) != 0u)
    {
        return cySunThroughVisibility(relative, 0.75, 0.0);
    }
    let clip = transformToShadowClip(relative);
    let ndc = clip.xyz / clip.w;
    let uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (any(uv < float2(0.0)) || any(uv > float2(1.0)))
    {
        return 1.0;
    }
    let texel = 1.0 / float(max(control.z, 1u));
    var visible = 0.0;
    for (uint tap = 0u; tap < 4u; ++tap)
    {
        let offset = float2((tap & 1u) == 0u ? -0.75 : 0.75, (tap & 2u) == 0u ? -0.75 : 0.75);
        let stored = cyMaterialSampleTextureLevel(control.x, uv + offset * texel, 0.0).r;
        visible += ndc.z + 0.0005 >= stored ? 0.25 : 0.0;
    }
    return visible;
}

/// Sunlight that enters the far side of a blade and leaves the near one, yellower for it.
float3 sunThrough(GrassVertex input, float3 albedo)
{
    let transmission = grassDraw.frame[0].blade.w;
    let sun = cyFrameView.frame.shadowControl.y;
    if (transmission <= 0.0 || sun >= cyFrameView.frame.counts.x)
    {
        return float3(0.0);
    }
    let light = evaluateLight(cyFrameView.lights[sun], input.relativePosition);
    let behind = saturate(-dot(facingNormal(input), light.direction));
    let toEye = normalize(-input.relativePosition);
    let forward = pow(saturate(-dot(toEye, light.direction)), 4.0);
    let amount = behind * (0.6 + 1.2 * forward) * transmission * input.along.x;
    if (amount <= 0.0)
    {
        return float3(0.0);
    }
    let through = albedo * float3(1.15, 1.25, 0.45) * (1.0 / 3.14159265);
    return through * light.illuminance * amount * sunThroughVisibility(input.relativePosition);
}

/// The ground's colour at the root, rising to the tip's own; and nearer the ground's all along the
/// blade with distance, so the last blades go without the meadow changing colour.
float3 bladeAlbedo(GrassVertex input)
{
    let settings = grassDraw.frame[0];
    var ground = settings.tip.rgb * 0.7;
    if (settings.slots.x != kCyNoMaterialTexture)
    {
        ground = cyMaterialSampleTextureLevel(settings.slots.x, input.groundUv, 1.0).rgb;
    }
    // A few dry blades among the green.
    let dry = smoothstep(0.86, 0.98, input.along.y);
    let tone = 0.82 + 0.36 * frac(input.along.y * 7.31);
    let own = lerp(settings.tip.rgb, float3(0.42, 0.36, 0.16), dry) * tone;
    let height = input.along.x;
    let share = settings.tip.w * height * (1.0 - input.along.z * input.along.z);
    return lerp(ground, own, share);
}

[shader("fragment")]
float4 cyGrassForwardFragment(GrassVertex input) : SV_Target
{
    // The blades about it shade a root. They cast nothing into the sun's map, so this is where a
    // meadow's own depth comes from; it goes with distance, where a pixel holds whole blades.
    let depth = lerp(lerp(0.55, 1.0, input.along.x), 1.0, 0.7 * input.along.z);

    var surface = defaultSurface();
    surface.albedo = bladeAlbedo(input) * depth;
    surface.roughness = 0.62;

    CyForwardVertex lit;
    lit.position = input.position;
    lit.relativePosition = input.relativePosition;
    lit.normal = shadingNormal(input);
    lit.uv = float2(0.0);
    lit.drawIndex = grassDraw.frame[0].slots.y;
    lit.lightmapUv = float2(0.0);
    surface.emission = sunThrough(input, surface.albedo);
    return cyShadeForward(surface, lit);
}
