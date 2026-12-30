#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the volumetric fog march. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// volumetric_fog.metal, 34070 bytes.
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


#line 130 "src/rendering/fog/shaders/fog_march.slang"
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


#line 130
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 164
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 164
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 605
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

#line 615
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 620
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 619
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 621
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 205
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S4 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S4) / _S4, max(shape_1.w, 1.0)));
}


#line 221
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S5 = q_0.xyz;

#line 223
    float3 t_0 = cross(_S5, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S5, t_0);
}


float fogInsideDistance_0(float shape_2, float3 size_0, float3 local_0)
{
    float _S6 = local_0.x;

#line 230
    float _S7 = local_0.z;

#line 230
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


#line 249 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S12 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S13 = uint3(int3(cell_1));

#line 254
    uint corner_0 = 0U;

#line 254
    float sum_0 = 0.0;

    for(;;)
    {

#line 256
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 256
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S12, _S12, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S13 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 256
        corner_0 = corner_0 + 1U;

#line 256
        sum_0 = sum_1;

#line 256
    }

#line 263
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

#line 274
    uint octave_0 = 0U;

#line 274
    float mixed_0 = 0.0;


    for(;;)
    {

#line 277
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 277
            break;
        }
        uint _S15 = octave_0 + 1U;

#line 279
        float mixed_1 = mixed_0 + fogValueNoise_0(_S14 * float3(float(_S15)) ) * (float(2U - octave_0) / 3.0);

#line 277
        octave_0 = _S15;

#line 277
        mixed_0 = mixed_1;

#line 277
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 212
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 284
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

#line 317
    (&sample_1)->scattering_0 = _S16;
    (&sample_1)->sunScattering_0 = _S16;
    (&sample_1)->emission_0 = _S16;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 321
    float4 _S17 = fogWord_0(15U, kernelContext_3);

#line 321
    float4 _S18 = fogWord_0(6U, kernelContext_3);

#line 326
    uint _S19 = min(uint(_S18.w), 16U);
    float _S20 = _S17.x;

#line 327
    uint entry_0;

#line 327
    if(_S20 > 0.0)
    {

#line 327
        entry_0 = 0U;

#line 327
    }
    else
    {

#line 327
        entry_0 = 1U;

#line 327
    }

#line 327
    for(;;)
    {

#line 327
        if(entry_0 <= _S19)
        {
        }
        else
        {

#line 327
            break;
        }

#line 333
        thread float4 emission_2 = float4(0.0) ;

#line 333
        float strength_1;

#line 333
        float density_0;

#line 333
        float4 noise_1;

#line 333
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S21 = max(world_1.y - _S17.y, 0.0);

#line 336
            float4 _S22 = fogWord_0(16U, kernelContext_3);

            float _S23 = exp(- _S21 / max(_S17.z, 0.00100000004749745));
            float4 _S24 = float4(_S22.xyz, _S20);
            emission_2.w = _S17.w;
            float _S25 = _S22.w;

#line 341
            float4 _S26 = fogWord_0(17U, kernelContext_3);

#line 341
            strength_1 = _S25;

#line 341
            noise_1 = _S26;

#line 341
            medium_0 = _S24;

#line 341
            density_0 = _S23;

#line 334
        }
        else
        {

#line 346
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 346
            float4 _S27 = fogWord_0(base_0, kernelContext_3);

#line 346
            float4 _S28 = fogWord_0(base_0 + 1U, kernelContext_3);

#line 346
            float4 _S29 = fogWord_0(base_0 + 4U, kernelContext_3);



            float inside_0 = fogInsideDistance_0(_S27.w, _S28.xyz, fogRotate_0(_S29, world_1 - _S27.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 327
                continue;
            }

#line 355
            float _S30 = _S28.w;

#line 355
            if(_S30 <= 0.0)
            {

#line 355
                strength_1 = 1.0;

#line 355
            }
            else
            {

#line 355
                strength_1 = saturate(inside_0 / _S30);

#line 355
            }

#line 355
            float4 _S31 = fogWord_0(base_0 + 2U, kernelContext_3);

#line 355
            float4 _S32 = fogWord_0(base_0 + 3U, kernelContext_3);

            emission_2 = _S32;

#line 357
            float4 _S33 = fogWord_0(base_0 + 5U, kernelContext_3);

#line 357
            float4 _S34 = fogWord_0(base_0 + 6U, kernelContext_3);

#line 355
            float _S35 = strength_1;

#line 355
            strength_1 = _S34.x;

#line 355
            noise_1 = _S33;

#line 355
            medium_0 = _S31;

#line 355
            density_0 = _S35;

#line 334
        }

#line 334
        float density_1;

#line 363
        if(strength_1 > 0.0)
        {

#line 363
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 363
        }
        else
        {

#line 363
            density_1 = density_0;

#line 363
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 327
        entry_0 = entry_0 + 1U;

#line 327
    }

#line 370
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_4)
{
    int _S36 = extent_0 - int(1);
    int3 _S37 = int3(clamp(texel_0, int2(int(0), int(0)), int2(_S36, _S36)), int(0));

#line 376
    float _S38;

#line 376
    if(reference_0 >= ((kernelContext_4->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S37)).xy), uint(((_S37)).z)).x))
    {

#line 376
        _S38 = 1.0;

#line 376
    }
    else
    {

#line 376
        _S38 = 0.0;

#line 376
    }

#line 376
    return _S38;
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_5)
{

#line 380
    float4 _S39 = fogWord_1(7U, kernelContext_5);

    if((_S39.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 386
    float4 _S40 = fogWord_1(10U, kernelContext_5);
    float _S41 = dot(_S40, p_0);

#line 387
    float4 _S42 = fogWord_1(11U, kernelContext_5);

#line 387
    float _S43 = dot(_S42, p_0);

#line 387
    float4 _S44 = fogWord_1(12U, kernelContext_5);

#line 387
    float _S45 = dot(_S44, p_0);

#line 387
    float4 _S46 = fogWord_1(13U, kernelContext_5);
    float _S47 = dot(_S46, p_0);
    if(_S47 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S41, _S43) / float2(_S47) ;
    float _S48 = uv_0.x;

#line 394
    bool _S49;

#line 394
    if(_S48 < 0.0)
    {

#line 394
        _S49 = true;

#line 394
    }
    else
    {

#line 394
        _S49 = _S48 > 1.0;

#line 394
    }

#line 394
    if(_S49)
    {

#line 394
        _S49 = true;

#line 394
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 394
        _S49 = (uv_0.y) < 0.0;

#line 394
    }

#line 394
    if(_S49)
    {

#line 394
        _S49 = true;

#line 394
    }
    else
    {

#line 394
        _S49 = (uv_0.y) > 1.0;

#line 394
    }

#line 394
    if(_S49)
    {
        return 1.0;
    }

#line 396
    float4 _S50 = fogWord_1(14U, kernelContext_5);


    float reference_1 = _S45 / _S47 + _S50.x;
    float size_1 = _S50.y;
    int extent_1 = int(size_1);
    float2 t_2 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S51 = int2(f_0);
    float2 a_0 = t_2 - f_0;

#line 405
    float _S52 = fogLit_0(reference_1, _S51, extent_1, kernelContext_5);

#line 405
    float _S53 = fogLit_0(reference_1, _S51 + int2(int(1), int(0)), extent_1, kernelContext_5);

    float _S54 = a_0.x;

#line 406
    float top_0 = mix(_S52, _S53, _S54);

#line 406
    float _S55 = fogLit_0(reference_1, _S51 + int2(int(0), int(1)), extent_1, kernelContext_5);

#line 406
    float _S56 = fogLit_0(reference_1, _S51 + int2(int(1), int(1)), extent_1, kernelContext_5);



    return mix(top_0, mix(_S55, _S56, _S54), a_0.y);
}


#line 171
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_6)
{

#line 171
    float4 _S57 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_6);


    return _S57.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_7)
{

#line 177
    float4 _S58 = fogWord_1(212U, kernelContext_7);

#line 177
    float4 _S59 = fogWord_1(213U, kernelContext_7);

#line 182
    float3 _S60 = _S59.xyz;

#line 182
    float3 coordinate_0 = clamp((world_2 - _S58.xyz) / float3(max(_S58.w, 9.99999997475242708e-07)) , float3(0.0) , _S60 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S61 = uint3(lowF_0);

#line 184
    uint3 _S62 = uint3(1U) ;
    uint3 high_0 = min(_S61 + _S62, uint3(_S60) - _S62);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S63 = _S61.x;

#line 187
    uint _S64 = _S61.y;

#line 187
    uint _S65 = _S61.z;

#line 187
    float3 _S66 = fogIndirectPoint_0(uint3(_S63, _S64, _S65), _S59, kernelContext_7);
    uint _S67 = high_0.x;

#line 188
    float3 _S68 = fogIndirectPoint_0(uint3(_S67, _S64, _S65), _S59, kernelContext_7);
    uint _S69 = high_0.y;

#line 189
    float3 _S70 = fogIndirectPoint_0(uint3(_S63, _S69, _S65), _S59, kernelContext_7);

#line 189
    float3 _S71 = fogIndirectPoint_0(uint3(_S67, _S69, _S65), _S59, kernelContext_7);

    uint _S72 = high_0.z;

#line 191
    float3 _S73 = fogIndirectPoint_0(uint3(_S63, _S64, _S72), _S59, kernelContext_7);

#line 191
    float3 _S74 = fogIndirectPoint_0(uint3(_S67, _S64, _S72), _S59, kernelContext_7);

#line 191
    float3 _S75 = fogIndirectPoint_0(uint3(_S63, _S69, _S72), _S59, kernelContext_7);

#line 191
    float3 _S76 = fogIndirectPoint_0(uint3(_S67, _S69, _S72), _S59, kernelContext_7);

#line 191
    float3 _S77 = float3(t_3.x) ;



    float3 x00_0 = _S66 + (_S68 - _S66) * _S77;

    float3 x01_0 = _S73 + (_S74 - _S73) * _S77;

#line 197
    float3 _S78 = float3(t_3.y) ;

    float3 y0_0 = x00_0 + (_S70 + (_S71 - _S70) * _S77 - x00_0) * _S78;

    return y0_0 + (x01_0 + (_S75 + (_S76 - _S75) * _S77 - x01_0) * _S78 - y0_0) * float3(t_3.z) ;
}


#line 627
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


#line 668
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_8)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S79 = point_0 + frame_0->worldOffset_0;

#line 671
    FogMediumSample_0 _S80 = fogSampleMedium_0(_S79, column_1->cosToSun_0, kernelContext_8);

#line 671
    float _S81 = fogShadowVisibility_0(point_0, kernelContext_8);

#line 671
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 673
        float3 _S82 = fogIndirectAt_0(_S79, kernelContext_8);

#line 673
        lit_0 = _S82;

#line 673
    }
    else
    {

#line 673
        lit_0 = frame_0->ambient_0;

#line 673
    }
    *unlit_0 = _S80.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S81)  + _S80.scattering_0 * lit_0 + _S80.emission_0;

    return _S80;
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


#line 415 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_0, KernelContext_0 thread* kernelContext_9)
{

#line 415
    float4 _S83 = fogWord_0(130U, kernelContext_9);

#line 415
    float4 _S84 = fogWord_0(131U, kernelContext_9);

#line 415
    float4 _S85 = fogWord_0(132U, kernelContext_9);

#line 415
    float4 _S86 = fogWord_0(133U, kernelContext_9);

#line 421
    thread ClusterGrid_0 grid_2;
    uint3 _S87 = uint3(_S84.xyz);

#line 422
    (&grid_2)->dimensions_0 = _S87;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S83.z);
    (&grid_2)->nearPlane_0 = _S85.x;
    (&grid_2)->farPlane_0 = _S85.y;
    (&grid_2)->sliceScale_0 = _S85.z;
    (&grid_2)->sliceBias_0 = _S85.w;
    *first_0 = 0U;
    *count_0 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S84.xy), _S87.xy - uint2(1U) );

#line 431
    thread ClusterGrid_0 _S88 = grid_2;

#line 431
    uint _S89 = clusterSliceOf_0(&_S88, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S89);

#line 432
    thread ClusterGrid_0 _S90 = grid_2;

#line 432
    uint _S91 = clusterIndexOf_0(&_S90, coord_1);
    uint header_0 = _S91 * uint(_S83.w);
    if(header_0 >= uint(_S86.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_9->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S92 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 440
    *count_0 = _S92;

#line 440
    bool _S93;
    if(_S92 > 0U)
    {

#line 441
        _S93 = (*first_0) < uint(_S86.y);

#line 441
    }
    else
    {

#line 441
        _S93 = false;

)cy_msl"
    R"cy_msl(#line 441
    }

#line 441
    return _S93;
}


#line 496
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 496
    float2 _S94 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S94.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S94.y) / scale_0) / blur_0);
}


#line 483
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);

    float _S95 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S96 = max(length_0, 0.00009999999747379);


    float _S97 = _S95 * _S96;

#line 491
    return atan2(_S97, _S95 * _S95 + (-0.5 * _S96 - along_1) * (0.5 * _S96 - along_1)) / _S97;
}


#line 444
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_10)
{

    int3 _S98 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 447
    float _S99;

#line 447
    if(reference_2 >= ((kernelContext_10->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S98)).xy), uint(((_S98)).z)).x))
    {

#line 447
        _S99 = 1.0;

#line 447
    }
    else
    {

#line 447
        _S99 = 0.0;

#line 447
    }

#line 447
    return _S99;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_11)
{

#line 451
    float4 _S100 = fogWord_1(130U, kernelContext_11);

    if(slot_0 >= (min(uint(_S100.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 457
    float4 _S101 = fogWord_1(base_1 + 4U, kernelContext_11);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S101.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 459
    float4 _S102 = fogWord_1(base_1, kernelContext_11);
    float _S103 = dot(_S102, p_1);

#line 460
    float4 _S104 = fogWord_1(base_1 + 1U, kernelContext_11);

#line 460
    float _S105 = dot(_S104, p_1);

#line 460
    float4 _S106 = fogWord_1(base_1 + 2U, kernelContext_11);
    float _S107 = dot(_S106, p_1);

#line 461
    float4 _S108 = fogWord_1(base_1 + 3U, kernelContext_11);

#line 461
    float _S109 = dot(_S108, p_1);
    if(_S109 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S103, _S105) / float2(_S109) ;
    float _S110 = uv_1.x;

#line 467
    bool _S111;

#line 467
    if(_S110 < 0.0)
    {

#line 467
        _S111 = true;

#line 467
    }
    else
    {

#line 467
        _S111 = _S110 > 1.0;

#line 467
    }

#line 467
    if(_S111)
    {

#line 467
        _S111 = true;

#line 467
    }
    else
    {

#line 467
        _S111 = (uv_1.y) < 0.0;

#line 467
    }

#line 467
    if(_S111)
    {

#line 467
        _S111 = true;

#line 467
    }
    else
    {

#line 467
        _S111 = (uv_1.y) > 1.0;

#line 467
    }

#line 467
    if(_S111)
    {
        return 1.0;
    }
    float reference_3 = _S107 / _S109;
    float2 t_4 = uv_1 * float2(_S101.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 474
    float _S112 = fogLampLit_0(reference_3, f_1, _S101, kernelContext_11);

#line 474
    float _S113 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S101, kernelContext_11);

    float _S114 = a_1.x;

#line 475
    float top_1 = mix(_S112, _S113, _S114);

#line 475
    float _S115 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S101, kernelContext_11);

#line 475
    float _S116 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S101, kernelContext_11);



    return mix(top_1, mix(_S115, _S116, _S114), a_1.y);
}


#line 510
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_12)
{

#line 511
    uint _S117 = lamp_1->kind_0;

    bool _S118 = (lamp_1->kind_0) == 2U;

#line 513
    bool cone_0;

#line 513
    if(_S118)
    {

#line 513
        cone_0 = true;

#line 513
    }
    else
    {

#line 513
        cone_0 = _S117 == 3U;

#line 513
    }

#line 513
    bool _S119;
    if(!cone_0)
    {

#line 514
        _S119 = _S117 != 1U;

#line 514
    }
    else
    {

#line 514
        _S119 = false;

#line 514
    }

#line 514
    if(_S119)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_3 = window_0 * window_0;

#line 523
    float shape_4;
    if(cone_0)
    {

#line 524
        float _S120 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));



        if(_S118)
        {

#line 528
            shape_4 = _S120 * _S120;

#line 528
        }
        else
        {

#line 528
            shape_4 = _S120;

#line 528
        }

#line 528
        shape_4 = shape_3 * shape_4;

#line 524
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 524
        shape_4 = shape_3;

#line 524
    }

#line 530
    if(shape_4 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S121 = lamp_1->intensity_0 * shape_4 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 535
    float _S122 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_12);


    return lamp_1->color_0 * float3((_S121 * _S122)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_1, bool thread* close_0, KernelContext_0 thread* kernelContext_13)
{

    thread uint first_1 = 0U;
    thread uint count_1 = 0U;

#line 546
    float _S123 = medium_1->scattered_0;

#line 546
    bool _S124;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 547
        _S124 = true;

#line 547
    }
    else
    {

#line 547
        bool _S125 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_1, kernelContext_13);

#line 547
        _S124 = !_S125;

#line 547
    }

#line 547
    if(_S124)
    {
        return float3(0.0) ;
    }
    float _S126 = medium_1->scatteredAnisotropy_0 / max(_S123, 9.99999971718068537e-10);

#line 551
    float4 _S127 = fogWord_0(130U, kernelContext_13);
    uint _S128 = uint(_S127.x);

#line 552
    float4 _S129 = fogWord_0(133U, kernelContext_13);
    uint _S130 = uint(_S129.y);
    float3 _S131 = float3(0.0) ;

#line 554
    uint entry_1 = 0U;

#line 554
    float3 arriving_0 = _S131;
    for(;;)
    {

#line 555
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 555
            break;
        }
        if(entry_1 >= count_1)
        {

#line 557
            _S124 = true;

#line 557
        }
        else
        {

#line 557
            _S124 = (first_1 + entry_1) >= _S130;

#line 557
        }

#line 557
        if(_S124)
        {
            break;
        }
        uint index_2 = kernelContext_13->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_2 < _S128)
        {
            Light_0 lamp_2 = kernelContext_13->cyFogSet_0->lights_0[index_2];

#line 564
            thread Light_0 _S132 = lamp_2;

#line 564
            float3 _S133 = fogLampAt_0(&_S132, middle_1, direction_4, length_2, radius_2, _S126, across_1, kernelContext_13);

            float3 arriving_1 = arriving_0 + _S133;
            float reach_0 = length_2 + 16.0 * radius_2;

#line 567
            bool _S134;
            if(*close_0)
            {

#line 568
                _S134 = true;

#line 568
            }
            else
            {

#line 568
                if((lamp_2.kind_0) != 1U)
                {

#line 568
                    _S134 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_0;

#line 568
                }
                else
                {

#line 568
                    _S134 = false;

#line 568
                }

#line 568
            }

#line 568
            *close_0 = _S134;

#line 568
            arriving_0 = arriving_1;

#line 562
        }

#line 555
        entry_1 = entry_1 + 1U;

#line 555
    }

#line 572
    return medium_1->scattering_0 * arriving_0;
}


#line 639
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};


#line 650
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_1, float across_2, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_14)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 657
        float3 _S135 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_1, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_2, &(&sample_2)->close_1, kernelContext_14);

        (&sample_2)->source_0 = (&sample_2)->source_0 + _S135;

#line 657
    }

#line 664
    return sample_2;
}


#line 679
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, float along_3, float step_2, float across_3, KernelContext_0 thread* kernelContext_15)
{
    thread float3 unlit_2;

#line 681
    FogMediumSample_0 _S136 = fogMediumAt_0(frame_2, column_3, along_3, &unlit_2, kernelContext_15);

#line 681
    thread FogMediumSample_0 _S137 = _S136;

#line 681
    FogLitSample_0 _S138 = fogLitBy_0(frame_2, column_3, along_3, step_2, across_3, &_S137, unlit_2, kernelContext_15);

    return _S138;
}


