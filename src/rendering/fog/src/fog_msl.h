#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the volumetric fog march. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// volumetric_fog.metal, 32476 bytes.
inline constexpr char kVolumetricFogMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 34 "src/rendering/shaders/cy/light.slang"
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


#line 118 "src/rendering/fog/shaders/fog_march.slang"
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


#line 118
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 152
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 152
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 589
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

#line 599
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 604
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 603
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 605
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 193
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S4 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S4) / _S4, max(shape_1.w, 1.0)));
}


#line 209
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S5 = q_0.xyz;

#line 211
    float3 t_0 = cross(_S5, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S5, t_0);
}


float fogInsideDistance_0(float shape_2, float3 size_0, float3 local_0)
{
    float _S6 = local_0.x;

#line 218
    float _S7 = local_0.z;

#line 218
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


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S10 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S10;
    v_1.x = v_1.x + _S10.y * _S10.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S11 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S11;
    v_1.x = v_1.x + _S11.y * _S11.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 237 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S12 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S13 = uint3(int3(cell_1));

#line 242
    uint corner_0 = 0U;

#line 242
    float sum_0 = 0.0;

    for(;;)
    {

#line 244
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 244
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S12, _S12, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S13 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 244
        corner_0 = corner_0 + 1U;

#line 244
        sum_0 = sum_1;

#line 244
    }

#line 251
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

#line 262
    uint octave_0 = 0U;

#line 262
    float mixed_0 = 0.0;


    for(;;)
    {

#line 265
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 265
            break;
        }
        uint _S15 = octave_0 + 1U;

#line 267
        float mixed_1 = mixed_0 + fogValueNoise_0(_S14 * float3(float(_S15)) ) * (float(2U - octave_0) / 3.0);

#line 265
        octave_0 = _S15;

#line 265
        mixed_0 = mixed_1;

#line 265
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 200
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 272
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

#line 305
    (&sample_1)->scattering_0 = _S16;
    (&sample_1)->sunScattering_0 = _S16;
    (&sample_1)->emission_0 = _S16;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 309
    float4 _S17 = fogWord_0(15U, kernelContext_3);

#line 309
    float4 _S18 = fogWord_0(6U, kernelContext_3);

#line 314
    uint _S19 = min(uint(_S18.w), 16U);
    float _S20 = _S17.x;

#line 315
    uint entry_0;

#line 315
    if(_S20 > 0.0)
    {

#line 315
        entry_0 = 0U;

#line 315
    }
    else
    {

#line 315
        entry_0 = 1U;

#line 315
    }

#line 315
    for(;;)
    {

#line 315
        if(entry_0 <= _S19)
        {
        }
        else
        {

#line 315
            break;
        }

#line 321
        thread float4 emission_2 = float4(0.0) ;

#line 321
        float strength_1;

#line 321
        float density_0;

#line 321
        float4 noise_1;

#line 321
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S21 = max(world_1.y - _S17.y, 0.0);

#line 324
            float4 _S22 = fogWord_0(16U, kernelContext_3);

            float _S23 = exp(- _S21 / max(_S17.z, 0.00100000004749745));
            float4 _S24 = float4(_S22.xyz, _S20);
            emission_2.w = _S17.w;
            float _S25 = _S22.w;

#line 329
            float4 _S26 = fogWord_0(17U, kernelContext_3);

#line 329
            strength_1 = _S25;

#line 329
            noise_1 = _S26;

#line 329
            medium_0 = _S24;

#line 329
            density_0 = _S23;

#line 322
        }
        else
        {

#line 334
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 334
            float4 _S27 = fogWord_0(base_0, kernelContext_3);

#line 334
            float4 _S28 = fogWord_0(base_0 + 1U, kernelContext_3);

#line 334
            float4 _S29 = fogWord_0(base_0 + 4U, kernelContext_3);



            float inside_0 = fogInsideDistance_0(_S27.w, _S28.xyz, fogRotate_0(_S29, world_1 - _S27.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 315
                continue;
            }

#line 343
            float _S30 = _S28.w;

#line 343
            if(_S30 <= 0.0)
            {

#line 343
                strength_1 = 1.0;

#line 343
            }
            else
            {

#line 343
                strength_1 = saturate(inside_0 / _S30);

#line 343
            }

#line 343
            float4 _S31 = fogWord_0(base_0 + 2U, kernelContext_3);

#line 343
            float4 _S32 = fogWord_0(base_0 + 3U, kernelContext_3);

            emission_2 = _S32;

#line 345
            float4 _S33 = fogWord_0(base_0 + 5U, kernelContext_3);

#line 345
            float4 _S34 = fogWord_0(base_0 + 6U, kernelContext_3);

#line 343
            float _S35 = strength_1;

#line 343
            strength_1 = _S34.x;

#line 343
            noise_1 = _S33;

#line 343
            medium_0 = _S31;

#line 343
            density_0 = _S35;

#line 322
        }

#line 322
        float density_1;

#line 351
        if(strength_1 > 0.0)
        {

#line 351
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 351
        }
        else
        {

#line 351
            density_1 = density_0;

#line 351
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 315
        entry_0 = entry_0 + 1U;

#line 315
    }

#line 358
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_4)
{
    int _S36 = extent_0 - int(1);
    int3 _S37 = int3(clamp(texel_0, int2(int(0), int(0)), int2(_S36, _S36)), int(0));

#line 364
    float _S38;

#line 364
    if(reference_0 >= ((kernelContext_4->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S37)).xy), uint(((_S37)).z)).x))
    {

#line 364
        _S38 = 1.0;

#line 364
    }
    else
    {

#line 364
        _S38 = 0.0;

#line 364
    }

#line 364
    return _S38;
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_5)
{

#line 368
    float4 _S39 = fogWord_1(7U, kernelContext_5);

    if((_S39.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 374
    float4 _S40 = fogWord_1(10U, kernelContext_5);
    float _S41 = dot(_S40, p_0);

#line 375
    float4 _S42 = fogWord_1(11U, kernelContext_5);

#line 375
    float _S43 = dot(_S42, p_0);

#line 375
    float4 _S44 = fogWord_1(12U, kernelContext_5);

#line 375
    float _S45 = dot(_S44, p_0);

#line 375
    float4 _S46 = fogWord_1(13U, kernelContext_5);
    float _S47 = dot(_S46, p_0);
    if(_S47 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S41, _S43) / float2(_S47) ;
    float _S48 = uv_0.x;

#line 382
    bool _S49;

#line 382
    if(_S48 < 0.0)
    {

#line 382
        _S49 = true;

#line 382
    }
    else
    {

#line 382
        _S49 = _S48 > 1.0;

#line 382
    }

#line 382
    if(_S49)
    {

#line 382
        _S49 = true;

#line 382
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 382
        _S49 = (uv_0.y) < 0.0;

#line 382
    }

#line 382
    if(_S49)
    {

#line 382
        _S49 = true;

#line 382
    }
    else
    {

#line 382
        _S49 = (uv_0.y) > 1.0;

#line 382
    }

#line 382
    if(_S49)
    {
        return 1.0;
    }

#line 384
    float4 _S50 = fogWord_1(14U, kernelContext_5);


    float reference_1 = _S45 / _S47 + _S50.x;
    float size_1 = _S50.y;
    int extent_1 = int(size_1);
    float2 t_2 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S51 = int2(f_0);
    float2 a_0 = t_2 - f_0;

#line 393
    float _S52 = fogLit_0(reference_1, _S51, extent_1, kernelContext_5);

#line 393
    float _S53 = fogLit_0(reference_1, _S51 + int2(int(1), int(0)), extent_1, kernelContext_5);

    float _S54 = a_0.x;

#line 394
    float top_0 = mix(_S52, _S53, _S54);

#line 394
    float _S55 = fogLit_0(reference_1, _S51 + int2(int(0), int(1)), extent_1, kernelContext_5);

#line 394
    float _S56 = fogLit_0(reference_1, _S51 + int2(int(1), int(1)), extent_1, kernelContext_5);



    return mix(top_0, mix(_S55, _S56, _S54), a_0.y);
}


#line 159
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_6)
{

#line 159
    float4 _S57 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_6);


    return _S57.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_7)
{

#line 165
    float4 _S58 = fogWord_1(212U, kernelContext_7);

#line 165
    float4 _S59 = fogWord_1(213U, kernelContext_7);

#line 170
    float3 _S60 = _S59.xyz;

#line 170
    float3 coordinate_0 = clamp((world_2 - _S58.xyz) / float3(max(_S58.w, 9.99999997475242708e-07)) , float3(0.0) , _S60 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S61 = uint3(lowF_0);

#line 172
    uint3 _S62 = uint3(1U) ;
    uint3 high_0 = min(_S61 + _S62, uint3(_S60) - _S62);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S63 = _S61.x;

#line 175
    uint _S64 = _S61.y;

#line 175
    uint _S65 = _S61.z;

#line 175
    float3 _S66 = fogIndirectPoint_0(uint3(_S63, _S64, _S65), _S59, kernelContext_7);
    uint _S67 = high_0.x;

#line 176
    float3 _S68 = fogIndirectPoint_0(uint3(_S67, _S64, _S65), _S59, kernelContext_7);
    uint _S69 = high_0.y;

#line 177
    float3 _S70 = fogIndirectPoint_0(uint3(_S63, _S69, _S65), _S59, kernelContext_7);

#line 177
    float3 _S71 = fogIndirectPoint_0(uint3(_S67, _S69, _S65), _S59, kernelContext_7);

    uint _S72 = high_0.z;

#line 179
    float3 _S73 = fogIndirectPoint_0(uint3(_S63, _S64, _S72), _S59, kernelContext_7);

#line 179
    float3 _S74 = fogIndirectPoint_0(uint3(_S67, _S64, _S72), _S59, kernelContext_7);

#line 179
    float3 _S75 = fogIndirectPoint_0(uint3(_S63, _S69, _S72), _S59, kernelContext_7);

#line 179
    float3 _S76 = fogIndirectPoint_0(uint3(_S67, _S69, _S72), _S59, kernelContext_7);

#line 179
    float3 _S77 = float3(t_3.x) ;



    float3 x00_0 = _S66 + (_S68 - _S66) * _S77;

    float3 x01_0 = _S73 + (_S74 - _S73) * _S77;

#line 185
    float3 _S78 = float3(t_3.y) ;

    float3 y0_0 = x00_0 + (_S70 + (_S71 - _S70) * _S77 - x00_0) * _S78;

    return y0_0 + (x01_0 + (_S75 + (_S76 - _S75) * _S77 - x01_0) * _S78 - y0_0) * float3(t_3.z) ;
}


#line 10 "src/rendering/shaders/cy/cluster.slang"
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


#line 36
uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}


#line 403 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_0, KernelContext_0 thread* kernelContext_8)
{

#line 403
    float4 _S79 = fogWord_0(130U, kernelContext_8);

#line 403
    float4 _S80 = fogWord_0(131U, kernelContext_8);

#line 403
    float4 _S81 = fogWord_0(132U, kernelContext_8);

#line 403
    float4 _S82 = fogWord_0(133U, kernelContext_8);

#line 409
    thread ClusterGrid_0 grid_2;
    uint3 _S83 = uint3(_S80.xyz);

#line 410
    (&grid_2)->dimensions_0 = _S83;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S79.z);
    (&grid_2)->nearPlane_0 = _S81.x;
    (&grid_2)->farPlane_0 = _S81.y;
    (&grid_2)->sliceScale_0 = _S81.z;
    (&grid_2)->sliceBias_0 = _S81.w;
    *first_0 = 0U;
    *count_0 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S80.xy), _S83.xy - uint2(1U) );

#line 419
    thread ClusterGrid_0 _S84 = grid_2;

#line 419
    uint _S85 = clusterSliceOf_0(&_S84, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S85);

#line 420
    thread ClusterGrid_0 _S86 = grid_2;

#line 420
    uint _S87 = clusterIndexOf_0(&_S86, coord_1);
    uint header_0 = _S87 * uint(_S79.w);
    if(header_0 >= uint(_S82.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_8->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S88 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 428
    *count_0 = _S88;

#line 428
    bool _S89;
    if(_S88 > 0U)
    {

#line 429
        _S89 = (*first_0) < uint(_S82.y);

#line 429
    }
    else
    {

#line 429
        _S89 = false;

#line 429
    }

#line 429
    return _S89;
}


#line 484
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 484
    float2 _S90 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S90.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S90.y) / scale_0) / blur_0);
}


#line 471
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_2);

    float _S91 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S92 = max(length_0, 0.00009999999747379);


    float _S93 = _S91 * _S92;

#line 479
    return atan2(_S93, _S91 * _S91 + (-0.5 * _S92 - along_0) * (0.5 * _S92 - along_0)) / _S93;
}


#line 432
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_9)
{

    int3 _S94 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 435
    float _S95;

#line 435
    if(reference_2 >= ((kernelContext_9->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S94)).xy), uint(((_S94)).z)).x))
    {

)cy_msl"
    R"cy_msl(#line 435
        _S95 = 1.0;

#line 435
    }
    else
    {

#line 435
        _S95 = 0.0;

#line 435
    }

