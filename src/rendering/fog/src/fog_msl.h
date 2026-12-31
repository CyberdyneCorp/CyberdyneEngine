#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the volumetric fog march. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// volumetric_fog.metal, 36202 bytes.
inline constexpr char kVolumetricFogMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;
struct Light_0
{
    packed_float3 positionRelativeToCamera_0;
    float range_0;
    packed_float3 direction_0;
    float intensity_0;
    packed_float3 color_0;
    uint kind_0;
    float2 spotScaleBias_0;
    uint shapeWord_0;
    uint layerMask_0;
};

struct CyFogSet_default_0
{
    texture2d<float, access::sample> shadowMap_0;
    float4 device* words_0;
    texture2d<float, access::read_write> output_0;
    texture2d<float, access::sample> lampShadows_0;
    Light_0 device* lights_0;
    uint2 device* clusterHeaders_0;
    uint device* clusterIndices_0;
};

struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};

float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}

float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}

struct FogColumn_0
{
    float2 ndc_0;
    float3 direction_1;
    float forwardCosine_0;
    float cosToSun_0;
};

FogColumn_0 fogColumn_0(float2 cell_0, float4 forward_0, float4 right_0, float4 up_0, float4 shape_0, KernelContext_0 thread* kernelContext_2)
{
    float ndcX_0 = cell_0.x / float(uint(shape_0.x)) * 2.0 - 1.0;
    float ndcY_0 = cell_0.y / float(uint(shape_0.y)) * 2.0 - 1.0;
    thread FogColumn_0 column_0;
    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);
    float3 _S1 = forward_0.xyz;
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );
    (&column_0)->direction_1 = _S2;
    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}

float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S4 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S4) / _S4, max(shape_1.w, 1.0)));
}

float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S5 = q_0.xyz;
    float3 t_0 = cross(_S5, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S5, t_0);
}

float fogInsideDistance_0(float shape_2, float3 size_0, float3 local_0)
{
    float _S6 = local_0.x;
    float _S7 = local_0.z;
    float radial_0 = sqrt(_S6 * _S6 + _S7 * _S7);
    if(shape_2 < 0.5)
    {
        return min(size_0.x - abs(_S6), min(size_0.y - abs(local_0.y), size_0.z - abs(_S7)));
    }
    if(shape_2 < 1.5)
    {
        return size_0.x - length(local_0);
    }
    if(shape_2 < 2.5)
    {
        return min(size_0.x - radial_0, size_0.y - abs(local_0.y));
    }
    float _S8 = max(size_0.y, 9.99999997475242708e-07);
    float _S9 = local_0.y;
    return min(min(_S9, _S8 - _S9), size_0.x * (1.0 - _S9 / _S8) - radial_0);
}

uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S10 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;
    thread uint3 v_1 = _S10;
    v_1.x = v_1.x + _S10.y * _S10.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S11 = v_1 ^ (v_1 >> (uint3(16U) ));
    v_1 = _S11;
    v_1.x = v_1.x + _S11.y * _S11.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}

float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S12 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S13 = uint3(int3(cell_1));
    uint corner_0 = 0U;
    float sum_0 = 0.0;
    for(;;)
    {
        if(corner_0 < 8U)
        {
        }
        else
        {
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S12, _S12, step_0 != (uint3(0U) ));
        float sum_1 = sum_0 + float((hashPcg3d_0((_S13 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;
        corner_0 = corner_0 + 1U;
        sum_0 = sum_1;
    }
    return sum_0;
}

float fogNoiseFactor_0(float strength_0, float4 noise_0, float3 world_0)
{
    if(strength_0 <= 0.0)
    {
        return 1.0;
    }
    float3 moved_0 = (world_0 - noise_0.xyz) / float3(noise_0.w) ;
    float3 _S14 = float3(moved_0.x, moved_0.y * 2.0, moved_0.z);
    uint octave_0 = 0U;
    float mixed_0 = 0.0;
    for(;;)
    {
        if(octave_0 < 2U)
        {
        }
        else
        {
            break;
        }
        uint _S15 = octave_0 + 1U;
        float mixed_1 = mixed_0 + fogValueNoise_0(_S14 * float3(float(_S15)) ) * (float(2U - octave_0) / 3.0);
        octave_0 = _S15;
        mixed_0 = mixed_1;
    }
    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}

float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}

struct FogMediumSample_0
{
    float extinction_0;
    float3 scattering_0;
    float3 sunScattering_0;
    float3 emission_0;
    float scattered_0;
    float scatteredAnisotropy_0;
};

void fogAddMedium_0(FogMediumSample_0 thread* sample_0, float extinction_1, float3 albedo_0, float g_1, float3 emission_1, float cosToSun_1)
{
    sample_0->emission_0 = sample_0->emission_0 + emission_1;
    if(extinction_1 <= 0.0)
    {
        return;
    }
    float3 scattering_1 = albedo_0 * float3(extinction_1) ;
    sample_0->extinction_0 = sample_0->extinction_0 + extinction_1;
    sample_0->scattering_0 = sample_0->scattering_0 + scattering_1;
    sample_0->sunScattering_0 = sample_0->sunScattering_0 + scattering_1 * float3(fogPhase_0(g_1, cosToSun_1)) ;
    float scattered_1 = (scattering_1.x + scattering_1.y + scattering_1.z) / 3.0;
    sample_0->scattered_0 = sample_0->scattered_0 + scattered_1;
    sample_0->scatteredAnisotropy_0 = sample_0->scatteredAnisotropy_0 + scattered_1 * g_1;
    return;
}

FogMediumSample_0 fogSampleMedium_0(float3 world_1, float cosToSun_2, KernelContext_0 thread* kernelContext_3)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_0 = 0.0;
    float3 _S16 = float3(0.0) ;
    (&sample_1)->scattering_0 = _S16;
    (&sample_1)->sunScattering_0 = _S16;
    (&sample_1)->emission_0 = _S16;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;
    float4 _S17 = fogWord_0(15U, kernelContext_3);
    float4 _S18 = fogWord_0(6U, kernelContext_3);
    uint _S19 = min(uint(_S18.w), 16U);
    float _S20 = _S17.x;
    uint entry_0;
    if(_S20 > 0.0)
    {
        entry_0 = 0U;
    }
    else
    {
        entry_0 = 1U;
    }
    for(;;)
    {
        if(entry_0 <= _S19)
        {
        }
        else
        {
            break;
        }
        thread float4 emission_2 = float4(0.0) ;
        float strength_1;
        float density_0;
        float4 noise_1;
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S21 = max(world_1.y - _S17.y, 0.0);
            float4 _S22 = fogWord_0(16U, kernelContext_3);
            float _S23 = exp(- _S21 / max(_S17.z, 0.00100000004749745));
            float4 _S24 = float4(_S22.xyz, _S20);
            emission_2.w = _S17.w;
            float _S25 = _S22.w;
            float4 _S26 = fogWord_0(17U, kernelContext_3);
            strength_1 = _S25;
            noise_1 = _S26;
            medium_0 = _S24;
            density_0 = _S23;
        }
        else
        {
            uint base_0 = 18U + (entry_0 - 1U) * 7U;
            float4 _S27 = fogWord_0(base_0, kernelContext_3);
            float4 _S28 = fogWord_0(base_0 + 1U, kernelContext_3);
            float4 _S29 = fogWord_0(base_0 + 4U, kernelContext_3);
            float inside_0 = fogInsideDistance_0(_S27.w, _S28.xyz, fogRotate_0(_S29, world_1 - _S27.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;
                continue;
            }
            float _S30 = _S28.w;
            if(_S30 <= 0.0)
            {
                strength_1 = 1.0;
            }
            else
            {
                strength_1 = saturate(inside_0 / _S30);
            }
            float4 _S31 = fogWord_0(base_0 + 2U, kernelContext_3);
            float4 _S32 = fogWord_0(base_0 + 3U, kernelContext_3);
            emission_2 = _S32;
            float4 _S33 = fogWord_0(base_0 + 5U, kernelContext_3);
            float4 _S34 = fogWord_0(base_0 + 6U, kernelContext_3);
            float _S35 = strength_1;
            strength_1 = _S34.x;
            noise_1 = _S33;
            medium_0 = _S31;
            density_0 = _S35;
        }
        float density_1;
        if(strength_1 > 0.0)
        {
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);
        }
        else
        {
            density_1 = density_0;
        }
        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);
        entry_0 = entry_0 + 1U;
    }
    return sample_1;
}

)cy_msl"
    R"cy_msl(float fogLit_0(float reference_0, int2 corner_1, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_4)
{
    int _S36 = extent_0 - int(1);
    int3 _S37 = int3(corner_1 + clamp(texel_0, int2(int(0), int(0)), int2(_S36, _S36)), int(0));
    float _S38;
    if(reference_0 >= ((kernelContext_4->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S37)).xy), uint(((_S37)).z)).x))
    {
        _S38 = 1.0;
    }
    else
    {
        _S38 = 0.0;
    }
    return _S38;
}

float fogMapVisibility_0(uint index_2, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_5)
{
    float4 _S39 = fogWord_1(245U, kernelContext_5);
    float2 _S40 = _S39.xy;
    float4 _S41 = fogWord_1(14U, kernelContext_5);
    float size_1 = _S41.y;
    float4 _S42 = fogWord_1(14U, kernelContext_5);
    float bias_0 = _S42.x;
    float2 uv_0 = place_0.xy;
    float2 uv_1;
    float2 corner_2;
    float size_2;
    float bias_1;
    if(index_2 < count_0)
    {
        uint _S43 = 2U * index_2;
        float4 _S44 = fogWord_1(246U + _S43, kernelContext_5);
        float4 _S45 = fogWord_1(244U, kernelContext_5);
        float side_0 = _S45.w;
        float _S46 = _S44.x;
        float bias_2 = bias_0 * (size_1 / (side_0 * _S46));
        float4 _S47 = fogWord_1(247U + _S43, kernelContext_5);
        float2 _S48 = _S47.xy;
        uv_1 = uv_0 * float2(_S46)  + _S44.yz;
        size_2 = side_0;
        corner_2 = _S48;
        bias_1 = bias_2;
    }
    else
    {
        uv_1 = uv_0;
        size_2 = size_1;
        corner_2 = _S40;
        bias_1 = bias_0;
    }
    float _S49 = uv_1.x;
    bool _S50;
    if(_S49 < 0.0)
    {
        _S50 = true;
    }
    else
    {
        _S50 = _S49 > 1.0;
    }
    if(_S50)
    {
        _S50 = true;
    }
    else
    {
        _S50 = (uv_1.y) < 0.0;
    }
    if(_S50)
    {
        _S50 = true;
    }
    else
    {
        _S50 = (uv_1.y) > 1.0;
    }
    if(_S50)
    {
        return 1.0;
    }
    float reference_1 = place_0.z + bias_1;
    int extent_1 = int(size_2);
    int2 _S51 = int2(corner_2);
    float2 t_2 = uv_1 * float2(size_2)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S52 = int2(f_0);
    float2 a_0 = t_2 - f_0;
    float _S53 = fogLit_0(reference_1, _S51, _S52, extent_1, kernelContext_5);
    float _S54 = fogLit_0(reference_1, _S51, _S52 + int2(int(1), int(0)), extent_1, kernelContext_5);
    float _S55 = a_0.x;
    float top_0 = mix(_S53, _S54, _S55);
    float _S56 = fogLit_0(reference_1, _S51, _S52 + int2(int(0), int(1)), extent_1, kernelContext_5);
    float _S57 = fogLit_0(reference_1, _S51, _S52 + int2(int(1), int(1)), extent_1, kernelContext_5);
    return mix(top_0, mix(_S56, _S57, _S55), a_0.y);
}

float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_6)
{
    bool _S58;
    float4 _S59 = fogWord_1(7U, kernelContext_6);
    if((_S59.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);
    float4 _S60 = fogWord_1(10U, kernelContext_6);
    float _S61 = dot(_S60, p_0);
    float4 _S62 = fogWord_1(11U, kernelContext_6);
    float _S63 = dot(_S62, p_0);
    float4 _S64 = fogWord_1(12U, kernelContext_6);
    float _S65 = dot(_S64, p_0);
    float4 _S66 = fogWord_1(13U, kernelContext_6);
    float _S67 = dot(_S66, p_0);
    if(_S67 <= 0.0)
    {
        return 1.0;
    }
    float3 _S68 = float3(_S61, _S63, _S65) / float3(_S67) ;
    float4 _S69 = fogWord_1(244U, kernelContext_6);
    uint _S70 = min(uint(_S69.x), 4U);
    float away_0 = length(relative_0);
    uint index_3 = 0U;
    for(;;)
    {
        bool _S71 = index_3 < _S70;
        _S58 = _S71;
        bool _S72;
        if(_S71)
        {
            float4 _S73 = fogWord_1(246U + 2U * index_3, kernelContext_6);
            _S72 = away_0 >= (_S73.w);
        }
        else
        {
            _S72 = false;
        }
        if(_S72)
        {
        }
        else
        {
            break;
        }
        index_3 = index_3 + 1U;
    }
    float own_0;
    if(_S58)
    {
        float4 _S74 = fogWord_1(246U + 2U * index_3, kernelContext_6);
        float reach_0 = _S74.w;
        float _S75 = max(reach_0 * _S69.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_0 - (reach_0 - _S75)) / _S75);
        if((index_3 + 1U) == _S70)
        {
            own_0 = _S69.z;
        }
        else
        {
            own_0 = 1.0;
        }
        own_0 = own_1 * own_0;
    }
    else
    {
        own_0 = 1.0;
    }
    uint step_1 = 0U;
    float visible_0 = 0.0;
    for(;;)
    {
        if(step_1 < 2U)
        {
        }
        else
        {
            break;
        }
        float share_1;
        if(step_1 == 0U)
        {
            share_1 = own_0;
        }
        else
        {
            share_1 = 1.0 - own_0;
        }
        if(share_1 > 0.0)
        {
            float _S76 = fogMapVisibility_0(index_3 + step_1, _S70, _S68, kernelContext_6);
            visible_0 = visible_0 + share_1 * _S76;
        }
        step_1 = step_1 + 1U;
    }
    return visible_0;
}

float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_7)
{
    float4 _S77 = fogWord_1(256U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_7);
    return _S77.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_8)
{
    float4 _S78 = fogWord_1(254U, kernelContext_8);
    float4 _S79 = fogWord_1(255U, kernelContext_8);
    float3 _S80 = _S79.xyz;
    float3 coordinate_0 = clamp((world_2 - _S78.xyz) / float3(max(_S78.w, 9.99999997475242708e-07)) , float3(0.0) , _S80 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S81 = uint3(lowF_0);
    uint3 _S82 = uint3(1U) ;
    uint3 high_0 = min(_S81 + _S82, uint3(_S80) - _S82);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S83 = _S81.x;
    uint _S84 = _S81.y;
    uint _S85 = _S81.z;
    float3 _S86 = fogIndirectPoint_0(uint3(_S83, _S84, _S85), _S79, kernelContext_8);
    uint _S87 = high_0.x;
    float3 _S88 = fogIndirectPoint_0(uint3(_S87, _S84, _S85), _S79, kernelContext_8);
    uint _S89 = high_0.y;
    float3 _S90 = fogIndirectPoint_0(uint3(_S83, _S89, _S85), _S79, kernelContext_8);
    float3 _S91 = fogIndirectPoint_0(uint3(_S87, _S89, _S85), _S79, kernelContext_8);
    uint _S92 = high_0.z;
    float3 _S93 = fogIndirectPoint_0(uint3(_S83, _S84, _S92), _S79, kernelContext_8);
    float3 _S94 = fogIndirectPoint_0(uint3(_S87, _S84, _S92), _S79, kernelContext_8);
    float3 _S95 = fogIndirectPoint_0(uint3(_S83, _S89, _S92), _S79, kernelContext_8);
    float3 _S96 = fogIndirectPoint_0(uint3(_S87, _S89, _S92), _S79, kernelContext_8);
    float3 _S97 = float3(t_3.x) ;
    float3 x00_0 = _S86 + (_S88 - _S86) * _S97;
    float3 x01_0 = _S93 + (_S94 - _S93) * _S97;
    float3 _S98 = float3(t_3.y) ;
    float3 y0_0 = x00_0 + (_S90 + (_S91 - _S90) * _S97 - x00_0) * _S98;
    return y0_0 + (x01_0 + (_S95 + (_S96 - _S95) * _S97 - x01_0) * _S98 - y0_0) * float3(t_3.z) ;
}

struct FogFrameLight_0
{
    float3 eye_0;
    float3 worldOffset_0;
    float3 sunIlluminance_0;
    float3 ambient_0;
    bool indirect_0;
    bool lamps_0;
    float froxelHalfWidth_0;
};

FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_9)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S99 = point_0 + frame_0->worldOffset_0;
    FogMediumSample_0 _S100 = fogSampleMedium_0(_S99, column_1->cosToSun_0, kernelContext_9);
    float _S101 = fogShadowVisibility_0(point_0, kernelContext_9);
    float3 lit_0;
    if(frame_0->indirect_0)
    {
        float3 _S102 = fogIndirectAt_0(_S99, kernelContext_9);
        lit_0 = _S102;
    }
    else
    {
        lit_0 = frame_0->ambient_0;
    }
    *unlit_0 = _S100.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S101)  + _S100.scattering_0 * lit_0 + _S100.emission_0;
    return _S100;
}

struct ClusterGrid_0
{
    uint3 dimensions_0;
    uint maxLightsPerCluster_0;
    float nearPlane_0;
    float farPlane_0;
    float sliceScale_0;
    float sliceBias_0;
};

uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{
    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}

uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}

bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_1, KernelContext_0 thread* kernelContext_10)
{
    float4 _S103 = fogWord_0(130U, kernelContext_10);
    float4 _S104 = fogWord_0(131U, kernelContext_10);
    float4 _S105 = fogWord_0(132U, kernelContext_10);
    float4 _S106 = fogWord_0(133U, kernelContext_10);
    thread ClusterGrid_0 grid_2;
    uint3 _S107 = uint3(_S104.xyz);
    (&grid_2)->dimensions_0 = _S107;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S103.z);
    (&grid_2)->nearPlane_0 = _S105.x;
    (&grid_2)->farPlane_0 = _S105.y;
    (&grid_2)->sliceScale_0 = _S105.z;
    (&grid_2)->sliceBias_0 = _S105.w;
    *first_0 = 0U;
    *count_1 = 0U;
    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S104.xy), _S107.xy - uint2(1U) );
    thread ClusterGrid_0 _S108 = grid_2;
    uint _S109 = clusterSliceOf_0(&_S108, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S109);
    thread ClusterGrid_0 _S110 = grid_2;
    uint _S111 = clusterIndexOf_0(&_S110, coord_1);
    uint header_0 = _S111 * uint(_S103.w);
    if(header_0 >= uint(_S106.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_10->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S112 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));
    *count_1 = _S112;
    bool _S113;
    if(_S112 > 0U)
    {
        _S113 = (*first_0) < uint(_S106.y);
    }
    else
    {
        _S113 = false;
    }
    return _S113;
}

)cy_msl"
    R"cy_msl(float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{
    float2 _S114 = lamp_0->spotScaleBias_0;
    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S114.y);
    }
    return saturate(0.5 + (cosine_0 - (0.5 - _S114.y) / scale_0) / blur_0);
}

float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);
    float _S115 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S116 = max(length_0, 0.00009999999747379);
    float _S117 = _S115 * _S116;
    return atan2(_S117, _S115 * _S115 + (-0.5 * _S116 - along_1) * (0.5 * _S116 - along_1)) / _S117;
}

float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_11)
{
    int3 _S118 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));
    float _S119;
    if(reference_2 >= ((kernelContext_11->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S118)).xy), uint(((_S118)).z)).x))
    {
        _S119 = 1.0;
    }
    else
    {
        _S119 = 0.0;
    }
    return _S119;
}

float fogLampLit_1(float reference_3, float2 texel_2, float4 tile_2, KernelContext_0 thread* kernelContext_12)
{
    int3 _S120 = int3(int2(tile_2.xy + clamp(texel_2, float2(0.0) , float2((tile_2.z - 1.0)) )), int(0));
    float _S121;
    if(reference_3 >= ((kernelContext_12->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S120)).xy), uint(((_S120)).z)).x))
    {
        _S121 = 1.0;
    }
    else
    {
        _S121 = 0.0;
    }
    return _S121;
}

float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_13)
{
    float4 _S122 = fogWord_1(130U, kernelContext_13);
    if(slot_0 >= (min(uint(_S122.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;
    float4 _S123 = fogWord_1(base_1 + 4U, kernelContext_13);
    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S123.w / max(distance_0, 0.00009999999747379))) , 1.0);
    float4 _S124 = fogWord_1(base_1, kernelContext_13);
    float _S125 = dot(_S124, p_1);
    float4 _S126 = fogWord_1(base_1 + 1U, kernelContext_13);
    float _S127 = dot(_S126, p_1);
    float4 _S128 = fogWord_1(base_1 + 2U, kernelContext_13);
    float _S129 = dot(_S128, p_1);
    float4 _S130 = fogWord_1(base_1 + 3U, kernelContext_13);
    float _S131 = dot(_S130, p_1);
    if(_S131 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S125, _S127) / float2(_S131) ;
    float _S132 = uv_2.x;
    bool _S133;
    if(_S132 < 0.0)
    {
        _S133 = true;
    }
    else
    {
        _S133 = _S132 > 1.0;
    }
    if(_S133)
    {
        _S133 = true;
    }
    else
    {
        _S133 = (uv_2.y) < 0.0;
    }
    if(_S133)
    {
        _S133 = true;
    }
    else
    {
        _S133 = (uv_2.y) > 1.0;
    }
    if(_S133)
    {
        return 1.0;
    }
    float reference_4 = _S129 / _S131;
    float2 t_4 = uv_2 * float2(_S123.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;
    float _S134 = fogLampLit_1(reference_4, f_1, _S123, kernelContext_13);
    float _S135 = fogLampLit_1(reference_4, f_1 + float2(1.0, 0.0), _S123, kernelContext_13);
    float _S136 = a_1.x;
    float top_1 = mix(_S134, _S135, _S136);
    float _S137 = fogLampLit_1(reference_4, f_1 + float2(0.0, 1.0), _S123, kernelContext_13);
    float _S138 = fogLampLit_1(reference_4, f_1 + float2(1.0, 1.0), _S123, kernelContext_13);
    return mix(top_1, mix(_S137, _S138, _S136), a_1.y);
}

float4 fogPointFace_0(float3 from_0)
{
    float3 size_3 = abs(from_0);
    float _S139 = size_3.x;
    float _S140 = size_3.y;
    bool _S141;
    if(_S139 >= _S140)
    {
        _S141 = _S139 >= (size_3.z);
    }
    else
    {
        _S141 = false;
    }
    float4 _S142;
    if(_S141)
    {
        if((from_0.x) >= 0.0)
        {
            _S142 = float4(- from_0.z, from_0.y, _S139, 0.0);
        }
        else
        {
            _S142 = float4(from_0.z, from_0.y, _S139, 1.0);
        }
        return _S142;
    }
    float _S143 = size_3.z;
    if(_S140 >= _S143)
    {
        if((from_0.y) >= 0.0)
        {
            _S142 = float4(- from_0.x, from_0.z, _S140, 2.0);
        }
        else
        {
            _S142 = float4(from_0.x, from_0.z, _S140, 3.0);
        }
        return _S142;
    }
    if((from_0.z) >= 0.0)
    {
        _S142 = float4(from_0.x, from_0.y, _S143, 4.0);
    }
    else
    {
        _S142 = float4(- from_0.x, from_0.y, _S143, 5.0);
    }
    return _S142;
}

float fogPointVisibility_0(const Light_0 thread* lamp_1, float3 toLamp_1, float distance_1, KernelContext_0 thread* kernelContext_14)
{
    uint _S144 = lamp_1->shapeWord_0;
    float4 _S145 = fogWord_0(133U, kernelContext_14);
    if(_S144 >= (min(uint(_S145.z), 32U)))
    {
        return 1.0;
    }
    float4 _S146 = fogWord_0(174U + _S144, kernelContext_14);
    float4 face_0 = fogPointFace_0(- toLamp_1 * float3((1.0 - 0.05000000074505806 / max(distance_1, 0.00009999999747379))) );
    float _S147 = _S146.z;
    bool _S148;
    if(_S147 == 0.0)
    {
        _S148 = true;
    }
    else
    {
        _S148 = distance_1 <= 0.05000000074505806;
    }
    if(_S148)
    {
        _S148 = true;
    }
    else
    {
        _S148 = (face_0.z) <= 0.10000000149011612;
    }
    if(_S148)
    {
        return 1.0;
    }
    float _S149 = face_0.z;
    float reference_5 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612) * (lamp_1->range_0 / _S149 - 1.0);
    float2 place_1 = face_0.xy * float2((0.921875 / _S149)) ;
    float2 _S150 = float2(0.5) ;
    float2 _S151 = float2(_S147) ;
    float2 t_5 = (float2(place_1.x, - place_1.y) * _S150 + _S150) * _S151 - _S150;
    float2 f_2 = floor(t_5);
    float2 a_2 = t_5 - f_2;
    float index_4 = face_0.w;
    float row_0;
    if(index_4 >= 3.0)
    {
        row_0 = 1.0;
    }
    else
    {
        row_0 = 0.0;
    }
    float4 tile_3 = float4(_S146.xy + float2(index_4 - 3.0 * row_0, row_0) * _S151, _S147, 0.0);
    float _S152 = fogLampLit_0(reference_5, f_2, tile_3, kernelContext_14);
    float _S153 = fogLampLit_0(reference_5, f_2 + float2(1.0, 0.0), tile_3, kernelContext_14);
    float _S154 = a_2.x;
    float top_2 = mix(_S152, _S153, _S154);
    float _S155 = fogLampLit_0(reference_5, f_2 + float2(0.0, 1.0), tile_3, kernelContext_14);
    float _S156 = fogLampLit_0(reference_5, f_2 + float2(1.0, 1.0), tile_3, kernelContext_14);
    return mix(1.0, mix(top_2, mix(_S155, _S156, _S154), a_2.y), _S146.w);
}

float3 fogLampAt_0(const Light_0 thread* lamp_2, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_15)
{
    uint _S157 = lamp_2->kind_0;
    bool _S158 = (lamp_2->kind_0) == 2U;
    bool cone_0;
    if(_S158)
    {
        cone_0 = true;
    }
    else
    {
        cone_0 = _S157 == 3U;
    }
    bool _S159;
    if(!cone_0)
    {
        _S159 = _S157 != 1U;
    }
    else
    {
        _S159 = false;
    }
    if(_S159)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_2->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_2 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_2->range_0 * lamp_2->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_3 = window_0 * window_0;
    float shape_4;
    if(cone_0)
    {
        float _S160 = fogConeEdge_0(lamp_2, - dot(toLamp_2, lamp_2->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));
        if(_S158)
        {
            shape_4 = _S160 * _S160;
        }
        else
        {
            shape_4 = _S160;
        }
        shape_4 = shape_3 * shape_4;
    }
    else
    {
        shape_4 = shape_3;
    }
    if(shape_4 <= 0.0)
    {
        return float3(0.0) ;
    }
    float _S161 = lamp_2->intensity_0 * shape_4 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_2));
    if(cone_0)
    {
        float _S162 = fogLampVisibility_0(lamp_2->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_15);
        shape_4 = _S162;
    }
    else
    {
        float _S163 = fogPointVisibility_0(lamp_2, towards_1, sqrt(squared_1), kernelContext_15);
        shape_4 = _S163;
    }
    return lamp_2->color_0 * float3((_S161 * shape_4)) ;
}