#line 1144
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1144
    thread KernelContext_0 kernelContext_16;

#line 1144
    (&kernelContext_16)->cyFogSet_0 = cyFogSet_1;

#line 1144
    float4 _S139 = fogWord_0(0U, &kernelContext_16);

#line 1144
    float4 _S140 = fogWord_0(1U, &kernelContext_16);

#line 1144
    float4 _S141 = fogWord_0(2U, &kernelContext_16);

#line 1144
    float4 _S142 = fogWord_0(3U, &kernelContext_16);

#line 1144
    float4 _S143 = fogWord_0(4U, &kernelContext_16);

#line 1151
    uint width_0 = uint(_S142.x);
    uint height_0 = uint(_S142.y);
    uint _S144 = uint(_S142.z);
    uint _S145 = id_0.x;

#line 1154
    bool _S146;

#line 1154
    if(_S145 == 0U)
    {

#line 1154
        _S146 = (id_0.y) == 0U;

#line 1154
    }
    else
    {

#line 1154
        _S146 = false;

#line 1154
    }

#line 1154
    uint slice_1;

#line 1154
    if(_S146)
    {

#line 1154
        slice_1 = 0U;

#line 1165
        for(;;)
        {

#line 1165
            if(slice_1 < 6U)
            {
            }
            else
            {

)cy_msl"
    R"cy_msl(#line 1165
                break;
            }
            uint2 _S147 = uint2(slice_1, 0U);

#line 1167
            float4 _S148 = fogWord_0(slice_1, &kernelContext_16);

#line 1167
            (&kernelContext_16)->cyFogSet_0->output_0.write(_S148,_S147);

#line 1165
            slice_1 = slice_1 + 1U;

#line 1165
        }

#line 1154
    }

#line 1171
    if(_S145 >= width_0)
    {

#line 1171
        _S146 = true;

#line 1171
    }
    else
    {

#line 1171
        _S146 = (id_0.y) >= height_0;

#line 1171
    }

#line 1171
    if(_S146)
    {
        return;
    }

#line 1173
    FogColumn_0 _S149 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S139, _S140, _S141, _S142, &kernelContext_16);

#line 1179
    thread FogFrameLight_0 frame_3;

#line 1179
    float4 _S150 = fogWord_0(5U, &kernelContext_16);
    (&frame_3)->eye_0 = _S150.xyz;

#line 1180
    float4 _S151 = fogWord_0(6U, &kernelContext_16);
    (&frame_3)->worldOffset_0 = _S151.xyz;

#line 1181
    float4 _S152 = fogWord_0(8U, &kernelContext_16);
    (&frame_3)->sunIlluminance_0 = _S152.xyz;

#line 1182
    float4 _S153 = fogWord_0(9U, &kernelContext_16);
    (&frame_3)->ambient_0 = _S153.xyz;

#line 1183
    float4 _S154 = fogWord_0(9U, &kernelContext_16);
    (&frame_3)->indirect_0 = (_S154.w) > 0.5;

#line 1184
    float4 _S155 = fogWord_0(8U, &kernelContext_16);
    (&frame_3)->lamps_0 = (_S155.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S140.w / float(width_0);
    uint _S156 = max(uint(_S143.z), 1U);

#line 1202
    float3 _S157 = float3(0.0) ;

#line 1202
    float previous_0 = 0.0;

#line 1202
    slice_1 = 0U;

#line 1202
    float carried_0 = 1.0;

#line 1202
    float3 scattered_2 = _S157;
    for(;;)
    {

#line 1203
        if(slice_1 < _S144)
        {
        }
        else
        {

#line 1203
            break;
        }
        float distance_1 = fogSliceDepth_0(_S142, _S143, slice_1) / _S149.forwardCosine_0;

#line 1212
        float _S158 = max(distance_1 - previous_0, 0.0) / float(_S156);

#line 1212
        uint sub_0 = 0U;

#line 1221
        for(;;)
        {

#line 1221
            if(sub_0 < _S156)
            {
            }
            else
            {

#line 1221
                break;
            }

#line 1232
            float along_4 = previous_0 + (float(sub_0) + 0.5) * _S158;

#line 1232
            thread FogFrameLight_0 _S159 = frame_3;

#line 1232
            thread FogColumn_0 _S160 = _S149;

#line 1232
            FogLitSample_0 _S161 = fogLitAt_0(&_S159, &_S160, along_4, _S158, 0.0, &kernelContext_16);

#line 1248
            float extinction_3 = max(_S161.extinction_2, 0.0) * _S158;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1249
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1251
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S161.extinction_2, 9.99999997475242708e-07);

#line 1251
            }
            else
            {

#line 1251
                integrated_0 = _S158;

#line 1251
            }

            float3 scattered_3 = scattered_2 + _S161.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 1221
            sub_0 = sub_0 + 1U;

#line 1221
            carried_0 = carried_1;

#line 1221
            scattered_2 = scattered_3;

#line 1221
        }

#line 1263
        uint row_0 = 1U + slice_1 * height_0 + id_0.y;
        (&kernelContext_16)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S145, row_0));
        (&kernelContext_16)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_0 + _S145, row_0));

#line 1203
        uint slice_2 = slice_1 + 1U;

#line 1203
        previous_0 = distance_1;

#line 1203
        slice_1 = slice_2;

#line 1203
    }

#line 1268
    return;
}

)cy_msl";

/// volumetric_fog_table.metal, 41701 bytes.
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


#line 130 "src/rendering/fog/shaders/fog_march.slang"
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


#line 130
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 164
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 164
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 605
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

#line 615
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 620
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 619
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 621
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 205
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
#line 584 "src/rendering/fog/shaders/fog_march.slang"
void fogAirStretch_0(float3 direction_2, float nearDistance_0, float farDistance_0, float3 thread* extinction_0, float3 thread* source_0, KernelContext_0 thread* kernelContext_3)
{

#line 585
    float4 device* table_words_3 = kernelContext_3->cyFogSet_0->air_0;

#line 585
    CyAerialPerspective_0 _S26 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(nearDistance_0) );

#line 585
    CyAerialPerspective_0 _S27 = cyAerialPerspectiveAt_0(table_words_3, direction_2 * float3(farDistance_0) );

#line 592
    float3 _S28 = float3(9.99999997475242708e-07) ;

#line 592
    float3 nearT_1 = max(_S26.transmittance_0, _S28);

    float3 added_0 = max(_S27.inScattering_0 - _S26.inScattering_0, float3(0.0) ) / nearT_1;

#line 594
    float3 _S29 = float3(max(farDistance_0 - nearDistance_0, 9.99999997475242708e-07)) ;
    float3 _S30 = - log(max(saturate(_S27.transmittance_0 / nearT_1), _S28)) / _S29;

#line 595
    *extinction_0 = _S30;
    float3 x_1 = _S30 * _S29;
    float _S31 = x_1.x;

#line 597
    float _S32;

#line 597
    if(_S31 < 0.00100000004749745)
    {

#line 597
        _S32 = 1.0 - 0.5 * _S31;

#line 597
    }
    else
    {

#line 597
        _S32 = (1.0 - exp(- _S31)) / _S31;

#line 597
    }
    float _S33 = x_1.y;

#line 598
    float _S34;

#line 598
    if(_S33 < 0.00100000004749745)
    {

#line 598
        _S34 = 1.0 - 0.5 * _S33;

#line 598
    }
    else
    {

#line 598
        _S34 = (1.0 - exp(- _S33)) / _S33;

#line 598
    }
    float _S35 = x_1.z;

#line 599
    float _S36;

#line 599
    if(_S35 < 0.00100000004749745)
    {

#line 599
        _S36 = 1.0 - 0.5 * _S35;

#line 599
    }
    else
    {

#line 599
        _S36 = (1.0 - exp(- _S35)) / _S35;

#line 599
    }
    *source_0 = added_0 / (_S29 * float3(_S32, _S34, _S36));
    return;
}


#line 221
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S37 = q_0.xyz;

#line 223
    float3 t_0 = cross(_S37, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S37, t_0);
}


float fogInsideDistance_0(float shape_6, float3 size_0, float3 local_0)
{
    float _S38 = local_0.x;

#line 230
    float _S39 = local_0.z;

#line 230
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


#line 249 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S44 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S45 = uint3(int3(cell_1));

#line 254
    uint corner_0 = 0U;

#line 254
    float sum_0 = 0.0;

    for(;;)
    {

#line 256
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 256
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S44, _S44, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S45 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 256
        corner_0 = corner_0 + 1U;

#line 256
        sum_0 = sum_1;

#line 256
    }

#line 263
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

#line 274
    uint octave_0 = 0U;

#line 274
    float mixed_0 = 0.0;


    for(;;)
    {

#line 277
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 277
            break;
        }
        uint _S47 = octave_0 + 1U;

#line 279
        float mixed_1 = mixed_0 + fogValueNoise_0(_S46 * float3(float(_S47)) ) * (float(2U - octave_0) / 3.0);

#line 277
        octave_0 = _S47;

#line 277
        mixed_0 = mixed_1;

#line 277
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 212
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_1 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_1 * clamped_1;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_1 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 284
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

#line 317
    (&sample_1)->scattering_0 = _S48;
    (&sample_1)->sunScattering_0 = _S48;
    (&sample_1)->emission_0 = _S48;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 321
    float4 _S49 = fogWord_0(15U, kernelContext_4);

#line 321
    float4 _S50 = fogWord_0(6U, kernelContext_4);

#line 326
    uint _S51 = min(uint(_S50.w), 16U);
    float _S52 = _S49.x;

#line 327
    uint entry_0;

#line 327
    if(_S52 > 0.0)
    {

#line 327
        entry_0 = 0U;

#line 327
    }
    else
    {

#line 327
        entry_0 = 1U;

#line 327
    }

#line 327
    for(;;)
    {

#line 327
        if(entry_0 <= _S51)
        {
        }
        else
        {

#line 327
            break;
        }

#line 333
        thread float4 emission_2 = float4(0.0) ;

#line 333
        float strength_1;

#line 333
        float density_0;

#line 333
        float4 noise_1;

#line 333
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S53 = max(world_1.y - _S49.y, 0.0);

#line 336
            float4 _S54 = fogWord_0(16U, kernelContext_4);

            float _S55 = exp(- _S53 / max(_S49.z, 0.00100000004749745));
            float4 _S56 = float4(_S54.xyz, _S52);
            emission_2.w = _S49.w;
            float _S57 = _S54.w;

#line 341
            float4 _S58 = fogWord_0(17U, kernelContext_4);

#line 341
            strength_1 = _S57;

#line 341
            noise_1 = _S58;

#line 341
            medium_0 = _S56;

#line 341
            density_0 = _S55;

#line 334
        }
        else
        {

#line 346
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 346
            float4 _S59 = fogWord_0(base_0, kernelContext_4);

#line 346
            float4 _S60 = fogWord_0(base_0 + 1U, kernelContext_4);

#line 346
            float4 _S61 = fogWord_0(base_0 + 4U, kernelContext_4);



            float inside_0 = fogInsideDistance_0(_S59.w, _S60.xyz, fogRotate_0(_S61, world_1 - _S59.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 327
                continue;
            }

#line 355
            float _S62 = _S60.w;

#line 355
            if(_S62 <= 0.0)
            {

#line 355
                strength_1 = 1.0;

#line 355
            }
            else
            {

#line 355
                strength_1 = saturate(inside_0 / _S62);

#line 355
            }

#line 355
            float4 _S63 = fogWord_0(base_0 + 2U, kernelContext_4);

#line 355
            float4 _S64 = fogWord_0(base_0 + 3U, kernelContext_4);

            emission_2 = _S64;

#line 357
            float4 _S65 = fogWord_0(base_0 + 5U, kernelContext_4);

#line 357
            float4 _S66 = fogWord_0(base_0 + 6U, kernelContext_4);

#line 355
            float _S67 = strength_1;

#line 355
            strength_1 = _S66.x;

#line 355
            noise_1 = _S65;

#line 355
            medium_0 = _S63;

#line 355
            density_0 = _S67;

#line 334
        }

#line 334
        float density_1;

#line 363
        if(strength_1 > 0.0)
        {

#line 363
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 363
        }
        else
        {

#line 363
            density_1 = density_0;

#line 363
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 327
        entry_0 = entry_0 + 1U;

#line 327
    }

#line 370
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_2, int extent_0, KernelContext_0 thread* kernelContext_5)
{
    int _S68 = extent_0 - int(1);
    int3 _S69 = int3(clamp(texel_2, int2(int(0), int(0)), int2(_S68, _S68)), int(0));

#line 376
    float _S70;

#line 376
    if(reference_0 >= ((kernelContext_5->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S69)).xy), uint(((_S69)).z)).x))
    {

#line 376
        _S70 = 1.0;

#line 376
    }
    else
    {

#line 376
        _S70 = 0.0;

#line 376
    }

#line 376
    return _S70;
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_6)
{

#line 380
    float4 _S71 = fogWord_1(7U, kernelContext_6);

    if((_S71.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 386
    float4 _S72 = fogWord_1(10U, kernelContext_6);
    float _S73 = dot(_S72, p_0);

#line 387
    float4 _S74 = fogWord_1(11U, kernelContext_6);

#line 387
    float _S75 = dot(_S74, p_0);

#line 387
    float4 _S76 = fogWord_1(12U, kernelContext_6);

#line 387
    float _S77 = dot(_S76, p_0);

#line 387
    float4 _S78 = fogWord_1(13U, kernelContext_6);
    float _S79 = dot(_S78, p_0);
    if(_S79 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S73, _S75) / float2(_S79) ;
    float _S80 = uv_0.x;

#line 394
    bool _S81;

#line 394
    if(_S80 < 0.0)
    {

#line 394
        _S81 = true;

#line 394
    }
    else
    {

#line 394
        _S81 = _S80 > 1.0;

#line 394
    }

#line 394
    if(_S81)
    {

#line 394
        _S81 = true;

#line 394
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 394
        _S81 = (uv_0.y) < 0.0;

#line 394
    }

#line 394
    if(_S81)
    {

#line 394
        _S81 = true;

#line 394
    }
    else
    {

#line 394
        _S81 = (uv_0.y) > 1.0;

#line 394
    }

#line 394
    if(_S81)
    {
        return 1.0;
    }

#line 396
    float4 _S82 = fogWord_1(14U, kernelContext_6);


    float reference_1 = _S77 / _S79 + _S82.x;
    float size_1 = _S82.y;
    int extent_1 = int(size_1);
    float2 t_2 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S83 = int2(f_0);
    float2 a_0 = t_2 - f_0;

#line 405
    float _S84 = fogLit_0(reference_1, _S83, extent_1, kernelContext_6);

#line 405
    float _S85 = fogLit_0(reference_1, _S83 + int2(int(1), int(0)), extent_1, kernelContext_6);

    float _S86 = a_0.x;

#line 406
    float top_0 = mix(_S84, _S85, _S86);

#line 406
    float _S87 = fogLit_0(reference_1, _S83 + int2(int(0), int(1)), extent_1, kernelContext_6);

#line 406
    float _S88 = fogLit_0(reference_1, _S83 + int2(int(1), int(1)), extent_1, kernelContext_6);



    return mix(top_0, mix(_S87, _S88, _S86), a_0.y);
}


#line 171
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_7)
{

#line 171
    float4 _S89 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_7);


    return _S89.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_8)
{

#line 177
    float4 _S90 = fogWord_1(212U, kernelContext_8);

#line 177
    float4 _S91 = fogWord_1(213U, kernelContext_8);

#line 182
    float3 _S92 = _S91.xyz;

#line 182
    float3 coordinate_0 = clamp((world_2 - _S90.xyz) / float3(max(_S90.w, 9.99999997475242708e-07)) , float3(0.0) , _S92 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S93 = uint3(lowF_0);

#line 184
    uint3 _S94 = uint3(1U) ;
    uint3 high_0 = min(_S93 + _S94, uint3(_S92) - _S94);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S95 = _S93.x;

#line 187
    uint _S96 = _S93.y;

#line 187
    uint _S97 = _S93.z;

#line 187
    float3 _S98 = fogIndirectPoint_0(uint3(_S95, _S96, _S97), _S91, kernelContext_8);
    uint _S99 = high_0.x;

#line 188
    float3 _S100 = fogIndirectPoint_0(uint3(_S99, _S96, _S97), _S91, kernelContext_8);
    uint _S101 = high_0.y;

#line 189
    float3 _S102 = fogIndirectPoint_0(uint3(_S95, _S101, _S97), _S91, kernelContext_8);

#line 189
    float3 _S103 = fogIndirectPoint_0(uint3(_S99, _S101, _S97), _S91, kernelContext_8);

    uint _S104 = high_0.z;

#line 191
    float3 _S105 = fogIndirectPoint_0(uint3(_S95, _S96, _S104), _S91, kernelContext_8);

#line 191
    float3 _S106 = fogIndirectPoint_0(uint3(_S99, _S96, _S104), _S91, kernelContext_8);

#line 191
    float3 _S107 = fogIndirectPoint_0(uint3(_S95, _S101, _S104), _S91, kernelContext_8);

#line 191
    float3 _S108 = fogIndirectPoint_0(uint3(_S99, _S101, _S104), _S91, kernelContext_8);

#line 191
    float3 _S109 = float3(t_3.x) ;



    float3 x00_0 = _S98 + (_S100 - _S98) * _S109;

    float3 x01_0 = _S105 + (_S106 - _S105) * _S109;

#line 197
    float3 _S110 = float3(t_3.y) ;

    float3 y0_1 = x00_0 + (_S102 + (_S103 - _S102) * _S109 - x00_0) * _S110;

    return y0_1 + (x01_0 + (_S107 + (_S108 - _S107) * _S109 - x01_0) * _S110 - y0_1) * float3(t_3.z) ;
}


#line 627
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


#line 668
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_9)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S111 = point_0 + frame_0->worldOffset_0;

#line 671
    FogMediumSample_0 _S112 = fogSampleMedium_0(_S111, column_1->cosToSun_0, kernelContext_9);

#line 671
    float _S113 = fogShadowVisibility_0(point_0, kernelContext_9);

#line 671
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 673
        float3 _S114 = fogIndirectAt_0(_S111, kernelContext_9);

#line 673
        lit_0 = _S114;

#line 673
    }
    else
    {

#line 673
        lit_0 = frame_0->ambient_0;

#line 673
    }
    *unlit_0 = _S112.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S113)  + _S112.scattering_0 * lit_0 + _S112.emission_0;

    return _S112;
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


#line 415 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_1, uint thread* count_0, KernelContext_0 thread* kernelContext_10)
{

#line 415
    float4 _S115 = fogWord_0(130U, kernelContext_10);

#line 415
    float4 _S116 = fogWord_0(131U, kernelContext_10);

#line 415
    float4 _S117 = fogWord_0(132U, kernelContext_10);

#line 415
    float4 _S118 = fogWord_0(133U, kernelContext_10);

#line 421
    thread ClusterGrid_0 grid_2;
    uint3 _S119 = uint3(_S116.xyz);

#line 422
    (&grid_2)->dimensions_0 = _S119;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S115.z);
    (&grid_2)->nearPlane_0 = _S117.x;
    (&grid_2)->farPlane_0 = _S117.y;
    (&grid_2)->sliceScale_0 = _S117.z;
    (&grid_2)->sliceBias_0 = _S117.w;
    *first_1 = 0U;
    *count_0 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S116.xy), _S119.xy - uint2(1U) );

#line 431
    thread ClusterGrid_0 _S120 = grid_2;

#line 431
    uint _S121 = clusterSliceOf_0(&_S120, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S121);

#line 432
    thread ClusterGrid_0 _S122 = grid_2;