#line 435
    return _S95;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_10)
{

#line 439
    float4 _S96 = fogWord_1(130U, kernelContext_10);

    if(slot_0 >= (min(uint(_S96.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 445
    float4 _S97 = fogWord_1(base_1 + 4U, kernelContext_10);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S97.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 447
    float4 _S98 = fogWord_1(base_1, kernelContext_10);
    float _S99 = dot(_S98, p_1);

#line 448
    float4 _S100 = fogWord_1(base_1 + 1U, kernelContext_10);

#line 448
    float _S101 = dot(_S100, p_1);

#line 448
    float4 _S102 = fogWord_1(base_1 + 2U, kernelContext_10);
    float _S103 = dot(_S102, p_1);

#line 449
    float4 _S104 = fogWord_1(base_1 + 3U, kernelContext_10);

#line 449
    float _S105 = dot(_S104, p_1);
    if(_S105 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S99, _S101) / float2(_S105) ;
    float _S106 = uv_1.x;

#line 455
    bool _S107;

#line 455
    if(_S106 < 0.0)
    {

#line 455
        _S107 = true;

#line 455
    }
    else
    {

#line 455
        _S107 = _S106 > 1.0;

#line 455
    }

#line 455
    if(_S107)
    {

#line 455
        _S107 = true;

#line 455
    }
    else
    {

#line 455
        _S107 = (uv_1.y) < 0.0;

#line 455
    }

#line 455
    if(_S107)
    {

#line 455
        _S107 = true;

#line 455
    }
    else
    {

#line 455
        _S107 = (uv_1.y) > 1.0;

#line 455
    }

#line 455
    if(_S107)
    {
        return 1.0;
    }
    float reference_3 = _S103 / _S105;
    float2 t_4 = uv_1 * float2(_S97.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 462
    float _S108 = fogLampLit_0(reference_3, f_1, _S97, kernelContext_10);

#line 462
    float _S109 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S97, kernelContext_10);

    float _S110 = a_1.x;

#line 463
    float top_1 = mix(_S108, _S109, _S110);

#line 463
    float _S111 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S97, kernelContext_10);

#line 463
    float _S112 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S97, kernelContext_10);



    return mix(top_1, mix(_S111, _S112, _S110), a_1.y);
}


#line 498
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_11)
{

#line 499
    uint _S113 = lamp_1->kind_0;

    bool _S114 = (lamp_1->kind_0) == 2U;

#line 501
    bool cone_0;

#line 501
    if(_S114)
    {

#line 501
        cone_0 = true;

#line 501
    }
    else
    {

#line 501
        cone_0 = _S113 == 3U;

#line 501
    }

#line 501
    bool _S115;
    if(!cone_0)
    {

#line 502
        _S115 = _S113 != 1U;

#line 502
    }
    else
    {

#line 502
        _S115 = false;

#line 502
    }

#line 502
    if(_S115)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_3 = window_0 * window_0;

#line 511
    float shape_4;
    if(cone_0)
    {

#line 512
        float _S116 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));



        if(_S114)
        {

#line 516
            shape_4 = _S116 * _S116;

#line 516
        }
        else
        {

#line 516
            shape_4 = _S116;

#line 516
        }

#line 516
        shape_4 = shape_3 * shape_4;

#line 512
    }
    else
    {

#line 512
        shape_4 = shape_3;

#line 512
    }

#line 518
    if(shape_4 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S117 = lamp_1->intensity_0 * shape_4 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 523
    float _S118 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_11);


    return lamp_1->color_0 * float3((_S117 * _S118)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_1, KernelContext_0 thread* kernelContext_12)
{

    thread uint first_1 = 0U;
    thread uint count_1 = 0U;

#line 534
    float _S119 = medium_1->scattered_0;

#line 534
    bool _S120;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 535
        _S120 = true;

#line 535
    }
    else
    {

#line 535
        bool _S121 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_1, kernelContext_12);

#line 535
        _S120 = !_S121;

#line 535
    }

)cy_msl"
    R"cy_msl(#line 535
    if(_S120)
    {
        return float3(0.0) ;
    }
    float _S122 = medium_1->scatteredAnisotropy_0 / max(_S119, 9.99999971718068537e-10);

#line 539
    float4 _S123 = fogWord_0(130U, kernelContext_12);
    uint _S124 = uint(_S123.x);

#line 540
    float4 _S125 = fogWord_0(133U, kernelContext_12);
    uint _S126 = uint(_S125.y);
    float3 _S127 = float3(0.0) ;

#line 542
    uint entry_1 = 0U;

#line 542
    float3 arriving_0 = _S127;
    for(;;)
    {

#line 543
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 543
            break;
        }
        if(entry_1 >= count_1)
        {

#line 545
            _S120 = true;

#line 545
        }
        else
        {

#line 545
            _S120 = (first_1 + entry_1) >= _S126;

#line 545
        }

#line 545
        if(_S120)
        {
            break;
        }
        uint index_2 = kernelContext_12->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_2 < _S124)
        {

#line 550
            thread Light_0 _S128 = kernelContext_12->cyFogSet_0->lights_0[index_2];

#line 550
            float3 _S129 = fogLampAt_0(&_S128, middle_1, direction_4, length_2, radius_2, _S122, across_1, kernelContext_12);

#line 550
            arriving_0 = arriving_0 + _S129;

#line 550
        }

#line 543
        entry_1 = entry_1 + 1U;

#line 543
    }

#line 556
    return medium_1->scattering_0 * arriving_0;
}


#line 623
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
};


#line 611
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


#line 631
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_1, float step_1, float across_2, KernelContext_0 thread* kernelContext_13)
{

#line 631
    float3 _S130 = column_1->direction_1;

    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_1) ;
    float3 _S131 = point_0 + frame_0->worldOffset_0;

#line 634
    FogMediumSample_0 _S132 = fogSampleMedium_0(_S131, column_1->cosToSun_0, kernelContext_13);

#line 634
    float _S133 = fogShadowVisibility_0(point_0, kernelContext_13);

#line 634
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 636
        float3 _S134 = fogIndirectAt_0(_S131, kernelContext_13);

#line 636
        lit_0 = _S134;

#line 636
    }
    else
    {

#line 636
        lit_0 = frame_0->ambient_0;

#line 636
    }
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = _S132.extinction_0;
    (&sample_2)->source_0 = _S132.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S133)  + _S132.scattering_0 * lit_0 + _S132.emission_0;

    if(frame_0->lamps_0)
    {
        float _S135 = along_1 * column_1->forwardCosine_0;

        float _S136 = max(along_1 * frame_0->froxelHalfWidth_0, 0.05000000074505806);

#line 645
        thread FogMediumSample_0 _S137 = _S132;

#line 645
        float3 _S138 = fogLampLight_0(&_S137, column_1->ndc_0, _S135, point_0, _S130, step_1, _S136, across_2, kernelContext_13);

#line 643
        (&sample_2)->source_0 = (&sample_2)->source_0 + _S138;

#line 641
    }

#line 647
    return sample_2;
}


#line 921
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 921
    thread KernelContext_0 kernelContext_14;

#line 921
    (&kernelContext_14)->cyFogSet_0 = cyFogSet_1;

#line 921
    float4 _S139 = fogWord_0(0U, &kernelContext_14);

#line 921
    float4 _S140 = fogWord_0(1U, &kernelContext_14);

#line 921
    float4 _S141 = fogWord_0(2U, &kernelContext_14);

#line 921
    float4 _S142 = fogWord_0(3U, &kernelContext_14);

#line 921
    float4 _S143 = fogWord_0(4U, &kernelContext_14);

#line 928
    uint width_0 = uint(_S142.x);
    uint height_0 = uint(_S142.y);
    uint _S144 = uint(_S142.z);
    uint _S145 = id_0.x;

#line 931
    bool _S146;

#line 931
    if(_S145 == 0U)
    {

#line 931
        _S146 = (id_0.y) == 0U;

#line 931
    }
    else
    {

#line 931
        _S146 = false;

#line 931
    }

#line 931
    uint slice_1;

#line 931
    if(_S146)
    {

#line 931
        slice_1 = 0U;

#line 942
        for(;;)
        {

#line 942
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 942
                break;
            }
            uint2 _S147 = uint2(slice_1, 0U);

#line 944
            float4 _S148 = fogWord_0(slice_1, &kernelContext_14);

#line 944
            (&kernelContext_14)->cyFogSet_0->output_0.write(_S148,_S147);

#line 942
            slice_1 = slice_1 + 1U;

#line 942
        }

#line 931
    }

#line 948
    if(_S145 >= width_0)
    {

#line 948
        _S146 = true;

#line 948
    }
    else
    {

#line 948
        _S146 = (id_0.y) >= height_0;

#line 948
    }

#line 948
    if(_S146)
    {
        return;
    }

#line 950
    FogColumn_0 _S149 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S139, _S140, _S141, _S142, &kernelContext_14);

#line 956
    thread FogFrameLight_0 frame_1;

#line 956
    float4 _S150 = fogWord_0(5U, &kernelContext_14);
    (&frame_1)->eye_0 = _S150.xyz;

#line 957
    float4 _S151 = fogWord_0(6U, &kernelContext_14);
    (&frame_1)->worldOffset_0 = _S151.xyz;

#line 958
    float4 _S152 = fogWord_0(8U, &kernelContext_14);
    (&frame_1)->sunIlluminance_0 = _S152.xyz;

)cy_msl"
    R"cy_msl(#line 959
    float4 _S153 = fogWord_0(9U, &kernelContext_14);
    (&frame_1)->ambient_0 = _S153.xyz;

#line 960
    float4 _S154 = fogWord_0(9U, &kernelContext_14);
    (&frame_1)->indirect_0 = (_S154.w) > 0.5;

#line 961
    float4 _S155 = fogWord_0(8U, &kernelContext_14);
    (&frame_1)->lamps_0 = (_S155.w) > 0.5;
    (&frame_1)->froxelHalfWidth_0 = _S140.w / float(width_0);
    uint _S156 = max(uint(_S143.z), 1U);

#line 979
    float3 _S157 = float3(0.0) ;

#line 979
    float previous_0 = 0.0;

#line 979
    slice_1 = 0U;

#line 979
    float carried_0 = 1.0;

#line 979
    float3 scattered_2 = _S157;
    for(;;)
    {

#line 980
        if(slice_1 < _S144)
        {
        }
        else
        {

#line 980
            break;
        }
        float distance_1 = fogSliceDepth_0(_S142, _S143, slice_1) / _S149.forwardCosine_0;

#line 989
        float _S158 = max(distance_1 - previous_0, 0.0) / float(_S156);

#line 989
        uint sub_0 = 0U;

#line 998
        for(;;)
        {

#line 998
            if(sub_0 < _S156)
            {
            }
            else
            {

#line 998
                break;
            }

#line 1009
            float along_2 = previous_0 + (float(sub_0) + 0.5) * _S158;

#line 1009
            thread FogFrameLight_0 _S159 = frame_1;

#line 1009
            thread FogColumn_0 _S160 = _S149;

#line 1009
            FogLitSample_0 _S161 = fogLitAt_0(&_S159, &_S160, along_2, _S158, 0.0, &kernelContext_14);

#line 1025
            float extinction_3 = max(_S161.extinction_2, 0.0) * _S158;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1026
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1028
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S161.extinction_2, 9.99999997475242708e-07);

#line 1028
            }
            else
            {

#line 1028
                integrated_0 = _S158;

#line 1028
            }

            float3 scattered_3 = scattered_2 + _S161.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 998
            sub_0 = sub_0 + 1U;

#line 998
            carried_0 = carried_1;

#line 998
            scattered_2 = scattered_3;

#line 998
        }

#line 1040
        uint row_0 = 1U + slice_1 * height_0 + id_0.y;
        (&kernelContext_14)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S145, row_0));
        (&kernelContext_14)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_0 + _S145, row_0));

#line 980
        uint slice_2 = slice_1 + 1U;

#line 980
        previous_0 = distance_1;

#line 980
        slice_1 = slice_2;

#line 980
    }

#line 1045
    return;
}

)cy_msl";

/// volumetric_fog_table.metal, 40102 bytes.
inline constexpr char kVolumetricFogTableMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 34 "src/rendering/shaders/cy/light.slang"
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


#line 118 "src/rendering/fog/shaders/fog_march.slang"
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


#line 118
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 152
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 152
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 589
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

#line 599
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 604
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 603
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 605
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 193
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S4 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S4) / _S4, max(shape_1.w, 1.0)));
}


#line 63 "src/rendering/shaders/cy/aerial_perspective.slang"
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

#line 84
    uint x0_0 = uint(_S8);
    float _S9 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S9);
    uint _S10 = min(x0_0 + 1U, uint(_S6) - 1U);
    uint _S11 = min(y0_0 + 1U, uint(_S7) - 1U);



    float3 _S12 = float3((_S8 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_1, shape_4, slice_3, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_1, shape_4, slice_3, _S10, y0_0, which_1), _S12), mix(cyAerialFetch_0(table_words_1, shape_4, slice_3, x0_0, _S11, which_1), cyAerialFetch_0(table_words_1, shape_4, slice_3, _S10, _S11, which_1), _S12), float3((_S9 - float(y0_0))) );
}


#line 42
struct CyAerialPerspective_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 99
CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_2, float3 offset_0)
{
    thread CyAerialPerspective_0 result_0;
    float3 _S13 = float3(1.0) ;

#line 102
    (&result_0)->transmittance_0 = _S13;
    float3 _S14 = float3(0.0) ;

#line 103
    (&result_0)->inScattering_0 = _S14;

    float4 forward_1 = table_words_2[int(0)];
    float4 right_1 = table_words_2[int(1)];
    float4 up_1 = table_words_2[int(2)];
    float4 shape_5 = table_words_2[int(3)];
    float4 planes_2 = table_words_2[int(4)];
    float depth_0 = dot(offset_0, forward_1.xyz);

#line 110
    bool _S15;
    if((forward_1.w) < 0.5)
    {

#line 111
        _S15 = true;

#line 111
    }
    else
    {

#line 111
        _S15 = depth_0 <= 0.0;

#line 111
    }

#line 111
    if(_S15)
    {
        return result_0;
    }



    float2 texel_1 = float2((dot(offset_0, right_1.xyz) / (depth_0 * right_1.w) * 0.5 + 0.5) * shape_5.x - 0.5, (dot(offset_0, up_1.xyz) / (depth_0 * up_1.w) * 0.5 + 0.5) * shape_5.y - 0.5);



    float _S16 = shape_5.z;

#line 122
    uint last_0 = uint(_S16) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_5, planes_2, 0.0);



    float _S17 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

#line 127
    float fraction_0;

#line 127
    uint farSlice_0;

#line 127
    float3 nearT_0;

#line 127
    float3 nearS_0;
    if(depth_0 > first_0)
    {
        float _S18 = planes_2.x;


        uint _S19 = min(uint(max(pow(saturate((depth_0 - _S18) / max(planes_2.y - _S18, 9.99999997475242708e-07)), 1.0 / max(shape_5.w, 1.0)) * _S16 - 1.0, 0.0)), last_0);

#line 133
        float3 _S20 = cyAerialPlane_0(table_words_2, shape_5, _S19, texel_1, 0U);

#line 133
        float3 _S21 = cyAerialPlane_0(table_words_2, shape_5, _S19, texel_1, 1U);


        uint _S22 = _S19 + 1U;

#line 136
        uint _S23 = min(_S22, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_5, planes_2, float(_S19));
        float farEdge_0 = cyAerialSliceDepth_0(shape_5, planes_2, float(_S22));
        if(_S19 == last_0)
        {

#line 139
            fraction_0 = 1.0;

#line 139
        }
        else
        {

#line 139
            fraction_0 = saturate((depth_0 - nearEdge_0) / max(farEdge_0 - nearEdge_0, 9.99999997475242708e-07));

#line 139
        }

#line 139
        farSlice_0 = _S23;

#line 139
        nearT_0 = _S20;

#line 139
        nearS_0 = _S21;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S13;

#line 128
        fraction_0 = _S17;

#line 128
        nearS_0 = _S14;

#line 128
    }

