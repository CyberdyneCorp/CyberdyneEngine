// SPDX-License-Identifier: MIT
// What stands nearest the light in each block of a shadow atlas: one texel for sixteen by sixteen.
// `pipeline::ShadowBlocks` draws it, and `softMapVisibility` in cy/frame.slang asks it whether, and
// how far away, anything is in the way. A filter that asks the atlas itself reads four times as much
// where there is nothing, and misses what is thinner than its steps.

module shadow_blocks;

struct ShadowBlocksSet
{
    Texture2D<float4> atlas;
    SamplerState nearest;
};

[[vk::binding(0, 0)]] ParameterBlock<ShadowBlocksSet> blocksSet;

static const int kCyShadowBlock = 16;

/// Reversed Z: the nearest is the largest. Four texels a sample, taken between them.
[shader("fragment")]
public float shadowBlocks(float4 position : SV_Position) : SV_Target
{
    float2 size;
    blocksSet.atlas.GetDimensions(size.x, size.y);
    let first = (floor(position.xy) * float(kCyShadowBlock)) + 1.0;
    float nearest = 0.0;
    [unroll] for (int y = 0; y < kCyShadowBlock; y += 2)
    {
        [unroll] for (int x = 0; x < kCyShadowBlock; x += 2)
        {
            let place = (first + float2(float(x), float(y))) / size;
            let four = blocksSet.atlas.GatherRed(blocksSet.nearest, place);
            nearest = max(nearest, max(max(four.x, four.y), max(four.z, four.w)));
        }
    }
    return nearest;
}