#line 432
    uint _S123 = clusterIndexOf_0(&_S122, coord_1);
    uint header_0 = _S123 * uint(_S115.w);
    if(header_0 >= uint(_S118.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_10->cyFogSet_0->clusterHeaders_0[header_0];
    *first_1 = list_0.x;
    uint _S124 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 440
    *count_0 = _S124;

#line 440
    bool _S125;
    if(_S124 > 0U)
    {

#line 441
        _S125 = (*first_1) < uint(_S118.y);

#line 441
    }
    else
    {

#line 441
        _S125 = false;

)cy_msl"
    R"cy_msl(#line 441
    }

#line 441
    return _S125;
}


#line 496
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 496
    float2 _S126 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S126.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S126.y) / scale_0) / blur_0);
}


#line 483
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_3, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_3);

    float _S127 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S128 = max(length_0, 0.00009999999747379);


    float _S129 = _S127 * _S128;

#line 491
    return atan2(_S129, _S127 * _S127 + (-0.5 * _S128 - along_1) * (0.5 * _S128 - along_1)) / _S129;
}


#line 444
float fogLampLit_0(float reference_2, float2 texel_3, float4 tile_1, KernelContext_0 thread* kernelContext_11)
{

    int3 _S130 = int3(int2(tile_1.xy + clamp(texel_3, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 447
    float _S131;

#line 447
    if(reference_2 >= ((kernelContext_11->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S130)).xy), uint(((_S130)).z)).x))
    {

#line 447
        _S131 = 1.0;

#line 447
    }
    else
    {

#line 447
        _S131 = 0.0;

#line 447
    }

#line 447
    return _S131;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_12)
{

#line 451
    float4 _S132 = fogWord_1(130U, kernelContext_12);

    if(slot_0 >= (min(uint(_S132.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 457
    float4 _S133 = fogWord_1(base_1 + 4U, kernelContext_12);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S133.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 459
    float4 _S134 = fogWord_1(base_1, kernelContext_12);
    float _S135 = dot(_S134, p_1);

#line 460
    float4 _S136 = fogWord_1(base_1 + 1U, kernelContext_12);

#line 460
    float _S137 = dot(_S136, p_1);

#line 460
    float4 _S138 = fogWord_1(base_1 + 2U, kernelContext_12);
    float _S139 = dot(_S138, p_1);

#line 461
    float4 _S140 = fogWord_1(base_1 + 3U, kernelContext_12);

#line 461
    float _S141 = dot(_S140, p_1);
    if(_S141 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S135, _S137) / float2(_S141) ;
    float _S142 = uv_1.x;

#line 467
    bool _S143;

#line 467
    if(_S142 < 0.0)
    {

#line 467
        _S143 = true;

#line 467
    }
    else
    {

#line 467
        _S143 = _S142 > 1.0;

#line 467
    }

#line 467
    if(_S143)
    {

#line 467
        _S143 = true;

#line 467
    }
    else
    {

#line 467
        _S143 = (uv_1.y) < 0.0;

#line 467
    }

#line 467
    if(_S143)
    {

#line 467
        _S143 = true;

#line 467
    }
    else
    {

#line 467
        _S143 = (uv_1.y) > 1.0;

#line 467
    }

#line 467
    if(_S143)
    {
        return 1.0;
    }
    float reference_3 = _S139 / _S141;
    float2 t_4 = uv_1 * float2(_S133.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 474
    float _S144 = fogLampLit_0(reference_3, f_1, _S133, kernelContext_12);

#line 474
    float _S145 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S133, kernelContext_12);

    float _S146 = a_1.x;

#line 475
    float top_1 = mix(_S144, _S145, _S146);

#line 475
    float _S147 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S133, kernelContext_12);

#line 475
    float _S148 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S133, kernelContext_12);



    return mix(top_1, mix(_S147, _S148, _S146), a_1.y);
}


#line 510
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_4, float length_1, float radius_1, float g_2, float across_0, KernelContext_0 thread* kernelContext_13)
{

#line 511
    uint _S149 = lamp_1->kind_0;

    bool _S150 = (lamp_1->kind_0) == 2U;

#line 513
    bool cone_0;

#line 513
    if(_S150)
    {

#line 513
        cone_0 = true;

#line 513
    }
    else
    {

#line 513
        cone_0 = _S149 == 3U;

#line 513
    }

#line 513
    bool _S151;
    if(!cone_0)
    {

#line 514
        _S151 = _S149 != 1U;

#line 514
    }
    else
    {

#line 514
        _S151 = false;

#line 514
    }

#line 514
    if(_S151)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_7 = window_0 * window_0;

#line 523
    float shape_8;
    if(cone_0)
    {

#line 524
        float _S152 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_0 * rsqrt(max(squared_1 + across_0 * across_0, 9.99999993922529029e-09)));



        if(_S150)
        {

#line 528
            shape_8 = _S152 * _S152;

#line 528
        }
        else
        {

#line 528
            shape_8 = _S152;

#line 528
        }

#line 528
        shape_8 = shape_7 * shape_8;

#line 524
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 524
        shape_8 = shape_7;

#line 524
    }

#line 530
    if(shape_8 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S153 = lamp_1->intensity_0 * shape_8 * fogMeanInverseSquare_0(towards_1, direction_4, length_1, radius_1) * fogPhase_0(g_2, dot(direction_4, toLamp_1));

#line 535
    float _S154 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_13);


    return lamp_1->color_0 * float3((_S153 * _S154)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_5, float length_2, float radius_2, float across_1, bool thread* close_0, KernelContext_0 thread* kernelContext_14)
{

    thread uint first_2 = 0U;
    thread uint count_1 = 0U;

#line 546
    float _S155 = medium_1->scattered_0;

#line 546
    bool _S156;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 547
        _S156 = true;

#line 547
    }
    else
    {

#line 547
        bool _S157 = fogLampList_0(ndc_2, viewDepth_2, &first_2, &count_1, kernelContext_14);

#line 547
        _S156 = !_S157;

#line 547
    }

#line 547
    if(_S156)
    {
        return float3(0.0) ;
    }
    float _S158 = medium_1->scatteredAnisotropy_0 / max(_S155, 9.99999971718068537e-10);

#line 551
    float4 _S159 = fogWord_0(130U, kernelContext_14);
    uint _S160 = uint(_S159.x);

#line 552
    float4 _S161 = fogWord_0(133U, kernelContext_14);
    uint _S162 = uint(_S161.y);
    float3 _S163 = float3(0.0) ;

#line 554
    uint entry_1 = 0U;

#line 554
    float3 arriving_0 = _S163;
    for(;;)
    {

#line 555
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 555
            break;
        }
        if(entry_1 >= count_1)
        {

#line 557
            _S156 = true;

#line 557
        }
        else
        {

#line 557
            _S156 = (first_2 + entry_1) >= _S162;

#line 557
        }

#line 557
        if(_S156)
        {
            break;
        }
        uint index_2 = kernelContext_14->cyFogSet_0->clusterIndices_0[first_2 + entry_1];
        if(index_2 < _S160)
        {
            Light_0 lamp_2 = kernelContext_14->cyFogSet_0->lights_0[index_2];

#line 564
            thread Light_0 _S164 = lamp_2;

#line 564
            float3 _S165 = fogLampAt_0(&_S164, middle_1, direction_5, length_2, radius_2, _S158, across_1, kernelContext_14);

            float3 arriving_1 = arriving_0 + _S165;
            float reach_0 = length_2 + 16.0 * radius_2;

#line 567
            bool _S166;
            if(*close_0)
            {

#line 568
                _S166 = true;

#line 568
            }
            else
            {

#line 568
                if((lamp_2.kind_0) != 1U)
                {

#line 568
                    _S166 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_0;

#line 568
                }
                else
                {

#line 568
                    _S166 = false;

#line 568
                }

#line 568
            }

#line 568
            *close_0 = _S166;

#line 568
            arriving_0 = arriving_1;

#line 562
        }

#line 555
        entry_1 = entry_1 + 1U;

#line 555
    }

#line 572
    return medium_1->scattering_0 * arriving_0;
}


#line 639
struct FogLitSample_0
{
    float extinction_3;
    float3 source_1;
    bool close_1;
};


#line 650
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_1, float across_2, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_15)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_3 = medium_2->extinction_1;
    (&sample_2)->source_1 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 657
        float3 _S167 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_1, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_2, &(&sample_2)->close_1, kernelContext_15);

        (&sample_2)->source_1 = (&sample_2)->source_1 + _S167;

#line 657
    }

#line 664
    return sample_2;
}


#line 679
FogLitSample_0 fogLitAt_0(const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, float along_3, float step_2, float across_3, KernelContext_0 thread* kernelContext_16)
{
    thread float3 unlit_2;

#line 681
    FogMediumSample_0 _S168 = fogMediumAt_0(frame_2, column_3, along_3, &unlit_2, kernelContext_16);

#line 681
    thread FogMediumSample_0 _S169 = _S168;

#line 681
    FogLitSample_0 _S170 = fogLitBy_0(frame_2, column_3, along_3, step_2, across_3, &_S169, unlit_2, kernelContext_16);

    return _S170;
}


#line 1144
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1144
    thread KernelContext_0 kernelContext_17;

#line 1144
    (&kernelContext_17)->cyFogSet_0 = cyFogSet_1;

#line 1144
    float4 _S171 = fogWord_0(0U, &kernelContext_17);

#line 1144
    float4 _S172 = fogWord_0(1U, &kernelContext_17);

#line 1144
    float4 _S173 = fogWord_0(2U, &kernelContext_17);

#line 1144
    float4 _S174 = fogWord_0(3U, &kernelContext_17);

#line 1144
    float4 _S175 = fogWord_0(4U, &kernelContext_17);

#line 1151
    uint width_1 = uint(_S174.x);
    uint height_0 = uint(_S174.y);
    uint _S176 = uint(_S174.z);
    uint _S177 = id_0.x;

#line 1154
    bool _S178;

#line 1154
    if(_S177 == 0U)
    {

#line 1154
        _S178 = (id_0.y) == 0U;

#line 1154
    }
    else
    {

#line 1154
        _S178 = false;

#line 1154
    }

#line 1154
    uint slice_4;

#line 1154
    if(_S178)
    {

#line 1154
        slice_4 = 0U;

#line 1159
        for(;;)
        {

#line 1159
            if(slice_4 < 4U)
            {
            }
            else
            {

)cy_msl"
    R"cy_msl(#line 1159
                break;
            }
            float4 device* _S179 = (&kernelContext_17)->cyFogSet_0->table_0+slice_4;

#line 1161
            float4 _S180 = fogWord_0(slice_4, &kernelContext_17);

#line 1161
            *_S179 = _S180;

#line 1159
            slice_4 = slice_4 + 1U;

#line 1159
        }



        *((&kernelContext_17)->cyFogSet_0->table_0+4U) = float4(_S175.x, _S175.y, 1.0, 0.0);

#line 1154
    }

#line 1171
    if(_S177 >= width_1)
    {

#line 1171
        _S178 = true;

#line 1171
    }
    else
    {

#line 1171
        _S178 = (id_0.y) >= height_0;

#line 1171
    }

#line 1171
    if(_S178)
    {
        return;
    }

#line 1173
    FogColumn_0 _S181 = fogColumn_0(float2(id_0.xy) + float2(0.5) , _S171, _S172, _S173, _S174, &kernelContext_17);

#line 1179
    thread FogFrameLight_0 frame_3;

#line 1179
    float4 _S182 = fogWord_0(5U, &kernelContext_17);
    (&frame_3)->eye_0 = _S182.xyz;

#line 1180
    float4 _S183 = fogWord_0(6U, &kernelContext_17);
    (&frame_3)->worldOffset_0 = _S183.xyz;

#line 1181
    float4 _S184 = fogWord_0(8U, &kernelContext_17);
    (&frame_3)->sunIlluminance_0 = _S184.xyz;

#line 1182
    float4 _S185 = fogWord_0(9U, &kernelContext_17);
    (&frame_3)->ambient_0 = _S185.xyz;

#line 1183
    float4 _S186 = fogWord_0(9U, &kernelContext_17);
    (&frame_3)->indirect_0 = (_S186.w) > 0.5;

#line 1184
    float4 _S187 = fogWord_0(8U, &kernelContext_17);
    (&frame_3)->lamps_0 = (_S187.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S172.w / float(width_1);
    uint _S188 = max(uint(_S175.z), 1U);

#line 1197
    bool _S189 = (_S175.w) > 0.5;
    float3 _S190 = float3(1.0) ;



    float3 _S191 = float3(0.0) ;

#line 1202
    float previous_0 = 0.0;

#line 1202
    slice_4 = 0U;

#line 1202
    float3 carried_0 = _S190;

#line 1202
    float3 scattered_2 = _S191;
    for(;;)
    {

#line 1203
        if(slice_4 < _S176)
        {
        }
        else
        {

#line 1203
            break;
        }
        float distance_1 = fogSliceDepth_0(_S174, _S175, slice_4) / _S181.forwardCosine_0;

#line 1212
        float _S192 = max(distance_1 - previous_0, 0.0) / float(_S188);

        thread float3 airExtinction_0 = _S191;
        thread float3 airSource_0 = _S191;
        if(_S189)
        {

#line 1216
            fogAirStretch_0(_S181.direction_1, previous_0, distance_1, &airExtinction_0, &airSource_0, &kernelContext_17);

#line 1216
        }

#line 1216
        uint sub_0 = 0U;

#line 1221
        for(;;)
        {

#line 1221
            if(sub_0 < _S188)
            {
            }
            else
            {

#line 1221
                break;
            }

#line 1232
            float along_4 = previous_0 + (float(sub_0) + 0.5) * _S192;

#line 1232
            thread FogFrameLight_0 _S193 = frame_3;

#line 1232
            thread FogColumn_0 _S194 = _S181;

#line 1232
            FogLitSample_0 _S195 = fogLitAt_0(&_S193, &_S194, along_4, _S192, 0.0, &kernelContext_17);

#line 1237
            float3 extinction3_0 = (float3(max(_S195.extinction_3, 0.0))  + airExtinction_0) * float3(_S192) ;
            float3 transmitted_0 = exp(- extinction3_0);
            float3 sigma_0 = max(float3(_S195.extinction_3)  + airExtinction_0, float3(9.99999997475242708e-07) );

#line 1239
            float _S196;

            if((extinction3_0.x) > 9.99999997475242708e-07)
            {

#line 1241
                _S196 = (1.0 - transmitted_0.x) / sigma_0.x;

#line 1241
            }
            else
            {

#line 1241
                _S196 = _S192;

#line 1241
            }

#line 1241
            float _S197;
            if((extinction3_0.y) > 9.99999997475242708e-07)
            {

#line 1242
                _S197 = (1.0 - transmitted_0.y) / sigma_0.y;

#line 1242
            }
            else
            {

#line 1242
                _S197 = _S192;

#line 1242
            }

#line 1242
            float _S198;
            if((extinction3_0.z) > 9.99999997475242708e-07)
            {

#line 1243
                _S198 = (1.0 - transmitted_0.z) / sigma_0.z;

#line 1243
            }
            else
            {

#line 1243
                _S198 = _S192;

#line 1243
            }
            float3 scattered_3 = scattered_2 + (_S195.source_1 + airSource_0) * float3(_S196, _S197, _S198) * carried_0;
            float3 carried_1 = carried_0 * transmitted_0;

#line 1221
            sub_0 = sub_0 + 1U;

#line 1221
            carried_0 = carried_1;

#line 1221
            scattered_2 = scattered_3;

#line 1221
        }

#line 1260
        uint _S199 = 5U + (slice_4 * height_0 * width_1 + id_0.y * width_1 + _S177) * 2U;

#line 1260
        *((&kernelContext_17)->cyFogSet_0->table_0+_S199) = float4(carried_0, 0.0);
        *((&kernelContext_17)->cyFogSet_0->table_0+(_S199 + 1U)) = float4(scattered_2, 0.0);

#line 1203
        uint slice_5 = slice_4 + 1U;

#line 1203
        previous_0 = distance_1;

#line 1203
        slice_4 = slice_5;

#line 1203
    }

#line 1268
    return;
}

)cy_msl";

/// volumetric_fog_history.metal, 47145 bytes.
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


#line 130 "src/rendering/fog/shaders/fog_march.slang"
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


#line 130
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 164
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 164
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 605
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

#line 615
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 620
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 619
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 621
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 687
float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{

#line 687
    float4 _S4 = fogWord_1(174U + index_2, kernelContext_3);

    return _S4;
}


#line 687
float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{

#line 687
    float4 _S5 = fogWord_1(174U + index_3, kernelContext_4);

    return _S5;
}


#line 205
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}


#line 751
float4 fogKeptProbe_0(int3 froxel_0, int height_0, KernelContext_0 thread* kernelContext_5)
{

    int3 _S7 = int3(froxel_0.x, froxel_0.z * height_0 + froxel_0.y, int(0));

#line 754
    float4 stored_0 = ((kernelContext_5->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((_S7)).xy), uint(((_S7)).z)));
    float3 _S8 = stored_0.xyz;

#line 755
    return float4(_S8 * _S8, stored_0.w);
}


#line 743
float4 fogKeptMean_0(int3 froxel_1, int height_1, KernelContext_0 thread* kernelContext_6)
{

    int3 _S9 = int3(froxel_1.x, froxel_1.z * height_1 + froxel_1.y, int(0));

#line 746
    float4 stored_1 = ((kernelContext_6->cyFogSet_0->previousMean_0).read(vec<uint,2>(((_S9)).xy), uint(((_S9)).z)));
    return stored_1 * stored_1;
}


#line 700
struct FogKept_0
{
    float4 mean_0;
    float3 probe_0;
    float count_0;
};


#line 760
FogKept_0 fogKept_0(uint3 froxel_2, float3 relative_0, float4 shape_2, KernelContext_0 thread* kernelContext_7)
{
    int3 _S10 = int3(froxel_2);

#line 762
    int _S11 = int(shape_2.y);

#line 762
    float4 _S12 = fogKeptProbe_0(_S10, _S11, kernelContext_7);
    thread FogKept_0 kept_0;

#line 763
    float4 _S13 = fogKeptMean_0(_S10, _S11, kernelContext_7);
    (&kept_0)->mean_0 = _S13;
    (&kept_0)->probe_0 = _S12.xyz;
    (&kept_0)->count_0 = _S12.w;
    return kept_0;
}


#line 913
bool fogLampChanged_0(float3 relative_1, float across_0, KernelContext_0 thread* kernelContext_8)
{

#line 913
    float4 _S14 = fogHistoryWord_1(4U, kernelContext_8);

    uint _S15 = min(uint(_S14.w), 16U);

#line 915
    uint index_4 = 0U;
    for(;;)
    {

#line 916
        if(index_4 < _S15)
        {
        }
        else
        {

#line 916
            break;
        }
        uint _S16 = index_4 * 2U;

#line 918
        float4 _S17 = fogHistoryWord_1(6U + _S16, kernelContext_8);

#line 918
        float4 _S18 = fogHistoryWord_1(7U + _S16, kernelContext_8);

        float3 away_0 = relative_1 - _S17.xyz;
        float distance_0 = length(away_0);

#line 921
        bool _S19;
        if(distance_0 <= (_S17.w + across_0))
        {

#line 922
            _S19 = (dot(away_0, _S18.xyz)) >= (distance_0 * _S18.w - across_0);

#line 922
        }
        else
        {

#line 922
            _S19 = false;

#line 922
        }

#line 922
        if(_S19)
        {
            return true;
        }

#line 916
        index_4 = index_4 + 1U;

#line 916
    }

#line 927
    return false;
}


#line 221
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S20 = q_0.xyz;

#line 223
    float3 t_0 = cross(_S20, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S20, t_0);
}


