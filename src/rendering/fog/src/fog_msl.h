#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the volumetric fog march. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// volumetric_fog.metal, 26887 bytes.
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


#line 87 "src/rendering/fog/shaders/fog_march.slang"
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


#line 87
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 112
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 112
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 153
float fogSliceDepth_0(float4 shape_0, float4 planes_0, uint slice_0)
{
    float _S1 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S1) / _S1, max(shape_0.w, 1.0)));
}


float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_0 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_0 * clamped_0;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_0 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 196
struct FogMediumSample_0
{
    float extinction_0;
    float3 scattering_0;
    float3 sunScattering_0;
    float3 emission_0;
    float scattered_0;
    float scatteredAnisotropy_0;
};


void fogAddMedium_0(FogMediumSample_0 thread* sample_0, float extinction_1, float3 albedo_0, float g_1, float3 emission_1, float cosToSun_0)
{

    sample_0->emission_0 = sample_0->emission_0 + emission_1;
    if(extinction_1 <= 0.0)
    {
        return;
    }
    float3 scattering_1 = albedo_0 * float3(extinction_1) ;
    sample_0->extinction_0 = sample_0->extinction_0 + extinction_1;
    sample_0->scattering_0 = sample_0->scattering_0 + scattering_1;
    sample_0->sunScattering_0 = sample_0->sunScattering_0 + scattering_1 * float3(fogPhase_0(g_1, cosToSun_0)) ;
    float scattered_1 = (scattering_1.x + scattering_1.y + scattering_1.z) / 3.0;
    sample_0->scattered_0 = sample_0->scattered_0 + scattered_1;
    sample_0->scatteredAnisotropy_0 = sample_0->scatteredAnisotropy_0 + scattered_1 * g_1;
    return;
}


#line 169
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S2 = q_0.xyz;

#line 171
    float3 t_0 = cross(_S2, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S2, t_0);
}


float fogInsideDistance_0(float shape_1, float3 size_0, float3 local_0)
{
    float _S3 = local_0.x;

#line 178
    float _S4 = local_0.z;

#line 178
    float radial_0 = sqrt(_S3 * _S3 + _S4 * _S4);
    if(shape_1 < 0.5)
    {
        return min(size_0.x - abs(_S3), min(size_0.y - abs(local_0.y), size_0.z - abs(_S4)));
    }
    if(shape_1 < 1.5)
    {
        return size_0.x - length(local_0);
    }
    if(shape_1 < 2.5)
    {
        return min(size_0.x - radial_0, size_0.y - abs(local_0.y));
    }
    float _S5 = max(size_0.y, 9.99999997475242708e-07);
    float _S6 = local_0.y;
    return min(min(_S6, _S5 - _S6), size_0.x * (1.0 - _S6 / _S5) - radial_0);
}


#line 225
FogMediumSample_0 fogSampleMedium_0(float3 world_0, float cosToSun_1, KernelContext_0 thread* kernelContext_2)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_0 = 0.0;
    float3 _S7 = float3(0.0) ;

#line 229
    (&sample_1)->scattering_0 = _S7;
    (&sample_1)->sunScattering_0 = _S7;
    (&sample_1)->emission_0 = _S7;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 233
    float4 _S8 = fogWord_0(15U, kernelContext_2);


    float _S9 = _S8.x;

#line 236
    if(_S9 > 0.0)
    {

        float extinction_2 = _S9 * exp(- max(world_0.y - _S8.y, 0.0) / max(_S8.z, 0.00100000004749745));

#line 239
        float4 _S10 = fogWord_0(16U, kernelContext_2);
        fogAddMedium_0(&sample_1, extinction_2, _S10.xyz, _S8.w, _S7, cosToSun_1);

#line 236
    }

#line 236
    float4 _S11 = fogWord_0(6U, kernelContext_2);

#line 242
    uint _S12 = min(uint(_S11.w), 16U);

#line 242
    uint index_2 = 0U;
    for(;;)
    {

#line 243
        if(index_2 < _S12)
        {
        }
        else
        {

#line 243
            break;
        }
        uint base_0 = 17U + index_2 * 5U;

#line 245
        float4 _S13 = fogWord_0(base_0, kernelContext_2);

#line 245
        float4 _S14 = fogWord_0(base_0 + 1U, kernelContext_2);

#line 245
        float4 _S15 = fogWord_0(base_0 + 2U, kernelContext_2);

#line 245
        float4 _S16 = fogWord_0(base_0 + 3U, kernelContext_2);

#line 245
        float4 _S17 = fogWord_0(base_0 + 4U, kernelContext_2);

#line 251
        float inside_0 = fogInsideDistance_0(_S13.w, _S14.xyz, fogRotate_0(_S17, world_0 - _S13.xyz));
        if(inside_0 <= 0.0)
        {
            index_2 = index_2 + 1U;

#line 243
            continue;
        }

#line 256
        float _S18 = _S14.w;

#line 256
        float coverage_0;

#line 256
        if(_S18 <= 0.0)
        {

#line 256
            coverage_0 = 1.0;

#line 256
        }
        else
        {

#line 256
            coverage_0 = saturate(inside_0 / _S18);

#line 256
        }
        fogAddMedium_0(&sample_1, _S15.w * coverage_0, _S15.xyz, _S16.w, _S16.xyz * float3(coverage_0) , cosToSun_1);

#line 243
        index_2 = index_2 + 1U;

#line 243
    }

#line 259
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_3)
{
    int _S19 = extent_0 - int(1);
    int3 _S20 = int3(clamp(texel_0, int2(int(0), int(0)), int2(_S19, _S19)), int(0));

#line 265
    float _S21;

#line 265
    if(reference_0 >= ((kernelContext_3->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S20)).xy), uint(((_S20)).z)).x))
    {

#line 265
        _S21 = 1.0;

#line 265
    }
    else
    {

#line 265
        _S21 = 0.0;

#line 265
    }

#line 265
    return _S21;
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_4)
{

#line 269
    float4 _S22 = fogWord_1(7U, kernelContext_4);

    if((_S22.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 275
    float4 _S23 = fogWord_1(10U, kernelContext_4);
    float _S24 = dot(_S23, p_0);

)cy_msl"
    R"cy_msl(#line 276
    float4 _S25 = fogWord_1(11U, kernelContext_4);

#line 276
    float _S26 = dot(_S25, p_0);

#line 276
    float4 _S27 = fogWord_1(12U, kernelContext_4);

#line 276
    float _S28 = dot(_S27, p_0);

#line 276
    float4 _S29 = fogWord_1(13U, kernelContext_4);
    float _S30 = dot(_S29, p_0);
    if(_S30 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S24, _S26) / float2(_S30) ;
    float _S31 = uv_0.x;

#line 283
    bool _S32;

#line 283
    if(_S31 < 0.0)
    {

#line 283
        _S32 = true;

#line 283
    }
    else
    {

#line 283
        _S32 = _S31 > 1.0;

#line 283
    }

#line 283
    if(_S32)
    {

#line 283
        _S32 = true;

#line 283
    }
    else
    {

#line 283
        _S32 = (uv_0.y) < 0.0;

#line 283
    }

#line 283
    if(_S32)
    {

#line 283
        _S32 = true;

#line 283
    }
    else
    {

#line 283
        _S32 = (uv_0.y) > 1.0;

#line 283
    }

#line 283
    if(_S32)
    {
        return 1.0;
    }

#line 285
    float4 _S33 = fogWord_1(14U, kernelContext_4);


    float reference_1 = _S28 / _S30 + _S33.x;
    float size_1 = _S33.y;
    int extent_1 = int(size_1);
    float2 t_1 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_1);
    int2 _S34 = int2(f_0);
    float2 a_0 = t_1 - f_0;

#line 294
    float _S35 = fogLit_0(reference_1, _S34, extent_1, kernelContext_4);

#line 294
    float _S36 = fogLit_0(reference_1, _S34 + int2(int(1), int(0)), extent_1, kernelContext_4);

    float _S37 = a_0.x;

#line 295
    float top_0 = mix(_S35, _S36, _S37);

#line 295
    float _S38 = fogLit_0(reference_1, _S34 + int2(int(0), int(1)), extent_1, kernelContext_4);

#line 295
    float _S39 = fogLit_0(reference_1, _S34 + int2(int(1), int(1)), extent_1, kernelContext_4);



    return mix(top_0, mix(_S38, _S39, _S37), a_0.y);
}


