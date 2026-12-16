// SPDX-License-Identifier: MIT
// Integration of the fraction of a camera ray immersed in a homogeneous water body.
module underwater;

// Integral of a softened waterline occupancy. The 8 cm wide transition avoids a hard switch in
// pixels grazing the finite camera near plane; outside it this is exact planar clipping.
float waterLengthPrimitive(float signedDepth)
{
    if (signedDepth <= -0.04) return 0.0;
    if (signedDepth >= 0.04) return signedDepth;
    let inside = signedDepth + 0.04;
    return inside * inside / 0.16;
}

public float cySubmergedLength(float3 eye, float3 point, float waterHeight)
{
    let eyeDepth = waterHeight - eye.y;
    let pointDepth = waterHeight - point.y;
    let dy = pointDepth - eyeDepth;
    let portion = abs(dy) < 1e-5
                       ? saturate((eyeDepth + 0.04) / 0.08)
                       : saturate((waterLengthPrimitive(pointDepth) -
                                   waterLengthPrimitive(eyeDepth)) / dy);
    return length(point - eye) * portion;
}

/// Beer–Lambert attenuation and integrated homogeneous in-scattering in scene-linear radiance.
public float3 cyThroughWater(float3 source, float3 extinction, float3 background, float metres)
{
    let tr = exp(-max(extinction, 0.0) * max(metres, 0.0));
    return background * tr + (1.0 - tr) * source;
}