float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_1, bool thread* close_0, KernelContext_0 thread* kernelContext_16)
{
    thread uint first_1 = 0U;
    thread uint count_2 = 0U;
    float _S164 = medium_1->scattered_0;
    bool _S165;
    if((medium_1->scattered_0) <= 0.0)
    {
        _S165 = true;
    }
    else
    {
        bool _S166 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_2, kernelContext_16);
        _S165 = !_S166;
    }
    if(_S165)
    {
        return float3(0.0) ;
    }
    float _S167 = medium_1->scatteredAnisotropy_0 / max(_S164, 9.99999971718068537e-10);
    float4 _S168 = fogWord_0(130U, kernelContext_16);
    uint _S169 = uint(_S168.x);
    float4 _S170 = fogWord_0(133U, kernelContext_16);
    uint _S171 = uint(_S170.y);
    float3 _S172 = float3(0.0) ;
    uint entry_1 = 0U;
    float3 arriving_0 = _S172;
    for(;;)
    {
        if(entry_1 < 64U)
        {
        }
        else
        {
            break;
        }
        if(entry_1 >= count_2)
        {
            _S165 = true;
        }
        else
        {
            _S165 = (first_1 + entry_1) >= _S171;
        }
        if(_S165)
        {
            break;
        }
        uint index_5 = kernelContext_16->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_5 < _S169)
        {
            Light_0 lamp_3 = kernelContext_16->cyFogSet_0->lights_0[index_5];
            thread Light_0 _S173 = lamp_3;
            float3 _S174 = fogLampAt_0(&_S173, middle_1, direction_4, length_2, radius_2, _S167, across_1, kernelContext_16);
            float3 arriving_1 = arriving_0 + _S174;
            float reach_1 = length_2 + 16.0 * radius_2;
            bool _S175;
            if(*close_0)
            {
                _S175 = true;
            }
            else
            {
                if((lamp_3.kind_0) != 1U)
                {
                    _S175 = (distance(lamp_3.positionRelativeToCamera_0, middle_1)) < reach_1;
                }
                else
                {
                    _S175 = false;
                }
            }
            *close_0 = _S175;
            arriving_0 = arriving_1;
        }
        entry_1 = entry_1 + 1U;
    }
    return medium_1->scattering_0 * arriving_0;
}

)cy_msl"
    R"cy_msl(struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};

FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_2, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_17)
{
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {
        float3 _S176 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_2, &(&sample_2)->close_1, kernelContext_17);
        (&sample_2)->source_0 = (&sample_2)->source_0 + _S176;
    }
    return sample_2;
}

FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, float along_3, float step_3, float across_3, KernelContext_0 thread* kernelContext_18)
{
    thread float3 unlit_2;
    FogMediumSample_0 _S177 = fogMediumAt_0(frame_2, column_3, along_3, &unlit_2, kernelContext_18);
    thread FogMediumSample_0 _S178 = _S177;
    FogLitSample_0 _S179 = fogLitBy_0(frame_2, column_3, along_3, step_3, across_3, &_S178, unlit_2, kernelContext_18);
    return _S179;
}

[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{
    thread KernelContext_0 kernelContext_19;
    (&kernelContext_19)->cyFogSet_0 = cyFogSet_1;
    float4 _S180 = fogWord_0(0U, &kernelContext_19);
    float4 _S181 = fogWord_0(1U, &kernelContext_19);
    float4 _S182 = fogWord_0(2U, &kernelContext_19);
    float4 _S183 = fogWord_0(3U, &kernelContext_19);
    float4 _S184 = fogWord_0(4U, &kernelContext_19);
    uint width_0 = uint(_S183.x);
    uint height_0 = uint(_S183.y);
    uint _S185 = uint(_S183.z);
    uint _S186 = id_0.x;
    bool _S187;
    if(_S186 == 0U)
    {
        _S187 = (id_0.y) == 0U;
    }
    else
    {
        _S187 = false;
    }
    uint slice_1;
    if(_S187)
    {
        slice_1 = 0U;
        for(;;)
        {
            if(slice_1 < 6U)
            {
            }
            else
            {
                break;
            }
            uint2 _S188 = uint2(slice_1, 0U);
            float4 _S189 = fogWord_0(slice_1, &kernelContext_19);
            (&kernelContext_19)->cyFogSet_0->output_0.write(_S189,_S188);
            slice_1 = slice_1 + 1U;
        }
    }
    if(_S186 >= width_0)
    {
        _S187 = true;
    }
    else
    {
        _S187 = (id_0.y) >= height_0;
    }
    if(_S187)
    {
        return;
    }
    FogColumn_0 _S190 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S180, _S181, _S182, _S183, &kernelContext_19);
    thread FogFrameLight_0 frame_3;
    float4 _S191 = fogWord_0(5U, &kernelContext_19);
    (&frame_3)->eye_0 = _S191.xyz;
    float4 _S192 = fogWord_0(6U, &kernelContext_19);
    (&frame_3)->worldOffset_0 = _S192.xyz;
    float4 _S193 = fogWord_0(8U, &kernelContext_19);
    (&frame_3)->sunIlluminance_0 = _S193.xyz;
    float4 _S194 = fogWord_0(9U, &kernelContext_19);
    (&frame_3)->ambient_0 = _S194.xyz;
    float4 _S195 = fogWord_0(9U, &kernelContext_19);
    (&frame_3)->indirect_0 = (_S195.w) > 0.5;
    float4 _S196 = fogWord_0(8U, &kernelContext_19);
    (&frame_3)->lamps_0 = (_S196.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S181.w / float(width_0);
    uint _S197 = max(uint(_S184.z), 1U);
    float3 _S198 = float3(0.0) ;
    float previous_0 = 0.0;
    slice_1 = 0U;
    float carried_0 = 1.0;
    float3 scattered_2 = _S198;
    for(;;)
    {
        if(slice_1 < _S185)
        {
        }
        else
        {
            break;
        }
        float distance_2 = fogSliceDepth_0(_S183, _S184, slice_1) / _S190.forwardCosine_0;
        float _S199 = max(distance_2 - previous_0, 0.0) / float(_S197);
        uint sub_0 = 0U;
        for(;;)
        {
            if(sub_0 < _S197)
            {
            }
            else
            {
                break;
            }
            float along_4 = previous_0 + (float(sub_0) + 0.5) * _S199;
            thread FogFrameLight_0 _S200 = frame_3;
            thread FogColumn_0 _S201 = _S190;
            FogLitSample_0 _S202 = fogLitAt_0(&_S200, &_S201, along_4, _S199, 0.0, &kernelContext_19);
            float extinction_3 = max(_S202.extinction_2, 0.0) * _S199;
            float sliceTransmittance_0 = exp(- extinction_3);
            float integrated_0;
            if(extinction_3 > 9.99999997475242708e-07)
            {
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S202.extinction_2, 9.99999997475242708e-07);
            }
            else
            {
                integrated_0 = _S199;
            }
            float3 scattered_3 = scattered_2 + _S202.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;
            sub_0 = sub_0 + 1U;
            carried_0 = carried_1;
            scattered_2 = scattered_3;
        }
        uint row_1 = 1U + slice_1 * height_0 + id_0.y;
        (&kernelContext_19)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S186, row_1));
        (&kernelContext_19)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_0 + _S186, row_1));
        uint slice_2 = slice_1 + 1U;
        previous_0 = distance_2;
        slice_1 = slice_2;
    }
    return;
}

)cy_msl";

/// volumetric_fog_table.metal, 42874 bytes.
inline constexpr char kVolumetricFogTableMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;
struct Light_0
{
    packed_float3 positionRelativeToCamera_0;
    float range_0;
    packed_float3 direction_0;
    float intensity_0;
    packed_float3 color_0;
    uint kind_0;
    float2 spotScaleBias_0;
    uint shapeWord_0;
    uint layerMask_0;
};

struct CyFogSet_default_0
{
    texture2d<float, access::sample> shadowMap_0;
    float4 device* words_0;
    float4 device* table_0;
    float4 device* air_0;
    texture2d<float, access::sample> lampShadows_0;
    Light_0 device* lights_0;
    uint2 device* clusterHeaders_0;
    uint device* clusterIndices_0;
};

struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};

float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}

float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}

struct FogColumn_0
{
    float2 ndc_0;
    float3 direction_1;
    float forwardCosine_0;
    float cosToSun_0;
};

FogColumn_0 fogColumn_0(float2 cell_0, float4 forward_0, float4 right_0, float4 up_0, float4 shape_0, KernelContext_0 thread* kernelContext_2)
{
    float ndcX_0 = cell_0.x / float(uint(shape_0.x)) * 2.0 - 1.0;
    float ndcY_0 = cell_0.y / float(uint(shape_0.y)) * 2.0 - 1.0;
    thread FogColumn_0 column_0;
    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);
    float3 _S1 = forward_0.xyz;
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );
    (&column_0)->direction_1 = _S2;
    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}

float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S4 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S4) / _S4, max(shape_1.w, 1.0)));
}

float cyAerialSliceDepth_0(float4 shape_2, float4 planes_1, float slice_1)
{
    float _S5 = shape_2.z;
    return mix(planes_1.x, planes_1.y, pow(min(slice_1 + 1.0, _S5) / _S5, max(shape_2.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_0, float4 shape_3, uint slice_2, uint x_0, uint y_0, uint which_0)
{
    uint width_0 = uint(shape_3.x);
    return table_words_0[5U + (slice_2 * uint(shape_3.y) * width_0 + y_0 * width_0 + x_0) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_1, float4 shape_4, uint slice_3, float2 texel_0, uint which_1)
{
    float _S6 = shape_4.x;
    float _S7 = shape_4.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S6 - 1.0, _S7 - 1.0));
    float _S8 = clamped_0.x;
    uint x0_0 = uint(_S8);
    float _S9 = clamped_0.y;
    uint y0_0 = uint(_S9);
    uint _S10 = min(x0_0 + 1U, uint(_S6) - 1U);
    uint _S11 = min(y0_0 + 1U, uint(_S7) - 1U);
    float3 _S12 = float3((_S8 - float(x0_0))) ;
    return mix(mix(cyAerialFetch_0(table_words_1, shape_4, slice_3, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_1, shape_4, slice_3, _S10, y0_0, which_1), _S12), mix(cyAerialFetch_0(table_words_1, shape_4, slice_3, x0_0, _S11, which_1), cyAerialFetch_0(table_words_1, shape_4, slice_3, _S10, _S11, which_1), _S12), float3((_S9 - float(y0_0))) );
}

struct CyAerialPerspective_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};

CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_2, float3 offset_0)
{
    thread CyAerialPerspective_0 result_0;
    float3 _S13 = float3(1.0) ;
    (&result_0)->transmittance_0 = _S13;
    float3 _S14 = float3(0.0) ;
    (&result_0)->inScattering_0 = _S14;
    float4 forward_1 = table_words_2[int(0)];
    float4 right_1 = table_words_2[int(1)];
    float4 up_1 = table_words_2[int(2)];
    float4 shape_5 = table_words_2[int(3)];
    float4 planes_2 = table_words_2[int(4)];
    float depth_0 = dot(offset_0, forward_1.xyz);
    bool _S15;
    if((forward_1.w) < 0.5)
    {
        _S15 = true;
    }
    else
    {
        _S15 = depth_0 <= 0.0;
    }
    if(_S15)
    {
        return result_0;
    }
    float2 texel_1 = float2((dot(offset_0, right_1.xyz) / (depth_0 * right_1.w) * 0.5 + 0.5) * shape_5.x - 0.5, (dot(offset_0, up_1.xyz) / (depth_0 * up_1.w) * 0.5 + 0.5) * shape_5.y - 0.5);
    float _S16 = shape_5.z;
    uint last_0 = uint(_S16) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_5, planes_2, 0.0);
    float _S17 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));
    float fraction_0;
    uint farSlice_0;
    float3 nearT_0;
    float3 nearS_0;
    if(depth_0 > first_0)
    {
        float _S18 = planes_2.x;
        uint _S19 = min(uint(max(pow(saturate((depth_0 - _S18) / max(planes_2.y - _S18, 9.99999997475242708e-07)), 1.0 / max(shape_5.w, 1.0)) * _S16 - 1.0, 0.0)), last_0);
        float3 _S20 = cyAerialPlane_0(table_words_2, shape_5, _S19, texel_1, 0U);
        float3 _S21 = cyAerialPlane_0(table_words_2, shape_5, _S19, texel_1, 1U);
        uint _S22 = _S19 + 1U;
        uint _S23 = min(_S22, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_5, planes_2, float(_S19));
        float farEdge_0 = cyAerialSliceDepth_0(shape_5, planes_2, float(_S22));
        if(_S19 == last_0)
        {
            fraction_0 = 1.0;
        }
        else
        {
            fraction_0 = saturate((depth_0 - nearEdge_0) / max(farEdge_0 - nearEdge_0, 9.99999997475242708e-07));
        }
        farSlice_0 = _S23;
        nearT_0 = _S20;
        nearS_0 = _S21;
    }
    else
    {
        farSlice_0 = 0U;
        nearT_0 = _S13;
        fraction_0 = _S17;
        nearS_0 = _S14;
    }
    float3 _S24 = cyAerialPlane_0(table_words_2, shape_5, farSlice_0, texel_1, 1U);
    float3 _S25 = float3(fraction_0) ;
    (&result_0)->transmittance_0 = mix(nearT_0, cyAerialPlane_0(table_words_2, shape_5, farSlice_0, texel_1, 0U), _S25);
    (&result_0)->inScattering_0 = mix(nearS_0, _S24, _S25);
    return result_0;
}

void fogAirStretch_0(float3 direction_2, float nearDistance_0, float farDistance_0, float3 thread* extinction_0, float3 thread* source_0, KernelContext_0 thread* kernelContext_3)
{
    float4 device* table_words_3 = kernelContext_3->cyFogSet_0->air_0;
    CyAerialPerspective_0 _S26 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(nearDistance_0) );
    CyAerialPerspective_0 _S27 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(farDistance_0) );
    float3 _S28 = float3(9.99999997475242708e-07) ;
    float3 nearT_1 = max(_S26.transmittance_0, _S28);
    float3 added_0 = max(_S27.inScattering_0 - _S26.inScattering_0, float3(0.0) ) / nearT_1;
    float3 _S29 = float3(max(farDistance_0 - nearDistance_0, 9.99999997475242708e-07)) ;
    float3 _S30 = - log(max(saturate(_S27.transmittance_0 / nearT_1), _S28)) / _S29;
    *extinction_0 = _S30;
    float3 x_1 = _S30 * _S29;
    float _S31 = x_1.x;
    float _S32;
    if(_S31 < 0.00100000004749745)
    {
        _S32 = 1.0 - 0.5 * _S31;
    }
    else
    {
        _S32 = (1.0 - exp(- _S31)) / _S31;
    }
    float _S33 = x_1.y;
    float _S34;
    if(_S33 < 0.00100000004749745)
    {
        _S34 = 1.0 - 0.5 * _S33;
    }
    else
    {
        _S34 = (1.0 - exp(- _S33)) / _S33;
    }
    float _S35 = x_1.z;
    float _S36;
    if(_S35 < 0.00100000004749745)
    {
        _S36 = 1.0 - 0.5 * _S35;
    }
    else
    {
        _S36 = (1.0 - exp(- _S35)) / _S35;
    }
    *source_0 = added_0 / (_S29 * float3(_S32, _S34, _S36));
    return;
}

float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S37 = q_0.xyz;
    float3 t_0 = cross(_S37, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S37, t_0);
}

float fogInsideDistance_0(float shape_6, float3 size_0, float3 local_0)
{
    float _S38 = local_0.x;
    float _S39 = local_0.z;
    float radial_0 = sqrt(_S38 * _S38 + _S39 * _S39);
    if(shape_6 < 0.5)
    {
        return min(size_0.x - abs(_S38), min(size_0.y - abs(local_0.y), size_0.z - abs(_S39)));
    }
    if(shape_6 < 1.5)
    {
        return size_0.x - length(local_0);
    }
    if(shape_6 < 2.5)
    {
        return min(size_0.x - radial_0, size_0.y - abs(local_0.y));
    }
    float _S40 = max(size_0.y, 9.99999997475242708e-07);
    float _S41 = local_0.y;
    return min(min(_S41, _S40 - _S41), size_0.x * (1.0 - _S41 / _S40) - radial_0);
}

uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S42 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;
    thread uint3 v_1 = _S42;
    v_1.x = v_1.x + _S42.y * _S42.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S43 = v_1 ^ (v_1 >> (uint3(16U) ));
    v_1 = _S43;
    v_1.x = v_1.x + _S43.y * _S43.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}

float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S44 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S45 = uint3(int3(cell_1));
    uint corner_0 = 0U;
    float sum_0 = 0.0;
    for(;;)
    {
        if(corner_0 < 8U)
        {
        }
        else
        {
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S44, _S44, step_0 != (uint3(0U) ));
        float sum_1 = sum_0 + float((hashPcg3d_0((_S45 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;
        corner_0 = corner_0 + 1U;
        sum_0 = sum_1;
    }
    return sum_0;
}

float fogNoiseFactor_0(float strength_0, float4 noise_0, float3 world_0)
{
    if(strength_0 <= 0.0)
    {
        return 1.0;
    }
    float3 moved_0 = (world_0 - noise_0.xyz) / float3(noise_0.w) ;
    float3 _S46 = float3(moved_0.x, moved_0.y * 2.0, moved_0.z);
    uint octave_0 = 0U;
    float mixed_0 = 0.0;
    for(;;)
    {
        if(octave_0 < 2U)
        {
        }
        else
        {
            break;
        }
        uint _S47 = octave_0 + 1U;
        float mixed_1 = mixed_0 + fogValueNoise_0(_S46 * float3(float(_S47)) ) * (float(2U - octave_0) / 3.0);
        octave_0 = _S47;
        mixed_0 = mixed_1;
    }
    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}

)cy_msl"
    R"cy_msl(float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_1 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_1 * clamped_1;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_1 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}

struct FogMediumSample_0
{
    float extinction_1;
    float3 scattering_0;
    float3 sunScattering_0;
    float3 emission_0;
    float scattered_0;
    float scatteredAnisotropy_0;
};

void fogAddMedium_0(FogMediumSample_0 thread* sample_0, float extinction_2, float3 albedo_0, float g_1, float3 emission_1, float cosToSun_1)
{
    sample_0->emission_0 = sample_0->emission_0 + emission_1;
    if(extinction_2 <= 0.0)
    {
        return;
    }
    float3 scattering_1 = albedo_0 * float3(extinction_2) ;
    sample_0->extinction_1 = sample_0->extinction_1 + extinction_2;
    sample_0->scattering_0 = sample_0->scattering_0 + scattering_1;
    sample_0->sunScattering_0 = sample_0->sunScattering_0 + scattering_1 * float3(fogPhase_0(g_1, cosToSun_1)) ;
    float scattered_1 = (scattering_1.x + scattering_1.y + scattering_1.z) / 3.0;
    sample_0->scattered_0 = sample_0->scattered_0 + scattered_1;
    sample_0->scatteredAnisotropy_0 = sample_0->scatteredAnisotropy_0 + scattered_1 * g_1;
    return;
}

FogMediumSample_0 fogSampleMedium_0(float3 world_1, float cosToSun_2, KernelContext_0 thread* kernelContext_4)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_1 = 0.0;
    float3 _S48 = float3(0.0) ;
    (&sample_1)->scattering_0 = _S48;
    (&sample_1)->sunScattering_0 = _S48;
    (&sample_1)->emission_0 = _S48;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;
    float4 _S49 = fogWord_0(15U, kernelContext_4);
    float4 _S50 = fogWord_0(6U, kernelContext_4);
    uint _S51 = min(uint(_S50.w), 16U);
    float _S52 = _S49.x;
    uint entry_0;
    if(_S52 > 0.0)
    {
        entry_0 = 0U;
    }
    else
    {
        entry_0 = 1U;
    }
    for(;;)
    {
        if(entry_0 <= _S51)
        {
        }
        else
        {
            break;
        }
        thread float4 emission_2 = float4(0.0) ;
        float strength_1;
        float density_0;
        float4 noise_1;
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S53 = max(world_1.y - _S49.y, 0.0);
            float4 _S54 = fogWord_0(16U, kernelContext_4);
            float _S55 = exp(- _S53 / max(_S49.z, 0.00100000004749745));
            float4 _S56 = float4(_S54.xyz, _S52);
            emission_2.w = _S49.w;
            float _S57 = _S54.w;
            float4 _S58 = fogWord_0(17U, kernelContext_4);
            strength_1 = _S57;
            noise_1 = _S58;
            medium_0 = _S56;
            density_0 = _S55;
        }
        else
        {
            uint base_0 = 18U + (entry_0 - 1U) * 7U;
            float4 _S59 = fogWord_0(base_0, kernelContext_4);
            float4 _S60 = fogWord_0(base_0 + 1U, kernelContext_4);
            float4 _S61 = fogWord_0(base_0 + 4U, kernelContext_4);
            float inside_0 = fogInsideDistance_0(_S59.w, _S60.xyz, fogRotate_0(_S61, world_1 - _S59.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;
                continue;
            }
            float _S62 = _S60.w;
            if(_S62 <= 0.0)
            {
                strength_1 = 1.0;
            }
            else
            {
                strength_1 = saturate(inside_0 / _S62);
            }
            float4 _S63 = fogWord_0(base_0 + 2U, kernelContext_4);
            float4 _S64 = fogWord_0(base_0 + 3U, kernelContext_4);
            emission_2 = _S64;
            float4 _S65 = fogWord_0(base_0 + 5U, kernelContext_4);
            float4 _S66 = fogWord_0(base_0 + 6U, kernelContext_4);
            float _S67 = strength_1;
            strength_1 = _S66.x;
            noise_1 = _S65;
            medium_0 = _S63;
            density_0 = _S67;
        }
        float density_1;
        if(strength_1 > 0.0)
        {
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);
        }
        else
        {
            density_1 = density_0;
        }
        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);
        entry_0 = entry_0 + 1U;
    }
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_1, int2 texel_2, int extent_0, KernelContext_0 thread* kernelContext_5)
{
    int _S68 = extent_0 - int(1);
    int3 _S69 = int3(corner_1 + clamp(texel_2, int2(int(0), int(0)), int2(_S68, _S68)), int(0));
    float _S70;
    if(reference_0 >= ((kernelContext_5->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S69)).xy), uint(((_S69)).z)).x))
    {
        _S70 = 1.0;
    }
    else
    {
        _S70 = 0.0;
    }
    return _S70;
}