#line 119
float3 fogIndirectPoint_0(uint3 cell_0, float4 dims_0, KernelContext_0 thread* kernelContext_5)
{

#line 119
    float4 _S40 = fogWord_1(143U + ((cell_0.z * uint(dims_0.y) + cell_0.y) * uint(dims_0.x) + cell_0.x), kernelContext_5);


    return _S40.xyz;
}

float3 fogIndirectAt_0(float3 world_1, KernelContext_0 thread* kernelContext_6)
{

#line 125
    float4 _S41 = fogWord_1(141U, kernelContext_6);

#line 125
    float4 _S42 = fogWord_1(142U, kernelContext_6);

#line 130
    float3 _S43 = _S42.xyz;

#line 130
    float3 coordinate_0 = clamp((world_1 - _S41.xyz) / float3(max(_S41.w, 9.99999997475242708e-07)) , float3(0.0) , _S43 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S44 = uint3(lowF_0);

#line 132
    uint3 _S45 = uint3(1U) ;
    uint3 high_0 = min(_S44 + _S45, uint3(_S43) - _S45);
    float3 t_2 = coordinate_0 - lowF_0;
    uint _S46 = _S44.x;

#line 135
    uint _S47 = _S44.y;

#line 135
    uint _S48 = _S44.z;

#line 135
    float3 _S49 = fogIndirectPoint_0(uint3(_S46, _S47, _S48), _S42, kernelContext_6);
    uint _S50 = high_0.x;

#line 136
    float3 _S51 = fogIndirectPoint_0(uint3(_S50, _S47, _S48), _S42, kernelContext_6);
    uint _S52 = high_0.y;

#line 137
    float3 _S53 = fogIndirectPoint_0(uint3(_S46, _S52, _S48), _S42, kernelContext_6);

#line 137
    float3 _S54 = fogIndirectPoint_0(uint3(_S50, _S52, _S48), _S42, kernelContext_6);

    uint _S55 = high_0.z;

#line 139
    float3 _S56 = fogIndirectPoint_0(uint3(_S46, _S47, _S55), _S42, kernelContext_6);

#line 139
    float3 _S57 = fogIndirectPoint_0(uint3(_S50, _S47, _S55), _S42, kernelContext_6);

#line 139
    float3 _S58 = fogIndirectPoint_0(uint3(_S46, _S52, _S55), _S42, kernelContext_6);

#line 139
    float3 _S59 = fogIndirectPoint_0(uint3(_S50, _S52, _S55), _S42, kernelContext_6);

#line 139
    float3 _S60 = float3(t_2.x) ;



    float3 x00_0 = _S49 + (_S51 - _S49) * _S60;

    float3 x01_0 = _S56 + (_S57 - _S56) * _S60;

#line 145
    float3 _S61 = float3(t_2.y) ;

    float3 y0_0 = x00_0 + (_S53 + (_S54 - _S53) * _S60 - x00_0) * _S61;

    return y0_0 + (x01_0 + (_S58 + (_S59 - _S58) * _S60 - x01_0) * _S61 - y0_0) * float3(t_2.z) ;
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


#line 304 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_0, float viewDepth_1, uint thread* first_0, uint thread* count_0, KernelContext_0 thread* kernelContext_7)
{

#line 304
    float4 _S62 = fogWord_0(97U, kernelContext_7);

#line 304
    float4 _S63 = fogWord_0(98U, kernelContext_7);

#line 304
    float4 _S64 = fogWord_0(99U, kernelContext_7);

#line 304
    float4 _S65 = fogWord_0(100U, kernelContext_7);

#line 310
    thread ClusterGrid_0 grid_2;
    uint3 _S66 = uint3(_S63.xyz);

#line 311
    (&grid_2)->dimensions_0 = _S66;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S62.z);
    (&grid_2)->nearPlane_0 = _S64.x;
    (&grid_2)->farPlane_0 = _S64.y;
    (&grid_2)->sliceScale_0 = _S64.z;
    (&grid_2)->sliceBias_0 = _S64.w;
    *first_0 = 0U;
    *count_0 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_0.x * 0.5 + 0.5, 0.5 - ndc_0.y * 0.5) * _S63.xy), _S66.xy - uint2(1U) );

#line 320
    thread ClusterGrid_0 _S67 = grid_2;

#line 320
    uint _S68 = clusterSliceOf_0(&_S67, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S68);

#line 321
    thread ClusterGrid_0 _S69 = grid_2;

#line 321
    uint _S70 = clusterIndexOf_0(&_S69, coord_1);
    uint header_0 = _S70 * uint(_S62.w);
    if(header_0 >= uint(_S65.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_7->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S71 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 329
    *count_0 = _S71;

#line 329
    bool _S72;
    if(_S71 > 0U)
    {

#line 330
        _S72 = (*first_0) < uint(_S65.y);

#line 330
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 330
        _S72 = false;

#line 330
    }

#line 330
    return _S72;
}


#line 372
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_1, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_1);

    float _S73 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S74 = max(length_0, 0.00009999999747379);


    float _S75 = _S73 * _S74;

#line 380
    return atan2(_S75, _S73 * _S73 + (-0.5 * _S74 - along_0) * (0.5 * _S74 - along_0)) / _S75;
}


#line 333
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_8)
{

    int3 _S76 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 336
    float _S77;

#line 336
    if(reference_2 >= ((kernelContext_8->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S76)).xy), uint(((_S76)).z)).x))
    {

#line 336
        _S77 = 1.0;

#line 336
    }
    else
    {

#line 336
        _S77 = 0.0;

#line 336
    }