#line 128
    float3 _S24 = cyAerialPlane_0(table_words_2, shape_5, farSlice_0, texel_1, 1U);

#line 143
    float3 _S25 = float3(fraction_0) ;

#line 143
    (&result_0)->transmittance_0 = mix(nearT_0, cyAerialPlane_0(table_words_2, shape_5, farSlice_0, texel_1, 0U), _S25);
    (&result_0)->inScattering_0 = mix(nearS_0, _S24, _S25);
    return result_0;
}

)cy_msl"
    R"cy_msl(
#line 568 "src/rendering/fog/shaders/fog_march.slang"
void fogAirStretch_0(float3 direction_2, float nearDistance_0, float farDistance_0, float3 thread* extinction_0, float3 thread* source_0, KernelContext_0 thread* kernelContext_3)
{

#line 569
    float4 device* table_words_3 = kernelContext_3->cyFogSet_0->air_0;

#line 569
    CyAerialPerspective_0 _S26 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(nearDistance_0) );

#line 569
    CyAerialPerspective_0 _S27 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(farDistance_0) );

#line 576
    float3 _S28 = float3(9.99999997475242708e-07) ;

#line 576
    float3 nearT_1 = max(_S26.transmittance_0, _S28);

    float3 added_0 = max(_S27.inScattering_0 - _S26.inScattering_0, float3(0.0) ) / nearT_1;

#line 578
    float3 _S29 = float3(max(farDistance_0 - nearDistance_0, 9.99999997475242708e-07)) ;
    float3 _S30 = - log(max(saturate(_S27.transmittance_0 / nearT_1), _S28)) / _S29;

#line 579
    *extinction_0 = _S30;
    float3 x_1 = _S30 * _S29;
    float _S31 = x_1.x;

#line 581
    float _S32;

#line 581
    if(_S31 < 0.00100000004749745)
    {

#line 581
        _S32 = 1.0 - 0.5 * _S31;

#line 581
    }
    else
    {

#line 581
        _S32 = (1.0 - exp(- _S31)) / _S31;

#line 581
    }
    float _S33 = x_1.y;

#line 582
    float _S34;

#line 582
    if(_S33 < 0.00100000004749745)
    {

#line 582
        _S34 = 1.0 - 0.5 * _S33;

#line 582
    }
    else
    {

#line 582
        _S34 = (1.0 - exp(- _S33)) / _S33;

#line 582
    }
    float _S35 = x_1.z;

#line 583
    float _S36;

#line 583
    if(_S35 < 0.00100000004749745)
    {

#line 583
        _S36 = 1.0 - 0.5 * _S35;

#line 583
    }
    else
    {

#line 583
        _S36 = (1.0 - exp(- _S35)) / _S35;

#line 583
    }
    *source_0 = added_0 / (_S29 * float3(_S32, _S34, _S36));
    return;
}


#line 209
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S37 = q_0.xyz;

#line 211
    float3 t_0 = cross(_S37, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S37, t_0);
}


float fogInsideDistance_0(float shape_6, float3 size_0, float3 local_0)
{
    float _S38 = local_0.x;

#line 218
    float _S39 = local_0.z;

#line 218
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


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S42 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S42;
    v_1.x = v_1.x + _S42.y * _S42.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S43 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S43;
    v_1.x = v_1.x + _S43.y * _S43.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 237 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S44 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S45 = uint3(int3(cell_1));

#line 242
    uint corner_0 = 0U;

#line 242
    float sum_0 = 0.0;

    for(;;)
    {

#line 244
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 244
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S44, _S44, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S45 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 244
        corner_0 = corner_0 + 1U;

#line 244
        sum_0 = sum_1;

#line 244
    }

#line 251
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

#line 262
    uint octave_0 = 0U;

#line 262
    float mixed_0 = 0.0;


    for(;;)
    {

#line 265
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 265
            break;
        }
        uint _S47 = octave_0 + 1U;

#line 267
        float mixed_1 = mixed_0 + fogValueNoise_0(_S46 * float3(float(_S47)) ) * (float(2U - octave_0) / 3.0);

#line 265
        octave_0 = _S47;

#line 265
        mixed_0 = mixed_1;

#line 265
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 200
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_1 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_1 * clamped_1;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_1 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 272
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

#line 305
    (&sample_1)->scattering_0 = _S48;
    (&sample_1)->sunScattering_0 = _S48;
    (&sample_1)->emission_0 = _S48;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 309
    float4 _S49 = fogWord_0(15U, kernelContext_4);

#line 309
    float4 _S50 = fogWord_0(6U, kernelContext_4);

#line 314
    uint _S51 = min(uint(_S50.w), 16U);
    float _S52 = _S49.x;

#line 315
    uint entry_0;

#line 315
    if(_S52 > 0.0)
    {

#line 315
        entry_0 = 0U;

#line 315
    }
    else
    {

#line 315
        entry_0 = 1U;

#line 315
    }

#line 315
    for(;;)
    {

#line 315
        if(entry_0 <= _S51)
        {
        }
        else
        {

#line 315
            break;
        }

#line 321
        thread float4 emission_2 = float4(0.0) ;

#line 321
        float strength_1;

#line 321
        float density_0;

#line 321
        float4 noise_1;

#line 321
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S53 = max(world_1.y - _S49.y, 0.0);

#line 324
            float4 _S54 = fogWord_0(16U, kernelContext_4);

            float _S55 = exp(- _S53 / max(_S49.z, 0.00100000004749745));
            float4 _S56 = float4(_S54.xyz, _S52);
            emission_2.w = _S49.w;
            float _S57 = _S54.w;

#line 329
            float4 _S58 = fogWord_0(17U, kernelContext_4);

#line 329
            strength_1 = _S57;

#line 329
            noise_1 = _S58;

#line 329
            medium_0 = _S56;

#line 329
            density_0 = _S55;

#line 322
        }
        else
        {

#line 334
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 334
            float4 _S59 = fogWord_0(base_0, kernelContext_4);

#line 334
            float4 _S60 = fogWord_0(base_0 + 1U, kernelContext_4);

#line 334
            float4 _S61 = fogWord_0(base_0 + 4U, kernelContext_4);



            float inside_0 = fogInsideDistance_0(_S59.w, _S60.xyz, fogRotate_0(_S61, world_1 - _S59.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 315
                continue;
            }

#line 343
            float _S62 = _S60.w;

#line 343
            if(_S62 <= 0.0)
            {

#line 343
                strength_1 = 1.0;

#line 343
            }
            else
            {

#line 343
                strength_1 = saturate(inside_0 / _S62);

#line 343
            }

#line 343
            float4 _S63 = fogWord_0(base_0 + 2U, kernelContext_4);

#line 343
            float4 _S64 = fogWord_0(base_0 + 3U, kernelContext_4);

            emission_2 = _S64;

#line 345
            float4 _S65 = fogWord_0(base_0 + 5U, kernelContext_4);

#line 345
            float4 _S66 = fogWord_0(base_0 + 6U, kernelContext_4);

#line 343
            float _S67 = strength_1;

#line 343
            strength_1 = _S66.x;

#line 343
            noise_1 = _S65;

#line 343
            medium_0 = _S63;

#line 343
            density_0 = _S67;

#line 322
        }

#line 322
        float density_1;

#line 351
        if(strength_1 > 0.0)
        {

#line 351
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 351
        }
        else
        {

#line 351
            density_1 = density_0;

#line 351
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 315
        entry_0 = entry_0 + 1U;

#line 315
    }

#line 358
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_2, int extent_0, KernelContext_0 thread* kernelContext_5)
{
    int _S68 = extent_0 - int(1);
    int3 _S69 = int3(clamp(texel_2, int2(int(0), int(0)), int2(_S68, _S68)), int(0));

#line 364
    float _S70;

#line 364
    if(reference_0 >= ((kernelContext_5->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S69)).xy), uint(((_S69)).z)).x))
    {

#line 364
        _S70 = 1.0;

#line 364
    }
    else
    {

#line 364
        _S70 = 0.0;

#line 364
    }

#line 364
    return _S70;
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_6)
{

#line 368
    float4 _S71 = fogWord_1(7U, kernelContext_6);

    if((_S71.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 374
    float4 _S72 = fogWord_1(10U, kernelContext_6);
    float _S73 = dot(_S72, p_0);

#line 375
    float4 _S74 = fogWord_1(11U, kernelContext_6);

#line 375
    float _S75 = dot(_S74, p_0);

#line 375
    float4 _S76 = fogWord_1(12U, kernelContext_6);

#line 375
    float _S77 = dot(_S76, p_0);

#line 375
    float4 _S78 = fogWord_1(13U, kernelContext_6);
    float _S79 = dot(_S78, p_0);
    if(_S79 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S73, _S75) / float2(_S79) ;
    float _S80 = uv_0.x;

#line 382
    bool _S81;

#line 382
    if(_S80 < 0.0)
    {

#line 382
        _S81 = true;

#line 382
    }
    else
    {

#line 382
        _S81 = _S80 > 1.0;

#line 382
    }

#line 382
    if(_S81)
    {

#line 382
        _S81 = true;

#line 382
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 382
        _S81 = (uv_0.y) < 0.0;

#line 382
    }

#line 382
    if(_S81)
    {

#line 382
        _S81 = true;

#line 382
    }
    else
    {

#line 382
        _S81 = (uv_0.y) > 1.0;

#line 382
    }

#line 382
    if(_S81)
    {
        return 1.0;
    }

#line 384
    float4 _S82 = fogWord_1(14U, kernelContext_6);


    float reference_1 = _S77 / _S79 + _S82.x;
    float size_1 = _S82.y;
    int extent_1 = int(size_1);
    float2 t_2 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S83 = int2(f_0);
    float2 a_0 = t_2 - f_0;

#line 393
    float _S84 = fogLit_0(reference_1, _S83, extent_1, kernelContext_6);

#line 393
    float _S85 = fogLit_0(reference_1, _S83 + int2(int(1), int(0)), extent_1, kernelContext_6);

    float _S86 = a_0.x;

#line 394
    float top_0 = mix(_S84, _S85, _S86);

#line 394
    float _S87 = fogLit_0(reference_1, _S83 + int2(int(0), int(1)), extent_1, kernelContext_6);

#line 394
    float _S88 = fogLit_0(reference_1, _S83 + int2(int(1), int(1)), extent_1, kernelContext_6);



    return mix(top_0, mix(_S87, _S88, _S86), a_0.y);
}


#line 159
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_7)
{

#line 159
    float4 _S89 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_7);


    return _S89.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_8)
{

#line 165
    float4 _S90 = fogWord_1(212U, kernelContext_8);

#line 165
    float4 _S91 = fogWord_1(213U, kernelContext_8);

#line 170
    float3 _S92 = _S91.xyz;

#line 170
    float3 coordinate_0 = clamp((world_2 - _S90.xyz) / float3(max(_S90.w, 9.99999997475242708e-07)) , float3(0.0) , _S92 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S93 = uint3(lowF_0);

#line 172
    uint3 _S94 = uint3(1U) ;
    uint3 high_0 = min(_S93 + _S94, uint3(_S92) - _S94);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S95 = _S93.x;

#line 175
    uint _S96 = _S93.y;

#line 175
    uint _S97 = _S93.z;

#line 175
    float3 _S98 = fogIndirectPoint_0(uint3(_S95, _S96, _S97), _S91, kernelContext_8);
    uint _S99 = high_0.x;

#line 176
    float3 _S100 = fogIndirectPoint_0(uint3(_S99, _S96, _S97), _S91, kernelContext_8);
    uint _S101 = high_0.y;

#line 177
    float3 _S102 = fogIndirectPoint_0(uint3(_S95, _S101, _S97), _S91, kernelContext_8);

#line 177
    float3 _S103 = fogIndirectPoint_0(uint3(_S99, _S101, _S97), _S91, kernelContext_8);

    uint _S104 = high_0.z;

#line 179
    float3 _S105 = fogIndirectPoint_0(uint3(_S95, _S96, _S104), _S91, kernelContext_8);

#line 179
    float3 _S106 = fogIndirectPoint_0(uint3(_S99, _S96, _S104), _S91, kernelContext_8);

#line 179
    float3 _S107 = fogIndirectPoint_0(uint3(_S95, _S101, _S104), _S91, kernelContext_8);

#line 179
    float3 _S108 = fogIndirectPoint_0(uint3(_S99, _S101, _S104), _S91, kernelContext_8);

#line 179
    float3 _S109 = float3(t_3.x) ;



    float3 x00_0 = _S98 + (_S100 - _S98) * _S109;

    float3 x01_0 = _S105 + (_S106 - _S105) * _S109;

#line 185
    float3 _S110 = float3(t_3.y) ;

    float3 y0_1 = x00_0 + (_S102 + (_S103 - _S102) * _S109 - x00_0) * _S110;

    return y0_1 + (x01_0 + (_S107 + (_S108 - _S107) * _S109 - x01_0) * _S110 - y0_1) * float3(t_3.z) ;
}


#line 10 "src/rendering/shaders/cy/cluster.slang"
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


#line 36
uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}


#line 403 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_1, uint thread* count_0, KernelContext_0 thread* kernelContext_9)
{

#line 403
    float4 _S111 = fogWord_0(130U, kernelContext_9);

#line 403
    float4 _S112 = fogWord_0(131U, kernelContext_9);

#line 403
    float4 _S113 = fogWord_0(132U, kernelContext_9);

#line 403
    float4 _S114 = fogWord_0(133U, kernelContext_9);

#line 409
    thread ClusterGrid_0 grid_2;
    uint3 _S115 = uint3(_S112.xyz);

#line 410
    (&grid_2)->dimensions_0 = _S115;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S111.z);
    (&grid_2)->nearPlane_0 = _S113.x;
    (&grid_2)->farPlane_0 = _S113.y;
    (&grid_2)->sliceScale_0 = _S113.z;
    (&grid_2)->sliceBias_0 = _S113.w;
    *first_1 = 0U;
    *count_0 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S112.xy), _S115.xy - uint2(1U) );

#line 419
    thread ClusterGrid_0 _S116 = grid_2;

#line 419
    uint _S117 = clusterSliceOf_0(&_S116, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S117);

#line 420
    thread ClusterGrid_0 _S118 = grid_2;

