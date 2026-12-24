// SPDX-License-Identifier: MIT
// A ground shaded from its layers, in the forward frame.
//
// `cy/layered_surface.slang` evaluates the surface; `cyShadeForward` lights it, so shadows, the GI,
// ambient occlusion and decals are the frame's own. This file is only where the two meet: the layer
// source over the frame's texture table, and the ground's corner relative to the eye.
//
// src/layered_ground.cpp binds it. regenerate.py, beside this file, compiles it.

// First, so set 0 is laid out globals, textures, sampler: in the other order Slang reports the
// globals block and the unbounded texture array as overlapping.
import cy.globals;
import cy.frame;
import cy.layered_surface;
import cy.material;

/// Set 3, `LayeredGround`'s: the layer table's words, and this frame's place.
struct LayeredGroundSet
{
    StructuredBuffer<uint> table;
    /// xyz: the eye, in metres from the ground's corner; w: the water's height above it. One a frame slot, because the frame before
    /// may still be reading its own.
    StructuredBuffer<float4> place;
};

[[vk::binding(0, 3)]]
ParameterBlock<LayeredGroundSet> layeredGround;

struct FrameLayerSource : ICyLayerSource
{
    uint word(uint index)
    {
        return layeredGround.table[index];
    }

    float4 mapTexel(uint slot, uint2 texel)
    {
        return cyMaterialLoadTexture(slot, texel);
    }

    float4 sampleGrad(uint slot, float2 uv, float2 ddx, float2 ddy)
    {
        return cyMaterialSampleTextureGrad(slot, uv, ddx, ddy);
    }
};

[shader("fragment")]
float4 cyLayeredGroundFragment(CyForwardVertex input) : SV_Target
{
    CyLayerReceiver receiver;
    receiver.position = input.relativePosition + layeredGround.place[0].xyz;
    receiver.normal = normalize(input.normal);
    receiver.water = layeredGround.place[0].w;
    // Of the camera-relative position, which is small and so keeps its precision.
    receiver.positionDdx = ddx(input.relativePosition);
    receiver.positionDdy = ddy(input.relativePosition);
    FrameLayerSource source;
    let layered = cyLayeredSurface(source, receiver);

    var surface = defaultSurface();
    surface.albedo = layered.albedo;
    surface.roughness = layered.roughness;
    surface.occlusion = layered.occlusion;
    var lit = input;
    lit.normal = layered.normal;
    return cyShadeForward(surface, lit);
}