#line 336
    return _S77;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_9)
{

#line 340
    float4 _S78 = fogWord_1(97U, kernelContext_9);

    if(slot_0 >= (min(uint(_S78.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 101U + slot_0 * 5U;

#line 346
    float4 _S79 = fogWord_1(base_1 + 4U, kernelContext_9);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S79.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 348
    float4 _S80 = fogWord_1(base_1, kernelContext_9);
    float _S81 = dot(_S80, p_1);

#line 349
    float4 _S82 = fogWord_1(base_1 + 1U, kernelContext_9);

#line 349
    float _S83 = dot(_S82, p_1);

#line 349
    float4 _S84 = fogWord_1(base_1 + 2U, kernelContext_9);
    float _S85 = dot(_S84, p_1);

#line 350
    float4 _S86 = fogWord_1(base_1 + 3U, kernelContext_9);

#line 350
    float _S87 = dot(_S86, p_1);
    if(_S87 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S81, _S83) / float2(_S87) ;
    float _S88 = uv_1.x;

#line 356
    bool _S89;

#line 356
    if(_S88 < 0.0)
    {

#line 356
        _S89 = true;

#line 356
    }
    else
    {

#line 356
        _S89 = _S88 > 1.0;

#line 356
    }

#line 356
    if(_S89)
    {

#line 356
        _S89 = true;

#line 356
    }
    else
    {

#line 356
        _S89 = (uv_1.y) < 0.0;

#line 356
    }

#line 356
    if(_S89)
    {

#line 356
        _S89 = true;

#line 356
    }
    else
    {

#line 356
        _S89 = (uv_1.y) > 1.0;

#line 356
    }

#line 356
    if(_S89)
    {
        return 1.0;
    }
    float reference_3 = _S85 / _S87;
    float2 t_3 = uv_1 * float2(_S79.z)  - float2(0.5) ;
    float2 f_1 = floor(t_3);
    float2 a_1 = t_3 - f_1;

#line 363
    float _S90 = fogLampLit_0(reference_3, f_1, _S79, kernelContext_9);

#line 363
    float _S91 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S79, kernelContext_9);

    float _S92 = a_1.x;

#line 364
    float top_1 = mix(_S90, _S91, _S92);

#line 364
    float _S93 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S79, kernelContext_9);

#line 364
    float _S94 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S79, kernelContext_9);



    return mix(top_1, mix(_S93, _S94, _S92), a_1.y);
}


#line 384
float3 fogLampAt_0(const Light_0 thread* lamp_0, float3 middle_0, float3 direction_2, float length_1, float radius_1, float g_2, KernelContext_0 thread* kernelContext_10)
{

#line 384
    uint _S95 = lamp_0->kind_0;

    bool _S96 = (lamp_0->kind_0) == 2U;

#line 386
    bool cone_0;

#line 386
    if(_S96)
    {

#line 386
        cone_0 = true;

#line 386
    }
    else
    {

#line 386
        cone_0 = _S95 == 3U;

#line 386
    }

#line 386
    bool _S97;
    if(!cone_0)
    {

#line 387
        _S97 = _S95 != 1U;

#line 387
    }
    else
    {

#line 387
        _S97 = false;

#line 387
    }

#line 387
    if(_S97)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_0->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_0->range_0 * lamp_0->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_2 = window_0 * window_0;

#line 396
    float shape_3;
    if(cone_0)
    {
        float edge_0 = saturate(- dot(toLamp_1, lamp_0->direction_0) * lamp_0->spotScaleBias_0.x + lamp_0->spotScaleBias_0.y);

        if(_S96)
        {

#line 401
            shape_3 = edge_0 * edge_0;

#line 401
        }
        else
        {

#line 401
            shape_3 = edge_0;

#line 401
        }

#line 401
        shape_3 = shape_2 * shape_3;

#line 397
    }
    else
    {

#line 397
        shape_3 = shape_2;

#line 397
    }

#line 403
    if(shape_3 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S98 = lamp_0->intensity_0 * shape_3 * fogMeanInverseSquare_0(towards_1, direction_2, length_1, radius_1) * fogPhase_0(g_2, dot(direction_2, toLamp_1));

#line 408
    float _S99 = fogLampVisibility_0(lamp_0->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_10);

)cy_msl"
    R"cy_msl(
    return lamp_0->color_0 * float3((_S98 * _S99)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_0, float2 ndc_1, float viewDepth_2, float3 middle_1, float3 direction_3, float length_2, float radius_2, KernelContext_0 thread* kernelContext_11)
{

    thread uint first_1 = 0U;
    thread uint count_1 = 0U;

#line 419
    float _S100 = medium_0->scattered_0;

#line 419
    bool _S101;
    if((medium_0->scattered_0) <= 0.0)
    {

#line 420
        _S101 = true;

#line 420
    }
    else
    {

#line 420
        bool _S102 = fogLampList_0(ndc_1, viewDepth_2, &first_1, &count_1, kernelContext_11);

#line 420
        _S101 = !_S102;

#line 420
    }

#line 420
    if(_S101)
    {
        return float3(0.0) ;
    }
    float _S103 = medium_0->scatteredAnisotropy_0 / max(_S100, 9.99999971718068537e-10);

#line 424
    float4 _S104 = fogWord_0(97U, kernelContext_11);
    uint _S105 = uint(_S104.x);

#line 425
    float4 _S106 = fogWord_0(100U, kernelContext_11);
    uint _S107 = uint(_S106.y);
    float3 _S108 = float3(0.0) ;

#line 427
    uint entry_0 = 0U;

#line 427
    float3 arriving_0 = _S108;
    for(;;)
    {

#line 428
        if(entry_0 < 64U)
        {
        }
        else
        {

#line 428
            break;
        }
        if(entry_0 >= count_1)
        {

#line 430
            _S101 = true;

#line 430
        }
        else
        {

#line 430
            _S101 = (first_1 + entry_0) >= _S107;

#line 430
        }

#line 430
        if(_S101)
        {
            break;
        }
        uint index_3 = kernelContext_11->cyFogSet_0->clusterIndices_0[first_1 + entry_0];
        if(index_3 < _S105)
        {

#line 435
            thread Light_0 _S109 = kernelContext_11->cyFogSet_0->lights_0[index_3];

#line 435
            float3 _S110 = fogLampAt_0(&_S109, middle_1, direction_3, length_2, radius_2, _S103, kernelContext_11);

#line 435
            arriving_0 = arriving_0 + _S110;

#line 435
        }

#line 428
        entry_0 = entry_0 + 1U;

#line 428
    }

#line 440
    return medium_0->scattering_0 * arriving_0;
}


#line 474
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 474
    thread KernelContext_0 kernelContext_12;

#line 474
    (&kernelContext_12)->cyFogSet_0 = cyFogSet_1;

#line 474
    float4 _S111 = fogWord_0(0U, &kernelContext_12);

#line 474
    float4 _S112 = fogWord_0(1U, &kernelContext_12);

#line 474
    float4 _S113 = fogWord_0(2U, &kernelContext_12);

#line 474
    float4 _S114 = fogWord_0(3U, &kernelContext_12);

#line 474
    float4 _S115 = fogWord_0(4U, &kernelContext_12);

#line 481
    uint width_0 = uint(_S114.x);
    uint height_0 = uint(_S114.y);
    uint _S116 = uint(_S114.z);
    uint _S117 = id_0.x;

#line 484
    bool _S118;

#line 484
    if(_S117 == 0U)
    {

#line 484
        _S118 = (id_0.y) == 0U;

#line 484
    }
    else
    {

#line 484
        _S118 = false;

#line 484
    }

#line 484
    uint slice_1;

#line 484
    if(_S118)
    {

#line 484
        slice_1 = 0U;

#line 495
        for(;;)
        {

#line 495
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 495
                break;
            }
            uint2 _S119 = uint2(slice_1, 0U);

#line 497
            float4 _S120 = fogWord_0(slice_1, &kernelContext_12);

#line 497
            (&kernelContext_12)->cyFogSet_0->output_0.write(_S120,_S119);

#line 495
            slice_1 = slice_1 + 1U;

#line 495
        }

#line 484
    }

#line 501
    if(_S117 >= width_0)
    {

#line 501
        _S118 = true;

#line 501
    }
    else
    {

#line 501
        _S118 = (id_0.y) >= height_0;

#line 501
    }

#line 501
    if(_S118)
    {
        return;
    }

    float _S121 = float(width_0);

#line 506
    float ndcX_0 = (float(_S117) + 0.5) / _S121 * 2.0 - 1.0;
    uint _S122 = id_0.y;

#line 507
    float ndcY_0 = (float(_S122) + 0.5) / float(height_0) * 2.0 - 1.0;

    float3 _S123 = _S111.xyz;

#line 509
    float _S124 = _S112.w;

#line 509
    float3 direction_4 = normalize(_S123 + _S112.xyz * float3((ndcX_0 * _S124))  + _S113.xyz * float3((ndcY_0 * _S113.w)) );
    float _S125 = max(dot(direction_4, _S123), 0.00100000004749745);

#line 510
    float4 _S126 = fogWord_0(7U, &kernelContext_12);

    float _S127 = dot(direction_4, _S126.xyz);

#line 512
    float4 _S128 = fogWord_0(5U, &kernelContext_12);
    float3 _S129 = _S128.xyz;

#line 513
    float4 _S130 = fogWord_0(6U, &kernelContext_12);
    float3 _S131 = _S130.xyz;

#line 514
    float4 _S132 = fogWord_0(8U, &kernelContext_12);
    float3 _S133 = _S132.xyz;

#line 515
    float4 _S134 = fogWord_0(9U, &kernelContext_12);
    float3 _S135 = _S134.xyz;

#line 516
    float4 _S136 = fogWord_0(9U, &kernelContext_12);

    bool _S137 = (_S136.w) > 0.5;

#line 518
    float4 _S138 = fogWord_0(8U, &kernelContext_12);
    bool _S139 = (_S138.w) > 0.5;
    float _S140 = _S124 / _S121;
    uint _S141 = max(uint(_S115.z), 1U);

#line 530
    float3 _S142 = float3(0.0) ;

#line 530
    float previous_0 = 0.0;

#line 530
    slice_1 = 0U;

#line 530
    float carried_0 = 1.0;

#line 530
    float3 scattered_2 = _S142;
    for(;;)
    {

)cy_msl"
    R"cy_msl(#line 531
        if(slice_1 < _S116)
        {
        }
        else
        {

#line 531
            break;
        }
        float distance_1 = fogSliceDepth_0(_S114, _S115, slice_1) / _S125;
        float _S143 = max(distance_1 - previous_0, 0.0) / float(_S141);

#line 534
        uint sub_0 = 0U;

#line 543
        for(;;)
        {

#line 543
            if(sub_0 < _S141)
            {
            }
            else
            {

#line 543
                break;
            }
            float along_1 = previous_0 + (float(sub_0) + 0.5) * _S143;
            float3 point_0 = _S129 + direction_4 * float3(along_1) ;
            float3 _S144 = point_0 + _S131;

#line 547
            FogMediumSample_0 _S145 = fogSampleMedium_0(_S144, _S127, &kernelContext_12);

#line 547
            float _S146 = fogShadowVisibility_0(point_0, &kernelContext_12);

#line 547
            float3 lit_0;

            if(_S137)
            {

#line 549
                float3 _S147 = fogIndirectAt_0(_S144, &kernelContext_12);

#line 549
                lit_0 = _S147;

#line 549
            }
            else
            {

#line 549
                lit_0 = _S135;

#line 549
            }

            float3 source_0 = _S145.sunScattering_0 * _S133 * float3(_S146)  + _S145.scattering_0 * lit_0 + _S145.emission_0;

#line 551
            float3 source_1;
            if(_S139)
            {
                float2 _S148 = float2(ndcX_0, ndcY_0);

#line 554
                float _S149 = along_1 * _S125;

                float _S150 = max(along_1 * _S140, 0.05000000074505806);

#line 556
                thread FogMediumSample_0 _S151 = _S145;

#line 556
                float3 _S152 = fogLampLight_0(&_S151, _S148, _S149, point_0, direction_4, _S143, _S150, &kernelContext_12);

#line 556
                source_1 = source_0 + _S152;

#line 552
            }
            else
            {

#line 552
                source_1 = source_0;

#line 552
            }

#line 571
            float extinction_3 = max(_S145.extinction_0, 0.0) * _S143;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 572
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 574
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S145.extinction_0, 9.99999997475242708e-07);

#line 574
            }
            else
            {

#line 574
                integrated_0 = _S143;

#line 574
            }

            float3 scattered_3 = scattered_2 + source_1 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 543
            sub_0 = sub_0 + 1U;