float fogInsideDistance_0(float shape_3, float3 size_0, float3 local_0)
{
    float _S21 = local_0.x;

#line 230
    float _S22 = local_0.z;

#line 230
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


#line 249 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_1 = at_0 - cell_1;
    float3 _S27 = t_1 * t_1 * (float3(3.0)  - float3(2.0)  * t_1);
    uint3 _S28 = uint3(int3(cell_1));

#line 254
    uint corner_0 = 0U;

#line 254
    float sum_0 = 0.0;

    for(;;)
    {

#line 256
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 256
            break;
        }
        uint3 step_0 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, corner_0 >> 2U);
        float3 share_0 = select(float3(1.0)  - _S27, _S27, step_0 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S28 + step_0) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_0.x * share_0.y * share_0.z;

#line 256
        corner_0 = corner_0 + 1U;

#line 256
        sum_0 = sum_1;

#line 256
    }

#line 263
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

#line 274
    uint octave_0 = 0U;

#line 274
    float mixed_0 = 0.0;


    for(;;)
    {

#line 277
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 277
            break;
        }
        uint _S30 = octave_0 + 1U;

#line 279
        float mixed_1 = mixed_0 + fogValueNoise_0(_S29 * float3(float(_S30)) ) * (float(2U - octave_0) / 3.0);

#line 277
        octave_0 = _S30;

#line 277
        mixed_0 = mixed_1;

#line 277
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 212
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 284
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

#line 317
    (&sample_1)->scattering_0 = _S31;
    (&sample_1)->sunScattering_0 = _S31;
    (&sample_1)->emission_0 = _S31;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 321
    float4 _S32 = fogWord_0(15U, kernelContext_9);

#line 321
    float4 _S33 = fogWord_0(6U, kernelContext_9);

#line 326
    uint _S34 = min(uint(_S33.w), 16U);
    float _S35 = _S32.x;

#line 327
    uint entry_0;

#line 327
    if(_S35 > 0.0)
    {

#line 327
        entry_0 = 0U;

#line 327
    }
    else
    {

#line 327
        entry_0 = 1U;

#line 327
    }

#line 327
    for(;;)
    {

#line 327
        if(entry_0 <= _S34)
        {
        }
        else
        {

#line 327
            break;
        }

#line 333
        thread float4 emission_2 = float4(0.0) ;

#line 333
        float strength_1;

#line 333
        float density_0;

#line 333
        float4 noise_1;

#line 333
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S36 = max(world_1.y - _S32.y, 0.0);

#line 336
            float4 _S37 = fogWord_0(16U, kernelContext_9);

            float _S38 = exp(- _S36 / max(_S32.z, 0.00100000004749745));
            float4 _S39 = float4(_S37.xyz, _S35);
            emission_2.w = _S32.w;
            float _S40 = _S37.w;

#line 341
            float4 _S41 = fogWord_0(17U, kernelContext_9);

#line 341
            strength_1 = _S40;

#line 341
            noise_1 = _S41;

#line 341
            medium_0 = _S39;

#line 341
            density_0 = _S38;

#line 334
        }
        else
        {

#line 346
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 346
            float4 _S42 = fogWord_0(base_0, kernelContext_9);

#line 346
            float4 _S43 = fogWord_0(base_0 + 1U, kernelContext_9);

#line 346
            float4 _S44 = fogWord_0(base_0 + 4U, kernelContext_9);



            float inside_0 = fogInsideDistance_0(_S42.w, _S43.xyz, fogRotate_0(_S44, world_1 - _S42.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 327
                continue;
            }

#line 355
            float _S45 = _S43.w;

#line 355
            if(_S45 <= 0.0)
            {

#line 355
                strength_1 = 1.0;

#line 355
            }
            else
            {

#line 355
                strength_1 = saturate(inside_0 / _S45);

#line 355
            }

#line 355
            float4 _S46 = fogWord_0(base_0 + 2U, kernelContext_9);

#line 355
            float4 _S47 = fogWord_0(base_0 + 3U, kernelContext_9);

            emission_2 = _S47;

)cy_msl"
    R"cy_msl(#line 357
            float4 _S48 = fogWord_0(base_0 + 5U, kernelContext_9);

#line 357
            float4 _S49 = fogWord_0(base_0 + 6U, kernelContext_9);

#line 355
            float _S50 = strength_1;

#line 355
            strength_1 = _S49.x;

#line 355
            noise_1 = _S48;

#line 355
            medium_0 = _S46;

#line 355
            density_0 = _S50;

#line 334
        }

#line 334
        float density_1;

#line 363
        if(strength_1 > 0.0)
        {

#line 363
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 363
        }
        else
        {

#line 363
            density_1 = density_0;

#line 363
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 327
        entry_0 = entry_0 + 1U;

#line 327
    }

#line 370
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_10)
{
    int _S51 = extent_0 - int(1);
    int3 _S52 = int3(clamp(texel_0, int2(int(0), int(0)), int2(_S51, _S51)), int(0));

#line 376
    float _S53;

#line 376
    if(reference_0 >= ((kernelContext_10->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S52)).xy), uint(((_S52)).z)).x))
    {

#line 376
        _S53 = 1.0;

#line 376
    }
    else
    {

#line 376
        _S53 = 0.0;

#line 376
    }

#line 376
    return _S53;
}


float fogShadowVisibility_0(float3 relative_2, KernelContext_0 thread* kernelContext_11)
{

#line 380
    float4 _S54 = fogWord_1(7U, kernelContext_11);

    if((_S54.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_2, 1.0);

#line 386
    float4 _S55 = fogWord_1(10U, kernelContext_11);
    float _S56 = dot(_S55, p_0);

#line 387
    float4 _S57 = fogWord_1(11U, kernelContext_11);

#line 387
    float _S58 = dot(_S57, p_0);

#line 387
    float4 _S59 = fogWord_1(12U, kernelContext_11);

#line 387
    float _S60 = dot(_S59, p_0);

#line 387
    float4 _S61 = fogWord_1(13U, kernelContext_11);
    float _S62 = dot(_S61, p_0);
    if(_S62 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S56, _S58) / float2(_S62) ;
    float _S63 = uv_0.x;

#line 394
    bool _S64;

#line 394
    if(_S63 < 0.0)
    {

#line 394
        _S64 = true;

#line 394
    }
    else
    {

#line 394
        _S64 = _S63 > 1.0;

#line 394
    }

#line 394
    if(_S64)
    {

#line 394
        _S64 = true;

#line 394
    }
    else
    {

#line 394
        _S64 = (uv_0.y) < 0.0;

#line 394
    }

#line 394
    if(_S64)
    {

#line 394
        _S64 = true;

#line 394
    }
    else
    {

#line 394
        _S64 = (uv_0.y) > 1.0;

#line 394
    }

#line 394
    if(_S64)
    {
        return 1.0;
    }

#line 396
    float4 _S65 = fogWord_1(14U, kernelContext_11);


    float reference_1 = _S60 / _S62 + _S65.x;
    float size_1 = _S65.y;
    int extent_1 = int(size_1);
    float2 t_2 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_2);
    int2 _S66 = int2(f_0);
    float2 a_0 = t_2 - f_0;

#line 405
    float _S67 = fogLit_0(reference_1, _S66, extent_1, kernelContext_11);

#line 405
    float _S68 = fogLit_0(reference_1, _S66 + int2(int(1), int(0)), extent_1, kernelContext_11);

    float _S69 = a_0.x;

#line 406
    float top_0 = mix(_S67, _S68, _S69);

#line 406
    float _S70 = fogLit_0(reference_1, _S66 + int2(int(0), int(1)), extent_1, kernelContext_11);

#line 406
    float _S71 = fogLit_0(reference_1, _S66 + int2(int(1), int(1)), extent_1, kernelContext_11);



    return mix(top_0, mix(_S70, _S71, _S69), a_0.y);
}


#line 171
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_12)
{

#line 171
    float4 _S72 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_12);


    return _S72.xyz;
}

float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_13)
{

#line 177
    float4 _S73 = fogWord_1(212U, kernelContext_13);

#line 177
    float4 _S74 = fogWord_1(213U, kernelContext_13);

#line 182
    float3 _S75 = _S74.xyz;

#line 182
    float3 coordinate_0 = clamp((world_2 - _S73.xyz) / float3(max(_S73.w, 9.99999997475242708e-07)) , float3(0.0) , _S75 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S76 = uint3(lowF_0);

#line 184
    uint3 _S77 = uint3(1U) ;
    uint3 high_0 = min(_S76 + _S77, uint3(_S75) - _S77);
    float3 t_3 = coordinate_0 - lowF_0;
    uint _S78 = _S76.x;

#line 187
    uint _S79 = _S76.y;

#line 187
    uint _S80 = _S76.z;

#line 187
    float3 _S81 = fogIndirectPoint_0(uint3(_S78, _S79, _S80), _S74, kernelContext_13);
    uint _S82 = high_0.x;

#line 188
    float3 _S83 = fogIndirectPoint_0(uint3(_S82, _S79, _S80), _S74, kernelContext_13);
    uint _S84 = high_0.y;

#line 189
    float3 _S85 = fogIndirectPoint_0(uint3(_S78, _S84, _S80), _S74, kernelContext_13);

#line 189
    float3 _S86 = fogIndirectPoint_0(uint3(_S82, _S84, _S80), _S74, kernelContext_13);

    uint _S87 = high_0.z;

#line 191
    float3 _S88 = fogIndirectPoint_0(uint3(_S78, _S79, _S87), _S74, kernelContext_13);

#line 191
    float3 _S89 = fogIndirectPoint_0(uint3(_S82, _S79, _S87), _S74, kernelContext_13);

#line 191
    float3 _S90 = fogIndirectPoint_0(uint3(_S78, _S84, _S87), _S74, kernelContext_13);

#line 191
    float3 _S91 = fogIndirectPoint_0(uint3(_S82, _S84, _S87), _S74, kernelContext_13);

#line 191
    float3 _S92 = float3(t_3.x) ;



    float3 x00_0 = _S81 + (_S83 - _S81) * _S92;

)cy_msl"
    R"cy_msl(    float3 x01_0 = _S88 + (_S89 - _S88) * _S92;

#line 197
    float3 _S93 = float3(t_3.y) ;

    float3 y0_0 = x00_0 + (_S85 + (_S86 - _S85) * _S92 - x00_0) * _S93;

    return y0_0 + (x01_0 + (_S90 + (_S91 - _S90) * _S92 - x01_0) * _S93 - y0_0) * float3(t_3.z) ;
}


#line 627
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


#line 668
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_14)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S94 = point_0 + frame_0->worldOffset_0;

#line 671
    FogMediumSample_0 _S95 = fogSampleMedium_0(_S94, column_1->cosToSun_0, kernelContext_14);

#line 671
    float _S96 = fogShadowVisibility_0(point_0, kernelContext_14);

#line 671
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 673
        float3 _S97 = fogIndirectAt_0(_S94, kernelContext_14);

#line 673
        lit_0 = _S97;

#line 673
    }
    else
    {

#line 673
        lit_0 = frame_0->ambient_0;

#line 673
    }
    *unlit_0 = _S95.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S96)  + _S95.scattering_0 * lit_0 + _S95.emission_0;

    return _S95;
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


#line 415 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_1, KernelContext_0 thread* kernelContext_15)
{

#line 415
    float4 _S98 = fogWord_0(130U, kernelContext_15);

#line 415
    float4 _S99 = fogWord_0(131U, kernelContext_15);

#line 415
    float4 _S100 = fogWord_0(132U, kernelContext_15);

#line 415
    float4 _S101 = fogWord_0(133U, kernelContext_15);

#line 421
    thread ClusterGrid_0 grid_2;
    uint3 _S102 = uint3(_S99.xyz);

#line 422
    (&grid_2)->dimensions_0 = _S102;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S98.z);
    (&grid_2)->nearPlane_0 = _S100.x;
    (&grid_2)->farPlane_0 = _S100.y;
    (&grid_2)->sliceScale_0 = _S100.z;
    (&grid_2)->sliceBias_0 = _S100.w;
    *first_0 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S99.xy), _S102.xy - uint2(1U) );

#line 431
    thread ClusterGrid_0 _S103 = grid_2;

#line 431
    uint _S104 = clusterSliceOf_0(&_S103, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S104);

#line 432
    thread ClusterGrid_0 _S105 = grid_2;

#line 432
    uint _S106 = clusterIndexOf_0(&_S105, coord_1);
    uint header_0 = _S106 * uint(_S98.w);
    if(header_0 >= uint(_S101.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_15->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S107 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 440
    *count_1 = _S107;

#line 440
    bool _S108;
    if(_S107 > 0U)
    {

#line 441
        _S108 = (*first_0) < uint(_S101.y);

#line 441
    }
    else
    {

#line 441
        _S108 = false;

#line 441
    }

#line 441
    return _S108;
}


#line 496
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 496
    float2 _S109 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S109.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S109.y) / scale_0) / blur_0);
}


#line 483
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);

    float _S110 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S111 = max(length_0, 0.00009999999747379);


    float _S112 = _S110 * _S111;

#line 491
    return atan2(_S112, _S110 * _S110 + (-0.5 * _S111 - along_1) * (0.5 * _S111 - along_1)) / _S112;
}


#line 444
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_16)
{

    int3 _S113 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 447
    float _S114;

#line 447
    if(reference_2 >= ((kernelContext_16->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S113)).xy), uint(((_S113)).z)).x))
    {

#line 447
        _S114 = 1.0;

#line 447
    }
    else
    {

#line 447
        _S114 = 0.0;

#line 447
    }

#line 447
    return _S114;
}


float fogLampVisibility_0(uint slot_0, float3 relative_3, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_17)
{

#line 451
    float4 _S115 = fogWord_1(130U, kernelContext_17);

    if(slot_0 >= (min(uint(_S115.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 457
    float4 _S116 = fogWord_1(base_1 + 4U, kernelContext_17);

    float4 p_1 = float4(relative_3 + toLamp_0 * float3((_S116.w / max(distance_1, 0.00009999999747379))) , 1.0);

#line 459
    float4 _S117 = fogWord_1(base_1, kernelContext_17);
    float _S118 = dot(_S117, p_1);

#line 460
    float4 _S119 = fogWord_1(base_1 + 1U, kernelContext_17);

#line 460
    float _S120 = dot(_S119, p_1);

#line 460
    float4 _S121 = fogWord_1(base_1 + 2U, kernelContext_17);
    float _S122 = dot(_S121, p_1);

#line 461
    float4 _S123 = fogWord_1(base_1 + 3U, kernelContext_17);

#line 461
    float _S124 = dot(_S123, p_1);
    if(_S124 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S118, _S120) / float2(_S124) ;
    float _S125 = uv_1.x;

#line 467
    bool _S126;

#line 467
    if(_S125 < 0.0)
    {

#line 467
        _S126 = true;

#line 467
    }
    else
    {

#line 467
        _S126 = _S125 > 1.0;

#line 467
    }

#line 467
    if(_S126)
    {

)cy_msl"
    R"cy_msl(#line 467
        _S126 = true;

#line 467
    }
    else
    {

#line 467
        _S126 = (uv_1.y) < 0.0;

#line 467
    }

#line 467
    if(_S126)
    {

#line 467
        _S126 = true;

#line 467
    }
    else
    {

#line 467
        _S126 = (uv_1.y) > 1.0;

#line 467
    }

#line 467
    if(_S126)
    {
        return 1.0;
    }
    float reference_3 = _S122 / _S124;
    float2 t_4 = uv_1 * float2(_S116.z)  - float2(0.5) ;
    float2 f_1 = floor(t_4);
    float2 a_1 = t_4 - f_1;

#line 474
    float _S127 = fogLampLit_0(reference_3, f_1, _S116, kernelContext_17);

#line 474
    float _S128 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S116, kernelContext_17);

    float _S129 = a_1.x;

#line 475
    float top_1 = mix(_S127, _S128, _S129);

#line 475
    float _S130 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S116, kernelContext_17);

#line 475
    float _S131 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S116, kernelContext_17);



    return mix(top_1, mix(_S130, _S131, _S129), a_1.y);
}


#line 510
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_18)
{

#line 511
    uint _S132 = lamp_1->kind_0;

    bool _S133 = (lamp_1->kind_0) == 2U;

#line 513
    bool cone_0;

#line 513
    if(_S133)
    {

#line 513
        cone_0 = true;

#line 513
    }
    else
    {

#line 513
        cone_0 = _S132 == 3U;

#line 513
    }

#line 513
    bool _S134;
    if(!cone_0)
    {

#line 514
        _S134 = _S132 != 1U;

#line 514
    }
    else
    {

#line 514
        _S134 = false;

#line 514
    }

#line 514
    if(_S134)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_4 = window_0 * window_0;

#line 523
    float shape_5;
    if(cone_0)
    {

#line 524
        float _S135 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));



        if(_S133)
        {

#line 528
            shape_5 = _S135 * _S135;

#line 528
        }
        else
        {

#line 528
            shape_5 = _S135;

#line 528
        }

#line 528
        shape_5 = shape_4 * shape_5;

#line 524
    }
    else
    {

#line 524
        shape_5 = shape_4;

#line 524
    }

#line 530
    if(shape_5 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S136 = lamp_1->intensity_0 * shape_5 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 535
    float _S137 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_18);


    return lamp_1->color_0 * float3((_S136 * _S137)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, bool thread* close_0, KernelContext_0 thread* kernelContext_19)
{

    thread uint first_1 = 0U;
    thread uint count_2 = 0U;

#line 546
    float _S138 = medium_1->scattered_0;

#line 546
    bool _S139;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 547
        _S139 = true;

#line 547
    }
    else
    {

#line 547
        bool _S140 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_2, kernelContext_19);

#line 547
        _S139 = !_S140;

#line 547
    }

#line 547
    if(_S139)
    {
        return float3(0.0) ;
    }
    float _S141 = medium_1->scatteredAnisotropy_0 / max(_S138, 9.99999971718068537e-10);

#line 551
    float4 _S142 = fogWord_0(130U, kernelContext_19);
    uint _S143 = uint(_S142.x);

#line 552
    float4 _S144 = fogWord_0(133U, kernelContext_19);
    uint _S145 = uint(_S144.y);
    float3 _S146 = float3(0.0) ;

#line 554
    uint entry_1 = 0U;

#line 554
    float3 arriving_0 = _S146;
    for(;;)
    {

#line 555
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 555
            break;
        }
        if(entry_1 >= count_2)
        {

#line 557
            _S139 = true;

#line 557
        }
        else
        {

#line 557
            _S139 = (first_1 + entry_1) >= _S145;

#line 557
        }

#line 557
        if(_S139)
        {
            break;
        }
        uint index_5 = kernelContext_19->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_5 < _S143)
        {
            Light_0 lamp_2 = kernelContext_19->cyFogSet_0->lights_0[index_5];

#line 564
            thread Light_0 _S147 = lamp_2;

#line 564
            float3 _S148 = fogLampAt_0(&_S147, middle_1, direction_4, length_2, radius_2, _S141, across_2, kernelContext_19);

            float3 arriving_1 = arriving_0 + _S148;
            float reach_0 = length_2 + 16.0 * radius_2;

#line 567
            bool _S149;
            if(*close_0)
            {

#line 568
                _S149 = true;

#line 568
            }
            else
            {

#line 568
                if((lamp_2.kind_0) != 1U)
                {

)cy_msl"
    R"cy_msl(#line 568
                    _S149 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_0;

#line 568
                }
                else
                {

#line 568
                    _S149 = false;

#line 568
                }

#line 568
            }

#line 568
            *close_0 = _S149;

#line 568
            arriving_0 = arriving_1;

#line 562
        }

#line 555
        entry_1 = entry_1 + 1U;

#line 555
    }

#line 572
    return medium_1->scattering_0 * arriving_0;
}


#line 639
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};


#line 650
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_1, float across_3, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_20)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 657
        float3 _S150 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_1, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_3, &(&sample_2)->close_1, kernelContext_20);

        (&sample_2)->source_0 = (&sample_2)->source_0 + _S150;

