// SPDX-License-Identifier: MIT
// The volumetric fog around an inland water, for water_body.slang and water_under.slang, which declare
// `water.fog`. `opticalDetail.w` is one where there is fog.

struct BodyFog : ICyFogVolumeSource
{
    float4 texel(int2 coordinate) { return water.fog.Load(int3(coordinate, 0)); }
};

CyFogAtPoint fogTo(WaterParams params, float3 world)
{
    CyFogAtPoint clear;
    clear.transmittance = float3(1.0);
    clear.inScattering = float3(0.0);
    if (params.opticalDetail.w < 0.5)
        return clear;
    BodyFog fog;
    var air = cyFogAt(fog, world);
    air.inScattering = untonemap(air.inScattering);
    return air;
}

/// The fog in front of the sky along `ray`. There is fog only for what is in the picture, so a ray
/// that goes up and out of it, or back, has the fog of the nearest that does not.
CyFogAtPoint fogBeforeSky(WaterParams params, float3 ray)
{
    if (params.opticalDetail.w < 0.5)
        return fogTo(params, ray);
    let forward = water.fog.Load(int3(0, 0, 0)).xyz;
    let ahead = dot(ray, forward);
    return fogTo(params, (ray + forward * max(0.3 - ahead, 0.0)) * 9000.0);
}

/// The bed's own light: the picture has it through the air of the whole way to it, and there is
/// none under the surface.
float3 withoutAir(WaterParams params, float3 stored, float3 point)
{
    let air = fogTo(params, point);
    return max(stored - air.inScattering, float3(0.0)) / max(air.transmittance, float3(0.02));
}
