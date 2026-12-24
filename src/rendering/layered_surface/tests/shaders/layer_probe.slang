// SPDX-License-Identifier: MIT
// The layered surface on a device, reading its textures out of a storage buffer.
//
// A STORAGE BUFFER AND NOT A TEXTURE UNIT, so that the comparison with the processor is of
// `cy/layered_surface.slang`'s arithmetic. A texture unit filters in fixed point, to a precision the
// device chooses, and a tolerance wide enough for that would hide a wrong weight. The filter below
// is `ImageLayerTextures`, line for line.
//
// Compiled offline and checked in, for the reason tests/render/shaders/field_probe.slang gives.
// From this directory, with the dev build's slangc and tests/render/shaders/embed_spirv.py:
//
//   slangc layer_probe.slang -I ../../../shaders -target spirv -profile spirv_1_5 \
//          -entry evaluateLayers -stage compute -fvk-use-entrypoint-name -o layer_probe.spv
//   python3 ../../../../../tests/render/shaders/embed_spirv.py \
//          --source ../../../src/rendering/layered_surface/tests/shaders/layer_probe.slang \
//          layer_probe_spirv.h kLayerProbeSpirv=layer_probe.spv
//   clang-format -i layer_probe_spirv.h

import cy.layered_surface;

struct LayerProbePush
{
    uint count;
    /// The water's height, for every receiver.
    float water;
    /// One where the receivers are on a mesh that meets the ground, zero where they are the ground.
    uint standing;
    uint pad2;
};

[[vk::push_constant]]
ConstantBuffer<LayerProbePush> push;

/// The layer table's words.
[[vk::binding(0, 0)]] StructuredBuffer<uint> probeTable;
/// Four words an image — width, height, mips, first texel — then every texel, RGBA8 in a word.
[[vk::binding(1, 0)]] StructuredBuffer<uint> probeImages;
/// Twelve floats a receiver: position, normal, and the position's two screen derivatives.
[[vk::binding(2, 0)]] StructuredBuffer<float> probeReceivers;
/// Ten floats an answer: albedo, roughness, occlusion, normal, height, and the ground's share.
[[vk::binding(3, 0)]] RWStructuredBuffer<float> probeAnswers;

struct BufferLayerSource : ICyLayerSource
{
    uint word(uint index)
    {
        return probeTable[index];
    }

    float4 texel(uint first, uint width, uint2 at)
    {
        let packed = probeImages[first + at.y * width + at.x];
        return float4(uint4(packed, packed >> 8, packed >> 16, packed >> 24) & 255u) / 255.0;
    }

    float4 mapTexel(uint slot, uint2 at)
    {
        return texel(probeImages[slot * 4u + 3u], probeImages[slot * 4u], at);
    }

    float4 bilinear(uint slot, uint level, float2 uv)
    {
        let size = uint2(probeImages[slot * 4u], probeImages[slot * 4u + 1u]);
        var first = probeImages[slot * 4u + 3u];
        for (uint above = 0u; above < level; ++above)
        {
            let skipped = max(size >> above, uint2(1u));
            first += skipped.x * skipped.y;
        }
        let extent = max(size >> level, uint2(1u));
        let at = (uv - floor(uv)) * float2(extent) - 0.5;
        let corner = floor(at);
        let near = uint2(int2(corner) + int2(extent)) % extent;
        let far = (near + 1u) % extent;
        let blend = at - corner;
        return lerp(lerp(texel(first, extent.x, near), texel(first, extent.x, uint2(far.x, near.y)),
                         blend.x),
                    lerp(texel(first, extent.x, uint2(near.x, far.y)), texel(first, extent.x, far),
                         blend.x),
                    blend.y);
    }

    float4 sampleGrad(uint slot, float2 uv, float2 ddx, float2 ddy)
    {
        let size = float2(probeImages[slot * 4u], probeImages[slot * 4u + 1u]);
        let last = probeImages[slot * 4u + 2u] - 1u;
        let footprint = max(length(ddx * size), length(ddy * size));
        let level = clamp(log2(max(footprint, 1.0e-8)), 0.0, float(last));
        let fine = uint(level);
        return lerp(bilinear(slot, fine, uv), bilinear(slot, min(fine + 1u, last), uv),
                    level - float(fine));
    }
};

float3 receiverVector(uint base)
{
    return float3(probeReceivers[base], probeReceivers[base + 1u], probeReceivers[base + 2u]);
}

[shader("compute")]
[numthreads(64, 1, 1)]
void evaluateLayers(uint3 thread : SV_DispatchThreadID)
{
    let index = thread.x;
    if (index >= push.count)
    {
        return;
    }
    CyLayerReceiver receiver;
    receiver.position = receiverVector(index * 12u);
    receiver.normal = receiverVector(index * 12u + 3u);
    receiver.positionDdx = receiverVector(index * 12u + 6u);
    receiver.positionDdy = receiverVector(index * 12u + 9u);
    receiver.water = push.water;
    BufferLayerSource source;
    CyLayeredSurface surface;
    float share = 0.0;
    if (push.standing != 0u)
    {
        CyLayeredSurface own;
        own.albedo = float3(0.9, 0.1, 0.5);
        own.roughness = 0.35;
        own.occlusion = 0.8;
        own.normal = receiver.normal;
        own.height = 0.0;
        surface = cyLayerMeet(source, receiver, own, share);
    }
    else
    {
        surface = cyLayeredSurface(source, receiver);
    }
    let base = index * 10u;
    probeAnswers[base] = surface.albedo.x;
    probeAnswers[base + 1u] = surface.albedo.y;
    probeAnswers[base + 2u] = surface.albedo.z;
    probeAnswers[base + 3u] = surface.roughness;
    probeAnswers[base + 4u] = surface.occlusion;
    probeAnswers[base + 5u] = surface.normal.x;
    probeAnswers[base + 6u] = surface.normal.y;
    probeAnswers[base + 7u] = surface.normal.z;
    probeAnswers[base + 8u] = surface.height;
    probeAnswers[base + 9u] = share;
}