#line 543
            carried_0 = carried_1;

#line 543
            scattered_2 = scattered_3;

#line 543
        }

#line 586
        uint row_0 = 1U + slice_1 * height_0 + _S122;
        (&kernelContext_12)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S117, row_0));
        (&kernelContext_12)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_0 + _S117, row_0));

#line 531
        uint slice_2 = slice_1 + 1U;

#line 531
        previous_0 = distance_1;

#line 531
        slice_1 = slice_2;

#line 531
    }

#line 591
    return;
}

)cy_msl";

/// volumetric_fog_table.metal, 34506 bytes.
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


#line 87 "src/rendering/fog/shaders/fog_march.slang"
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


#line 87
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 112
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 112
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 153
float fogSliceDepth_0(float4 shape_0, float4 planes_0, uint slice_0)
{
    float _S1 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(float(slice_0) + 1.0, _S1) / _S1, max(shape_0.w, 1.0)));
}


#line 63 "src/rendering/shaders/cy/aerial_perspective.slang"
float cyAerialSliceDepth_0(float4 shape_1, float4 planes_1, float slice_1)
{
    float _S2 = shape_1.z;
    return mix(planes_1.x, planes_1.y, pow(min(slice_1 + 1.0, _S2) / _S2, max(shape_1.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_0, float4 shape_2, uint slice_2, uint x_0, uint y_0, uint which_0)
{

    uint width_0 = uint(shape_2.x);


    return table_words_0[5U + (slice_2 * uint(shape_2.y) * width_0 + y_0 * width_0 + x_0) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_1, float4 shape_3, uint slice_3, float2 texel_0, uint which_1)
{

    float _S3 = shape_3.x;
    float _S4 = shape_3.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S3 - 1.0, _S4 - 1.0));
    float _S5 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S5);
    float _S6 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S6);
    uint _S7 = min(x0_0 + 1U, uint(_S3) - 1U);
    uint _S8 = min(y0_0 + 1U, uint(_S4) - 1U);



    float3 _S9 = float3((_S5 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_1, shape_3, slice_3, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_1, shape_3, slice_3, _S7, y0_0, which_1), _S9), mix(cyAerialFetch_0(table_words_1, shape_3, slice_3, x0_0, _S8, which_1), cyAerialFetch_0(table_words_1, shape_3, slice_3, _S7, _S8, which_1), _S9), float3((_S6 - float(y0_0))) );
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
    float3 _S10 = float3(1.0) ;

#line 102
    (&result_0)->transmittance_0 = _S10;
    float3 _S11 = float3(0.0) ;

#line 103
    (&result_0)->inScattering_0 = _S11;

    float4 forward_0 = table_words_2[int(0)];
    float4 right_0 = table_words_2[int(1)];
    float4 up_0 = table_words_2[int(2)];
    float4 shape_4 = table_words_2[int(3)];
    float4 planes_2 = table_words_2[int(4)];
    float depth_0 = dot(offset_0, forward_0.xyz);

#line 110
    bool _S12;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S12 = true;

#line 111
    }
    else
    {

#line 111
        _S12 = depth_0 <= 0.0;

#line 111
    }

#line 111
    if(_S12)
    {
        return result_0;
    }



    float2 texel_1 = float2((dot(offset_0, right_0.xyz) / (depth_0 * right_0.w) * 0.5 + 0.5) * shape_4.x - 0.5, (dot(offset_0, up_0.xyz) / (depth_0 * up_0.w) * 0.5 + 0.5) * shape_4.y - 0.5);



    float _S13 = shape_4.z;

#line 122
    uint last_0 = uint(_S13) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_4, planes_2, 0.0);



    float _S14 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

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
        float _S15 = planes_2.x;


        uint _S16 = min(uint(max(pow(saturate((depth_0 - _S15) / max(planes_2.y - _S15, 9.99999997475242708e-07)), 1.0 / max(shape_4.w, 1.0)) * _S13 - 1.0, 0.0)), last_0);

#line 133
        float3 _S17 = cyAerialPlane_0(table_words_2, shape_4, _S16, texel_1, 0U);

#line 133
        float3 _S18 = cyAerialPlane_0(table_words_2, shape_4, _S16, texel_1, 1U);


        uint _S19 = _S16 + 1U;

#line 136
        uint _S20 = min(_S19, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_4, planes_2, float(_S16));
        float farEdge_0 = cyAerialSliceDepth_0(shape_4, planes_2, float(_S19));
        if(_S16 == last_0)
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
        farSlice_0 = _S20;

#line 139
        nearT_0 = _S17;

#line 139
        nearS_0 = _S18;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S10;

#line 128
        fraction_0 = _S14;

#line 128
        nearS_0 = _S11;

#line 128
    }

#line 128
    float3 _S21 = cyAerialPlane_0(table_words_2, shape_4, farSlice_0, texel_1, 1U);

#line 143
    float3 _S22 = float3(fraction_0) ;