#line 657
    }

#line 664
    return sample_2;
}


#line 693
float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{

    float _S151 = 0.5 * sample_3->source_0.y;

#line 696
    return float3(sample_3->source_0.x + _S151, sample_3->source_0.z + _S151, sample_3->extinction_2);
}


#line 891
float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);

#line 897
    bool _S152;
    if(ratio_0 >= 0.25)
    {

#line 898
        _S152 = ratio_0 <= 4.0;

#line 898
    }
    else
    {

#line 898
        _S152 = false;

#line 898
    }

#line 898
    float _S153;

#line 898
    if(_S152)
    {

#line 898
        _S153 = ratio_0;

#line 898
    }
    else
    {

#line 898
        _S153 = 0.0;

#line 898
    }

#line 898
    return _S153;
}


#line 855
float fogHistoryChange_0(float2 now_1, float2 before_1)
{
    float2 change_0 = abs(now_1 - before_1) / max(max(now_1, before_1), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}


#line 902
float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {

#line 904
        float _S154;

        if(still_0)
        {

#line 906
            _S154 = 256.0;

#line 906
        }
        else
        {

#line 906
            _S154 = 10.0;

#line 906
        }

#line 906
        return _S154;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 10.0);
}


#line 955
FogLitSample_0 fogResolve_0(uint3 froxel_3, const FogFrameLight_0 thread* frame_2, const FogColumn_0 thread* column_3, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_6, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_21)
{
    float at_1;

#line 957
    float over_0;


    float _S155 = max(farDepth_0 - nearDepth_0, 0.0);

#line 960
    float length_3 = _S155 / column_3->forwardCosine_0;
    float start_0 = nearDepth_0 / column_3->forwardCosine_0;
    float _S156 = 0.5 * length_3;

#line 962
    float middle_2 = start_0 + _S156;
    float width_0 = middle_2 * frame_2->froxelHalfWidth_0;

#line 963
    float3 _S157 = frame_2->eye_0;

#line 963
    float3 _S158 = column_3->direction_1;

#line 963
    FogKept_0 _S159 = fogKept_0(froxel_3, frame_2->eye_0 + column_3->direction_1 * float3((middleDepth_0 / column_3->forwardCosine_0)) , shape_6, kernelContext_21);

    thread FogKept_0 kept_1 = _S159;

#line 965
    bool _S160 = fogLampChanged_0(_S157 + _S158 * float3(middle_2) , width_0 + _S156, kernelContext_21);

#line 965
    bool some_0;

#line 970
    if(((&kept_1)->count_0) > 0.0)
    {

#line 970
        some_0 = !_S160;

#line 970
    }
    else
    {

#line 970
        some_0 = false;

#line 970
    }

#line 970
    float4 _S161 = fogHistoryWord_0(4U, kernelContext_21);
    float3 _S162 = _S161.xyz;

#line 978
    float4 _S163 = float4(0.0) ;

#line 978
    uint samples_0;


    if(some_0)
    {

#line 981
        samples_0 = 1U;

#line 981
    }
    else
    {

#line 981
        samples_0 = steps_0;

#line 981
    }

#line 995
    float3 _S164 = float3(0.0) ;

#line 995
    thread float3 unlit_2 = _S164;

#line 995
    FogMediumSample_0 medium_3;

#line 995
    FogLitSample_0 probe_1;

#line 995
    uint last_0 = samples_0;

#line 995
    bool close_2 = false;

#line 995
    uint index_6 = 0U;

#line 995
    float4 mean_1 = _S163;

    for(;;)
    {

#line 997
        if(index_6 <= last_0)
        {
        }
        else
        {

#line 997
            break;
        }

#line 1004
        float _S165 = max(width_0, _S156);

#line 1004
        float across_4;

)cy_msl"
    R"cy_msl(#line 1004
        FogColumn_0 along_3;
        if(index_6 > 0U)
        {
            float order_0 = float(index_6 - 1U);

            float _S166 = float(samples_0);

#line 1009
            float over_1 = length_3 / _S166;
            float _S167 = start_0 + (order_0 + 0.5) * over_1;
            if(close_2)
            {


                float3 place_0 = fract(_S162 + float3(order_0)  * float3(0.81917250156402588, 0.67104357481002808, 0.54970049858093262));
                float2 _S168 = float2(froxel_3.xy) + place_0.xy;

#line 1016
                float4 _S169 = fogWord_0(0U, kernelContext_21);

#line 1016
                float4 _S170 = fogWord_0(1U, kernelContext_21);

#line 1016
                float4 _S171 = fogWord_0(2U, kernelContext_21);

#line 1016
                FogColumn_0 _S172 = fogColumn_0(_S168, _S169, _S170, _S171, shape_6, kernelContext_21);

                float whole_0 = _S155 / _S172.forwardCosine_0;
                float _S173 = nearDepth_0 / _S172.forwardCosine_0 + place_0.z * whole_0;
                float _S174 = whole_0 / _S166;

#line 1020
                along_3 = _S172;

#line 1020
                at_1 = _S173;

#line 1020
                over_0 = _S174;

#line 1011
            }
            else
            {

#line 1022
                if(some_0)
                {

                    float whole_1 = _S155 / moved_1->forwardCosine_0;
                    float _S175 = nearDepth_0 / moved_1->forwardCosine_0 + (order_0 + _S162.z) * whole_1 / _S166;

                    float _S176 = whole_1 / float(steps_0);

#line 1028
                    along_3 = *moved_1;

#line 1028
                    at_1 = _S175;

#line 1028
                    over_0 = _S176;

#line 1022
                }
                else
                {

#line 1022
                    along_3 = *column_3;

#line 1022
                    at_1 = _S167;

#line 1022
                    over_0 = over_1;

#line 1022
                }

#line 1011
            }

#line 1011
            across_4 = width_0;

#line 1005
        }
        else
        {

#line 1005
            along_3 = *column_3;

#line 1005
            at_1 = middle_2;

#line 1005
            over_0 = length_3;

#line 1005
            across_4 = _S165;

#line 1005
        }

#line 1005
        bool _S177;

#line 1042
        if(!close_2)
        {

#line 1042
            _S177 = true;

#line 1042
        }
        else
        {

#line 1042
            _S177 = index_6 > samples_0;

#line 1042
        }

#line 1042
        if(_S177)
        {

#line 1042
            thread FogColumn_0 _S178 = along_3;

#line 1042
            FogMediumSample_0 _S179 = fogMediumAt_0(frame_2, &_S178, at_1, &unlit_2, kernelContext_21);

#line 1042
            medium_3 = _S179;

#line 1042
        }

#line 1042
        thread FogColumn_0 _S180 = along_3;

#line 1042
        thread FogMediumSample_0 _S181 = medium_3;

#line 1042
        FogLitSample_0 _S182 = fogLitBy_0(frame_2, &_S180, at_1, over_0, across_4, &_S181, unlit_2, kernelContext_21);

#line 1047
        if(index_6 == 0U)
        {

#line 1047
            uint samples_1;



            if(_S182.close_1)
            {

#line 1051
                samples_1 = 18U;

#line 1051
            }
            else
            {

#line 1051
                samples_1 = samples_0;

#line 1051
            }

#line 1051
            last_0 = samples_1;

#line 1051
            samples_0 = samples_1;

#line 1051
            close_2 = _S182.close_1;

#line 1051
            probe_1 = _S182;

#line 1047
        }
        else
        {

#line 1047
            mean_1 = mean_1 + float4(_S182.source_0, _S182.extinction_2) / float4(float(samples_0)) ;

#line 1047
        }

#line 997
        index_6 = index_6 + 1U;

#line 997
    }

#line 997
    thread FogLitSample_0 _S183 = probe_1;

#line 997
    float3 _S184 = fogProbeOf_0(&_S183);

#line 1083
    if(_S160)
    {

#line 1083
        at_1 = 1.0;

#line 1083
    }
    else
    {

#line 1083
        at_1 = 0.0;

#line 1083
    }

#line 1083
    float3 probed_0;
    if(some_0)
    {

        float3 before_2 = (&kept_1)->probe_0;

#line 1100
        float _S185 = fogHistoryThicker_0(_S184.z, (&kept_1)->probe_0.z);
        (&kept_1)->mean_0 = (&kept_1)->mean_0 * float4(_S185) ;


        if(_S185 <= 0.0)
        {

#line 1104
            at_1 = 1.0;

#line 1104
        }
        else
        {

#line 1104
            at_1 = fogHistoryChange_0(_S184.xy, before_2.xy * float2(_S185) );

#line 1104
        }

#line 1114
        float _S186 = max(at_1, *nearer_0);

        float gone_0 = saturate((_S186 - 0.02999999932944775) / 0.11999999731779099);


        float _S187 = fogHistoryFrames_0(_S186, true);

#line 1119
        float4 _S188 = fogHistoryWord_0(5U, kernelContext_21);

        float _S189 = min((&kept_1)->count_0, min(_S187, _S188.z) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S190 = mix(mix((&kept_1)->mean_0, mean_1, float4((1.0 / _S189)) ), float4(probe_1.source_0, probe_1.extinction_2), float4(gone_0) );

        if(_S185 == 1.0)
        {

#line 1124
            some_0 = _S186 <= 0.00150000001303852;

#line 1124
        }
        else
        {

#line 1124
            some_0 = false;

#line 1124
        }

#line 1124
        if(some_0)
        {

#line 1124
            probed_0 = (&kept_1)->probe_0;

)cy_msl"
    R"cy_msl(#line 1124
        }
        else
        {

#line 1124
            probed_0 = _S184;

#line 1124
        }

#line 1124
        over_0 = _S189;

#line 1124
        mean_1 = _S190;

#line 1084
    }
    else
    {

#line 1084
        probed_0 = _S184;

#line 1084
        over_0 = 1.0;

#line 1084
    }

#line 1130
    *nearer_0 = at_1;
    uint2 texel_2 = uint2(froxel_3.x, froxel_3.z * uint(shape_6.y) + froxel_3.y);
    kernelContext_21->cyFogSet_0->nextMean_0.write(sqrt(max(mean_1, _S163)),texel_2);
    kernelContext_21->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(probed_0, _S164)), over_0),texel_2);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_1.xyz;
    (&resolved_0)->extinction_2 = mean_1.w;
    (&resolved_0)->close_1 = close_2;
    return resolved_0;
}




[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1144
    thread KernelContext_0 kernelContext_22;

#line 1144
    (&kernelContext_22)->cyFogSet_0 = cyFogSet_1;

#line 1144
    float4 _S191 = fogWord_0(0U, &kernelContext_22);

#line 1144
    float4 _S192 = fogWord_0(1U, &kernelContext_22);

#line 1144
    float4 _S193 = fogWord_0(2U, &kernelContext_22);

#line 1144
    float4 _S194 = fogWord_0(3U, &kernelContext_22);

#line 1144
    float4 _S195 = fogWord_0(4U, &kernelContext_22);

#line 1151
    uint width_1 = uint(_S194.x);
    uint height_2 = uint(_S194.y);
    float _S196 = _S194.z;

#line 1153
    uint _S197 = uint(_S196);
    uint _S198 = id_0.x;

#line 1154
    bool _S199;

#line 1154
    if(_S198 == 0U)
    {

#line 1154
        _S199 = (id_0.y) == 0U;

#line 1154
    }
    else
    {

#line 1154
        _S199 = false;

#line 1154
    }

#line 1154
    uint slice_1;

#line 1154
    if(_S199)
    {

#line 1154
        slice_1 = 0U;

#line 1165
        for(;;)
        {

#line 1165
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 1165
                break;
            }
            uint2 _S200 = uint2(slice_1, 0U);

#line 1167
            float4 _S201 = fogWord_0(slice_1, &kernelContext_22);

#line 1167
            (&kernelContext_22)->cyFogSet_0->output_0.write(_S201,_S200);

#line 1165
            slice_1 = slice_1 + 1U;

#line 1165
        }

#line 1154
    }

#line 1171
    if(_S198 >= width_1)
    {

#line 1171
        _S199 = true;

#line 1171
    }
    else
    {

#line 1171
        _S199 = (id_0.y) >= height_2;

#line 1171
    }

#line 1171
    if(_S199)
    {
        return;
    }

    uint2 _S202 = id_0.xy;

#line 1176
    float2 _S203 = float2(_S202);

#line 1176
    FogColumn_0 _S204 = fogColumn_0(_S203 + float2(0.5) , _S191, _S192, _S193, _S194, &kernelContext_22);


    thread FogFrameLight_0 frame_3;

#line 1179
    float4 _S205 = fogWord_0(5U, &kernelContext_22);
    (&frame_3)->eye_0 = _S205.xyz;

#line 1180
    float4 _S206 = fogWord_0(6U, &kernelContext_22);
    (&frame_3)->worldOffset_0 = _S206.xyz;

#line 1181
    float4 _S207 = fogWord_0(8U, &kernelContext_22);
    (&frame_3)->sunIlluminance_0 = _S207.xyz;

#line 1182
    float4 _S208 = fogWord_0(9U, &kernelContext_22);
    (&frame_3)->ambient_0 = _S208.xyz;

#line 1183
    float4 _S209 = fogWord_0(9U, &kernelContext_22);
    (&frame_3)->indirect_0 = (_S209.w) > 0.5;

#line 1184
    float4 _S210 = fogWord_0(8U, &kernelContext_22);
    (&frame_3)->lamps_0 = (_S210.w) > 0.5;
    (&frame_3)->froxelHalfWidth_0 = _S192.w / float(width_1);
    uint _S211 = max(uint(_S195.z), 1U);

#line 1187
    float4 _S212 = fogHistoryWord_0(4U, &kernelContext_22);

#line 1187
    FogColumn_0 _S213 = fogColumn_0(_S203 + _S212.xy, _S191, _S192, _S193, _S194, &kernelContext_22);



    thread float nearer_1 = 0.0;

#line 1202
    float3 _S214 = float3(0.0) ;

#line 1202
    float previous_0 = 0.0;

#line 1202
    float nearDepth_1 = 0.0;

#line 1202
    slice_1 = 0U;

#line 1202
    float carried_0 = 1.0;

#line 1202
    float3 scattered_2 = _S214;
    for(;;)
    {

#line 1203
        if(slice_1 < _S197)
        {
        }
        else
        {

#line 1203
            break;
        }
        float _S215 = fogSliceDepth_0(_S194, _S195, slice_1);

#line 1205
        float distance_2 = _S215 / _S204.forwardCosine_0;

#line 1212
        float _S216 = max(distance_2 - previous_0, 0.0);

#line 1212
        uint sub_0 = 0U;

#line 1221
        for(;;)
        {

#line 1221
            if(sub_0 < 1U)
            {
            }
            else
            {

#line 1221
                break;
            }



            float middleDepth_1 = mix(_S195.x, _S195.y, pow((float(slice_1) + 0.5) / _S196, max(_S194.w, 1.0)));

            uint3 _S217 = uint3(_S202, slice_1);

#line 1228
            thread FogFrameLight_0 _S218 = frame_3;

#line 1228
            thread FogColumn_0 _S219 = _S204;

#line 1228
            thread FogColumn_0 _S220 = _S213;

#line 1228
            FogLitSample_0 _S221 = fogResolve_0(_S217, &_S218, &_S219, &_S220, nearDepth_1, _S215, middleDepth_1, _S194, _S211, &nearer_1, &kernelContext_22);

#line 1248
            float extinction_3 = max(_S221.extinction_2, 0.0) * _S216;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1249
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1251
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S221.extinction_2, 9.99999997475242708e-07);

#line 1251
            }
            else
            {

)cy_msl"
    R"cy_msl(#line 1251
                integrated_0 = _S216;

#line 1251
            }

            float3 scattered_3 = scattered_2 + _S221.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 1221
            uint sub_1 = sub_0 + 1U;

#line 1221
            nearDepth_1 = _S215;

#line 1221
            sub_0 = sub_1;

#line 1221
            carried_0 = carried_1;

#line 1221
            scattered_2 = scattered_3;

#line 1221
        }

#line 1263
        uint row_0 = 1U + slice_1 * height_2 + id_0.y;
        (&kernelContext_22)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S198, row_0));
        (&kernelContext_22)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S198, row_0));

#line 1203
        uint slice_2 = slice_1 + 1U;

#line 1203
        previous_0 = distance_2;

#line 1203
        slice_1 = slice_2;

#line 1203
    }

#line 1268
    return;
}

)cy_msl";

/// volumetric_fog_moving.metal, 62713 bytes.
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


#line 130 "src/rendering/fog/shaders/fog_march.slang"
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


#line 130
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 164
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 164
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 605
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

#line 615
    thread FogColumn_0 column_0;


    (&column_0)->ndc_0 = float2(ndcX_0, ndcY_0);

    float3 _S1 = forward_0.xyz;

#line 620
    float3 _S2 = normalize(_S1 + right_0.xyz * float3((ndcX_0 * right_0.w))  + up_0.xyz * float3((ndcY_0 * up_0.w)) );

#line 619
    (&column_0)->direction_1 = _S2;

    (&column_0)->forwardCosine_0 = max(dot(_S2, _S1), 0.00100000004749745);

#line 621
    float4 _S3 = fogWord_0(7U, kernelContext_2);
    (&column_0)->cosToSun_0 = dot(_S2, _S3.xyz);
    return column_0;
}


#line 687
float4 fogHistoryWord_0(uint index_2, KernelContext_0 thread* kernelContext_3)
{

#line 687
    float4 _S4 = fogWord_1(174U + index_2, kernelContext_3);

    return _S4;
}


#line 687
float4 fogHistoryWord_1(uint index_3, KernelContext_0 thread* kernelContext_4)
{

#line 687
    float4 _S5 = fogWord_1(174U + index_3, kernelContext_4);

    return _S5;
}


#line 205
float fogSliceDepth_0(float4 shape_1, float4 planes_0, uint slice_0)
{
    float _S6 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S6) / _S6, max(shape_1.w, 1.0)));
}


#line 719
bool fogHistoryCoordinate_0(float3 relative_0, float4 shape_2, float3 thread* coordinate_0, KernelContext_0 thread* kernelContext_5)
{

#line 719
    float4 _S7 = fogHistoryWord_1(0U, kernelContext_5);

#line 719
    float4 _S8 = fogHistoryWord_1(1U, kernelContext_5);

#line 719
    float4 _S9 = fogHistoryWord_1(2U, kernelContext_5);

#line 719
    float4 _S10 = fogHistoryWord_1(5U, kernelContext_5);

#line 719
    float4 _S11 = fogHistoryWord_1(3U, kernelContext_5);

#line 725
    float3 offset_0 = relative_0 + _S11.xyz;
    float depth_0 = dot(offset_0, _S7.xyz);
    float3 _S12 = float3(0.0) ;

#line 727
    *coordinate_0 = _S12;
    float _S13 = _S10.x;

#line 728
    bool _S14;

#line 728
    if(depth_0 <= _S13)
    {

#line 728
        _S14 = true;

#line 728
    }
    else
    {

#line 728
        _S14 = depth_0 >= (_S10.y);

#line 728
    }

#line 728
    if(_S14)
    {
        return false;
    }
    float _S15 = dot(offset_0, _S8.xyz) / (depth_0 * _S8.w) * 0.5 + 0.5;
    float _S16 = dot(offset_0, _S9.xyz) / (depth_0 * _S9.w) * 0.5 + 0.5;

#line 732
    float2 uv_0 = float2(_S15, _S16);

    if(_S15 < 0.0)
    {

#line 734
        _S14 = true;

#line 734
    }
    else
    {

#line 734
        _S14 = _S15 > 1.0;

#line 734
    }

#line 734
    if(_S14)
    {

#line 734
        _S14 = true;

#line 734
    }
    else
    {

#line 734
        _S14 = _S16 < 0.0;

#line 734
    }

#line 734
    if(_S14)
    {

#line 734
        _S14 = true;

#line 734
    }
    else
    {

#line 734
        _S14 = _S16 > 1.0;

#line 734
    }

#line 734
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

#line 746
    float4 stored_0 = ((kernelContext_6->cyFogSet_0->previousMean_0).read(vec<uint,2>(((_S17)).xy), uint(((_S17)).z)));
    return stored_0 * stored_0;
}