float fogMapVisibility_0(uint index_2, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_6)
{
    float4 _S71 = fogWord_1(245U, kernelContext_6);
    float2 _S72 = _S71.xy;
    float4 _S73 = fogWord_1(14U, kernelContext_6);
    float size_1 = _S73.y;
    float4 _S74 = fogWord_1(14U, kernelContext_6);
    float bias_0 = _S74.x;
    float2 uv_0 = place_0.xy;
    float2 uv_1;
    float2 corner_2;
    float size_2;
    float bias_1;
    if(index_2 < count_0)
    {
        uint _S75 = 2U * index_2;
        float4 _S76 = fogWord_1(246U + _S75, kernelContext_6);
        float4 _S77 = fogWord_1(244U, kernelContext_6);
        float side_0 = _S77.w;
        float _S78 = _S76.x;
        float bias_2 = bias_0 * (size_1 / (side_0 * _S78));
        float4 _S79 = fogWord_1(247U + _S75, kernelContext_6);
        float2 _S80 = _S79.xy;
        uv_1 = uv_0 * float2(_S78)  + _S76.yz;
        size_2 = side_0;
        corner_2 = _S80;
        bias_1 = bias_2;
    }
    else
    {
        uv_1 = uv_0;
        size_2 = size_1;
        corner_2 = _S72;
        bias_1 = bias_0;
    }
    float _S81 = uv_1.x;
    bool _S82;
    if(_S81 < 0.0)
    {
        _S82 = true;
    }
    else
    {
        _S82 = _S81 > 1.0;
    }
    if(_S82)
    {
        _S82 = true;
    }
    else
    {
        _S82 = (uv_1.y) < 0.0;
    }
    if(_S82)
    {
        _S82 = true;
    }
    else
    {
        _S82 = (uv_1.y) > 1.0;
    }
    if(_S82)
    {
        return 1.0;
    }
    float reference_1 = place_0.z + bias_1;
    int extent_1 = int(size_2);
    int2 _S83 = int2(corner_2);
    float2 t_2 = uv_1 * float2(size_2)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S84 = int2(f_0);
    float2 a_0 = t_2 - f_0;
    float _S85 = fogLit_0(reference_1, _S83, _S84, extent_1, kernelContext_6);
    float _S86 = fogLit_0(reference_1, _S83, _S84 + int2(int(1), int(0)), extent_1, kernelContext_6);
    float _S87 = a_0.x;
    float top_0 = mix(_S85, _S86, _S87);
    float _S88 = fogLit_0(reference_1, _S83, _S84 + int2(int(0), int(1)), extent_1, kernelContext_6);
    float _S89 = fogLit_0(reference_1, _S83, _S84 + int2(int(1), int(1)), extent_1, kernelContext_6);
    return mix(top_0, mix(_S88, _S89, _S87), a_0.y);
}

float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_7)
{
    bool _S90;
    float4 _S91 = fogWord_1(7U, kernelContext_7);
    if((_S91.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);
    float4 _S92 = fogWord_1(10U, kernelContext_7);
    float _S93 = dot(_S92, p_0);
    float4 _S94 = fogWord_1(11U, kernelContext_7);
    float _S95 = dot(_S94, p_0);
    float4 _S96 = fogWord_1(12U, kernelContext_7);
    float _S97 = dot(_S96, p_0);
    float4 _S98 = fogWord_1(13U, kernelContext_7);
    float _S99 = dot(_S98, p_0);
    if(_S99 <= 0.0)
    {
        return 1.0;
    }
    float3 _S100 = float3(_S93, _S95, _S97) / float3(_S99) ;
    float4 _S101 = fogWord_1(244U, kernelContext_7);
    uint _S102 = min(uint(_S101.x), 4U);
    float away_0 = length(relative_0);
    uint index_3 = 0U;
    for(;;)
    {
        bool _S103 = index_3 < _S102;
        _S90 = _S103;
        bool _S104;
        if(_S103)
        {
            float4 _S105 = fogWord_1(246U + 2U * index_3, kernelContext_7);
            _S104 = away_0 >= (_S105.w);
        }
        else
        {
            _S104 = false;
        }
        if(_S104)
        {
        }
        else
        {
            break;
        }
        index_3 = index_3 + 1U;
    }
    float own_0;
    if(_S90)
    {
        float4 _S106 = fogWord_1(246U + 2U * index_3, kernelContext_7);
        float reach_0 = _S106.w;
        float _S107 = max(reach_0 * _S101.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_0 - (reach_0 - _S107)) / _S107);
        if((index_3 + 1U) == _S102)
        {
            own_0 = _S101.z;
        }
        else
        {
            own_0 = 1.0;
        }
        own_0 = own_1 * own_0;
    }
    else
    {
        own_0 = 1.0;
    }
    uint step_1 = 0U;
    float visible_0 = 0.0;
    for(;;)
    {
        if(step_1 < 2U)
        {
        }
        else
        {
            break;
        }
        float share_1;
        if(step_1 == 0U)
        {
            share_1 = own_0;
        }
        else
        {
            share_1 = 1.0 - own_0;
        }
        if(share_1 > 0.0)
        {
            float _S108 = fogMapVisibility_0(index_3 + step_1, _S102, _S100, kernelContext_7);
            visible_0 = visible_0 + share_1 * _S108;
        }
        step_1 = step_1 + 1U;
    }
    return visible_0;
}

)cy_msl"
    R"cy_msl(float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_8)
{
    float4 _S109 = fogWord_1(256U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_8);
    return _S109.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_9)
{
    float4 _S110 = fogWord_1(254U, kernelContext_9);
    float4 _S111 = fogWord_1(255U, kernelContext_9);
    float3 _S112 = _S111.xyz;
    float3 coordinate_0 = clamp((world_2 - _S110.xyz) / float3(max(_S110.w, 9.99999997475242708e-07)) , float3(0.0) , _S112 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S113 = uint3(lowF_0);
    uint3 _S114 = uint3(1U) ;
    uint3 high_0 = min(_S113 + _S114, uint3(_S112) - _S114);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S115 = _S113.x;
    uint _S116 = _S113.y;
    uint _S117 = _S113.z;
    float3 _S118 = fogIndirectPoint_0(uint3(_S115, _S116, _S117), _S111, kernelContext_9);
    uint _S119 = high_0.x;
    float3 _S120 = fogIndirectPoint_0(uint3(_S119, _S116, _S117), _S111, kernelContext_9);
    uint _S121 = high_0.y;
    float3 _S122 = fogIndirectPoint_0(uint3(_S115, _S121, _S117), _S111, kernelContext_9);
    float3 _S123 = fogIndirectPoint_0(uint3(_S119, _S121, _S117), _S111, kernelContext_9);
    uint _S124 = high_0.z;
    float3 _S125 = fogIndirectPoint_0(uint3(_S115, _S116, _S124), _S111, kernelContext_9);
    float3 _S126 = fogIndirectPoint_0(uint3(_S119, _S116, _S124), _S111, kernelContext_9);
    float3 _S127 = fogIndirectPoint_0(uint3(_S115, _S121, _S124), _S111, kernelContext_9);
    float3 _S128 = fogIndirectPoint_0(uint3(_S119, _S121, _S124), _S111, kernelContext_9);
    float3 _S129 = float3(t_3.x) ;
    float3 x00_0 = _S118 + (_S120 - _S118) * _S129;
    float3 x01_0 = _S125 + (_S126 - _S125) * _S129;
    float3 _S130 = float3(t_3.y) ;
    float3 y0_1 = x00_0 + (_S122 + (_S123 - _S122) * _S129 - x00_0) * _S130;
    return y0_1 + (x01_0 + (_S127 + (_S128 - _S127) * _S129 - x01_0) * _S130 - y0_1) * float3(t_3.z) ;
}

struct FogFrameLight_0
{
    float3 eye_0;
    float3 worldOffset_0;
    float3 sunIlluminance_0;
    float3 ambient_0;
    bool indirect_0;
    bool lamps_0;
    float froxelHalfWidth_0;
};

FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_10)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S131 = point_0 + frame_0->worldOffset_0;
    FogMediumSample_0 _S132 = fogSampleMedium_0(_S131, column_1->cosToSun_0, kernelContext_10);
    float _S133 = fogShadowVisibility_0(point_0, kernelContext_10);
    float3 lit_0;
    if(frame_0->indirect_0)
    {
        float3 _S134 = fogIndirectAt_0(_S131, kernelContext_10);
        lit_0 = _S134;
    }
    else
    {
        lit_0 = frame_0->ambient_0;
    }
    *unlit_0 = _S132.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S133)  + _S132.scattering_0 * lit_0 + _S132.emission_0;
    return _S132;
}

struct ClusterGrid_0
{
    uint3 dimensions_0;
    uint maxLightsPerCluster_0;
    float nearPlane_0;
    float farPlane_0;
    float sliceScale_0;
    float sliceBias_0;
};

uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{
    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}

uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}

bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_1, uint thread* count_1, KernelContext_0 thread* kernelContext_11)
{
    float4 _S135 = fogWord_0(130U, kernelContext_11);
    float4 _S136 = fogWord_0(131U, kernelContext_11);
    float4 _S137 = fogWord_0(132U, kernelContext_11);
    float4 _S138 = fogWord_0(133U, kernelContext_11);
    thread ClusterGrid_0 grid_2;
    uint3 _S139 = uint3(_S136.xyz);
    (&grid_2)->dimensions_0 = _S139;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S135.z);
    (&grid_2)->nearPlane_0 = _S137.x;
    (&grid_2)->farPlane_0 = _S137.y;
    (&grid_2)->sliceScale_0 = _S137.z;
    (&grid_2)->sliceBias_0 = _S137.w;
    *first_1 = 0U;
    *count_1 = 0U;
    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S136.xy), _S139.xy - uint2(1U) );
    thread ClusterGrid_0 _S140 = grid_2;
    uint _S141 = clusterSliceOf_0(&_S140, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S141);
    thread ClusterGrid_0 _S142 = grid_2;
    uint _S143 = clusterIndexOf_0(&_S142, coord_1);
    uint header_0 = _S143 * uint(_S135.w);
    if(header_0 >= uint(_S138.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_11->cyFogSet_0->clusterHeaders_0[header_0];
    *first_1 = list_0.x;
    uint _S144 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));
    *count_1 = _S144;
    bool _S145;
    if(_S144 > 0U)
    {
        _S145 = (*first_1) < uint(_S138.y);
    }
    else
    {
        _S145 = false;
    }
    return _S145;
}

float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{
    float2 _S146 = lamp_0->spotScaleBias_0;
    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S146.y);
    }
    return saturate(0.5 + (cosine_0 - (0.5 - _S146.y) / scale_0) / blur_0);
}

float fogMeanInverseSquare_0(float3 towards_0, float3 direction_3, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_3);
    float _S147 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S148 = max(length_0, 0.00009999999747379);
    float _S149 = _S147 * _S148;
    return atan2(_S149, _S147 * _S147 + (-0.5 * _S148 - along_1) * (0.5 * _S148 - along_1)) / _S149;
}

float fogLampLit_0(float reference_2, float2 texel_3, float4 tile_1, KernelContext_0 thread* kernelContext_12)
{
    int3 _S150 = int3(int2(tile_1.xy + clamp(texel_3, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));
    float _S151;
    if(reference_2 >= ((kernelContext_12->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S150)).xy), uint(((_S150)).z)).x))
    {
        _S151 = 1.0;
    }
    else
    {
        _S151 = 0.0;
    }
    return _S151;
}

float fogLampLit_1(float reference_3, float2 texel_4, float4 tile_2, KernelContext_0 thread* kernelContext_13)
{
    int3 _S152 = int3(int2(tile_2.xy + clamp(texel_4, float2(0.0) , float2((tile_2.z - 1.0)) )), int(0));
    float _S153;
    if(reference_3 >= ((kernelContext_13->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S152)).xy), uint(((_S152)).z)).x))
    {
        _S153 = 1.0;
    }
    else
    {
        _S153 = 0.0;
    }
    return _S153;
}

float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_14)
{
    float4 _S154 = fogWord_1(130U, kernelContext_14);
    if(slot_0 >= (min(uint(_S154.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;
    float4 _S155 = fogWord_1(base_1 + 4U, kernelContext_14);
    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S155.w / max(distance_0, 0.00009999999747379))) , 1.0);
    float4 _S156 = fogWord_1(base_1, kernelContext_14);
    float _S157 = dot(_S156, p_1);
    float4 _S158 = fogWord_1(base_1 + 1U, kernelContext_14);
    float _S159 = dot(_S158, p_1);
    float4 _S160 = fogWord_1(base_1 + 2U, kernelContext_14);
    float _S161 = dot(_S160, p_1);
    float4 _S162 = fogWord_1(base_1 + 3U, kernelContext_14);
    float _S163 = dot(_S162, p_1);
    if(_S163 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S157, _S159) / float2(_S163) ;
    float _S164 = uv_2.x;
    bool _S165;
    if(_S164 < 0.0)
    {
        _S165 = true;
    }
    else
    {
        _S165 = _S164 > 1.0;
    }
    if(_S165)
    {
        _S165 = true;
    }
    else
    {
        _S165 = (uv_2.y) < 0.0;
    }
    if(_S165)
    {
        _S165 = true;
    }
    else
    {
        _S165 = (uv_2.y) > 1.0;
    }
    if(_S165)
    {
        return 1.0;
    }
    float reference_4 = _S161 / _S163;
    float2 t_4 = uv_2 * float2(_S155.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;
    float _S166 = fogLampLit_1(reference_4, f_1, _S155, kernelContext_14);
    float _S167 = fogLampLit_1(reference_4, f_1 + float2(1.0, 0.0), _S155, kernelContext_14);
    float _S168 = a_1.x;
    float top_1 = mix(_S166, _S167, _S168);
    float _S169 = fogLampLit_1(reference_4, f_1 + float2(0.0, 1.0), _S155, kernelContext_14);
    float _S170 = fogLampLit_1(reference_4, f_1 + float2(1.0, 1.0), _S155, kernelContext_14);
    return mix(top_1, mix(_S169, _S170, _S168), a_1.y);
}

float4 fogPointFace_0(float3 from_0)
{
    float3 size_3 = abs(from_0);
    float _S171 = size_3.x;
    float _S172 = size_3.y;
    bool _S173;
    if(_S171 >= _S172)
    {
        _S173 = _S171 >= (size_3.z);
    }
    else
    {
        _S173 = false;
    }
    float4 _S174;
    if(_S173)
    {
        if((from_0.x) >= 0.0)
        {
            _S174 = float4(- from_0.z, from_0.y, _S171, 0.0);
        }
        else
        {
            _S174 = float4(from_0.z, from_0.y, _S171, 1.0);
        }
        return _S174;
    }
    float _S175 = size_3.z;
    if(_S172 >= _S175)
    {
        if((from_0.y) >= 0.0)
        {
            _S174 = float4(- from_0.x, from_0.z, _S172, 2.0);
        }
        else
        {
            _S174 = float4(from_0.x, from_0.z, _S172, 3.0);
        }
        return _S174;
    }
    if((from_0.z) >= 0.0)
    {
        _S174 = float4(from_0.x, from_0.y, _S175, 4.0);
    }
    else
    {
        _S174 = float4(- from_0.x, from_0.y, _S175, 5.0);
    }
    return _S174;
}

float fogPointVisibility_0(const Light_0 thread* lamp_1, float3 toLamp_1, float distance_1, KernelContext_0 thread* kernelContext_15)
{
    uint _S176 = lamp_1->shapeWord_0;
    float4 _S177 = fogWord_0(133U, kernelContext_15);
    if(_S176 >= (min(uint(_S177.z), 32U)))
    {
        return 1.0;
    }
    float4 _S178 = fogWord_0(174U + _S176, kernelContext_15);
    float4 face_0 = fogPointFace_0(- toLamp_1 * float3((1.0 - 0.05000000074505806 / max(distance_1, 0.00009999999747379))) );
    float _S179 = _S178.z;
    bool _S180;
    if(_S179 == 0.0)
    {
        _S180 = true;
    }
    else
    {
        _S180 = distance_1 <= 0.05000000074505806;
    }
    if(_S180)
    {
        _S180 = true;
    }
    else
    {
        _S180 = (face_0.z) <= 0.10000000149011612;
    }
    if(_S180)
    {
        return 1.0;
    }
    float _S181 = face_0.z;
    float reference_5 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612) * (lamp_1->range_0 / _S181 - 1.0);
    float2 place_1 = face_0.xy * float2((0.921875 / _S181)) ;
    float2 _S182 = float2(0.5) ;
    float2 _S183 = float2(_S179) ;
    float2 t_5 = (float2(place_1.x, - place_1.y) * _S182 + _S182) * _S183 - _S182;
    float2 f_2 = floor(t_5);
    float2 a_2 = t_5 - f_2;
    float index_4 = face_0.w;
    float row_0;
    if(index_4 >= 3.0)
    {
        row_0 = 1.0;
    }
    else
    {
        row_0 = 0.0;
    }
    float4 tile_3 = float4(_S178.xy + float2(index_4 - 3.0 * row_0, row_0) * _S183, _S179, 0.0);
    float _S184 = fogLampLit_0(reference_5, f_2, tile_3, kernelContext_15);
    float _S185 = fogLampLit_0(reference_5, f_2 + float2(1.0, 0.0), tile_3, kernelContext_15);
    float _S186 = a_2.x;
    float top_2 = mix(_S184, _S185, _S186);
    float _S187 = fogLampLit_0(reference_5, f_2 + float2(0.0, 1.0), tile_3, kernelContext_15);
    float _S188 = fogLampLit_0(reference_5, f_2 + float2(1.0, 1.0), tile_3, kernelContext_15);
    return mix(1.0, mix(top_2, mix(_S187, _S188, _S186), a_2.y), _S178.w);
}

)cy_msl"
    R"cy_msl(float3 fogLampAt_0(const Light_0 thread* lamp_2, float3 middle_0, float3 direction_4, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_16)
{
    uint _S189 = lamp_2->kind_0;
    bool _S190 = (lamp_2->kind_0) == 2U;
    bool cone_0;
    if(_S190)
    {
        cone_0 = true;
    }
    else
    {
        cone_0 = _S189 == 3U;
    }
    bool _S191;
    if(!cone_0)
    {
        _S191 = _S189 != 1U;
    }
    else
    {
        _S191 = false;
    }
    if(_S191)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_2->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_2 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_2->range_0 * lamp_2->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_7 = window_0 * window_0;
    float shape_8;
    if(cone_0)
    {
        float _S192 = fogConeEdge_0(lamp_2, - dot(toLamp_2, lamp_2->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));
        if(_S190)
        {
            shape_8 = _S192 * _S192;
        }
        else
        {
            shape_8 = _S192;
        }
        shape_8 = shape_7 * shape_8;
    }
    else
    {
        shape_8 = shape_7;
    }
    if(shape_8 <= 0.0)
    {
        return float3(0.0) ;
    }
    float _S193 = lamp_2->intensity_0 * shape_8 * fogMeanInverseSquare_0(towards_1, direction_4, length_1, radius_1) * fogPhase_0(g_2, dot(direction_4, toLamp_2));
    if(cone_0)
    {
        float _S194 = fogLampVisibility_0(lamp_2->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_16);
        shape_8 = _S194;
    }
    else
    {
        float _S195 = fogPointVisibility_0(lamp_2, towards_1, sqrt(squared_1), kernelContext_16);
        shape_8 = _S195;
    }
    return lamp_2->color_0 * float3((_S193 * shape_8)) ;
}

float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_5, float length_2, float radius_2, float across_1, bool thread* close_0, KernelContext_0 thread* kernelContext_17)
{
    thread uint first_2 = 0U;
    thread uint count_2 = 0U;
    float _S196 = medium_1->scattered_0;
    bool _S197;
    if((medium_1->scattered_0) <= 0.0)
    {
        _S197 = true;
    }
    else
    {
        bool _S198 = fogLampList_0(ndc_2, viewDepth_2, &first_2, &count_2, kernelContext_17);
        _S197 = !_S198;
    }
    if(_S197)
    {
        return float3(0.0) ;
    }
    float _S199 = medium_1->scatteredAnisotropy_0 / max(_S196, 9.99999971718068537e-10);
    float4 _S200 = fogWord_0(130U, kernelContext_17);
    uint _S201 = uint(_S200.x);
    float4 _S202 = fogWord_0(133U, kernelContext_17);
    uint _S203 = uint(_S202.y);
    float3 _S204 = float3(0.0) ;
    uint entry_1 = 0U;
    float3 arriving_0 = _S204;
    for(;;)
    {
        if(entry_1 < 64U)
        {
        }
        else
        {
            break;
        }
        if(entry_1 >= count_2)
        {
            _S197 = true;
        }
        else
        {
            _S197 = (first_2 + entry_1) >= _S203;
        }
        if(_S197)
        {
            break;
        }
        uint index_5 = kernelContext_17->cyFogSet_0->clusterIndices_0[first_2 + entry_1];
        if(index_5 < _S201)
        {
            Light_0 lamp_3 = kernelContext_17->cyFogSet_0->lights_0[index_5];
            thread Light_0 _S205 = lamp_3;
            float3 _S206 = fogLampAt_0(&_S205, middle_1, direction_5, length_2, radius_2, _S199, across_1, kernelContext_17);
            float3 arriving_1 = arriving_0 + _S206;
            float reach_1 = length_2 + 16.0 * radius_2;
            bool _S207;
            if(*close_0)
            {
                _S207 = true;
            }
            else
            {
                if((lamp_3.kind_0) != 1U)
                {
                    _S207 = (distance(lamp_3.positionRelativeToCamera_0, middle_1)) < reach_1;
                }
                else
                {
                    _S207 = false;
                }
            }
            *close_0 = _S207;
            arriving_0 = arriving_1;
        }
        entry_1 = entry_1 + 1U;
    }
    return medium_1->scattering_0 * arriving_0;
}

struct FogLitSample_0
{
    float extinction_3;
    float3 source_1;
    bool close_1;
};

FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_2, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_18)
{
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_3 = medium_2->extinction_1;
    (&sample_2)->source_1 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {
        float3 _S208 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_2, &(&sample_2)->close_1, kernelContext_18);
        (&sample_2)->source_1 = (&sample_2)->source_1 + _S208;
    }
    return sample_2;
}

FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, float along_3, float step_3, float across_3, KernelContext_0 thread* kernelContext_19)
{
    thread float3 unlit_2;
    FogMediumSample_0 _S209 = fogMediumAt_0(frame_2, column_3, along_3, &unlit_2, kernelContext_19);
    thread FogMediumSample_0 _S210 = _S209;
    FogLitSample_0 _S211 = fogLitBy_0(frame_2, column_3, along_3, step_3, across_3, &_S210, unlit_2, kernelContext_19);
    return _S211;
}

