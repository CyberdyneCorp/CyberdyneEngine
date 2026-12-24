// SPDX-License-Identifier: MIT
// `cy/foliage_wind.slang` over a buffer of cases, for test_foliage_wind_device.cpp. Regenerate
// wind_probe_spirv.h through tools/shaders/embedded_headers.toml's group for it.

import cy.foliage_wind;

struct WindProbePush
{
    uint count;
    uint pad0;
    uint pad1;
    uint pad2;
};

[[vk::push_constant]]
ConstantBuffer<WindProbePush> push;

/// Twelve floats a case: wind, phase; seconds, amplitude, stiffness, terms; height, radial, the
/// vertex's phase, the plant's.
[[vk::binding(0, 0)]] StructuredBuffer<float4> probeCases;
/// The displacement, and a one that says the case was written.
[[vk::binding(1, 0)]] RWStructuredBuffer<float4> probeAnswers;

[shader("compute")]
[numthreads(64, 1, 1)]
void evaluateWind(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count)
    {
        return;
    }
    let air = probeCases[id.x * 3u];
    let plant = probeCases[id.x * 3u + 1u];
    let place = probeCases[id.x * 3u + 2u];
    CyWindState state;
    state.wind = air.xyz;
    state.phase = air.w;
    state.seconds = plant.x;
    CyWindResponse response;
    response.amplitude = plant.y;
    response.stiffness = plant.z;
    response.terms = uint(plant.w);
    CyWindVertex at;
    at.height = place.x;
    at.radial = place.y;
    at.phase = place.z;
    at.instancePhase = place.w;
    probeAnswers[id.x] = float4(cyWindDisplacement(state, response, at), 1.0);
}
