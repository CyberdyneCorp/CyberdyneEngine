#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the volumetric fog march. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// volumetric_fog.metal, 37627 bytes.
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


#line 135 "src/rendering/fog/shaders/fog_march.slang"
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


#line 135
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 169
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 169
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 656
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

#line 666
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 671
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 670
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 672
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 210
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S4 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S4) / _S4, max(shape_1.w, 1.0)));
}


#line 226
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S5 = q_0.xyz;

#line 228
    float3 t_0 = cross(_S5, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S5, t_0);
}


float fogInsideDistance_0(float shape_2, float3 size_0, float3 local_0)
{
    float _S6 = local_0.x;

#line 235
    float _S7 = local_0.z;

#line 235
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


#line 254 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S12 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S13 = uint3(int3(cell_1));

#line 259
    uint corner_0 = 0U;

#line 259
    float sum_0 = 0.0;

    for(;;)
    {

#line 261
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 261
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S12, _S12, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S13 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 261
        corner_0 = corner_0 + 1U;

#line 261
        sum_0 = sum_1;

#line 261
    }

#line 268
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

#line 279
    uint octave_0 = 0U;

#line 279
    float mixed_0 = 0.0;


    for(;;)
    {

#line 282
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 282
            break;
        }
        uint _S15 = octave_0 + 1U;

#line 284
        float mixed_1 = mixed_0 + fogValueNoise_0(_S14 * float3(float(_S15)) ) * (float(2U - octave_0) / 3.0);

#line 282
        octave_0 = _S15;

#line 282
        mixed_0 = mixed_1;

#line 282
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 217
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 289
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

#line 322
    (&sample_1)->scattering_0 = _S16;
    (&sample_1)->sunScattering_0 = _S16;
    (&sample_1)->emission_0 = _S16;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 326
    float4 _S17 = fogWord_0(15U, kernelContext_3);

#line 326
    float4 _S18 = fogWord_0(6U, kernelContext_3);

#line 331
    uint _S19 = min(uint(_S18.w), 16U);
    float _S20 = _S17.x;

#line 332
    uint entry_0;

#line 332
    if(_S20 > 0.0)
    {

#line 332
        entry_0 = 0U;

#line 332
    }
    else
    {

#line 332
        entry_0 = 1U;

#line 332
    }

#line 332
    for(;;)
    {

#line 332
        if(entry_0 <= _S19)
        {
        }
        else
        {

#line 332
            break;
        }

#line 338
        thread float4 emission_2 = float4(0.0) ;

#line 338
        float strength_1;

#line 338
        float density_0;

#line 338
        float4 noise_1;

#line 338
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S21 = max(world_1.y - _S17.y, 0.0);

#line 341
            float4 _S22 = fogWord_0(16U, kernelContext_3);

            float _S23 = exp(- _S21 / max(_S17.z, 0.00100000004749745));
            float4 _S24 = float4(_S22.xyz, _S20);
            emission_2.w = _S17.w;
            float _S25 = _S22.w;

#line 346
            float4 _S26 = fogWord_0(17U, kernelContext_3);

#line 346
            strength_1 = _S25;

#line 346
            noise_1 = _S26;

#line 346
            medium_0 = _S24;

#line 346
            density_0 = _S23;

#line 339
        }
        else
        {

#line 351
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 351
            float4 _S27 = fogWord_0(base_0, kernelContext_3);

#line 351
            float4 _S28 = fogWord_0(base_0 + 1U, kernelContext_3);

#line 351
            float4 _S29 = fogWord_0(base_0 + 4U, kernelContext_3);



            float inside_0 = fogInsideDistance_0(_S27.w, _S28.xyz, fogRotate_0(_S29, world_1 - _S27.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 332
                continue;
            }

#line 360
            float _S30 = _S28.w;

#line 360
            if(_S30 <= 0.0)
            {

#line 360
                strength_1 = 1.0;

#line 360
            }
            else
            {

#line 360
                strength_1 = saturate(inside_0 / _S30);

#line 360
            }

#line 360
            float4 _S31 = fogWord_0(base_0 + 2U, kernelContext_3);

#line 360
            float4 _S32 = fogWord_0(base_0 + 3U, kernelContext_3);

            emission_2 = _S32;

#line 362
            float4 _S33 = fogWord_0(base_0 + 5U, kernelContext_3);

#line 362
            float4 _S34 = fogWord_0(base_0 + 6U, kernelContext_3);

#line 360
            float _S35 = strength_1;

#line 360
            strength_1 = _S34.x;

#line 360
            noise_1 = _S33;

#line 360
            medium_0 = _S31;

#line 360
            density_0 = _S35;

#line 339
        }

#line 339
        float density_1;

#line 368
        if(strength_1 > 0.0)
        {

#line 368
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 368
        }
        else
        {

#line 368
            density_1 = density_0;

#line 368
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 332
        entry_0 = entry_0 + 1U;

#line 332
    }

#line 375
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_1, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_4)
{
    int _S36 = extent_0 - int(1);
    int3 _S37 = int3(corner_1 + clamp(texel_0, int2(int(0), int(0)), int2(_S36, _S36)), int(0));

#line 381
    float _S38;

#line 381
    if(reference_0 >= ((kernelContext_4->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S37)).xy), uint(((_S37)).z)).x))
    {

#line 381
        _S38 = 1.0;

#line 381
    }
    else
    {

#line 381
        _S38 = 0.0;

#line 381
    }

#line 381
    return _S38;
}



float fogMapVisibility_0(uint index_2, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_5)
{

#line 386
    float4 _S39 = fogWord_1(213U, kernelContext_5);

    float2 _S40 = _S39.xy;

#line 388
    float4 _S41 = fogWord_1(14U, kernelContext_5);
    float size_1 = _S41.y;

#line 389
    float4 _S42 = fogWord_1(14U, kernelContext_5);
    float bias_0 = _S42.x;
    float2 uv_0 = place_0.xy;

#line 391
    float2 uv_1;

#line 391
    float2 corner_2;

#line 391
    float size_2;

#line 391
    float bias_1;
    if(index_2 < count_0)
    {
        uint _S43 = 2U * index_2;

#line 394
        float4 _S44 = fogWord_1(214U + _S43, kernelContext_5);

#line 394
        float4 _S45 = fogWord_1(212U, kernelContext_5);
        float side_0 = _S45.w;
        float _S46 = _S44.x;

#line 396
        float bias_2 = bias_0 * (size_1 / (side_0 * _S46));

#line 396
        float4 _S47 = fogWord_1(215U + _S43, kernelContext_5);

        float2 _S48 = _S47.xy;

#line 398
        uv_1 = uv_0 * float2(_S46)  + _S44.yz;

#line 398
        size_2 = side_0;

#line 398
        corner_2 = _S48;

#line 398
        bias_1 = bias_2;

#line 392
    }
    else
    {

#line 392
        uv_1 = uv_0;

)cy_msl"
    R"cy_msl(#line 392
        size_2 = size_1;

#line 392
        corner_2 = _S40;

#line 392
        bias_1 = bias_0;

#line 392
    }

#line 401
    float _S49 = uv_1.x;

#line 401
    bool _S50;

#line 401
    if(_S49 < 0.0)
    {

#line 401
        _S50 = true;

#line 401
    }
    else
    {

#line 401
        _S50 = _S49 > 1.0;

#line 401
    }

#line 401
    if(_S50)
    {

#line 401
        _S50 = true;

#line 401
    }
    else
    {

#line 401
        _S50 = (uv_1.y) < 0.0;

#line 401
    }

#line 401
    if(_S50)
    {

#line 401
        _S50 = true;

#line 401
    }
    else
    {

#line 401
        _S50 = (uv_1.y) > 1.0;

#line 401
    }

#line 401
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

#line 411
    float _S53 = fogLit_0(reference_1, _S51, _S52, extent_1, kernelContext_5);

#line 411
    float _S54 = fogLit_0(reference_1, _S51, _S52 + int2(int(1), int(0)), extent_1, kernelContext_5);

    float _S55 = a_0.x;

#line 412
    float top_0 = mix(_S53, _S54, _S55);

#line 412
    float _S56 = fogLit_0(reference_1, _S51, _S52 + int2(int(0), int(1)), extent_1, kernelContext_5);

#line 412
    float _S57 = fogLit_0(reference_1, _S51, _S52 + int2(int(1), int(1)), extent_1, kernelContext_5);



    return mix(top_0, mix(_S56, _S57, _S55), a_0.y);
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_6)
{

#line 420
    bool _S58;

#line 420
    float4 _S59 = fogWord_1(7U, kernelContext_6);

    if((_S59.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 426
    float4 _S60 = fogWord_1(10U, kernelContext_6);
    float _S61 = dot(_S60, p_0);

#line 427
    float4 _S62 = fogWord_1(11U, kernelContext_6);

#line 427
    float _S63 = dot(_S62, p_0);

#line 427
    float4 _S64 = fogWord_1(12U, kernelContext_6);

#line 427
    float _S65 = dot(_S64, p_0);

#line 427
    float4 _S66 = fogWord_1(13U, kernelContext_6);
    float _S67 = dot(_S66, p_0);
    if(_S67 <= 0.0)
    {
        return 1.0;
    }
    float3 _S68 = float3(_S61, _S63, _S65) / float3(_S67) ;

#line 433
    float4 _S69 = fogWord_1(212U, kernelContext_6);

    uint _S70 = min(uint(_S69.x), 4U);
    float away_0 = length(relative_0);

#line 436
    uint index_3 = 0U;

    for(;;)
    {

#line 438
        bool _S71 = index_3 < _S70;

#line 438
        _S58 = _S71;

#line 438
        bool _S72;

#line 438
        if(_S71)
        {

#line 438
            float4 _S73 = fogWord_1(214U + 2U * index_3, kernelContext_6);

#line 438
            _S72 = away_0 >= (_S73.w);

#line 438
        }
        else
        {

#line 438
            _S72 = false;

#line 438
        }

#line 438
        if(_S72)
        {
        }
        else
        {

#line 438
            break;
        }

#line 438
        index_3 = index_3 + 1U;

#line 438
    }

#line 438
    float own_0;

#line 443
    if(_S58)
    {

#line 443
        float4 _S74 = fogWord_1(214U + 2U * index_3, kernelContext_6);

        float reach_0 = _S74.w;
        float _S75 = max(reach_0 * _S69.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_0 - (reach_0 - _S75)) / _S75);
        if((index_3 + 1U) == _S70)
        {

#line 448
            own_0 = _S69.z;

#line 448
        }
        else
        {

#line 448
            own_0 = 1.0;

#line 448
        }

#line 448
        own_0 = own_1 * own_0;

#line 443
    }
    else
    {

#line 443
        own_0 = 1.0;

#line 443
    }

#line 443
    uint step_1 = 0U;

#line 443
    float visible_0 = 0.0;

#line 453
    for(;;)
    {

#line 453
        if(step_1 < 2U)
        {
        }
        else
        {

#line 453
            break;
        }

#line 453
        float share_1;

        if(step_1 == 0U)
        {

#line 455
            share_1 = own_0;

#line 455
        }
        else
        {

#line 455
            share_1 = 1.0 - own_0;

#line 455
        }
        if(share_1 > 0.0)
        {

#line 456
            float _S76 = fogMapVisibility_0(index_3 + step_1, _S70, _S68, kernelContext_6);

#line 456
            visible_0 = visible_0 + share_1 * _S76;

#line 456
        }

)cy_msl"
    R"cy_msl(#line 453
        step_1 = step_1 + 1U;

#line 453
    }

#line 461
    return visible_0;
}


#line 176
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_7)
{

#line 176
    float4 _S77 = fogWord_1(224U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_7);


    return _S77.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_8)
{

#line 182
    float4 _S78 = fogWord_1(222U, kernelContext_8);

#line 182
    float4 _S79 = fogWord_1(223U, kernelContext_8);

#line 187
    float3 _S80 = _S79.xyz;

#line 187
    float3 coordinate_0 = clamp((world_2 - _S78.xyz) / float3(max(_S78.w, 9.99999997475242708e-07)) , float3(0.0) , _S80 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S81 = uint3(lowF_0);

#line 189
    uint3 _S82 = uint3(1U) ;
    uint3 high_0 = min(_S81 + _S82, uint3(_S80) - _S82);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S83 = _S81.x;

#line 192
    uint _S84 = _S81.y;

#line 192
    uint _S85 = _S81.z;

#line 192
    float3 _S86 = fogIndirectPoint_0(uint3(_S83, _S84, _S85), _S79, kernelContext_8);
    uint _S87 = high_0.x;

#line 193
    float3 _S88 = fogIndirectPoint_0(uint3(_S87, _S84, _S85), _S79, kernelContext_8);
    uint _S89 = high_0.y;

#line 194
    float3 _S90 = fogIndirectPoint_0(uint3(_S83, _S89, _S85), _S79, kernelContext_8);

#line 194
    float3 _S91 = fogIndirectPoint_0(uint3(_S87, _S89, _S85), _S79, kernelContext_8);

    uint _S92 = high_0.z;

#line 196
    float3 _S93 = fogIndirectPoint_0(uint3(_S83, _S84, _S92), _S79, kernelContext_8);

#line 196
    float3 _S94 = fogIndirectPoint_0(uint3(_S87, _S84, _S92), _S79, kernelContext_8);

#line 196
    float3 _S95 = fogIndirectPoint_0(uint3(_S83, _S89, _S92), _S79, kernelContext_8);

#line 196
    float3 _S96 = fogIndirectPoint_0(uint3(_S87, _S89, _S92), _S79, kernelContext_8);

#line 196
    float3 _S97 = float3(t_3.x) ;



    float3 x00_0 = _S86 + (_S88 - _S86) * _S97;

    float3 x01_0 = _S93 + (_S94 - _S93) * _S97;

#line 202
    float3 _S98 = float3(t_3.y) ;

    float3 y0_0 = x00_0 + (_S90 + (_S91 - _S90) * _S97 - x00_0) * _S98;

    return y0_0 + (x01_0 + (_S95 + (_S96 - _S95) * _S97 - x01_0) * _S98 - y0_0) * float3(t_3.z) ;
}


#line 678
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


#line 719
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_9)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S99 = point_0 + frame_0->worldOffset_0;

#line 722
    FogMediumSample_0 _S100 = fogSampleMedium_0(_S99, column_1->cosToSun_0, kernelContext_9);

#line 722
    float _S101 = fogShadowVisibility_0(point_0, kernelContext_9);

#line 722
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 724
        float3 _S102 = fogIndirectAt_0(_S99, kernelContext_9);

#line 724
        lit_0 = _S102;

#line 724
    }
    else
    {

#line 724
        lit_0 = frame_0->ambient_0;

#line 724
    }
    *unlit_0 = _S100.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S101)  + _S100.scattering_0 * lit_0 + _S100.emission_0;

    return _S100;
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


#line 466 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_1, KernelContext_0 thread* kernelContext_10)
{

#line 466
    float4 _S103 = fogWord_0(130U, kernelContext_10);

#line 466
    float4 _S104 = fogWord_0(131U, kernelContext_10);

#line 466
    float4 _S105 = fogWord_0(132U, kernelContext_10);

#line 466
    float4 _S106 = fogWord_0(133U, kernelContext_10);

#line 472
    thread ClusterGrid_0 grid_2;
    uint3 _S107 = uint3(_S104.xyz);

#line 473
    (&grid_2)->dimensions_0 = _S107;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S103.z);
    (&grid_2)->nearPlane_0 = _S105.x;
    (&grid_2)->farPlane_0 = _S105.y;
    (&grid_2)->sliceScale_0 = _S105.z;
    (&grid_2)->sliceBias_0 = _S105.w;
    *first_0 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S104.xy), _S107.xy - uint2(1U) );

#line 482
    thread ClusterGrid_0 _S108 = grid_2;

#line 482
    uint _S109 = clusterSliceOf_0(&_S108, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S109);

#line 483
    thread ClusterGrid_0 _S110 = grid_2;

#line 483
    uint _S111 = clusterIndexOf_0(&_S110, coord_1);
    uint header_0 = _S111 * uint(_S103.w);
    if(header_0 >= uint(_S106.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_10->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S112 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 491
    *count_1 = _S112;

#line 491
    bool _S113;
    if(_S112 > 0U)
    {

#line 492
        _S113 = (*first_0) < uint(_S106.y);

#line 492
    }
    else
    {

#line 492
        _S113 = false;

#line 492
    }

#line 492
    return _S113;
}


#line 547
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 547
    float2 _S114 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S114.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S114.y) / scale_0) / blur_0);
}


#line 534
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);

    float _S115 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S116 = max(length_0, 0.00009999999747379);


    float _S117 = _S115 * _S116;

#line 542
    return atan2(_S117, _S115 * _S115 + (-0.5 * _S116 - along_1) * (0.5 * _S116 - along_1)) / _S117;
}


#line 495
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_11)
{

    int3 _S118 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 498
    float _S119;

#line 498
    if(reference_2 >= ((kernelContext_11->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S118)).xy), uint(((_S118)).z)).x))
    {

)cy_msl"
    R"cy_msl(#line 498
        _S119 = 1.0;

#line 498
    }
    else
    {

#line 498
        _S119 = 0.0;

#line 498
    }

#line 498
    return _S119;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_12)
{

#line 502
    float4 _S120 = fogWord_1(130U, kernelContext_12);

    if(slot_0 >= (min(uint(_S120.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 508
    float4 _S121 = fogWord_1(base_1 + 4U, kernelContext_12);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S121.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 510
    float4 _S122 = fogWord_1(base_1, kernelContext_12);
    float _S123 = dot(_S122, p_1);

#line 511
    float4 _S124 = fogWord_1(base_1 + 1U, kernelContext_12);

#line 511
    float _S125 = dot(_S124, p_1);

#line 511
    float4 _S126 = fogWord_1(base_1 + 2U, kernelContext_12);
    float _S127 = dot(_S126, p_1);

#line 512
    float4 _S128 = fogWord_1(base_1 + 3U, kernelContext_12);

#line 512
    float _S129 = dot(_S128, p_1);
    if(_S129 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S123, _S125) / float2(_S129) ;
    float _S130 = uv_2.x;

#line 518
    bool _S131;

#line 518
    if(_S130 < 0.0)
    {

#line 518
        _S131 = true;

#line 518
    }
    else
    {

#line 518
        _S131 = _S130 > 1.0;

#line 518
    }

#line 518
    if(_S131)
    {

#line 518
        _S131 = true;

#line 518
    }
    else
    {

#line 518
        _S131 = (uv_2.y) < 0.0;

#line 518
    }

#line 518
    if(_S131)
    {

#line 518
        _S131 = true;

#line 518
    }
    else
    {

#line 518
        _S131 = (uv_2.y) > 1.0;

#line 518
    }

#line 518
    if(_S131)
    {
        return 1.0;
    }
    float reference_3 = _S127 / _S129;
    float2 t_4 = uv_2 * float2(_S121.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 525
    float _S132 = fogLampLit_0(reference_3, f_1, _S121, kernelContext_12);

#line 525
    float _S133 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S121, kernelContext_12);

    float _S134 = a_1.x;

#line 526
    float top_1 = mix(_S132, _S133, _S134);

#line 526
    float _S135 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S121, kernelContext_12);

#line 526
    float _S136 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S121, kernelContext_12);



    return mix(top_1, mix(_S135, _S136, _S134), a_1.y);
}


#line 561
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_13)
{

#line 562
    uint _S137 = lamp_1->kind_0;

    bool _S138 = (lamp_1->kind_0) == 2U;

#line 564
    bool cone_0;

#line 564
    if(_S138)
    {

#line 564
        cone_0 = true;

#line 564
    }
    else
    {

#line 564
        cone_0 = _S137 == 3U;

#line 564
    }

#line 564
    bool _S139;
    if(!cone_0)
    {

#line 565
        _S139 = _S137 != 1U;

#line 565
    }
    else
    {

#line 565
        _S139 = false;

#line 565
    }

#line 565
    if(_S139)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_3 = window_0 * window_0;

#line 574
    float shape_4;
    if(cone_0)
    {

#line 575
        float _S140 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));



        if(_S138)
        {

#line 579
            shape_4 = _S140 * _S140;

#line 579
        }
        else
        {

#line 579
            shape_4 = _S140;

#line 579
        }

#line 579
        shape_4 = shape_3 * shape_4;

#line 575
    }
    else
    {

#line 575
        shape_4 = shape_3;

#line 575
    }

#line 581
    if(shape_4 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S141 = lamp_1->intensity_0 * shape_4 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 586
    float _S142 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_13);


    return lamp_1->color_0 * float3((_S141 * _S142)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_1, bool thread* close_0, KernelContext_0 thread* kernelContext_14)
{

    thread uint first_1 = 0U;
    thread uint count_2 = 0U;

#line 597
    float _S143 = medium_1->scattered_0;

#line 597
    bool _S144;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 598
        _S144 = true;

#line 598
    }
    else
    {

#line 598
        bool _S145 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_2, kernelContext_14);