float4 fogKeptProbe_0(int3 froxel_1, int height_1, KernelContext_0 thread* kernelContext_7)
{

    int3 _S18 = int3(froxel_1.x, froxel_1.z * height_1 + froxel_1.y, int(0));

#line 754
    float4 stored_1 = ((kernelContext_7->cyFogSet_0->previousProbe_0).read(vec<uint,2>(((_S18)).xy), uint(((_S18)).z)));
    float3 _S19 = stored_1.xyz;

#line 755
    return float4(_S19 * _S19, stored_1.w);
}


#line 774
float4 fogKeptBent_0(const array<float4, int(8)> thread* near_0, int3 low_0, float3 t_0, int3 size_0, KernelContext_0 thread* kernelContext_8)
{
    float3 _S20 = float3(1.0)  - t_0;

#line 776
    float3 _S21 = float3(0.5)  * t_0 * _S20;
    float4 _S22 = float4(0.0) ;

#line 777
    uint corner_0 = 0U;

#line 777
    float4 bent_0 = _S22;
    for(;;)
    {

#line 778
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 778
            break;
        }
        int3 side_0 = int3(int(corner_0 & 1U), int((corner_0 >> 1U) & 1U), int(corner_0 >> 2U));
        float3 _S23 = mix(_S20, t_0, float3(side_0));

)cy_msl"
    R"cy_msl(#line 781
        uint axis_0 = 0U;
        for(;;)
        {

#line 782
            if(axis_0 < 3U)
            {
            }
            else
            {

#line 782
                break;
            }
            thread int3 place_0 = low_0 + side_0;

#line 784
            int _S24;
            if((side_0[axis_0]) == int(1))
            {

#line 785
                _S24 = int(1);

#line 785
            }
            else
            {

#line 785
                _S24 = int(-1);

#line 785
            }

#line 785
            place_0[axis_0] = place_0[axis_0] + _S24;

#line 785
            float4 _S25 = fogKeptMean_0(clamp(place_0, int3(int(0)) , size_0 - int3(int(1)) ), size_0.y, kernelContext_8);

            float4 bent_1 = bent_0 + (_S25 - float4(2.0)  * (*near_0)[corner_0] + (*near_0)[corner_0 ^ (1U << axis_0)]) * float4((_S23.x * _S23.y * _S23.z * _S21[axis_0])) ;

#line 782
            axis_0 = axis_0 + 1U;

#line 782
            bent_0 = bent_1;

#line 782
        }

#line 778
        corner_0 = corner_0 + 1U;

#line 778
    }

#line 791
    return bent_0;
}


#line 700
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


#line 794
FogKept_0 fogKept_0(uint3 froxel_2, float3 relative_1, float4 shape_3, KernelContext_0 thread* kernelContext_9)
{
    thread FogKept_0 kept_0;
    float4 _S26 = float4(0.0) ;

#line 797
    (&kept_0)->mean_0 = _S26;
    float3 _S27 = float3(0.0) ;

#line 798
    (&kept_0)->probe_0 = _S27;
    (&kept_0)->count_0 = 0.0;
    (&kept_0)->nearest_0 = _S27;
    (&kept_0)->place_1 = int3(froxel_2);
    (&kept_0)->brightest_0 = float2(0.0) ;
    (&kept_0)->even_0 = false;
    thread float3 coordinate_1;

#line 804
    float4 _S28 = fogHistoryWord_0(0U, kernelContext_9);

#line 804
    bool _S29;
    if((_S28.w) < 0.5)
    {

#line 805
        _S29 = true;

#line 805
    }
    else
    {

#line 805
        bool _S30 = fogHistoryCoordinate_0(relative_1, shape_3, &coordinate_1, kernelContext_9);

#line 805
        _S29 = !_S30;

#line 805
    }

#line 805
    if(_S29)
    {
        return kept_0;
    }
    int3 _S31 = int3(shape_3.xyz);
    int3 _S32 = int3(coordinate_1);
    float3 t_1 = coordinate_1 - float3(_S32);
    thread array<float4, int(8)> near_1;



    float3 _S33 = float3(1.00000001504746622e+30) ;

#line 816
    float4 least_0 = float4(1.00000001504746622e+30) ;

#line 816
    float4 greatest_0 = _S26;

#line 816
    float3 dimmest_0 = _S33;

#line 816
    float3 lightest_0 = _S27;

#line 816
    float most_0 = -1.0;

#line 816
    uint corner_1 = 0U;

    for(;;)
    {

#line 818
        if(corner_1 < 8U)
        {
        }
        else
        {

#line 818
            break;
        }
        int3 step_0 = int3(int(corner_1 & 1U), int((corner_1 >> 1U) & 1U), int(corner_1 >> 2U));
        int3 place_2 = min(_S32 + step_0, _S31 - int3(int(1)) );
        int _S34 = _S31.y;

#line 822
        float4 _S35 = fogKeptMean_0(place_2, _S34, kernelContext_9);

#line 822
        float4 _S36 = fogKeptProbe_0(place_2, _S34, kernelContext_9);

        float3 share_0 = mix(float3(1.0)  - t_1, t_1, float3(step_0));
        float weight_0 = share_0.x * share_0.y * share_0.z;
        near_1[corner_1] = _S35;
        (&kept_0)->mean_0 = (&kept_0)->mean_0 + _S35 * float4(weight_0) ;
        float3 _S37 = _S36.xyz;

#line 828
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

#line 840
            most_0 = weight_0;

#line 836
        }

#line 818
        uint corner_2 = corner_1 + 1U;

#line 818
        least_0 = _S38;

#line 818
        greatest_0 = _S39;

#line 818
        dimmest_0 = _S40;

#line 818
        lightest_0 = _S41;

#line 818
        corner_1 = corner_2;

#line 818
    }

#line 843
    bool _S42 = all((lightest_0 - dimmest_0) <= (float3(0.05000000074505806)  * lightest_0));

#line 843
    (&kept_0)->even_0 = _S42;
    if(!_S42)
    {

#line 844
        thread array<float4, int(8)> _S43 = near_1;

#line 844
        float4 _S44 = fogKeptBent_0(&_S43, _S32, t_1, _S31, kernelContext_9);


        (&kept_0)->mean_0 = clamp((&kept_0)->mean_0 - _S44, least_0, greatest_0);

#line 844
    }

#line 849
    return kept_0;
}


#line 913
bool fogLampChanged_0(float3 relative_2, float across_0, KernelContext_0 thread* kernelContext_10)
{

#line 913
    float4 _S45 = fogHistoryWord_1(4U, kernelContext_10);

    uint _S46 = min(uint(_S45.w), 16U);

#line 915
    uint index_4 = 0U;
    for(;;)
    {

#line 916
        if(index_4 < _S46)
        {
        }
        else
        {

#line 916
            break;
        }
        uint _S47 = index_4 * 2U;

#line 918
        float4 _S48 = fogHistoryWord_1(6U + _S47, kernelContext_10);

#line 918
        float4 _S49 = fogHistoryWord_1(7U + _S47, kernelContext_10);

        float3 away_0 = relative_2 - _S48.xyz;
        float distance_0 = length(away_0);

#line 921
        bool _S50;
        if(distance_0 <= (_S48.w + across_0))
        {

#line 922
            _S50 = (dot(away_0, _S49.xyz)) >= (distance_0 * _S49.w - across_0);

#line 922
        }
        else
        {

#line 922
            _S50 = false;

#line 922
        }

)cy_msl"
    R"cy_msl(#line 922
        if(_S50)
        {
            return true;
        }

#line 916
        index_4 = index_4 + 1U;

#line 916
    }

#line 927
    return false;
}


#line 221
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S51 = q_0.xyz;

#line 223
    float3 t_2 = cross(_S51, v_0) * float3(2.0) ;
    return v_0 + t_2 * float3(q_0.w)  + cross(_S51, t_2);
}


float fogInsideDistance_0(float shape_4, float3 size_1, float3 local_0)
{
    float _S52 = local_0.x;

#line 230
    float _S53 = local_0.z;

#line 230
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


#line 249 "src/rendering/fog/shaders/fog_march.slang"
float fogValueNoise_0(float3 at_0)
{
    float3 cell_1 = floor(at_0);
    float3 t_3 = at_0 - cell_1;
    float3 _S58 = t_3 * t_3 * (float3(3.0)  - float3(2.0)  * t_3);
    uint3 _S59 = uint3(int3(cell_1));

#line 254
    uint corner_3 = 0U;

#line 254
    float sum_0 = 0.0;

    for(;;)
    {

#line 256
        if(corner_3 < 8U)
        {
        }
        else
        {

#line 256
            break;
        }
        uint3 step_1 = uint3(corner_3 & 1U, (corner_3 >> 1U) & 1U, corner_3 >> 2U);
        float3 share_1 = select(float3(1.0)  - _S58, _S58, step_1 != (uint3(0U) ));

        float sum_1 = sum_0 + float((hashPcg3d_0((_S59 + step_1) & (uint3(255U) )).x) >> 8U) * 5.9604644775390625e-08 * share_1.x * share_1.y * share_1.z;

#line 256
        corner_3 = corner_3 + 1U;

#line 256
        sum_0 = sum_1;

#line 256
    }

#line 263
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

#line 274
    uint octave_0 = 0U;

#line 274
    float mixed_0 = 0.0;


    for(;;)
    {

#line 277
        if(octave_0 < 2U)
        {
        }
        else
        {

#line 277
            break;
        }
        uint _S61 = octave_0 + 1U;

#line 279
        float mixed_1 = mixed_0 + fogValueNoise_0(_S60 * float3(float(_S61)) ) * (float(2U - octave_0) / 3.0);

#line 277
        octave_0 = _S61;

#line 277
        mixed_0 = mixed_1;

#line 277
    }



    return 1.0 + strength_0 * clamp((mixed_0 - 0.5) * 3.20000004768371582, -1.0, 1.0);
}


#line 212
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 284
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

#line 317
    (&sample_1)->scattering_0 = _S62;
    (&sample_1)->sunScattering_0 = _S62;
    (&sample_1)->emission_0 = _S62;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 321
    float4 _S63 = fogWord_0(15U, kernelContext_11);

#line 321
    float4 _S64 = fogWord_0(6U, kernelContext_11);

#line 326
    uint _S65 = min(uint(_S64.w), 16U);
    float _S66 = _S63.x;

#line 327
    uint entry_0;

#line 327
    if(_S66 > 0.0)
    {

#line 327
        entry_0 = 0U;

#line 327
    }
    else
    {

#line 327
        entry_0 = 1U;

#line 327
    }

#line 327
    for(;;)
    {

#line 327
        if(entry_0 <= _S65)
        {
        }
        else
        {

#line 327
            break;
        }

#line 333
        thread float4 emission_2 = float4(0.0) ;

#line 333
        float strength_1;

#line 333
        float density_0;

#line 333
        float4 noise_1;

#line 333
        float4 medium_0;
        if(entry_0 == 0U)
        {
            float _S67 = max(world_1.y - _S63.y, 0.0);

#line 336
            float4 _S68 = fogWord_0(16U, kernelContext_11);

            float _S69 = exp(- _S67 / max(_S63.z, 0.00100000004749745));
            float4 _S70 = float4(_S68.xyz, _S66);
            emission_2.w = _S63.w;
            float _S71 = _S68.w;

#line 341
            float4 _S72 = fogWord_0(17U, kernelContext_11);

#line 341
            strength_1 = _S71;

)cy_msl"
    R"cy_msl(#line 341
            noise_1 = _S72;

#line 341
            medium_0 = _S70;

#line 341
            density_0 = _S69;

#line 334
        }
        else
        {

#line 346
            uint base_0 = 18U + (entry_0 - 1U) * 7U;

#line 346
            float4 _S73 = fogWord_0(base_0, kernelContext_11);

#line 346
            float4 _S74 = fogWord_0(base_0 + 1U, kernelContext_11);

#line 346
            float4 _S75 = fogWord_0(base_0 + 4U, kernelContext_11);



            float inside_0 = fogInsideDistance_0(_S73.w, _S74.xyz, fogRotate_0(_S75, world_1 - _S73.xyz));
            if(inside_0 <= 0.0)
            {
                entry_0 = entry_0 + 1U;

#line 327
                continue;
            }

#line 355
            float _S76 = _S74.w;

#line 355
            if(_S76 <= 0.0)
            {

#line 355
                strength_1 = 1.0;

#line 355
            }
            else
            {

#line 355
                strength_1 = saturate(inside_0 / _S76);

#line 355
            }

#line 355
            float4 _S77 = fogWord_0(base_0 + 2U, kernelContext_11);

#line 355
            float4 _S78 = fogWord_0(base_0 + 3U, kernelContext_11);

            emission_2 = _S78;

#line 357
            float4 _S79 = fogWord_0(base_0 + 5U, kernelContext_11);

#line 357
            float4 _S80 = fogWord_0(base_0 + 6U, kernelContext_11);

#line 355
            float _S81 = strength_1;

#line 355
            strength_1 = _S80.x;

#line 355
            noise_1 = _S79;

#line 355
            medium_0 = _S77;

#line 355
            density_0 = _S81;

#line 334
        }

#line 334
        float density_1;

#line 363
        if(strength_1 > 0.0)
        {

#line 363
            density_1 = density_0 * fogNoiseFactor_0(strength_1, noise_1, world_1);

#line 363
        }
        else
        {

#line 363
            density_1 = density_0;

#line 363
        }



        fogAddMedium_0(&sample_1, medium_0.w * density_1, medium_0.xyz, emission_2.w, emission_2.xyz * float3(density_1) , cosToSun_2);

#line 327
        entry_0 = entry_0 + 1U;

#line 327
    }

#line 370
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_12)
{
    int _S82 = extent_0 - int(1);
    int3 _S83 = int3(clamp(texel_0, int2(int(0), int(0)), int2(_S82, _S82)), int(0));

#line 376
    float _S84;

#line 376
    if(reference_0 >= ((kernelContext_12->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S83)).xy), uint(((_S83)).z)).x))
    {

#line 376
        _S84 = 1.0;

#line 376
    }
    else
    {

#line 376
        _S84 = 0.0;

#line 376
    }

#line 376
    return _S84;
}


float fogShadowVisibility_0(float3 relative_3, KernelContext_0 thread* kernelContext_13)
{

#line 380
    float4 _S85 = fogWord_1(7U, kernelContext_13);

    if((_S85.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_3, 1.0);

#line 386
    float4 _S86 = fogWord_1(10U, kernelContext_13);
    float _S87 = dot(_S86, p_0);

#line 387
    float4 _S88 = fogWord_1(11U, kernelContext_13);

#line 387
    float _S89 = dot(_S88, p_0);

#line 387
    float4 _S90 = fogWord_1(12U, kernelContext_13);

#line 387
    float _S91 = dot(_S90, p_0);

#line 387
    float4 _S92 = fogWord_1(13U, kernelContext_13);
    float _S93 = dot(_S92, p_0);
    if(_S93 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S87, _S89) / float2(_S93) ;
    float _S94 = uv_1.x;

#line 394
    bool _S95;

#line 394
    if(_S94 < 0.0)
    {

#line 394
        _S95 = true;

#line 394
    }
    else
    {

#line 394
        _S95 = _S94 > 1.0;

#line 394
    }

#line 394
    if(_S95)
    {

#line 394
        _S95 = true;

#line 394
    }
    else
    {

#line 394
        _S95 = (uv_1.y) < 0.0;

#line 394
    }

#line 394
    if(_S95)
    {

#line 394
        _S95 = true;

#line 394
    }
    else
    {

#line 394
        _S95 = (uv_1.y) > 1.0;

#line 394
    }

#line 394
    if(_S95)
    {
        return 1.0;
    }

#line 396
    float4 _S96 = fogWord_1(14U, kernelContext_13);


    float reference_1 = _S91 / _S93 + _S96.x;
    float size_2 = _S96.y;
    int extent_1 = int(size_2);
    float2 t_4 = uv_1 * float2(size_2)  - float2(0.5) ;
    float2 f_0 = floor(t_4);
    int2 _S97 = int2(f_0);
    float2 a_0 = t_4 - f_0;

#line 405
    float _S98 = fogLit_0(reference_1, _S97, extent_1, kernelContext_13);

#line 405
    float _S99 = fogLit_0(reference_1, _S97 + int2(int(1), int(0)), extent_1, kernelContext_13);

    float _S100 = a_0.x;

#line 406
    float top_0 = mix(_S98, _S99, _S100);

#line 406
    float _S101 = fogLit_0(reference_1, _S97 + int2(int(0), int(1)), extent_1, kernelContext_13);

#line 406
    float _S102 = fogLit_0(reference_1, _S97 + int2(int(1), int(1)), extent_1, kernelContext_13);



    return mix(top_0, mix(_S101, _S102, _S100), a_0.y);
}


#line 171
float3 fogIndirectPoint_0(uint3 cell_2, float4 dims_0, KernelContext_0 thread* kernelContext_14)
{

#line 171
    float4 _S103 = fogWord_1(214U + ((cell_2.z * uint(dims_0.y) + cell_2.y) * uint(dims_0.x) + cell_2.x), kernelContext_14);


    return _S103.xyz;
}

)cy_msl"
    R"cy_msl(float3 fogIndirectAt_0(float3 world_2, KernelContext_0 thread* kernelContext_15)
{

#line 177
    float4 _S104 = fogWord_1(212U, kernelContext_15);

#line 177
    float4 _S105 = fogWord_1(213U, kernelContext_15);

#line 182
    float3 _S106 = _S105.xyz;

#line 182
    float3 coordinate_2 = clamp((world_2 - _S104.xyz) / float3(max(_S104.w, 9.99999997475242708e-07)) , float3(0.0) , _S106 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_2);
    uint3 _S107 = uint3(lowF_0);

#line 184
    uint3 _S108 = uint3(1U) ;
    uint3 high_0 = min(_S107 + _S108, uint3(_S106) - _S108);
    float3 t_5 = coordinate_2 - lowF_0;
    uint _S109 = _S107.x;

#line 187
    uint _S110 = _S107.y;

#line 187
    uint _S111 = _S107.z;

#line 187
    float3 _S112 = fogIndirectPoint_0(uint3(_S109, _S110, _S111), _S105, kernelContext_15);
    uint _S113 = high_0.x;

#line 188
    float3 _S114 = fogIndirectPoint_0(uint3(_S113, _S110, _S111), _S105, kernelContext_15);
    uint _S115 = high_0.y;

#line 189
    float3 _S116 = fogIndirectPoint_0(uint3(_S109, _S115, _S111), _S105, kernelContext_15);

#line 189
    float3 _S117 = fogIndirectPoint_0(uint3(_S113, _S115, _S111), _S105, kernelContext_15);

    uint _S118 = high_0.z;

#line 191
    float3 _S119 = fogIndirectPoint_0(uint3(_S109, _S110, _S118), _S105, kernelContext_15);

#line 191
    float3 _S120 = fogIndirectPoint_0(uint3(_S113, _S110, _S118), _S105, kernelContext_15);

#line 191
    float3 _S121 = fogIndirectPoint_0(uint3(_S109, _S115, _S118), _S105, kernelContext_15);

#line 191
    float3 _S122 = fogIndirectPoint_0(uint3(_S113, _S115, _S118), _S105, kernelContext_15);

#line 191
    float3 _S123 = float3(t_5.x) ;



    float3 x00_0 = _S112 + (_S114 - _S112) * _S123;

    float3 x01_0 = _S119 + (_S120 - _S119) * _S123;

#line 197
    float3 _S124 = float3(t_5.y) ;

    float3 y0_0 = x00_0 + (_S116 + (_S117 - _S116) * _S123 - x00_0) * _S124;

    return y0_0 + (x01_0 + (_S121 + (_S122 - _S121) * _S123 - x01_0) * _S124 - y0_0) * float3(t_5.z) ;
}


