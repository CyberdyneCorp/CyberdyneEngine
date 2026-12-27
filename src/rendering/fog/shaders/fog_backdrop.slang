// SPDX-License-Identifier: MIT
// The fog in front of everything no surface covers: the sky, the clouds, or the cleared picture.
//
// The forward fragment sees each surface through the fog by its own distance. A pixel no surface
// covers has none, so it is seen through the whole volume: the transmittance and in-scattering at
// the volume's far plane, along its ray. One triangle at the reversed-Z far depth, tested EQUAL, so
// it falls on exactly those pixels, and blended as `in-scattering + picture * transmittance`.
//
// The camera is the volume's own header, so there is nothing to pass. A volume that is off, or
// empty, blends zero over the picture times one.
//
// Compiled by regenerate.py, beside fog_march.slang.

import cy.volumetric_fog;

struct FogBackdropSet
{
    /// `fog::FogPass`'s texture.
    Texture2D<float4> volume;
};

[[vk::binding(0, 0)]] ParameterBlock<FogBackdropSet> fogBackdrop;

struct FogBackdropVolume : ICyFogVolumeSource
{
    float4 texel(int2 coordinate) { return fogBackdrop.volume.Load(int3(coordinate, 0)); }
};

struct FogBackdropVertex
{
    float4 clip : SV_Position;
    float2 corner : TEXCOORD0;
};

[shader("vertex")]
FogBackdropVertex cyFogBackdropVertex(uint vertex : SV_VertexID)
{
    const float2 corner = vertex == 0u ? float2(-1.0, -1.0)
                                       : (vertex == 1u ? float2(3.0, -1.0) : float2(-1.0, 3.0));
    FogBackdropVertex output;
    output.clip = float4(corner, 0.0, 1.0);
    output.corner = corner;
    return output;
}

[shader("fragment")]
float4 cyFogBackdropFragment(FogBackdropVertex input) : SV_Target
{
    FogBackdropVolume volume;
    const float4 right = volume.texel(int2(1, 0));
    const float4 up = volume.texel(int2(2, 0));
    const float3 ray = volume.texel(int2(0, 0)).xyz + (right.xyz * (input.corner.x * right.w)) +
                       (up.xyz * (input.corner.y * up.w));
    const float3 far = volume.texel(int2(5, 0)).xyz + (ray * volume.texel(int2(4, 0)).y);
    const CyFogAtPoint fog = cyFogAt(volume, far);
    // The medium is grey: the march stores one transmittance in all three channels.
    return float4(fog.inScattering, fog.transmittance.x);
}