#line 598
        _S144 = !_S145;

#line 598
    }

)cy_msl"
    R"cy_msl(#line 598
    if(_S144)
    {
        return float3(0.0) ;
    }
    float _S146 = medium_1->scatteredAnisotropy_0 / max(_S143, 9.99999971718068537e-10);

#line 602
    float4 _S147 = fogWord_0(130U, kernelContext_14);
    uint _S148 = uint(_S147.x);

#line 603
    float4 _S149 = fogWord_0(133U, kernelContext_14);
    uint _S150 = uint(_S149.y);
    float3 _S151 = float3(0.0) ;

#line 605
    uint entry_1 = 0U;

#line 605
    float3 arriving_0 = _S151;
    for(;;)
    {

#line 606
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 606
            break;
        }
        if(entry_1 >= count_2)
        {

#line 608
            _S144 = true;

#line 608
        }
        else
        {

#line 608
            _S144 = (first_1 + entry_1) >= _S150;

#line 608
        }

#line 608
        if(_S144)
        {
            break;
        }
        uint index_4 = kernelContext_14->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_4 < _S148)
        {
            Light_0 lamp_2 = kernelContext_14->cyFogSet_0->lights_0[index_4];

#line 615
            thread Light_0 _S152 = lamp_2;

#line 615
            float3 _S153 = fogLampAt_0(&_S152, middle_1, direction_4, length_2, radius_2, _S146, across_1, kernelContext_14);

            float3 arriving_1 = arriving_0 + _S153;
            float reach_1 = length_2 + 16.0 * radius_2;

#line 618
            bool _S154;
            if(*close_0)
            {

#line 619
                _S154 = true;

#line 619
            }
            else
            {

#line 619
                if((lamp_2.kind_0) != 1U)
                {

#line 619
                    _S154 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_1;

#line 619
                }
                else
                {

#line 619
                    _S154 = false;

#line 619
                }

#line 619
            }

#line 619
            *close_0 = _S154;

#line 619
            arriving_0 = arriving_1;

#line 613
        }

#line 606
        entry_1 = entry_1 + 1U;

#line 606
    }

#line 623
    return medium_1->scattering_0 * arriving_0;
}


#line 690
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};


#line 701
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_2, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_15)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 708
        float3 _S155 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_2, &(&sample_2)->close_1, kernelContext_15);

        (&sample_2)->source_0 = (&sample_2)->source_0 + _S155;

#line 708
    }

#line 715
    return sample_2;
}


#line 730
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, float along_3, float step_3, float across_3, KernelContext_0 thread* kernelContext_16)
{
    thread float3 unlit_2;

#line 732
    FogMediumSample_0 _S156 = fogMediumAt_0(frame_2, column_3, along_3, &unlit_2, kernelContext_16);

#line 732
    thread FogMediumSample_0 _S157 = _S156;

#line 732
    FogLitSample_0 _S158 = fogLitBy_0(frame_2, column_3, along_3, step_3, across_3, &_S157, unlit_2, kernelContext_16);

    return _S158;
}


#line 1195
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1195
    thread KernelContext_0 kernelContext_17;

#line 1195
    (&kernelContext_17)->cyFogSet_0 = cyFogSet_1;

#line 1195
    float4 _S159 = fogWord_0(0U, &kernelContext_17);

#line 1195
    float4 _S160 = fogWord_0(1U, &kernelContext_17);

#line 1195
    float4 _S161 = fogWord_0(2U, &kernelContext_17);

#line 1195
    float4 _S162 = fogWord_0(3U, &kernelContext_17);

#line 1195
    float4 _S163 = fogWord_0(4U, &kernelContext_17);

#line 1202
    uint width_0 = uint(_S162.x);
    uint height_0 = uint(_S162.y);
    uint _S164 = uint(_S162.z);
    uint _S165 = id_0.x;

#line 1205
    bool _S166;

#line 1205
    if(_S165 == 0U)
    {

#line 1205
        _S166 = (id_0.y) == 0U;

#line 1205
    }
    else
    {

#line 1205
        _S166 = false;

#line 1205
    }

#line 1205
    uint slice_1;

#line 1205
    if(_S166)
    {

#line 1205
        slice_1 = 0U;

#line 1216
        for(;;)
        {

#line 1216
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 1216
                break;
            }
            uint2 _S167 = uint2(slice_1, 0U);

#line 1218
            float4 _S168 = fogWord_0(slice_1, &kernelContext_17);

#line 1218
            (&kernelContext_17)->cyFogSet_0->output_0.write(_S168,_S167);

#line 1216
            slice_1 = slice_1 + 1U;

#line 1216
        }

#line 1205
    }

#line 1222
    if(_S165 >= width_0)
    {

#line 1222
        _S166 = true;

#line 1222
    }
    else
    {

#line 1222
        _S166 = (id_0.y) >= height_0;

#line 1222
    }

#line 1222
    if(_S166)
    {
        return;
    }

#line 1224
    FogColumn_0 _S169 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S159, _S160, _S161, _S162, &kernelContext_17);

#line 1230
    thread FogFrameLight_0 frame_3;

#line 1230
    float4 _S170 = fogWord_0(5U, &kernelContext_17);
    (&frame_3)->eye_0 = _S170.xyz;

)cy_msl"
    R"cy_msl(#line 1231
    float4 _S171 = fogWord_0(6U, &kernelContext_17);
    (&frame_3)->worldOffset_0 = _S171.xyz;

#line 1232
    float4 _S172 = fogWord_0(8U, &kernelContext_17);
    (&frame_3)->sunIlluminance_0 = _S172.xyz;

#line 1233
    float4 _S173 = fogWord_0(9U, &kernelContext_17);
    (&frame_3)->ambient_0 = _S173.xyz;

#line 1234
    float4 _S174 = fogWord_0(9U, &kernelContext_17);
    (&frame_3)->indirect_0 = (_S174.w) > 0.5;

#line 1235
    float4 _S175 = fogWord_0(8U, &kernelContext_17);
    (&frame_3)->lamps_0 = (_S175.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S160.w / float(width_0);
    uint _S176 = max(uint(_S163.z), 1U);

#line 1253
    float3 _S177 = float3(0.0) ;

#line 1253
    float previous_0 = 0.0;

#line 1253
    slice_1 = 0U;

#line 1253
    float carried_0 = 1.0;

#line 1253
    float3 scattered_2 = _S177;
    for(;;)
    {

#line 1254
        if(slice_1 < _S164)
        {
        }
        else
        {

#line 1254
            break;
        }
        float distance_1 = fogSliceDepth_0(_S162, _S163, slice_1) / _S169.forwardCosine_0;

#line 1263
        float _S178 = max(distance_1 - previous_0, 0.0) / float(_S176);

#line 1263
        uint sub_0 = 0U;

#line 1272
        for(;;)
        {

#line 1272
            if(sub_0 < _S176)
            {
            }
            else
            {

#line 1272
                break;
            }

#line 1283
            float along_4 = previous_0 + (float(sub_0) + 0.5) * _S178;

#line 1283
            thread FogFrameLight_0 _S179 = frame_3;

#line 1283
            thread FogColumn_0 _S180 = _S169;

#line 1283
            FogLitSample_0 _S181 = fogLitAt_0(&_S179, &_S180, along_4, _S178, 0.0, &kernelContext_17);

#line 1299
            float extinction_3 = max(_S181.extinction_2, 0.0) * _S178;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1300
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1302
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S181.extinction_2, 9.99999997475242708e-07);

#line 1302
            }
            else
            {

#line 1302
                integrated_0 = _S178;

#line 1302
            }

            float3 scattered_3 = scattered_2 + _S181.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 1272
            sub_0 = sub_0 + 1U;

#line 1272
            carried_0 = carried_1;

#line 1272
            scattered_2 = scattered_3;

#line 1272
        }

#line 1314
        uint row_0 = 1U + slice_1 * height_0 + id_0.y;
        (&kernelContext_17)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S165, row_0));
        (&kernelContext_17)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_0 + _S165, row_0));

#line 1254
        uint slice_2 = slice_1 + 1U;

#line 1254
        previous_0 = distance_1;

#line 1254
        slice_1 = slice_2;

#line 1254
    }

#line 1319
    return;
}

)cy_msl";

/// volumetric_fog_table.metal, 45269 bytes.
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


#line 135 "src/rendering/fog/shaders/fog_march.slang"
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


#line 135
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 169
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 169
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 656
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

#line 666
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 671
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 670
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 672
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 210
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
#line 635 "src/rendering/fog/shaders/fog_march.slang"
void fogAirStretch_0(float3 direction_2, float nearDistance_0, float farDistance_0, float3 thread* extinction_0, float3 thread* source_0, KernelContext_0 thread* kernelContext_3)
{

#line 636
    float4 device* table_words_3 = kernelContext_3->cyFogSet_0->air_0;

#line 636
    CyAerialPerspective_0 _S26 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(nearDistance_0) );

#line 636
    CyAerialPerspective_0 _S27 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(farDistance_0) );

#line 643
    float3 _S28 = float3(9.99999997475242708e-07) ;

#line 643
    float3 nearT_1 = max(_S26.transmittance_0, _S28);

    float3 added_0 = max(_S27.inScattering_0 - _S26.inScattering_0, float3(0.0) ) / nearT_1;

#line 645
    float3 _S29 = float3(max(farDistance_0 - nearDistance_0, 9.99999997475242708e-07)) ;
    float3 _S30 = - log(max(saturate(_S27.transmittance_0 / nearT_1), _S28)) / _S29;

#line 646
    *extinction_0 = _S30;
    float3 x_1 = _S30 * _S29;
    float _S31 = x_1.x;

#line 648
    float _S32;

#line 648
    if(_S31 < 0.00100000004749745)
    {

#line 648
        _S32 = 1.0 - 0.5 * _S31;

#line 648
    }
    else
    {

#line 648
        _S32 = (1.0 - exp(- _S31)) / _S31;

#line 648
    }
    float _S33 = x_1.y;

#line 649
    float _S34;

#line 649
    if(_S33 < 0.00100000004749745)
    {

#line 649
        _S34 = 1.0 - 0.5 * _S33;

#line 649
    }
    else
    {

#line 649
        _S34 = (1.0 - exp(- _S33)) / _S33;

#line 649
    }
    float _S35 = x_1.z;

#line 650
    float _S36;

#line 650
    if(_S35 < 0.00100000004749745)
    {

#line 650
        _S36 = 1.0 - 0.5 * _S35;

#line 650
    }
    else
    {

#line 650
        _S36 = (1.0 - exp(- _S35)) / _S35;

#line 650
    }
    *source_0 = added_0 / (_S29 * float3(_S32, _S34, _S36));
    return;
}


#line 226
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S37 = q_0.xyz;

#line 228
    float3 t_0 = cross(_S37, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S37, t_0);
}


float fogInsideDistance_0(float shape_6, float3 size_0, float3 local_0)
{
    float _S38 = local_0.x;

#line 235
    float _S39 = local_0.z;

#line 235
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


#line 254 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S44 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S45 = uint3(int3(cell_1));

#line 259
    uint corner_0 = 0U;

#line 259
    float sum_0 = 0.0;

    for(;;)
    {

#line 261
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 261
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S44, _S44, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S45 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 261
        corner_0 = corner_0 + 1U;

#line 261
        sum_0 = sum_1;

#line 261
    }

#line 268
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

#line 279
    uint octave_0 = 0U;

#line 279
    float mixed_0 = 0.0;


    for(;;)
    {

#line 282
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 282
            break;
        }
        uint _S47 = octave_0 + 1U;

#line 284
        float mixed_1 = mixed_0 + fogValueNoise_0(_S46 * float3(float(_S47)) ) * (float(2U - octave_0) / 3.0);

#line 282
        octave_0 = _S47;

#line 282
        mixed_0 = mixed_1;

#line 282
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 217
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_1 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_1 * clamped_1;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_1 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 289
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

#line 322
    (&sample_1)->scattering_0 = _S48;
    (&sample_1)->sunScattering_0 = _S48;
    (&sample_1)->emission_0 = _S48;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 326
    float4 _S49 = fogWord_0(15U, kernelContext_4);

#line 326
    float4 _S50 = fogWord_0(6U, kernelContext_4);

#line 331
    uint _S51 = min(uint(_S50.w), 16U);
    float _S52 = _S49.x;

#line 332
    uint entry_0;

#line 332
    if(_S52 > 0.0)
    {

#line 332
        entry_0 = 0U;

#line 332
    }
    else
    {

#line 332
        entry_0 = 1U;

#line 332
    }

#line 332
    for(;;)
    {

#line 332
        if(entry_0 <= _S51)
        {
        }
        else
        {

#line 332
            break;
        }

#line 338
        thread float4 emission_2 = float4(0.0) ;

#line 338
        float strength_1;

#line 338
        float density_0;

#line 338
        float4 noise_1;

#line 338
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S53 = max(world_1.y - _S49.y, 0.0);

#line 341
            float4 _S54 = fogWord_0(16U, kernelContext_4);

            float _S55 = exp(- _S53 / max(_S49.z, 0.00100000004749745));
            float4 _S56 = float4(_S54.xyz, _S52);
            emission_2.w = _S49.w;
            float _S57 = _S54.w;

#line 346
            float4 _S58 = fogWord_0(17U, kernelContext_4);

#line 346
            strength_1 = _S57;

#line 346
            noise_1 = _S58;

#line 346
            medium_0 = _S56;

#line 346
            density_0 = _S55;

#line 339
        }
        else
        {

#line 351
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 351
            float4 _S59 = fogWord_0(base_0, kernelContext_4);

#line 351
            float4 _S60 = fogWord_0(base_0 + 1U, kernelContext_4);

#line 351
            float4 _S61 = fogWord_0(base_0 + 4U, kernelContext_4);



            float inside_0 = fogInsideDistance_0(_S59.w, _S60.xyz, fogRotate_0(_S61, world_1 - _S59.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 332
                continue;
            }

#line 360
            float _S62 = _S60.w;

#line 360
            if(_S62 <= 0.0)
            {

#line 360
                strength_1 = 1.0;

#line 360
            }
            else
            {

#line 360
                strength_1 = saturate(inside_0 / _S62);

#line 360
            }

#line 360
            float4 _S63 = fogWord_0(base_0 + 2U, kernelContext_4);

#line 360
            float4 _S64 = fogWord_0(base_0 + 3U, kernelContext_4);

            emission_2 = _S64;

#line 362
            float4 _S65 = fogWord_0(base_0 + 5U, kernelContext_4);

#line 362
            float4 _S66 = fogWord_0(base_0 + 6U, kernelContext_4);

#line 360
            float _S67 = strength_1;

#line 360
            strength_1 = _S66.x;

#line 360
            noise_1 = _S65;

#line 360
            medium_0 = _S63;

#line 360
            density_0 = _S67;

#line 339
        }

#line 339
        float density_1;

#line 368
        if(strength_1 > 0.0)
        {

#line 368
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 368
        }
        else
        {

#line 368
            density_1 = density_0;

#line 368
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 332
        entry_0 = entry_0 + 1U;

#line 332
    }

#line 375
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_1, int2 texel_2, int extent_0, KernelContext_0 thread* kernelContext_5)
{
    int _S68 = extent_0 - int(1);
    int3 _S69 = int3(corner_1 + clamp(texel_2, int2(int(0), int(0)), int2(_S68, _S68)), int(0));

#line 381
    float _S70;

#line 381
    if(reference_0 >= ((kernelContext_5->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S69)).xy), uint(((_S69)).z)).x))
    {

#line 381
        _S70 = 1.0;

#line 381
    }
    else
    {

#line 381
        _S70 = 0.0;

#line 381
    }

#line 381
    return _S70;
}



float fogMapVisibility_0(uint index_2, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_6)
{

#line 386
    float4 _S71 = fogWord_1(213U, kernelContext_6);

    float2 _S72 = _S71.xy;

#line 388
    float4 _S73 = fogWord_1(14U, kernelContext_6);
    float size_1 = _S73.y;

#line 389
    float4 _S74 = fogWord_1(14U, kernelContext_6);
    float bias_0 = _S74.x;
    float2 uv_0 = place_0.xy;

#line 391
    float2 uv_1;

#line 391
    float2 corner_2;

#line 391
    float size_2;

#line 391
    float bias_1;
    if(index_2 < count_0)
    {
        uint _S75 = 2U * index_2;

#line 394
        float4 _S76 = fogWord_1(214U + _S75, kernelContext_6);

#line 394
        float4 _S77 = fogWord_1(212U, kernelContext_6);
        float side_0 = _S77.w;
        float _S78 = _S76.x;

#line 396
        float bias_2 = bias_0 * (size_1 / (side_0 * _S78));

#line 396
        float4 _S79 = fogWord_1(215U + _S75, kernelContext_6);

        float2 _S80 = _S79.xy;

#line 398
        uv_1 = uv_0 * float2(_S78)  + _S76.yz;

#line 398
        size_2 = side_0;

#line 398
        corner_2 = _S80;

#line 398
        bias_1 = bias_2;

#line 392
    }
    else
    {

#line 392
        uv_1 = uv_0;

)cy_msl"
    R"cy_msl(#line 392
        size_2 = size_1;

#line 392
        corner_2 = _S72;

#line 392
        bias_1 = bias_0;

#line 392
    }

#line 401
    float _S81 = uv_1.x;

#line 401
    bool _S82;

#line 401
    if(_S81 < 0.0)
    {

#line 401
        _S82 = true;

#line 401
    }
    else
    {

#line 401
        _S82 = _S81 > 1.0;

#line 401
    }

#line 401
    if(_S82)
    {

#line 401
        _S82 = true;

#line 401
    }
    else
    {

#line 401
        _S82 = (uv_1.y) < 0.0;

#line 401
    }

#line 401
    if(_S82)
    {

#line 401
        _S82 = true;

#line 401
    }
    else
    {

#line 401
        _S82 = (uv_1.y) > 1.0;

#line 401
    }

#line 401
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

#line 411
    float _S85 = fogLit_0(reference_1, _S83, _S84, extent_1, kernelContext_6);

#line 411
    float _S86 = fogLit_0(reference_1, _S83, _S84 + int2(int(1), int(0)), extent_1, kernelContext_6);

    float _S87 = a_0.x;

#line 412
    float top_0 = mix(_S85, _S86, _S87);

#line 412
    float _S88 = fogLit_0(reference_1, _S83, _S84 + int2(int(0), int(1)), extent_1, kernelContext_6);

#line 412
    float _S89 = fogLit_0(reference_1, _S83, _S84 + int2(int(1), int(1)), extent_1, kernelContext_6);



    return mix(top_0, mix(_S88, _S89, _S87), a_0.y);
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_7)
{

#line 420
    bool _S90;

#line 420
    float4 _S91 = fogWord_1(7U, kernelContext_7);

    if((_S91.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 426
    float4 _S92 = fogWord_1(10U, kernelContext_7);
    float _S93 = dot(_S92, p_0);

#line 427
    float4 _S94 = fogWord_1(11U, kernelContext_7);

#line 427
    float _S95 = dot(_S94, p_0);

#line 427
    float4 _S96 = fogWord_1(12U, kernelContext_7);

#line 427
    float _S97 = dot(_S96, p_0);

#line 427
    float4 _S98 = fogWord_1(13U, kernelContext_7);
    float _S99 = dot(_S98, p_0);
    if(_S99 <= 0.0)
    {
        return 1.0;
    }
    float3 _S100 = float3(_S93, _S95, _S97) / float3(_S99) ;

#line 433
    float4 _S101 = fogWord_1(212U, kernelContext_7);

    uint _S102 = min(uint(_S101.x), 4U);
    float away_0 = length(relative_0);

#line 436
    uint index_3 = 0U;

    for(;;)
    {

#line 438
        bool _S103 = index_3 < _S102;

#line 438
        _S90 = _S103;

#line 438
        bool _S104;

#line 438
        if(_S103)
        {

#line 438
            float4 _S105 = fogWord_1(214U + 2U * index_3, kernelContext_7);

#line 438
            _S104 = away_0 >= (_S105.w);

#line 438
        }
        else
        {

#line 438
            _S104 = false;

#line 438
        }

#line 438
        if(_S104)
        {
        }
        else
        {

#line 438
            break;
        }

#line 438
        index_3 = index_3 + 1U;

#line 438
    }

#line 438
    float own_0;

#line 443
    if(_S90)
    {

#line 443
        float4 _S106 = fogWord_1(214U + 2U * index_3, kernelContext_7);

        float reach_0 = _S106.w;
        float _S107 = max(reach_0 * _S101.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_0 - (reach_0 - _S107)) / _S107);
        if((index_3 + 1U) == _S102)
        {

#line 448
            own_0 = _S101.z;

#line 448
        }
        else
        {

#line 448
            own_0 = 1.0;

#line 448
        }

#line 448
        own_0 = own_1 * own_0;

#line 443
    }
    else
    {

#line 443
        own_0 = 1.0;

#line 443
    }

#line 443
    uint step_1 = 0U;

#line 443
    float visible_0 = 0.0;

#line 453
    for(;;)
    {

#line 453
        if(step_1 < 2U)
        {
        }
        else
        {

#line 453
            break;
        }

#line 453
        float share_1;

        if(step_1 == 0U)
        {

#line 455
            share_1 = own_0;

#line 455
        }
        else
        {

#line 455
            share_1 = 1.0 - own_0;

#line 455
        }
        if(share_1 > 0.0)
        {

#line 456
            float _S108 = fogMapVisibility_0(index_3 + step_1, _S102, _S100, kernelContext_7);

#line 456
            visible_0 = visible_0 + share_1 * _S108;

#line 456
        }

)cy_msl"
    R"cy_msl(#line 453
        step_1 = step_1 + 1U;

#line 453
    }

#line 461
    return visible_0;
}