[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{
    thread KernelContext_0 kernelContext_20;
    (&kernelContext_20)->cyFogSet_0 = cyFogSet_1;
    float4 _S212 = fogWord_0(0U, &kernelContext_20);
    float4 _S213 = fogWord_0(1U, &kernelContext_20);
    float4 _S214 = fogWord_0(2U, &kernelContext_20);
    float4 _S215 = fogWord_0(3U, &kernelContext_20);
    float4 _S216 = fogWord_0(4U, &kernelContext_20);
    uint width_1 = uint(_S215.x);
    uint height_0 = uint(_S215.y);
    uint _S217 = uint(_S215.z);
    uint _S218 = id_0.x;
    bool _S219;
    if(_S218 == 0U)
    {
        _S219 = (id_0.y) == 0U;
    }
    else
    {
        _S219 = false;
    }
    uint slice_4;
    if(_S219)
    {
        slice_4 = 0U;
        for(;;)
        {
            if(slice_4 < 4U)
            {
            }
            else
            {
                break;
            }
            float4 device* _S220 = (&kernelContext_20)->cyFogSet_0->table_0+slice_4;
            float4 _S221 = fogWord_0(slice_4, &kernelContext_20);
            *_S220 = _S221;
            slice_4 = slice_4 + 1U;
        }
        *((&kernelContext_20)->cyFogSet_0->table_0+4U) = float4(_S216.x, _S216.y, 1.0, 0.0);
    }
    if(_S218 >= width_1)
    {
        _S219 = true;
    }
    else
    {
        _S219 = (id_0.y) >= height_0;
    }
    if(_S219)
    {
        return;
    }
    FogColumn_0 _S222 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S212, _S213, _S214, _S215, &kernelContext_20);
    thread FogFrameLight_0 frame_3;
    float4 _S223 = fogWord_0(5U, &kernelContext_20);
    (&frame_3)->eye_0 = _S223.xyz;
    float4 _S224 = fogWord_0(6U, &kernelContext_20);
    (&frame_3)->worldOffset_0 = _S224.xyz;
    float4 _S225 = fogWord_0(8U, &kernelContext_20);
    (&frame_3)->sunIlluminance_0 = _S225.xyz;
    float4 _S226 = fogWord_0(9U, &kernelContext_20);
    (&frame_3)->ambient_0 = _S226.xyz;
    float4 _S227 = fogWord_0(9U, &kernelContext_20);
    (&frame_3)->indirect_0 = (_S227.w) > 0.5;
    float4 _S228 = fogWord_0(8U, &kernelContext_20);
    (&frame_3)->lamps_0 = (_S228.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S213.w / float(width_1);
    uint _S229 = max(uint(_S216.z), 1U);
    bool _S230 = (_S216.w) > 0.5;
    float3 _S231 = float3(1.0) ;
    float3 _S232 = float3(0.0) ;
    float previous_0 = 0.0;
    slice_4 = 0U;
    float3 carried_0 = _S231;
    float3 scattered_2 = _S232;
    for(;;)
    {
        if(slice_4 < _S217)
        {
        }
        else
        {
            break;
        }
        float distance_2 = fogSliceDepth_0(_S215, _S216, slice_4) / _S222.forwardCosine_0;
        float _S233 = max(distance_2 - previous_0, 0.0) / float(_S229);
        thread float3 airExtinction_0 = _S232;
        thread float3 airSource_0 = _S232;
        if(_S230)
        {
            fogAirStretch_0(_S222.direction_1, previous_0, distance_2, &airExtinction_0, &airSource_0, &kernelContext_20);
        }
        uint sub_0 = 0U;
        for(;;)
        {
            if(sub_0 < _S229)
            {
            }
            else
            {
                break;
            }
            float along_4 = previous_0 + (float(sub_0) + 0.5) * _S233;
            thread FogFrameLight_0 _S234 = frame_3;
            thread FogColumn_0 _S235 = _S222;
            FogLitSample_0 _S236 = fogLitAt_0(&_S234, &_S235, along_4, _S233, 0.0, &kernelContext_20);
            float3 extinction3_0 = (float3(max(_S236.extinction_3, 0.0))  + airExtinction_0) * float3(_S233) ;
            float3 transmitted_0 = exp(- extinction3_0);
            float3 sigma_0 = max(float3(_S236.extinction_3)  + airExtinction_0, float3(9.99999997475242708e-07) );
            float _S237;
            if((extinction3_0.x) > 9.99999997475242708e-07)
            {
                _S237 = (1.0 - transmitted_0.x) / sigma_0.x;
            }
            else
            {
                _S237 = _S233;
            }
            float _S238;
            if((extinction3_0.y) > 9.99999997475242708e-07)
            {
                _S238 = (1.0 - transmitted_0.y) / sigma_0.y;
            }
            else
            {
                _S238 = _S233;
            }
            float _S239;
            if((extinction3_0.z) > 9.99999997475242708e-07)
            {
                _S239 = (1.0 - transmitted_0.z) / sigma_0.z;
            }
            else
            {
                _S239 = _S233;
            }
            float3 scattered_3 = scattered_2 + (_S236.source_1 + airSource_0) * float3(_S237, _S238, _S239) * carried_0;
            float3 carried_1 = carried_0 * transmitted_0;
            sub_0 = sub_0 + 1U;
            carried_0 = carried_1;
            scattered_2 = scattered_3;
        }
        uint _S240 = 5U + (slice_4 * height_0 * width_1 + id_0.y * width_1 + _S218) * 2U;
        *((&kernelContext_20)->cyFogSet_0->table_0+_S240) = float4(carried_0, 0.0);
        *((&kernelContext_20)->cyFogSet_0->table_0+(_S240 + 1U)) = float4(scattered_2, 0.0);
        uint slice_5 = slice_4 + 1U;
        previous_0 = distance_2;
        slice_4 = slice_5;
    }
    return;
}

)cy_msl";

/// volumetric_fog_history.metal, 47226 bytes.
inline constexpr char kVolumetricFogHistoryMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;
struct Light_0
{
    packed_float3 positionRelativeToCamera_0;
    float range_0;
    packed_float3 direction_0;
    float intensity_0;
    packed_float3 color_0;
    uint kind_0;
    float2 spotScaleBias_0;
    uint shapeWord_0;
    uint layerMask_0;
};

struct CyFogSet_default_0
{
    texture2d<float, access::sample> shadowMap_0;
    float4 device* words_0;
    texture2d<float, access::read_write> output_0;
    texture2d<float, access::sample> lampShadows_0;
    Light_0 device* lights_0;
    uint2 device* clusterHeaders_0;
    uint device* clusterIndices_0;
    texture2d<float, access::sample> previousMean_0;
    texture2d<float, access::sample> previousProbe_0;
    texture2d<float, access::read_write> nextMean_0;
    texture2d<float, access::read_write> nextProbe_0;
};

struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};

float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}

float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}

struct FogColumn_0
{
    float2 ndc_0;
    float3 direction_1;
    float forwardCosine_0;
    float cosToSun_0;
};

FogColumn_0 fogColumn_0(float2 cell_0, float4 forward_0, float4 right_0, float4 up_0, float4 shape_0, KernelContext_0 thread* kernelContext_2)
{
    float ndcX_0 = cell_0.x / float(uint(shape_0.x)) * 2.0 - 1.0;
    float ndcY_0 = cell_0.y / float(uint(shape_0.y)) * 2.0 - 1.0;
    thread FogColumn_0 column_0;
    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);
    float3 _S1 = forward_0.xyz;
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );
    (&column_0)->direction_1 = _S2;
    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}

float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{
    float4 _S4 = fogWord_1(206U + index_2, kernelContext_3);
    return _S4;
}

float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{
    float4 _S5 = fogWord_1(206U + index_3, kernelContext_4);
    return _S5;
}

float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}

float4 fogKeptProbe_0(int3 froxel_0, int height_0, KernelContext_0 thread* kernelContext_5)
{
    int3 _S7 = int3(froxel_0.x, froxel_0.z * height_0 + froxel_0.y, int(0));
    float4 stored_0 = ((kernelContext_5->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((_S7)).xy), uint(((_S7)).z)));
    float3 _S8 = stored_0.xyz;
    return float4(_S8 * _S8, stored_0.w);
}

float4 fogKeptMean_0(int3 froxel_1, int height_1, KernelContext_0 thread* kernelContext_6)
{
    int3 _S9 = int3(froxel_1.x, froxel_1.z * height_1 + froxel_1.y, int(0));
    float4 stored_1 = ((kernelContext_6->cyFogSet_0->previousMean_0).read(vec<uint,2>(((_S9)).xy), uint(((_S9)).z)));
    return stored_1 * stored_1;
}

struct FogKept_0
{
    float4 mean_0;
    float3 probe_0;
    float count_0;
};

FogKept_0 fogKept_0(uint3 froxel_2, float3 relative_0, float4 shape_2, KernelContext_0 thread* kernelContext_7)
{
    int3 _S10 = int3(froxel_2);
    int _S11 = int(shape_2.y);
    float4 _S12 = fogKeptProbe_0(_S10, _S11, kernelContext_7);
    thread FogKept_0 kept_0;
    float4 _S13 = fogKeptMean_0(_S10, _S11, kernelContext_7);
    (&kept_0)->mean_0 = _S13;
    (&kept_0)->probe_0 = _S12.xyz;
    (&kept_0)->count_0 = _S12.w;
    return kept_0;
}

bool fogLampChanged_0(float3 relative_1, float across_0, KernelContext_0 thread* kernelContext_8)
{
    float4 _S14 = fogHistoryWord_1(4U, kernelContext_8);
    uint _S15 = min(uint(_S14.w), 16U);
    uint index_4 = 0U;
    for(;;)
    {
        if(index_4 < _S15)
        {
        }
        else
        {
            break;
        }
        uint _S16 = index_4 * 2U;
        float4 _S17 = fogHistoryWord_1(6U + _S16, kernelContext_8);
        float4 _S18 = fogHistoryWord_1(7U + _S16, kernelContext_8);
        float3 away_0 = relative_1 - _S17.xyz;
        float distance_0 = length(away_0);
        bool _S19;
        if(distance_0 <= (_S17.w + across_0))
        {
            _S19 = (dot(away_0, _S18.xyz)) >= (distance_0 * _S18.w - across_0);
        }
        else
        {
            _S19 = false;
        }
        if(_S19)
        {
            return true;
        }
        index_4 = index_4 + 1U;
    }
    return false;
}

float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S20 = q_0.xyz;
    float3 t_0 = cross(_S20, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S20, t_0);
}

float fogInsideDistance_0(float shape_3, float3 size_0, float3 local_0)
{
    float _S21 = local_0.x;
    float _S22 = local_0.z;
    float radial_0 = sqrt(_S21 * _S21 + _S22 * _S22);
    if(shape_3 < 0.5)
    {
        return min(size_0.x - abs(_S21), min(size_0.y - abs(local_0.y), size_0.z - abs(_S22)));
    }
    if(shape_3 < 1.5)
    {
        return size_0.x - length(local_0);
    }
    if(shape_3 < 2.5)
    {
        return min(size_0.x - radial_0, size_0.y - abs(local_0.y));
    }
    float _S23 = max(size_0.y, 9.99999997475242708e-07);
    float _S24 = local_0.y;
    return min(min(_S24, _S23 - _S24), size_0.x * (1.0 - _S24 / _S23) - radial_0);
}

uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S25 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;
    thread uint3 v_1 = _S25;
    v_1.x = v_1.x + _S25.y * _S25.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S26 = v_1 ^ (v_1 >> (uint3(16U) ));
    v_1 = _S26;
    v_1.x = v_1.x + _S26.y * _S26.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}

float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S27 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S28 = uint3(int3(cell_1));
    uint corner_0 = 0U;
    float sum_0 = 0.0;
    for(;;)
    {
        if(corner_0 < 8U)
        {
        }
        else
        {
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S27, _S27, step_0 != (uint3(0U) ));
        float sum_1 = sum_0 + float((hashPcg3d_0((_S28 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;
        corner_0 = corner_0 + 1U;
        sum_0 = sum_1;
    }
    return sum_0;
}

float fogNoiseFactor_0(float strength_0, float4 noise_0, float3 world_0)
{
    if(strength_0 <= 0.0)
    {
        return 1.0;
    }
    float3 moved_0 = (world_0 - noise_0.xyz) / float3(noise_0.w) ;
    float3 _S29 = float3(moved_0.x, moved_0.y * 2.0, moved_0.z);
    uint octave_0 = 0U;
    float mixed_0 = 0.0;
    for(;;)
    {
        if(octave_0 < 2U)
        {
        }
        else
        {
            break;
        }
        uint _S30 = octave_0 + 1U;
        float mixed_1 = mixed_0 + fogValueNoise_0(_S29 * float3(float(_S30)) ) * (float(2U - octave_0) / 3.0);
        octave_0 = _S30;
        mixed_0 = mixed_1;
    }
    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}

float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}

struct FogMediumSample_0
{
    float extinction_0;
    float3 scattering_0;
    float3 sunScattering_0;
    float3 emission_0;
    float scattered_0;
    float scatteredAnisotropy_0;
};

void fogAddMedium_0(FogMediumSample_0 thread* sample_0, float extinction_1, float3 albedo_0, float g_1, float3 emission_1, float cosToSun_1)
{
    sample_0->emission_0 = sample_0->emission_0 + emission_1;
    if(extinction_1 <= 0.0)
    {
        return;
    }
    float3 scattering_1 = albedo_0 * float3(extinction_1) ;
    sample_0->extinction_0 = sample_0->extinction_0 + extinction_1;
    sample_0->scattering_0 = sample_0->scattering_0 + scattering_1;
    sample_0->sunScattering_0 = sample_0->sunScattering_0 + scattering_1 * float3(fogPhase_0(g_1, cosToSun_1)) ;
    float scattered_1 = (scattering_1.x + scattering_1.y + scattering_1.z) / 3.0;
    sample_0->scattered_0 = sample_0->scattered_0 + scattered_1;
    sample_0->scatteredAnisotropy_0 = sample_0->scatteredAnisotropy_0 + scattered_1 * g_1;
    return;
}

FogMediumSample_0 fogSampleMedium_0(float3 world_1, float cosToSun_2, KernelContext_0 thread* kernelContext_9)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_0 = 0.0;
    float3 _S31 = float3(0.0) ;
    (&sample_1)->scattering_0 = _S31;
    (&sample_1)->sunScattering_0 = _S31;
    (&sample_1)->emission_0 = _S31;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;
    float4 _S32 = fogWord_0(15U, kernelContext_9);
    float4 _S33 = fogWord_0(6U, kernelContext_9);
    uint _S34 = min(uint(_S33.w), 16U);
    float _S35 = _S32.x;
    uint entry_0;
    if(_S35 > 0.0)
    {
        entry_0 = 0U;
    }
    else
    {
        entry_0 = 1U;
    }
    for(;;)
    {
        if(entry_0 <= _S34)
        {
        }
        else
        {
            break;
        }
        thread float4 emission_2 = float4(0.0) ;
        float strength_1;
        float density_0;
        float4 noise_1;
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S36 = max(world_1.y - _S32.y, 0.0);
            float4 _S37 = fogWord_0(16U, kernelContext_9);
            float _S38 = exp(- _S36 / max(_S32.z, 0.00100000004749745));
            float4 _S39 = float4(_S37.xyz, _S35);
            emission_2.w = _S32.w;
            float _S40 = _S37.w;
            float4 _S41 = fogWord_0(17U, kernelContext_9);
            strength_1 = _S40;
            noise_1 = _S41;
            medium_0 = _S39;
            density_0 = _S38;
        }
        else
        {
            uint base_0 = 18U + (entry_0 - 1U) * 7U;
            float4 _S42 = fogWord_0(base_0, kernelContext_9);
            float4 _S43 = fogWord_0(base_0 + 1U, kernelContext_9);
            float4 _S44 = fogWord_0(base_0 + 4U, kernelContext_9);
            float inside_0 = fogInsideDistance_0(_S42.w, _S43.xyz, fogRotate_0(_S44, world_1 - _S42.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;
                continue;
            }
            float _S45 = _S43.w;
            if(_S45 <= 0.0)
            {
                strength_1 = 1.0;
            }
            else
            {
                strength_1 = saturate(inside_0 / _S45);
            }
            float4 _S46 = fogWord_0(base_0 + 2U, kernelContext_9);
            float4 _S47 = fogWord_0(base_0 + 3U, kernelContext_9);
            emission_2 = _S47;
            float4 _S48 = fogWord_0(base_0 + 5U, kernelContext_9);
            float4 _S49 = fogWord_0(base_0 + 6U, kernelContext_9);
            float _S50 = strength_1;
            strength_1 = _S49.x;
            noise_1 = _S48;
            medium_0 = _S46;
            density_0 = _S50;
        }
        float density_1;
        if(strength_1 > 0.0)
        {
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);
        }
        else
        {
            density_1 = density_0;
        }
        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);
        entry_0 = entry_0 + 1U;
    }
    return sample_1;
}

)cy_msl"
    R"cy_msl(float fogLit_0(float reference_0, int2 corner_1, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_10)
{
    int _S51 = extent_0 - int(1);
    int3 _S52 = int3(corner_1 + clamp(texel_0, int2(int(0), int(0)), int2(_S51, _S51)), int(0));
    float _S53;
    if(reference_0 >= ((kernelContext_10->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S52)).xy), uint(((_S52)).z)).x))
    {
        _S53 = 1.0;
    }
    else
    {
        _S53 = 0.0;
    }
    return _S53;
}

float fogMapVisibility_0(uint index_5, uint count_1, float3 place_0, KernelContext_0 thread* kernelContext_11)
{
    float4 _S54 = fogWord_1(245U, kernelContext_11);
    float2 _S55 = _S54.xy;
    float4 _S56 = fogWord_1(14U, kernelContext_11);
    float size_1 = _S56.y;
    float4 _S57 = fogWord_1(14U, kernelContext_11);
    float bias_0 = _S57.x;
    float2 uv_0 = place_0.xy;
    float2 uv_1;
    float2 corner_2;
    float size_2;
    float bias_1;
    if(index_5 < count_1)
    {
        uint _S58 = 2U * index_5;
        float4 _S59 = fogWord_1(246U + _S58, kernelContext_11);
        float4 _S60 = fogWord_1(244U, kernelContext_11);
        float side_0 = _S60.w;
        float _S61 = _S59.x;
        float bias_2 = bias_0 * (size_1 / (side_0 * _S61));
        float4 _S62 = fogWord_1(247U + _S58, kernelContext_11);
        float2 _S63 = _S62.xy;
        uv_1 = uv_0 * float2(_S61)  + _S59.yz;
        size_2 = side_0;
        corner_2 = _S63;
        bias_1 = bias_2;
    }
    else
    {
        uv_1 = uv_0;
        size_2 = size_1;
        corner_2 = _S55;
        bias_1 = bias_0;
    }
    float _S64 = uv_1.x;
    bool _S65;
    if(_S64 < 0.0)
    {
        _S65 = true;
    }
    else
    {
        _S65 = _S64 > 1.0;
    }
    if(_S65)
    {
        _S65 = true;
    }
    else
    {
        _S65 = (uv_1.y) < 0.0;
    }
    if(_S65)
    {
        _S65 = true;
    }
    else
    {
        _S65 = (uv_1.y) > 1.0;
    }
    if(_S65)
    {
        return 1.0;
    }
    float reference_1 = place_0.z + bias_1;
    int extent_1 = int(size_2);
    int2 _S66 = int2(corner_2);
    float2 t_2 = uv_1 * float2(size_2)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S67 = int2(f_0);
    float2 a_0 = t_2 - f_0;
    float _S68 = fogLit_0(reference_1, _S66, _S67, extent_1, kernelContext_11);
    float _S69 = fogLit_0(reference_1, _S66, _S67 + int2(int(1), int(0)), extent_1, kernelContext_11);
    float _S70 = a_0.x;
    float top_0 = mix(_S68, _S69, _S70);
    float _S71 = fogLit_0(reference_1, _S66, _S67 + int2(int(0), int(1)), extent_1, kernelContext_11);
    float _S72 = fogLit_0(reference_1, _S66, _S67 + int2(int(1), int(1)), extent_1, kernelContext_11);
    return mix(top_0, mix(_S71, _S72, _S70), a_0.y);
}

float fogShadowVisibility_0(float3 relative_2, KernelContext_0 thread* kernelContext_12)
{
    bool _S73;
    float4 _S74 = fogWord_1(7U, kernelContext_12);
    if((_S74.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_2, 1.0);
    float4 _S75 = fogWord_1(10U, kernelContext_12);
    float _S76 = dot(_S75, p_0);
    float4 _S77 = fogWord_1(11U, kernelContext_12);
    float _S78 = dot(_S77, p_0);
    float4 _S79 = fogWord_1(12U, kernelContext_12);
    float _S80 = dot(_S79, p_0);
    float4 _S81 = fogWord_1(13U, kernelContext_12);
    float _S82 = dot(_S81, p_0);
    if(_S82 <= 0.0)
    {
        return 1.0;
    }
    float3 _S83 = float3(_S76, _S78, _S80) / float3(_S82) ;
    float4 _S84 = fogWord_1(244U, kernelContext_12);
    uint _S85 = min(uint(_S84.x), 4U);
    float away_1 = length(relative_2);
    uint index_6 = 0U;
    for(;;)
    {
        bool _S86 = index_6 < _S85;
        _S73 = _S86;
        bool _S87;
        if(_S86)
        {
            float4 _S88 = fogWord_1(246U + 2U * index_6, kernelContext_12);
            _S87 = away_1 >= (_S88.w);
        }
        else
        {
            _S87 = false;
        }
        if(_S87)
        {
        }
        else
        {
            break;
        }
        index_6 = index_6 + 1U;
    }
    float own_0;
    if(_S73)
    {
        float4 _S89 = fogWord_1(246U + 2U * index_6, kernelContext_12);
        float reach_0 = _S89.w;
        float _S90 = max(reach_0 * _S84.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_1 - (reach_0 - _S90)) / _S90);
        if((index_6 + 1U) == _S85)
        {
            own_0 = _S84.z;
        }
        else
        {
            own_0 = 1.0;
        }
        own_0 = own_1 * own_0;
    }
    else
    {
        own_0 = 1.0;
    }
    uint step_1 = 0U;
    float visible_0 = 0.0;
    for(;;)
    {
        if(step_1 < 2U)
        {
        }
        else
        {
            break;
        }
        float share_1;
        if(step_1 == 0U)
        {
            share_1 = own_0;
        }
        else
        {
            share_1 = 1.0 - own_0;
        }
        if(share_1 > 0.0)
        {
            float _S91 = fogMapVisibility_0(index_6 + step_1, _S85, _S83, kernelContext_12);
            visible_0 = visible_0 + share_1 * _S91;
        }
        step_1 = step_1 + 1U;
    }
    return visible_0;
}

float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_13)
{
    float4 _S92 = fogWord_1(256U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_13);
    return _S92.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_14)
{
    float4 _S93 = fogWord_1(254U, kernelContext_14);
    float4 _S94 = fogWord_1(255U, kernelContext_14);
    float3 _S95 = _S94.xyz;
    float3 coordinate_0 = clamp((world_2 - _S93.xyz) / float3(max(_S93.w, 9.99999997475242708e-07)) , float3(0.0) , _S95 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S96 = uint3(lowF_0);
    uint3 _S97 = uint3(1U) ;
    uint3 high_0 = min(_S96 + _S97, uint3(_S95) - _S97);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S98 = _S96.x;
    uint _S99 = _S96.y;
    uint _S100 = _S96.z;
    float3 _S101 = fogIndirectPoint_0(uint3(_S98, _S99, _S100), _S94, kernelContext_14);
    uint _S102 = high_0.x;
    float3 _S103 = fogIndirectPoint_0(uint3(_S102, _S99, _S100), _S94, kernelContext_14);
    uint _S104 = high_0.y;
    float3 _S105 = fogIndirectPoint_0(uint3(_S98, _S104, _S100), _S94, kernelContext_14);
    float3 _S106 = fogIndirectPoint_0(uint3(_S102, _S104, _S100), _S94, kernelContext_14);
    uint _S107 = high_0.z;
    float3 _S108 = fogIndirectPoint_0(uint3(_S98, _S99, _S107), _S94, kernelContext_14);
    float3 _S109 = fogIndirectPoint_0(uint3(_S102, _S99, _S107), _S94, kernelContext_14);
    float3 _S110 = fogIndirectPoint_0(uint3(_S98, _S104, _S107), _S94, kernelContext_14);
    float3 _S111 = fogIndirectPoint_0(uint3(_S102, _S104, _S107), _S94, kernelContext_14);
    float3 _S112 = float3(t_3.x) ;
    float3 x00_0 = _S101 + (_S103 - _S101) * _S112;
    float3 x01_0 = _S108 + (_S109 - _S108) * _S112;
    float3 _S113 = float3(t_3.y) ;
    float3 y0_0 = x00_0 + (_S105 + (_S106 - _S105) * _S112 - x00_0) * _S113;
    return y0_0 + (x01_0 + (_S110 + (_S111 - _S110) * _S112 - x01_0) * _S113 - y0_0) * float3(t_3.z) ;
}

struct FogFrameLight_0
{
    float3 eye_0;
    float3 worldOffset_0;
    float3 sunIlluminance_0;
    float3 ambient_0;
    bool indirect_0;
    bool lamps_0;
    float froxelHalfWidth_0;
};

FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_15)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S114 = point_0 + frame_0->worldOffset_0;
    FogMediumSample_0 _S115 = fogSampleMedium_0(_S114, column_1->cosToSun_0, kernelContext_15);
    float _S116 = fogShadowVisibility_0(point_0, kernelContext_15);
    float3 lit_0;
    if(frame_0->indirect_0)
    {
        float3 _S117 = fogIndirectAt_0(_S114, kernelContext_15);
        lit_0 = _S117;
    }
    else
    {
        lit_0 = frame_0->ambient_0;
    }
    *unlit_0 = _S115.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S116)  + _S115.scattering_0 * lit_0 + _S115.emission_0;
    return _S115;
}