#line 420
    uint _S119 = clusterIndexOf_0(&_S118, coord_1);
    uint header_0 = _S119 * uint(_S111.w);
    if(header_0 >= uint(_S114.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_9->cyFogSet_0->clusterHeaders_0[header_0];
    *first_1 = list_0.x;
    uint _S120 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 428
    *count_0 = _S120;

#line 428
    bool _S121;
    if(_S120 > 0U)
    {

#line 429
        _S121 = (*first_1) < uint(_S114.y);

#line 429
    }
    else
    {

#line 429
        _S121 = false;

#line 429
    }

#line 429
    return _S121;
}


#line 484
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 484
    float2 _S122 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S122.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S122.y) / scale_0) / blur_0);
}


#line 471
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_3, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_3);

    float _S123 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S124 = max(length_0, 0.00009999999747379);


    float _S125 = _S123 * _S124;

#line 479
    return atan2(_S125, _S123 * _S123 + (-0.5 * _S124 - along_0) * (0.5 * _S124 - along_0)) / _S125;
}


#line 432
float fogLampLit_0(float reference_2, float2 texel_3, float4 tile_1, KernelContext_0 thread* kernelContext_10)
{

    int3 _S126 = int3(int2(tile_1.xy + clamp(texel_3, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 435
    float _S127;

#line 435
    if(reference_2 >= ((kernelContext_10->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S126)).xy), uint(((_S126)).z)).x))
    {

)cy_msl"
    R"cy_msl(#line 435
        _S127 = 1.0;

#line 435
    }
    else
    {

#line 435
        _S127 = 0.0;

#line 435
    }

#line 435
    return _S127;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_11)
{

#line 439
    float4 _S128 = fogWord_1(130U, kernelContext_11);

    if(slot_0 >= (min(uint(_S128.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 445
    float4 _S129 = fogWord_1(base_1 + 4U, kernelContext_11);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S129.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 447
    float4 _S130 = fogWord_1(base_1, kernelContext_11);
    float _S131 = dot(_S130, p_1);

#line 448
    float4 _S132 = fogWord_1(base_1 + 1U, kernelContext_11);

#line 448
    float _S133 = dot(_S132, p_1);

#line 448
    float4 _S134 = fogWord_1(base_1 + 2U, kernelContext_11);
    float _S135 = dot(_S134, p_1);

#line 449
    float4 _S136 = fogWord_1(base_1 + 3U, kernelContext_11);

#line 449
    float _S137 = dot(_S136, p_1);
    if(_S137 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S131, _S133) / float2(_S137) ;
    float _S138 = uv_1.x;

#line 455
    bool _S139;

#line 455
    if(_S138 < 0.0)
    {

#line 455
        _S139 = true;

#line 455
    }
    else
    {

#line 455
        _S139 = _S138 > 1.0;

#line 455
    }

#line 455
    if(_S139)
    {

#line 455
        _S139 = true;

#line 455
    }
    else
    {

#line 455
        _S139 = (uv_1.y) < 0.0;

#line 455
    }

#line 455
    if(_S139)
    {

#line 455
        _S139 = true;

#line 455
    }
    else
    {

#line 455
        _S139 = (uv_1.y) > 1.0;

#line 455
    }

#line 455
    if(_S139)
    {
        return 1.0;
    }
    float reference_3 = _S135 / _S137;
    float2 t_4 = uv_1 * float2(_S129.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 462
    float _S140 = fogLampLit_0(reference_3, f_1, _S129, kernelContext_11);

#line 462
    float _S141 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S129, kernelContext_11);

    float _S142 = a_1.x;

#line 463
    float top_1 = mix(_S140, _S141, _S142);

#line 463
    float _S143 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S129, kernelContext_11);

#line 463
    float _S144 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S129, kernelContext_11);



    return mix(top_1, mix(_S143, _S144, _S142), a_1.y);
}


#line 498
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_4, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_12)
{

#line 499
    uint _S145 = lamp_1->kind_0;

    bool _S146 = (lamp_1->kind_0) == 2U;

#line 501
    bool cone_0;

#line 501
    if(_S146)
    {

#line 501
        cone_0 = true;

#line 501
    }
    else
    {

#line 501
        cone_0 = _S145 == 3U;

#line 501
    }

#line 501
    bool _S147;
    if(!cone_0)
    {

#line 502
        _S147 = _S145 != 1U;

#line 502
    }
    else
    {

#line 502
        _S147 = false;

#line 502
    }

#line 502
    if(_S147)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_7 = window_0 * window_0;

#line 511
    float shape_8;
    if(cone_0)
    {

#line 512
        float _S148 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));



        if(_S146)
        {

#line 516
            shape_8 = _S148 * _S148;

#line 516
        }
        else
        {

#line 516
            shape_8 = _S148;

#line 516
        }

#line 516
        shape_8 = shape_7 * shape_8;

#line 512
    }
    else
    {

#line 512
        shape_8 = shape_7;

#line 512
    }

#line 518
    if(shape_8 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S149 = lamp_1->intensity_0 * shape_8 * fogMeanInverseSquare_0(towards_1, direction_4, length_1, radius_1) * fogPhase_0(g_2, dot(direction_4, toLamp_1));

#line 523
    float _S150 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_12);


    return lamp_1->color_0 * float3((_S149 * _S150)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_5, float length_2, float radius_2, float across_1, KernelContext_0 thread* kernelContext_13)
{

    thread uint first_2 = 0U;
    thread uint count_1 = 0U;

#line 534
    float _S151 = medium_1->scattered_0;

#line 534
    bool _S152;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 535
        _S152 = true;

#line 535
    }
    else
    {

#line 535
        bool _S153 = fogLampList_0(ndc_2, viewDepth_2, &first_2, &count_1, kernelContext_13);

#line 535
        _S152 = !_S153;

#line 535
    }

)cy_msl"
    R"cy_msl(#line 535
    if(_S152)
    {
        return float3(0.0) ;
    }
    float _S154 = medium_1->scatteredAnisotropy_0 / max(_S151, 9.99999971718068537e-10);

#line 539
    float4 _S155 = fogWord_0(130U, kernelContext_13);
    uint _S156 = uint(_S155.x);

#line 540
    float4 _S157 = fogWord_0(133U, kernelContext_13);
    uint _S158 = uint(_S157.y);
    float3 _S159 = float3(0.0) ;

#line 542
    uint entry_1 = 0U;

#line 542
    float3 arriving_0 = _S159;
    for(;;)
    {

#line 543
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 543
            break;
        }
        if(entry_1 >= count_1)
        {

#line 545
            _S152 = true;

#line 545
        }
        else
        {

#line 545
            _S152 = (first_2 + entry_1) >= _S158;

#line 545
        }

#line 545
        if(_S152)
        {
            break;
        }
        uint index_2 = kernelContext_13->cyFogSet_0->clusterIndices_0[first_2 + entry_1];
        if(index_2 < _S156)
        {

#line 550
            thread Light_0 _S160 = kernelContext_13->cyFogSet_0->lights_0[index_2];

#line 550
            float3 _S161 = fogLampAt_0(&_S160, middle_1, direction_5, length_2, radius_2, _S154, across_1, kernelContext_13);

#line 550
            arriving_0 = arriving_0 + _S161;

#line 550
        }

#line 543
        entry_1 = entry_1 + 1U;

#line 543
    }

#line 556
    return medium_1->scattering_0 * arriving_0;
}


#line 623
struct FogLitSample_0
{
    float extinction_3;
    float3 source_1;
};


#line 611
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


#line 631
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_1, float step_1, float across_2, KernelContext_0 thread* kernelContext_14)
{

#line 631
    float3 _S162 = column_1->direction_1;

    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_1) ;
    float3 _S163 = point_0 + frame_0->worldOffset_0;

#line 634
    FogMediumSample_0 _S164 = fogSampleMedium_0(_S163, column_1->cosToSun_0, kernelContext_14);

#line 634
    float _S165 = fogShadowVisibility_0(point_0, kernelContext_14);

#line 634
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 636
        float3 _S166 = fogIndirectAt_0(_S163, kernelContext_14);

#line 636
        lit_0 = _S166;

#line 636
    }
    else
    {

#line 636
        lit_0 = frame_0->ambient_0;

#line 636
    }
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_3 = _S164.extinction_1;
    (&sample_2)->source_1 = _S164.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S165)  + _S164.scattering_0 * lit_0 + _S164.emission_0;

    if(frame_0->lamps_0)
    {
        float _S167 = along_1 * column_1->forwardCosine_0;

        float _S168 = max(along_1 * frame_0->froxelHalfWidth_0, 0.05000000074505806);

#line 645
        thread FogMediumSample_0 _S169 = _S164;

#line 645
        float3 _S170 = fogLampLight_0(&_S169, column_1->ndc_0, _S167, point_0, _S162, step_1, _S168, across_2, kernelContext_14);

#line 643
        (&sample_2)->source_1 = (&sample_2)->source_1 + _S170;

#line 641
    }

#line 647
    return sample_2;
}


#line 921
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 921
    thread KernelContext_0 kernelContext_15;

#line 921
    (&kernelContext_15)->cyFogSet_0 = cyFogSet_1;

#line 921
    float4 _S171 = fogWord_0(0U, &kernelContext_15);

#line 921
    float4 _S172 = fogWord_0(1U, &kernelContext_15);

#line 921
    float4 _S173 = fogWord_0(2U, &kernelContext_15);

#line 921
    float4 _S174 = fogWord_0(3U, &kernelContext_15);

#line 921
    float4 _S175 = fogWord_0(4U, &kernelContext_15);

#line 928
    uint width_1 = uint(_S174.x);
    uint height_0 = uint(_S174.y);
    uint _S176 = uint(_S174.z);
    uint _S177 = id_0.x;

#line 931
    bool _S178;

#line 931
    if(_S177 == 0U)
    {

#line 931
        _S178 = (id_0.y) == 0U;

#line 931
    }
    else
    {

#line 931
        _S178 = false;

#line 931
    }

#line 931
    uint slice_4;

#line 931
    if(_S178)
    {

#line 931
        slice_4 = 0U;

#line 936
        for(;;)
        {

#line 936
            if(slice_4 < 4U)
            {
            }
            else
            {

#line 936
                break;
            }
            float4 device* _S179 = (&kernelContext_15)->cyFogSet_0->table_0+slice_4;

#line 938
            float4 _S180 = fogWord_0(slice_4, &kernelContext_15);

#line 938
            *_S179 = _S180;

#line 936
            slice_4 = slice_4 + 1U;

#line 936
        }



        *((&kernelContext_15)->cyFogSet_0->table_0+4U) = float4(_S175.x, _S175.y, 1.0, 0.0);

#line 931
    }

#line 948
    if(_S177 >= width_1)
    {

#line 948
        _S178 = true;

#line 948
    }
    else
    {

#line 948
        _S178 = (id_0.y) >= height_0;

#line 948
    }

#line 948
    if(_S178)
    {
        return;
    }

#line 950
    FogColumn_0 _S181 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S171, _S172, _S173, _S174, &kernelContext_15);

#line 956
    thread FogFrameLight_0 frame_1;

#line 956
    float4 _S182 = fogWord_0(5U, &kernelContext_15);
    (&frame_1)->eye_0 = _S182.xyz;

#line 957
    float4 _S183 = fogWord_0(6U, &kernelContext_15);
    (&frame_1)->worldOffset_0 = _S183.xyz;

)cy_msl"
    R"cy_msl(#line 958
    float4 _S184 = fogWord_0(8U, &kernelContext_15);
    (&frame_1)->sunIlluminance_0 = _S184.xyz;

#line 959
    float4 _S185 = fogWord_0(9U, &kernelContext_15);
    (&frame_1)->ambient_0 = _S185.xyz;

#line 960
    float4 _S186 = fogWord_0(9U, &kernelContext_15);
    (&frame_1)->indirect_0 = (_S186.w) > 0.5;

#line 961
    float4 _S187 = fogWord_0(8U, &kernelContext_15);
    (&frame_1)->lamps_0 = (_S187.w) > 0.5;
    (&frame_1)->froxelHalfWidth_0 = _S172.w / float(width_1);
    uint _S188 = max(uint(_S175.z), 1U);

#line 974
    bool _S189 = (_S175.w) > 0.5;
    float3 _S190 = float3(1.0) ;



    float3 _S191 = float3(0.0) ;

#line 979
    float previous_0 = 0.0;

#line 979
    slice_4 = 0U;

#line 979
    float3 carried_0 = _S190;

#line 979
    float3 scattered_2 = _S191;
    for(;;)
    {

#line 980
        if(slice_4 < _S176)
        {
        }
        else
        {

#line 980
            break;
        }
        float distance_1 = fogSliceDepth_0(_S174, _S175, slice_4) / _S181.forwardCosine_0;

#line 989
        float _S192 = max(distance_1 - previous_0, 0.0) / float(_S188);

        thread float3 airExtinction_0 = _S191;
        thread float3 airSource_0 = _S191;
        if(_S189)
        {

#line 993
            fogAirStretch_0(_S181.direction_1, previous_0, distance_1, &airExtinction_0, &airSource_0, &kernelContext_15);

#line 993
        }

#line 993
        uint sub_0 = 0U;

#line 998
        for(;;)
        {

#line 998
            if(sub_0 < _S188)
            {
            }
            else
            {

#line 998
                break;
            }

#line 1009
            float along_2 = previous_0 + (float(sub_0) + 0.5) * _S192;

#line 1009
            thread FogFrameLight_0 _S193 = frame_1;

#line 1009
            thread FogColumn_0 _S194 = _S181;

#line 1009
            FogLitSample_0 _S195 = fogLitAt_0(&_S193, &_S194, along_2, _S192, 0.0, &kernelContext_15);

#line 1014
            float3 extinction3_0 = (float3(max(_S195.extinction_3, 0.0))  + airExtinction_0) * float3(_S192) ;
            float3 transmitted_0 = exp(- extinction3_0);
            float3 sigma_0 = max(float3(_S195.extinction_3)  + airExtinction_0, float3(9.99999997475242708e-07) );

#line 1016
            float _S196;

            if((extinction3_0.x) > 9.99999997475242708e-07)
            {

#line 1018
                _S196 = (1.0 - transmitted_0.x) / sigma_0.x;

#line 1018
            }
            else
            {

#line 1018
                _S196 = _S192;

#line 1018
            }

#line 1018
            float _S197;
            if((extinction3_0.y) > 9.99999997475242708e-07)
            {

#line 1019
                _S197 = (1.0 - transmitted_0.y) / sigma_0.y;

#line 1019
            }
            else
            {

#line 1019
                _S197 = _S192;

#line 1019
            }

#line 1019
            float _S198;
            if((extinction3_0.z) > 9.99999997475242708e-07)
            {

#line 1020
                _S198 = (1.0 - transmitted_0.z) / sigma_0.z;

#line 1020
            }
            else
            {

#line 1020
                _S198 = _S192;

#line 1020
            }
            float3 scattered_3 = scattered_2 + (_S195.source_1 + airSource_0) * float3(_S196, _S197, _S198) * carried_0;
            float3 carried_1 = carried_0 * transmitted_0;

#line 998
            sub_0 = sub_0 + 1U;

#line 998
            carried_0 = carried_1;

#line 998
            scattered_2 = scattered_3;

#line 998
        }

#line 1037
        uint _S199 = 5U + (slice_4 * height_0 * width_1 + id_0.y * width_1 + _S177) * 2U;

#line 1037
        *((&kernelContext_15)->cyFogSet_0->table_0+_S199) = float4(carried_0, 0.0);
        *((&kernelContext_15)->cyFogSet_0->table_0+(_S199 + 1U)) = float4(scattered_2, 0.0);

#line 980
        uint slice_5 = slice_4 + 1U;

#line 980
        previous_0 = distance_1;

#line 980
        slice_4 = slice_5;

#line 980
    }