#line 176
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_8)
{

#line 176
    float4 _S109 = fogWord_1(224U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_8);


    return _S109.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_9)
{

#line 182
    float4 _S110 = fogWord_1(222U, kernelContext_9);

#line 182
    float4 _S111 = fogWord_1(223U, kernelContext_9);

#line 187
    float3 _S112 = _S111.xyz;

#line 187
    float3 coordinate_0 = clamp((world_2 - _S110.xyz) / float3(max(_S110.w, 9.99999997475242708e-07)) , float3(0.0) , _S112 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S113 = uint3(lowF_0);

#line 189
    uint3 _S114 = uint3(1U) ;
    uint3 high_0 = min(_S113 + _S114, uint3(_S112) - _S114);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S115 = _S113.x;

#line 192
    uint _S116 = _S113.y;

#line 192
    uint _S117 = _S113.z;

#line 192
    float3 _S118 = fogIndirectPoint_0(uint3(_S115, _S116, _S117), _S111, kernelContext_9);
    uint _S119 = high_0.x;

#line 193
    float3 _S120 = fogIndirectPoint_0(uint3(_S119, _S116, _S117), _S111, kernelContext_9);
    uint _S121 = high_0.y;

#line 194
    float3 _S122 = fogIndirectPoint_0(uint3(_S115, _S121, _S117), _S111, kernelContext_9);

#line 194
    float3 _S123 = fogIndirectPoint_0(uint3(_S119, _S121, _S117), _S111, kernelContext_9);

    uint _S124 = high_0.z;

#line 196
    float3 _S125 = fogIndirectPoint_0(uint3(_S115, _S116, _S124), _S111, kernelContext_9);

#line 196
    float3 _S126 = fogIndirectPoint_0(uint3(_S119, _S116, _S124), _S111, kernelContext_9);

#line 196
    float3 _S127 = fogIndirectPoint_0(uint3(_S115, _S121, _S124), _S111, kernelContext_9);

#line 196
    float3 _S128 = fogIndirectPoint_0(uint3(_S119, _S121, _S124), _S111, kernelContext_9);

#line 196
    float3 _S129 = float3(t_3.x) ;



    float3 x00_0 = _S118 + (_S120 - _S118) * _S129;

    float3 x01_0 = _S125 + (_S126 - _S125) * _S129;

#line 202
    float3 _S130 = float3(t_3.y) ;

    float3 y0_1 = x00_0 + (_S122 + (_S123 - _S122) * _S129 - x00_0) * _S130;

    return y0_1 + (x01_0 + (_S127 + (_S128 - _S127) * _S129 - x01_0) * _S130 - y0_1) * float3(t_3.z) ;
}


#line 678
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


#line 719
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_10)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S131 = point_0 + frame_0->worldOffset_0;

#line 722
    FogMediumSample_0 _S132 = fogSampleMedium_0(_S131, column_1->cosToSun_0, kernelContext_10);

#line 722
    float _S133 = fogShadowVisibility_0(point_0, kernelContext_10);

#line 722
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 724
        float3 _S134 = fogIndirectAt_0(_S131, kernelContext_10);

#line 724
        lit_0 = _S134;

#line 724
    }
    else
    {

#line 724
        lit_0 = frame_0->ambient_0;

#line 724
    }
    *unlit_0 = _S132.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S133)  + _S132.scattering_0 * lit_0 + _S132.emission_0;

    return _S132;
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


#line 466 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_1, uint thread* count_1, KernelContext_0 thread* kernelContext_11)
{

#line 466
    float4 _S135 = fogWord_0(130U, kernelContext_11);

#line 466
    float4 _S136 = fogWord_0(131U, kernelContext_11);

#line 466
    float4 _S137 = fogWord_0(132U, kernelContext_11);

#line 466
    float4 _S138 = fogWord_0(133U, kernelContext_11);

#line 472
    thread ClusterGrid_0 grid_2;
    uint3 _S139 = uint3(_S136.xyz);

#line 473
    (&grid_2)->dimensions_0 = _S139;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S135.z);
    (&grid_2)->nearPlane_0 = _S137.x;
    (&grid_2)->farPlane_0 = _S137.y;
    (&grid_2)->sliceScale_0 = _S137.z;
    (&grid_2)->sliceBias_0 = _S137.w;
    *first_1 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S136.xy), _S139.xy - uint2(1U) );

#line 482
    thread ClusterGrid_0 _S140 = grid_2;

#line 482
    uint _S141 = clusterSliceOf_0(&_S140, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S141);

#line 483
    thread ClusterGrid_0 _S142 = grid_2;

#line 483
    uint _S143 = clusterIndexOf_0(&_S142, coord_1);
    uint header_0 = _S143 * uint(_S135.w);
    if(header_0 >= uint(_S138.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_11->cyFogSet_0->clusterHeaders_0[header_0];
    *first_1 = list_0.x;
    uint _S144 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 491
    *count_1 = _S144;

#line 491
    bool _S145;
    if(_S144 > 0U)
    {

#line 492
        _S145 = (*first_1) < uint(_S138.y);

#line 492
    }
    else
    {

#line 492
        _S145 = false;

#line 492
    }

#line 492
    return _S145;
}


#line 547
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 547
    float2 _S146 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S146.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S146.y) / scale_0) / blur_0);
}


#line 534
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_3, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_3);

    float _S147 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S148 = max(length_0, 0.00009999999747379);


    float _S149 = _S147 * _S148;

#line 542
    return atan2(_S149, _S147 * _S147 + (-0.5 * _S148 - along_1) * (0.5 * _S148 - along_1)) / _S149;
}


#line 495
float fogLampLit_0(float reference_2, float2 texel_3, float4 tile_1, KernelContext_0 thread* kernelContext_12)
{

    int3 _S150 = int3(int2(tile_1.xy + clamp(texel_3, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 498
    float _S151;

#line 498
    if(reference_2 >= ((kernelContext_12->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S150)).xy), uint(((_S150)).z)).x))
    {

)cy_msl"
    R"cy_msl(#line 498
        _S151 = 1.0;

#line 498
    }
    else
    {

#line 498
        _S151 = 0.0;

#line 498
    }

#line 498
    return _S151;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_13)
{

#line 502
    float4 _S152 = fogWord_1(130U, kernelContext_13);

    if(slot_0 >= (min(uint(_S152.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 508
    float4 _S153 = fogWord_1(base_1 + 4U, kernelContext_13);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S153.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 510
    float4 _S154 = fogWord_1(base_1, kernelContext_13);
    float _S155 = dot(_S154, p_1);

#line 511
    float4 _S156 = fogWord_1(base_1 + 1U, kernelContext_13);

#line 511
    float _S157 = dot(_S156, p_1);

#line 511
    float4 _S158 = fogWord_1(base_1 + 2U, kernelContext_13);
    float _S159 = dot(_S158, p_1);

#line 512
    float4 _S160 = fogWord_1(base_1 + 3U, kernelContext_13);

#line 512
    float _S161 = dot(_S160, p_1);
    if(_S161 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S155, _S157) / float2(_S161) ;
    float _S162 = uv_2.x;

#line 518
    bool _S163;

#line 518
    if(_S162 < 0.0)
    {

#line 518
        _S163 = true;

#line 518
    }
    else
    {

#line 518
        _S163 = _S162 > 1.0;

#line 518
    }

#line 518
    if(_S163)
    {

#line 518
        _S163 = true;

#line 518
    }
    else
    {

#line 518
        _S163 = (uv_2.y) < 0.0;

#line 518
    }

#line 518
    if(_S163)
    {

#line 518
        _S163 = true;

#line 518
    }
    else
    {

#line 518
        _S163 = (uv_2.y) > 1.0;

#line 518
    }

#line 518
    if(_S163)
    {
        return 1.0;
    }
    float reference_3 = _S159 / _S161;
    float2 t_4 = uv_2 * float2(_S153.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 525
    float _S164 = fogLampLit_0(reference_3, f_1, _S153, kernelContext_13);

#line 525
    float _S165 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S153, kernelContext_13);

    float _S166 = a_1.x;

#line 526
    float top_1 = mix(_S164, _S165, _S166);

#line 526
    float _S167 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S153, kernelContext_13);

#line 526
    float _S168 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S153, kernelContext_13);



    return mix(top_1, mix(_S167, _S168, _S166), a_1.y);
}


#line 561
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_4, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_14)
{

#line 562
    uint _S169 = lamp_1->kind_0;

    bool _S170 = (lamp_1->kind_0) == 2U;

#line 564
    bool cone_0;

#line 564
    if(_S170)
    {

#line 564
        cone_0 = true;

#line 564
    }
    else
    {

#line 564
        cone_0 = _S169 == 3U;

#line 564
    }

#line 564
    bool _S171;
    if(!cone_0)
    {

#line 565
        _S171 = _S169 != 1U;

#line 565
    }
    else
    {

#line 565
        _S171 = false;

#line 565
    }

#line 565
    if(_S171)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_7 = window_0 * window_0;

#line 574
    float shape_8;
    if(cone_0)
    {

#line 575
        float _S172 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));



        if(_S170)
        {

#line 579
            shape_8 = _S172 * _S172;

#line 579
        }
        else
        {

#line 579
            shape_8 = _S172;

#line 579
        }

#line 579
        shape_8 = shape_7 * shape_8;

#line 575
    }
    else
    {

#line 575
        shape_8 = shape_7;

#line 575
    }

#line 581
    if(shape_8 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S173 = lamp_1->intensity_0 * shape_8 * fogMeanInverseSquare_0(towards_1, direction_4, length_1, radius_1) * fogPhase_0(g_2, dot(direction_4, toLamp_1));

#line 586
    float _S174 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_14);


    return lamp_1->color_0 * float3((_S173 * _S174)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_5, float length_2, float radius_2, float across_1, bool thread* close_0, KernelContext_0 thread* kernelContext_15)
{

    thread uint first_2 = 0U;
    thread uint count_2 = 0U;

#line 597
    float _S175 = medium_1->scattered_0;

#line 597
    bool _S176;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 598
        _S176 = true;

#line 598
    }
    else
    {

#line 598
        bool _S177 = fogLampList_0(ndc_2, viewDepth_2, &first_2, &count_2, kernelContext_15);

#line 598
        _S176 = !_S177;

#line 598
    }

)cy_msl"
    R"cy_msl(#line 598
    if(_S176)
    {
        return float3(0.0) ;
    }
    float _S178 = medium_1->scatteredAnisotropy_0 / max(_S175, 9.99999971718068537e-10);

#line 602
    float4 _S179 = fogWord_0(130U, kernelContext_15);
    uint _S180 = uint(_S179.x);

#line 603
    float4 _S181 = fogWord_0(133U, kernelContext_15);
    uint _S182 = uint(_S181.y);
    float3 _S183 = float3(0.0) ;

#line 605
    uint entry_1 = 0U;

#line 605
    float3 arriving_0 = _S183;
    for(;;)
    {

#line 606
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 606
            break;
        }
        if(entry_1 >= count_2)
        {

#line 608
            _S176 = true;

#line 608
        }
        else
        {

#line 608
            _S176 = (first_2 + entry_1) >= _S182;

#line 608
        }

#line 608
        if(_S176)
        {
            break;
        }
        uint index_4 = kernelContext_15->cyFogSet_0->clusterIndices_0[first_2 + entry_1];
        if(index_4 < _S180)
        {
            Light_0 lamp_2 = kernelContext_15->cyFogSet_0->lights_0[index_4];

#line 615
            thread Light_0 _S184 = lamp_2;

#line 615
            float3 _S185 = fogLampAt_0(&_S184, middle_1, direction_5, length_2, radius_2, _S178, across_1, kernelContext_15);

            float3 arriving_1 = arriving_0 + _S185;
            float reach_1 = length_2 + 16.0 * radius_2;

#line 618
            bool _S186;
            if(*close_0)
            {

#line 619
                _S186 = true;

#line 619
            }
            else
            {

#line 619
                if((lamp_2.kind_0) != 1U)
                {

#line 619
                    _S186 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_1;

#line 619
                }
                else
                {

#line 619
                    _S186 = false;

#line 619
                }

#line 619
            }

#line 619
            *close_0 = _S186;

#line 619
            arriving_0 = arriving_1;

#line 613
        }

#line 606
        entry_1 = entry_1 + 1U;

#line 606
    }

#line 623
    return medium_1->scattering_0 * arriving_0;
}


#line 690
struct FogLitSample_0
{
    float extinction_3;
    float3 source_1;
    bool close_1;
};


#line 701
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_2, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_16)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_3 = medium_2->extinction_1;
    (&sample_2)->source_1 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 708
        float3 _S187 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_2, &(&sample_2)->close_1, kernelContext_16);

        (&sample_2)->source_1 = (&sample_2)->source_1 + _S187;

#line 708
    }

#line 715
    return sample_2;
}


#line 730
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, float along_3, float step_3, float across_3, KernelContext_0 thread* kernelContext_17)
{
    thread float3 unlit_2;

#line 732
    FogMediumSample_0 _S188 = fogMediumAt_0(frame_2, column_3, along_3, &unlit_2, kernelContext_17);

#line 732
    thread FogMediumSample_0 _S189 = _S188;

#line 732
    FogLitSample_0 _S190 = fogLitBy_0(frame_2, column_3, along_3, step_3, across_3, &_S189, unlit_2, kernelContext_17);

    return _S190;
}


#line 1195
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1195
    thread KernelContext_0 kernelContext_18;

#line 1195
    (&kernelContext_18)->cyFogSet_0 = cyFogSet_1;

#line 1195
    float4 _S191 = fogWord_0(0U, &kernelContext_18);

#line 1195
    float4 _S192 = fogWord_0(1U, &kernelContext_18);

#line 1195
    float4 _S193 = fogWord_0(2U, &kernelContext_18);

#line 1195
    float4 _S194 = fogWord_0(3U, &kernelContext_18);

#line 1195
    float4 _S195 = fogWord_0(4U, &kernelContext_18);

#line 1202
    uint width_1 = uint(_S194.x);
    uint height_0 = uint(_S194.y);
    uint _S196 = uint(_S194.z);
    uint _S197 = id_0.x;

#line 1205
    bool _S198;

#line 1205
    if(_S197 == 0U)
    {

#line 1205
        _S198 = (id_0.y) == 0U;

#line 1205
    }
    else
    {

#line 1205
        _S198 = false;

#line 1205
    }

#line 1205
    uint slice_4;

#line 1205
    if(_S198)
    {

#line 1205
        slice_4 = 0U;

#line 1210
        for(;;)
        {

#line 1210
            if(slice_4 < 4U)
            {
            }
            else
            {

#line 1210
                break;
            }
            float4 device* _S199 = (&kernelContext_18)->cyFogSet_0->table_0+slice_4;

#line 1212
            float4 _S200 = fogWord_0(slice_4, &kernelContext_18);

#line 1212
            *_S199 = _S200;

#line 1210
            slice_4 = slice_4 + 1U;

#line 1210
        }



        *((&kernelContext_18)->cyFogSet_0->table_0+4U) = float4(_S195.x, _S195.y, 1.0, 0.0);

#line 1205
    }

#line 1222
    if(_S197 >= width_1)
    {

#line 1222
        _S198 = true;

#line 1222
    }
    else
    {

#line 1222
        _S198 = (id_0.y) >= height_0;

#line 1222
    }

#line 1222
    if(_S198)
    {
        return;
    }

#line 1224
    FogColumn_0 _S201 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S191, _S192, _S193, _S194, &kernelContext_18);

#line 1230
    thread FogFrameLight_0 frame_3;

)cy_msl"
    R"cy_msl(#line 1230
    float4 _S202 = fogWord_0(5U, &kernelContext_18);
    (&frame_3)->eye_0 = _S202.xyz;

#line 1231
    float4 _S203 = fogWord_0(6U, &kernelContext_18);
    (&frame_3)->worldOffset_0 = _S203.xyz;

#line 1232
    float4 _S204 = fogWord_0(8U, &kernelContext_18);
    (&frame_3)->sunIlluminance_0 = _S204.xyz;

#line 1233
    float4 _S205 = fogWord_0(9U, &kernelContext_18);
    (&frame_3)->ambient_0 = _S205.xyz;

#line 1234
    float4 _S206 = fogWord_0(9U, &kernelContext_18);
    (&frame_3)->indirect_0 = (_S206.w) > 0.5;

#line 1235
    float4 _S207 = fogWord_0(8U, &kernelContext_18);
    (&frame_3)->lamps_0 = (_S207.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S192.w / float(width_1);
    uint _S208 = max(uint(_S195.z), 1U);

#line 1248
    bool _S209 = (_S195.w) > 0.5;
    float3 _S210 = float3(1.0) ;



    float3 _S211 = float3(0.0) ;

#line 1253
    float previous_0 = 0.0;

#line 1253
    slice_4 = 0U;

#line 1253
    float3 carried_0 = _S210;

#line 1253
    float3 scattered_2 = _S211;
    for(;;)
    {

#line 1254
        if(slice_4 < _S196)
        {
        }
        else
        {

#line 1254
            break;
        }
        float distance_1 = fogSliceDepth_0(_S194, _S195, slice_4) / _S201.forwardCosine_0;

#line 1263
        float _S212 = max(distance_1 - previous_0, 0.0) / float(_S208);

        thread float3 airExtinction_0 = _S211;
        thread float3 airSource_0 = _S211;
        if(_S209)
        {

#line 1267
            fogAirStretch_0(_S201.direction_1, previous_0, distance_1, &airExtinction_0, &airSource_0, &kernelContext_18);

#line 1267
        }

#line 1267
        uint sub_0 = 0U;

#line 1272
        for(;;)
        {

#line 1272
            if(sub_0 < _S208)
            {
            }
            else
            {

#line 1272
                break;
            }

#line 1283
            float along_4 = previous_0 + (float(sub_0) + 0.5) * _S212;

#line 1283
            thread FogFrameLight_0 _S213 = frame_3;

#line 1283
            thread FogColumn_0 _S214 = _S201;

#line 1283
            FogLitSample_0 _S215 = fogLitAt_0(&_S213, &_S214, along_4, _S212, 0.0, &kernelContext_18);

#line 1288
            float3 extinction3_0 = (float3(max(_S215.extinction_3, 0.0))  + airExtinction_0) * float3(_S212) ;
            float3 transmitted_0 = exp(- extinction3_0);
            float3 sigma_0 = max(float3(_S215.extinction_3)  + airExtinction_0, float3(9.99999997475242708e-07) );

#line 1290
            float _S216;

            if((extinction3_0.x) > 9.99999997475242708e-07)
            {

#line 1292
                _S216 = (1.0 - transmitted_0.x) / sigma_0.x;

#line 1292
            }
            else
            {

#line 1292
                _S216 = _S212;

#line 1292
            }

#line 1292
            float _S217;
            if((extinction3_0.y) > 9.99999997475242708e-07)
            {

#line 1293
                _S217 = (1.0 - transmitted_0.y) / sigma_0.y;

#line 1293
            }
            else
            {

#line 1293
                _S217 = _S212;

#line 1293
            }

#line 1293
            float _S218;
            if((extinction3_0.z) > 9.99999997475242708e-07)
            {

#line 1294
                _S218 = (1.0 - transmitted_0.z) / sigma_0.z;

#line 1294
            }
            else
            {

#line 1294
                _S218 = _S212;

#line 1294
            }
            float3 scattered_3 = scattered_2 + (_S215.source_1 + airSource_0) * float3(_S216, _S217, _S218) * carried_0;
            float3 carried_1 = carried_0 * transmitted_0;

#line 1272
            sub_0 = sub_0 + 1U;

#line 1272
            carried_0 = carried_1;

#line 1272
            scattered_2 = scattered_3;

#line 1272
        }

#line 1311
        uint _S219 = 5U + (slice_4 * height_0 * width_1 + id_0.y * width_1 + _S197) * 2U;

#line 1311
        *((&kernelContext_18)->cyFogSet_0->table_0+_S219) = float4(carried_0, 0.0);
        *((&kernelContext_18)->cyFogSet_0->table_0+(_S219 + 1U)) = float4(scattered_2, 0.0);

#line 1254
        uint slice_5 = slice_4 + 1U;

#line 1254
        previous_0 = distance_1;

#line 1254
        slice_4 = slice_5;

#line 1254
    }

#line 1319
    return;
}

)cy_msl";