#line 143
    (&result_0)->transmittance_0 = mix(nearT_0, cyAerialPlane_0(table_words_2, shape_4, farSlice_0, texel_1, 0U), _S22);
    (&result_0)->inScattering_0 = mix(nearS_0, _S21, _S22);
    return result_0;
}


#line 452 "src/rendering/fog/shaders/fog_march.slang"
void fogAirStretch_0(float3 direction_1, float nearDistance_0, float farDistance_0, float3 thread* extinction_0, float3 thread* source_0, KernelContext_0 thread* kernelContext_2)
{

#line 453
    float4 device* table_words_3 = kernelContext_2->cyFogSet_0->air_0;

#line 453
    CyAerialPerspective_0 _S23 = cyAerialPerspectiveAt_0(table_words_3, direction_1 * float3(nearDistance_0) );

#line 453
    CyAerialPerspective_0 _S24 = cyAerialPerspectiveAt_0(table_words_3, direction_1 * float3(farDistance_0) );

#line 460
    float3 _S25 = float3(9.99999997475242708e-07) ;

#line 460
    float3 nearT_1 = max(_S23.transmittance_0, _S25);

    float3 added_0 = max(_S24.inScattering_0 - _S23.inScattering_0, float3(0.0) ) / nearT_1;

#line 462
    float3 _S26 = float3(max(farDistance_0 - nearDistance_0, 9.99999997475242708e-07)) ;
    float3 _S27 = - log(max(saturate(_S24.transmittance_0 / nearT_1), _S25)) / _S26;

#line 463
    *extinction_0 = _S27;
    float3 x_1 = _S27 * _S26;
    float _S28 = x_1.x;

#line 465
    float _S29;

#line 465
    if(_S28 < 0.00100000004749745)
    {

)cy_msl"
    R"cy_msl(#line 465
        _S29 = 1.0 - 0.5 * _S28;

#line 465
    }
    else
    {

#line 465
        _S29 = (1.0 - exp(- _S28)) / _S28;

#line 465
    }
    float _S30 = x_1.y;

#line 466
    float _S31;

#line 466
    if(_S30 < 0.00100000004749745)
    {

#line 466
        _S31 = 1.0 - 0.5 * _S30;

#line 466
    }
    else
    {

#line 466
        _S31 = (1.0 - exp(- _S30)) / _S30;

#line 466
    }
    float _S32 = x_1.z;

#line 467
    float _S33;

#line 467
    if(_S32 < 0.00100000004749745)
    {

#line 467
        _S33 = 1.0 - 0.5 * _S32;

#line 467
    }
    else
    {

#line 467
        _S33 = (1.0 - exp(- _S32)) / _S32;

#line 467
    }
    *source_0 = added_0 / (_S26 * float3(_S29, _S31, _S33));
    return;
}


#line 160
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_1 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_1 * clamped_1;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_1 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 196
struct FogMediumSample_0
{
    float extinction_1;
    float3 scattering_0;
    float3 sunScattering_0;
    float3 emission_0;
    float scattered_0;
    float scatteredAnisotropy_0;
};


void fogAddMedium_0(FogMediumSample_0 thread* sample_0, float extinction_2, float3 albedo_0, float g_1, float3 emission_1, float cosToSun_0)
{

    sample_0->emission_0 = sample_0->emission_0 + emission_1;
    if(extinction_2 <= 0.0)
    {
        return;
    }
    float3 scattering_1 = albedo_0 * float3(extinction_2) ;
    sample_0->extinction_1 = sample_0->extinction_1 + extinction_2;
    sample_0->scattering_0 = sample_0->scattering_0 + scattering_1;
    sample_0->sunScattering_0 = sample_0->sunScattering_0 + scattering_1 * float3(fogPhase_0(g_1, cosToSun_0)) ;
    float scattered_1 = (scattering_1.x + scattering_1.y + scattering_1.z) / 3.0;
    sample_0->scattered_0 = sample_0->scattered_0 + scattered_1;
    sample_0->scatteredAnisotropy_0 = sample_0->scatteredAnisotropy_0 + scattered_1 * g_1;
    return;
}


#line 169
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S34 = q_0.xyz;

#line 171
    float3 t_0 = cross(_S34, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S34, t_0);
}


float fogInsideDistance_0(float shape_5, float3 size_0, float3 local_0)
{
    float _S35 = local_0.x;

#line 178
    float _S36 = local_0.z;

#line 178
    float radial_0 = sqrt(_S35 * _S35 + _S36 * _S36);
    if(shape_5 < 0.5)
    {
        return min(size_0.x - abs(_S35), min(size_0.y - abs(local_0.y), size_0.z - abs(_S36)));
    }
    if(shape_5 < 1.5)
    {
        return size_0.x - length(local_0);
    }
    if(shape_5 < 2.5)
    {
        return min(size_0.x - radial_0, size_0.y - abs(local_0.y));
    }
    float _S37 = max(size_0.y, 9.99999997475242708e-07);
    float _S38 = local_0.y;
    return min(min(_S38, _S37 - _S38), size_0.x * (1.0 - _S38 / _S37) - radial_0);
}


#line 225
FogMediumSample_0 fogSampleMedium_0(float3 world_0, float cosToSun_1, KernelContext_0 thread* kernelContext_3)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_1 = 0.0;
    float3 _S39 = float3(0.0) ;

#line 229
    (&sample_1)->scattering_0 = _S39;
    (&sample_1)->sunScattering_0 = _S39;
    (&sample_1)->emission_0 = _S39;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 233
    float4 _S40 = fogWord_0(15U, kernelContext_3);


    float _S41 = _S40.x;

#line 236
    if(_S41 > 0.0)
    {

        float extinction_3 = _S41 * exp(- max(world_0.y - _S40.y, 0.0) / max(_S40.z, 0.00100000004749745));

#line 239
        float4 _S42 = fogWord_0(16U, kernelContext_3);
        fogAddMedium_0(&sample_1, extinction_3, _S42.xyz, _S40.w, _S39, cosToSun_1);

#line 236
    }

#line 236
    float4 _S43 = fogWord_0(6U, kernelContext_3);

#line 242
    uint _S44 = min(uint(_S43.w), 16U);

#line 242
    uint index_2 = 0U;
    for(;;)
    {

#line 243
        if(index_2 < _S44)
        {
        }
        else
        {

#line 243
            break;
        }
        uint base_0 = 17U + index_2 * 5U;

#line 245
        float4 _S45 = fogWord_0(base_0, kernelContext_3);

#line 245
        float4 _S46 = fogWord_0(base_0 + 1U, kernelContext_3);

#line 245
        float4 _S47 = fogWord_0(base_0 + 2U, kernelContext_3);

#line 245
        float4 _S48 = fogWord_0(base_0 + 3U, kernelContext_3);

#line 245
        float4 _S49 = fogWord_0(base_0 + 4U, kernelContext_3);

#line 251
        float inside_0 = fogInsideDistance_0(_S45.w, _S46.xyz, fogRotate_0(_S49, world_0 - _S45.xyz));
        if(inside_0 <= 0.0)
        {
            index_2 = index_2 + 1U;

#line 243
            continue;
        }

#line 256
        float _S50 = _S46.w;

#line 256
        float coverage_0;

#line 256
        if(_S50 <= 0.0)
        {

#line 256
            coverage_0 = 1.0;

#line 256
        }
        else
        {

#line 256
            coverage_0 = saturate(inside_0 / _S50);

#line 256
        }
        fogAddMedium_0(&sample_1, _S47.w * coverage_0, _S47.xyz, _S48.w, _S48.xyz * float3(coverage_0) , cosToSun_1);

#line 243
        index_2 = index_2 + 1U;

#line 243
    }

#line 259
    return sample_1;
}