#line 1045
    return;
}

)cy_msl";

/// volumetric_fog_history.metal, 49029 bytes.
inline constexpr char kVolumetricFogHistoryMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 34 "src/rendering/shaders/cy/light.slang"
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


#line 118 "src/rendering/fog/shaders/fog_march.slang"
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


#line 118
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 152
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 152
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 589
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

#line 599
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 604
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 603
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 605
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 651
float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{

#line 651
    float4 _S4 = fogWord_1(174U + index_2, kernelContext_3);

    return _S4;
}


#line 651
float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{

#line 651
    float4 _S5 = fogWord_1(174U + index_3, kernelContext_4);

    return _S5;
}


#line 193
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}


#line 664
struct FogKept_0
{
    float4 mean_0;
    float3 low_0;
    float3 high_0;
    float thickness_0;
    float count_0;
};


#line 700
FogKept_0 fogKeptAt_0(int3 froxel_0, int height_0, KernelContext_0 thread* kernelContext_5)
{
    int3 texel_0 = int3(froxel_0.x, froxel_0.z * height_0 + froxel_0.y, int(0));
    float4 mean_1 = ((kernelContext_5->cyFogSet_0->previousMean_0).read(vec<uint,2>(((texel_0)).xy), uint(((texel_0)).z)));
    float4 probe_0 = ((kernelContext_5->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((texel_0)).xy), uint(((texel_0)).z)));
    thread FogKept_0 kept_0;
    (&kept_0)->mean_0 = mean_1 * mean_1;
    float3 _S7 = probe_0.xyz;

#line 707
    float3 _S8 = _S7 * _S7;

#line 707
    (&kept_0)->low_0 = _S8;
    (&kept_0)->high_0 = _S8;
    (&kept_0)->thickness_0 = _S8.z;
    (&kept_0)->count_0 = probe_0.w;
    return kept_0;
}


#line 676
bool fogHistoryCoordinate_0(float3 relative_0, float4 shape_2, float3 thread* coordinate_0, KernelContext_0 thread* kernelContext_6)
{

#line 676
    float4 _S9 = fogHistoryWord_1(0U, kernelContext_6);

#line 676
    float4 _S10 = fogHistoryWord_1(1U, kernelContext_6);

#line 676
    float4 _S11 = fogHistoryWord_1(2U, kernelContext_6);

#line 676
    float4 _S12 = fogHistoryWord_1(5U, kernelContext_6);

#line 676
    float4 _S13 = fogHistoryWord_1(3U, kernelContext_6);

#line 682
    float3 offset_0 = relative_0 + _S13.xyz;
    float depth_0 = dot(offset_0, _S9.xyz);
    float3 _S14 = float3(0.0) ;

#line 684
    *coordinate_0 = _S14;
    float _S15 = _S12.x;

#line 685
    bool _S16;

#line 685
    if(depth_0 <= _S15)
    {

#line 685
        _S16 = true;

#line 685
    }
    else
    {

#line 685
        _S16 = depth_0 >= (_S12.y);

#line 685
    }

#line 685
    if(_S16)
    {
        return false;
    }
    float _S17 = dot(offset_0, _S10.xyz) / (depth_0 * _S10.w) * 0.5 + 0.5;
    float _S18 = dot(offset_0, _S11.xyz) / (depth_0 * _S11.w) * 0.5 + 0.5;

#line 689
    float2 uv_0 = float2(_S17, _S18);

    if(_S17 < 0.0)
    {

#line 691
        _S16 = true;

#line 691
    }
    else
    {

#line 691
        _S16 = _S17 > 1.0;

#line 691
    }

#line 691
    if(_S16)
    {

#line 691
        _S16 = true;

#line 691
    }
    else
    {

#line 691
        _S16 = _S18 < 0.0;

#line 691
    }

#line 691
    if(_S16)
    {

#line 691
        _S16 = true;

#line 691
    }
    else
    {

#line 691
        _S16 = _S18 > 1.0;

#line 691
    }

#line 691
    if(_S16)
    {
        return false;
    }

    *coordinate_0 = clamp(float3(uv_0 * shape_2.xy, pow((depth_0 - _S15) / max(_S12.y - _S15, 9.99999997475242708e-07), 1.0 / shape_2.w) * shape_2.z) - float3(0.5) , _S14, shape_2.xyz - float3(1.0) );
    return true;
}


#line 714
FogKept_0 fogKept_0(uint3 froxel_1, float3 relative_1, float4 shape_3, KernelContext_0 thread* kernelContext_7)
{
    thread FogKept_0 kept_1;
    (&kept_1)->mean_0 = float4(0.0) ;
    float3 _S19 = float3(0.0) ;

#line 718
    (&kept_1)->low_0 = _S19;
    (&kept_1)->high_0 = _S19;
    (&kept_1)->thickness_0 = 0.0;
    (&kept_1)->count_0 = 0.0;

#line 721
    float4 _S20 = fogHistoryWord_0(0U, kernelContext_7);
    if((_S20.w) < 0.5)
    {
        return kept_1;
    }
    int3 _S21 = int3(shape_3.xyz);

)cy_msl"
    R"cy_msl(#line 726
    float4 _S22 = fogHistoryWord_0(3U, kernelContext_7);
    if((_S22.w) > 0.5)
    {

#line 727
        FogKept_0 _S23 = fogKeptAt_0(int3(froxel_1), _S21.y, kernelContext_7);

        return _S23;
    }
    thread float3 coordinate_1;

#line 731
    bool _S24 = fogHistoryCoordinate_0(relative_1, shape_3, &coordinate_1, kernelContext_7);
    if(!_S24)
    {
        return kept_1;
    }
    int3 _S25 = int3(coordinate_1);
    float3 _S26 = coordinate_1 - float3(_S25);

#line 737
    uint corner_0 = 0U;
    for(;;)
    {

#line 738
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 738
            break;
        }
        int3 step_0 = int3(int(corner_0 & 1U), int((corner_0 >> 1U) & 1U), int(corner_0 >> 2U));

#line 740
        FogKept_0 _S27 = fogKeptAt_0(min(_S25 + step_0, _S21 - int3(int(1)) ), _S21.y, kernelContext_7);

        float3 share_0 = mix(float3(1.0)  - _S26, _S26, float3(step_0));
        float weight_0 = share_0.x * share_0.y * share_0.z;
        (&kept_1)->mean_0 = (&kept_1)->mean_0 + _S27.mean_0 * float4(weight_0) ;
        (&kept_1)->count_0 = (&kept_1)->count_0 + _S27.count_0 * weight_0;
        (&kept_1)->thickness_0 = (&kept_1)->thickness_0 + _S27.thickness_0 * weight_0;
        bool _S28 = corner_0 == 0U;

#line 747
        float3 _S29;

#line 747
        if(_S28)
        {

#line 747
            _S29 = _S27.low_0;

#line 747
        }
        else
        {

#line 747
            _S29 = min((&kept_1)->low_0, _S27.low_0);

#line 747
        }

#line 747
        (&kept_1)->low_0 = _S29;

#line 747
        float3 _S30;
        if(_S28)
        {

#line 748
            _S30 = _S27.high_0;

#line 748
        }
        else
        {

#line 748
            _S30 = max((&kept_1)->high_0, _S27.high_0);

#line 748
        }

#line 748
        (&kept_1)->high_0 = _S30;

#line 738
        corner_0 = corner_0 + 1U;

#line 738
    }

#line 750
    return kept_1;
}


#line 786
bool fogLampChanged_0(float3 relative_2, float across_0, KernelContext_0 thread* kernelContext_8)
{

#line 786
    float4 _S31 = fogHistoryWord_1(4U, kernelContext_8);

    uint _S32 = min(uint(_S31.w), 16U);

#line 788
    uint index_4 = 0U;
    for(;;)
    {

#line 789
        if(index_4 < _S32)
        {
        }
        else
        {

#line 789
            break;
        }
        uint _S33 = index_4 * 2U;

#line 791
        float4 _S34 = fogHistoryWord_1(6U + _S33, kernelContext_8);

#line 791
        float4 _S35 = fogHistoryWord_1(7U + _S33, kernelContext_8);

        float3 away_0 = relative_2 - _S34.xyz;
        float distance_0 = length(away_0);

#line 794
        bool _S36;
        if(distance_0 <= (_S34.w + across_0))
        {

#line 795
            _S36 = (dot(away_0, _S35.xyz)) >= (distance_0 * _S35.w - across_0);

#line 795
        }
        else
        {

#line 795
            _S36 = false;

#line 795
        }

#line 795
        if(_S36)
        {
            return true;
        }

#line 789
        index_4 = index_4 + 1U;

#line 789
    }

#line 800
    return false;
}


#line 209
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S37 = q_0.xyz;

#line 211
    float3 t_0 = cross(_S37, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S37, t_0);
}


float fogInsideDistance_0(float shape_4, float3 size_0, float3 local_0)
{
    float _S38 = local_0.x;

#line 218
    float _S39 = local_0.z;

#line 218
    float radial_0 = sqrt(_S38 * _S38 + _S39 * _S39);
    if(shape_4 < 0.5)
    {
        return min(size_0.x - abs(_S38), min(size_0.y - abs(local_0.y), size_0.z - abs(_S39)));
    }
    if(shape_4 < 1.5)
    {
        return size_0.x - length(local_0);
    }
    if(shape_4 < 2.5)
    {
        return min(size_0.x - radial_0, size_0.y - abs(local_0.y));
    }
    float _S40 = max(size_0.y, 9.99999997475242708e-07);
    float _S41 = local_0.y;
    return min(min(_S41, _S40 - _S41), size_0.x * (1.0 - _S41 / _S40) - radial_0);
}


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S42 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S42;
    v_1.x = v_1.x + _S42.y * _S42.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S43 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S43;
    v_1.x = v_1.x + _S43.y * _S43.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 237 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S44 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S45 = uint3(int3(cell_1));

#line 242
    uint corner_1 = 0U;

#line 242
    float sum_0 = 0.0;

    for(;;)
    {

#line 244
        if(corner_1 < 8U)
        {
        }
        else
        {

#line 244
            break;
        }
        uint3 step_1 = uint3(corner_1 & 1U, (corner_1 >> 1U) & 1U, corner_1 >> 2U);
        float3 share_1 = select(float3(1.0)  - _S44, _S44, step_1 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S45 + step_1) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_1.x * share_1.y * share_1.z;

#line 244
        corner_1 = corner_1 + 1U;

#line 244
        sum_0 = sum_1;

#line 244
    }

#line 251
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

#line 262
    uint octave_0 = 0U;

#line 262
    float mixed_0 = 0.0;


    for(;;)
    {

#line 265
        if(octave_0 < 2U)
        {
        }
        else
        {

)cy_msl"
    R"cy_msl(#line 265
            break;
        }
        uint _S47 = octave_0 + 1U;

#line 267
        float mixed_1 = mixed_0 + fogValueNoise_0(_S46 * float3(float(_S47)) ) * (float(2U - octave_0) / 3.0);

#line 265
        octave_0 = _S47;

#line 265
        mixed_0 = mixed_1;

#line 265
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 200
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 272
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
    float3 _S48 = float3(0.0) ;

#line 305
    (&sample_1)->scattering_0 = _S48;
    (&sample_1)->sunScattering_0 = _S48;
    (&sample_1)->emission_0 = _S48;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 309
    float4 _S49 = fogWord_0(15U, kernelContext_9);

#line 309
    float4 _S50 = fogWord_0(6U, kernelContext_9);

#line 314
    uint _S51 = min(uint(_S50.w), 16U);
    float _S52 = _S49.x;

#line 315
    uint entry_0;

#line 315
    if(_S52 > 0.0)
    {

#line 315
        entry_0 = 0U;

#line 315
    }
    else
    {

#line 315
        entry_0 = 1U;

#line 315
    }