/// volumetric_fog_history.metal, 50745 bytes.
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


#line 135 "src/rendering/fog/shaders/fog_march.slang"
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


#line 135
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 169
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 169
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 656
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

#line 666
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 671
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 670
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 672
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 738
float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{

#line 738
    float4 _S4 = fogWord_1(174U + index_2, kernelContext_3);

    return _S4;
}


#line 738
float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{

#line 738
    float4 _S5 = fogWord_1(174U + index_3, kernelContext_4);

    return _S5;
}


#line 210
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}


#line 802
float4 fogKeptProbe_0(int3 froxel_0, int height_0, KernelContext_0 thread* kernelContext_5)
{

    int3 _S7 = int3(froxel_0.x, froxel_0.z * height_0 + froxel_0.y, int(0));

#line 805
    float4 stored_0 = ((kernelContext_5->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((_S7)).xy), uint(((_S7)).z)));
    float3 _S8 = stored_0.xyz;

#line 806
    return float4(_S8 * _S8, stored_0.w);
}


#line 794
float4 fogKeptMean_0(int3 froxel_1, int height_1, KernelContext_0 thread* kernelContext_6)
{

    int3 _S9 = int3(froxel_1.x, froxel_1.z * height_1 + froxel_1.y, int(0));

#line 797
    float4 stored_1 = ((kernelContext_6->cyFogSet_0->previousMean_0).read(vec<uint,2>(((_S9)).xy), uint(((_S9)).z)));
    return stored_1 * stored_1;
}


#line 751
struct FogKept_0
{
    float4 mean_0;
    float3 probe_0;
    float count_0;
};


#line 811
FogKept_0 fogKept_0(uint3 froxel_2, float3 relative_0, float4 shape_2, KernelContext_0 thread* kernelContext_7)
{
    int3 _S10 = int3(froxel_2);

#line 813
    int _S11 = int(shape_2.y);

#line 813
    float4 _S12 = fogKeptProbe_0(_S10, _S11, kernelContext_7);
    thread FogKept_0 kept_0;

#line 814
    float4 _S13 = fogKeptMean_0(_S10, _S11, kernelContext_7);
    (&kept_0)->mean_0 = _S13;
    (&kept_0)->probe_0 = _S12.xyz;
    (&kept_0)->count_0 = _S12.w;
    return kept_0;
}


#line 964
bool fogLampChanged_0(float3 relative_1, float across_0, KernelContext_0 thread* kernelContext_8)
{

#line 964
    float4 _S14 = fogHistoryWord_1(4U, kernelContext_8);

    uint _S15 = min(uint(_S14.w), 16U);

#line 966
    uint index_4 = 0U;
    for(;;)
    {

#line 967
        if(index_4 < _S15)
        {
        }
        else
        {

#line 967
            break;
        }
        uint _S16 = index_4 * 2U;

#line 969
        float4 _S17 = fogHistoryWord_1(6U + _S16, kernelContext_8);

#line 969
        float4 _S18 = fogHistoryWord_1(7U + _S16, kernelContext_8);

        float3 away_0 = relative_1 - _S17.xyz;
        float distance_0 = length(away_0);

#line 972
        bool _S19;
        if(distance_0 <= (_S17.w + across_0))
        {

#line 973
            _S19 = (dot(away_0, _S18.xyz)) >= (distance_0 * _S18.w - across_0);

#line 973
        }
        else
        {

#line 973
            _S19 = false;

#line 973
        }

#line 973
        if(_S19)
        {
            return true;
        }

#line 967
        index_4 = index_4 + 1U;

#line 967
    }

#line 978
    return false;
}


#line 226
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S20 = q_0.xyz;

#line 228
    float3 t_0 = cross(_S20, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S20, t_0);
}


float fogInsideDistance_0(float shape_3, float3 size_0, float3 local_0)
{
    float _S21 = local_0.x;

#line 235
    float _S22 = local_0.z;

#line 235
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


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S25 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S25;
    v_1.x = v_1.x + _S25.y * _S25.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S26 = v_1 ^ (v_1 >> (uint3(16U) ));

)cy_msl"
    R"cy_msl(#line 21
    v_1 = _S26;
    v_1.x = v_1.x + _S26.y * _S26.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 254 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S27 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S28 = uint3(int3(cell_1));

#line 259
    uint corner_0 = 0U;

#line 259
    float sum_0 = 0.0;

    for(;;)
    {

#line 261
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 261
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S27, _S27, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S28 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 261
        corner_0 = corner_0 + 1U;

#line 261
        sum_0 = sum_1;

#line 261
    }

#line 268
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

#line 279
    uint octave_0 = 0U;

#line 279
    float mixed_0 = 0.0;


    for(;;)
    {

#line 282
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 282
            break;
        }
        uint _S30 = octave_0 + 1U;

#line 284
        float mixed_1 = mixed_0 + fogValueNoise_0(_S29 * float3(float(_S30)) ) * (float(2U - octave_0) / 3.0);

#line 282
        octave_0 = _S30;

#line 282
        mixed_0 = mixed_1;

#line 282
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 217
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 289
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

#line 322
    (&sample_1)->scattering_0 = _S31;
    (&sample_1)->sunScattering_0 = _S31;
    (&sample_1)->emission_0 = _S31;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 326
    float4 _S32 = fogWord_0(15U, kernelContext_9);

#line 326
    float4 _S33 = fogWord_0(6U, kernelContext_9);

#line 331
    uint _S34 = min(uint(_S33.w), 16U);
    float _S35 = _S32.x;

#line 332
    uint entry_0;

#line 332
    if(_S35 > 0.0)
    {

#line 332
        entry_0 = 0U;

#line 332
    }
    else
    {

#line 332
        entry_0 = 1U;

#line 332
    }

#line 332
    for(;;)
    {

#line 332
        if(entry_0 <= _S34)
        {
        }
        else
        {

#line 332
            break;
        }

#line 338
        thread float4 emission_2 = float4(0.0) ;

#line 338
        float strength_1;

#line 338
        float density_0;

#line 338
        float4 noise_1;

#line 338
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S36 = max(world_1.y - _S32.y, 0.0);

#line 341
            float4 _S37 = fogWord_0(16U, kernelContext_9);

            float _S38 = exp(- _S36 / max(_S32.z, 0.00100000004749745));
            float4 _S39 = float4(_S37.xyz, _S35);
            emission_2.w = _S32.w;
            float _S40 = _S37.w;

#line 346
            float4 _S41 = fogWord_0(17U, kernelContext_9);

#line 346
            strength_1 = _S40;

#line 346
            noise_1 = _S41;

#line 346
            medium_0 = _S39;

#line 346
            density_0 = _S38;

#line 339
        }
        else
        {

#line 351
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 351
            float4 _S42 = fogWord_0(base_0, kernelContext_9);

#line 351
            float4 _S43 = fogWord_0(base_0 + 1U, kernelContext_9);

#line 351
            float4 _S44 = fogWord_0(base_0 + 4U, kernelContext_9);



            float inside_0 = fogInsideDistance_0(_S42.w, _S43.xyz, fogRotate_0(_S44, world_1 - _S42.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 332
                continue;
            }

#line 360
            float _S45 = _S43.w;

#line 360
            if(_S45 <= 0.0)
            {

#line 360
                strength_1 = 1.0;

#line 360
            }
            else
            {

#line 360
                strength_1 = saturate(inside_0 / _S45);

#line 360
            }

#line 360
            float4 _S46 = fogWord_0(base_0 + 2U, kernelContext_9);

#line 360
            float4 _S47 = fogWord_0(base_0 + 3U, kernelContext_9);

            emission_2 = _S47;

)cy_msl"
    R"cy_msl(#line 362
            float4 _S48 = fogWord_0(base_0 + 5U, kernelContext_9);

#line 362
            float4 _S49 = fogWord_0(base_0 + 6U, kernelContext_9);

#line 360
            float _S50 = strength_1;

#line 360
            strength_1 = _S49.x;

#line 360
            noise_1 = _S48;

#line 360
            medium_0 = _S46;

#line 360
            density_0 = _S50;

#line 339
        }

#line 339
        float density_1;

#line 368
        if(strength_1 > 0.0)
        {

#line 368
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 368
        }
        else
        {

#line 368
            density_1 = density_0;

#line 368
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 332
        entry_0 = entry_0 + 1U;

#line 332
    }

#line 375
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_1, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_10)
{
    int _S51 = extent_0 - int(1);
    int3 _S52 = int3(corner_1 + clamp(texel_0, int2(int(0), int(0)), int2(_S51, _S51)), int(0));

#line 381
    float _S53;

#line 381
    if(reference_0 >= ((kernelContext_10->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S52)).xy), uint(((_S52)).z)).x))
    {

#line 381
        _S53 = 1.0;

#line 381
    }
    else
    {

#line 381
        _S53 = 0.0;

#line 381
    }

#line 381
    return _S53;
}



float fogMapVisibility_0(uint index_5, uint count_1, float3 place_0, KernelContext_0 thread* kernelContext_11)
{

#line 386
    float4 _S54 = fogWord_1(213U, kernelContext_11);

    float2 _S55 = _S54.xy;

#line 388
    float4 _S56 = fogWord_1(14U, kernelContext_11);
    float size_1 = _S56.y;

#line 389
    float4 _S57 = fogWord_1(14U, kernelContext_11);
    float bias_0 = _S57.x;
    float2 uv_0 = place_0.xy;

#line 391
    float2 uv_1;

#line 391
    float2 corner_2;

#line 391
    float size_2;

#line 391
    float bias_1;
    if(index_5 < count_1)
    {
        uint _S58 = 2U * index_5;

#line 394
        float4 _S59 = fogWord_1(214U + _S58, kernelContext_11);

#line 394
        float4 _S60 = fogWord_1(212U, kernelContext_11);
        float side_0 = _S60.w;
        float _S61 = _S59.x;

#line 396
        float bias_2 = bias_0 * (size_1 / (side_0 * _S61));

#line 396
        float4 _S62 = fogWord_1(215U + _S58, kernelContext_11);

        float2 _S63 = _S62.xy;

#line 398
        uv_1 = uv_0 * float2(_S61)  + _S59.yz;

#line 398
        size_2 = side_0;

#line 398
        corner_2 = _S63;

#line 398
        bias_1 = bias_2;

#line 392
    }
    else
    {

#line 392
        uv_1 = uv_0;

#line 392
        size_2 = size_1;

#line 392
        corner_2 = _S55;

#line 392
        bias_1 = bias_0;

#line 392
    }

#line 401
    float _S64 = uv_1.x;

#line 401
    bool _S65;

#line 401
    if(_S64 < 0.0)
    {

#line 401
        _S65 = true;

#line 401
    }
    else
    {

#line 401
        _S65 = _S64 > 1.0;

#line 401
    }

#line 401
    if(_S65)
    {

#line 401
        _S65 = true;

#line 401
    }
    else
    {

#line 401
        _S65 = (uv_1.y) < 0.0;

#line 401
    }

#line 401
    if(_S65)
    {

#line 401
        _S65 = true;

#line 401
    }
    else
    {

#line 401
        _S65 = (uv_1.y) > 1.0;

#line 401
    }

#line 401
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

#line 411
    float _S68 = fogLit_0(reference_1, _S66, _S67, extent_1, kernelContext_11);

#line 411
    float _S69 = fogLit_0(reference_1, _S66, _S67 + int2(int(1), int(0)), extent_1, kernelContext_11);

    float _S70 = a_0.x;

#line 412
    float top_0 = mix(_S68, _S69, _S70);

#line 412
    float _S71 = fogLit_0(reference_1, _S66, _S67 + int2(int(0), int(1)), extent_1, kernelContext_11);

#line 412
    float _S72 = fogLit_0(reference_1, _S66, _S67 + int2(int(1), int(1)), extent_1, kernelContext_11);



    return mix(top_0, mix(_S71, _S72, _S70), a_0.y);
}


float fogShadowVisibility_0(float3 relative_2, KernelContext_0 thread* kernelContext_12)
{

#line 420
    bool _S73;

#line 420
    float4 _S74 = fogWord_1(7U, kernelContext_12);

    if((_S74.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_2, 1.0);

#line 426
    float4 _S75 = fogWord_1(10U, kernelContext_12);
    float _S76 = dot(_S75, p_0);

#line 427
    float4 _S77 = fogWord_1(11U, kernelContext_12);

#line 427
    float _S78 = dot(_S77, p_0);

#line 427
    float4 _S79 = fogWord_1(12U, kernelContext_12);

#line 427
    float _S80 = dot(_S79, p_0);

#line 427
    float4 _S81 = fogWord_1(13U, kernelContext_12);
    float _S82 = dot(_S81, p_0);
    if(_S82 <= 0.0)
    {
        return 1.0;
    }
    float3 _S83 = float3(_S76, _S78, _S80) / float3(_S82) ;

)cy_msl"
    R"cy_msl(#line 433
    float4 _S84 = fogWord_1(212U, kernelContext_12);

    uint _S85 = min(uint(_S84.x), 4U);
    float away_1 = length(relative_2);

#line 436
    uint index_6 = 0U;

    for(;;)
    {

#line 438
        bool _S86 = index_6 < _S85;

#line 438
        _S73 = _S86;

#line 438
        bool _S87;

#line 438
        if(_S86)
        {

#line 438
            float4 _S88 = fogWord_1(214U + 2U * index_6, kernelContext_12);

#line 438
            _S87 = away_1 >= (_S88.w);

#line 438
        }
        else
        {

#line 438
            _S87 = false;

#line 438
        }

#line 438
        if(_S87)
        {
        }
        else
        {

#line 438
            break;
        }

#line 438
        index_6 = index_6 + 1U;

#line 438
    }

#line 438
    float own_0;

#line 443
    if(_S73)
    {

#line 443
        float4 _S89 = fogWord_1(214U + 2U * index_6, kernelContext_12);

        float reach_0 = _S89.w;
        float _S90 = max(reach_0 * _S84.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_1 - (reach_0 - _S90)) / _S90);
        if((index_6 + 1U) == _S85)
        {

#line 448
            own_0 = _S84.z;

#line 448
        }
        else
        {

#line 448
            own_0 = 1.0;

#line 448
        }

#line 448
        own_0 = own_1 * own_0;

#line 443
    }
    else
    {

#line 443
        own_0 = 1.0;

#line 443
    }

#line 443
    uint step_1 = 0U;

#line 443
    float visible_0 = 0.0;

#line 453
    for(;;)
    {

#line 453
        if(step_1 < 2U)
        {
        }
        else
        {

#line 453
            break;
        }

#line 453
        float share_1;

        if(step_1 == 0U)
        {

#line 455
            share_1 = own_0;

#line 455
        }
        else
        {

#line 455
            share_1 = 1.0 - own_0;

#line 455
        }
        if(share_1 > 0.0)
        {

#line 456
            float _S91 = fogMapVisibility_0(index_6 + step_1, _S85, _S83, kernelContext_12);

#line 456
            visible_0 = visible_0 + share_1 * _S91;

#line 456
        }

#line 453
        step_1 = step_1 + 1U;

#line 453
    }

#line 461
    return visible_0;
}


#line 176
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_13)
{

#line 176
    float4 _S92 = fogWord_1(224U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_13);


    return _S92.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_14)
{

#line 182
    float4 _S93 = fogWord_1(222U, kernelContext_14);

#line 182
    float4 _S94 = fogWord_1(223U, kernelContext_14);

#line 187
    float3 _S95 = _S94.xyz;

#line 187
    float3 coordinate_0 = clamp((world_2 - _S93.xyz) / float3(max(_S93.w, 9.99999997475242708e-07)) , float3(0.0) , _S95 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S96 = uint3(lowF_0);

#line 189
    uint3 _S97 = uint3(1U) ;
    uint3 high_0 = min(_S96 + _S97, uint3(_S95) - _S97);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S98 = _S96.x;

#line 192
    uint _S99 = _S96.y;

#line 192
    uint _S100 = _S96.z;

#line 192
    float3 _S101 = fogIndirectPoint_0(uint3(_S98, _S99, _S100), _S94, kernelContext_14);
    uint _S102 = high_0.x;

#line 193
    float3 _S103 = fogIndirectPoint_0(uint3(_S102, _S99, _S100), _S94, kernelContext_14);
    uint _S104 = high_0.y;

#line 194
    float3 _S105 = fogIndirectPoint_0(uint3(_S98, _S104, _S100), _S94, kernelContext_14);

#line 194
    float3 _S106 = fogIndirectPoint_0(uint3(_S102, _S104, _S100), _S94, kernelContext_14);

    uint _S107 = high_0.z;

#line 196
    float3 _S108 = fogIndirectPoint_0(uint3(_S98, _S99, _S107), _S94, kernelContext_14);

#line 196
    float3 _S109 = fogIndirectPoint_0(uint3(_S102, _S99, _S107), _S94, kernelContext_14);

#line 196
    float3 _S110 = fogIndirectPoint_0(uint3(_S98, _S104, _S107), _S94, kernelContext_14);

#line 196
    float3 _S111 = fogIndirectPoint_0(uint3(_S102, _S104, _S107), _S94, kernelContext_14);

#line 196
    float3 _S112 = float3(t_3.x) ;



    float3 x00_0 = _S101 + (_S103 - _S101) * _S112;

    float3 x01_0 = _S108 + (_S109 - _S108) * _S112;

#line 202
    float3 _S113 = float3(t_3.y) ;

    float3 y0_0 = x00_0 + (_S105 + (_S106 - _S105) * _S112 - x00_0) * _S113;

    return y0_0 + (x01_0 + (_S110 + (_S111 - _S110) * _S112 - x01_0) * _S113 - y0_0) * float3(t_3.z) ;
}


#line 678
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


#line 719
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_15)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S114 = point_0 + frame_0->worldOffset_0;

#line 722
    FogMediumSample_0 _S115 = fogSampleMedium_0(_S114, column_1->cosToSun_0, kernelContext_15);

#line 722
    float _S116 = fogShadowVisibility_0(point_0, kernelContext_15);

#line 722
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 724
        float3 _S117 = fogIndirectAt_0(_S114, kernelContext_15);

#line 724
        lit_0 = _S117;

#line 724
    }
    else
    {

#line 724
        lit_0 = frame_0->ambient_0;

#line 724
    }
    *unlit_0 = _S115.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S116)  + _S115.scattering_0 * lit_0 + _S115.emission_0;

)cy_msl"
    R"cy_msl(    return _S115;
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


#line 466 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_2, KernelContext_0 thread* kernelContext_16)
{

#line 466
    float4 _S118 = fogWord_0(130U, kernelContext_16);

#line 466
    float4 _S119 = fogWord_0(131U, kernelContext_16);

#line 466
    float4 _S120 = fogWord_0(132U, kernelContext_16);

#line 466
    float4 _S121 = fogWord_0(133U, kernelContext_16);

#line 472
    thread ClusterGrid_0 grid_2;
    uint3 _S122 = uint3(_S119.xyz);

#line 473
    (&grid_2)->dimensions_0 = _S122;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S118.z);
    (&grid_2)->nearPlane_0 = _S120.x;
    (&grid_2)->farPlane_0 = _S120.y;
    (&grid_2)->sliceScale_0 = _S120.z;
    (&grid_2)->sliceBias_0 = _S120.w;
    *first_0 = 0U;
    *count_2 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S119.xy), _S122.xy - uint2(1U) );

#line 482
    thread ClusterGrid_0 _S123 = grid_2;

#line 482
    uint _S124 = clusterSliceOf_0(&_S123, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S124);

#line 483
    thread ClusterGrid_0 _S125 = grid_2;

#line 483
    uint _S126 = clusterIndexOf_0(&_S125, coord_1);
    uint header_0 = _S126 * uint(_S118.w);
    if(header_0 >= uint(_S121.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_16->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S127 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 491
    *count_2 = _S127;

#line 491
    bool _S128;
    if(_S127 > 0U)
    {

#line 492
        _S128 = (*first_0) < uint(_S121.y);

#line 492
    }
    else
    {

#line 492
        _S128 = false;

#line 492
    }

#line 492
    return _S128;
}


#line 547
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 547
    float2 _S129 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S129.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S129.y) / scale_0) / blur_0);
}


#line 534
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);

    float _S130 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S131 = max(length_0, 0.00009999999747379);


    float _S132 = _S130 * _S131;

#line 542
    return atan2(_S132, _S130 * _S130 + (-0.5 * _S131 - along_1) * (0.5 * _S131 - along_1)) / _S132;
}


