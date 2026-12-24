// SPDX-License-Identifier: MIT
// What the grass expansion writes and the blade shaders read, and the statements of
// src/foliage/src/grass.cpp both need. `cy/foliage/grass_renderer.h` mirrors every struct here.
//
// Positions are camera-relative metres, as everything the frame draws is.
module grass_common;

public struct GrassFrame
{
    /// Six planes as (n, d), a point inside satisfying dot(n, p) + d >= 0.
    public float4 planes[6];
    /// Planes in use, unused, interaction primitives, trail cells a side.
    public uint4 counts;
    /// Distance, full-density distance, least density, and where near blades become far ones.
    public float4 falloff;
    /// The trail grid's corner on the plane, its cell's edge in metres.
    public float4 trail;
    /// The eye on the plane, wrapped, for whatever is anchored to the world; time and last frame's.
    public float4 anchor;
    /// The wind's velocity on the plane, metres a second, and last frame's.
    public float4 wind;
    /// Blade width in metres, a pixel's size at one metre, least width in pixels, transmission.
    public float4 blade;
    /// The ground texture's corner on the plane and one over its square's edge.
    public float4 ground;
    /// The ground texture's slot, and the draw whose record says how the blades are lit.
    public uint4 slots;
    /// Linear albedo a blade's tip tends to, and how far it does.
    public float4 tip;
};

public struct GrassPatchData
{
    /// The patch's low corner and its edge.
    public float4 originEdge;
    /// The ground's slope in x and in z, the blades' height and its variance, in metres.
    public float4 shape;
    /// `grass_draw_key`, low word first.
    public uint2 key;
    public float yaw;
    public float spread;
    /// The count a blade's rank is measured over.
    public uint ranked;
    // Three words, not a uint3: that would align to sixteen bytes and move the next patch.
    public uint reserved0;
    public uint reserved1;
    public uint reserved2;
};

/// A run of up to `kGrassGroup` blades of one patch: one workgroup.
public struct GrassChunk
{
    public uint patch;
    public uint first;
    public uint count;
    /// Where the run's first blade goes in the blade buffer.
    public uint place;
};

public static const uint kGrassGroup = 64;

public struct GrassPrimitive
{
    /// Centre on the plane, radius, strength.
    public float4 place;
    /// Extent on the plane.
    public float2 extent;
    /// `InteractionShape` and `InteractionEffect`.
    public uint shape;
    public uint effect;
};

/// One expanded blade, 32 bytes. Halves are two to a word, the first in the low bits. A zero
/// `heightWidth` is no blade: one the falloff or the view dropped.
public struct GrassBladeData
{
    public float3 root;
    /// Height in metres; width multiplier.
    public uint heightWidth;
    public uint yawLean;
    public uint phaseFlatten;
    /// The interaction field's push, metres on the plane.
    public uint push;
    /// The ground's slope in x and in z.
    public uint slope;
};

/// Whether a blade is drawn with the near blade's vertices.
public bool grassIsNear(float4 falloff, float3 root)
{
    return length(root.xz) < falloff.w;
}

public uint packHalves(float2 value)
{
    return packHalf2x16(value);
}

public float2 unpackHalves(uint packed)
{
    return unpackHalf2x16ToFloat(packed);
}

static const float kGrassEdgeShare = 0.2;
static const float kGrassFadeShare = 0.25;
static const float kGrassMaxWidening = 3.0;

/// `cy::foliage::grass_density_at`.
public float grassDensityAt(float4 falloff, float distance)
{
    if (falloff.y <= 0.0)
    {
        return 1.0;
    }
    let ratio = distance > falloff.y ? falloff.y / distance : 1.0;
    let share = max(ratio * sqrt(ratio), falloff.z);
    return share * saturate((falloff.x - distance) / (falloff.x * kGrassEdgeShare));
}

/// `cy::foliage::grass_presence`: height scale, then width scale.
public float2 grassPresence(float4 falloff, float rank, float distance)
{
    let share = grassDensityAt(falloff, distance);
    if (share >= 1.0)
    {
        return float2(1.0);
    }
    if (share <= 0.0)
    {
        return float2(0.0, kGrassMaxWidening);
    }
    let fade = share * kGrassFadeShare;
    return float2(saturate((share + fade - rank) / fade),
                  min(1.0 / sqrt(share), kGrassMaxWidening));
}

static const float kGrassEyeShare = 0.6;
static const float kGrassLeastHeight = 0.02;
static const float kGrassEyeNear = 0.75;
static const float kGrassEyeFar = 3.5;

/// `cy::foliage::grass_height_by_eye`.
public float grassHeightByEye(float height, float eyeAbove, float distance)
{
    let lowered = min(height, max(eyeAbove * kGrassEyeShare, kGrassLeastHeight));
    let clear = saturate((distance - kGrassEyeNear) / (kGrassEyeFar - kGrassEyeNear));
    return lowered + (height - lowered) * clear;
}