#line 315
    for(;;)
    {

#line 315
        if(entry_0 <= _S51)
        {
        }
        else
        {

#line 315
            break;
        }

#line 321
        thread float4 emission_2 = float4(0.0) ;

#line 321
        float strength_1;

#line 321
        float density_0;

#line 321
        float4 noise_1;

#line 321
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S53 = max(world_1.y - _S49.y, 0.0);

#line 324
            float4 _S54 = fogWord_0(16U, kernelContext_9);

            float _S55 = exp(- _S53 / max(_S49.z, 0.00100000004749745));
            float4 _S56 = float4(_S54.xyz, _S52);
            emission_2.w = _S49.w;
            float _S57 = _S54.w;

#line 329
            float4 _S58 = fogWord_0(17U, kernelContext_9);

#line 329
            strength_1 = _S57;

#line 329
            noise_1 = _S58;

#line 329
            medium_0 = _S56;

#line 329
            density_0 = _S55;

#line 322
        }
        else
        {

#line 334
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 334
            float4 _S59 = fogWord_0(base_0, kernelContext_9);

#line 334
            float4 _S60 = fogWord_0(base_0 + 1U, kernelContext_9);

#line 334
            float4 _S61 = fogWord_0(base_0 + 4U, kernelContext_9);



            float inside_0 = fogInsideDistance_0(_S59.w, _S60.xyz, fogRotate_0(_S61, world_1 - _S59.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 315
                continue;
            }

#line 343
            float _S62 = _S60.w;

#line 343
            if(_S62 <= 0.0)
            {

#line 343
                strength_1 = 1.0;

#line 343
            }
            else
            {

#line 343
                strength_1 = saturate(inside_0 / _S62);

#line 343
            }

#line 343
            float4 _S63 = fogWord_0(base_0 + 2U, kernelContext_9);

#line 343
            float4 _S64 = fogWord_0(base_0 + 3U, kernelContext_9);

            emission_2 = _S64;

#line 345
            float4 _S65 = fogWord_0(base_0 + 5U, kernelContext_9);

#line 345
            float4 _S66 = fogWord_0(base_0 + 6U, kernelContext_9);

#line 343
            float _S67 = strength_1;

#line 343
            strength_1 = _S66.x;

#line 343
            noise_1 = _S65;

#line 343
            medium_0 = _S63;

#line 343
            density_0 = _S67;

#line 322
        }

#line 322
        float density_1;

#line 351
        if(strength_1 > 0.0)
        {

#line 351
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 351
        }
        else
        {

#line 351
            density_1 = density_0;

#line 351
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 315
        entry_0 = entry_0 + 1U;

#line 315
    }

#line 358
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_1, int extent_0, KernelContext_0 thread* kernelContext_10)
{
    int _S68 = extent_0 - int(1);
    int3 _S69 = int3(clamp(texel_1, int2(int(0), int(0)), int2(_S68, _S68)), int(0));

#line 364
    float _S70;

#line 364
    if(reference_0 >= ((kernelContext_10->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S69)).xy), uint(((_S69)).z)).x))
    {

#line 364
        _S70 = 1.0;

#line 364
    }
    else
    {

#line 364
        _S70 = 0.0;

)cy_msl"
    R"cy_msl(#line 364
    }

#line 364
    return _S70;
}


float fogShadowVisibility_0(float3 relative_3, KernelContext_0 thread* kernelContext_11)
{

#line 368
    float4 _S71 = fogWord_1(7U, kernelContext_11);

    if((_S71.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_3, 1.0);

#line 374
    float4 _S72 = fogWord_1(10U, kernelContext_11);
    float _S73 = dot(_S72, p_0);

#line 375
    float4 _S74 = fogWord_1(11U, kernelContext_11);

#line 375
    float _S75 = dot(_S74, p_0);

#line 375
    float4 _S76 = fogWord_1(12U, kernelContext_11);

#line 375
    float _S77 = dot(_S76, p_0);

#line 375
    float4 _S78 = fogWord_1(13U, kernelContext_11);
    float _S79 = dot(_S78, p_0);
    if(_S79 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S73, _S75) / float2(_S79) ;
    float _S80 = uv_1.x;

#line 382
    bool _S81;

#line 382
    if(_S80 < 0.0)
    {

#line 382
        _S81 = true;

#line 382
    }
    else
    {

#line 382
        _S81 = _S80 > 1.0;

#line 382
    }

#line 382
    if(_S81)
    {

#line 382
        _S81 = true;

#line 382
    }
    else
    {

#line 382
        _S81 = (uv_1.y) < 0.0;

#line 382
    }

#line 382
    if(_S81)
    {

#line 382
        _S81 = true;

#line 382
    }
    else
    {

#line 382
        _S81 = (uv_1.y) > 1.0;

#line 382
    }

#line 382
    if(_S81)
    {
        return 1.0;
    }

#line 384
    float4 _S82 = fogWord_1(14U, kernelContext_11);


    float reference_1 = _S77 / _S79 + _S82.x;
    float size_1 = _S82.y;
    int extent_1 = int(size_1);
    float2 t_2 = uv_1 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S83 = int2(f_0);
    float2 a_0 = t_2 - f_0;

#line 393
    float _S84 = fogLit_0(reference_1, _S83, extent_1, kernelContext_11);

#line 393
    float _S85 = fogLit_0(reference_1, _S83 + int2(int(1), int(0)), extent_1, kernelContext_11);

    float _S86 = a_0.x;

#line 394
    float top_0 = mix(_S84, _S85, _S86);

#line 394
    float _S87 = fogLit_0(reference_1, _S83 + int2(int(0), int(1)), extent_1, kernelContext_11);

#line 394
    float _S88 = fogLit_0(reference_1, _S83 + int2(int(1), int(1)), extent_1, kernelContext_11);



    return mix(top_0, mix(_S87, _S88, _S86), a_0.y);
}


#line 159
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_12)
{

#line 159
    float4 _S89 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_12);


    return _S89.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_13)
{

#line 165
    float4 _S90 = fogWord_1(212U, kernelContext_13);

#line 165
    float4 _S91 = fogWord_1(213U, kernelContext_13);

#line 170
    float3 _S92 = _S91.xyz;

#line 170
    float3 coordinate_2 = clamp((world_2 - _S90.xyz) / float3(max(_S90.w, 9.99999997475242708e-07)) , float3(0.0) , _S92 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_2);
    uint3 _S93 = uint3(lowF_0);

#line 172
    uint3 _S94 = uint3(1U) ;
    uint3 high_1 = min(_S93 + _S94, uint3(_S92) - _S94);
    float3 t_3 = coordinate_2 - lowF_0;
    uint _S95 = _S93.x;

#line 175
    uint _S96 = _S93.y;

#line 175
    uint _S97 = _S93.z;

#line 175
    float3 _S98 = fogIndirectPoint_0(uint3(_S95, _S96, _S97), _S91, kernelContext_13);
    uint _S99 = high_1.x;

#line 176
    float3 _S100 = fogIndirectPoint_0(uint3(_S99, _S96, _S97), _S91, kernelContext_13);
    uint _S101 = high_1.y;

#line 177
    float3 _S102 = fogIndirectPoint_0(uint3(_S95, _S101, _S97), _S91, kernelContext_13);

#line 177
    float3 _S103 = fogIndirectPoint_0(uint3(_S99, _S101, _S97), _S91, kernelContext_13);

    uint _S104 = high_1.z;

#line 179
    float3 _S105 = fogIndirectPoint_0(uint3(_S95, _S96, _S104), _S91, kernelContext_13);

#line 179
    float3 _S106 = fogIndirectPoint_0(uint3(_S99, _S96, _S104), _S91, kernelContext_13);

#line 179
    float3 _S107 = fogIndirectPoint_0(uint3(_S95, _S101, _S104), _S91, kernelContext_13);

#line 179
    float3 _S108 = fogIndirectPoint_0(uint3(_S99, _S101, _S104), _S91, kernelContext_13);

#line 179
    float3 _S109 = float3(t_3.x) ;



    float3 x00_0 = _S98 + (_S100 - _S98) * _S109;

    float3 x01_0 = _S105 + (_S106 - _S105) * _S109;

#line 185
    float3 _S110 = float3(t_3.y) ;

    float3 y0_0 = x00_0 + (_S102 + (_S103 - _S102) * _S109 - x00_0) * _S110;

    return y0_0 + (x01_0 + (_S107 + (_S108 - _S107) * _S109 - x01_0) * _S110 - y0_0) * float3(t_3.z) ;
}


#line 10 "src/rendering/shaders/cy/cluster.slang"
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


#line 36
uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_1, uint3 coord_0)
{
    return coord_0.x + grid_1->dimensions_0.x * (coord_0.y + grid_1->dimensions_0.y * coord_0.z);
}


#line 403 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_1, KernelContext_0 thread* kernelContext_14)
{

#line 403
    float4 _S111 = fogWord_0(130U, kernelContext_14);

#line 403
    float4 _S112 = fogWord_0(131U, kernelContext_14);

#line 403
    float4 _S113 = fogWord_0(132U, kernelContext_14);

#line 403
    float4 _S114 = fogWord_0(133U, kernelContext_14);

#line 409
    thread ClusterGrid_0 grid_2;
    uint3 _S115 = uint3(_S112.xyz);

#line 410
    (&grid_2)->dimensions_0 = _S115;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S111.z);
    (&grid_2)->nearPlane_0 = _S113.x;
    (&grid_2)->farPlane_0 = _S113.y;
    (&grid_2)->sliceScale_0 = _S113.z;
    (&grid_2)->sliceBias_0 = _S113.w;
    *first_0 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S112.xy), _S115.xy - uint2(1U) );

#line 419
    thread ClusterGrid_0 _S116 = grid_2;

#line 419
    uint _S117 = clusterSliceOf_0(&_S116, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S117);

#line 420
    thread ClusterGrid_0 _S118 = grid_2;

#line 420
    uint _S119 = clusterIndexOf_0(&_S118, coord_1);
    uint header_0 = _S119 * uint(_S111.w);
    if(header_0 >= uint(_S114.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_14->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S120 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

)cy_msl"
    R"cy_msl(#line 428
    *count_1 = _S120;

#line 428
    bool _S121;
    if(_S120 > 0U)
    {

#line 429
        _S121 = (*first_0) < uint(_S114.y);

#line 429
    }
    else
    {

#line 429
        _S121 = false;

#line 429
    }

#line 429
    return _S121;
}


#line 484
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 484
    float2 _S122 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S122.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S122.y) / scale_0) / blur_0);
}


#line 471
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_2);

    float _S123 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S124 = max(length_0, 0.00009999999747379);


    float _S125 = _S123 * _S124;

#line 479
    return atan2(_S125, _S123 * _S123 + (-0.5 * _S124 - along_0) * (0.5 * _S124 - along_0)) / _S125;
}


#line 432
float fogLampLit_0(float reference_2, float2 texel_2, float4 tile_1, KernelContext_0 thread* kernelContext_15)
{

    int3 _S126 = int3(int2(tile_1.xy + clamp(texel_2, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 435
    float _S127;

#line 435
    if(reference_2 >= ((kernelContext_15->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S126)).xy), uint(((_S126)).z)).x))
    {

#line 435
        _S127 = 1.0;

#line 435
    }
    else
    {

#line 435
        _S127 = 0.0;

#line 435
    }

#line 435
    return _S127;
}


float fogLampVisibility_0(uint slot_0, float3 relative_4, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_16)
{

#line 439
    float4 _S128 = fogWord_1(130U, kernelContext_16);

    if(slot_0 >= (min(uint(_S128.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 445
    float4 _S129 = fogWord_1(base_1 + 4U, kernelContext_16);

    float4 p_1 = float4(relative_4 + toLamp_0 * float3((_S129.w / max(distance_1, 0.00009999999747379))) , 1.0);

#line 447
    float4 _S130 = fogWord_1(base_1, kernelContext_16);
    float _S131 = dot(_S130, p_1);

#line 448
    float4 _S132 = fogWord_1(base_1 + 1U, kernelContext_16);

#line 448
    float _S133 = dot(_S132, p_1);

#line 448
    float4 _S134 = fogWord_1(base_1 + 2U, kernelContext_16);
    float _S135 = dot(_S134, p_1);

#line 449
    float4 _S136 = fogWord_1(base_1 + 3U, kernelContext_16);

#line 449
    float _S137 = dot(_S136, p_1);
    if(_S137 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S131, _S133) / float2(_S137) ;
    float _S138 = uv_2.x;

#line 455
    bool _S139;

#line 455
    if(_S138 < 0.0)
    {

#line 455
        _S139 = true;

#line 455
    }
    else
    {

#line 455
        _S139 = _S138 > 1.0;

#line 455
    }

#line 455
    if(_S139)
    {

#line 455
        _S139 = true;

#line 455
    }
    else
    {

#line 455
        _S139 = (uv_2.y) < 0.0;

#line 455
    }

#line 455
    if(_S139)
    {

#line 455
        _S139 = true;

#line 455
    }
    else
    {

#line 455
        _S139 = (uv_2.y) > 1.0;

#line 455
    }

#line 455
    if(_S139)
    {
        return 1.0;
    }
    float reference_3 = _S135 / _S137;
    float2 t_4 = uv_2 * float2(_S129.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 462
    float _S140 = fogLampLit_0(reference_3, f_1, _S129, kernelContext_16);

#line 462
    float _S141 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S129, kernelContext_16);

    float _S142 = a_1.x;

#line 463
    float top_1 = mix(_S140, _S141, _S142);

#line 463
    float _S143 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S129, kernelContext_16);

#line 463
    float _S144 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S129, kernelContext_16);



    return mix(top_1, mix(_S143, _S144, _S142), a_1.y);
}


#line 498
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_17)
{

#line 499
    uint _S145 = lamp_1->kind_0;

    bool _S146 = (lamp_1->kind_0) == 2U;

#line 501
    bool cone_0;

#line 501
    if(_S146)
    {

#line 501
        cone_0 = true;

#line 501
    }
    else
    {

#line 501
        cone_0 = _S145 == 3U;

#line 501
    }

#line 501
    bool _S147;
    if(!cone_0)
    {

#line 502
        _S147 = _S145 != 1U;

#line 502
    }
    else
    {

#line 502
        _S147 = false;

#line 502
    }

#line 502
    if(_S147)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_5 = window_0 * window_0;

#line 511
    float shape_6;
    if(cone_0)
    {

#line 512
        float _S148 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));



        if(_S146)
        {

#line 516
            shape_6 = _S148 * _S148;

)cy_msl"
    R"cy_msl(#line 516
        }
        else
        {

#line 516
            shape_6 = _S148;

#line 516
        }

#line 516
        shape_6 = shape_5 * shape_6;

#line 512
    }
    else
    {

#line 512
        shape_6 = shape_5;

#line 512
    }

#line 518
    if(shape_6 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S149 = lamp_1->intensity_0 * shape_6 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 523
    float _S150 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_17);


    return lamp_1->color_0 * float3((_S149 * _S150)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, KernelContext_0 thread* kernelContext_18)
{

    thread uint first_1 = 0U;
    thread uint count_2 = 0U;

#line 534
    float _S151 = medium_1->scattered_0;

#line 534
    bool _S152;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 535
        _S152 = true;

#line 535
    }
    else
    {

#line 535
        bool _S153 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_2, kernelContext_18);

#line 535
        _S152 = !_S153;

#line 535
    }

#line 535
    if(_S152)
    {
        return float3(0.0) ;
    }
    float _S154 = medium_1->scatteredAnisotropy_0 / max(_S151, 9.99999971718068537e-10);

#line 539
    float4 _S155 = fogWord_0(130U, kernelContext_18);
    uint _S156 = uint(_S155.x);

#line 540
    float4 _S157 = fogWord_0(133U, kernelContext_18);
    uint _S158 = uint(_S157.y);
    float3 _S159 = float3(0.0) ;