#line 495
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_17)
{

    int3 _S133 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 498
    float _S134;

#line 498
    if(reference_2 >= ((kernelContext_17->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S133)).xy), uint(((_S133)).z)).x))
    {

#line 498
        _S134 = 1.0;

#line 498
    }
    else
    {

#line 498
        _S134 = 0.0;

#line 498
    }

#line 498
    return _S134;
}


float fogLampVisibility_0(uint slot_0, float3 relative_3, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_18)
{

#line 502
    float4 _S135 = fogWord_1(130U, kernelContext_18);

    if(slot_0 >= (min(uint(_S135.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 508
    float4 _S136 = fogWord_1(base_1 + 4U, kernelContext_18);

    float4 p_1 = float4(relative_3 + toLamp_0 * float3((_S136.w / max(distance_1, 0.00009999999747379))) , 1.0);

#line 510
    float4 _S137 = fogWord_1(base_1, kernelContext_18);
    float _S138 = dot(_S137, p_1);

#line 511
    float4 _S139 = fogWord_1(base_1 + 1U, kernelContext_18);

#line 511
    float _S140 = dot(_S139, p_1);

#line 511
    float4 _S141 = fogWord_1(base_1 + 2U, kernelContext_18);
    float _S142 = dot(_S141, p_1);

#line 512
    float4 _S143 = fogWord_1(base_1 + 3U, kernelContext_18);

#line 512
    float _S144 = dot(_S143, p_1);
    if(_S144 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S138, _S140) / float2(_S144) ;
    float _S145 = uv_2.x;

#line 518
    bool _S146;

#line 518
    if(_S145 < 0.0)
    {

#line 518
        _S146 = true;

#line 518
    }
    else
    {

#line 518
        _S146 = _S145 > 1.0;

#line 518
    }

#line 518
    if(_S146)
    {

#line 518
        _S146 = true;

#line 518
    }
    else
    {

#line 518
        _S146 = (uv_2.y) < 0.0;

#line 518
    }

#line 518
    if(_S146)
    {

#line 518
        _S146 = true;

#line 518
    }
    else
    {

#line 518
        _S146 = (uv_2.y) > 1.0;

#line 518
    }

#line 518
    if(_S146)
    {
        return 1.0;
    }
    float reference_3 = _S142 / _S144;
    float2 t_4 = uv_2 * float2(_S136.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 525
    float _S147 = fogLampLit_0(reference_3, f_1, _S136, kernelContext_18);

#line 525
    float _S148 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S136, kernelContext_18);

    float _S149 = a_1.x;

#line 526
    float top_1 = mix(_S147, _S148, _S149);

#line 526
    float _S150 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S136, kernelContext_18);

#line 526
    float _S151 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S136, kernelContext_18);

)cy_msl"
    R"cy_msl(

    return mix(top_1, mix(_S150, _S151, _S149), a_1.y);
}


#line 561
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_19)
{

#line 562
    uint _S152 = lamp_1->kind_0;

    bool _S153 = (lamp_1->kind_0) == 2U;

#line 564
    bool cone_0;

#line 564
    if(_S153)
    {

#line 564
        cone_0 = true;

#line 564
    }
    else
    {

#line 564
        cone_0 = _S152 == 3U;

#line 564
    }

#line 564
    bool _S154;
    if(!cone_0)
    {

#line 565
        _S154 = _S152 != 1U;

#line 565
    }
    else
    {

#line 565
        _S154 = false;

#line 565
    }

#line 565
    if(_S154)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_4 = window_0 * window_0;

#line 574
    float shape_5;
    if(cone_0)
    {

#line 575
        float _S155 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));



        if(_S153)
        {

#line 579
            shape_5 = _S155 * _S155;

#line 579
        }
        else
        {

#line 579
            shape_5 = _S155;

#line 579
        }

#line 579
        shape_5 = shape_4 * shape_5;

#line 575
    }
    else
    {

#line 575
        shape_5 = shape_4;

#line 575
    }

#line 581
    if(shape_5 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S156 = lamp_1->intensity_0 * shape_5 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 586
    float _S157 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_19);


    return lamp_1->color_0 * float3((_S156 * _S157)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, bool thread* close_0, KernelContext_0 thread* kernelContext_20)
{

    thread uint first_1 = 0U;
    thread uint count_3 = 0U;

#line 597
    float _S158 = medium_1->scattered_0;

#line 597
    bool _S159;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 598
        _S159 = true;

#line 598
    }
    else
    {

#line 598
        bool _S160 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_3, kernelContext_20);

#line 598
        _S159 = !_S160;

#line 598
    }

#line 598
    if(_S159)
    {
        return float3(0.0) ;
    }
    float _S161 = medium_1->scatteredAnisotropy_0 / max(_S158, 9.99999971718068537e-10);

#line 602
    float4 _S162 = fogWord_0(130U, kernelContext_20);
    uint _S163 = uint(_S162.x);

#line 603
    float4 _S164 = fogWord_0(133U, kernelContext_20);
    uint _S165 = uint(_S164.y);
    float3 _S166 = float3(0.0) ;

#line 605
    uint entry_1 = 0U;

#line 605
    float3 arriving_0 = _S166;
    for(;;)
    {

#line 606
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 606
            break;
        }
        if(entry_1 >= count_3)
        {

#line 608
            _S159 = true;

#line 608
        }
        else
        {

#line 608
            _S159 = (first_1 + entry_1) >= _S165;

#line 608
        }

#line 608
        if(_S159)
        {
            break;
        }
        uint index_7 = kernelContext_20->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_7 < _S163)
        {
            Light_0 lamp_2 = kernelContext_20->cyFogSet_0->lights_0[index_7];

#line 615
            thread Light_0 _S167 = lamp_2;

#line 615
            float3 _S168 = fogLampAt_0(&_S167, middle_1, direction_4, length_2, radius_2, _S161, across_2, kernelContext_20);

            float3 arriving_1 = arriving_0 + _S168;
            float reach_1 = length_2 + 16.0 * radius_2;

#line 618
            bool _S169;
            if(*close_0)
            {

#line 619
                _S169 = true;

#line 619
            }
            else
            {

#line 619
                if((lamp_2.kind_0) != 1U)
                {

#line 619
                    _S169 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_1;

#line 619
                }
                else
                {

#line 619
                    _S169 = false;

#line 619
                }

#line 619
            }

#line 619
            *close_0 = _S169;

#line 619
            arriving_0 = arriving_1;

#line 613
        }

#line 606
        entry_1 = entry_1 + 1U;

#line 606
    }

#line 623
    return medium_1->scattering_0 * arriving_0;
}


#line 690
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};


#line 701
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_3, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_21)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 708
        float3 _S170 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_3, &(&sample_2)->close_1, kernelContext_21);

)cy_msl"
    R"cy_msl(        (&sample_2)->source_0 = (&sample_2)->source_0 + _S170;

#line 708
    }

#line 715
    return sample_2;
}


#line 744
float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{

    float _S171 = 0.5 * sample_3->source_0.y;

#line 747
    return float3(sample_3->source_0.x + _S171, sample_3->source_0.z + _S171, sample_3->extinction_2);
}


#line 942
float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);

#line 948
    bool _S172;
    if(ratio_0 >= 0.25)
    {

#line 949
        _S172 = ratio_0 <= 4.0;

#line 949
    }
    else
    {

#line 949
        _S172 = false;

#line 949
    }

#line 949
    float _S173;

#line 949
    if(_S172)
    {

#line 949
        _S173 = ratio_0;

#line 949
    }
    else
    {

#line 949
        _S173 = 0.0;

#line 949
    }

#line 949
    return _S173;
}


#line 906
float fogHistoryChange_0(float2 now_1, float2 before_1)
{
    float2 change_0 = abs(now_1 - before_1) / max(max(now_1, before_1), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}


#line 953
float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {

#line 955
        float _S174;

        if(still_0)
        {

#line 957
            _S174 = 256.0;

#line 957
        }
        else
        {

#line 957
            _S174 = 10.0;

#line 957
        }

#line 957
        return _S174;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 10.0);
}


#line 1006
FogLitSample_0 fogResolve_0(uint3 froxel_3, const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_6, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_22)
{
    float at_1;

#line 1008
    float over_0;


    float _S175 = max(farDepth_0 - nearDepth_0, 0.0);

#line 1011
    float length_3 = _S175 / column_3->forwardCosine_0;
    float start_0 = nearDepth_0 / column_3->forwardCosine_0;
    float _S176 = 0.5 * length_3;

#line 1013
    float middle_2 = start_0 + _S176;
    float width_0 = middle_2 * frame_2->froxelHalfWidth_0;

#line 1014
    float3 _S177 = frame_2->eye_0;

#line 1014
    float3 _S178 = column_3->direction_1;

#line 1014
    FogKept_0 _S179 = fogKept_0(froxel_3, frame_2->eye_0 + column_3->direction_1 * float3((middleDepth_0 / column_3->forwardCosine_0)) , shape_6, kernelContext_22);

    thread FogKept_0 kept_1 = _S179;

#line 1016
    bool _S180 = fogLampChanged_0(_S177 + _S178 * float3(middle_2) , width_0 + _S176, kernelContext_22);

#line 1016
    bool some_0;

#line 1021
    if(((&kept_1)->count_0) > 0.0)
    {

#line 1021
        some_0 = !_S180;

#line 1021
    }
    else
    {

#line 1021
        some_0 = false;

#line 1021
    }

#line 1021
    float4 _S181 = fogHistoryWord_0(4U, kernelContext_22);
    float3 _S182 = _S181.xyz;

#line 1029
    float4 _S183 = float4(0.0) ;

#line 1029
    uint samples_0;


    if(some_0)
    {

#line 1032
        samples_0 = 1U;

#line 1032
    }
    else
    {

#line 1032
        samples_0 = steps_0;

#line 1032
    }

#line 1046
    float3 _S184 = float3(0.0) ;

#line 1046
    thread float3 unlit_2 = _S184;

#line 1046
    FogMediumSample_0 medium_3;

#line 1046
    FogLitSample_0 probe_1;

#line 1046
    uint last_0 = samples_0;

#line 1046
    bool close_2 = false;

#line 1046
    uint index_8 = 0U;

#line 1046
    float4 mean_1 = _S183;

    for(;;)
    {

#line 1048
        if(index_8 <= last_0)
        {
        }
        else
        {

#line 1048
            break;
        }

#line 1055
        float _S185 = max(width_0, _S176);

#line 1055
        float across_4;

#line 1055
        FogColumn_0 along_3;
        if(index_8 > 0U)
        {
            float order_0 = float(index_8 - 1U);

            float _S186 = float(samples_0);

#line 1060
            float over_1 = length_3 / _S186;
            float _S187 = start_0 + (order_0 + 0.5) * over_1;
            if(close_2)
            {


                float3 place_1 = fract(_S182 + float3(order_0)  * float3(0.81917250156402588, 0.67104357481002808, 0.54970049858093262));
                float2 _S188 = float2(froxel_3.xy) + place_1.xy;

#line 1067
                float4 _S189 = fogWord_0(0U, kernelContext_22);

#line 1067
                float4 _S190 = fogWord_0(1U, kernelContext_22);

#line 1067
                float4 _S191 = fogWord_0(2U, kernelContext_22);

#line 1067
                FogColumn_0 _S192 = fogColumn_0(_S188, _S189, _S190, _S191, shape_6, kernelContext_22);

                float whole_0 = _S175 / _S192.forwardCosine_0;
                float _S193 = nearDepth_0 / _S192.forwardCosine_0 + place_1.z * whole_0;
                float _S194 = whole_0 / _S186;

#line 1071
                along_3 = _S192;

#line 1071
                at_1 = _S193;

#line 1071
                over_0 = _S194;

#line 1062
            }
            else
            {

#line 1073
                if(some_0)
                {

                    float whole_1 = _S175 / moved_1->forwardCosine_0;
                    float _S195 = nearDepth_0 / moved_1->forwardCosine_0 + (order_0 + _S182.z) * whole_1 / _S186;

                    float _S196 = whole_1 / float(steps_0);

#line 1079
                    along_3 = *moved_1;

)cy_msl"
    R"cy_msl(#line 1079
                    at_1 = _S195;

#line 1079
                    over_0 = _S196;

#line 1073
                }
                else
                {

#line 1073
                    along_3 = *column_3;

#line 1073
                    at_1 = _S187;

#line 1073
                    over_0 = over_1;

#line 1073
                }

#line 1062
            }

#line 1062
            across_4 = width_0;

#line 1056
        }
        else
        {

#line 1056
            along_3 = *column_3;

#line 1056
            at_1 = middle_2;

#line 1056
            over_0 = length_3;

#line 1056
            across_4 = _S185;

#line 1056
        }

#line 1056
        bool _S197;

#line 1093
        if(!close_2)
        {

#line 1093
            _S197 = true;

#line 1093
        }
        else
        {

#line 1093
            _S197 = index_8 > samples_0;

#line 1093
        }

#line 1093
        if(_S197)
        {

#line 1093
            thread FogColumn_0 _S198 = along_3;

#line 1093
            FogMediumSample_0 _S199 = fogMediumAt_0(frame_2, &_S198, at_1, &unlit_2, kernelContext_22);

#line 1093
            medium_3 = _S199;

#line 1093
        }

#line 1093
        thread FogColumn_0 _S200 = along_3;

#line 1093
        thread FogMediumSample_0 _S201 = medium_3;

#line 1093
        FogLitSample_0 _S202 = fogLitBy_0(frame_2, &_S200, at_1, over_0, across_4, &_S201, unlit_2, kernelContext_22);

#line 1098
        if(index_8 == 0U)
        {

#line 1098
            uint samples_1;



            if(_S202.close_1)
            {

#line 1102
                samples_1 = 18U;

#line 1102
            }
            else
            {

#line 1102
                samples_1 = samples_0;

#line 1102
            }

#line 1102
            last_0 = samples_1;

#line 1102
            samples_0 = samples_1;

#line 1102
            close_2 = _S202.close_1;

#line 1102
            probe_1 = _S202;

#line 1098
        }
        else
        {

#line 1098
            mean_1 = mean_1 + float4(_S202.source_0, _S202.extinction_2) / float4(float(samples_0)) ;

#line 1098
        }

#line 1048
        index_8 = index_8 + 1U;

#line 1048
    }

#line 1048
    thread FogLitSample_0 _S203 = probe_1;

#line 1048
    float3 _S204 = fogProbeOf_0(&_S203);

#line 1134
    if(_S180)
    {

#line 1134
        at_1 = 1.0;

#line 1134
    }
    else
    {

#line 1134
        at_1 = 0.0;

#line 1134
    }

#line 1134
    float3 probed_0;
    if(some_0)
    {

        float3 before_2 = (&kept_1)->probe_0;

#line 1151
        float _S205 = fogHistoryThicker_0(_S204.z, (&kept_1)->probe_0.z);
        (&kept_1)->mean_0 = (&kept_1)->mean_0 * float4(_S205) ;


        if(_S205 <= 0.0)
        {

#line 1155
            at_1 = 1.0;

#line 1155
        }
        else
        {

#line 1155
            at_1 = fogHistoryChange_0(_S204.xy, before_2.xy * float2(_S205) );

#line 1155
        }

#line 1165
        float _S206 = max(at_1, *nearer_0);

        float gone_0 = saturate((_S206 - 0.02999999932944775) / 0.11999999731779099);


        float _S207 = fogHistoryFrames_0(_S206, true);

#line 1170
        float4 _S208 = fogHistoryWord_0(5U, kernelContext_22);

        float _S209 = min((&kept_1)->count_0, min(_S207, _S208.z) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S210 = mix(mix((&kept_1)->mean_0, mean_1, float4((1.0 / _S209)) ), float4(probe_1.source_0, probe_1.extinction_2), float4(gone_0) );

        if(_S205 == 1.0)
        {

#line 1175
            some_0 = _S206 <= 0.00150000001303852;

#line 1175
        }
        else
        {

#line 1175
            some_0 = false;

#line 1175
        }

#line 1175
        if(some_0)
        {

#line 1175
            probed_0 = (&kept_1)->probe_0;

#line 1175
        }
        else
        {

#line 1175
            probed_0 = _S204;

#line 1175
        }

#line 1175
        over_0 = _S209;

#line 1175
        mean_1 = _S210;

#line 1135
    }
    else
    {

#line 1135
        probed_0 = _S204;

#line 1135
        over_0 = 1.0;

#line 1135
    }

#line 1181
    *nearer_0 = at_1;
    uint2 texel_2 = uint2(froxel_3.x, froxel_3.z * uint(shape_6.y) + froxel_3.y);
    kernelContext_22->cyFogSet_0->nextMean_0.write(sqrt(max(mean_1, _S183)),texel_2);
    kernelContext_22->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(probed_0, _S184)), over_0),texel_2);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_1.xyz;
    (&resolved_0)->extinction_2 = mean_1.w;
    (&resolved_0)->close_1 = close_2;
    return resolved_0;
}




[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1195
    thread KernelContext_0 kernelContext_23;

#line 1195
    (&kernelContext_23)->cyFogSet_0 = cyFogSet_1;

#line 1195
    float4 _S211 = fogWord_0(0U, &kernelContext_23);

#line 1195
    float4 _S212 = fogWord_0(1U, &kernelContext_23);

)cy_msl"
    R"cy_msl(#line 1195
    float4 _S213 = fogWord_0(2U, &kernelContext_23);

#line 1195
    float4 _S214 = fogWord_0(3U, &kernelContext_23);

#line 1195
    float4 _S215 = fogWord_0(4U, &kernelContext_23);

#line 1202
    uint width_1 = uint(_S214.x);
    uint height_2 = uint(_S214.y);
    float _S216 = _S214.z;

#line 1204
    uint _S217 = uint(_S216);
    uint _S218 = id_0.x;

#line 1205
    bool _S219;

#line 1205
    if(_S218 == 0U)
    {

#line 1205
        _S219 = (id_0.y) == 0U;

#line 1205
    }
    else
    {

#line 1205
        _S219 = false;

#line 1205
    }

#line 1205
    uint slice_1;

#line 1205
    if(_S219)
    {

#line 1205
        slice_1 = 0U;

#line 1216
        for(;;)
        {

#line 1216
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 1216
                break;
            }
            uint2 _S220 = uint2(slice_1, 0U);

#line 1218
            float4 _S221 = fogWord_0(slice_1, &kernelContext_23);

#line 1218
            (&kernelContext_23)->cyFogSet_0->output_0.write(_S221,_S220);

#line 1216
            slice_1 = slice_1 + 1U;

#line 1216
        }

#line 1205
    }

#line 1222
    if(_S218 >= width_1)
    {

#line 1222
        _S219 = true;

#line 1222
    }
    else
    {

#line 1222
        _S219 = (id_0.y) >= height_2;

#line 1222
    }

#line 1222
    if(_S219)
    {
        return;
    }

    uint2 _S222 = id_0.xy;

#line 1227
    float2 _S223 = float2(_S222);

#line 1227
    FogColumn_0 _S224 = fogColumn_0(_S223 + float2(0.5) , _S211, _S212, _S213, _S214, &kernelContext_23);


    thread FogFrameLight_0 frame_3;

#line 1230
    float4 _S225 = fogWord_0(5U, &kernelContext_23);
    (&frame_3)->eye_0 = _S225.xyz;

#line 1231
    float4 _S226 = fogWord_0(6U, &kernelContext_23);
    (&frame_3)->worldOffset_0 = _S226.xyz;

#line 1232
    float4 _S227 = fogWord_0(8U, &kernelContext_23);
    (&frame_3)->sunIlluminance_0 = _S227.xyz;

#line 1233
    float4 _S228 = fogWord_0(9U, &kernelContext_23);
    (&frame_3)->ambient_0 = _S228.xyz;

#line 1234
    float4 _S229 = fogWord_0(9U, &kernelContext_23);
    (&frame_3)->indirect_0 = (_S229.w) > 0.5;