#line 627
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


#line 668
FogMediumSample_0 fogMediumAt_0(const FogFrameLight_0 thread* frame_0, const FogColumn_0 thread* column_1, float along_0, float3 thread* unlit_0, KernelContext_0 thread* kernelContext_16)
{
    float3 point_0 = frame_0->eye_0 + column_1->direction_1 * float3(along_0) ;
    float3 _S125 = point_0 + frame_0->worldOffset_0;

#line 671
    FogMediumSample_0 _S126 = fogSampleMedium_0(_S125, column_1->cosToSun_0, kernelContext_16);

#line 671
    float _S127 = fogShadowVisibility_0(point_0, kernelContext_16);

#line 671
    float3 lit_0;

    if(frame_0->indirect_0)
    {

#line 673
        float3 _S128 = fogIndirectAt_0(_S125, kernelContext_16);

#line 673
        lit_0 = _S128;

#line 673
    }
    else
    {

#line 673
        lit_0 = frame_0->ambient_0;

#line 673
    }
    *unlit_0 = _S126.sunScattering_0 * frame_0->sunIlluminance_0 * float3(_S127)  + _S126.scattering_0 * lit_0 + _S126.emission_0;

    return _S126;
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


#line 415 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_1, float viewDepth_1, uint thread* first_0, uint thread* count_1, KernelContext_0 thread* kernelContext_17)
{

#line 415
    float4 _S129 = fogWord_0(130U, kernelContext_17);

#line 415
    float4 _S130 = fogWord_0(131U, kernelContext_17);

#line 415
    float4 _S131 = fogWord_0(132U, kernelContext_17);

#line 415
    float4 _S132 = fogWord_0(133U, kernelContext_17);

#line 421
    thread ClusterGrid_0 grid_2;
    uint3 _S133 = uint3(_S130.xyz);

#line 422
    (&grid_2)->dimensions_0 = _S133;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S129.z);
    (&grid_2)->nearPlane_0 = _S131.x;
    (&grid_2)->farPlane_0 = _S131.y;
    (&grid_2)->sliceScale_0 = _S131.z;
    (&grid_2)->sliceBias_0 = _S131.w;
    *first_0 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_1.x * 0.5 + 0.5, 0.5 - ndc_1.y * 0.5) * _S130.xy), _S133.xy - uint2(1U) );

#line 431
    thread ClusterGrid_0 _S134 = grid_2;

#line 431
    uint _S135 = clusterSliceOf_0(&_S134, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S135);

#line 432
    thread ClusterGrid_0 _S136 = grid_2;

#line 432
    uint _S137 = clusterIndexOf_0(&_S136, coord_1);
    uint header_0 = _S137 * uint(_S129.w);
    if(header_0 >= uint(_S132.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_17->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S138 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 440
    *count_1 = _S138;

#line 440
    bool _S139;
    if(_S138 > 0U)
    {

#line 441
        _S139 = (*first_0) < uint(_S132.y);

#line 441
    }
    else
    {

#line 441
        _S139 = false;

#line 441
    }

#line 441
    return _S139;
}


#line 496
float fogConeEdge_0(const Light_0 thread* lamp_0, float cosine_0, float blur_0)
{

#line 496
    float2 _S140 = lamp_0->spotScaleBias_0;

    float scale_0 = lamp_0->spotScaleBias_0.x;
    if((blur_0 * scale_0) <= 1.0)
    {
        return saturate(cosine_0 * scale_0 + _S140.y);
    }

    return saturate(0.5 + (cosine_0 - (0.5 - _S140.y) / scale_0) / blur_0);
}


#line 483
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_1 = dot(towards_0, direction_2);

    float _S141 = max(sqrt(max(dot(towards_0, towards_0) - along_1 * along_1, 0.0)), radius_0);
    float _S142 = max(length_0, 0.00009999999747379);


    float _S143 = _S141 * _S142;

#line 491
    return atan2(_S143, _S141 * _S141 + (-0.5 * _S142 - along_1) * (0.5 * _S142 - along_1)) / _S143;
}


#line 444
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_18)
{

    int3 _S144 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 447
    float _S145;

#line 447
    if(reference_2 >= ((kernelContext_18->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S144)).xy), uint(((_S144)).z)).x))
    {

#line 447
        _S145 = 1.0;

#line 447
    }
    else
    {

#line 447
        _S145 = 0.0;

#line 447
    }

#line 447
    return _S145;
}


float fogLampVisibility_0(uint slot_0, float3 relative_4, float3 toLamp_0, float distance_1, KernelContext_0 thread* kernelContext_19)
{

)cy_msl"
    R"cy_msl(#line 451
    float4 _S146 = fogWord_1(130U, kernelContext_19);

    if(slot_0 >= (min(uint(_S146.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 134U + slot_0 * 5U;

#line 457
    float4 _S147 = fogWord_1(base_1 + 4U, kernelContext_19);

    float4 p_1 = float4(relative_4 + toLamp_0 * float3((_S147.w / max(distance_1, 0.00009999999747379))) , 1.0);

#line 459
    float4 _S148 = fogWord_1(base_1, kernelContext_19);
    float _S149 = dot(_S148, p_1);

#line 460
    float4 _S150 = fogWord_1(base_1 + 1U, kernelContext_19);

#line 460
    float _S151 = dot(_S150, p_1);

#line 460
    float4 _S152 = fogWord_1(base_1 + 2U, kernelContext_19);
    float _S153 = dot(_S152, p_1);

#line 461
    float4 _S154 = fogWord_1(base_1 + 3U, kernelContext_19);

#line 461
    float _S155 = dot(_S154, p_1);
    if(_S155 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S149, _S151) / float2(_S155) ;
    float _S156 = uv_2.x;

#line 467
    bool _S157;

#line 467
    if(_S156 < 0.0)
    {

#line 467
        _S157 = true;

#line 467
    }
    else
    {

#line 467
        _S157 = _S156 > 1.0;

#line 467
    }

#line 467
    if(_S157)
    {

#line 467
        _S157 = true;

#line 467
    }
    else
    {

#line 467
        _S157 = (uv_2.y) < 0.0;

#line 467
    }

#line 467
    if(_S157)
    {

#line 467
        _S157 = true;

#line 467
    }
    else
    {

#line 467
        _S157 = (uv_2.y) > 1.0;

#line 467
    }

#line 467
    if(_S157)
    {
        return 1.0;
    }
    float reference_3 = _S153 / _S155;
    float2 t_6 = uv_2 * float2(_S147.z)  - float2(0.5) ;
    float2 f_1 = floor(t_6);
    float2 a_1 = t_6 - f_1;

#line 474
    float _S158 = fogLampLit_0(reference_3, f_1, _S147, kernelContext_19);

#line 474
    float _S159 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S147, kernelContext_19);

    float _S160 = a_1.x;

#line 475
    float top_1 = mix(_S158, _S159, _S160);

#line 475
    float _S161 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S147, kernelContext_19);

#line 475
    float _S162 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S147, kernelContext_19);



    return mix(top_1, mix(_S161, _S162, _S160), a_1.y);
}


#line 510
float3 fogLampAt_0(const Light_0 thread* lamp_1, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, float across_1, KernelContext_0 thread* kernelContext_20)
{

#line 511
    uint _S163 = lamp_1->kind_0;

    bool _S164 = (lamp_1->kind_0) == 2U;

#line 513
    bool cone_0;

#line 513
    if(_S164)
    {

#line 513
        cone_0 = true;

#line 513
    }
    else
    {

#line 513
        cone_0 = _S163 == 3U;

#line 513
    }

#line 513
    bool _S165;
    if(!cone_0)
    {

#line 514
        _S165 = _S163 != 1U;

#line 514
    }
    else
    {

#line 514
        _S165 = false;

#line 514
    }

#line 514
    if(_S165)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_1->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_1->range_0 * lamp_1->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_5 = window_0 * window_0;

#line 523
    float shape_6;
    if(cone_0)
    {

#line 524
        float _S166 = fogConeEdge_0(lamp_1, - dot(toLamp_1, lamp_1->direction_0), across_1 * rsqrt(max(squared_1 + across_1 * across_1, 9.99999993922529029e-09)));



        if(_S164)
        {

#line 528
            shape_6 = _S166 * _S166;

#line 528
        }
        else
        {

#line 528
            shape_6 = _S166;

#line 528
        }

#line 528
        shape_6 = shape_5 * shape_6;

#line 524
    }
    else
    {

#line 524
        shape_6 = shape_5;

#line 524
    }

#line 530
    if(shape_6 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S167 = lamp_1->intensity_0 * shape_6 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 535
    float _S168 = fogLampVisibility_0(lamp_1->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_20);


    return lamp_1->color_0 * float3((_S167 * _S168)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_1, float2 ndc_2, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, float across_2, bool thread* close_0, KernelContext_0 thread* kernelContext_21)
{

    thread uint first_1 = 0U;
    thread uint count_2 = 0U;

#line 546
    float _S169 = medium_1->scattered_0;

#line 546
    bool _S170;
    if((medium_1->scattered_0) <= 0.0)
    {

#line 547
        _S170 = true;

#line 547
    }
    else
    {

#line 547
        bool _S171 = fogLampList_0(ndc_2, viewDepth_2, &first_1, &count_2, kernelContext_21);

#line 547
        _S170 = !_S171;

#line 547
    }

#line 547
    if(_S170)
    {
        return float3(0.0) ;
    }
    float _S172 = medium_1->scatteredAnisotropy_0 / max(_S169, 9.99999971718068537e-10);

#line 551
    float4 _S173 = fogWord_0(130U, kernelContext_21);
    uint _S174 = uint(_S173.x);

#line 552
    float4 _S175 = fogWord_0(133U, kernelContext_21);
    uint _S176 = uint(_S175.y);
    float3 _S177 = float3(0.0) ;

#line 554
    uint entry_1 = 0U;

#line 554
    float3 arriving_0 = _S177;
    for(;;)
    {

)cy_msl"
    R"cy_msl(#line 555
        if(entry_1 < 64U)
        {
        }
        else
        {

#line 555
            break;
        }
        if(entry_1 >= count_2)
        {

#line 557
            _S170 = true;

#line 557
        }
        else
        {

#line 557
            _S170 = (first_1 + entry_1) >= _S176;

#line 557
        }

#line 557
        if(_S170)
        {
            break;
        }
        uint index_5 = kernelContext_21->cyFogSet_0->clusterIndices_0[first_1 + entry_1];
        if(index_5 < _S174)
        {
            Light_0 lamp_2 = kernelContext_21->cyFogSet_0->lights_0[index_5];

#line 564
            thread Light_0 _S178 = lamp_2;

#line 564
            float3 _S179 = fogLampAt_0(&_S178, middle_1, direction_4, length_2, radius_2, _S172, across_2, kernelContext_21);

            float3 arriving_1 = arriving_0 + _S179;
            float reach_0 = length_2 + 16.0 * radius_2;

#line 567
            bool _S180;
            if(*close_0)
            {

#line 568
                _S180 = true;

#line 568
            }
            else
            {

#line 568
                if((lamp_2.kind_0) != 1U)
                {

#line 568
                    _S180 = (distance(lamp_2.positionRelativeToCamera_0, middle_1)) < reach_0;

#line 568
                }
                else
                {

#line 568
                    _S180 = false;

#line 568
                }

#line 568
            }

#line 568
            *close_0 = _S180;

#line 568
            arriving_0 = arriving_1;

#line 562
        }

#line 555
        entry_1 = entry_1 + 1U;

#line 555
    }

#line 572
    return medium_1->scattering_0 * arriving_0;
}


#line 639
struct FogLitSample_0
{
    float extinction_2;
    float3 source_0;
    bool close_1;
};


#line 650
FogLitSample_0 fogLitBy_0(const FogFrameLight_0 thread* frame_1, const FogColumn_0 thread* column_2, float along_2, float step_2, float across_3, const FogMediumSample_0 thread* medium_2, float3 unlit_1, KernelContext_0 thread* kernelContext_22)
{

    thread FogLitSample_0 sample_2;
    (&sample_2)->extinction_2 = medium_2->extinction_0;
    (&sample_2)->source_0 = unlit_1;
    (&sample_2)->close_1 = false;
    if(frame_1->lamps_0)
    {

#line 657
        float3 _S181 = fogLampLight_0(medium_2, column_2->ndc_0, along_2 * column_2->forwardCosine_0, frame_1->eye_0 + column_2->direction_1 * float3(along_2) , column_2->direction_1, step_2, max(along_2 * frame_1->froxelHalfWidth_0, 0.05000000074505806), across_3, &(&sample_2)->close_1, kernelContext_22);

        (&sample_2)->source_0 = (&sample_2)->source_0 + _S181;

#line 657
    }

#line 664
    return sample_2;
}


#line 693
float3 fogProbeOf_0(const FogLitSample_0 thread* sample_3)
{

    float _S182 = 0.5 * sample_3->source_0.y;

#line 696
    return float3(sample_3->source_0.x + _S182, sample_3->source_0.z + _S182, sample_3->extinction_2);
}


#line 891
float fogHistoryThicker_0(float now_0, float before_0)
{
    if((abs(now_0 - before_0)) <= (0.00150000001303852 * max(now_0, before_0)))
    {
        return 1.0;
    }
    float ratio_0 = now_0 / max(before_0, 9.999999960041972e-13);

#line 897
    bool _S183;
    if(ratio_0 >= 0.25)
    {

#line 898
        _S183 = ratio_0 <= 4.0;

#line 898
    }
    else
    {

#line 898
        _S183 = false;

#line 898
    }

#line 898
    float _S184;

#line 898
    if(_S183)
    {

#line 898
        _S184 = ratio_0;

#line 898
    }
    else
    {

#line 898
        _S184 = 0.0;

#line 898
    }

#line 898
    return _S184;
}


#line 855
float fogHistoryChange_0(float2 now_1, float2 before_1)
{
    float2 change_0 = abs(now_1 - before_1) / max(max(now_1, before_1), float2(9.999999960041972e-13) );
    return max(change_0.x, change_0.y);
}


#line 934
bool fogHistoryDoubtful_0(float3 now_2, float3 before_2)
{
    float thicker_0 = fogHistoryThicker_0(now_2.z, before_2.z);

#line 936
    bool _S185;
    if(thicker_0 <= 0.0)
    {

#line 937
        _S185 = true;

#line 937
    }
    else
    {

#line 937
        _S185 = (fogHistoryChange_0(now_2.xy, before_2.xy * float2(thicker_0) )) > 0.00600000005215406;

#line 937
    }

#line 937
    return _S185;
}


#line 865
bool fogProbePlace_0(int3 froxel_3, float4 shape_7, FogFrameLight_0 thread* frame_2, FogColumn_0 thread* column_3, float thread* along_3, float thread* over_0, KernelContext_0 thread* kernelContext_23)
{

#line 866
    float4 _S186 = fogHistoryWord_0(5U, kernelContext_23);


    int _S187 = froxel_3.z;

    float3 depths_0 = mix(float3(_S186.x) , float3(_S186.y) , pow((float3(float(_S187))  + float3(0.0, 0.5, 1.0)) / float3(shape_7.z) , float3(max(shape_7.w, 1.0)) ));
    float2 _S188 = float2(froxel_3.xy) + float2(0.5) ;

#line 872
    float4 _S189 = fogHistoryWord_0(0U, kernelContext_23);

#line 872
    float4 _S190 = fogHistoryWord_0(1U, kernelContext_23);

#line 872
    float4 _S191 = fogHistoryWord_0(2U, kernelContext_23);

#line 872
    FogColumn_0 _S192 = fogColumn_0(_S188, _S189, _S190, _S191, shape_7, kernelContext_23);

#line 872
    *column_3 = _S192;


    float _S193 = depths_0.z;

#line 875
    bool _S194 = _S187 == int(0);

#line 875
    float _S195;

#line 875
    if(_S194)
    {

#line 875
        _S195 = 0.0;

#line 875
    }
    else
    {

#line 875
        _S195 = depths_0.x;

#line 875
    }

#line 875
    *over_0 = (_S193 - _S195) / column_3->forwardCosine_0;
    if(_S194)
    {

#line 876
        _S195 = 0.5 * *over_0;

#line 876
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 876
        _S195 = depths_0.x / column_3->forwardCosine_0 + 0.5 * *over_0;

#line 876
    }

#line 876
    *along_3 = _S195;
    float3 _S196 = column_3->direction_1 * float3(_S195) ;

#line 877
    float4 _S197 = fogHistoryWord_0(3U, kernelContext_23);

#line 877
    float3 offset_1 = _S196 - _S197.xyz - frame_2->eye_0;

#line 877
    float4 _S198 = fogHistoryWord_0(3U, kernelContext_23);
    frame_2->eye_0 = - _S198.xyz;

#line 878
    float4 _S199 = fogWord_0(1U, kernelContext_23);

#line 878
    float4 _S200 = fogWord_0(2U, kernelContext_23);

#line 878
    float4 _S201 = fogWord_0(0U, kernelContext_23);


    float depth_1 = dot(offset_1, _S201.xyz);
    column_3->ndc_0 = float2(dot(offset_1, _S199.xyz) / _S199.w, dot(offset_1, _S200.xyz) / _S200.w) / float2(max(depth_1, 0.00009999999747379)) ;

    column_3->forwardCosine_0 = depth_1 / max(*along_3, 9.99999997475242708e-07);

#line 884
    bool _S202;
    if(depth_1 > 0.0)
    {

#line 885
        _S202 = all((abs(column_3->ndc_0)) < (float2(1.0) ));

#line 885
    }
    else
    {

#line 885
        _S202 = false;

#line 885
    }

#line 885
    return _S202;
}


#line 944
float3 fogHistoryHeld_0(float3 mean_1, float2 brightest_1)
{

    float2 share_2 = float2(2.0)  * brightest_1 / max(float2(mean_1.x, mean_1.z) + float2((0.5 * mean_1.y)) , float2(9.999999960041972e-13) );
    return mean_1 * float3(min(1.0, min(share_2.x, share_2.y))) ;
}


#line 902
float fogHistoryFrames_0(float change_1, bool still_0)
{
    if(change_1 <= 0.00150000001303852)
    {

#line 904
        float _S203;

        if(still_0)
        {

#line 906
            _S203 = 256.0;

#line 906
        }
        else
        {

#line 906
            _S203 = 10.0;

#line 906
        }

#line 906
        return _S203;
    }
    return clamp(0.05999999865889549 / change_1, 1.0, 10.0);
}


#line 955
FogLitSample_0 fogResolve_0(uint3 froxel_4, const FogFrameLight_0 thread* frame_3, const FogColumn_0 thread* column_4, const FogColumn_0 thread* moved_1, float nearDepth_0, float farDepth_0, float middleDepth_0, float4 shape_8, uint steps_0, float thread* nearer_0, KernelContext_0 thread* kernelContext_24)
{
    bool known_0;

#line 957
    float at_1;

#line 957
    float over_1;


    float _S204 = max(farDepth_0 - nearDepth_0, 0.0);

#line 960
    float length_3 = _S204 / column_4->forwardCosine_0;
    float start_0 = nearDepth_0 / column_4->forwardCosine_0;
    float _S205 = 0.5 * length_3;

#line 962
    float middle_2 = start_0 + _S205;

#line 962
    float _S206 = frame_3->froxelHalfWidth_0;
    float width_0 = middle_2 * frame_3->froxelHalfWidth_0;

#line 963
    float3 _S207 = frame_3->eye_0;

#line 963
    float3 _S208 = column_4->direction_1;

#line 963
    FogKept_0 _S209 = fogKept_0(froxel_4, frame_3->eye_0 + column_4->direction_1 * float3((middleDepth_0 / column_4->forwardCosine_0)) , shape_8, kernelContext_24);

    thread FogKept_0 kept_1 = _S209;

#line 965
    bool _S210 = fogLampChanged_0(_S207 + _S208 * float3(middle_2) , width_0 + _S205, kernelContext_24);

#line 965
    bool some_0;

#line 970
    if(((&kept_1)->count_0) > 0.0)
    {

#line 970
        some_0 = !_S210;

#line 970
    }
    else
    {

#line 970
        some_0 = false;

#line 970
    }

#line 970
    float4 _S211 = fogHistoryWord_0(4U, kernelContext_24);
    float3 _S212 = _S211.xyz;

#line 978
    float4 _S213 = float4(0.0) ;

#line 978
    bool close_2;

#line 983
    if(some_0)
    {

#line 983
        close_2 = (&kept_1)->even_0;

#line 983
    }
    else
    {

#line 983
        close_2 = false;

#line 983
    }

#line 983
    uint samples_0;

#line 983
    if(close_2)
    {

#line 983
        samples_0 = 1U;

#line 983
    }
    else
    {

#line 983
        if(some_0)
        {

#line 983
            samples_0 = min(steps_0, 2U);

#line 983
        }
        else
        {

#line 983
            samples_0 = steps_0;

#line 983
        }

#line 983
    }

#line 988
    thread FogFrameLight_0 then_0 = *frame_3;
    thread FogColumn_0 placed_0;
    thread float placedAt_0 = 0.0;
    thread float placedOver_0 = 0.0;



    float3 _S214 = float3(0.0) ;

#line 995
    thread float3 unlit_2 = _S214;

#line 995
    FogMediumSample_0 medium_3;

#line 995
    FogLitSample_0 probe_1;

#line 995
    FogLitSample_0 there_0;

#line 995
    close_2 = false;

#line 995
    bool compared_0 = false;

#line 995
    bool doubtful_0 = false;

#line 995
    uint index_6 = 0U;

#line 995
    uint last_0 = samples_0;

#line 995
    float4 mean_2 = _S213;

    for(;;)
    {

#line 997
        if(index_6 <= last_0)
        {
        }
        else
        {

#line 997
            break;
        }

#line 1004
        float _S215 = max(width_0, _S205);

#line 1004
        float across_4;

#line 1004
        FogColumn_0 along_4;

#line 1004
        FogFrameLight_0 light_1;
        if(index_6 > 0U)
        {
            float order_0 = float(index_6 - 1U);

            float _S216 = float(samples_0);

#line 1009
            float over_2 = length_3 / _S216;
            float _S217 = start_0 + (order_0 + 0.5) * over_2;
            if(close_2)
            {

)cy_msl"
    R"cy_msl(
                float3 place_3 = fract(_S212 + float3(order_0)  * float3(0.81917250156402588, 0.67104357481002808, 0.54970049858093262));
                float2 _S218 = float2(froxel_4.xy) + place_3.xy;

#line 1016
                float4 _S219 = fogWord_0(0U, kernelContext_24);

#line 1016
                float4 _S220 = fogWord_0(1U, kernelContext_24);

#line 1016
                float4 _S221 = fogWord_0(2U, kernelContext_24);

#line 1016
                FogColumn_0 _S222 = fogColumn_0(_S218, _S219, _S220, _S221, shape_8, kernelContext_24);

                float whole_0 = _S204 / _S222.forwardCosine_0;
                float _S223 = nearDepth_0 / _S222.forwardCosine_0 + place_3.z * whole_0;
                float _S224 = whole_0 / _S216;

#line 1020
                along_4 = _S222;

#line 1020
                at_1 = _S223;

#line 1020
                over_1 = _S224;

#line 1011
            }
            else
            {

#line 1022
                if(some_0)
                {

                    float whole_1 = _S204 / moved_1->forwardCosine_0;
                    float _S225 = nearDepth_0 / moved_1->forwardCosine_0 + (order_0 + _S212.z) * whole_1 / _S216;

                    float _S226 = whole_1 / float(steps_0);

#line 1028
                    along_4 = *moved_1;

#line 1028
                    at_1 = _S225;

#line 1028
                    over_1 = _S226;

#line 1022
                }
                else
                {

#line 1022
                    along_4 = *column_4;

#line 1022
                    at_1 = _S217;

#line 1022
                    over_1 = over_2;

#line 1022
                }

#line 1011
            }

#line 1011
            float at_2;

#line 1011
            float over_3;

#line 1011
            FogColumn_0 along_5;

#line 1031
            if(index_6 > samples_0)
            {

#line 1037
                float _S227 = max(placedAt_0 * _S206, 0.5 * placedOver_0);

#line 1037
                light_1 = then_0;

#line 1037
                along_5 = placed_0;

#line 1037
                at_2 = placedAt_0;

#line 1037
                over_3 = placedOver_0;

#line 1037
                across_4 = _S227;

#line 1031
            }
            else
            {

#line 1031
                light_1 = *frame_3;

#line 1031
                along_5 = along_4;

#line 1031
                at_2 = at_1;

#line 1031
                over_3 = over_1;

#line 1031
                across_4 = width_0;

#line 1031
            }

#line 1031
            along_4 = along_5;

#line 1031
            at_1 = at_2;

#line 1031
            over_1 = over_3;

#line 1005
        }
        else
        {

#line 1005
            light_1 = *frame_3;

#line 1005
            along_4 = *column_4;

#line 1005
            at_1 = middle_2;

#line 1005
            over_1 = length_3;

#line 1005
            across_4 = _S215;

#line 1005
        }

#line 1042
        if(!close_2)
        {

#line 1042
            known_0 = true;

#line 1042
        }
        else
        {

#line 1042
            known_0 = index_6 > samples_0;

#line 1042
        }

#line 1042
        if(known_0)
        {

#line 1042
            thread FogFrameLight_0 _S228 = light_1;

#line 1042
            thread FogColumn_0 _S229 = along_4;

#line 1042
            FogMediumSample_0 _S230 = fogMediumAt_0(&_S228, &_S229, at_1, &unlit_2, kernelContext_24);

#line 1042
            medium_3 = _S230;

#line 1042
        }

#line 1042
        thread FogFrameLight_0 _S231 = light_1;

#line 1042
        thread FogColumn_0 _S232 = along_4;

#line 1042
        thread FogMediumSample_0 _S233 = medium_3;

#line 1042
        FogLitSample_0 _S234 = fogLitBy_0(&_S231, &_S232, at_1, over_1, across_4, &_S233, unlit_2, kernelContext_24);

#line 1042
        float4 mean_3;

#line 1047
        if(index_6 == 0U)
        {

#line 1047
            uint samples_1;



            if(_S234.close_1)
            {

#line 1051
                samples_1 = 18U;

#line 1051
            }
            else
            {

#line 1051
                samples_1 = samples_0;

#line 1051
            }

#line 1051
            bool doubtful_1;


            if(some_0)
            {

#line 1054
                thread FogLitSample_0 _S235 = _S234;

#line 1054
                float3 _S236 = fogProbeOf_0(&_S235);

#line 1054
                doubtful_1 = fogHistoryDoubtful_0(_S236, (&kept_1)->probe_0);

#line 1054
            }
            else
            {

#line 1054
                doubtful_1 = false;

#line 1054
            }

#line 1054
            bool _S237;
            if(some_0)
            {

#line 1055
                _S237 = (&kept_1)->even_0;

#line 1055
            }
            else
            {

#line 1055
                _S237 = false;

#line 1055
            }

#line 1055
            bool _S238;

#line 1055
            if(_S237)
            {

#line 1055
                _S238 = !doubtful_1;

#line 1055
            }
            else
            {

#line 1055
                _S238 = false;

#line 1055
            }

)cy_msl"
    R"cy_msl(#line 1055
            bool _S239;

#line 1055
            if(_S238)
            {

#line 1055
                _S239 = !_S234.close_1;

#line 1055
            }
            else
            {

#line 1055
                _S239 = false;

#line 1055
            }

#line 1055
            uint samples_2;

#line 1055
            if(_S239)
            {



                float4 _S240 = float4(_S234.source_0, _S234.extinction_2);

#line 1060
                samples_2 = 0U;

#line 1060
                mean_3 = _S240;

#line 1055
            }
            else
            {

#line 1055
                samples_2 = samples_1;

#line 1055
                mean_3 = mean_2;

#line 1055
            }

#line 1055
            bool compared_1;

#line 1055
            uint last_1;

#line 1062
            if(doubtful_1)
            {

#line 1062
                bool _S241 = fogProbePlace_0((&kept_1)->place_1, shape_8, &then_0, &placed_0, &placedAt_0, &placedOver_0, kernelContext_24);


                if(_S241)
                {

#line 1065
                    last_1 = 1U;

#line 1065
                }
                else
                {

#line 1065
                    last_1 = 0U;

#line 1065
                }

#line 1065
                uint last_2 = samples_2 + last_1;

#line 1065
                compared_1 = _S241;

#line 1065
                last_1 = last_2;

#line 1062
            }
            else
            {

#line 1062
                compared_1 = compared_0;

#line 1062
                last_1 = samples_2;

#line 1062
            }

#line 1062
            samples_0 = samples_2;

#line 1062
            close_2 = _S234.close_1;

#line 1062
            probe_1 = _S234;

#line 1062
            compared_0 = compared_1;

#line 1062
            doubtful_0 = doubtful_1;

#line 1062
            last_0 = last_1;

#line 1062
            mean_2 = mean_3;

#line 1047
        }
        else
        {

#line 1047
            FogLitSample_0 there_1;

#line 1070
            if(index_6 > samples_0)
            {

#line 1070
                there_1 = _S234;

#line 1070
                mean_3 = mean_2;

#line 1070
            }
            else
            {

#line 1077
                float4 mean_4 = mean_2 + float4(_S234.source_0, _S234.extinction_2) / float4(float(samples_0)) ;

#line 1077
                there_1 = there_0;

#line 1077
                mean_3 = mean_4;

#line 1070
            }

#line 1070
            there_0 = there_1;

#line 1070
            mean_2 = mean_3;

#line 1047
        }

#line 997
        index_6 = index_6 + 1U;

#line 997
    }