struct ClusterGrid_0
{
    uint3 dimensions_0;
    uint maxLightsPerCluster_0;
    float nearPlane_0;
    float farPlane_0;
    float sliceScale_0;
    float sliceBias_0;
};

uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{
    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}

uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}

bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_2, KernelContext_0 thread* kernelContext_16)
{
    float4 _S118 = fogWord_0(130U, kernelContext_16);
    float4 _S119 = fogWord_0(131U, kernelContext_16);
    float4 _S120 = fogWord_0(132U, kernelContext_16);
    float4 _S121 = fogWord_0(133U, kernelContext_16);
    thread ClusterGrid_0 grid_2;
    uint3 _S122 = uint3(_S119.xyz);
    (&grid_2)->dimensions_0 = _S122;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S118.z);
    (&grid_2)->nearPlane_0 = _S120.x;
    (&grid_2)->farPlane_0 = _S120.y;
    (&grid_2)->sliceScale_0 = _S120.z;
    (&grid_2)->sliceBias_0 = _S120.w;
    *first_0 = 0U;
    *count_2 = 0U;
    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S119.xy), _S122.xy - uint2(1U) );
    thread ClusterGrid_0 _S123 = grid_2;
    uint _S124 = clusterSliceOf_0(&_S123, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S124);
    thread ClusterGrid_0 _S125 = grid_2;
    uint _S126 = clusterIndexOf_0(&_S125, coord_1);
    uint header_0 = _S126 * uint(_S118.w);
    if(header_0 >= uint(_S121.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_16->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S127 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));
    *count_2 = _S127;
    bool _S128;
    if(_S127 > 0U)
    {
        _S128 = (*first_0) < uint(_S121.y);
    }
    else
    {
        _S128 = false;
    }
    return _S128;
}

)cy_msl"
    R"cy_msl(float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{
    float2 _S129 = lamp_0->spotScaleBias_0;
    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S129.y);
    }
    return saturate(0.5 + (cosine_0 - (0.5 - _S129.y) / scale_0) / blur_0);
}

float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);
    float _S130 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S131 = max(length_0, 0.00009999999747379);
    float _S132 = _S130 * _S131;
    return atan2(_S132, _S130 * _S130 + (-0.5 * _S131 - along_1) * (0.5 * _S131 - along_1)) / _S132;
}

float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_17)
{
    int3 _S133 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));
    float _S134;
    if(reference_2 >= ((kernelContext_17->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S133)).xy), uint(((_S133)).z)).x))
    {
        _S134 = 1.0;
    }
    else
    {
        _S134 = 0.0;
    }
    return _S134;
}

float fogLampLit_1(float reference_3, float2 texel_2, float4 tile_2, KernelContext_0 thread* kernelContext_18)
{
    int3 _S135 = int3(int2(tile_2.xy + clamp(texel_2, float2(0.0) , float2((tile_2.z - 1.0)) )), int(0));
    float _S136;
    if(reference_3 >= ((kernelContext_18->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S135)).xy), uint(((_S135)).z)).x))
    {
        _S136 = 1.0;
    }
    else
    {
        _S136 = 0.0;
    }
    return _S136;
}

float fogLampVisibility_0(uint slot_0, float3 relative_3, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_19)
{
    float4 _S137 = fogWord_1(130U, kernelContext_19);
    if(slot_0 >= (min(uint(_S137.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;
    float4 _S138 = fogWord_1(base_1 + 4U, kernelContext_19);
    float4 p_1 = float4(relative_3 + toLamp_0 * float3((_S138.w / max(distance_1, 0.00009999999747379))) , 1.0);
    float4 _S139 = fogWord_1(base_1, kernelContext_19);
    float _S140 = dot(_S139, p_1);
    float4 _S141 = fogWord_1(base_1 + 1U, kernelContext_19);
    float _S142 = dot(_S141, p_1);
    float4 _S143 = fogWord_1(base_1 + 2U, kernelContext_19);
    float _S144 = dot(_S143, p_1);
    float4 _S145 = fogWord_1(base_1 + 3U, kernelContext_19);
    float _S146 = dot(_S145, p_1);
    if(_S146 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S140, _S142) / float2(_S146) ;
    float _S147 = uv_2.x;
    bool _S148;
    if(_S147 < 0.0)
    {
        _S148 = true;
    }
    else
    {
        _S148 = _S147 > 1.0;
    }
    if(_S148)
    {
        _S148 = true;
    }
    else
    {
        _S148 = (uv_2.y) < 0.0;
    }
    if(_S148)
    {
        _S148 = true;
    }
    else
    {
        _S148 = (uv_2.y) > 1.0;
    }
    if(_S148)
    {
        return 1.0;
    }
    float reference_4 = _S144 / _S146;
    float2 t_4 = uv_2 * float2(_S138.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;
    float _S149 = fogLampLit_1(reference_4, f_1, _S138, kernelContext_19);
    float _S150 = fogLampLit_1(reference_4, f_1 + float2(1.0, 0.0), _S138, kernelContext_19);
    float _S151 = a_1.x;
    float top_1 = mix(_S149, _S150, _S151);
    float _S152 = fogLampLit_1(reference_4, f_1 + float2(0.0, 1.0), _S138, kernelContext_19);
    float _S153 = fogLampLit_1(reference_4, f_1 + float2(1.0, 1.0), _S138, kernelContext_19);
    return mix(top_1, mix(_S152, _S153, _S151), a_1.y);
}

float4 fogPointFace_0(float3 from_0)
{
    float3 size_3 = abs(from_0);
    float _S154 = size_3.x;
    float _S155 = size_3.y;
    bool _S156;
    if(_S154 >= _S155)
    {
        _S156 = _S154 >= (size_3.z);
    }
    else
    {
        _S156 = false;
    }
    float4 _S157;
    if(_S156)
    {
        if((from_0.x) >= 0.0)
        {
            _S157 = float4(- from_0.z, from_0.y, _S154, 0.0);
        }
        else
        {
            _S157 = float4(from_0.z, from_0.y, _S154, 1.0);
        }
        return _S157;
    }
    float _S158 = size_3.z;
    if(_S155 >= _S158)
    {
        if((from_0.y) >= 0.0)
        {
            _S157 = float4(- from_0.x, from_0.z, _S155, 2.0);
        }
        else
        {
            _S157 = float4(from_0.x, from_0.z, _S155, 3.0);
        }
        return _S157;
    }
    if((from_0.z) >= 0.0)
    {
        _S157 = float4(from_0.x, from_0.y, _S158, 4.0);
    }
    else
    {
        _S157 = float4(- from_0.x, from_0.y, _S158, 5.0);
    }
    return _S157;
}

float fogPointVisibility_0(const Light_0 thread* lamp_1, float3 toLamp_1, float distance_2, KernelContext_0 thread* kernelContext_20)
{
    uint _S159 = lamp_1->shapeWord_0;
    float4 _S160 = fogWord_0(133U, kernelContext_20);
    if(_S159 >= (min(uint(_S160.z), 32U)))
    {
        return 1.0;
    }
    float4 _S161 = fogWord_0(174U + _S159, kernelContext_20);
    float4 face_0 = fogPointFace_0(- toLamp_1 * float3((1.0 - 0.05000000074505806 / max(distance_2, 0.00009999999747379))) );
    float _S162 = _S161.z;
    bool _S163;
    if(_S162 == 0.0)
    {
        _S163 = true;
    }
    else
    {
        _S163 = distance_2 <= 0.05000000074505806;
    }
    if(_S163)
    {
        _S163 = true;
    }
    else
    {
        _S163 = (face_0.z) <= 0.10000000149011612;
    }
    if(_S163)
    {
        return 1.0;
    }
    float _S164 = face_0.z;
    float reference_5 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612) * (lamp_1->range_0 / _S164 - 1.0);
    float2 place_1 = face_0.xy * float2((0.921875 / _S164)) ;
    float2 _S165 = float2(0.5) ;
    float2 _S166 = float2(_S162) ;
    float2 t_5 = (float2(place_1.x, - place_1.y) * _S165 + _S165) * _S166 - _S165;
    float2 f_2 = floor(t_5);
    float2 a_2 = t_5 - f_2;
    float index_7 = face_0.w;
    float row_0;
    if(index_7 >= 3.0)
    {
        row_0 = 1.0;
    }
    else
    {
        row_0 = 0.0;
    }
    float4 tile_3 = float4(_S161.xy + float2(index_7 - 3.0 * row_0, row_0) * _S166, _S162, 0.0);
    float _S167 = fogLampLit_0(reference_5, f_2, tile_3, kernelContext_20);
    float _S168 = fogLampLit_0(reference_5, f_2 + float2(1.0, 0.0), tile_3, kernelContext_20);
    float _S169 = a_2.x;
    float top_2 = mix(_S167, _S168, _S169);
    float _S170 = fogLampLit_0(reference_5, f_2 + float2(0.0, 1.0), tile_3, kernelContext_20);
    float _S171 = fogLampLit_0(reference_5, f_2 + float2(1.0, 1.0), tile_3, kernelContext_20);
    return mix(1.0, mix(top_2, mix(_S170, _S171, _S169), a_2.y), _S161.w);
}

float3 fogLampAt_0(const Light_0 thread* lamp_2, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_21)
{
    uint _S172 = lamp_2->kind_0;
    bool _S173 = (lamp_2->kind_0) == 2U;
    bool cone_0;
    if(_S173)
    {
        cone_0 = true;
    }
    else
    {
        cone_0 = _S172 == 3U;
    }
    bool _S174;
    if(!cone_0)
    {
        _S174 = _S172 != 1U;
    }
    else
    {
        _S174 = false;
    }
    if(_S174)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_2->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_2 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_2->range_0 * lamp_2->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_4 = window_0 * window_0;
    float shape_5;
    if(cone_0)
    {
        float _S175 = fogConeEdge_0(lamp_2, - dot(toLamp_2, lamp_2->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));
        if(_S173)
        {
            shape_5 = _S175 * _S175;
        }
        else
        {
            shape_5 = _S175;
        }
        shape_5 = shape_4 * shape_5;
    }
    else
    {
        shape_5 = shape_4;
    }
    if(shape_5 <= 0.0)
    {
        return float3(0.0) ;
    }
    float _S176 = lamp_2->intensity_0 * shape_5 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_2));
    if(cone_0)
    {
        float _S177 = fogLampVisibility_0(lamp_2->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_21);
        shape_5 = _S177;
    }
    else
    {
        float _S178 = fogPointVisibility_0(lamp_2, towards_1, sqrt(squared_1), kernelContext_21);
        shape_5 = _S178;
    }
    return lamp_2->color_0 * float3((_S176 * shape_5)) ;
}

float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, bool thread* close_0, KernelContext_0 thread* kernelContext_22)
{
    thread uint first_1 = 0U;
    thread uint count_3 = 0U;
    float _S179 = medium_1->scattered_0;
    bool _S180;
    if((medium_1->scattered_0) <= 0.0)
    {
        _S180 = true;
    }
    else
    {
        bool _S181 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_3, kernelContext_22);
        _S180 = !_S181;
    }
    if(_S180)
    {
        return float3(0.0) ;
    }
    float _S182 = medium_1->scatteredAnisotropy_0 / max(_S179, 9.99999971718068537e-10);
    float4 _S183 = fogWord_0(130U, kernelContext_22);
    uint _S184 = uint(_S183.x);
    float4 _S185 = fogWord_0(133U, kernelContext_22);
    uint _S186 = uint(_S185.y);
    float3 _S187 = float3(0.0) ;
    uint entry_1 = 0U;
    float3 arriving_0 = _S187;
    for(;;)
    {
        if(entry_1 < 64U)
        {
        }
        else
        {
            break;
        }
        if(entry_1 >= count_3)
        {
            _S180 = true;
        }
        else
        {
            _S180 = (first_1 + entry_1) >= _S186;
        }
        if(_S180)
        {
            break;
        }
        uint index_8 = kernelContext_22->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_8 < _S184)
        {
            Light_0 lamp_3 = kernelContext_22->cyFogSet_0->lights_0[index_8];
            thread Light_0 _S188 = lamp_3;
            float3 _S189 = fogLampAt_0(&_S188, middle_1, direction_4, length_2, radius_2, _S182, across_2, kernelContext_22);
            float3 arriving_1 = arriving_0 + _S189;
            float reach_1 = length_2 + 16.0 * radius_2;
            bool _S190;
            if(*close_0)
            {
                _S190 = true;
            }
            else
            {
                if((lamp_3.kind_0) != 1U)
                {
                    _S190 = (distance(lamp_3.positionRelativeToCamera_0, middle_1)) < reach_1;
                }
                else
                {
                    _S190 = false;
                }
            }
            *close_0 = _S190;
            arriving_0 = arriving_1;
        }
        entry_1 = entry_1 + 1U;
    }
    return medium_1->scattering_0 * arriving_0;
}

)cy_msl"
    R"cy_msl(struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};

FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_3, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_23)
{
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {
        float3 _S191 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_3, &(&sample_2)->close_1, kernelContext_23);
        (&sample_2)->source_0 = (&sample_2)->source_0 + _S191;
    }
    return sample_2;
}

float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{
    float _S192 = 0.5 * sample_3->source_0.y;
    return float3(sample_3->source_0.x + _S192, sample_3->source_0.z + _S192, sample_3->extinction_2);
}

float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);
    bool _S193;
    if(ratio_0 >= 0.25)
    {
        _S193 = ratio_0 <= 4.0;
    }
    else
    {
        _S193 = false;
    }
    float _S194;
    if(_S193)
    {
        _S194 = ratio_0;
    }
    else
    {
        _S194 = 0.0;
    }
    return _S194;
}

float fogHistoryChange_0(float2 now_1, float2 before_1)
{
    float2 change_0 = abs(now_1 - before_1) / max(max(now_1, before_1), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}

float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {
        float _S195;
        if(still_0)
        {
            _S195 = 256.0;
        }
        else
        {
            _S195 = 10.0;
        }
        return _S195;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 10.0);
}

FogLitSample_0 fogResolve_0(uint3 froxel_3, const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_6, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_24)
{
    float at_1;
    float over_0;
    float _S196 = max(farDepth_0 - nearDepth_0, 0.0);
    float length_3 = _S196 / column_3->forwardCosine_0;
    float start_0 = nearDepth_0 / column_3->forwardCosine_0;
    float _S197 = 0.5 * length_3;
    float middle_2 = start_0 + _S197;
    float width_0 = middle_2 * frame_2->froxelHalfWidth_0;
    float3 _S198 = frame_2->eye_0;
    float3 _S199 = column_3->direction_1;
    FogKept_0 _S200 = fogKept_0(froxel_3, frame_2->eye_0 + column_3->direction_1 * float3((middleDepth_0 / column_3->forwardCosine_0)) , shape_6, kernelContext_24);
    thread FogKept_0 kept_1 = _S200;
    bool _S201 = fogLampChanged_0(_S198 + _S199 * float3(middle_2) , width_0 + _S197, kernelContext_24);
    bool some_0;
    if(((&kept_1)->count_0) > 0.0)
    {
        some_0 = !_S201;
    }
    else
    {
        some_0 = false;
    }
    float4 _S202 = fogHistoryWord_0(4U, kernelContext_24);
    float3 _S203 = _S202.xyz;
    float4 _S204 = float4(0.0) ;
    uint samples_0;
    if(some_0)
    {
        samples_0 = 1U;
    }
    else
    {
        samples_0 = steps_0;
    }
    float3 _S205 = float3(0.0) ;
    thread float3 unlit_2 = _S205;
    FogMediumSample_0 medium_3;
    FogLitSample_0 probe_1;
    uint last_0 = samples_0;
    bool close_2 = false;
    uint index_9 = 0U;
    float4 mean_1 = _S204;
    for(;;)
    {
        if(index_9 <= last_0)
        {
        }
        else
        {
            break;
        }
        float _S206 = max(width_0, _S197);
        float across_4;
        FogColumn_0 along_3;
        if(index_9 > 0U)
        {
            float order_0 = float(index_9 - 1U);
            float _S207 = float(samples_0);
            float over_1 = length_3 / _S207;
            float _S208 = start_0 + (order_0 + 0.5) * over_1;
            if(close_2)
            {
                float3 place_2 = fract(_S203 + float3(order_0)  * float3(0.81917250156402588, 0.67104357481002808, 0.54970049858093262));
                float2 _S209 = float2(froxel_3.xy) + place_2.xy;
                float4 _S210 = fogWord_0(0U, kernelContext_24);
                float4 _S211 = fogWord_0(1U, kernelContext_24);
                float4 _S212 = fogWord_0(2U, kernelContext_24);
                FogColumn_0 _S213 = fogColumn_0(_S209, _S210, _S211, _S212, shape_6, kernelContext_24);
                float whole_0 = _S196 / _S213.forwardCosine_0;
                float _S214 = nearDepth_0 / _S213.forwardCosine_0 + place_2.z * whole_0;
                float _S215 = whole_0 / _S207;
                along_3 = _S213;
                at_1 = _S214;
                over_0 = _S215;
            }
            else
            {
                if(some_0)
                {
                    float whole_1 = _S196 / moved_1->forwardCosine_0;
                    float _S216 = nearDepth_0 / moved_1->forwardCosine_0 + (order_0 + _S203.z) * whole_1 / _S207;
                    float _S217 = whole_1 / float(steps_0);
                    along_3 = *moved_1;
                    at_1 = _S216;
                    over_0 = _S217;
                }
                else
                {
                    along_3 = *column_3;
                    at_1 = _S208;
                    over_0 = over_1;
                }
            }
            across_4 = width_0;
        }
        else
        {
            along_3 = *column_3;
            at_1 = middle_2;
            over_0 = length_3;
            across_4 = _S206;
        }
        bool _S218;
        if(!close_2)
        {
            _S218 = true;
        }
        else
        {
            _S218 = index_9 > samples_0;
        }
        if(_S218)
        {
            thread FogColumn_0 _S219 = along_3;
            FogMediumSample_0 _S220 = fogMediumAt_0(frame_2, &_S219, at_1, &unlit_2, kernelContext_24);
            medium_3 = _S220;
        }
        thread FogColumn_0 _S221 = along_3;
        thread FogMediumSample_0 _S222 = medium_3;
        FogLitSample_0 _S223 = fogLitBy_0(frame_2, &_S221, at_1, over_0, across_4, &_S222, unlit_2, kernelContext_24);
        if(index_9 == 0U)
        {
            uint samples_1;
            if(_S223.close_1)
            {
                samples_1 = 18U;
            }
            else
            {
                samples_1 = samples_0;
            }
            last_0 = samples_1;
            samples_0 = samples_1;
            close_2 = _S223.close_1;
            probe_1 = _S223;
        }
        else
        {
            mean_1 = mean_1 + float4(_S223.source_0, _S223.extinction_2) / float4(float(samples_0)) ;
        }
        index_9 = index_9 + 1U;
    }
    thread FogLitSample_0 _S224 = probe_1;
    float3 _S225 = fogProbeOf_0(&_S224);
    if(_S201)
    {
        at_1 = 1.0;
    }
    else
    {
        at_1 = 0.0;
    }
    float3 probed_0;
    if(some_0)
    {
        float3 before_2 = (&kept_1)->probe_0;
        float _S226 = fogHistoryThicker_0(_S225.z, (&kept_1)->probe_0.z);
        (&kept_1)->mean_0 = (&kept_1)->mean_0 * float4(_S226) ;
        if(_S226 <= 0.0)
        {
            at_1 = 1.0;
        }
        else
        {
            at_1 = fogHistoryChange_0(_S225.xy, before_2.xy * float2(_S226) );
        }
        float _S227 = max(at_1, *nearer_0);
        float gone_0 = saturate((_S227 - 0.02999999932944775) / 0.11999999731779099);
        float _S228 = fogHistoryFrames_0(_S227, true);
        float4 _S229 = fogHistoryWord_0(5U, kernelContext_24);
        float _S230 = min((&kept_1)->count_0, min(_S228, _S229.z) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S231 = mix(mix((&kept_1)->mean_0, mean_1, float4((1.0 / _S230)) ), float4(probe_1.source_0, probe_1.extinction_2), float4(gone_0) );
        if(_S226 == 1.0)
        {
            some_0 = _S227 <= 0.00150000001303852;
        }
        else
        {
            some_0 = false;
        }
        if(some_0)
        {
            probed_0 = (&kept_1)->probe_0;
        }
        else
        {
            probed_0 = _S225;
        }
        over_0 = _S230;
        mean_1 = _S231;
    }
    else
    {
        probed_0 = _S225;
        over_0 = 1.0;
    }
    *nearer_0 = at_1;
    uint2 texel_3 = uint2(froxel_3.x, froxel_3.z * uint(shape_6.y) + froxel_3.y);
    kernelContext_24->cyFogSet_0->nextMean_0.write(sqrt(max(mean_1, _S204)),texel_3);
    kernelContext_24->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(probed_0, _S205)), over_0),texel_3);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_1.xyz;
    (&resolved_0)->extinction_2 = mean_1.w;
    (&resolved_0)->close_1 = close_2;
    return resolved_0;
}

[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{
    thread KernelContext_0 kernelContext_25;
    (&kernelContext_25)->cyFogSet_0 = cyFogSet_1;
    float4 _S232 = fogWord_0(0U, &kernelContext_25);
    float4 _S233 = fogWord_0(1U, &kernelContext_25);
    float4 _S234 = fogWord_0(2U, &kernelContext_25);
    float4 _S235 = fogWord_0(3U, &kernelContext_25);
    float4 _S236 = fogWord_0(4U, &kernelContext_25);
    uint width_1 = uint(_S235.x);
    uint height_2 = uint(_S235.y);
    float _S237 = _S235.z;
    uint _S238 = uint(_S237);
    uint _S239 = id_0.x;
    bool _S240;
    if(_S239 == 0U)
    {
        _S240 = (id_0.y) == 0U;
    }
    else
    {
        _S240 = false;
    }
    uint slice_1;
    if(_S240)
    {
        slice_1 = 0U;
        for(;;)
        {
            if(slice_1 < 6U)
            {
            }
            else
            {
                break;
            }
            uint2 _S241 = uint2(slice_1, 0U);
            float4 _S242 = fogWord_0(slice_1, &kernelContext_25);
            (&kernelContext_25)->cyFogSet_0->output_0.write(_S242,_S241);
            slice_1 = slice_1 + 1U;
        }
    }
    if(_S239 >= width_1)
    {
        _S240 = true;
    }
    else
    {
        _S240 = (id_0.y) >= height_2;
    }
    if(_S240)
    {
        return;
    }
    uint2 _S243 = id_0.xy;
    float2 _S244 = float2(_S243);
    FogColumn_0 _S245 = fogColumn_0(_S244 + float2(0.5) , _S232, _S233, _S234, _S235, &kernelContext_25);
    thread FogFrameLight_0 frame_3;
    float4 _S246 = fogWord_0(5U, &kernelContext_25);
    (&frame_3)->eye_0 = _S246.xyz;
    float4 _S247 = fogWord_0(6U, &kernelContext_25);
    (&frame_3)->worldOffset_0 = _S247.xyz;
    float4 _S248 = fogWord_0(8U, &kernelContext_25);
    (&frame_3)->sunIlluminance_0 = _S248.xyz;
    float4 _S249 = fogWord_0(9U, &kernelContext_25);
    (&frame_3)->ambient_0 = _S249.xyz;
    float4 _S250 = fogWord_0(9U, &kernelContext_25);
    (&frame_3)->indirect_0 = (_S250.w) > 0.5;
    float4 _S251 = fogWord_0(8U, &kernelContext_25);
    (&frame_3)->lamps_0 = (_S251.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S233.w / float(width_1);
    uint _S252 = max(uint(_S236.z), 1U);
    float4 _S253 = fogHistoryWord_0(4U, &kernelContext_25);
    FogColumn_0 _S254 = fogColumn_0(_S244 + _S253.xy, _S232, _S233, _S234, _S235, &kernelContext_25);
    thread float nearer_1 = 0.0;
    float3 _S255 = float3(0.0) ;
    float previous_0 = 0.0;
    float nearDepth_1 = 0.0;
    slice_1 = 0U;
    float carried_0 = 1.0;
    float3 scattered_2 = _S255;
    for(;;)
    {
        if(slice_1 < _S238)
        {
        }
        else
        {
            break;
        }
        float _S256 = fogSliceDepth_0(_S235, _S236, slice_1);
        float distance_3 = _S256 / _S245.forwardCosine_0;
        float _S257 = max(distance_3 - previous_0, 0.0);
        uint sub_0 = 0U;
        for(;;)
        {
            if(sub_0 < 1U)
            {
            }
            else
            {
                break;
            }
            float middleDepth_1 = mix(_S236.x, _S236.y, pow((float(slice_1) + 0.5) / _S237, max(_S235.w, 1.0)));
            uint3 _S258 = uint3(_S243, slice_1);
            thread FogFrameLight_0 _S259 = frame_3;
            thread FogColumn_0 _S260 = _S245;
            thread FogColumn_0 _S261 = _S254;
            FogLitSample_0 _S262 = fogResolve_0(_S258, &_S259, &_S260, &_S261, nearDepth_1, _S256, middleDepth_1, _S235, _S252, &nearer_1, &kernelContext_25);
            float extinction_3 = max(_S262.extinction_2, 0.0) * _S257;
            float sliceTransmittance_0 = exp(- extinction_3);
            float integrated_0;
            if(extinction_3 > 9.99999997475242708e-07)
            {
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S262.extinction_2, 9.99999997475242708e-07);
            }
            else
            {
                integrated_0 = _S257;
            }
            float3 scattered_3 = scattered_2 + _S262.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;
            uint sub_1 = sub_0 + 1U;
            nearDepth_1 = _S256;
            sub_0 = sub_1;
            carried_0 = carried_1;
            scattered_2 = scattered_3;
        }
        uint row_1 = 1U + slice_1 * height_2 + id_0.y;
        (&kernelContext_25)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S239, row_1));
        (&kernelContext_25)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S239, row_1));
        uint slice_2 = slice_1 + 1U;
        previous_0 = distance_3;
        slice_1 = slice_2;
    }
    return;
}

)cy_msl";