#line 1235
    float4 _S230 = fogWord_0(8U, &kernelContext_23);
    (&frame_3)->lamps_0 = (_S230.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S212.w / float(width_1);
    uint _S231 = max(uint(_S215.z), 1U);

#line 1238
    float4 _S232 = fogHistoryWord_0(4U, &kernelContext_23);

#line 1238
    FogColumn_0 _S233 = fogColumn_0(_S223 + _S232.xy, _S211, _S212, _S213, _S214, &kernelContext_23);



    thread float nearer_1 = 0.0;

#line 1253
    float3 _S234 = float3(0.0) ;

#line 1253
    float previous_0 = 0.0;

#line 1253
    float nearDepth_1 = 0.0;

#line 1253
    slice_1 = 0U;

#line 1253
    float carried_0 = 1.0;

#line 1253
    float3 scattered_2 = _S234;
    for(;;)
    {

#line 1254
        if(slice_1 < _S217)
        {
        }
        else
        {

#line 1254
            break;
        }
        float _S235 = fogSliceDepth_0(_S214, _S215, slice_1);

#line 1256
        float distance_2 = _S235 / _S224.forwardCosine_0;

#line 1263
        float _S236 = max(distance_2 - previous_0, 0.0);

#line 1263
        uint sub_0 = 0U;

#line 1272
        for(;;)
        {

#line 1272
            if(sub_0 < 1U)
            {
            }
            else
            {

#line 1272
                break;
            }



            float middleDepth_1 = mix(_S215.x, _S215.y, pow((float(slice_1) + 0.5) / _S216, max(_S214.w, 1.0)));

            uint3 _S237 = uint3(_S222, slice_1);

#line 1279
            thread FogFrameLight_0 _S238 = frame_3;

#line 1279
            thread FogColumn_0 _S239 = _S224;

#line 1279
            thread FogColumn_0 _S240 = _S233;

#line 1279
            FogLitSample_0 _S241 = fogResolve_0(_S237, &_S238, &_S239, &_S240, nearDepth_1, _S235, middleDepth_1, _S214, _S231, &nearer_1, &kernelContext_23);

#line 1299
            float extinction_3 = max(_S241.extinction_2, 0.0) * _S236;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1300
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1302
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S241.extinction_2, 9.99999997475242708e-07);

#line 1302
            }
            else
            {

#line 1302
                integrated_0 = _S236;

#line 1302
            }

            float3 scattered_3 = scattered_2 + _S241.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 1272
            uint sub_1 = sub_0 + 1U;

#line 1272
            nearDepth_1 = _S235;

#line 1272
            sub_0 = sub_1;

#line 1272
            carried_0 = carried_1;

#line 1272
            scattered_2 = scattered_3;

#line 1272
        }

#line 1314
        uint row_0 = 1U + slice_1 * height_2 + id_0.y;
        (&kernelContext_23)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S218, row_0));
        (&kernelContext_23)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S218, row_0));

#line 1254
        uint slice_2 = slice_1 + 1U;

#line 1254
        previous_0 = distance_2;

#line 1254
        slice_1 = slice_2;

#line 1254
    }

#line 1319
    return;
}

)cy_msl";

/// volumetric_fog_moving.metal, 66313 bytes.
inline constexpr char kVolumetricFogMovingMsl[] =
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


#line 135 "src/rendering/fog/shaders/fog_march.slang"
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


#line 135
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 169
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 169
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 656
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

#line 666
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 671
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 670
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 672
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 738
float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{

#line 738
    float4 _S4 = fogWord_1(174U + index_2, kernelContext_3);

    return _S4;
}


#line 738
float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{

#line 738
    float4 _S5 = fogWord_1(174U + index_3, kernelContext_4);

    return _S5;
}


#line 210
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}


#line 770
bool fogHistoryCoordinate_0(float3 relative_0, float4 shape_2, float3 thread* coordinate_0, KernelContext_0 thread* kernelContext_5)
{

#line 770
    float4 _S7 = fogHistoryWord_1(0U, kernelContext_5);

#line 770
    float4 _S8 = fogHistoryWord_1(1U, kernelContext_5);

#line 770
    float4 _S9 = fogHistoryWord_1(2U, kernelContext_5);

#line 770
    float4 _S10 = fogHistoryWord_1(5U, kernelContext_5);

#line 770
    float4 _S11 = fogHistoryWord_1(3U, kernelContext_5);

#line 776
    float3 offset_0 = relative_0 + _S11.xyz;
    float depth_0 = dot(offset_0, _S7.xyz);
    float3 _S12 = float3(0.0) ;

#line 778
    *coordinate_0 = _S12;
    float _S13 = _S10.x;

#line 779
    bool _S14;

#line 779
    if(depth_0 <= _S13)
    {

#line 779
        _S14 = true;

#line 779
    }
    else
    {

#line 779
        _S14 = depth_0 >= (_S10.y);

#line 779
    }

#line 779
    if(_S14)
    {
        return false;
    }
    float _S15 = dot(offset_0, _S8.xyz) / (depth_0 * _S8.w) * 0.5 + 0.5;
    float _S16 = dot(offset_0, _S9.xyz) / (depth_0 * _S9.w) * 0.5 + 0.5;

#line 783
    float2 uv_0 = float2(_S15, _S16);

    if(_S15 < 0.0)
    {

#line 785
        _S14 = true;

#line 785
    }
    else
    {

#line 785
        _S14 = _S15 > 1.0;

#line 785
    }

#line 785
    if(_S14)
    {

#line 785
        _S14 = true;

#line 785
    }
    else
    {

#line 785
        _S14 = _S16 < 0.0;

#line 785
    }

#line 785
    if(_S14)
    {

#line 785
        _S14 = true;

#line 785
    }
    else
    {

#line 785
        _S14 = _S16 > 1.0;

#line 785
    }

#line 785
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

#line 797
    float4 stored_0 = ((kernelContext_6->cyFogSet_0->previousMean_0).read(vec<uint,2>(((_S17)).xy), uint(((_S17)).z)));
    return stored_0 * stored_0;
}


float4 fogKeptProbe_0(int3 froxel_1, int height_1, KernelContext_0 thread* kernelContext_7)
{

    int3 _S18 = int3(froxel_1.x, froxel_1.z * height_1 + froxel_1.y, int(0));

#line 805
    float4 stored_1 = ((kernelContext_7->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((_S18)).xy), uint(((_S18)).z)));
    float3 _S19 = stored_1.xyz;

#line 806
    return float4(_S19 * _S19, stored_1.w);
}


#line 825
float4 fogKeptBent_0(const array<float4, int(8)> thread* near_0, int3 low_0, float3 t_0, int3 size_0, KernelContext_0 thread* kernelContext_8)
{
    float3 _S20 = float3(1.0)  - t_0;

#line 827
    float3 _S21 = float3(0.5)  * t_0 * _S20;
    float4 _S22 = float4(0.0) ;

#line 828
    uint corner_0 = 0U;

#line 828
    float4 bent_0 = _S22;
    for(;;)
    {

#line 829
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 829
            break;
        }
        int3 side_0 = int3(int(corner_0 & 1U), int((corner_0 >> 1U) & 1U), int(corner_0 >> 2U));
        float3 _S23 = mix(_S20, t_0, float3(side_0));

)cy_msl"
    R"cy_msl(#line 832
        uint axis_0 = 0U;
        for(;;)
        {

#line 833
            if(axis_0 < 3U)
            {
            }
            else
            {

#line 833
                break;
            }
            thread int3 place_0 = low_0 + side_0;

#line 835
            int _S24;
            if((side_0[axis_0]) == int(1))
            {

#line 836
                _S24 = int(1);

#line 836
            }
            else
            {

#line 836
                _S24 = int(-1);

#line 836
            }

#line 836
            place_0[axis_0] = place_0[axis_0] + _S24;

#line 836
            float4 _S25 = fogKeptMean_0(clamp(place_0, int3(int(0)) , size_0 - int3(int(1)) ), size_0.y, kernelContext_8);

            float4 bent_1 = bent_0 + (_S25 - float4(2.0)  * (*near_0)[corner_0] + (*near_0)[corner_0 ^ (1U << axis_0)]) * float4((_S23.x * _S23.y * _S23.z * _S21[axis_0])) ;

#line 833
            axis_0 = axis_0 + 1U;

#line 833
            bent_0 = bent_1;

#line 833
        }

#line 829
        corner_0 = corner_0 + 1U;

#line 829
    }

#line 842
    return bent_0;
}


#line 751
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


#line 845
FogKept_0 fogKept_0(uint3 froxel_2, float3 relative_1, float4 shape_3, KernelContext_0 thread* kernelContext_9)
{
    thread FogKept_0 kept_0;
    float4 _S26 = float4(0.0) ;

#line 848
    (&kept_0)->mean_0 = _S26;
    float3 _S27 = float3(0.0) ;

#line 849
    (&kept_0)->probe_0 = _S27;
    (&kept_0)->count_0 = 0.0;
    (&kept_0)->nearest_0 = _S27;
    (&kept_0)->place_1 = int3(froxel_2);
    (&kept_0)->brightest_0 = float2(0.0) ;
    (&kept_0)->even_0 = false;
    thread float3 coordinate_1;

#line 855
    float4 _S28 = fogHistoryWord_0(0U, kernelContext_9);

#line 855
    bool _S29;
    if((_S28.w) < 0.5)
    {

#line 856
        _S29 = true;

#line 856
    }
    else
    {

#line 856
        bool _S30 = fogHistoryCoordinate_0(relative_1, shape_3, &coordinate_1, kernelContext_9);

#line 856
        _S29 = !_S30;

#line 856
    }

#line 856
    if(_S29)
    {
        return kept_0;
    }
    int3 _S31 = int3(shape_3.xyz);
    int3 _S32 = int3(coordinate_1);
    float3 t_1 = coordinate_1 - float3(_S32);
    thread array<float4, int(8)> near_1;



    float3 _S33 = float3(1.00000001504746622e+30) ;

#line 867
    float4 least_0 = float4(1.00000001504746622e+30) ;

#line 867
    float4 greatest_0 = _S26;

#line 867
    float3 dimmest_0 = _S33;

#line 867
    float3 lightest_0 = _S27;

#line 867
    float most_0 = -1.0;

#line 867
    uint corner_1 = 0U;

    for(;;)
    {

#line 869
        if(corner_1 < 8U)
        {
        }
        else
        {

#line 869
            break;
        }
        int3 step_0 = int3(int(corner_1 & 1U), int((corner_1 >> 1U) & 1U), int(corner_1 >> 2U));
        int3 place_2 = min(_S32 + step_0, _S31 - int3(int(1)) );
        int _S34 = _S31.y;

#line 873
        float4 _S35 = fogKeptMean_0(place_2, _S34, kernelContext_9);

#line 873
        float4 _S36 = fogKeptProbe_0(place_2, _S34, kernelContext_9);

        float3 share_0 = mix(float3(1.0)  - t_1, t_1, float3(step_0));
        float weight_0 = share_0.x * share_0.y * share_0.z;
        near_1[corner_1] = _S35;
        (&kept_0)->mean_0 = (&kept_0)->mean_0 + _S35 * float4(weight_0) ;
        float3 _S37 = _S36.xyz;

#line 879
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

#line 891
            most_0 = weight_0;

#line 887
        }

#line 869
        uint corner_2 = corner_1 + 1U;

#line 869
        least_0 = _S38;

#line 869
        greatest_0 = _S39;

#line 869
        dimmest_0 = _S40;

#line 869
        lightest_0 = _S41;

#line 869
        corner_1 = corner_2;

#line 869
    }

#line 894
    bool _S42 = all((lightest_0 - dimmest_0) <= (float3(0.05000000074505806)  * lightest_0));

#line 894
    (&kept_0)->even_0 = _S42;
    if(!_S42)
    {

#line 895
        thread array<float4, int(8)> _S43 = near_1;

#line 895
        float4 _S44 = fogKeptBent_0(&_S43, _S32, t_1, _S31, kernelContext_9);


        (&kept_0)->mean_0 = clamp((&kept_0)->mean_0 - _S44, least_0, greatest_0);

#line 895
    }

#line 900
    return kept_0;
}


#line 964
bool fogLampChanged_0(float3 relative_2, float across_0, KernelContext_0 thread* kernelContext_10)
{

#line 964
    float4 _S45 = fogHistoryWord_1(4U, kernelContext_10);

    uint _S46 = min(uint(_S45.w), 16U);

#line 966
    uint index_4 = 0U;
    for(;;)
    {

#line 967
        if(index_4 < _S46)
        {
        }
        else
        {

#line 967
            break;
        }
        uint _S47 = index_4 * 2U;

#line 969
        float4 _S48 = fogHistoryWord_1(6U + _S47, kernelContext_10);

#line 969
        float4 _S49 = fogHistoryWord_1(7U + _S47, kernelContext_10);

        float3 away_0 = relative_2 - _S48.xyz;
        float distance_0 = length(away_0);

#line 972
        bool _S50;
        if(distance_0 <= (_S48.w + across_0))
        {

#line 973
            _S50 = (dot(away_0, _S49.xyz)) >= (distance_0 * _S49.w - across_0);

#line 973
        }
        else
        {

#line 973
            _S50 = false;

#line 973
        }

)cy_msl"
    R"cy_msl(#line 973
        if(_S50)
        {
            return true;
        }

#line 967
        index_4 = index_4 + 1U;

#line 967
    }

#line 978
    return false;
}


#line 226
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S51 = q_0.xyz;

#line 228
    float3 t_2 = cross(_S51, v_0) * float3(2.0) ;
    return v_0 + t_2 * float3(q_0.w)  + cross(_S51, t_2);
}


float fogInsideDistance_0(float shape_4, float3 size_1, float3 local_0)
{
    float _S52 = local_0.x;

#line 235
    float _S53 = local_0.z;

#line 235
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


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S56 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S56;
    v_1.x = v_1.x + _S56.y * _S56.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S57 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S57;
    v_1.x = v_1.x + _S57.y * _S57.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 254 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_3 = at_0 - cell_1;
    float3 _S58 = t_3 * t_3 * (float3(3.0)  - float3(2.0)  * t_3);
    uint3 _S59 = uint3(int3(cell_1));

#line 259
    uint corner_3 = 0U;

#line 259
    float sum_0 = 0.0;

    for(;;)
    {

#line 261
        if(corner_3 < 8U)
        {
        }
        else
        {

#line 261
            break;
        }
        uint3 step_1 = uint3(corner_3 & 1U, (corner_3 >> 1U) & 1U, corner_3 >> 2U);
        float3 share_1 = select(float3(1.0)  - _S58, _S58, step_1 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S59 + step_1) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_1.x * share_1.y * share_1.z;

#line 261
        corner_3 = corner_3 + 1U;

#line 261
        sum_0 = sum_1;

#line 261
    }

#line 268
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

#line 279
    uint octave_0 = 0U;

#line 279
    float mixed_0 = 0.0;


    for(;;)
    {

#line 282
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 282
            break;
        }
        uint _S61 = octave_0 + 1U;

#line 284
        float mixed_1 = mixed_0 + fogValueNoise_0(_S60 * float3(float(_S61)) ) * (float(2U - octave_0) / 3.0);

#line 282
        octave_0 = _S61;

#line 282
        mixed_0 = mixed_1;

#line 282
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 217
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 289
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

#line 322
    (&sample_1)->scattering_0 = _S62;
    (&sample_1)->sunScattering_0 = _S62;
    (&sample_1)->emission_0 = _S62;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 326
    float4 _S63 = fogWord_0(15U, kernelContext_11);

#line 326
    float4 _S64 = fogWord_0(6U, kernelContext_11);

#line 331
    uint _S65 = min(uint(_S64.w), 16U);
    float _S66 = _S63.x;

#line 332
    uint entry_0;

#line 332
    if(_S66 > 0.0)
    {

#line 332
        entry_0 = 0U;

#line 332
    }
    else
    {

#line 332
        entry_0 = 1U;

#line 332
    }

#line 332
    for(;;)
    {

#line 332
        if(entry_0 <= _S65)
        {
        }
        else
        {

#line 332
            break;
        }

#line 338
        thread float4 emission_2 = float4(0.0) ;

#line 338
        float strength_1;

#line 338
        float density_0;

#line 338
        float4 noise_1;

#line 338
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S67 = max(world_1.y - _S63.y, 0.0);

#line 341
            float4 _S68 = fogWord_0(16U, kernelContext_11);

            float _S69 = exp(- _S67 / max(_S63.z, 0.00100000004749745));
            float4 _S70 = float4(_S68.xyz, _S66);
            emission_2.w = _S63.w;
            float _S71 = _S68.w;

#line 346
            float4 _S72 = fogWord_0(17U, kernelContext_11);

#line 346
            strength_1 = _S71;

)cy_msl"
    R"cy_msl(#line 346
            noise_1 = _S72;

#line 346
            medium_0 = _S70;

#line 346
            density_0 = _S69;

#line 339
        }
        else
        {

#line 351
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 351
            float4 _S73 = fogWord_0(base_0, kernelContext_11);

#line 351
            float4 _S74 = fogWord_0(base_0 + 1U, kernelContext_11);

#line 351
            float4 _S75 = fogWord_0(base_0 + 4U, kernelContext_11);



            float inside_0 = fogInsideDistance_0(_S73.w, _S74.xyz, fogRotate_0(_S75, world_1 - _S73.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 332
                continue;
            }

#line 360
            float _S76 = _S74.w;

#line 360
            if(_S76 <= 0.0)
            {

#line 360
                strength_1 = 1.0;

#line 360
            }
            else
            {

#line 360
                strength_1 = saturate(inside_0 / _S76);

#line 360
            }

#line 360
            float4 _S77 = fogWord_0(base_0 + 2U, kernelContext_11);

#line 360
            float4 _S78 = fogWord_0(base_0 + 3U, kernelContext_11);

            emission_2 = _S78;

#line 362
            float4 _S79 = fogWord_0(base_0 + 5U, kernelContext_11);

#line 362
            float4 _S80 = fogWord_0(base_0 + 6U, kernelContext_11);

#line 360
            float _S81 = strength_1;

#line 360
            strength_1 = _S80.x;

#line 360
            noise_1 = _S79;

#line 360
            medium_0 = _S77;

#line 360
            density_0 = _S81;

#line 339
        }

#line 339
        float density_1;

#line 368
        if(strength_1 > 0.0)
        {

#line 368
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 368
        }
        else
        {

#line 368
            density_1 = density_0;

#line 368
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 332
        entry_0 = entry_0 + 1U;

#line 332
    }

#line 375
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_4, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_12)
{
    int _S82 = extent_0 - int(1);
    int3 _S83 = int3(corner_4 + clamp(texel_0, int2(int(0), int(0)), int2(_S82, _S82)), int(0));

#line 381
    float _S84;

#line 381
    if(reference_0 >= ((kernelContext_12->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S83)).xy), uint(((_S83)).z)).x))
    {

#line 381
        _S84 = 1.0;

#line 381
    }
    else
    {

#line 381
        _S84 = 0.0;

#line 381
    }

#line 381
    return _S84;
}



float fogMapVisibility_0(uint index_5, uint count_1, float3 place_3, KernelContext_0 thread* kernelContext_13)
{

#line 386
    float4 _S85 = fogWord_1(213U, kernelContext_13);

    float2 _S86 = _S85.xy;

#line 388
    float4 _S87 = fogWord_1(14U, kernelContext_13);
    float size_2 = _S87.y;

#line 389
    float4 _S88 = fogWord_1(14U, kernelContext_13);
    float bias_0 = _S88.x;
    float2 uv_1 = place_3.xy;

#line 391
    float2 uv_2;

#line 391
    float2 corner_5;

#line 391
    float size_3;

#line 391
    float bias_1;
    if(index_5 < count_1)
    {
        uint _S89 = 2U * index_5;

#line 394
        float4 _S90 = fogWord_1(214U + _S89, kernelContext_13);

#line 394
        float4 _S91 = fogWord_1(212U, kernelContext_13);
        float side_1 = _S91.w;
        float _S92 = _S90.x;

#line 396
        float bias_2 = bias_0 * (size_2 / (side_1 * _S92));

#line 396
        float4 _S93 = fogWord_1(215U + _S89, kernelContext_13);

        float2 _S94 = _S93.xy;

#line 398
        uv_2 = uv_1 * float2(_S92)  + _S90.yz;

#line 398
        size_3 = side_1;

#line 398
        corner_5 = _S94;

#line 398
        bias_1 = bias_2;

#line 392
    }
    else
    {

#line 392
        uv_2 = uv_1;

#line 392
        size_3 = size_2;

#line 392
        corner_5 = _S86;

#line 392
        bias_1 = bias_0;

#line 392
    }

#line 401
    float _S95 = uv_2.x;

#line 401
    bool _S96;

#line 401
    if(_S95 < 0.0)
    {

#line 401
        _S96 = true;

#line 401
    }
    else
    {

#line 401
        _S96 = _S95 > 1.0;

#line 401
    }

#line 401
    if(_S96)
    {

#line 401
        _S96 = true;

#line 401
    }
    else
    {

#line 401
        _S96 = (uv_2.y) < 0.0;

#line 401
    }

#line 401
    if(_S96)
    {

#line 401
        _S96 = true;

#line 401
    }
    else
    {

#line 401
        _S96 = (uv_2.y) > 1.0;

#line 401
    }

#line 401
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

)cy_msl"
    R"cy_msl(#line 411
    float _S99 = fogLit_0(reference_1, _S97, _S98, extent_1, kernelContext_13);

#line 411
    float _S100 = fogLit_0(reference_1, _S97, _S98 + int2(int(1), int(0)), extent_1, kernelContext_13);

    float _S101 = a_0.x;

#line 412
    float top_0 = mix(_S99, _S100, _S101);

#line 412
    float _S102 = fogLit_0(reference_1, _S97, _S98 + int2(int(0), int(1)), extent_1, kernelContext_13);