#line 997
    thread FogLitSample_0 _S242 = probe_1;

#line 997
    float3 _S243 = fogProbeOf_0(&_S242);

#line 1083
    if(_S210)
    {

#line 1083
        at_1 = 1.0;

#line 1083
    }
    else
    {

#line 1083
        at_1 = 0.0;

#line 1083
    }
    if(some_0)
    {

        float3 _S244 = (&kept_1)->probe_0;

#line 1087
        float3 now_3;

#line 1087
        float3 before_3;



        if(compared_0)
        {

#line 1091
            thread FogLitSample_0 _S245 = there_0;

#line 1091
            float3 _S246 = fogProbeOf_0(&_S245);

#line 1091
            now_3 = _S246;

#line 1091
            before_3 = (&kept_1)->nearest_0;

#line 1091
        }
        else
        {

#line 1091
            now_3 = _S243;

#line 1091
            before_3 = _S244;

#line 1091
        }

#line 1096
        if(compared_0)
        {

#line 1096
            known_0 = true;

#line 1096
        }
        else
        {

#line 1096
            known_0 = !doubtful_0;

#line 1096
        }



        if(known_0)
        {

#line 1100
            over_1 = fogHistoryThicker_0(now_3.z, before_3.z);

#line 1100
        }
        else
        {

#line 1100
            over_1 = 1.0;

#line 1100
        }
        (&kept_1)->mean_0 = (&kept_1)->mean_0 * float4(over_1) ;
        if(known_0)
        {
            if(over_1 <= 0.0)
            {

#line 1104
                at_1 = 1.0;

#line 1104
            }
            else
            {

#line 1104
                at_1 = fogHistoryChange_0(now_3.xy, before_3.xy * float2(over_1) );

#line 1104
            }

#line 1102
        }

)cy_msl"
    R"cy_msl(#line 1107
        if(!close_2)
        {

            (&kept_1)->mean_0.xyz = fogHistoryHeld_0((&kept_1)->mean_0.xyz, max(max((&kept_1)->brightest_0 * float2(over_1) , _S243.xy), float2(mean_2.x, mean_2.z) + float2((0.5 * mean_2.y)) ));

#line 1107
        }

#line 1114
        float _S247 = max(at_1, *nearer_0);

        float gone_0 = saturate((_S247 - 0.02999999932944775) / 0.11999999731779099);


        float _S248 = fogHistoryFrames_0(_S247, false);

#line 1119
        float4 _S249 = fogHistoryWord_0(5U, kernelContext_24);

        float _S250 = min((&kept_1)->count_0, min(_S248, _S249.z) - 1.0) * (1.0 - gone_0) + 1.0;
        float4 _S251 = mix(mix((&kept_1)->mean_0, mean_2, float4((1.0 / _S250)) ), float4(probe_1.source_0, probe_1.extinction_2), float4(gone_0) );

#line 1122
        over_1 = _S250;

#line 1122
        mean_2 = _S251;

#line 1084
    }
    else
    {

#line 1084
        over_1 = 1.0;

#line 1084
    }

#line 1130
    *nearer_0 = at_1;
    uint2 texel_2 = uint2(froxel_4.x, froxel_4.z * uint(shape_8.y) + froxel_4.y);
    kernelContext_24->cyFogSet_0->nextMean_0.write(sqrt(max(mean_2, _S213)),texel_2);
    kernelContext_24->cyFogSet_0->nextProbe_0.write(float4(sqrt(max(_S243, _S214)), over_1),texel_2);
    thread FogLitSample_0 resolved_0;
    (&resolved_0)->source_0 = mean_2.xyz;
    (&resolved_0)->extinction_2 = mean_2.w;
    (&resolved_0)->close_1 = close_2;
    return resolved_0;
}




[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 1144
    thread KernelContext_0 kernelContext_25;

#line 1144
    (&kernelContext_25)->cyFogSet_0 = cyFogSet_1;

#line 1144
    float4 _S252 = fogWord_0(0U, &kernelContext_25);

#line 1144
    float4 _S253 = fogWord_0(1U, &kernelContext_25);

#line 1144
    float4 _S254 = fogWord_0(2U, &kernelContext_25);

#line 1144
    float4 _S255 = fogWord_0(3U, &kernelContext_25);

#line 1144
    float4 _S256 = fogWord_0(4U, &kernelContext_25);

#line 1151
    uint width_1 = uint(_S255.x);
    uint height_2 = uint(_S255.y);
    float _S257 = _S255.z;

#line 1153
    uint _S258 = uint(_S257);
    uint _S259 = id_0.x;

#line 1154
    bool _S260;

#line 1154
    if(_S259 == 0U)
    {

#line 1154
        _S260 = (id_0.y) == 0U;

#line 1154
    }
    else
    {

#line 1154
        _S260 = false;

#line 1154
    }

#line 1154
    uint slice_1;

#line 1154
    if(_S260)
    {

#line 1154
        slice_1 = 0U;

#line 1165
        for(;;)
        {

#line 1165
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 1165
                break;
            }
            uint2 _S261 = uint2(slice_1, 0U);

#line 1167
            float4 _S262 = fogWord_0(slice_1, &kernelContext_25);

#line 1167
            (&kernelContext_25)->cyFogSet_0->output_0.write(_S262,_S261);

#line 1165
            slice_1 = slice_1 + 1U;

#line 1165
        }

#line 1154
    }

#line 1171
    if(_S259 >= width_1)
    {

#line 1171
        _S260 = true;

#line 1171
    }
    else
    {

#line 1171
        _S260 = (id_0.y) >= height_2;

#line 1171
    }

#line 1171
    if(_S260)
    {
        return;
    }

    uint2 _S263 = id_0.xy;

#line 1176
    float2 _S264 = float2(_S263);

#line 1176
    FogColumn_0 _S265 = fogColumn_0(_S264 + float2(0.5) , _S252, _S253, _S254, _S255, &kernelContext_25);


    thread FogFrameLight_0 frame_4;

#line 1179
    float4 _S266 = fogWord_0(5U, &kernelContext_25);
    (&frame_4)->eye_0 = _S266.xyz;

#line 1180
    float4 _S267 = fogWord_0(6U, &kernelContext_25);
    (&frame_4)->worldOffset_0 = _S267.xyz;

#line 1181
    float4 _S268 = fogWord_0(8U, &kernelContext_25);
    (&frame_4)->sunIlluminance_0 = _S268.xyz;

#line 1182
    float4 _S269 = fogWord_0(9U, &kernelContext_25);
    (&frame_4)->ambient_0 = _S269.xyz;

#line 1183
    float4 _S270 = fogWord_0(9U, &kernelContext_25);
    (&frame_4)->indirect_0 = (_S270.w) > 0.5;

#line 1184
    float4 _S271 = fogWord_0(8U, &kernelContext_25);
    (&frame_4)->lamps_0 = (_S271.w) > 0.5;
    (&frame_4)->froxelHalfWidth_0 = _S253.w / float(width_1);
    uint _S272 = max(uint(_S256.z), 1U);

#line 1187
    float4 _S273 = fogHistoryWord_0(4U, &kernelContext_25);

#line 1187
    FogColumn_0 _S274 = fogColumn_0(_S264 + _S273.xy, _S252, _S253, _S254, _S255, &kernelContext_25);



    thread float nearer_1 = 0.0;

#line 1202
    float3 _S275 = float3(0.0) ;

#line 1202
    float previous_0 = 0.0;

#line 1202
    float nearDepth_1 = 0.0;

#line 1202
    slice_1 = 0U;

#line 1202
    float carried_0 = 1.0;

#line 1202
    float3 scattered_2 = _S275;
    for(;;)
    {

#line 1203
        if(slice_1 < _S258)
        {
        }
        else
        {

#line 1203
            break;
        }
        float _S276 = fogSliceDepth_0(_S255, _S256, slice_1);

#line 1205
        float distance_2 = _S276 / _S265.forwardCosine_0;

#line 1212
        float _S277 = max(distance_2 - previous_0, 0.0);

#line 1212
        uint sub_0 = 0U;

#line 1221
        for(;;)
        {

#line 1221
            if(sub_0 < 1U)
            {
            }
            else
            {

#line 1221
                break;
            }



            float middleDepth_1 = mix(_S256.x, _S256.y, pow((float(slice_1) + 0.5) / _S257, max(_S255.w, 1.0)));

            uint3 _S278 = uint3(_S263, slice_1);

#line 1228
            thread FogFrameLight_0 _S279 = frame_4;

#line 1228
            thread FogColumn_0 _S280 = _S265;

#line 1228
            thread FogColumn_0 _S281 = _S274;

#line 1228
            FogLitSample_0 _S282 = fogResolve_0(_S278, &_S279, &_S280, &_S281, nearDepth_1, _S276, middleDepth_1, _S255, _S272, &nearer_1, &kernelContext_25);

#line 1248
            float extinction_3 = max(_S282.extinction_2, 0.0) * _S277;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 1249
            float integrated_0;

)cy_msl"
    R"cy_msl(            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 1251
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S282.extinction_2, 9.99999997475242708e-07);

#line 1251
            }
            else
            {

#line 1251
                integrated_0 = _S277;

#line 1251
            }

            float3 scattered_3 = scattered_2 + _S282.source_0 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 1221
            uint sub_1 = sub_0 + 1U;

#line 1221
            nearDepth_1 = _S276;

#line 1221
            sub_0 = sub_1;

#line 1221
            carried_0 = carried_1;

#line 1221
            scattered_2 = scattered_3;

#line 1221
        }

#line 1263
        uint row_0 = 1U + slice_1 * height_2 + id_0.y;
        (&kernelContext_25)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S259, row_0));
        (&kernelContext_25)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_1 + _S259, row_0));

#line 1203
        uint slice_2 = slice_1 + 1U;

#line 1203
        previous_0 = distance_2;

#line 1203
        slice_1 = slice_2;

#line 1203
    }

#line 1268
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