float fogLit_0(float reference_0, int2 texel_2, int extent_0, KernelContext_0 thread* kernelContext_4)
{
    int _S51 = extent_0 - int(1);
    int3 _S52 = int3(clamp(texel_2, int2(int(0), int(0)), int2(_S51, _S51)), int(0));

#line 265
    float _S53;

#line 265
    if(reference_0 >= ((kernelContext_4->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S52)).xy), uint(((_S52)).z)).x))
    {

#line 265
        _S53 = 1.0;

#line 265
    }
    else
    {

#line 265
        _S53 = 0.0;

#line 265
    }

#line 265
    return _S53;
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_5)
{

#line 269
    float4 _S54 = fogWord_1(7U, kernelContext_5);

    if((_S54.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 275
    float4 _S55 = fogWord_1(10U, kernelContext_5);
    float _S56 = dot(_S55, p_0);

)cy_msl"
    R"cy_msl(#line 276
    float4 _S57 = fogWord_1(11U, kernelContext_5);

#line 276
    float _S58 = dot(_S57, p_0);

#line 276
    float4 _S59 = fogWord_1(12U, kernelContext_5);

#line 276
    float _S60 = dot(_S59, p_0);

#line 276
    float4 _S61 = fogWord_1(13U, kernelContext_5);
    float _S62 = dot(_S61, p_0);
    if(_S62 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_0 = float2(_S56, _S58) / float2(_S62) ;
    float _S63 = uv_0.x;

#line 283
    bool _S64;

#line 283
    if(_S63 < 0.0)
    {

#line 283
        _S64 = true;

#line 283
    }
    else
    {

#line 283
        _S64 = _S63 > 1.0;

#line 283
    }

#line 283
    if(_S64)
    {

#line 283
        _S64 = true;

#line 283
    }
    else
    {

#line 283
        _S64 = (uv_0.y) < 0.0;

#line 283
    }

#line 283
    if(_S64)
    {

#line 283
        _S64 = true;

#line 283
    }
    else
    {

#line 283
        _S64 = (uv_0.y) > 1.0;

#line 283
    }

#line 283
    if(_S64)
    {
        return 1.0;
    }

#line 285
    float4 _S65 = fogWord_1(14U, kernelContext_5);


    float reference_1 = _S60 / _S62 + _S65.x;
    float size_1 = _S65.y;
    int extent_1 = int(size_1);
    float2 t_1 = uv_0 * float2(size_1)  - float2(0.5) ;
    float2 f_0 = floor(t_1);
    int2 _S66 = int2(f_0);
    float2 a_0 = t_1 - f_0;

#line 294
    float _S67 = fogLit_0(reference_1, _S66, extent_1, kernelContext_5);

#line 294
    float _S68 = fogLit_0(reference_1, _S66 + int2(int(1), int(0)), extent_1, kernelContext_5);

    float _S69 = a_0.x;

#line 295
    float top_0 = mix(_S67, _S68, _S69);

#line 295
    float _S70 = fogLit_0(reference_1, _S66 + int2(int(0), int(1)), extent_1, kernelContext_5);

#line 295
    float _S71 = fogLit_0(reference_1, _S66 + int2(int(1), int(1)), extent_1, kernelContext_5);



    return mix(top_0, mix(_S70, _S71, _S69), a_0.y);
}


#line 119
float3 fogIndirectPoint_0(uint3 cell_0, float4 dims_0, KernelContext_0 thread* kernelContext_6)
{

#line 119
    float4 _S72 = fogWord_1(143U + ((cell_0.z * uint(dims_0.y) + cell_0.y) * uint(dims_0.x) + cell_0.x), kernelContext_6);


    return _S72.xyz;
}

float3 fogIndirectAt_0(float3 world_1, KernelContext_0 thread* kernelContext_7)
{

#line 125
    float4 _S73 = fogWord_1(141U, kernelContext_7);

#line 125
    float4 _S74 = fogWord_1(142U, kernelContext_7);

#line 130
    float3 _S75 = _S74.xyz;

#line 130
    float3 coordinate_0 = clamp((world_1 - _S73.xyz) / float3(max(_S73.w, 9.99999997475242708e-07)) , float3(0.0) , _S75 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S76 = uint3(lowF_0);

#line 132
    uint3 _S77 = uint3(1U) ;
    uint3 high_0 = min(_S76 + _S77, uint3(_S75) - _S77);
    float3 t_2 = coordinate_0 - lowF_0;
    uint _S78 = _S76.x;

#line 135
    uint _S79 = _S76.y;

#line 135
    uint _S80 = _S76.z;

#line 135
    float3 _S81 = fogIndirectPoint_0(uint3(_S78, _S79, _S80), _S74, kernelContext_7);
    uint _S82 = high_0.x;

#line 136
    float3 _S83 = fogIndirectPoint_0(uint3(_S82, _S79, _S80), _S74, kernelContext_7);
    uint _S84 = high_0.y;

#line 137
    float3 _S85 = fogIndirectPoint_0(uint3(_S78, _S84, _S80), _S74, kernelContext_7);

#line 137
    float3 _S86 = fogIndirectPoint_0(uint3(_S82, _S84, _S80), _S74, kernelContext_7);

    uint _S87 = high_0.z;

#line 139
    float3 _S88 = fogIndirectPoint_0(uint3(_S78, _S79, _S87), _S74, kernelContext_7);

#line 139
    float3 _S89 = fogIndirectPoint_0(uint3(_S82, _S79, _S87), _S74, kernelContext_7);

#line 139
    float3 _S90 = fogIndirectPoint_0(uint3(_S78, _S84, _S87), _S74, kernelContext_7);

#line 139
    float3 _S91 = fogIndirectPoint_0(uint3(_S82, _S84, _S87), _S74, kernelContext_7);

#line 139
    float3 _S92 = float3(t_2.x) ;



    float3 x00_0 = _S81 + (_S83 - _S81) * _S92;

    float3 x01_0 = _S88 + (_S89 - _S88) * _S92;

#line 145
    float3 _S93 = float3(t_2.y) ;

    float3 y0_1 = x00_0 + (_S85 + (_S86 - _S85) * _S92 - x00_0) * _S93;

    return y0_1 + (x01_0 + (_S90 + (_S91 - _S90) * _S92 - x01_0) * _S93 - y0_1) * float3(t_2.z) ;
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


#line 304 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_0, float viewDepth_1, uint thread* first_1, uint thread* count_0, KernelContext_0 thread* kernelContext_8)
{

#line 304
    float4 _S94 = fogWord_0(97U, kernelContext_8);

#line 304
    float4 _S95 = fogWord_0(98U, kernelContext_8);

#line 304
    float4 _S96 = fogWord_0(99U, kernelContext_8);

#line 304
    float4 _S97 = fogWord_0(100U, kernelContext_8);

#line 310
    thread ClusterGrid_0 grid_2;
    uint3 _S98 = uint3(_S95.xyz);

#line 311
    (&grid_2)->dimensions_0 = _S98;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S94.z);
    (&grid_2)->nearPlane_0 = _S96.x;
    (&grid_2)->farPlane_0 = _S96.y;
    (&grid_2)->sliceScale_0 = _S96.z;
    (&grid_2)->sliceBias_0 = _S96.w;
    *first_1 = 0U;
    *count_0 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_0.x * 0.5 + 0.5, 0.5 - ndc_0.y * 0.5) * _S95.xy), _S98.xy - uint2(1U) );

#line 320
    thread ClusterGrid_0 _S99 = grid_2;

#line 320
    uint _S100 = clusterSliceOf_0(&_S99, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S100);

#line 321
    thread ClusterGrid_0 _S101 = grid_2;

#line 321
    uint _S102 = clusterIndexOf_0(&_S101, coord_1);
    uint header_0 = _S102 * uint(_S94.w);
    if(header_0 >= uint(_S97.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_8->cyFogSet_0->clusterHeaders_0[header_0];
    *first_1 = list_0.x;
    uint _S103 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 329
    *count_0 = _S103;

#line 329
    bool _S104;
    if(_S103 > 0U)
    {

#line 330
        _S104 = (*first_1) < uint(_S97.y);

#line 330
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 330
        _S104 = false;

#line 330
    }

#line 330
    return _S104;
}


#line 372
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_2);

    float _S105 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S106 = max(length_0, 0.00009999999747379);


    float _S107 = _S105 * _S106;

#line 380
    return atan2(_S107, _S105 * _S105 + (-0.5 * _S106 - along_0) * (0.5 * _S106 - along_0)) / _S107;
}