/// volumetric_fog_moving.metal, 60089 bytes.
inline constexpr char kVolumetricFogMovingMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;
struct Light_0
{
    packed_float3 positionRelativeToCamera_0;
    float range_0;
    packed_float3 direction_0;
    float intensity_0;
    packed_float3 color_0;
    uint kind_0;
    float2 spotScaleBias_0;
    uint shapeWord_0;
    uint layerMask_0;
};

struct CyFogSet_default_0
{
    texture2d<float, access::sample> shadowMap_0;
    float4 device* words_0;
    texture2d<float, access::read_write> output_0;
    texture2d<float, access::sample> lampShadows_0;
    Light_0 device* lights_0;
    uint2 device* clusterHeaders_0;
    uint device* clusterIndices_0;
    texture2d<float, access::sample> previousMean_0;
    texture2d<float, access::sample> previousProbe_0;
    texture2d<float, access::read_write> nextMean_0;
    texture2d<float, access::read_write> nextProbe_0;
};

struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};

float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}

float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}

struct FogColumn_0
{
    float2 ndc_0;
    float3 direction_1;
    float forwardCosine_0;
    float cosToSun_0;
};

FogColumn_0 fogColumn_0(float2 cell_0, float4 forward_0, float4 right_0, float4 up_0, float4 shape_0, KernelContext_0 thread* kernelContext_2)
{
    float ndcX_0 = cell_0.x / float(uint(shape_0.x)) * 2.0 - 1.0;
    float ndcY_0 = cell_0.y / float(uint(shape_0.y)) * 2.0 - 1.0;
    thread FogColumn_0 column_0;
    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);
    float3 _S1 = forward_0.xyz;
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );
    (&column_0)->direction_1 = _S2;
    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}

float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{
    float4 _S4 = fogWord_1(206U + index_2, kernelContext_3);
    return _S4;
}

float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{
    float4 _S5 = fogWord_1(206U + index_3, kernelContext_4);
    return _S5;
}

float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}

bool fogHistoryCoordinate_0(float3 relative_0, float4 shape_2, float3 thread* coordinate_0, KernelContext_0 thread* kernelContext_5)
{
    float4 _S7 = fogHistoryWord_1(0U, kernelContext_5);
    float4 _S8 = fogHistoryWord_1(1U, kernelContext_5);
    float4 _S9 = fogHistoryWord_1(2U, kernelContext_5);
    float4 _S10 = fogHistoryWord_1(5U, kernelContext_5);
    float4 _S11 = fogHistoryWord_1(3U, kernelContext_5);
    float3 offset_0 = relative_0 + _S11.xyz;
    float depth_0 = dot(offset_0, _S7.xyz);
    float3 _S12 = float3(0.0) ;
    *coordinate_0 = _S12;
    float _S13 = _S10.x;
    bool _S14;
    if(depth_0 <= _S13)
    {
        _S14 = true;
    }
    else
    {
        _S14 = depth_0 >= (_S10.y);
    }
    if(_S14)
    {
        return false;
    }
    float _S15 = dot(offset_0, _S8.xyz) / (depth_0 * _S8.w) * 0.5 + 0.5;
    float _S16 = dot(offset_0, _S9.xyz) / (depth_0 * _S9.w) * 0.5 + 0.5;
    float2 uv_0 = float2(_S15, _S16);
    if(_S15 < 0.0)
    {
        _S14 = true;
    }
    else
    {
        _S14 = _S15 > 1.0;
    }
    if(_S14)
    {
        _S14 = true;
    }
    else
    {
        _S14 = _S16 < 0.0;
    }
    if(_S14)
    {
        _S14 = true;
    }
    else
    {
        _S14 = _S16 > 1.0;
    }
    if(_S14)
    {
        return false;
    }
    *coordinate_0 = clamp(float3(uv_0 * shape_2.xy, pow((depth_0 - _S13) / max(_S10.y - _S13, 9.99999997475242708e-07), 1.0 / shape_2.w) * shape_2.z) - float3(0.5) , _S12, shape_2.xyz - float3(1.0) );
    return true;
}

float4 fogKeptMean_0(int3 froxel_0, int height_0, KernelContext_0 thread* kernelContext_6)
{
    int3 _S17 = int3(froxel_0.x, froxel_0.z * height_0 + froxel_0.y, int(0));
    float4 stored_0 = ((kernelContext_6->cyFogSet_0->previousMean_0).read(vec<uint,2>(((_S17)).xy), uint(((_S17)).z)));
    return stored_0 * stored_0;
}

float4 fogKeptProbe_0(int3 froxel_1, int height_1, KernelContext_0 thread* kernelContext_7)
{
    int3 _S18 = int3(froxel_1.x, froxel_1.z * height_1 + froxel_1.y, int(0));
    float4 stored_1 = ((kernelContext_7->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((_S18)).xy), uint(((_S18)).z)));
    float3 _S19 = stored_1.xyz;
    return float4(_S19 * _S19, stored_1.w);
}

float4 fogKeptBent_0(const array<float4, int(8)> thread* near_0, int3 low_0, float3 t_0, int3 size_0, KernelContext_0 thread* kernelContext_8)
{
    float3 _S20 = float3(1.0)  - t_0;
    float3 _S21 = float3(0.5)  * t_0 * _S20;
    float4 _S22 = float4(0.0) ;
    uint corner_0 = 0U;
    float4 bent_0 = _S22;
    for(;;)
    {
        if(corner_0 < 8U)
        {
        }
        else
        {
            break;
        }
        int3 side_0 = int3(int(corner_0 & 1U), int((corner_0 >> 1U) & 1U), int(corner_0 >> 2U));
        float3 _S23 = mix(_S20, t_0, float3(side_0));
        uint axis_0 = 0U;
        for(;;)
        {
            if(axis_0 < 3U)
            {
            }
            else
            {
                break;
            }
            thread int3 place_0 = low_0 + side_0;
            int _S24;
            if((side_0[axis_0]) == int(1))
            {
                _S24 = int(1);
            }
            else
            {
                _S24 = int(-1);
            }
            place_0[axis_0] = place_0[axis_0] + _S24;
            float4 _S25 = fogKeptMean_0(clamp(place_0, int3(int(0)) , size_0 - int3(int(1)) ), size_0.y, kernelContext_8);
            float4 bent_1 = bent_0 + (_S25 - float4(2.0)  * (*near_0)[corner_0] + (*near_0)[corner_0 ^ (1U << axis_0)]) * float4((_S23.x * _S23.y * _S23.z * _S21[axis_0])) ;
            axis_0 = axis_0 + 1U;
            bent_0 = bent_1;
        }
        corner_0 = corner_0 + 1U;
    }
    return bent_0;
}

struct FogKept_0
{
    float4 mean_0;
    float3 probe_0;
    float count_0;
    float3 nearest_0;
    int3 place_1;
    float2 brightest_0;
    bool even_0;
};

FogKept_0 fogKept_0(uint3 froxel_2, float3 relative_1, float4 shape_3, KernelContext_0 thread* kernelContext_9)
{
    thread FogKept_0 kept_0;
    float4 _S26 = float4(0.0) ;
    (&kept_0)->mean_0 = _S26;
    float3 _S27 = float3(0.0) ;
    (&kept_0)->probe_0 = _S27;
    (&kept_0)->count_0 = 0.0;
    (&kept_0)->nearest_0 = _S27;
    (&kept_0)->place_1 = int3(froxel_2);
    (&kept_0)->brightest_0 = float2(0.0) ;
    (&kept_0)->even_0 = false;
    thread float3 coordinate_1;
    float4 _S28 = fogHistoryWord_0(0U, kernelContext_9);
    bool _S29;
    if((_S28.w) < 0.5)
    {
        _S29 = true;
    }
    else
    {
        bool _S30 = fogHistoryCoordinate_0(relative_1, shape_3, &coordinate_1, kernelContext_9);
        _S29 = !_S30;
    }
    if(_S29)
    {
        return kept_0;
    }
    int3 _S31 = int3(shape_3.xyz);
    int3 _S32 = int3(coordinate_1);
    float3 t_1 = coordinate_1 - float3(_S32);
    thread array<float4, int(8)> near_1;
    float3 _S33 = float3(1.00000001504746622e+30) ;
    float4 least_0 = float4(1.00000001504746622e+30) ;
    float4 greatest_0 = _S26;
    float3 dimmest_0 = _S33;
    float3 lightest_0 = _S27;
    float most_0 = -1.0;
    uint corner_1 = 0U;
    for(;;)
    {
        if(corner_1 < 8U)
        {
        }
        else
        {
            break;
        }
        int3 step_0 = int3(int(corner_1 & 1U), int((corner_1 >> 1U) & 1U), int(corner_1 >> 2U));
        int3 place_2 = min(_S32 + step_0, _S31 - int3(int(1)) );
        int _S34 = _S31.y;
        float4 _S35 = fogKeptMean_0(place_2, _S34, kernelContext_9);
        float4 _S36 = fogKeptProbe_0(place_2, _S34, kernelContext_9);
        float3 share_0 = mix(float3(1.0)  - t_1, t_1, float3(step_0));
        float weight_0 = share_0.x * share_0.y * share_0.z;
        near_1[corner_1] = _S35;
        (&kept_0)->mean_0 = (&kept_0)->mean_0 + _S35 * float4(weight_0) ;
        float3 _S37 = _S36.xyz;
        (&kept_0)->probe_0 = (&kept_0)->probe_0 + _S37 * float3(weight_0) ;
        (&kept_0)->count_0 = (&kept_0)->count_0 + _S36.w * weight_0;
        (&kept_0)->brightest_0 = max((&kept_0)->brightest_0, _S36.xy);
        float4 _S38 = min(least_0, _S35);
        float4 _S39 = max(greatest_0, _S35);
        float3 light_0 = _S35.xyz / float3(max(_S35.w, 9.99999971718068537e-10)) ;
        float3 _S40 = min(dimmest_0, light_0);
        float3 _S41 = max(lightest_0, light_0);
        if(weight_0 > most_0)
        {
            (&kept_0)->nearest_0 = _S37;
            (&kept_0)->place_1 = place_2;
            most_0 = weight_0;
        }
        uint corner_2 = corner_1 + 1U;
        least_0 = _S38;
        greatest_0 = _S39;
        dimmest_0 = _S40;
        lightest_0 = _S41;
        corner_1 = corner_2;
    }
    bool _S42 = all((lightest_0 - dimmest_0) <= (float3(0.05000000074505806)  * lightest_0));
    (&kept_0)->even_0 = _S42;
    if(!_S42)
    {
        thread array<float4, int(8)> _S43 = near_1;
        float4 _S44 = fogKeptBent_0(&_S43, _S32, t_1, _S31, kernelContext_9);
        (&kept_0)->mean_0 = clamp((&kept_0)->mean_0 - _S44, least_0, greatest_0);
    }
    return kept_0;
}

)cy_msl"
    R"cy_msl(bool fogLampChanged_0(float3 relative_2, float across_0, KernelContext_0 thread* kernelContext_10)
{
    float4 _S45 = fogHistoryWord_1(4U, kernelContext_10);
    uint _S46 = min(uint(_S45.w), 16U);
    uint index_4 = 0U;
    for(;;)
    {
        if(index_4 < _S46)
        {
        }
        else
        {
            break;
        }
        uint _S47 = index_4 * 2U;
        float4 _S48 = fogHistoryWord_1(6U + _S47, kernelContext_10);
        float4 _S49 = fogHistoryWord_1(7U + _S47, kernelContext_10);
        float3 away_0 = relative_2 - _S48.xyz;
        float distance_0 = length(away_0);
        bool _S50;
        if(distance_0 <= (_S48.w + across_0))
        {
            _S50 = (dot(away_0, _S49.xyz)) >= (distance_0 * _S49.w - across_0);
        }
        else
        {
            _S50 = false;
        }
        if(_S50)
        {
            return true;
        }
        index_4 = index_4 + 1U;
    }
    return false;
}

float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S51 = q_0.xyz;
    float3 t_2 = cross(_S51, v_0) * float3(2.0) ;
    return v_0 + t_2 * float3(q_0.w)  + cross(_S51, t_2);
}

float fogInsideDistance_0(float shape_4, float3 size_1, float3 local_0)
{
    float _S52 = local_0.x;
    float _S53 = local_0.z;
    float radial_0 = sqrt(_S52 * _S52 + _S53 * _S53);
    if(shape_4 < 0.5)
    {
        return min(size_1.x - abs(_S52), min(size_1.y - abs(local_0.y), size_1.z - abs(_S53)));
    }
    if(shape_4 < 1.5)
    {
        return size_1.x - length(local_0);
    }
    if(shape_4 < 2.5)
    {
        return min(size_1.x - radial_0, size_1.y - abs(local_0.y));
    }
    float _S54 = max(size_1.y, 9.99999997475242708e-07);
    float _S55 = local_0.y;
    return min(min(_S55, _S54 - _S55), size_1.x * (1.0 - _S55 / _S54) - radial_0);
}

uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S56 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;
    thread uint3 v_1 = _S56;
    v_1.x = v_1.x + _S56.y * _S56.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S57 = v_1 ^ (v_1 >> (uint3(16U) ));
    v_1 = _S57;
    v_1.x = v_1.x + _S57.y * _S57.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}

float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_3 = at_0 - cell_1;
    float3 _S58 = t_3 * t_3 * (float3(3.0)  - float3(2.0)  * t_3);
    uint3 _S59 = uint3(int3(cell_1));
    uint corner_3 = 0U;
    float sum_0 = 0.0;
    for(;;)
    {
        if(corner_3 < 8U)
        {
        }
        else
        {
            break;
        }
        uint3 step_1 = uint3(corner_3 & 1U, (corner_3 >> 1U) & 1U, corner_3 >> 2U);
        float3 share_1 = select(float3(1.0)  - _S58, _S58, step_1 != (uint3(0U) ));
        float sum_1 = sum_0 + float((hashPcg3d_0((_S59 + step_1) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_1.x * share_1.y * share_1.z;
        corner_3 = corner_3 + 1U;
        sum_0 = sum_1;
    }
    return sum_0;
}

float fogNoiseFactor_0(float strength_0, float4 noise_0, float3 world_0)
{
    if(strength_0 <= 0.0)
    {
        return 1.0;
    }
    float3 moved_0 = (world_0 - noise_0.xyz) / float3(noise_0.w) ;
    float3 _S60 = float3(moved_0.x, moved_0.y * 2.0, moved_0.z);
    uint octave_0 = 0U;
    float mixed_0 = 0.0;
    for(;;)
    {
        if(octave_0 < 2U)
        {
        }
        else
        {
            break;
        }
        uint _S61 = octave_0 + 1U;
        float mixed_1 = mixed_0 + fogValueNoise_0(_S60 * float3(float(_S61)) ) * (float(2U - octave_0) / 3.0);
        octave_0 = _S61;
        mixed_0 = mixed_1;
    }
    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}

float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}

struct FogMediumSample_0
{
    float extinction_0;
    float3 scattering_0;
    float3 sunScattering_0;
    float3 emission_0;
    float scattered_0;
    float scatteredAnisotropy_0;
};

void fogAddMedium_0(FogMediumSample_0 thread* sample_0, float extinction_1, float3 albedo_0, float g_1, float3 emission_1, float cosToSun_1)
{
    sample_0->emission_0 = sample_0->emission_0 + emission_1;
    if(extinction_1 <= 0.0)
    {
        return;
    }
    float3 scattering_1 = albedo_0 * float3(extinction_1) ;
    sample_0->extinction_0 = sample_0->extinction_0 + extinction_1;
    sample_0->scattering_0 = sample_0->scattering_0 + scattering_1;
    sample_0->sunScattering_0 = sample_0->sunScattering_0 + scattering_1 * float3(fogPhase_0(g_1, cosToSun_1)) ;
    float scattered_1 = (scattering_1.x + scattering_1.y + scattering_1.z) / 3.0;
    sample_0->scattered_0 = sample_0->scattered_0 + scattered_1;
    sample_0->scatteredAnisotropy_0 = sample_0->scatteredAnisotropy_0 + scattered_1 * g_1;
    return;
}

FogMediumSample_0 fogSampleMedium_0(float3 world_1, float cosToSun_2, KernelContext_0 thread* kernelContext_11)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_0 = 0.0;
    float3 _S62 = float3(0.0) ;
    (&sample_1)->scattering_0 = _S62;
    (&sample_1)->sunScattering_0 = _S62;
    (&sample_1)->emission_0 = _S62;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;
    float4 _S63 = fogWord_0(15U, kernelContext_11);
    float4 _S64 = fogWord_0(6U, kernelContext_11);
    uint _S65 = min(uint(_S64.w), 16U);
    float _S66 = _S63.x;
    uint entry_0;
    if(_S66 > 0.0)
    {
        entry_0 = 0U;
    }
    else
    {
        entry_0 = 1U;
    }
    for(;;)
    {
        if(entry_0 <= _S65)
        {
        }
        else
        {
            break;
        }
        thread float4 emission_2 = float4(0.0) ;
        float strength_1;
        float density_0;
        float4 noise_1;
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S67 = max(world_1.y - _S63.y, 0.0);
            float4 _S68 = fogWord_0(16U, kernelContext_11);
            float _S69 = exp(- _S67 / max(_S63.z, 0.00100000004749745));
            float4 _S70 = float4(_S68.xyz, _S66);
            emission_2.w = _S63.w;
            float _S71 = _S68.w;
            float4 _S72 = fogWord_0(17U, kernelContext_11);
            strength_1 = _S71;
            noise_1 = _S72;
            medium_0 = _S70;
            density_0 = _S69;
        }
        else
        {
            uint base_0 = 18U + (entry_0 - 1U) * 7U;
            float4 _S73 = fogWord_0(base_0, kernelContext_11);
            float4 _S74 = fogWord_0(base_0 + 1U, kernelContext_11);
            float4 _S75 = fogWord_0(base_0 + 4U, kernelContext_11);
            float inside_0 = fogInsideDistance_0(_S73.w, _S74.xyz, fogRotate_0(_S75, world_1 - _S73.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;
                continue;
            }
            float _S76 = _S74.w;
            if(_S76 <= 0.0)
            {
                strength_1 = 1.0;
            }
            else
            {
                strength_1 = saturate(inside_0 / _S76);
            }
            float4 _S77 = fogWord_0(base_0 + 2U, kernelContext_11);
            float4 _S78 = fogWord_0(base_0 + 3U, kernelContext_11);
            emission_2 = _S78;
            float4 _S79 = fogWord_0(base_0 + 5U, kernelContext_11);
            float4 _S80 = fogWord_0(base_0 + 6U, kernelContext_11);
            float _S81 = strength_1;
            strength_1 = _S80.x;
            noise_1 = _S79;
            medium_0 = _S77;
            density_0 = _S81;
        }
        float density_1;
        if(strength_1 > 0.0)
        {
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);
        }
        else
        {
            density_1 = density_0;
        }
        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);
        entry_0 = entry_0 + 1U;
    }
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_4, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_12)
{
    int _S82 = extent_0 - int(1);
    int3 _S83 = int3(corner_4 + clamp(texel_0, int2(int(0), int(0)), int2(_S82, _S82)), int(0));
    float _S84;
    if(reference_0 >= ((kernelContext_12->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S83)).xy), uint(((_S83)).z)).x))
    {
        _S84 = 1.0;
    }
    else
    {
        _S84 = 0.0;
    }
    return _S84;
}

float fogMapVisibility_0(uint index_5, uint count_1, float3 place_3, KernelContext_0 thread* kernelContext_13)
{
    float4 _S85 = fogWord_1(245U, kernelContext_13);
    float2 _S86 = _S85.xy;
    float4 _S87 = fogWord_1(14U, kernelContext_13);
    float size_2 = _S87.y;
    float4 _S88 = fogWord_1(14U, kernelContext_13);
    float bias_0 = _S88.x;
    float2 uv_1 = place_3.xy;
    float2 uv_2;
    float2 corner_5;
    float size_3;
    float bias_1;
    if(index_5 < count_1)
    {
        uint _S89 = 2U * index_5;
        float4 _S90 = fogWord_1(246U + _S89, kernelContext_13);
        float4 _S91 = fogWord_1(244U, kernelContext_13);
        float side_1 = _S91.w;
        float _S92 = _S90.x;
        float bias_2 = bias_0 * (size_2 / (side_1 * _S92));
        float4 _S93 = fogWord_1(247U + _S89, kernelContext_13);
        float2 _S94 = _S93.xy;
        uv_2 = uv_1 * float2(_S92)  + _S90.yz;
        size_3 = side_1;
        corner_5 = _S94;
        bias_1 = bias_2;
    }
    else
    {
        uv_2 = uv_1;
        size_3 = size_2;
        corner_5 = _S86;
        bias_1 = bias_0;
    }
    float _S95 = uv_2.x;
    bool _S96;
    if(_S95 < 0.0)
    {
        _S96 = true;
    }
    else
    {
        _S96 = _S95 > 1.0;
    }
    if(_S96)
    {
        _S96 = true;
    }
    else
    {
        _S96 = (uv_2.y) < 0.0;
    }
    if(_S96)
    {
        _S96 = true;
    }
    else
    {
        _S96 = (uv_2.y) > 1.0;
    }
    if(_S96)
    {
        return 1.0;
    }
    float reference_1 = place_3.z + bias_1;
    int extent_1 = int(size_3);
    int2 _S97 = int2(corner_5);
    float2 t_4 = uv_2 * float2(size_3)  - float2(0.5) ;
    float2 f_0 = floor(t_4);
    int2 _S98 = int2(f_0);
    float2 a_0 = t_4 - f_0;
    float _S99 = fogLit_0(reference_1, _S97, _S98, extent_1, kernelContext_13);
    float _S100 = fogLit_0(reference_1, _S97, _S98 + int2(int(1), int(0)), extent_1, kernelContext_13);
    float _S101 = a_0.x;
    float top_0 = mix(_S99, _S100, _S101);
    float _S102 = fogLit_0(reference_1, _S97, _S98 + int2(int(0), int(1)), extent_1, kernelContext_13);
    float _S103 = fogLit_0(reference_1, _S97, _S98 + int2(int(1), int(1)), extent_1, kernelContext_13);
    return mix(top_0, mix(_S102, _S103, _S101), a_0.y);
}

)cy_msl"
    R"cy_msl(float fogShadowVisibility_0(float3 relative_3, KernelContext_0 thread* kernelContext_14)
{
    bool _S104;
    float4 _S105 = fogWord_1(7U, kernelContext_14);
    if((_S105.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_3, 1.0);
    float4 _S106 = fogWord_1(10U, kernelContext_14);
    float _S107 = dot(_S106, p_0);
    float4 _S108 = fogWord_1(11U, kernelContext_14);
    float _S109 = dot(_S108, p_0);
    float4 _S110 = fogWord_1(12U, kernelContext_14);
    float _S111 = dot(_S110, p_0);
    float4 _S112 = fogWord_1(13U, kernelContext_14);
    float _S113 = dot(_S112, p_0);
    if(_S113 <= 0.0)
    {
        return 1.0;
    }
    float3 _S114 = float3(_S107, _S109, _S111) / float3(_S113) ;
    float4 _S115 = fogWord_1(244U, kernelContext_14);
    uint _S116 = min(uint(_S115.x), 4U);
    float away_1 = length(relative_3);
    uint index_6 = 0U;
    for(;;)
    {
        bool _S117 = index_6 < _S116;
        _S104 = _S117;
        bool _S118;
        if(_S117)
        {
            float4 _S119 = fogWord_1(246U + 2U * index_6, kernelContext_14);
            _S118 = away_1 >= (_S119.w);
        }
        else
        {
            _S118 = false;
        }
        if(_S118)
        {
        }
        else
        {
            break;
        }
        index_6 = index_6 + 1U;
    }
    float own_0;
    if(_S104)
    {
        float4 _S120 = fogWord_1(246U + 2U * index_6, kernelContext_14);
        float reach_0 = _S120.w;
        float _S121 = max(reach_0 * _S115.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_1 - (reach_0 - _S121)) / _S121);
        if((index_6 + 1U) == _S116)
        {
            own_0 = _S115.z;
        }
        else
        {
            own_0 = 1.0;
        }
        own_0 = own_1 * own_0;
    }
    else
    {
        own_0 = 1.0;
    }
    uint step_2 = 0U;
    float visible_0 = 0.0;
    for(;;)
    {
        if(step_2 < 2U)
        {
        }
        else
        {
            break;
        }
        float share_2;
        if(step_2 == 0U)
        {
            share_2 = own_0;
        }
        else
        {
            share_2 = 1.0 - own_0;
        }
        if(share_2 > 0.0)
        {
            float _S122 = fogMapVisibility_0(index_6 + step_2, _S116, _S114, kernelContext_14);
            visible_0 = visible_0 + share_2 * _S122;
        }
        step_2 = step_2 + 1U;
    }
    return visible_0;
}