#line 542
    uint entry_1 = 0U;

#line 542
    float3 arriving_0 = _S159;
    for(;;)
    {

#line 543
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 543
            break;
        }
        if(entry_1 >= count_2)
        {

#line 545
            _S152 = true;

#line 545
        }
        else
        {

#line 545
            _S152 = (first_1 + entry_1) >= _S158;

#line 545
        }

#line 545
        if(_S152)
        {
            break;
        }
        uint index_5 = kernelContext_18->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_5 < _S156)
        {

#line 550
            thread Light_0 _S160 = kernelContext_18->cyFogSet_0->lights_0[index_5];

#line 550
            float3 _S161 = fogLampAt_0(&_S160, middle_1, direction_4, length_2, radius_2, _S154, across_2, kernelContext_18);

#line 550
            arriving_0 = arriving_0 + _S161;

#line 550
        }

#line 543
        entry_1 = entry_1 + 1U;

#line 543
    }

#line 556
    return medium_1->scattering_0 * arriving_0;
}


#line 623
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
};


#line 611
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


#line 631
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_1, float step_2, float across_3, KernelContext_0 thread* kernelContext_19)
{

#line 631
    float3 _S162 = column_1->direction_1;

    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_1) ;
    float3 _S163 = point_0 + frame_0->worldOffset_0;

#line 634
    FogMediumSample_0 _S164 = fogSampleMedium_0(_S163, column_1->cosToSun_0, kernelContext_19);

#line 634
    float _S165 = fogShadowVisibility_0(point_0, kernelContext_19);

#line 634
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 636
        float3 _S166 = fogIndirectAt_0(_S163, kernelContext_19);

#line 636
        lit_0 = _S166;

#line 636
    }
    else
    {

#line 636
        lit_0 = frame_0->ambient_0;

#line 636
    }
    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = _S164.extinction_0;
    (&sample_2)->source_0 = _S164.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S165)  + _S164.scattering_0 * lit_0 + _S164.emission_0;

    if(frame_0->lamps_0)
    {
        float _S167 = along_1 * column_1->forwardCosine_0;

        float _S168 = max(along_1 * frame_0->froxelHalfWidth_0, 0.05000000074505806);

#line 645
        thread FogMediumSample_0 _S169 = _S164;

#line 645
        float3 _S170 = fogLampLight_0(&_S169, column_1->ndc_0, _S167, point_0, _S162, step_2, _S168, across_3, kernelContext_19);

#line 643
        (&sample_2)->source_0 = (&sample_2)->source_0 + _S170;

#line 641
    }

#line 647
    return sample_2;
}


#line 657
float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{

    float _S171 = 0.5 * sample_3->source_0.y;

#line 660
    return float3(sample_3->source_0.x + _S171, sample_3->source_0.z + _S171, sample_3->extinction_2);
}


#line 764
float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);

#line 770
    bool _S172;
    if(ratio_0 >= 0.25)
    {

#line 771
        _S172 = ratio_0 <= 4.0;

#line 771
    }
    else
    {

#line 771
        _S172 = false;

#line 771
    }

#line 771
    float _S173;

#line 771
    if(_S172)
    {

#line 771
        _S173 = ratio_0;

#line 771
    }
    else
    {

#line 771
        _S173 = 0.0;

#line 771
    }

)cy_msl"
    R"cy_msl(#line 771
    return _S173;
}


#line 755
float fogHistoryChange_0(float2 probe_1, const FogKept_0 thread* kept_2)
{
    float2 _S174 = kept_2->high_0.xy;
    float2 change_0 = max(max(kept_2->low_0.xy - probe_1, probe_1 - _S174), float2(0.0) ) / max(max(probe_1, _S174), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}


#line 806
float3 fogHistoryHeld_0(const FogKept_0 thread* kept_3, float2 probed_0, float2 sampled_0)
{


    float2 share_2 = float2(8.0)  * max(max(kept_3->high_0.xy, probed_0), sampled_0) / max(float2(kept_3->mean_0.x, kept_3->mean_0.z) + float2((0.5 * kept_3->mean_0.y)) , float2(9.999999960041972e-13) );
    return kept_3->mean_0.xyz * float3(min(1.0, min(share_2.x, share_2.y))) ;
}


#line 775
float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {

#line 777
        float _S175;

        if(still_0)
        {

#line 779
            _S175 = 256.0;

#line 779
        }
        else
        {

#line 779
            _S175 = 32.0;

#line 779
        }

#line 779
        return _S175;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 32.0);
}


#line 817
FogLitSample_0 fogResolve_0(uint3 froxel_2, const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_7, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_20)
{
    float at_1;

#line 819
    float over_0;

    float _S176 = max(farDepth_0 - nearDepth_0, 0.0);

#line 821
    float length_3 = _S176 / column_2->forwardCosine_0;
    float start_0 = nearDepth_0 / column_2->forwardCosine_0;
    float _S177 = 0.5 * length_3;

#line 823
    float middle_2 = start_0 + _S177;
    float width_0 = middle_2 * frame_1->froxelHalfWidth_0;

#line 824
    float3 _S178 = frame_1->eye_0;

#line 824
    float3 _S179 = column_2->direction_1;

#line 824
    FogKept_0 _S180 = fogKept_0(froxel_2, frame_1->eye_0 + column_2->direction_1 * float3((middleDepth_0 / column_2->forwardCosine_0)) , shape_7, kernelContext_20);

    thread FogKept_0 kept_4 = _S180;

#line 826
    bool _S181 = fogLampChanged_0(_S178 + _S179 * float3(middle_2) , width_0 + _S177, kernelContext_20);

#line 826
    bool some_0;

#line 831
    if(((&kept_4)->count_0) > 0.0)
    {

#line 831
        some_0 = !_S181;

#line 831
    }
    else
    {

#line 831
        some_0 = false;

#line 831
    }

#line 831
    float4 _S182 = fogHistoryWord_0(3U, kernelContext_20);
    bool still_1 = (_S182.w) > 0.5;
    float movedLength_0 = _S176 / moved_1->forwardCosine_0;

    float _S183 = nearDepth_0 / moved_1->forwardCosine_0;

#line 835
    float4 _S184 = fogHistoryWord_0(4U, kernelContext_20);

#line 835
    float _S185 = _S183 + _S184.z * movedLength_0;
    float _S186 = float(steps_0);

#line 836
    float _S187 = length_3 / _S186;

#line 842
    float4 _S188 = float4(0.0) ;

#line 842
    uint _S189;
    if(some_0)
    {

#line 843
        _S189 = 1U;

#line 843
    }
    else
    {

#line 843
        _S189 = steps_0;

#line 843
    }

#line 843
    FogLitSample_0 probe_2;

#line 843
    uint index_6 = 0U;

#line 843
    float4 mean_2 = _S188;

    for(;;)
    {

#line 845
        if(index_6 <= _S189)
        {
        }
        else
        {

#line 845
            break;
        }

#line 851
        float _S190 = max(width_0, _S177);

#line 851
        float across_4;

#line 851
        FogColumn_0 along_2;
        if(index_6 > 0U)
        {


            float _S191 = start_0 + (float(index_6) - 0.5) * _S187;
            if(some_0)
            {


                float _S192 = movedLength_0 / _S186;

#line 861
                along_2 = *moved_1;

#line 861
                at_1 = _S185;

#line 861
                over_0 = _S192;

#line 857
            }
            else
            {

#line 857
                along_2 = *column_2;

#line 857
                at_1 = _S191;

#line 857
                over_0 = _S187;

#line 857
            }

#line 857
            across_4 = width_0;

#line 852
        }
        else
        {

#line 852
            along_2 = *column_2;

#line 852
            at_1 = middle_2;

#line 852
            over_0 = length_3;

#line 852
            across_4 = _S190;

#line 852
        }

#line 852
        thread FogColumn_0 _S193 = along_2;

#line 852
        FogLitSample_0 _S194 = fogLitAt_0(frame_1, &_S193, at_1, over_0, across_4, kernelContext_20);

#line 865
        if(index_6 == 0U)
        {

#line 865
            probe_2 = _S194;

#line 865
        }
        else
        {

#line 865
            mean_2 = mean_2 + float4(_S194.source_0, _S194.extinction_2) / float4(float(_S189)) ;

#line 865
        }

#line 845
        index_6 = index_6 + 1U;

#line 845
    }

#line 845
    thread FogLitSample_0 _S195 = probe_2;

#line 845
    float3 _S196 = fogProbeOf_0(&_S195);

#line 877
    if(_S181)
    {

#line 877
        at_1 = 1.0;

#line 877
    }
    else
    {

#line 877
        at_1 = 0.0;

#line 877
    }

#line 877
    float3 probed_1;
    if(some_0)
    {


)cy_msl"
    R"cy_msl(        float thicker_0 = fogHistoryThicker_0(_S196.z, (&kept_4)->thickness_0);
        (&kept_4)->mean_0 = (&kept_4)->mean_0 * float4(thicker_0) ;

#line 883
        float2 _S197 = float2(thicker_0) ;
        (&kept_4)->low_0.xy = (&kept_4)->low_0.xy * _S197;
        (&kept_4)->high_0.xy = (&kept_4)->high_0.xy * _S197;
        if(thicker_0 <= 0.0)
        {

#line 886
            at_1 = 1.0;

#line 886
        }
        else
        {

#line 886
            float2 _S198 = _S196.xy;

#line 886
            thread FogKept_0 _S199 = kept_4;

#line 886
            float _S200 = fogHistoryChange_0(_S198, &_S199);

#line 886
            at_1 = _S200;

#line 886
        }
        float _S201 = max(at_1, *nearer_0);
        if(!still_1)
        {
            thread FogLitSample_0 sample_4;
            (&sample_4)->source_0 = mean_2.xyz;
            (&sample_4)->extinction_2 = mean_2.w;
            float2 _S202 = _S196.xy;

#line 893
            thread FogLitSample_0 _S203 = sample_4;

#line 893
            float3 _S204 = fogProbeOf_0(&_S203);

#line 893
            float2 _S205 = _S204.xy;

#line 893
            thread FogKept_0 _S206 = kept_4;

#line 893
            float3 _S207 = fogHistoryHeld_0(&_S206, _S202, _S205);

#line 893
            (&kept_4)->mean_0.xyz = _S207;

#line 888
        }

#line 896
        float gone_0 = saturate((_S201 - 0.02999999932944775) / 0.11999999731779099);


        float _S208 = min((&kept_4)->count_0, fogHistoryFrames_0(_S201, still_1) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S209 = mix(mix((&kept_4)->mean_0, mean_2, float4((1.0 / _S208)) ), float4(probe_2.source_0, probe_2.extinction_2), float4(gone_0) );

        if(still_1)
        {

#line 902
            some_0 = thicker_0 == 1.0;

#line 902
        }
        else
        {

#line 902
            some_0 = false;

#line 902
        }

#line 902
        if(some_0)
        {

#line 902
            some_0 = _S201 <= 0.00150000001303852;

#line 902
        }
        else
        {

#line 902
            some_0 = false;

#line 902
        }

#line 902
        if(some_0)
        {

#line 902
            probed_1 = (&kept_4)->low_0;

#line 902
        }
        else
        {

#line 902
            probed_1 = _S196;

#line 902
        }

#line 902
        over_0 = _S208;

#line 902
        mean_2 = _S209;

#line 878
    }
    else
    {

#line 878
        probed_1 = _S196;

#line 878
        over_0 = 1.0;

#line 878
    }

#line 908
    *nearer_0 = at_1;
    uint2 texel_3 = uint2(froxel_2.x, froxel_2.z * uint(shape_7.y) + froxel_2.y);
    kernelContext_20->cyFogSet_0->nextMean_0.write(sqrt(max(mean_2, _S188)),texel_3);
    kernelContext_20->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(probed_1, float3(0.0) )), over_0),texel_3);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_2.xyz;
    (&resolved_0)->extinction_2 = mean_2.w;
    return resolved_0;
}




[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 921
    thread KernelContext_0 kernelContext_21;

#line 921
    (&kernelContext_21)->cyFogSet_0 = cyFogSet_1;

#line 921
    float4 _S210 = fogWord_0(0U, &kernelContext_21);

#line 921
    float4 _S211 = fogWord_0(1U, &kernelContext_21);

#line 921
    float4 _S212 = fogWord_0(2U, &kernelContext_21);

#line 921
    float4 _S213 = fogWord_0(3U, &kernelContext_21);

#line 921
    float4 _S214 = fogWord_0(4U, &kernelContext_21);

#line 928
    uint width_1 = uint(_S213.x);
    uint height_1 = uint(_S213.y);
    float _S215 = _S213.z;

#line 930
    uint _S216 = uint(_S215);
    uint _S217 = id_0.x;

#line 931
    bool _S218;

#line 931
    if(_S217 == 0U)
    {

#line 931
        _S218 = (id_0.y) == 0U;

#line 931
    }
    else
    {

#line 931
        _S218 = false;

#line 931
    }

#line 931
    uint slice_1;

#line 931
    if(_S218)
    {

#line 931
        slice_1 = 0U;

#line 942
        for(;;)
        {

#line 942
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 942
                break;
            }
            uint2 _S219 = uint2(slice_1, 0U);

#line 944
            float4 _S220 = fogWord_0(slice_1, &kernelContext_21);

#line 944
            (&kernelContext_21)->cyFogSet_0->output_0.write(_S220,_S219);

#line 942
            slice_1 = slice_1 + 1U;

#line 942
        }

#line 931
    }

#line 948
    if(_S217 >= width_1)
    {

#line 948
        _S218 = true;

#line 948
    }
    else
    {

#line 948
        _S218 = (id_0.y) >= height_1;

#line 948
    }

#line 948
    if(_S218)
    {
        return;
    }

    uint2 _S221 = id_0.xy;

#line 953
    float2 _S222 = float2(_S221);

#line 953
    FogColumn_0 _S223 = fogColumn_0(_S222 + float2(0.5) , _S210, _S211, _S212, _S213, &kernelContext_21);


    thread FogFrameLight_0 frame_2;

#line 956
    float4 _S224 = fogWord_0(5U, &kernelContext_21);
    (&frame_2)->eye_0 = _S224.xyz;

#line 957
    float4 _S225 = fogWord_0(6U, &kernelContext_21);
    (&frame_2)->worldOffset_0 = _S225.xyz;

#line 958
    float4 _S226 = fogWord_0(8U, &kernelContext_21);
    (&frame_2)->sunIlluminance_0 = _S226.xyz;

