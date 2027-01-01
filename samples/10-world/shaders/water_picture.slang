// SPDX-License-Identifier: MIT
// Where a ray is in the picture that is kept from before the waters, and how far behind what that
// shows. For water_body.slang and water_under.slang.

float3 projected(WaterParams params, float3 world, out float w)
{
    let p = float4(world, 1.0);
    w = dot(push.row3, p);
    let ndc = float3(dot(push.row0, p), dot(push.row1, p), dot(push.row2, p)) / w;
    return float3((ndc.xy * float2(0.5, -0.5) + 0.5) * params.viewport.xy, ndc.z);
}

/// How far behind the picture's surface a point of the ray is, metres; negative before it.
float behind(WaterParams params, float3 point, out bool sky)
{
    let pixel = clampPixel(params, int2(point.xy));
    let depth = water.refractionDepth.Load(int3(pixel, 0));
    sky = depth <= 0.0;
    let ndc = float3((float2(pixel) + 0.5) / params.viewport.xy * float2(2.0, -2.0) +
                         float2(-1.0, 1.0),
                     0.0);
    let held = 1.0 / dot(params.inverse3, float4(ndc.xy, max(depth, 1e-7), 1.0));
    let ray = 1.0 / dot(params.inverse3, float4(ndc.xy, max(point.z, 1e-7), 1.0));
    return sky ? -1.0 : ray - held;
}