float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_15)
{
    float4 _S123 = fogWord_1(256U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_15);
    return _S123.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_16)
{
    float4 _S124 = fogWord_1(254U, kernelContext_16);
    float4 _S125 = fogWord_1(255U, kernelContext_16);
    float3 _S126 = _S125.xyz;
    float3 coordinate_2 = clamp((world_2 - _S124.xyz) / float3(max(_S124.w, 9.99999997475242708e-07)) , float3(0.0) , _S126 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_2);
    uint3 _S127 = uint3(lowF_0);
    uint3 _S128 = uint3(1U) ;
    uint3 high_0 = min(_S127 + _S128, uint3(_S126) - _S128);
    float3 t_5 = coordinate_2 - lowF_0;
    uint _S129 = _S127.x;
    uint _S130 = _S127.y;
    uint _S131 = _S127.z;
    float3 _S132 = fogIndirectPoint_0(uint3(_S129, _S130, _S131), _S125, kernelContext_16);
    uint _S133 = high_0.x;
    float3 _S134 = fogIndirectPoint_0(uint3(_S133, _S130, _S131), _S125, kernelContext_16);
    uint _S135 = high_0.y;
    float3 _S136 = fogIndirectPoint_0(uint3(_S129, _S135, _S131), _S125, kernelContext_16);
    float3 _S137 = fogIndirectPoint_0(uint3(_S133, _S135, _S131), _S125, kernelContext_16);
    uint _S138 = high_0.z;
    float3 _S139 = fogIndirectPoint_0(uint3(_S129, _S130, _S138), _S125, kernelContext_16);
    float3 _S140 = fogIndirectPoint_0(uint3(_S133, _S130, _S138), _S125, kernelContext_16);
    float3 _S141 = fogIndirectPoint_0(uint3(_S129, _S135, _S138), _S125, kernelContext_16);
    float3 _S142 = fogIndirectPoint_0(uint3(_S133, _S135, _S138), _S125, kernelContext_16);
    float3 _S143 = float3(t_5.x) ;
    float3 x00_0 = _S132 + (_S134 - _S132) * _S143;
    float3 x01_0 = _S139 + (_S140 - _S139) * _S143;
    float3 _S144 = float3(t_5.y) ;
    float3 y0_0 = x00_0 + (_S136 + (_S137 - _S136) * _S143 - x00_0) * _S144;
    return y0_0 + (x01_0 + (_S141 + (_S142 - _S141) * _S143 - x01_0) * _S144 - y0_0) * float3(t_5.z) ;
}

struct FogFrameLight_0
{
    float3 eye_0;
    float3 worldOffset_0;
    float3 sunIlluminance_0;
    float3 ambient_0;
    bool indirect_0;
    bool lamps_0;
    float froxelHalfWidth_0;
};

FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_17)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S145 = point_0 + frame_0->worldOffset_0;
    FogMediumSample_0 _S146 = fogSampleMedium_0(_S145, column_1->cosToSun_0, kernelContext_17);
    float _S147 = fogShadowVisibility_0(point_0, kernelContext_17);
    float3 lit_0;
    if(frame_0->indirect_0)
    {
        float3 _S148 = fogIndirectAt_0(_S145, kernelContext_17);
        lit_0 = _S148;
    }
    else
    {
        lit_0 = frame_0->ambient_0;
    }
    *unlit_0 = _S146.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S147)  + _S146.scattering_0 * lit_0 + _S146.emission_0;
    return _S146;
}

struct ClusterGrid_0
{
    uint3 dimensions_0;
    uint maxLightsPerCluster_0;
    float nearPlane_0;
    float farPlane_0;
    float sliceScale_0;
    float sliceBias_0;
};

uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{
    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}

uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}

bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_2, KernelContext_0 thread* kernelContext_18)
{
    float4 _S149 = fogWord_0(130U, kernelContext_18);
    float4 _S150 = fogWord_0(131U, kernelContext_18);
    float4 _S151 = fogWord_0(132U, kernelContext_18);
    float4 _S152 = fogWord_0(133U, kernelContext_18);
    thread ClusterGrid_0 grid_2;
    uint3 _S153 = uint3(_S150.xyz);
    (&grid_2)->dimensions_0 = _S153;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S149.z);
    (&grid_2)->nearPlane_0 = _S151.x;
    (&grid_2)->farPlane_0 = _S151.y;
    (&grid_2)->sliceScale_0 = _S151.z;
    (&grid_2)->sliceBias_0 = _S151.w;
    *first_0 = 0U;
    *count_2 = 0U;
    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S150.xy), _S153.xy - uint2(1U) );
    thread ClusterGrid_0 _S154 = grid_2;
    uint _S155 = clusterSliceOf_0(&_S154, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S155);
    thread ClusterGrid_0 _S156 = grid_2;
    uint _S157 = clusterIndexOf_0(&_S156, coord_1);
    uint header_0 = _S157 * uint(_S149.w);
    if(header_0 >= uint(_S152.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_18->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S158 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));
    *count_2 = _S158;
    bool _S159;
    if(_S158 > 0U)
    {
        _S159 = (*first_0) < uint(_S152.y);
    }
    else
    {
        _S159 = false;
    }
    return _S159;
}

float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{
    float2 _S160 = lamp_0->spotScaleBias_0;
    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S160.y);
    }
    return saturate(0.5 + (cosine_0 - (0.5 - _S160.y) / scale_0) / blur_0);
}

float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);
    float _S161 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S162 = max(length_0, 0.00009999999747379);
    float _S163 = _S161 * _S162;
    return atan2(_S163, _S161 * _S161 + (-0.5 * _S162 - along_1) * (0.5 * _S162 - along_1)) / _S163;
}

float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_19)
{
    int3 _S164 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));
    float _S165;
    if(reference_2 >= ((kernelContext_19->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S164)).xy), uint(((_S164)).z)).x))
    {
        _S165 = 1.0;
    }
    else
    {
        _S165 = 0.0;
    }
    return _S165;
}

float fogLampLit_1(float reference_3, float2 texel_2, float4 tile_2, KernelContext_0 thread* kernelContext_20)
{
    int3 _S166 = int3(int2(tile_2.xy + clamp(texel_2, float2(0.0) , float2((tile_2.z - 1.0)) )), int(0));
    float _S167;
    if(reference_3 >= ((kernelContext_20->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S166)).xy), uint(((_S166)).z)).x))
    {
        _S167 = 1.0;
    }
    else
    {
        _S167 = 0.0;
    }
    return _S167;
}

float fogLampVisibility_0(uint slot_0, float3 relative_4, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_21)
{
    float4 _S168 = fogWord_1(130U, kernelContext_21);
    if(slot_0 >= (min(uint(_S168.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;
    float4 _S169 = fogWord_1(base_1 + 4U, kernelContext_21);
    float4 p_1 = float4(relative_4 + toLamp_0 * float3((_S169.w / max(distance_1, 0.00009999999747379))) , 1.0);
    float4 _S170 = fogWord_1(base_1, kernelContext_21);
    float _S171 = dot(_S170, p_1);
    float4 _S172 = fogWord_1(base_1 + 1U, kernelContext_21);
    float _S173 = dot(_S172, p_1);
    float4 _S174 = fogWord_1(base_1 + 2U, kernelContext_21);
    float _S175 = dot(_S174, p_1);
    float4 _S176 = fogWord_1(base_1 + 3U, kernelContext_21);
    float _S177 = dot(_S176, p_1);
    if(_S177 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_3 = float2(_S171, _S173) / float2(_S177) ;
    float _S178 = uv_3.x;
    bool _S179;
    if(_S178 < 0.0)
    {
        _S179 = true;
    }
    else
    {
        _S179 = _S178 > 1.0;
    }
    if(_S179)
    {
        _S179 = true;
    }
    else
    {
        _S179 = (uv_3.y) < 0.0;
    }
    if(_S179)
    {
        _S179 = true;
    }
    else
    {
        _S179 = (uv_3.y) > 1.0;
    }
    if(_S179)
    {
        return 1.0;
    }
    float reference_4 = _S175 / _S177;
    float2 t_6 = uv_3 * float2(_S169.z)  - float2(0.5) ;
    float2 f_1 = floor(t_6);
    float2 a_1 = t_6 - f_1;
    float _S180 = fogLampLit_1(reference_4, f_1, _S169, kernelContext_21);
    float _S181 = fogLampLit_1(reference_4, f_1 + float2(1.0, 0.0), _S169, kernelContext_21);
    float _S182 = a_1.x;
    float top_1 = mix(_S180, _S181, _S182);
    float _S183 = fogLampLit_1(reference_4, f_1 + float2(0.0, 1.0), _S169, kernelContext_21);
    float _S184 = fogLampLit_1(reference_4, f_1 + float2(1.0, 1.0), _S169, kernelContext_21);
    return mix(top_1, mix(_S183, _S184, _S182), a_1.y);
}

)cy_msl"
    R"cy_msl(float4 fogPointFace_0(float3 from_0)
{
    float3 size_4 = abs(from_0);
    float _S185 = size_4.x;
    float _S186 = size_4.y;
    bool _S187;
    if(_S185 >= _S186)
    {
        _S187 = _S185 >= (size_4.z);
    }
    else
    {
        _S187 = false;
    }
    float4 _S188;
    if(_S187)
    {
        if((from_0.x) >= 0.0)
        {
            _S188 = float4(- from_0.z, from_0.y, _S185, 0.0);
        }
        else
        {
            _S188 = float4(from_0.z, from_0.y, _S185, 1.0);
        }
        return _S188;
    }
    float _S189 = size_4.z;
    if(_S186 >= _S189)
    {
        if((from_0.y) >= 0.0)
        {
            _S188 = float4(- from_0.x, from_0.z, _S186, 2.0);
        }
        else
        {
            _S188 = float4(from_0.x, from_0.z, _S186, 3.0);
        }
        return _S188;
    }
    if((from_0.z) >= 0.0)
    {
        _S188 = float4(from_0.x, from_0.y, _S189, 4.0);
    }
    else
    {
        _S188 = float4(- from_0.x, from_0.y, _S189, 5.0);
    }
    return _S188;
}

float fogPointVisibility_0(const Light_0 thread* lamp_1, float3 toLamp_1, float distance_2, KernelContext_0 thread* kernelContext_22)
{
    uint _S190 = lamp_1->shapeWord_0;
    float4 _S191 = fogWord_0(133U, kernelContext_22);
    if(_S190 >= (min(uint(_S191.z), 32U)))
    {
        return 1.0;
    }
    float4 _S192 = fogWord_0(174U + _S190, kernelContext_22);
    float4 face_0 = fogPointFace_0(- toLamp_1 * float3((1.0 - 0.05000000074505806 / max(distance_2, 0.00009999999747379))) );
    float _S193 = _S192.z;
    bool _S194;
    if(_S193 == 0.0)
    {
        _S194 = true;
    }
    else
    {
        _S194 = distance_2 <= 0.05000000074505806;
    }
    if(_S194)
    {
        _S194 = true;
    }
    else
    {
        _S194 = (face_0.z) <= 0.10000000149011612;
    }
    if(_S194)
    {
        return 1.0;
    }
    float _S195 = face_0.z;
    float reference_5 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612) * (lamp_1->range_0 / _S195 - 1.0);
    float2 place_4 = face_0.xy * float2((0.921875 / _S195)) ;
    float2 _S196 = float2(0.5) ;
    float2 _S197 = float2(_S193) ;
    float2 t_7 = (float2(place_4.x, - place_4.y) * _S196 + _S196) * _S197 - _S196;
    float2 f_2 = floor(t_7);
    float2 a_2 = t_7 - f_2;
    float index_7 = face_0.w;
    float row_0;
    if(index_7 >= 3.0)
    {
        row_0 = 1.0;
    }
    else
    {
        row_0 = 0.0;
    }
    float4 tile_3 = float4(_S192.xy + float2(index_7 - 3.0 * row_0, row_0) * _S197, _S193, 0.0);
    float _S198 = fogLampLit_0(reference_5, f_2, tile_3, kernelContext_22);
    float _S199 = fogLampLit_0(reference_5, f_2 + float2(1.0, 0.0), tile_3, kernelContext_22);
    float _S200 = a_2.x;
    float top_2 = mix(_S198, _S199, _S200);
    float _S201 = fogLampLit_0(reference_5, f_2 + float2(0.0, 1.0), tile_3, kernelContext_22);
    float _S202 = fogLampLit_0(reference_5, f_2 + float2(1.0, 1.0), tile_3, kernelContext_22);
    return mix(1.0, mix(top_2, mix(_S201, _S202, _S200), a_2.y), _S192.w);
}

float3 fogLampAt_0(const Light_0 thread* lamp_2, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_23)
{
    uint _S203 = lamp_2->kind_0;
    bool _S204 = (lamp_2->kind_0) == 2U;
    bool cone_0;
    if(_S204)
    {
        cone_0 = true;
    }
    else
    {
        cone_0 = _S203 == 3U;
    }
    bool _S205;
    if(!cone_0)
    {
        _S205 = _S203 != 1U;
    }
    else
    {
        _S205 = false;
    }
    if(_S205)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_2->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_2 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_2->range_0 * lamp_2->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_5 = window_0 * window_0;
    float shape_6;
    if(cone_0)
    {
        float _S206 = fogConeEdge_0(lamp_2, - dot(toLamp_2, lamp_2->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));
        if(_S204)
        {
            shape_6 = _S206 * _S206;
        }
        else
        {
            shape_6 = _S206;
        }
        shape_6 = shape_5 * shape_6;
    }
    else
    {
        shape_6 = shape_5;
    }
    if(shape_6 <= 0.0)
    {
        return float3(0.0) ;
    }
    float _S207 = lamp_2->intensity_0 * shape_6 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_2));
    if(cone_0)
    {
        float _S208 = fogLampVisibility_0(lamp_2->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_23);
        shape_6 = _S208;
    }
    else
    {
        float _S209 = fogPointVisibility_0(lamp_2, towards_1, sqrt(squared_1), kernelContext_23);
        shape_6 = _S209;
    }
    return lamp_2->color_0 * float3((_S207 * shape_6)) ;
}

float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, bool thread* close_0, KernelContext_0 thread* kernelContext_24)
{
    thread uint first_1 = 0U;
    thread uint count_3 = 0U;
    float _S210 = medium_1->scattered_0;
    bool _S211;
    if((medium_1->scattered_0) <= 0.0)
    {
        _S211 = true;
    }
    else
    {
        bool _S212 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_3, kernelContext_24);
        _S211 = !_S212;
    }
    if(_S211)
    {
        return float3(0.0) ;
    }
    float _S213 = medium_1->scatteredAnisotropy_0 / max(_S210, 9.99999971718068537e-10);
    float4 _S214 = fogWord_0(130U, kernelContext_24);
    uint _S215 = uint(_S214.x);
    float4 _S216 = fogWord_0(133U, kernelContext_24);
    uint _S217 = uint(_S216.y);
    float3 _S218 = float3(0.0) ;
    uint entry_1 = 0U;
    float3 arriving_0 = _S218;
    for(;;)
    {
        if(entry_1 < 64U)
        {
        }
        else
        {
            break;
        }
        if(entry_1 >= count_3)
        {
            _S211 = true;
        }
        else
        {
            _S211 = (first_1 + entry_1) >= _S217;
        }
        if(_S211)
        {
            break;
        }
        uint index_8 = kernelContext_24->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_8 < _S215)
        {
            Light_0 lamp_3 = kernelContext_24->cyFogSet_0->lights_0[index_8];
            thread Light_0 _S219 = lamp_3;
            float3 _S220 = fogLampAt_0(&_S219, middle_1, direction_4, length_2, radius_2, _S213, across_2, kernelContext_24);
            float3 arriving_1 = arriving_0 + _S220;
            float reach_1 = length_2 + 16.0 * radius_2;
            bool _S221;
            if(*close_0)
            {
                _S221 = true;
            }
            else
            {
                if((lamp_3.kind_0) != 1U)
                {
                    _S221 = (distance(lamp_3.positionRelativeToCamera_0, middle_1)) < reach_1;
                }
                else
                {
                    _S221 = false;
                }
            }
            *close_0 = _S221;
            arriving_0 = arriving_1;
        }
        entry_1 = entry_1 + 1U;
    }
    return medium_1->scattering_0 * arriving_0;
}

struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};

FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_3, float across_3, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_25)
{
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {
        float3 _S222 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_3, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_3, &(&sample_2)->close_1, kernelContext_25);
        (&sample_2)->source_0 = (&sample_2)->source_0 + _S222;
    }
    return sample_2;
}

float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{
    float _S223 = 0.5 * sample_3->source_0.y;
    return float3(sample_3->source_0.x + _S223, sample_3->source_0.z + _S223, sample_3->extinction_2);
}

float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);
    bool _S224;
    if(ratio_0 >= 0.25)
    {
        _S224 = ratio_0 <= 4.0;
    }
    else
    {
        _S224 = false;
    }
    float _S225;
    if(_S224)
    {
        _S225 = ratio_0;
    }
    else
    {
        _S225 = 0.0;
    }
    return _S225;
}

)cy_msl"
    R"cy_msl(float fogHistoryChange_0(float2 now_1, float2 before_1)
{
    float2 change_0 = abs(now_1 - before_1) / max(max(now_1, before_1), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}

bool fogHistoryDoubtful_0(float3 now_2, float3 before_2)
{
    float thicker_0 = fogHistoryThicker_0(now_2.z, before_2.z);
    bool _S226;
    if(thicker_0 <= 0.0)
    {
        _S226 = true;
    }
    else
    {
        _S226 = (fogHistoryChange_0(now_2.xy, before_2.xy * float2(thicker_0) )) > 0.00600000005215406;
    }
    return _S226;
}

bool fogProbePlace_0(int3 froxel_3, float4 shape_7, FogFrameLight_0 thread* frame_2, FogColumn_0 thread* column_3, float thread* along_3, float thread* over_0, KernelContext_0 thread* kernelContext_26)
{
    float4 _S227 = fogHistoryWord_0(5U, kernelContext_26);
    int _S228 = froxel_3.z;
    float3 depths_0 = mix(float3(_S227.x) , float3(_S227.y) , pow((float3(float(_S228))  + float3(0.0, 0.5, 1.0)) / float3(shape_7.z) , float3(max(shape_7.w, 1.0)) ));
    float2 _S229 = float2(froxel_3.xy) + float2(0.5) ;
    float4 _S230 = fogHistoryWord_0(0U, kernelContext_26);
    float4 _S231 = fogHistoryWord_0(1U, kernelContext_26);
    float4 _S232 = fogHistoryWord_0(2U, kernelContext_26);
    FogColumn_0 _S233 = fogColumn_0(_S229, _S230, _S231, _S232, shape_7, kernelContext_26);
    *column_3 = _S233;
    float _S234 = depths_0.z;
    bool _S235 = _S228 == int(0);
    float _S236;
    if(_S235)
    {
        _S236 = 0.0;
    }
    else
    {
        _S236 = depths_0.x;
    }
    *over_0 = (_S234 - _S236) / column_3->forwardCosine_0;
    if(_S235)
    {
        _S236 = 0.5 * *over_0;
    }
    else
    {
        _S236 = depths_0.x / column_3->forwardCosine_0 + 0.5 * *over_0;
    }
    *along_3 = _S236;
    float3 _S237 = column_3->direction_1 * float3(_S236) ;
    float4 _S238 = fogHistoryWord_0(3U, kernelContext_26);
    float3 offset_1 = _S237 - _S238.xyz - frame_2->eye_0;
    float4 _S239 = fogHistoryWord_0(3U, kernelContext_26);
    frame_2->eye_0 = - _S239.xyz;
    float4 _S240 = fogWord_0(1U, kernelContext_26);
    float4 _S241 = fogWord_0(2U, kernelContext_26);
    float4 _S242 = fogWord_0(0U, kernelContext_26);
    float depth_1 = dot(offset_1, _S242.xyz);
    column_3->ndc_0 = float2(dot(offset_1, _S240.xyz) / _S240.w, dot(offset_1, _S241.xyz) / _S241.w) / float2(max(depth_1, 0.00009999999747379)) ;
    column_3->forwardCosine_0 = depth_1 / max(*along_3, 9.99999997475242708e-07);
    bool _S243;
    if(depth_1 > 0.0)
    {
        _S243 = all((abs(column_3->ndc_0)) < (float2(1.0) ));
    }
    else
    {
        _S243 = false;
    }
    return _S243;
}

float3 fogHistoryHeld_0(float3 mean_1, float2 brightest_1)
{
    float2 share_3 = float2(2.0)  * brightest_1 / max(float2(mean_1.x, mean_1.z) + float2((0.5 * mean_1.y)) , float2(9.999999960041972e-13) );
    return mean_1 * float3(min(1.0, min(share_3.x, share_3.y))) ;
}

float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {
        float _S244;
        if(still_0)
        {
            _S244 = 256.0;
        }
        else
        {
            _S244 = 10.0;
        }
        return _S244;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 10.0);
}