#line 412
    float _S103 = fogLit_0(reference_1, _S97, _S98 + int2(int(1), int(1)), extent_1, kernelContext_13);



    return mix(top_0, mix(_S102, _S103, _S101), a_0.y);
}


float fogShadowVisibility_0(float3 relative_3, KernelContext_0 thread* kernelContext_14)
{

#line 420
    bool _S104;

#line 420
    float4 _S105 = fogWord_1(7U, kernelContext_14);

    if((_S105.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_3, 1.0);

#line 426
    float4 _S106 = fogWord_1(10U, kernelContext_14);
    float _S107 = dot(_S106, p_0);

#line 427
    float4 _S108 = fogWord_1(11U, kernelContext_14);

#line 427
    float _S109 = dot(_S108, p_0);

#line 427
    float4 _S110 = fogWord_1(12U, kernelContext_14);

#line 427
    float _S111 = dot(_S110, p_0);

#line 427
    float4 _S112 = fogWord_1(13U, kernelContext_14);
    float _S113 = dot(_S112, p_0);
    if(_S113 <= 0.0)
    {
        return 1.0;
    }
    float3 _S114 = float3(_S107, _S109, _S111) / float3(_S113) ;

#line 433
    float4 _S115 = fogWord_1(212U, kernelContext_14);

    uint _S116 = min(uint(_S115.x), 4U);
    float away_1 = length(relative_3);

#line 436
    uint index_6 = 0U;

    for(;;)
    {

#line 438
        bool _S117 = index_6 < _S116;

#line 438
        _S104 = _S117;

#line 438
        bool _S118;

#line 438
        if(_S117)
        {

#line 438
            float4 _S119 = fogWord_1(214U + 2U * index_6, kernelContext_14);

#line 438
            _S118 = away_1 >= (_S119.w);

#line 438
        }
        else
        {

#line 438
            _S118 = false;

#line 438
        }

#line 438
        if(_S118)
        {
        }
        else
        {

#line 438
            break;
        }

#line 438
        index_6 = index_6 + 1U;

#line 438
    }

#line 438
    float own_0;

#line 443
    if(_S104)
    {

#line 443
        float4 _S120 = fogWord_1(214U + 2U * index_6, kernelContext_14);

        float reach_0 = _S120.w;
        float _S121 = max(reach_0 * _S115.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_1 - (reach_0 - _S121)) / _S121);
        if((index_6 + 1U) == _S116)
        {

#line 448
            own_0 = _S115.z;

#line 448
        }
        else
        {

#line 448
            own_0 = 1.0;

#line 448
        }

#line 448
        own_0 = own_1 * own_0;

#line 443
    }
    else
    {

#line 443
        own_0 = 1.0;

#line 443
    }

#line 443
    uint step_2 = 0U;

#line 443
    float visible_0 = 0.0;

#line 453
    for(;;)
    {

#line 453
        if(step_2 < 2U)
        {
        }
        else
        {

#line 453
            break;
        }

#line 453
        float share_2;

        if(step_2 == 0U)
        {

#line 455
            share_2 = own_0;

#line 455
        }
        else
        {

#line 455
            share_2 = 1.0 - own_0;

#line 455
        }
        if(share_2 > 0.0)
        {

#line 456
            float _S122 = fogMapVisibility_0(index_6 + step_2, _S116, _S114, kernelContext_14);

#line 456
            visible_0 = visible_0 + share_2 * _S122;

#line 456
        }

#line 453
        step_2 = step_2 + 1U;

#line 453
    }

#line 461
    return visible_0;
}


#line 176
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_15)
{

#line 176
    float4 _S123 = fogWord_1(224U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_15);


    return _S123.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_16)
{

#line 182
    float4 _S124 = fogWord_1(222U, kernelContext_16);

#line 182
    float4 _S125 = fogWord_1(223U, kernelContext_16);

#line 187
    float3 _S126 = _S125.xyz;

#line 187
    float3 coordinate_2 = clamp((world_2 - _S124.xyz) / float3(max(_S124.w, 9.99999997475242708e-07)) , float3(0.0) , _S126 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_2);
    uint3 _S127 = uint3(lowF_0);

#line 189
    uint3 _S128 = uint3(1U) ;
    uint3 high_0 = min(_S127 + _S128, uint3(_S126) - _S128);
    float3 t_5 = coordinate_2 - lowF_0;
    uint _S129 = _S127.x;

#line 192
    uint _S130 = _S127.y;

#line 192
    uint _S131 = _S127.z;

#line 192
    float3 _S132 = fogIndirectPoint_0(uint3(_S129, _S130, _S131), _S125, kernelContext_16);
    uint _S133 = high_0.x;

#line 193
    float3 _S134 = fogIndirectPoint_0(uint3(_S133, _S130, _S131), _S125, kernelContext_16);
    uint _S135 = high_0.y;

#line 194
    float3 _S136 = fogIndirectPoint_0(uint3(_S129, _S135, _S131), _S125, kernelContext_16);

#line 194
    float3 _S137 = fogIndirectPoint_0(uint3(_S133, _S135, _S131), _S125, kernelContext_16);

    uint _S138 = high_0.z;

#line 196
    float3 _S139 = fogIndirectPoint_0(uint3(_S129, _S130, _S138), _S125, kernelContext_16);

#line 196
    float3 _S140 = fogIndirectPoint_0(uint3(_S133, _S130, _S138), _S125, kernelContext_16);

#line 196
    float3 _S141 = fogIndirectPoint_0(uint3(_S129, _S135, _S138), _S125, kernelContext_16);

#line 196
    float3 _S142 = fogIndirectPoint_0(uint3(_S133, _S135, _S138), _S125, kernelContext_16);

#line 196
    float3 _S143 = float3(t_5.x) ;


)cy_msl"
    R"cy_msl(
    float3 x00_0 = _S132 + (_S134 - _S132) * _S143;

    float3 x01_0 = _S139 + (_S140 - _S139) * _S143;

#line 202
    float3 _S144 = float3(t_5.y) ;

    float3 y0_0 = x00_0 + (_S136 + (_S137 - _S136) * _S143 - x00_0) * _S144;

    return y0_0 + (x01_0 + (_S141 + (_S142 - _S141) * _S143 - x01_0) * _S144 - y0_0) * float3(t_5.z) ;
}


#line 678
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


#line 719
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_17)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S145 = point_0 + frame_0->worldOffset_0;

#line 722
    FogMediumSample_0 _S146 = fogSampleMedium_0(_S145, column_1->cosToSun_0, kernelContext_17);

#line 722
    float _S147 = fogShadowVisibility_0(point_0, kernelContext_17);

#line 722
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 724
        float3 _S148 = fogIndirectAt_0(_S145, kernelContext_17);

#line 724
        lit_0 = _S148;

#line 724
    }
    else
    {

#line 724
        lit_0 = frame_0->ambient_0;

#line 724
    }
    *unlit_0 = _S146.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S147)  + _S146.scattering_0 * lit_0 + _S146.emission_0;

    return _S146;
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


#line 466 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_2, KernelContext_0 thread* kernelContext_18)
{

#line 466
    float4 _S149 = fogWord_0(130U, kernelContext_18);

#line 466
    float4 _S150 = fogWord_0(131U, kernelContext_18);

#line 466
    float4 _S151 = fogWord_0(132U, kernelContext_18);

#line 466
    float4 _S152 = fogWord_0(133U, kernelContext_18);

#line 472
    thread ClusterGrid_0 grid_2;
    uint3 _S153 = uint3(_S150.xyz);

#line 473
    (&grid_2)->dimensions_0 = _S153;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S149.z);
    (&grid_2)->nearPlane_0 = _S151.x;
    (&grid_2)->farPlane_0 = _S151.y;
    (&grid_2)->sliceScale_0 = _S151.z;
    (&grid_2)->sliceBias_0 = _S151.w;
    *first_0 = 0U;
    *count_2 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S150.xy), _S153.xy - uint2(1U) );

#line 482
    thread ClusterGrid_0 _S154 = grid_2;

#line 482
    uint _S155 = clusterSliceOf_0(&_S154, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S155);

#line 483
    thread ClusterGrid_0 _S156 = grid_2;

#line 483
    uint _S157 = clusterIndexOf_0(&_S156, coord_1);
    uint header_0 = _S157 * uint(_S149.w);
    if(header_0 >= uint(_S152.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_18->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S158 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 491
    *count_2 = _S158;

#line 491
    bool _S159;
    if(_S158 > 0U)
    {

#line 492
        _S159 = (*first_0) < uint(_S152.y);

#line 492
    }
    else
    {

#line 492
        _S159 = false;

#line 492
    }

#line 492
    return _S159;
}


#line 547
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 547
    float2 _S160 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S160.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S160.y) / scale_0) / blur_0);
}


#line 534
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);

    float _S161 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S162 = max(length_0, 0.00009999999747379);


    float _S163 = _S161 * _S162;

#line 542
    return atan2(_S163, _S161 * _S161 + (-0.5 * _S162 - along_1) * (0.5 * _S162 - along_1)) / _S163;
}


#line 495
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_19)
{

    int3 _S164 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 498
    float _S165;

#line 498
    if(reference_2 >= ((kernelContext_19->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S164)).xy), uint(((_S164)).z)).x))
    {

#line 498
        _S165 = 1.0;

#line 498
    }
    else
    {

#line 498
        _S165 = 0.0;

#line 498
    }

#line 498
    return _S165;
}


float fogLampVisibility_0(uint slot_0, float3 relative_4, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_20)
{

#line 502
    float4 _S166 = fogWord_1(130U, kernelContext_20);

    if(slot_0 >= (min(uint(_S166.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 508
    float4 _S167 = fogWord_1(base_1 + 4U, kernelContext_20);

    float4 p_1 = float4(relative_4 + toLamp_0 * float3((_S167.w / max(distance_1, 0.00009999999747379))) , 1.0);

#line 510
    float4 _S168 = fogWord_1(base_1, kernelContext_20);
    float _S169 = dot(_S168, p_1);

#line 511
    float4 _S170 = fogWord_1(base_1 + 1U, kernelContext_20);

#line 511
    float _S171 = dot(_S170, p_1);

#line 511
    float4 _S172 = fogWord_1(base_1 + 2U, kernelContext_20);
    float _S173 = dot(_S172, p_1);

#line 512
    float4 _S174 = fogWord_1(base_1 + 3U, kernelContext_20);

#line 512
    float _S175 = dot(_S174, p_1);
    if(_S175 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_3 = float2(_S169, _S171) / float2(_S175) ;
    float _S176 = uv_3.x;

#line 518
    bool _S177;

#line 518
    if(_S176 < 0.0)
    {

#line 518
        _S177 = true;

#line 518
    }
    else
    {

#line 518
        _S177 = _S176 > 1.0;

#line 518
    }

)cy_msl"
    R"cy_msl(#line 518
    if(_S177)
    {

#line 518
        _S177 = true;

#line 518
    }
    else
    {

#line 518
        _S177 = (uv_3.y) < 0.0;

#line 518
    }

#line 518
    if(_S177)
    {

#line 518
        _S177 = true;

#line 518
    }
    else
    {

#line 518
        _S177 = (uv_3.y) > 1.0;

#line 518
    }

#line 518
    if(_S177)
    {
        return 1.0;
    }
    float reference_3 = _S173 / _S175;
    float2 t_6 = uv_3 * float2(_S167.z)  - float2(0.5) ;
    float2 f_1 = floor(t_6);
    float2 a_1 = t_6 - f_1;

#line 525
    float _S178 = fogLampLit_0(reference_3, f_1, _S167, kernelContext_20);

#line 525
    float _S179 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S167, kernelContext_20);

    float _S180 = a_1.x;

#line 526
    float top_1 = mix(_S178, _S179, _S180);

#line 526
    float _S181 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S167, kernelContext_20);

#line 526
    float _S182 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S167, kernelContext_20);



    return mix(top_1, mix(_S181, _S182, _S180), a_1.y);
}


#line 561
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_21)
{

#line 562
    uint _S183 = lamp_1->kind_0;

    bool _S184 = (lamp_1->kind_0) == 2U;

#line 564
    bool cone_0;

#line 564
    if(_S184)
    {

#line 564
        cone_0 = true;

#line 564
    }
    else
    {

#line 564
        cone_0 = _S183 == 3U;

#line 564
    }

#line 564
    bool _S185;
    if(!cone_0)
    {

#line 565
        _S185 = _S183 != 1U;

#line 565
    }
    else
    {

#line 565
        _S185 = false;

#line 565
    }

#line 565
    if(_S185)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_5 = window_0 * window_0;

#line 574
    float shape_6;
    if(cone_0)
    {

#line 575
        float _S186 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));



        if(_S184)
        {

#line 579
            shape_6 = _S186 * _S186;

#line 579
        }
        else
        {

#line 579
            shape_6 = _S186;

#line 579
        }

#line 579
        shape_6 = shape_5 * shape_6;

#line 575
    }
    else
    {

#line 575
        shape_6 = shape_5;

#line 575
    }

#line 581
    if(shape_6 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S187 = lamp_1->intensity_0 * shape_6 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 586
    float _S188 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_21);


    return lamp_1->color_0 * float3((_S187 * _S188)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, bool thread* close_0, KernelContext_0 thread* kernelContext_22)
{

    thread uint first_1 = 0U;
    thread uint count_3 = 0U;

#line 597
    float _S189 = medium_1->scattered_0;

#line 597
    bool _S190;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 598
        _S190 = true;

#line 598
    }
    else
    {

#line 598
        bool _S191 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_3, kernelContext_22);

#line 598
        _S190 = !_S191;

#line 598
    }

#line 598
    if(_S190)
    {
        return float3(0.0) ;
    }
    float _S192 = medium_1->scatteredAnisotropy_0 / max(_S189, 9.99999971718068537e-10);

#line 602
    float4 _S193 = fogWord_0(130U, kernelContext_22);
    uint _S194 = uint(_S193.x);

#line 603
    float4 _S195 = fogWord_0(133U, kernelContext_22);
    uint _S196 = uint(_S195.y);
    float3 _S197 = float3(0.0) ;

#line 605
    uint entry_1 = 0U;

#line 605
    float3 arriving_0 = _S197;
    for(;;)
    {

#line 606
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 606
            break;
        }
        if(entry_1 >= count_3)
        {

#line 608
            _S190 = true;

#line 608
        }
        else
        {

#line 608
            _S190 = (first_1 + entry_1) >= _S196;

#line 608
        }

#line 608
        if(_S190)
        {
            break;
        }
        uint index_7 = kernelContext_22->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_7 < _S194)
        {
            Light_0 lamp_2 = kernelContext_22->cyFogSet_0->lights_0[index_7];

#line 615
            thread Light_0 _S198 = lamp_2;

#line 615
            float3 _S199 = fogLampAt_0(&_S198, middle_1, direction_4, length_2, radius_2, _S192, across_2, kernelContext_22);

            float3 arriving_1 = arriving_0 + _S199;
            float reach_1 = length_2 + 16.0 * radius_2;

#line 618
            bool _S200;
            if(*close_0)
            {

#line 619
                _S200 = true;

#line 619
            }
            else
            {

)cy_msl"
    R"cy_msl(#line 619
                if((lamp_2.kind_0) != 1U)
                {

#line 619
                    _S200 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_1;

#line 619
                }
                else
                {

#line 619
                    _S200 = false;

#line 619
                }

#line 619
            }

#line 619
            *close_0 = _S200;

#line 619
            arriving_0 = arriving_1;

#line 613
        }

#line 606
        entry_1 = entry_1 + 1U;

#line 606
    }

#line 623
    return medium_1->scattering_0 * arriving_0;
}


#line 690
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};


#line 701
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_3, float across_3, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_23)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 708
        float3 _S201 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_3, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_3, &(&sample_2)->close_1, kernelContext_23);

        (&sample_2)->source_0 = (&sample_2)->source_0 + _S201;

#line 708
    }

#line 715
    return sample_2;
}


#line 744
float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{

    float _S202 = 0.5 * sample_3->source_0.y;

#line 747
    return float3(sample_3->source_0.x + _S202, sample_3->source_0.z + _S202, sample_3->extinction_2);
}


#line 942
float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);

#line 948
    bool _S203;
    if(ratio_0 >= 0.25)
    {

#line 949
        _S203 = ratio_0 <= 4.0;

#line 949
    }
    else
    {

#line 949
        _S203 = false;

#line 949
    }

#line 949
    float _S204;

#line 949
    if(_S203)
    {

#line 949
        _S204 = ratio_0;

#line 949
    }
    else
    {

#line 949
        _S204 = 0.0;

#line 949
    }

#line 949
    return _S204;
}


#line 906
float fogHistoryChange_0(float2 now_1, float2 before_1)
{
    float2 change_0 = abs(now_1 - before_1) / max(max(now_1, before_1), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}


#line 985
bool fogHistoryDoubtful_0(float3 now_2, float3 before_2)
{
    float thicker_0 = fogHistoryThicker_0(now_2.z, before_2.z);

#line 987
    bool _S205;
    if(thicker_0 <= 0.0)
    {

#line 988
        _S205 = true;

#line 988
    }
    else
    {

#line 988
        _S205 = (fogHistoryChange_0(now_2.xy, before_2.xy * float2(thicker_0) )) > 0.00600000005215406;

#line 988
    }

#line 988
    return _S205;
}


#line 916
bool fogProbePlace_0(int3 froxel_3, float4 shape_7, FogFrameLight_0 thread* frame_2, FogColumn_0 thread* column_3, float thread* along_3, float thread* over_0, KernelContext_0 thread* kernelContext_24)
{

#line 917
    float4 _S206 = fogHistoryWord_0(5U, kernelContext_24);


    int _S207 = froxel_3.z;

    float3 depths_0 = mix(float3(_S206.x) , float3(_S206.y) , pow((float3(float(_S207))  + float3(0.0, 0.5, 1.0)) / float3(shape_7.z) , float3(max(shape_7.w, 1.0)) ));
    float2 _S208 = float2(froxel_3.xy) + float2(0.5) ;

#line 923
    float4 _S209 = fogHistoryWord_0(0U, kernelContext_24);

#line 923
    float4 _S210 = fogHistoryWord_0(1U, kernelContext_24);

#line 923
    float4 _S211 = fogHistoryWord_0(2U, kernelContext_24);

#line 923
    FogColumn_0 _S212 = fogColumn_0(_S208, _S209, _S210, _S211, shape_7, kernelContext_24);

#line 923
    *column_3 = _S212;


    float _S213 = depths_0.z;

#line 926
    bool _S214 = _S207 == int(0);

#line 926
    float _S215;

#line 926
    if(_S214)
    {

#line 926
        _S215 = 0.0;

#line 926
    }
    else
    {

#line 926
        _S215 = depths_0.x;

#line 926
    }

#line 926
    *over_0 = (_S213 - _S215) / column_3->forwardCosine_0;
    if(_S214)
    {

#line 927
        _S215 = 0.5 * *over_0;

#line 927
    }
    else
    {

#line 927
        _S215 = depths_0.x / column_3->forwardCosine_0 + 0.5 * *over_0;

#line 927
    }

#line 927
    *along_3 = _S215;
    float3 _S216 = column_3->direction_1 * float3(_S215) ;

#line 928
    float4 _S217 = fogHistoryWord_0(3U, kernelContext_24);

#line 928
    float3 offset_1 = _S216 - _S217.xyz - frame_2->eye_0;

#line 928
    float4 _S218 = fogHistoryWord_0(3U, kernelContext_24);
    frame_2->eye_0 = - _S218.xyz;

#line 929
    float4 _S219 = fogWord_0(1U, kernelContext_24);

#line 929
    float4 _S220 = fogWord_0(2U, kernelContext_24);

#line 929
    float4 _S221 = fogWord_0(0U, kernelContext_24);


    float depth_1 = dot(offset_1, _S221.xyz);
    column_3->ndc_0 = float2(dot(offset_1, _S219.xyz) / _S219.w, dot(offset_1, _S220.xyz) / _S220.w) / float2(max(depth_1, 0.00009999999747379)) ;

    column_3->forwardCosine_0 = depth_1 / max(*along_3, 9.99999997475242708e-07);

#line 935
    bool _S222;
    if(depth_1 > 0.0)
    {

#line 936
        _S222 = all((abs(column_3->ndc_0)) < (float2(1.0) ));

#line 936
    }
    else
    {

#line 936
        _S222 = false;

#line 936
    }

#line 936
    return _S222;
}

)cy_msl"
    R"cy_msl(
#line 995
float3 fogHistoryHeld_0(float3 mean_1, float2 brightest_1)
{

    float2 share_3 = float2(2.0)  * brightest_1 / max(float2(mean_1.x, mean_1.z) + float2((0.5 * mean_1.y)) , float2(9.999999960041972e-13) );
    return mean_1 * float3(min(1.0, min(share_3.x, share_3.y))) ;
}


