// SPDX-License-Identifier: MIT
// A picture of one number, a specialization constant, for test_vulkan_frame.cpp. Regenerate
// two_programs_spirv.h through tools/shaders/embedded_headers.toml's group for it.

[[vk::constant_id(3)]] const uint kShown = 7u;

[shader("vertex")]
float4 twoProgramsVertex(uint vertex : SV_VertexID) : SV_Position
{
    return float4(float2((vertex << 1u) & 2u, vertex & 2u) * 2.0 - 1.0, 0.5, 1.0);
}

[shader("fragment")]
uint twoProgramsFragment() : SV_Target
{
    return kShown;
}