#line 959
    float4 _S227 = fogWord_0(9U, &kernelContext_21);
    (&frame_2)->ambient_0 = _S227.xyz;

)cy_msl"
    R"cy_msl(#line 960
    float4 _S228 = fogWord_0(9U, &kernelContext_21);
    (&frame_2)->indirect_0 = (_S228.w) > 0.5;

#line 961
    float4 _S229 = fogWord_0(8U, &kernelContext_21);
    (&frame_2)->lamps_0 = (_S229.w) > 0.5;
    (&frame_2)->froxelHalfWidth_0 = _S211.w / float(width_1);
    uint _S230 = max(uint(_S214.z), 1U);

#line 964
    float4 _S231 = fogHistoryWord_0(4U, &kernelContext_21);

#line 964
    FogColumn_0 _S232 = fogColumn_0(_S222 + _S231.xy, _S210, _S211, _S212, _S213, &kernelContext_21);



    thread float nearer_1 = 0.0;

#line 979
    float3 _S233 = float3(0.0) ;

#line 979
    float previous_0 = 0.0;

#line 979
    float nearDepth_1 = 0.0;

#line 979
    slice_1 = 0U;

#line 979
    float carried_0 = 1.0;

#line 979
    float3 scattered_2 = _S233;
    for(;;)
    {

#line 980
        if(slice_1 < _S216)
        {
        }
        else
        {

#line 980
            break;
        }
        float _S234 = fogSliceDepth_0(_S213, _S214, slice_1);

#line 982
        float distance_2 = _S234 / _S223.forwardCosine_0;

#line 989
        float _S235 = max(distance_2 - previous_0, 0.0);

#line 989
        uint sub_0 = 0U;

#line 998
        for(;;)
        {

#line 998
            if(sub_0 < 1U)
            {
            }
            else
            {

#line 998
                break;
            }



            float middleDepth_1 = mix(_S214.x, _S214.y, pow((float(slice_1) + 0.5) / _S215, max(_S213.w, 1.0)));

            uint3 _S236 = uint3(_S221, slice_1);

#line 1005
            thread FogFrameLight_0 _S237 = frame_2;

#line 1005
            thread FogColumn_0 _S238 = _S223;

#line 1005
            thread FogColumn_0 _S239 = _S232;

#line 1005
            FogLitSample_0 _S240 = fogResolve_0(_S236, &_S237, &_S238, &_S239, nearDepth_1, _S234, middleDepth_1, _S213, _S230, &nearer_1, &kernelContext_21);

#line 1025
            float extinction_3 = max(_S240.extinction_2, 0.0) * _S235;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1026
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1028
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S240.extinction_2, 9.99999997475242708e-07);

#line 1028
            }
            else
            {

#line 1028
                integrated_0 = _S235;

#line 1028
            }

            float3 scattered_3 = scattered_2 + _S240.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 998
            uint sub_1 = sub_0 + 1U;

#line 998
            nearDepth_1 = _S234;

#line 998
            sub_0 = sub_1;

#line 998
            carried_0 = carried_1;

#line 998
            scattered_2 = scattered_3;

#line 998
        }

#line 1040
        uint row_0 = 1U + slice_1 * height_1 + id_0.y;
        (&kernelContext_21)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S217, row_0));
        (&kernelContext_21)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S217, row_0));

#line 980
        uint slice_2 = slice_1 + 1U;

#line 980
        previous_0 = distance_2;

#line 980
        slice_1 = slice_2;

#line 980
    }

#line 1045
    return;
}

)cy_msl";

/// fog_backdrop_vertex.metal, 1177 bytes.
inline constexpr char kFogBackdropVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 29 "src/rendering/fog/shaders/fog_backdrop.slang"
struct cyFogBackdropVertex_Result_0
{
    float4 clip_0 [[position]];
    float2 corner_0 [[user(TEXCOORD)]];
};


#line 29
struct FogBackdropVertex_0
{
    float4 clip_1;
    float2 corner_1;
};


#line 29
[[vertex]] cyFogBackdropVertex_Result_0 cyFogBackdropVertex(uint vertex_0 [[vertex_id]])
{

#line 29
    float2 corner_2;

#line 38
    if(vertex_0 == 0U)
    {

#line 38
        corner_2 = float2(-1.0, -1.0);

#line 38
    }
    else
    {

#line 39
        if(vertex_0 == 1U)
        {

#line 39
            corner_2 = float2(3.0, -1.0);

#line 39
        }
        else
        {

#line 39
            corner_2 = float2(-1.0, 3.0);

#line 39
        }

#line 38
    }

    thread FogBackdropVertex_0 output_0;
    (&output_0)->clip_1 = float4(corner_2, 0.0, 1.0);
    (&output_0)->corner_1 = corner_2;
    FogBackdropVertex_0 _S1 = output_0;

#line 43
    thread cyFogBackdropVertex_Result_0 _S2;

#line 43
    (&_S2)->clip_0 = _S1.clip_1;

#line 43
    (&_S2)->corner_0 = _S1.corner_1;

#line 43
    return _S2;
}

)cy_msl";

/// fog_backdrop_fragment.metal, 7565 bytes.
inline constexpr char kFogBackdropFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 4463 "hlsl.meta.slang"
struct FogBackdropSet_default_0
{
    texture2d<float, access::sample> volume_0;
};


#line 4463
struct KernelContext_0
{
    FogBackdropSet_default_0 constant* fogBackdrop_0;
};


#line 26 "src/rendering/fog/shaders/fog_backdrop.slang"
float4 FogBackdropVolume_texel_0(int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

#line 26
    int3 _S1 = int3(coordinate_0, int(0));

#line 26
    return ((kernelContext_0->fogBackdrop_0->volume_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)));
}


#line 65 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyFogLerp_0(float3 a_0, float3 b_0, float t_0)
{
    return a_0 + (b_0 - a_0) * float3(t_0) ;
}


#line 76
float3 cyFogPlane_0(float4 shape_0, uint slice_0, float2 texel_0, uint which_0, KernelContext_0 thread* kernelContext_1)
{

    float _S2 = shape_0.x;

#line 79
    uint width_0 = uint(_S2);
    float _S3 = shape_0.y;

#line 80
    uint height_0 = uint(_S3);
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S2 - 1.0, _S3 - 1.0));
    float _S4 = clamped_0.x;

#line 82
    uint x0_0 = uint(_S4);
    float _S5 = clamped_0.y;

#line 83
    uint y0_0 = uint(_S5);
    uint _S6 = min(x0_0 + 1U, width_0 - 1U);

    float tx_0 = _S4 - float(x0_0);
    float ty_0 = _S5 - float(y0_0);
    int column_0 = int(which_0 * width_0);
    uint _S7 = 1U + slice_0 * height_0;

#line 89
    int row0_0 = int(_S7 + y0_0);
    int row1_0 = int(_S7 + min(y0_0 + 1U, height_0 - 1U));
    int _S8 = column_0 + int(x0_0);

#line 91
    float4 _S9 = FogBackdropVolume_texel_0(int2(_S8, row0_0), kernelContext_1);

#line 91
    float3 _S10 = _S9.xyz;
    int _S11 = column_0 + int(_S6);

#line 92
    float4 _S12 = FogBackdropVolume_texel_0(int2(_S11, row0_0), kernelContext_1);

#line 91
    float3 bottom_0 = cyFogLerp_0(_S10, _S12.xyz, tx_0);

#line 91
    float4 _S13 = FogBackdropVolume_texel_0(int2(_S8, row1_0), kernelContext_1);

    float3 _S14 = _S13.xyz;

#line 93
    float4 _S15 = FogBackdropVolume_texel_0(int2(_S11, row1_0), kernelContext_1);

    return cyFogLerp_0(bottom_0, cyFogLerp_0(_S14, _S15.xyz, tx_0), ty_0);
}


#line 48
struct CyFogAtPoint_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 26 "src/rendering/fog/shaders/fog_backdrop.slang"
float4 FogBackdropVolume_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

#line 26
    int3 _S16 = int3(coordinate_1, int(0));

#line 26
    return ((kernelContext_2->fogBackdrop_0->volume_0).read(vec<uint,2>(((_S16)).xy), uint(((_S16)).z)));
}


#line 70 "src/rendering/shaders/cy/volumetric_fog.slang"
float cyFogSliceDepth_0(float4 shape_1, float4 planes_0, float slice_1)
{
    float _S17 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_1 + 1.0, _S17) / _S17, max(shape_1.w, 1.0)));
}


#line 100
CyFogAtPoint_0 cyFogAt_0(float3 relativePosition_0, KernelContext_0 thread* kernelContext_3)
{
    thread CyFogAtPoint_0 result_0;
    float3 _S18 = float3(1.0) ;

#line 103
    (&result_0)->transmittance_0 = _S18;
    float3 _S19 = float3(0.0) ;

#line 104
    (&result_0)->inScattering_0 = _S19;

#line 104
    float4 _S20 = FogBackdropVolume_texel_1(int2(int(0), int(0)), kernelContext_3);

#line 104
    float4 _S21 = FogBackdropVolume_texel_1(int2(int(1), int(0)), kernelContext_3);

#line 104
    float4 _S22 = FogBackdropVolume_texel_1(int2(int(2), int(0)), kernelContext_3);

#line 104
    float4 _S23 = FogBackdropVolume_texel_1(int2(int(3), int(0)), kernelContext_3);

#line 104
    float4 _S24 = FogBackdropVolume_texel_1(int2(int(4), int(0)), kernelContext_3);

#line 104
    float4 _S25 = FogBackdropVolume_texel_1(int2(int(5), int(0)), kernelContext_3);

#line 111
    float3 offset_0 = relativePosition_0 - _S25.xyz;
    float depth_0 = dot(offset_0, _S20.xyz);

#line 112
    bool _S26;
    if((_S20.w) < 0.5)
    {

#line 113
        _S26 = true;

#line 113
    }
    else
    {

#line 113
        _S26 = depth_0 <= 0.0;

#line 113
    }

#line 113
    if(_S26)
    {
        return result_0;
    }



    float2 texel_1 = float2((dot(offset_0, _S21.xyz) / (depth_0 * _S21.w) * 0.5 + 0.5) * _S23.x - 0.5, (dot(offset_0, _S22.xyz) / (depth_0 * _S22.w) * 0.5 + 0.5) * _S23.y - 0.5);



    float _S27 = _S23.z;

#line 124
    uint last_0 = uint(_S27) - 1U;
    float first_0 = cyFogSliceDepth_0(_S23, _S24, 0.0);



    float _S28 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

#line 129
    float fraction_0;

#line 129
    uint farSlice_0;

#line 129
    float3 nearT_0;

#line 129
    float3 nearS_0;
    if(depth_0 > first_0)
    {
        float _S29 = _S24.x;


        uint _S30 = min(uint(max(pow(saturate((depth_0 - _S29) / max(_S24.y - _S29, 9.99999997475242708e-07)), 1.0 / max(_S23.w, 1.0)) * _S27 - 1.0, 0.0)), last_0);

#line 135
        float3 _S31 = cyFogPlane_0(_S23, _S30, texel_1, 0U, kernelContext_3);

#line 135
        float3 _S32 = cyFogPlane_0(_S23, _S30, texel_1, 1U, kernelContext_3);


        uint _S33 = _S30 + 1U;

#line 138
        uint _S34 = min(_S33, last_0);
        float nearEdge_0 = cyFogSliceDepth_0(_S23, _S24, float(_S30));
        float farEdge_0 = cyFogSliceDepth_0(_S23, _S24, float(_S33));
        if(_S30 == last_0)
        {

#line 141
            fraction_0 = 1.0;

#line 141
        }
        else
        {

#line 141
            fraction_0 = saturate((depth_0 - nearEdge_0) / max(farEdge_0 - nearEdge_0, 9.99999997475242708e-07));

#line 141
        }

#line 141
        farSlice_0 = _S34;

#line 141
        nearT_0 = _S31;

#line 141
        nearS_0 = _S32;

#line 130
    }
    else
    {

#line 130
        farSlice_0 = 0U;

#line 130
        nearT_0 = _S18;

#line 130
        fraction_0 = _S28;

#line 130
        nearS_0 = _S19;

#line 130
    }

#line 130
    float3 _S35 = cyFogPlane_0(_S23, farSlice_0, texel_1, 0U, kernelContext_3);

#line 130
    float3 _S36 = cyFogPlane_0(_S23, farSlice_0, texel_1, 1U, kernelContext_3);

#line 145
    (&result_0)->transmittance_0 = cyFogLerp_0(nearT_0, _S35, fraction_0);
    (&result_0)->inScattering_0 = cyFogLerp_0(nearS_0, _S36, fraction_0);
    return result_0;
}


#line 32 "src/rendering/fog/shaders/fog_backdrop.slang"
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 32
struct pixelInput_0
{
    float2 corner_0 [[user(TEXCOORD)]];
};

)cy_msl"
    R"cy_msl(
#line 47
[[fragment]] pixelOutput_0 cyFogBackdropFragment(pixelInput_0 _S37 [[stage_in]], float4 clip_0 [[position]], FogBackdropSet_default_0 constant* fogBackdrop_1 [[buffer(0)]])
{

#line 47
    thread KernelContext_0 kernelContext_4;

#line 47
    (&kernelContext_4)->fogBackdrop_0 = fogBackdrop_1;

#line 47
    float4 _S38 = FogBackdropVolume_texel_1(int2(int(1), int(0)), &kernelContext_4);

#line 47
    float4 _S39 = FogBackdropVolume_texel_1(int2(int(2), int(0)), &kernelContext_4);

#line 47
    float4 _S40 = FogBackdropVolume_texel_1(int2(int(0), int(0)), &kernelContext_4);

#line 52
    float3 ray_0 = _S40.xyz + _S38.xyz * float3((_S37.corner_0.x * _S38.w))  + _S39.xyz * float3((_S37.corner_0.y * _S39.w)) ;

#line 52
    float4 _S41 = FogBackdropVolume_texel_1(int2(int(5), int(0)), &kernelContext_4);

    float3 _S42 = _S41.xyz;

#line 54
    float4 _S43 = FogBackdropVolume_texel_1(int2(int(4), int(0)), &kernelContext_4);

#line 54
    CyFogAtPoint_0 _S44 = cyFogAt_0(_S42 + ray_0 * float3(_S43.y) , &kernelContext_4);

#line 54
    pixelOutput_0 _S45 = { float4(_S44.inScattering_0, _S44.transmittance_0.x) };


    return _S45;
}

)cy_msl";

}  // namespace cy::rendering::fog