#line 333
float fogLampLit_0(float reference_2, float2 texel_3, float4 tile_1, KernelContext_0 thread* kernelContext_9)
{

    int3 _S108 = int3(int2(tile_1.xy + clamp(texel_3, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 336
    float _S109;

#line 336
    if(reference_2 >= ((kernelContext_9->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S108)).xy), uint(((_S108)).z)).x))
    {

#line 336
        _S109 = 1.0;

#line 336
    }
    else
    {

#line 336
        _S109 = 0.0;

#line 336
    }

#line 336
    return _S109;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_10)
{

#line 340
    float4 _S110 = fogWord_1(97U, kernelContext_10);

    if(slot_0 >= (min(uint(_S110.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 101U + slot_0 * 5U;

#line 346
    float4 _S111 = fogWord_1(base_1 + 4U, kernelContext_10);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S111.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 348
    float4 _S112 = fogWord_1(base_1, kernelContext_10);
    float _S113 = dot(_S112, p_1);

#line 349
    float4 _S114 = fogWord_1(base_1 + 1U, kernelContext_10);

#line 349
    float _S115 = dot(_S114, p_1);

#line 349
    float4 _S116 = fogWord_1(base_1 + 2U, kernelContext_10);
    float _S117 = dot(_S116, p_1);

#line 350
    float4 _S118 = fogWord_1(base_1 + 3U, kernelContext_10);

#line 350
    float _S119 = dot(_S118, p_1);
    if(_S119 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_1 = float2(_S113, _S115) / float2(_S119) ;
    float _S120 = uv_1.x;

#line 356
    bool _S121;

#line 356
    if(_S120 < 0.0)
    {

#line 356
        _S121 = true;

#line 356
    }
    else
    {

#line 356
        _S121 = _S120 > 1.0;

#line 356
    }

#line 356
    if(_S121)
    {

#line 356
        _S121 = true;

#line 356
    }
    else
    {

#line 356
        _S121 = (uv_1.y) < 0.0;

#line 356
    }

#line 356
    if(_S121)
    {

#line 356
        _S121 = true;

#line 356
    }
    else
    {

#line 356
        _S121 = (uv_1.y) > 1.0;

#line 356
    }

#line 356
    if(_S121)
    {
        return 1.0;
    }
    float reference_3 = _S117 / _S119;
    float2 t_3 = uv_1 * float2(_S111.z)  - float2(0.5) ;
    float2 f_1 = floor(t_3);
    float2 a_1 = t_3 - f_1;

#line 363
    float _S122 = fogLampLit_0(reference_3, f_1, _S111, kernelContext_10);

#line 363
    float _S123 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S111, kernelContext_10);

    float _S124 = a_1.x;

#line 364
    float top_1 = mix(_S122, _S123, _S124);

#line 364
    float _S125 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S111, kernelContext_10);

#line 364
    float _S126 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S111, kernelContext_10);



    return mix(top_1, mix(_S125, _S126, _S124), a_1.y);
}


#line 384
float3 fogLampAt_0(const Light_0 thread* lamp_0, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, KernelContext_0 thread* kernelContext_11)
{

#line 384
    uint _S127 = lamp_0->kind_0;

    bool _S128 = (lamp_0->kind_0) == 2U;

#line 386
    bool cone_0;

#line 386
    if(_S128)
    {

#line 386
        cone_0 = true;

#line 386
    }
    else
    {

#line 386
        cone_0 = _S127 == 3U;

#line 386
    }

#line 386
    bool _S129;
    if(!cone_0)
    {

#line 387
        _S129 = _S127 != 1U;

#line 387
    }
    else
    {

#line 387
        _S129 = false;

#line 387
    }

#line 387
    if(_S129)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_0->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_0->range_0 * lamp_0->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_6 = window_0 * window_0;

#line 396
    float shape_7;
    if(cone_0)
    {
        float edge_0 = saturate(- dot(toLamp_1, lamp_0->direction_0) * lamp_0->spotScaleBias_0.x + lamp_0->spotScaleBias_0.y);

        if(_S128)
        {

#line 401
            shape_7 = edge_0 * edge_0;

#line 401
        }
        else
        {

#line 401
            shape_7 = edge_0;

#line 401
        }

#line 401
        shape_7 = shape_6 * shape_7;

#line 397
    }
    else
    {

#line 397
        shape_7 = shape_6;

#line 397
    }

#line 403
    if(shape_7 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S130 = lamp_0->intensity_0 * shape_7 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 408
    float _S131 = fogLampVisibility_0(lamp_0->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_11);

)cy_msl"
    R"cy_msl(
    return lamp_0->color_0 * float3((_S130 * _S131)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_0, float2 ndc_1, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, KernelContext_0 thread* kernelContext_12)
{

    thread uint first_2 = 0U;
    thread uint count_1 = 0U;

#line 419
    float _S132 = medium_0->scattered_0;

#line 419
    bool _S133;
    if((medium_0->scattered_0) <= 0.0)
    {

#line 420
        _S133 = true;

#line 420
    }
    else
    {

#line 420
        bool _S134 = fogLampList_0(ndc_1, viewDepth_2, &first_2, &count_1, kernelContext_12);

#line 420
        _S133 = !_S134;

#line 420
    }

#line 420
    if(_S133)
    {
        return float3(0.0) ;
    }
    float _S135 = medium_0->scatteredAnisotropy_0 / max(_S132, 9.99999971718068537e-10);

#line 424
    float4 _S136 = fogWord_0(97U, kernelContext_12);
    uint _S137 = uint(_S136.x);

#line 425
    float4 _S138 = fogWord_0(100U, kernelContext_12);
    uint _S139 = uint(_S138.y);
    float3 _S140 = float3(0.0) ;

#line 427
    uint entry_0 = 0U;

#line 427
    float3 arriving_0 = _S140;
    for(;;)
    {

#line 428
        if(entry_0 < 64U)
        {
        }
        else
        {

#line 428
            break;
        }
        if(entry_0 >= count_1)
        {

#line 430
            _S133 = true;

#line 430
        }
        else
        {

#line 430
            _S133 = (first_2 + entry_0) >= _S139;

#line 430
        }

#line 430
        if(_S133)
        {
            break;
        }
        uint index_3 = kernelContext_12->cyFogSet_0->clusterIndices_0[first_2 + entry_0];
        if(index_3 < _S137)
        {

#line 435
            thread Light_0 _S141 = kernelContext_12->cyFogSet_0->lights_0[index_3];

#line 435
            float3 _S142 = fogLampAt_0(&_S141, middle_1, direction_4, length_2, radius_2, _S135, kernelContext_12);

#line 435
            arriving_0 = arriving_0 + _S142;

#line 435
        }

#line 428
        entry_0 = entry_0 + 1U;

#line 428
    }

#line 440
    return medium_0->scattering_0 * arriving_0;
}


#line 474
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 474
    thread KernelContext_0 kernelContext_13;

#line 474
    (&kernelContext_13)->cyFogSet_0 = cyFogSet_1;

#line 474
    float4 _S143 = fogWord_0(0U, &kernelContext_13);

#line 474
    float4 _S144 = fogWord_0(1U, &kernelContext_13);

#line 474
    float4 _S145 = fogWord_0(2U, &kernelContext_13);

#line 474
    float4 _S146 = fogWord_0(3U, &kernelContext_13);

#line 474
    float4 _S147 = fogWord_0(4U, &kernelContext_13);

#line 481
    uint width_1 = uint(_S146.x);
    uint height_0 = uint(_S146.y);
    uint _S148 = uint(_S146.z);
    uint _S149 = id_0.x;

#line 484
    bool _S150;

#line 484
    if(_S149 == 0U)
    {

#line 484
        _S150 = (id_0.y) == 0U;

#line 484
    }
    else
    {

#line 484
        _S150 = false;

#line 484
    }

#line 484
    uint slice_4;

#line 484
    if(_S150)
    {

#line 484
        slice_4 = 0U;

#line 489
        for(;;)
        {

#line 489
            if(slice_4 < 4U)
            {
            }
            else
            {

#line 489
                break;
            }
            float4 device* _S151 = (&kernelContext_13)->cyFogSet_0->table_0+slice_4;

#line 491
            float4 _S152 = fogWord_0(slice_4, &kernelContext_13);

#line 491
            *_S151 = _S152;

#line 489
            slice_4 = slice_4 + 1U;

#line 489
        }



        *((&kernelContext_13)->cyFogSet_0->table_0+4U) = float4(_S147.x, _S147.y, 1.0, 0.0);

#line 484
    }

#line 501
    if(_S149 >= width_1)
    {

#line 501
        _S150 = true;

#line 501
    }
    else
    {

#line 501
        _S150 = (id_0.y) >= height_0;

#line 501
    }

#line 501
    if(_S150)
    {
        return;
    }

    float _S153 = float(width_1);

#line 506
    float ndcX_0 = (float(_S149) + 0.5) / _S153 * 2.0 - 1.0;
    uint _S154 = id_0.y;

#line 507
    float ndcY_0 = (float(_S154) + 0.5) / float(height_0) * 2.0 - 1.0;

    float3 _S155 = _S143.xyz;

#line 509
    float _S156 = _S144.w;

#line 509
    float3 direction_5 = normalize(_S155 + _S144.xyz * float3((ndcX_0 * _S156))  + _S145.xyz * float3((ndcY_0 * _S145.w)) );
    float _S157 = max(dot(direction_5, _S155), 0.00100000004749745);

#line 510
    float4 _S158 = fogWord_0(7U, &kernelContext_13);

    float _S159 = dot(direction_5, _S158.xyz);

#line 512
    float4 _S160 = fogWord_0(5U, &kernelContext_13);
    float3 _S161 = _S160.xyz;

#line 513
    float4 _S162 = fogWord_0(6U, &kernelContext_13);
    float3 _S163 = _S162.xyz;

#line 514
    float4 _S164 = fogWord_0(8U, &kernelContext_13);
    float3 _S165 = _S164.xyz;

#line 515
    float4 _S166 = fogWord_0(9U, &kernelContext_13);
    float3 _S167 = _S166.xyz;

#line 516
    float4 _S168 = fogWord_0(9U, &kernelContext_13);

    bool _S169 = (_S168.w) > 0.5;

#line 518
    float4 _S170 = fogWord_0(8U, &kernelContext_13);
    bool _S171 = (_S170.w) > 0.5;
    float _S172 = _S156 / _S153;
    uint _S173 = max(uint(_S147.z), 1U);



    bool _S174 = (_S147.w) > 0.5;
    float3 _S175 = float3(1.0) ;



    float3 _S176 = float3(0.0) ;

#line 530
    float previous_0 = 0.0;

)cy_msl"
    R"cy_msl(#line 530
    slice_4 = 0U;

#line 530
    float3 carried_0 = _S175;

#line 530
    float3 scattered_2 = _S176;
    for(;;)
    {

#line 531
        if(slice_4 < _S148)
        {
        }
        else
        {

#line 531
            break;
        }
        float distance_1 = fogSliceDepth_0(_S146, _S147, slice_4) / _S157;
        float _S177 = max(distance_1 - previous_0, 0.0) / float(_S173);

        thread float3 airExtinction_0 = _S176;
        thread float3 airSource_0 = _S176;
        if(_S174)
        {

#line 538
            fogAirStretch_0(direction_5, previous_0, distance_1, &airExtinction_0, &airSource_0, &kernelContext_13);

#line 538
        }

#line 538
        uint sub_0 = 0U;

#line 543
        for(;;)
        {

#line 543
            if(sub_0 < _S173)
            {
            }
            else
            {

#line 543
                break;
            }
            float along_1 = previous_0 + (float(sub_0) + 0.5) * _S177;
            float3 point_0 = _S161 + direction_5 * float3(along_1) ;
            float3 _S178 = point_0 + _S163;

#line 547
            FogMediumSample_0 _S179 = fogSampleMedium_0(_S178, _S159, &kernelContext_13);

#line 547
            float _S180 = fogShadowVisibility_0(point_0, &kernelContext_13);

#line 547
            float3 lit_0;

            if(_S169)
            {

#line 549
                float3 _S181 = fogIndirectAt_0(_S178, &kernelContext_13);

#line 549
                lit_0 = _S181;

#line 549
            }
            else
            {

#line 549
                lit_0 = _S167;

#line 549
            }

            float3 source_1 = _S179.sunScattering_0 * _S165 * float3(_S180)  + _S179.scattering_0 * lit_0 + _S179.emission_0;

#line 551
            float3 source_2;
            if(_S171)
            {
                float2 _S182 = float2(ndcX_0, ndcY_0);

#line 554
                float _S183 = along_1 * _S157;

                float _S184 = max(along_1 * _S172, 0.05000000074505806);

#line 556
                thread FogMediumSample_0 _S185 = _S179;

#line 556
                float3 _S186 = fogLampLight_0(&_S185, _S182, _S183, point_0, direction_5, _S177, _S184, &kernelContext_13);

#line 556
                source_2 = source_1 + _S186;

#line 552
            }
            else
            {

#line 552
                source_2 = source_1;

#line 552
            }

#line 560
            float3 extinction3_0 = (float3(max(_S179.extinction_1, 0.0))  + airExtinction_0) * float3(_S177) ;
            float3 transmitted_0 = exp(- extinction3_0);
            float3 sigma_0 = max(float3(_S179.extinction_1)  + airExtinction_0, float3(9.99999997475242708e-07) );

#line 562
            float _S187;

            if((extinction3_0.x) > 9.99999997475242708e-07)
            {

#line 564
                _S187 = (1.0 - transmitted_0.x) / sigma_0.x;

#line 564
            }
            else
            {

#line 564
                _S187 = _S177;

#line 564
            }

#line 564
            float _S188;
            if((extinction3_0.y) > 9.99999997475242708e-07)
            {

#line 565
                _S188 = (1.0 - transmitted_0.y) / sigma_0.y;

#line 565
            }
            else
            {

#line 565
                _S188 = _S177;

#line 565
            }

#line 565
            float _S189;
            if((extinction3_0.z) > 9.99999997475242708e-07)
            {

#line 566
                _S189 = (1.0 - transmitted_0.z) / sigma_0.z;

#line 566
            }
            else
            {

#line 566
                _S189 = _S177;

#line 566
            }
            float3 scattered_3 = scattered_2 + (source_2 + airSource_0) * float3(_S187, _S188, _S189) * carried_0;
            float3 carried_1 = carried_0 * transmitted_0;

#line 543
            sub_0 = sub_0 + 1U;

#line 543
            carried_0 = carried_1;

#line 543
            scattered_2 = scattered_3;

#line 543
        }

#line 583
        uint _S190 = 5U + (slice_4 * height_0 * width_1 + _S154 * width_1 + _S149) * 2U;

#line 583
        *((&kernelContext_13)->cyFogSet_0->table_0+_S190) = float4(carried_0, 0.0);
        *((&kernelContext_13)->cyFogSet_0->table_0+(_S190 + 1U)) = float4(scattered_2, 0.0);

#line 531
        uint slice_5 = slice_4 + 1U;

#line 531
        previous_0 = distance_1;

#line 531
        slice_4 = slice_5;

#line 531
    }

#line 591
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