FogLitSample_0 fogResolve_0(uint3 froxel_4, const FogFrameLight_0 thread* frame_3, const FogColumn_0 thread* column_4, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_8, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_27)
{
    bool known_0;
    float at_1;
    float over_1;
    float _S245 = max(farDepth_0 - nearDepth_0, 0.0);
    float length_3 = _S245 / column_4->forwardCosine_0;
    float start_0 = nearDepth_0 / column_4->forwardCosine_0;
    float _S246 = 0.5 * length_3;
    float middle_2 = start_0 + _S246;
    float _S247 = frame_3->froxelHalfWidth_0;
    float width_0 = middle_2 * frame_3->froxelHalfWidth_0;
    float3 _S248 = frame_3->eye_0;
    float3 _S249 = column_4->direction_1;
    FogKept_0 _S250 = fogKept_0(froxel_4, frame_3->eye_0 + column_4->direction_1 * float3((middleDepth_0 / column_4->forwardCosine_0)) , shape_8, kernelContext_27);
    thread FogKept_0 kept_1 = _S250;
    bool _S251 = fogLampChanged_0(_S248 + _S249 * float3(middle_2) , width_0 + _S246, kernelContext_27);
    bool some_0;
    if(((&kept_1)->count_0) > 0.0)
    {
        some_0 = !_S251;
    }
    else
    {
        some_0 = false;
    }
    float4 _S252 = fogHistoryWord_0(4U, kernelContext_27);
    float3 _S253 = _S252.xyz;
    float4 _S254 = float4(0.0) ;
    bool close_2;
    if(some_0)
    {
        close_2 = (&kept_1)->even_0;
    }
    else
    {
        close_2 = false;
    }
    uint samples_0;
    if(close_2)
    {
        samples_0 = 1U;
    }
    else
    {
        if(some_0)
        {
            samples_0 = min(steps_0, 2U);
        }
        else
        {
            samples_0 = steps_0;
        }
    }
    thread FogFrameLight_0 then_0 = *frame_3;
    thread FogColumn_0 placed_0;
    thread float placedAt_0 = 0.0;
    thread float placedOver_0 = 0.0;
    float3 _S255 = float3(0.0) ;
    thread float3 unlit_2 = _S255;
    FogMediumSample_0 medium_3;
    FogLitSample_0 probe_1;
    FogLitSample_0 there_0;
    close_2 = false;
    bool compared_0 = false;
    bool doubtful_0 = false;
    uint index_9 = 0U;
    uint last_0 = samples_0;
    float4 mean_2 = _S254;
    for(;;)
    {
        if(index_9 <= last_0)
        {
        }
        else
        {
            break;
        }
        float _S256 = max(width_0, _S246);
        float across_4;
        FogColumn_0 along_4;
        FogFrameLight_0 light_1;
        if(index_9 > 0U)
        {
            float order_0 = float(index_9 - 1U);
            float _S257 = float(samples_0);
            float over_2 = length_3 / _S257;
            float _S258 = start_0 + (order_0 + 0.5) * over_2;
            if(close_2)
            {
                float3 place_5 = fract(_S253 + float3(order_0)  * float3(0.81917250156402588, 0.67104357481002808, 0.54970049858093262));
                float2 _S259 = float2(froxel_4.xy) + place_5.xy;
                float4 _S260 = fogWord_0(0U, kernelContext_27);
                float4 _S261 = fogWord_0(1U, kernelContext_27);
                float4 _S262 = fogWord_0(2U, kernelContext_27);
                FogColumn_0 _S263 = fogColumn_0(_S259, _S260, _S261, _S262, shape_8, kernelContext_27);
                float whole_0 = _S245 / _S263.forwardCosine_0;
                float _S264 = nearDepth_0 / _S263.forwardCosine_0 + place_5.z * whole_0;
                float _S265 = whole_0 / _S257;
                along_4 = _S263;
                at_1 = _S264;
                over_1 = _S265;
            }
            else
            {
                if(some_0)
                {
                    float whole_1 = _S245 / moved_1->forwardCosine_0;
                    float _S266 = nearDepth_0 / moved_1->forwardCosine_0 + (order_0 + _S253.z) * whole_1 / _S257;
                    float _S267 = whole_1 / float(steps_0);
                    along_4 = *moved_1;
                    at_1 = _S266;
                    over_1 = _S267;
                }
                else
                {
                    along_4 = *column_4;
                    at_1 = _S258;
                    over_1 = over_2;
                }
            }
            float at_2;
            float over_3;
            FogColumn_0 along_5;
            if(index_9 > samples_0)
            {
                float _S268 = max(placedAt_0 * _S247, 0.5 * placedOver_0);
                light_1 = then_0;
                along_5 = placed_0;
                at_2 = placedAt_0;
                over_3 = placedOver_0;
                across_4 = _S268;
            }
            else
            {
                light_1 = *frame_3;
                along_5 = along_4;
                at_2 = at_1;
                over_3 = over_1;
                across_4 = width_0;
            }
            along_4 = along_5;
            at_1 = at_2;
            over_1 = over_3;
        }
        else
        {
            light_1 = *frame_3;
            along_4 = *column_4;
            at_1 = middle_2;
            over_1 = length_3;
            across_4 = _S256;
        }
        if(!close_2)
        {
            known_0 = true;
        }
        else
        {
            known_0 = index_9 > samples_0;
        }
        if(known_0)
        {
            thread FogFrameLight_0 _S269 = light_1;
            thread FogColumn_0 _S270 = along_4;
            FogMediumSample_0 _S271 = fogMediumAt_0(&_S269, &_S270, at_1, &unlit_2, kernelContext_27);
            medium_3 = _S271;
        }
        thread FogFrameLight_0 _S272 = light_1;
        thread FogColumn_0 _S273 = along_4;
        thread FogMediumSample_0 _S274 = medium_3;
        FogLitSample_0 _S275 = fogLitBy_0(&_S272, &_S273, at_1, over_1, across_4, &_S274, unlit_2, kernelContext_27);
        float4 mean_3;
        if(index_9 == 0U)
        {
            uint samples_1;
            if(_S275.close_1)
            {
                samples_1 = 18U;
            }
            else
            {
                samples_1 = samples_0;
            }
            bool doubtful_1;
            if(some_0)
            {
                thread FogLitSample_0 _S276 = _S275;
                float3 _S277 = fogProbeOf_0(&_S276);
                doubtful_1 = fogHistoryDoubtful_0(_S277, (&kept_1)->probe_0);
            }
            else
            {
                doubtful_1 = false;
            }
            bool _S278;
            if(some_0)
            {
                _S278 = (&kept_1)->even_0;
            }
            else
            {
                _S278 = false;
            }
            bool _S279;
            if(_S278)
            {
                _S279 = !doubtful_1;
            }
            else
            {
                _S279 = false;
            }
            bool _S280;
            if(_S279)
            {
                _S280 = !_S275.close_1;
            }
            else
            {
                _S280 = false;
            }
            uint samples_2;
            if(_S280)
            {
                float4 _S281 = float4(_S275.source_0, _S275.extinction_2);
                samples_2 = 0U;
                mean_3 = _S281;
            }
            else
            {
                samples_2 = samples_1;
                mean_3 = mean_2;
            }
            bool compared_1;
            uint last_1;
            if(doubtful_1)
            {
                bool _S282 = fogProbePlace_0((&kept_1)->place_1, shape_8, &then_0, &placed_0, &placedAt_0, &placedOver_0, kernelContext_27);
                if(_S282)
                {
                    last_1 = 1U;
                }
                else
                {
                    last_1 = 0U;
                }
                uint last_2 = samples_2 + last_1;
                compared_1 = _S282;
                last_1 = last_2;
            }
            else
            {
                compared_1 = compared_0;
                last_1 = samples_2;
            }
            samples_0 = samples_2;
            close_2 = _S275.close_1;
            probe_1 = _S275;
            compared_0 = compared_1;
            doubtful_0 = doubtful_1;
            last_0 = last_1;
            mean_2 = mean_3;
        }
        else
        {
            FogLitSample_0 there_1;
            if(index_9 > samples_0)
            {
                there_1 = _S275;
                mean_3 = mean_2;
            }
            else
            {
                float4 mean_4 = mean_2 + float4(_S275.source_0, _S275.extinction_2) / float4(float(samples_0)) ;
                there_1 = there_0;
                mean_3 = mean_4;
            }
            there_0 = there_1;
            mean_2 = mean_3;
        }
        index_9 = index_9 + 1U;
    }
    thread FogLitSample_0 _S283 = probe_1;
    float3 _S284 = fogProbeOf_0(&_S283);
    if(_S251)
    {
        at_1 = 1.0;
    }
    else
    {
        at_1 = 0.0;
    }
    if(some_0)
    {
        float3 _S285 = (&kept_1)->probe_0;
        float3 now_3;
        float3 before_3;
        if(compared_0)
        {
            thread FogLitSample_0 _S286 = there_0;
            float3 _S287 = fogProbeOf_0(&_S286);
            now_3 = _S287;
            before_3 = (&kept_1)->nearest_0;
        }
        else
        {
            now_3 = _S284;
            before_3 = _S285;
        }
        if(compared_0)
        {
            known_0 = true;
        }
        else
        {
            known_0 = !doubtful_0;
        }
        if(known_0)
        {
            over_1 = fogHistoryThicker_0(now_3.z, before_3.z);
        }
        else
        {
            over_1 = 1.0;
        }
        (&kept_1)->mean_0 = (&kept_1)->mean_0 * float4(over_1) ;
        if(known_0)
        {
            if(over_1 <= 0.0)
            {
                at_1 = 1.0;
            }
            else
            {
                at_1 = fogHistoryChange_0(now_3.xy, before_3.xy * float2(over_1) );
            }
        }
        if(!close_2)
        {
            (&kept_1)->mean_0.xyz = fogHistoryHeld_0((&kept_1)->mean_0.xyz, max(max((&kept_1)->brightest_0 * float2(over_1) , _S284.xy), float2(mean_2.x, mean_2.z) + float2((0.5 * mean_2.y)) ));
        }
        float _S288 = max(at_1, *nearer_0);
        float gone_0 = saturate((_S288 - 0.02999999932944775) / 0.11999999731779099);
        float _S289 = fogHistoryFrames_0(_S288, false);
        float4 _S290 = fogHistoryWord_0(5U, kernelContext_27);
        float _S291 = min((&kept_1)->count_0, min(_S289, _S290.z) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S292 = mix(mix((&kept_1)->mean_0, mean_2, float4((1.0 / _S291)) ), float4(probe_1.source_0, probe_1.extinction_2), float4(gone_0) );
        over_1 = _S291;
        mean_2 = _S292;
    }
    else
    {
        over_1 = 1.0;
    }
    *nearer_0 = at_1;
    uint2 texel_3 = uint2(froxel_4.x, froxel_4.z * uint(shape_8.y) + froxel_4.y);
    kernelContext_27->cyFogSet_0->nextMean_0.write(sqrt(max(mean_2, _S254)),texel_3);
    kernelContext_27->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(_S284, _S255)), over_1),texel_3);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_2.xyz;
    (&resolved_0)->extinction_2 = mean_2.w;
    (&resolved_0)->close_1 = close_2;
    return resolved_0;
}

)cy_msl"
    R"cy_msl([[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{
    thread KernelContext_0 kernelContext_28;
    (&kernelContext_28)->cyFogSet_0 = cyFogSet_1;
    float4 _S293 = fogWord_0(0U, &kernelContext_28);
    float4 _S294 = fogWord_0(1U, &kernelContext_28);
    float4 _S295 = fogWord_0(2U, &kernelContext_28);
    float4 _S296 = fogWord_0(3U, &kernelContext_28);
    float4 _S297 = fogWord_0(4U, &kernelContext_28);
    uint width_1 = uint(_S296.x);
    uint height_2 = uint(_S296.y);
    float _S298 = _S296.z;
    uint _S299 = uint(_S298);
    uint _S300 = id_0.x;
    bool _S301;
    if(_S300 == 0U)
    {
        _S301 = (id_0.y) == 0U;
    }
    else
    {
        _S301 = false;
    }
    uint slice_1;
    if(_S301)
    {
        slice_1 = 0U;
        for(;;)
        {
            if(slice_1 < 6U)
            {
            }
            else
            {
                break;
            }
            uint2 _S302 = uint2(slice_1, 0U);
            float4 _S303 = fogWord_0(slice_1, &kernelContext_28);
            (&kernelContext_28)->cyFogSet_0->output_0.write(_S303,_S302);
            slice_1 = slice_1 + 1U;
        }
    }
    if(_S300 >= width_1)
    {
        _S301 = true;
    }
    else
    {
        _S301 = (id_0.y) >= height_2;
    }
    if(_S301)
    {
        return;
    }
    uint2 _S304 = id_0.xy;
    float2 _S305 = float2(_S304);
    FogColumn_0 _S306 = fogColumn_0(_S305 + float2(0.5) , _S293, _S294, _S295, _S296, &kernelContext_28);
    thread FogFrameLight_0 frame_4;
    float4 _S307 = fogWord_0(5U, &kernelContext_28);
    (&frame_4)->eye_0 = _S307.xyz;
    float4 _S308 = fogWord_0(6U, &kernelContext_28);
    (&frame_4)->worldOffset_0 = _S308.xyz;
    float4 _S309 = fogWord_0(8U, &kernelContext_28);
    (&frame_4)->sunIlluminance_0 = _S309.xyz;
    float4 _S310 = fogWord_0(9U, &kernelContext_28);
    (&frame_4)->ambient_0 = _S310.xyz;
    float4 _S311 = fogWord_0(9U, &kernelContext_28);
    (&frame_4)->indirect_0 = (_S311.w) > 0.5;
    float4 _S312 = fogWord_0(8U, &kernelContext_28);
    (&frame_4)->lamps_0 = (_S312.w) > 0.5;
    (&frame_4)->froxelHalfWidth_0 = _S294.w / float(width_1);
    uint _S313 = max(uint(_S297.z), 1U);
    float4 _S314 = fogHistoryWord_0(4U, &kernelContext_28);
    FogColumn_0 _S315 = fogColumn_0(_S305 + _S314.xy, _S293, _S294, _S295, _S296, &kernelContext_28);
    thread float nearer_1 = 0.0;
    float3 _S316 = float3(0.0) ;
    float previous_0 = 0.0;
    float nearDepth_1 = 0.0;
    slice_1 = 0U;
    float carried_0 = 1.0;
    float3 scattered_2 = _S316;
    for(;;)
    {
        if(slice_1 < _S299)
        {
        }
        else
        {
            break;
        }
        float _S317 = fogSliceDepth_0(_S296, _S297, slice_1);
        float distance_3 = _S317 / _S306.forwardCosine_0;
        float _S318 = max(distance_3 - previous_0, 0.0);
        uint sub_0 = 0U;
        for(;;)
        {
            if(sub_0 < 1U)
            {
            }
            else
            {
                break;
            }
            float middleDepth_1 = mix(_S297.x, _S297.y, pow((float(slice_1) + 0.5) / _S298, max(_S296.w, 1.0)));
            uint3 _S319 = uint3(_S304, slice_1);
            thread FogFrameLight_0 _S320 = frame_4;
            thread FogColumn_0 _S321 = _S306;
            thread FogColumn_0 _S322 = _S315;
            FogLitSample_0 _S323 = fogResolve_0(_S319, &_S320, &_S321, &_S322, nearDepth_1, _S317, middleDepth_1, _S296, _S313, &nearer_1, &kernelContext_28);
            float extinction_3 = max(_S323.extinction_2, 0.0) * _S318;
            float sliceTransmittance_0 = exp(- extinction_3);
            float integrated_0;
            if(extinction_3 > 9.99999997475242708e-07)
            {
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S323.extinction_2, 9.99999997475242708e-07);
            }
            else
            {
                integrated_0 = _S318;
            }
            float3 scattered_3 = scattered_2 + _S323.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;
            uint sub_1 = sub_0 + 1U;
            nearDepth_1 = _S317;
            sub_0 = sub_1;
            carried_0 = carried_1;
            scattered_2 = scattered_3;
        }
        uint row_1 = 1U + slice_1 * height_2 + id_0.y;
        (&kernelContext_28)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S300, row_1));
        (&kernelContext_28)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S300, row_1));
        uint slice_2 = slice_1 + 1U;
        previous_0 = distance_3;
        slice_1 = slice_2;
    }
    return;
}

)cy_msl";

/// fog_backdrop_vertex.metal, 959 bytes.
inline constexpr char kFogBackdropVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;
struct cyFogBackdropVertex_Result_0
{
    float4 clip_0 [[position]];
    float2 corner_0 [[user(TEXCOORD)]];
};

struct FogBackdropVertex_0
{
    float4 clip_1;
    float2 corner_1;
};

[[vertex]] cyFogBackdropVertex_Result_0 cyFogBackdropVertex(uint vertex_0 [[vertex_id]])
{
    float2 corner_2;
    if(vertex_0 == 0U)
    {
        corner_2 = float2(-1.0, -1.0);
    }
    else
    {
        if(vertex_0 == 1U)
        {
            corner_2 = float2(3.0, -1.0);
        }
        else
        {
            corner_2 = float2(-1.0, 3.0);
        }
    }
    thread FogBackdropVertex_0 output_0;
    (&output_0)->clip_1 = float4(corner_2, 0.0, 1.0);
    (&output_0)->corner_1 = corner_2;
    FogBackdropVertex_0 _S1 = output_0;
    thread cyFogBackdropVertex_Result_0 _S2;
    (&_S2)->clip_0 = _S1.clip_1;
    (&_S2)->corner_0 = _S1.corner_1;
    return _S2;
}

)cy_msl";

/// fog_backdrop_fragment.metal, 6486 bytes.
inline constexpr char kFogBackdropFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;
struct FogBackdropSet_default_0
{
    texture2d<float, access::sample> volume_0;
};

struct KernelContext_0
{
    FogBackdropSet_default_0 constant* fogBackdrop_0;
};

float4 FogBackdropVolume_texel_0(int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{
    int3 _S1 = int3(coordinate_0, int(0));
    return ((kernelContext_0->fogBackdrop_0->volume_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)));
}

float3 cyFogLerp_0(float3 a_0, float3 b_0, float t_0)
{
    return a_0 + (b_0 - a_0) * float3(t_0) ;
}

float3 cyFogPlane_0(float4 shape_0, uint slice_0, float2 texel_0, uint which_0, KernelContext_0 thread* kernelContext_1)
{
    float _S2 = shape_0.x;
    uint width_0 = uint(_S2);
    float _S3 = shape_0.y;
    uint height_0 = uint(_S3);
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S2 - 1.0, _S3 - 1.0));
    float _S4 = clamped_0.x;
    uint x0_0 = uint(_S4);
    float _S5 = clamped_0.y;
    uint y0_0 = uint(_S5);
    uint _S6 = min(x0_0 + 1U, width_0 - 1U);
    float tx_0 = _S4 - float(x0_0);
    float ty_0 = _S5 - float(y0_0);
    int column_0 = int(which_0 * width_0);
    uint _S7 = 1U + slice_0 * height_0;
    int row0_0 = int(_S7 + y0_0);
    int row1_0 = int(_S7 + min(y0_0 + 1U, height_0 - 1U));
    int _S8 = column_0 + int(x0_0);
    float4 _S9 = FogBackdropVolume_texel_0(int2(_S8, row0_0), kernelContext_1);
    float3 _S10 = _S9.xyz;
    int _S11 = column_0 + int(_S6);
    float4 _S12 = FogBackdropVolume_texel_0(int2(_S11, row0_0), kernelContext_1);
    float3 bottom_0 = cyFogLerp_0(_S10, _S12.xyz, tx_0);
    float4 _S13 = FogBackdropVolume_texel_0(int2(_S8, row1_0), kernelContext_1);
    float3 _S14 = _S13.xyz;
    float4 _S15 = FogBackdropVolume_texel_0(int2(_S11, row1_0), kernelContext_1);
    return cyFogLerp_0(bottom_0, cyFogLerp_0(_S14, _S15.xyz, tx_0), ty_0);
}

struct CyFogAtPoint_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};

float4 FogBackdropVolume_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{
    int3 _S16 = int3(coordinate_1, int(0));
    return ((kernelContext_2->fogBackdrop_0->volume_0).read(vec<uint,2>(((_S16)).xy), uint(((_S16)).z)));
}

float cyFogSliceDepth_0(float4 shape_1, float4 planes_0, float slice_1)
{
    float _S17 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_1 + 1.0, _S17) / _S17, max(shape_1.w, 1.0)));
}

CyFogAtPoint_0 cyFogAt_0(float3 relativePosition_0, KernelContext_0 thread* kernelContext_3)
{
    thread CyFogAtPoint_0 result_0;
    float3 _S18 = float3(1.0) ;
    (&result_0)->transmittance_0 = _S18;
    float3 _S19 = float3(0.0) ;
    (&result_0)->inScattering_0 = _S19;
    float4 _S20 = FogBackdropVolume_texel_1(int2(int(0), int(0)), kernelContext_3);
    float4 _S21 = FogBackdropVolume_texel_1(int2(int(1), int(0)), kernelContext_3);
    float4 _S22 = FogBackdropVolume_texel_1(int2(int(2), int(0)), kernelContext_3);
    float4 _S23 = FogBackdropVolume_texel_1(int2(int(3), int(0)), kernelContext_3);
    float4 _S24 = FogBackdropVolume_texel_1(int2(int(4), int(0)), kernelContext_3);
    float4 _S25 = FogBackdropVolume_texel_1(int2(int(5), int(0)), kernelContext_3);
    float3 offset_0 = relativePosition_0 - _S25.xyz;
    float depth_0 = dot(offset_0, _S20.xyz);
    bool _S26;
    if((_S20.w) < 0.5)
    {
        _S26 = true;
    }
    else
    {
        _S26 = depth_0 <= 0.0;
    }
    if(_S26)
    {
        return result_0;
    }
    float2 texel_1 = float2((dot(offset_0, _S21.xyz) / (depth_0 * _S21.w) * 0.5 + 0.5) * _S23.x - 0.5, (dot(offset_0, _S22.xyz) / (depth_0 * _S22.w) * 0.5 + 0.5) * _S23.y - 0.5);
    float _S27 = _S23.z;
    uint last_0 = uint(_S27) - 1U;
    float first_0 = cyFogSliceDepth_0(_S23, _S24, 0.0);
    float _S28 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));
    float fraction_0;
    uint farSlice_0;
    float3 nearT_0;
    float3 nearS_0;
    if(depth_0 > first_0)
    {
        float _S29 = _S24.x;
        uint _S30 = min(uint(max(pow(saturate((depth_0 - _S29) / max(_S24.y - _S29, 9.99999997475242708e-07)), 1.0 / max(_S23.w, 1.0)) * _S27 - 1.0, 0.0)), last_0);
        float3 _S31 = cyFogPlane_0(_S23, _S30, texel_1, 0U, kernelContext_3);
        float3 _S32 = cyFogPlane_0(_S23, _S30, texel_1, 1U, kernelContext_3);
        uint _S33 = _S30 + 1U;
        uint _S34 = min(_S33, last_0);
        float nearEdge_0 = cyFogSliceDepth_0(_S23, _S24, float(_S30));
        float farEdge_0 = cyFogSliceDepth_0(_S23, _S24, float(_S33));
        if(_S30 == last_0)
        {
            fraction_0 = 1.0;
        }
        else
        {
            fraction_0 = saturate((depth_0 - nearEdge_0) / max(farEdge_0 - nearEdge_0, 9.99999997475242708e-07));
        }
        farSlice_0 = _S34;
        nearT_0 = _S31;
        nearS_0 = _S32;
    }
    else
    {
        farSlice_0 = 0U;
        nearT_0 = _S18;
        fraction_0 = _S28;
        nearS_0 = _S19;
    }
    float3 _S35 = cyFogPlane_0(_S23, farSlice_0, texel_1, 0U, kernelContext_3);
    float3 _S36 = cyFogPlane_0(_S23, farSlice_0, texel_1, 1U, kernelContext_3);
    (&result_0)->transmittance_0 = cyFogLerp_0(nearT_0, _S35, fraction_0);
    (&result_0)->inScattering_0 = cyFogLerp_0(nearS_0, _S36, fraction_0);
    return result_0;
}

struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};

struct pixelInput_0
{
    float2 corner_0 [[user(TEXCOORD)]];
};

[[fragment]] pixelOutput_0 cyFogBackdropFragment(pixelInput_0 _S37 [[stage_in]], float4 clip_0 [[position]], FogBackdropSet_default_0 constant* fogBackdrop_1 [[buffer(0)]])
{
    thread KernelContext_0 kernelContext_4;
    (&kernelContext_4)->fogBackdrop_0 = fogBackdrop_1;
    float4 _S38 = FogBackdropVolume_texel_1(int2(int(1), int(0)), &kernelContext_4);
    float4 _S39 = FogBackdropVolume_texel_1(int2(int(2), int(0)), &kernelContext_4);
    float4 _S40 = FogBackdropVolume_texel_1(int2(int(0), int(0)), &kernelContext_4);
    float3 ray_0 = _S40.xyz + _S38.xyz * float3((_S37.corner_0.x * _S38.w))  + _S39.xyz * float3((_S37.corner_0.y * _S39.w)) ;
    float4 _S41 = FogBackdropVolume_texel_1(int2(int(5), int(0)), &kernelContext_4);
    float3 _S42 = _S41.xyz;
    float4 _S43 = FogBackdropVolume_texel_1(int2(int(4), int(0)), &kernelContext_4);
    CyFogAtPoint_0 _S44 = cyFogAt_0(_S42 + ray_0 * float3(_S43.y) , &kernelContext_4);
    pixelOutput_0 _S45 = { float4(_S44.inScattering_0, _S44.transmittance_0.x) };
    return _S45;
}

)cy_msl";

}  // namespace cy::rendering::fog