#line 953
float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {

#line 955
        float _S223;

        if(still_0)
        {

#line 957
            _S223 = 256.0;

#line 957
        }
        else
        {

#line 957
            _S223 = 10.0;

#line 957
        }

#line 957
        return _S223;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 10.0);
}


#line 1006
FogLitSample_0 fogResolve_0(uint3 froxel_4, const FogFrameLight_0 thread* frame_3, const FogColumn_0 thread* column_4, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_8, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_25)
{
    bool known_0;

#line 1008
    float at_1;

#line 1008
    float over_1;


    float _S224 = max(farDepth_0 - nearDepth_0, 0.0);

#line 1011
    float length_3 = _S224 / column_4->forwardCosine_0;
    float start_0 = nearDepth_0 / column_4->forwardCosine_0;
    float _S225 = 0.5 * length_3;

#line 1013
    float middle_2 = start_0 + _S225;

#line 1013
    float _S226 = frame_3->froxelHalfWidth_0;
    float width_0 = middle_2 * frame_3->froxelHalfWidth_0;

#line 1014
    float3 _S227 = frame_3->eye_0;

#line 1014
    float3 _S228 = column_4->direction_1;

#line 1014
    FogKept_0 _S229 = fogKept_0(froxel_4, frame_3->eye_0 + column_4->direction_1 * float3((middleDepth_0 / column_4->forwardCosine_0)) , shape_8, kernelContext_25);

    thread FogKept_0 kept_1 = _S229;

#line 1016
    bool _S230 = fogLampChanged_0(_S227 + _S228 * float3(middle_2) , width_0 + _S225, kernelContext_25);

#line 1016
    bool some_0;

#line 1021
    if(((&kept_1)->count_0) > 0.0)
    {

#line 1021
        some_0 = !_S230;

#line 1021
    }
    else
    {

#line 1021
        some_0 = false;

#line 1021
    }

#line 1021
    float4 _S231 = fogHistoryWord_0(4U, kernelContext_25);
    float3 _S232 = _S231.xyz;

#line 1029
    float4 _S233 = float4(0.0) ;

#line 1029
    bool close_2;

#line 1034
    if(some_0)
    {

#line 1034
        close_2 = (&kept_1)->even_0;

#line 1034
    }
    else
    {

#line 1034
        close_2 = false;

#line 1034
    }

#line 1034
    uint samples_0;

#line 1034
    if(close_2)
    {

#line 1034
        samples_0 = 1U;

#line 1034
    }
    else
    {

#line 1034
        if(some_0)
        {

#line 1034
            samples_0 = min(steps_0, 2U);

#line 1034
        }
        else
        {

#line 1034
            samples_0 = steps_0;

#line 1034
        }

#line 1034
    }

#line 1039
    thread FogFrameLight_0 then_0 = *frame_3;
    thread FogColumn_0 placed_0;
    thread float placedAt_0 = 0.0;
    thread float placedOver_0 = 0.0;



    float3 _S234 = float3(0.0) ;

#line 1046
    thread float3 unlit_2 = _S234;

#line 1046
    FogMediumSample_0 medium_3;

#line 1046
    FogLitSample_0 probe_1;

#line 1046
    FogLitSample_0 there_0;

#line 1046
    close_2 = false;

#line 1046
    bool compared_0 = false;

#line 1046
    bool doubtful_0 = false;

#line 1046
    uint index_8 = 0U;

#line 1046
    uint last_0 = samples_0;

#line 1046
    float4 mean_2 = _S233;

    for(;;)
    {

#line 1048
        if(index_8 <= last_0)
        {
        }
        else
        {

#line 1048
            break;
        }

#line 1055
        float _S235 = max(width_0, _S225);

#line 1055
        float across_4;

#line 1055
        FogColumn_0 along_4;

#line 1055
        FogFrameLight_0 light_1;
        if(index_8 > 0U)
        {
            float order_0 = float(index_8 - 1U);

            float _S236 = float(samples_0);

#line 1060
            float over_2 = length_3 / _S236;
            float _S237 = start_0 + (order_0 + 0.5) * over_2;
            if(close_2)
            {


                float3 place_4 = fract(_S232 + float3(order_0)  * float3(0.81917250156402588, 0.67104357481002808, 0.54970049858093262));
                float2 _S238 = float2(froxel_4.xy) + place_4.xy;

#line 1067
                float4 _S239 = fogWord_0(0U, kernelContext_25);

#line 1067
                float4 _S240 = fogWord_0(1U, kernelContext_25);

#line 1067
                float4 _S241 = fogWord_0(2U, kernelContext_25);

#line 1067
                FogColumn_0 _S242 = fogColumn_0(_S238, _S239, _S240, _S241, shape_8, kernelContext_25);

                float whole_0 = _S224 / _S242.forwardCosine_0;
                float _S243 = nearDepth_0 / _S242.forwardCosine_0 + place_4.z * whole_0;
                float _S244 = whole_0 / _S236;

#line 1071
                along_4 = _S242;

#line 1071
                at_1 = _S243;

#line 1071
                over_1 = _S244;

#line 1062
            }
            else
            {

#line 1073
                if(some_0)
                {

                    float whole_1 = _S224 / moved_1->forwardCosine_0;
                    float _S245 = nearDepth_0 / moved_1->forwardCosine_0 + (order_0 + _S232.z) * whole_1 / _S236;

                    float _S246 = whole_1 / float(steps_0);

#line 1079
                    along_4 = *moved_1;

#line 1079
                    at_1 = _S245;

#line 1079
                    over_1 = _S246;

#line 1073
                }
                else
                {

)cy_msl"
    R"cy_msl(#line 1073
                    along_4 = *column_4;

#line 1073
                    at_1 = _S237;

#line 1073
                    over_1 = over_2;

#line 1073
                }

#line 1062
            }

#line 1062
            float at_2;

#line 1062
            float over_3;

#line 1062
            FogColumn_0 along_5;

#line 1082
            if(index_8 > samples_0)
            {

#line 1088
                float _S247 = max(placedAt_0 * _S226, 0.5 * placedOver_0);

#line 1088
                light_1 = then_0;

#line 1088
                along_5 = placed_0;

#line 1088
                at_2 = placedAt_0;

#line 1088
                over_3 = placedOver_0;

#line 1088
                across_4 = _S247;

#line 1082
            }
            else
            {

#line 1082
                light_1 = *frame_3;

#line 1082
                along_5 = along_4;

#line 1082
                at_2 = at_1;

#line 1082
                over_3 = over_1;

#line 1082
                across_4 = width_0;

#line 1082
            }

#line 1082
            along_4 = along_5;

#line 1082
            at_1 = at_2;

#line 1082
            over_1 = over_3;

#line 1056
        }
        else
        {

#line 1056
            light_1 = *frame_3;

#line 1056
            along_4 = *column_4;

#line 1056
            at_1 = middle_2;

#line 1056
            over_1 = length_3;

#line 1056
            across_4 = _S235;

#line 1056
        }

#line 1093
        if(!close_2)
        {

#line 1093
            known_0 = true;

#line 1093
        }
        else
        {

#line 1093
            known_0 = index_8 > samples_0;

#line 1093
        }

#line 1093
        if(known_0)
        {

#line 1093
            thread FogFrameLight_0 _S248 = light_1;

#line 1093
            thread FogColumn_0 _S249 = along_4;

#line 1093
            FogMediumSample_0 _S250 = fogMediumAt_0(&_S248, &_S249, at_1, &unlit_2, kernelContext_25);

#line 1093
            medium_3 = _S250;

#line 1093
        }

#line 1093
        thread FogFrameLight_0 _S251 = light_1;

#line 1093
        thread FogColumn_0 _S252 = along_4;

#line 1093
        thread FogMediumSample_0 _S253 = medium_3;

#line 1093
        FogLitSample_0 _S254 = fogLitBy_0(&_S251, &_S252, at_1, over_1, across_4, &_S253, unlit_2, kernelContext_25);

#line 1093
        float4 mean_3;

#line 1098
        if(index_8 == 0U)
        {

#line 1098
            uint samples_1;



            if(_S254.close_1)
            {

#line 1102
                samples_1 = 18U;

#line 1102
            }
            else
            {

#line 1102
                samples_1 = samples_0;

#line 1102
            }

#line 1102
            bool doubtful_1;


            if(some_0)
            {

#line 1105
                thread FogLitSample_0 _S255 = _S254;

#line 1105
                float3 _S256 = fogProbeOf_0(&_S255);

#line 1105
                doubtful_1 = fogHistoryDoubtful_0(_S256, (&kept_1)->probe_0);

#line 1105
            }
            else
            {

#line 1105
                doubtful_1 = false;

#line 1105
            }

#line 1105
            bool _S257;
            if(some_0)
            {

#line 1106
                _S257 = (&kept_1)->even_0;

#line 1106
            }
            else
            {

#line 1106
                _S257 = false;

#line 1106
            }

#line 1106
            bool _S258;

#line 1106
            if(_S257)
            {

#line 1106
                _S258 = !doubtful_1;

#line 1106
            }
            else
            {

#line 1106
                _S258 = false;

#line 1106
            }

#line 1106
            bool _S259;

#line 1106
            if(_S258)
            {

#line 1106
                _S259 = !_S254.close_1;

#line 1106
            }
            else
            {

#line 1106
                _S259 = false;

#line 1106
            }

#line 1106
            uint samples_2;

#line 1106
            if(_S259)
            {



                float4 _S260 = float4(_S254.source_0, _S254.extinction_2);

#line 1111
                samples_2 = 0U;

#line 1111
                mean_3 = _S260;

#line 1106
            }
            else
            {

#line 1106
                samples_2 = samples_1;

#line 1106
                mean_3 = mean_2;

#line 1106
            }

#line 1106
            bool compared_1;

)cy_msl"
    R"cy_msl(#line 1106
            uint last_1;

#line 1113
            if(doubtful_1)
            {

#line 1113
                bool _S261 = fogProbePlace_0((&kept_1)->place_1, shape_8, &then_0, &placed_0, &placedAt_0, &placedOver_0, kernelContext_25);


                if(_S261)
                {

#line 1116
                    last_1 = 1U;

#line 1116
                }
                else
                {

#line 1116
                    last_1 = 0U;

#line 1116
                }

#line 1116
                uint last_2 = samples_2 + last_1;

#line 1116
                compared_1 = _S261;

#line 1116
                last_1 = last_2;

#line 1113
            }
            else
            {

#line 1113
                compared_1 = compared_0;

#line 1113
                last_1 = samples_2;

#line 1113
            }

#line 1113
            samples_0 = samples_2;

#line 1113
            close_2 = _S254.close_1;

#line 1113
            probe_1 = _S254;

#line 1113
            compared_0 = compared_1;

#line 1113
            doubtful_0 = doubtful_1;

#line 1113
            last_0 = last_1;

#line 1113
            mean_2 = mean_3;

#line 1098
        }
        else
        {

#line 1098
            FogLitSample_0 there_1;

#line 1121
            if(index_8 > samples_0)
            {

#line 1121
                there_1 = _S254;

#line 1121
                mean_3 = mean_2;

#line 1121
            }
            else
            {

#line 1128
                float4 mean_4 = mean_2 + float4(_S254.source_0, _S254.extinction_2) / float4(float(samples_0)) ;

#line 1128
                there_1 = there_0;

#line 1128
                mean_3 = mean_4;

#line 1121
            }

#line 1121
            there_0 = there_1;

#line 1121
            mean_2 = mean_3;

#line 1098
        }

#line 1048
        index_8 = index_8 + 1U;

#line 1048
    }

#line 1048
    thread FogLitSample_0 _S262 = probe_1;

#line 1048
    float3 _S263 = fogProbeOf_0(&_S262);

#line 1134
    if(_S230)
    {

#line 1134
        at_1 = 1.0;

#line 1134
    }
    else
    {

#line 1134
        at_1 = 0.0;

#line 1134
    }
    if(some_0)
    {

        float3 _S264 = (&kept_1)->probe_0;

#line 1138
        float3 now_3;

#line 1138
        float3 before_3;



        if(compared_0)
        {

#line 1142
            thread FogLitSample_0 _S265 = there_0;

#line 1142
            float3 _S266 = fogProbeOf_0(&_S265);

#line 1142
            now_3 = _S266;

#line 1142
            before_3 = (&kept_1)->nearest_0;

#line 1142
        }
        else
        {

#line 1142
            now_3 = _S263;

#line 1142
            before_3 = _S264;

#line 1142
        }

#line 1147
        if(compared_0)
        {

#line 1147
            known_0 = true;

#line 1147
        }
        else
        {

#line 1147
            known_0 = !doubtful_0;

#line 1147
        }



        if(known_0)
        {

#line 1151
            over_1 = fogHistoryThicker_0(now_3.z, before_3.z);

#line 1151
        }
        else
        {

#line 1151
            over_1 = 1.0;

#line 1151
        }
        (&kept_1)->mean_0 = (&kept_1)->mean_0 * float4(over_1) ;
        if(known_0)
        {
            if(over_1 <= 0.0)
            {

#line 1155
                at_1 = 1.0;

#line 1155
            }
            else
            {

#line 1155
                at_1 = fogHistoryChange_0(now_3.xy, before_3.xy * float2(over_1) );

#line 1155
            }

#line 1153
        }

#line 1158
        if(!close_2)
        {

            (&kept_1)->mean_0.xyz = fogHistoryHeld_0((&kept_1)->mean_0.xyz, max(max((&kept_1)->brightest_0 * float2(over_1) , _S263.xy), float2(mean_2.x, mean_2.z) + float2((0.5 * mean_2.y)) ));

#line 1158
        }

#line 1165
        float _S267 = max(at_1, *nearer_0);

        float gone_0 = saturate((_S267 - 0.02999999932944775) / 0.11999999731779099);


        float _S268 = fogHistoryFrames_0(_S267, false);

#line 1170
        float4 _S269 = fogHistoryWord_0(5U, kernelContext_25);

        float _S270 = min((&kept_1)->count_0, min(_S268, _S269.z) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S271 = mix(mix((&kept_1)->mean_0, mean_2, float4((1.0 / _S270)) ), float4(probe_1.source_0, probe_1.extinction_2), float4(gone_0) );

#line 1173
        over_1 = _S270;

#line 1173
        mean_2 = _S271;

#line 1135
    }
    else
    {

#line 1135
        over_1 = 1.0;

#line 1135
    }

#line 1181
    *nearer_0 = at_1;
    uint2 texel_2 = uint2(froxel_4.x, froxel_4.z * uint(shape_8.y) + froxel_4.y);
    kernelContext_25->cyFogSet_0->nextMean_0.write(sqrt(max(mean_2, _S233)),texel_2);
    kernelContext_25->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(_S263, _S234)), over_1),texel_2);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_2.xyz;
    (&resolved_0)->extinction_2 = mean_2.w;
    (&resolved_0)->close_1 = close_2;
    return resolved_0;
}




)cy_msl"
    R"cy_msl([[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1195
    thread KernelContext_0 kernelContext_26;

#line 1195
    (&kernelContext_26)->cyFogSet_0 = cyFogSet_1;

#line 1195
    float4 _S272 = fogWord_0(0U, &kernelContext_26);

#line 1195
    float4 _S273 = fogWord_0(1U, &kernelContext_26);

#line 1195
    float4 _S274 = fogWord_0(2U, &kernelContext_26);

#line 1195
    float4 _S275 = fogWord_0(3U, &kernelContext_26);

#line 1195
    float4 _S276 = fogWord_0(4U, &kernelContext_26);

#line 1202
    uint width_1 = uint(_S275.x);
    uint height_2 = uint(_S275.y);
    float _S277 = _S275.z;

#line 1204
    uint _S278 = uint(_S277);
    uint _S279 = id_0.x;

#line 1205
    bool _S280;

#line 1205
    if(_S279 == 0U)
    {

#line 1205
        _S280 = (id_0.y) == 0U;

#line 1205
    }
    else
    {

#line 1205
        _S280 = false;

#line 1205
    }

#line 1205
    uint slice_1;

#line 1205
    if(_S280)
    {

#line 1205
        slice_1 = 0U;

#line 1216
        for(;;)
        {

#line 1216
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 1216
                break;
            }
            uint2 _S281 = uint2(slice_1, 0U);

#line 1218
            float4 _S282 = fogWord_0(slice_1, &kernelContext_26);

#line 1218
            (&kernelContext_26)->cyFogSet_0->output_0.write(_S282,_S281);

#line 1216
            slice_1 = slice_1 + 1U;

#line 1216
        }

#line 1205
    }

#line 1222
    if(_S279 >= width_1)
    {

#line 1222
        _S280 = true;

#line 1222
    }
    else
    {

#line 1222
        _S280 = (id_0.y) >= height_2;

#line 1222
    }

#line 1222
    if(_S280)
    {
        return;
    }

    uint2 _S283 = id_0.xy;

#line 1227
    float2 _S284 = float2(_S283);

#line 1227
    FogColumn_0 _S285 = fogColumn_0(_S284 + float2(0.5) , _S272, _S273, _S274, _S275, &kernelContext_26);


    thread FogFrameLight_0 frame_4;

#line 1230
    float4 _S286 = fogWord_0(5U, &kernelContext_26);
    (&frame_4)->eye_0 = _S286.xyz;

#line 1231
    float4 _S287 = fogWord_0(6U, &kernelContext_26);
    (&frame_4)->worldOffset_0 = _S287.xyz;

#line 1232
    float4 _S288 = fogWord_0(8U, &kernelContext_26);
    (&frame_4)->sunIlluminance_0 = _S288.xyz;

#line 1233
    float4 _S289 = fogWord_0(9U, &kernelContext_26);
    (&frame_4)->ambient_0 = _S289.xyz;

#line 1234
    float4 _S290 = fogWord_0(9U, &kernelContext_26);
    (&frame_4)->indirect_0 = (_S290.w) > 0.5;

#line 1235
    float4 _S291 = fogWord_0(8U, &kernelContext_26);
    (&frame_4)->lamps_0 = (_S291.w) > 0.5;
    (&frame_4)->froxelHalfWidth_0 = _S273.w / float(width_1);
    uint _S292 = max(uint(_S276.z), 1U);

#line 1238
    float4 _S293 = fogHistoryWord_0(4U, &kernelContext_26);

#line 1238
    FogColumn_0 _S294 = fogColumn_0(_S284 + _S293.xy, _S272, _S273, _S274, _S275, &kernelContext_26);



    thread float nearer_1 = 0.0;

#line 1253
    float3 _S295 = float3(0.0) ;

#line 1253
    float previous_0 = 0.0;

#line 1253
    float nearDepth_1 = 0.0;

#line 1253
    slice_1 = 0U;

#line 1253
    float carried_0 = 1.0;

#line 1253
    float3 scattered_2 = _S295;
    for(;;)
    {

#line 1254
        if(slice_1 < _S278)
        {
        }
        else
        {

#line 1254
            break;
        }
        float _S296 = fogSliceDepth_0(_S275, _S276, slice_1);

#line 1256
        float distance_2 = _S296 / _S285.forwardCosine_0;

#line 1263
        float _S297 = max(distance_2 - previous_0, 0.0);

#line 1263
        uint sub_0 = 0U;

#line 1272
        for(;;)
        {

#line 1272
            if(sub_0 < 1U)
            {
            }
            else
            {

#line 1272
                break;
            }



            float middleDepth_1 = mix(_S276.x, _S276.y, pow((float(slice_1) + 0.5) / _S277, max(_S275.w, 1.0)));

            uint3 _S298 = uint3(_S283, slice_1);

#line 1279
            thread FogFrameLight_0 _S299 = frame_4;

#line 1279
            thread FogColumn_0 _S300 = _S285;

#line 1279
            thread FogColumn_0 _S301 = _S294;

#line 1279
            FogLitSample_0 _S302 = fogResolve_0(_S298, &_S299, &_S300, &_S301, nearDepth_1, _S296, middleDepth_1, _S275, _S292, &nearer_1, &kernelContext_26);

#line 1299
            float extinction_3 = max(_S302.extinction_2, 0.0) * _S297;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1300
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1302
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S302.extinction_2, 9.99999997475242708e-07);

#line 1302
            }
            else
            {

#line 1302
                integrated_0 = _S297;

#line 1302
            }

            float3 scattered_3 = scattered_2 + _S302.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 1272
            uint sub_1 = sub_0 + 1U;

#line 1272
            nearDepth_1 = _S296;

#line 1272
            sub_0 = sub_1;

#line 1272
            carried_0 = carried_1;

#line 1272
            scattered_2 = scattered_3;

#line 1272
        }

#line 1314
        uint row_0 = 1U + slice_1 * height_2 + id_0.y;
        (&kernelContext_26)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S279, row_0));
        (&kernelContext_26)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S279, row_0));

#line 1254
        uint slice_2 = slice_1 + 1U;

#line 1254
        previous_0 = distance_2;

#line 1254
        slice_1 = slice_2;

#line 1254
    }

)cy_msl"
    R"cy_msl(#line 1319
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
