// SPDX-License-Identifier: MIT
// `cy/spot_shadow_bias.slang` over a buffer of cases, for test_spot_shadow_bias_device.cpp.
// Regenerate spot_bias_probe_spirv.h through tools/shaders/embedded_headers.toml's group for it.

import cy.spot_shadow_bias;

struct SpotBiasPush
{
    uint count;
    uint pad0;
    uint pad1;
    uint pad2;
};

[[vk::push_constant]]
ConstantBuffer<SpotBiasPush> push;

/// Three a case: the plane and the reach, the normal, the light's direction.
[[vk::binding(0, 0)]] StructuredBuffer<float4> probeCases;
/// The offset, and a one that says the case was written.
[[vk::binding(1, 0)]] RWStructuredBuffer<float4> probeAnswers;

[shader("compute")]
[numthreads(64, 1, 1)]
void spotShadowOffsets(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count)
    {
        return;
    }
    let plane = probeCases[id.x * 3u];
    probeAnswers[id.x] = float4(cySpotShadowOffset(plane.xyz, probeCases[id.x * 3u + 1u].xyz,
                                                   probeCases[id.x * 3u + 2u].xyz, plane.w),
                                1.0);
}
