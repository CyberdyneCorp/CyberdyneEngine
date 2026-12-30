#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the volumetric fog march. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// volumetric_fog.metal, 30443 bytes.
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


#line 92 "src/rendering/fog/shaders/fog_march.slang"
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


#line 92
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 117
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 117
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 158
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


#line 201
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


#line 174
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S2 = q_0.xyz;

#line 176
    float3 t_0 = cross(_S2, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S2, t_0);
}


float fogInsideDistance_0(float shape_1, float3 size_0, float3 local_0)
{
    float _S3 = local_0.x;

#line 183
    float _S4 = local_0.z;

#line 183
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


#line 230
FogMediumSample_0 fogSampleMedium_0(float3 world_0, float cosToSun_1, KernelContext_0 thread* kernelContext_2)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_0 = 0.0;
    float3 _S7 = float3(0.0) ;

#line 234
    (&sample_1)->scattering_0 = _S7;
    (&sample_1)->sunScattering_0 = _S7;
    (&sample_1)->emission_0 = _S7;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 238
    float4 _S8 = fogWord_0(15U, kernelContext_2);


    float _S9 = _S8.x;

#line 241
    if(_S9 > 0.0)
    {

        float extinction_2 = _S9 * exp(- max(world_0.y - _S8.y, 0.0) / max(_S8.z, 0.00100000004749745));

#line 244
        float4 _S10 = fogWord_0(16U, kernelContext_2);
        fogAddMedium_0(&sample_1, extinction_2, _S10.xyz, _S8.w, _S7, cosToSun_1);

#line 241
    }

#line 241
    float4 _S11 = fogWord_0(6U, kernelContext_2);

#line 247
    uint _S12 = min(uint(_S11.w), 16U);

#line 247
    uint index_2 = 0U;
    for(;;)
    {

#line 248
        if(index_2 < _S12)
        {
        }
        else
        {

#line 248
            break;
        }
        uint base_0 = 17U + index_2 * 5U;

#line 250
        float4 _S13 = fogWord_0(base_0, kernelContext_2);

#line 250
        float4 _S14 = fogWord_0(base_0 + 1U, kernelContext_2);

#line 250
        float4 _S15 = fogWord_0(base_0 + 2U, kernelContext_2);

#line 250
        float4 _S16 = fogWord_0(base_0 + 3U, kernelContext_2);

#line 250
        float4 _S17 = fogWord_0(base_0 + 4U, kernelContext_2);

#line 256
        float inside_0 = fogInsideDistance_0(_S13.w, _S14.xyz, fogRotate_0(_S17, world_0 - _S13.xyz));
        if(inside_0 <= 0.0)
        {
            index_2 = index_2 + 1U;

#line 248
            continue;
        }

#line 261
        float _S18 = _S14.w;

#line 261
        float coverage_0;

#line 261
        if(_S18 <= 0.0)
        {

#line 261
            coverage_0 = 1.0;

#line 261
        }
        else
        {

#line 261
            coverage_0 = saturate(inside_0 / _S18);

#line 261
        }
        fogAddMedium_0(&sample_1, _S15.w * coverage_0, _S15.xyz, _S16.w, _S16.xyz * float3(coverage_0) , cosToSun_1);

#line 248
        index_2 = index_2 + 1U;

#line 248
    }

#line 264
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_0, int2 texel_0, int extent_0, KernelContext_0 thread* kernelContext_3)
{
    int _S19 = extent_0 - int(1);
    int3 _S20 = int3(corner_0 + clamp(texel_0, int2(int(0), int(0)), int2(_S19, _S19)), int(0));

#line 270
    float _S21;

#line 270
    if(reference_0 >= ((kernelContext_3->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S20)).xy), uint(((_S20)).z)).x))
    {

#line 270
        _S21 = 1.0;

#line 270
    }
    else
    {

#line 270
        _S21 = 0.0;

#line 270
    }

#line 270
    return _S21;
}



float fogMapVisibility_0(uint index_3, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_4)
{

#line 275
    float4 _S22 = fogWord_1(142U, kernelContext_4);

    float2 _S23 = _S22.xy;

#line 277
    float4 _S24 = fogWord_1(14U, kernelContext_4);
    float size_1 = _S24.y;

#line 278
    float4 _S25 = fogWord_1(14U, kernelContext_4);
    float bias_0 = _S25.x;
    float2 uv_0 = place_0.xy;

)cy_msl"
    R"cy_msl(#line 280
    float2 uv_1;

#line 280
    float2 corner_1;

#line 280
    float size_2;

#line 280
    float bias_1;
    if(index_3 < count_0)
    {
        uint _S26 = 2U * index_3;

#line 283
        float4 _S27 = fogWord_1(143U + _S26, kernelContext_4);

#line 283
        float4 _S28 = fogWord_1(141U, kernelContext_4);
        float side_0 = _S28.w;
        float _S29 = _S27.x;

#line 285
        float bias_2 = bias_0 * (size_1 / (side_0 * _S29));

#line 285
        float4 _S30 = fogWord_1(144U + _S26, kernelContext_4);

        float2 _S31 = _S30.xy;

#line 287
        uv_1 = uv_0 * float2(_S29)  + _S27.yz;

#line 287
        size_2 = side_0;

#line 287
        corner_1 = _S31;

#line 287
        bias_1 = bias_2;

#line 281
    }
    else
    {

#line 281
        uv_1 = uv_0;

#line 281
        size_2 = size_1;

#line 281
        corner_1 = _S23;

#line 281
        bias_1 = bias_0;

#line 281
    }

#line 290
    float _S32 = uv_1.x;

#line 290
    bool _S33;

#line 290
    if(_S32 < 0.0)
    {

#line 290
        _S33 = true;

#line 290
    }
    else
    {

#line 290
        _S33 = _S32 > 1.0;

#line 290
    }

#line 290
    if(_S33)
    {

#line 290
        _S33 = true;

#line 290
    }
    else
    {

#line 290
        _S33 = (uv_1.y) < 0.0;

#line 290
    }

#line 290
    if(_S33)
    {

#line 290
        _S33 = true;

#line 290
    }
    else
    {

#line 290
        _S33 = (uv_1.y) > 1.0;

#line 290
    }

#line 290
    if(_S33)
    {
        return 1.0;
    }
    float reference_1 = place_0.z + bias_1;
    int extent_1 = int(size_2);
    int2 _S34 = int2(corner_1);
    float2 t_1 = uv_1 * float2(size_2)  - float2(0.5) ;
    float2 f_0 = floor(t_1);
    int2 _S35 = int2(f_0);
    float2 a_0 = t_1 - f_0;

#line 300
    float _S36 = fogLit_0(reference_1, _S34, _S35, extent_1, kernelContext_4);

#line 300
    float _S37 = fogLit_0(reference_1, _S34, _S35 + int2(int(1), int(0)), extent_1, kernelContext_4);

    float _S38 = a_0.x;

#line 301
    float top_0 = mix(_S36, _S37, _S38);

#line 301
    float _S39 = fogLit_0(reference_1, _S34, _S35 + int2(int(0), int(1)), extent_1, kernelContext_4);

#line 301
    float _S40 = fogLit_0(reference_1, _S34, _S35 + int2(int(1), int(1)), extent_1, kernelContext_4);



    return mix(top_0, mix(_S39, _S40, _S38), a_0.y);
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_5)
{

#line 309
    bool _S41;

#line 309
    float4 _S42 = fogWord_1(7U, kernelContext_5);

    if((_S42.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 315
    float4 _S43 = fogWord_1(10U, kernelContext_5);
    float _S44 = dot(_S43, p_0);

#line 316
    float4 _S45 = fogWord_1(11U, kernelContext_5);

#line 316
    float _S46 = dot(_S45, p_0);

#line 316
    float4 _S47 = fogWord_1(12U, kernelContext_5);

#line 316
    float _S48 = dot(_S47, p_0);

#line 316
    float4 _S49 = fogWord_1(13U, kernelContext_5);
    float _S50 = dot(_S49, p_0);
    if(_S50 <= 0.0)
    {
        return 1.0;
    }
    float3 _S51 = float3(_S44, _S46, _S48) / float3(_S50) ;

#line 322
    float4 _S52 = fogWord_1(141U, kernelContext_5);

    uint _S53 = min(uint(_S52.x), 4U);
    float away_0 = length(relative_0);

#line 325
    uint index_4 = 0U;

    for(;;)
    {

#line 327
        bool _S54 = index_4 < _S53;

#line 327
        _S41 = _S54;

#line 327
        bool _S55;

#line 327
        if(_S54)
        {

#line 327
            float4 _S56 = fogWord_1(143U + 2U * index_4, kernelContext_5);

#line 327
            _S55 = away_0 >= (_S56.w);

#line 327
        }
        else
        {

#line 327
            _S55 = false;

#line 327
        }

#line 327
        if(_S55)
        {
        }
        else
        {

#line 327
            break;
        }

#line 327
        index_4 = index_4 + 1U;

#line 327
    }

#line 327
    float own_0;

#line 332
    if(_S41)
    {

#line 332
        float4 _S57 = fogWord_1(143U + 2U * index_4, kernelContext_5);

        float reach_0 = _S57.w;
        float _S58 = max(reach_0 * _S52.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_0 - (reach_0 - _S58)) / _S58);
        if((index_4 + 1U) == _S53)
        {

#line 337
            own_0 = _S52.z;

#line 337
        }
        else
        {

#line 337
            own_0 = 1.0;

#line 337
        }

#line 337
        own_0 = own_1 * own_0;

#line 332
    }
    else
    {

#line 332
        own_0 = 1.0;

#line 332
    }

)cy_msl"
    R"cy_msl(#line 332
    uint step_0 = 0U;

#line 332
    float visible_0 = 0.0;

#line 342
    for(;;)
    {

#line 342
        if(step_0 < 2U)
        {
        }
        else
        {

#line 342
            break;
        }

#line 342
        float share_0;

        if(step_0 == 0U)
        {

#line 344
            share_0 = own_0;

#line 344
        }
        else
        {

#line 344
            share_0 = 1.0 - own_0;

#line 344
        }
        if(share_0 > 0.0)
        {

#line 345
            float _S59 = fogMapVisibility_0(index_4 + step_0, _S53, _S51, kernelContext_5);

#line 345
            visible_0 = visible_0 + share_0 * _S59;

#line 345
        }

#line 342
        step_0 = step_0 + 1U;

#line 342
    }

#line 350
    return visible_0;
}


#line 124
float3 fogIndirectPoint_0(uint3 cell_0, float4 dims_0, KernelContext_0 thread* kernelContext_6)
{

#line 124
    float4 _S60 = fogWord_1(153U + ((cell_0.z * uint(dims_0.y) + cell_0.y) * uint(dims_0.x) + cell_0.x), kernelContext_6);


    return _S60.xyz;
}

float3 fogIndirectAt_0(float3 world_1, KernelContext_0 thread* kernelContext_7)
{

#line 130
    float4 _S61 = fogWord_1(151U, kernelContext_7);

#line 130
    float4 _S62 = fogWord_1(152U, kernelContext_7);

#line 135
    float3 _S63 = _S62.xyz;

#line 135
    float3 coordinate_0 = clamp((world_1 - _S61.xyz) / float3(max(_S61.w, 9.99999997475242708e-07)) , float3(0.0) , _S63 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S64 = uint3(lowF_0);

#line 137
    uint3 _S65 = uint3(1U) ;
    uint3 high_0 = min(_S64 + _S65, uint3(_S63) - _S65);
    float3 t_2 = coordinate_0 - lowF_0;
    uint _S66 = _S64.x;

#line 140
    uint _S67 = _S64.y;

#line 140
    uint _S68 = _S64.z;

#line 140
    float3 _S69 = fogIndirectPoint_0(uint3(_S66, _S67, _S68), _S62, kernelContext_7);
    uint _S70 = high_0.x;

#line 141
    float3 _S71 = fogIndirectPoint_0(uint3(_S70, _S67, _S68), _S62, kernelContext_7);
    uint _S72 = high_0.y;

#line 142
    float3 _S73 = fogIndirectPoint_0(uint3(_S66, _S72, _S68), _S62, kernelContext_7);

#line 142
    float3 _S74 = fogIndirectPoint_0(uint3(_S70, _S72, _S68), _S62, kernelContext_7);

    uint _S75 = high_0.z;

#line 144
    float3 _S76 = fogIndirectPoint_0(uint3(_S66, _S67, _S75), _S62, kernelContext_7);

#line 144
    float3 _S77 = fogIndirectPoint_0(uint3(_S70, _S67, _S75), _S62, kernelContext_7);

#line 144
    float3 _S78 = fogIndirectPoint_0(uint3(_S66, _S72, _S75), _S62, kernelContext_7);

#line 144
    float3 _S79 = fogIndirectPoint_0(uint3(_S70, _S72, _S75), _S62, kernelContext_7);

#line 144
    float3 _S80 = float3(t_2.x) ;



    float3 x00_0 = _S69 + (_S71 - _S69) * _S80;

    float3 x01_0 = _S76 + (_S77 - _S76) * _S80;

#line 150
    float3 _S81 = float3(t_2.y) ;

    float3 y0_0 = x00_0 + (_S73 + (_S74 - _S73) * _S80 - x00_0) * _S81;

    return y0_0 + (x01_0 + (_S78 + (_S79 - _S78) * _S80 - x01_0) * _S81 - y0_0) * float3(t_2.z) ;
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


#line 355 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_0, float viewDepth_1, uint thread* first_0, uint thread* count_1, KernelContext_0 thread* kernelContext_8)
{

#line 355
    float4 _S82 = fogWord_0(97U, kernelContext_8);

#line 355
    float4 _S83 = fogWord_0(98U, kernelContext_8);

#line 355
    float4 _S84 = fogWord_0(99U, kernelContext_8);

#line 355
    float4 _S85 = fogWord_0(100U, kernelContext_8);

#line 361
    thread ClusterGrid_0 grid_2;
    uint3 _S86 = uint3(_S83.xyz);

#line 362
    (&grid_2)->dimensions_0 = _S86;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S82.z);
    (&grid_2)->nearPlane_0 = _S84.x;
    (&grid_2)->farPlane_0 = _S84.y;
    (&grid_2)->sliceScale_0 = _S84.z;
    (&grid_2)->sliceBias_0 = _S84.w;
    *first_0 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_0.x * 0.5 + 0.5, 0.5 - ndc_0.y * 0.5) * _S83.xy), _S86.xy - uint2(1U) );

#line 371
    thread ClusterGrid_0 _S87 = grid_2;

#line 371
    uint _S88 = clusterSliceOf_0(&_S87, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S88);

#line 372
    thread ClusterGrid_0 _S89 = grid_2;

#line 372
    uint _S90 = clusterIndexOf_0(&_S89, coord_1);
    uint header_0 = _S90 * uint(_S82.w);
    if(header_0 >= uint(_S85.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_8->cyFogSet_0->clusterHeaders_0[header_0];
    *first_0 = list_0.x;
    uint _S91 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 380
    *count_1 = _S91;

#line 380
    bool _S92;
    if(_S91 > 0U)
    {

#line 381
        _S92 = (*first_0) < uint(_S85.y);

#line 381
    }
    else
    {

#line 381
        _S92 = false;

#line 381
    }

#line 381
    return _S92;
}


#line 423
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_1, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_1);

    float _S93 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S94 = max(length_0, 0.00009999999747379);


    float _S95 = _S93 * _S94;

#line 431
    return atan2(_S95, _S93 * _S93 + (-0.5 * _S94 - along_0) * (0.5 * _S94 - along_0)) / _S95;
}


#line 384
float fogLampLit_0(float reference_2, float2 texel_1, float4 tile_1, KernelContext_0 thread* kernelContext_9)
{

    int3 _S96 = int3(int2(tile_1.xy + clamp(texel_1, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 387
    float _S97;

#line 387
    if(reference_2 >= ((kernelContext_9->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S96)).xy), uint(((_S96)).z)).x))
    {

#line 387
        _S97 = 1.0;

#line 387
    }
    else
    {

#line 387
        _S97 = 0.0;

#line 387
    }

#line 387
    return _S97;
}

)cy_msl"
    R"cy_msl(
float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_10)
{

#line 391
    float4 _S98 = fogWord_1(97U, kernelContext_10);

    if(slot_0 >= (min(uint(_S98.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 101U + slot_0 * 5U;

#line 397
    float4 _S99 = fogWord_1(base_1 + 4U, kernelContext_10);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S99.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 399
    float4 _S100 = fogWord_1(base_1, kernelContext_10);
    float _S101 = dot(_S100, p_1);

#line 400
    float4 _S102 = fogWord_1(base_1 + 1U, kernelContext_10);

#line 400
    float _S103 = dot(_S102, p_1);

#line 400
    float4 _S104 = fogWord_1(base_1 + 2U, kernelContext_10);
    float _S105 = dot(_S104, p_1);

#line 401
    float4 _S106 = fogWord_1(base_1 + 3U, kernelContext_10);

#line 401
    float _S107 = dot(_S106, p_1);
    if(_S107 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S101, _S103) / float2(_S107) ;
    float _S108 = uv_2.x;

#line 407
    bool _S109;

#line 407
    if(_S108 < 0.0)
    {

#line 407
        _S109 = true;

#line 407
    }
    else
    {

#line 407
        _S109 = _S108 > 1.0;

#line 407
    }

#line 407
    if(_S109)
    {

#line 407
        _S109 = true;

#line 407
    }
    else
    {

#line 407
        _S109 = (uv_2.y) < 0.0;

#line 407
    }

#line 407
    if(_S109)
    {

#line 407
        _S109 = true;

#line 407
    }
    else
    {

#line 407
        _S109 = (uv_2.y) > 1.0;

#line 407
    }

#line 407
    if(_S109)
    {
        return 1.0;
    }
    float reference_3 = _S105 / _S107;
    float2 t_3 = uv_2 * float2(_S99.z)  - float2(0.5) ;
    float2 f_1 = floor(t_3);
    float2 a_1 = t_3 - f_1;

#line 414
    float _S110 = fogLampLit_0(reference_3, f_1, _S99, kernelContext_10);

#line 414
    float _S111 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S99, kernelContext_10);

    float _S112 = a_1.x;

#line 415
    float top_1 = mix(_S110, _S111, _S112);

#line 415
    float _S113 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S99, kernelContext_10);

#line 415
    float _S114 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S99, kernelContext_10);



    return mix(top_1, mix(_S113, _S114, _S112), a_1.y);
}


#line 435
float3 fogLampAt_0(const Light_0 thread* lamp_0, float3 middle_0, float3 direction_2, float length_1, float radius_1, float g_2, KernelContext_0 thread* kernelContext_11)
{

#line 435
    uint _S115 = lamp_0->kind_0;

    bool _S116 = (lamp_0->kind_0) == 2U;

#line 437
    bool cone_0;

#line 437
    if(_S116)
    {

#line 437
        cone_0 = true;

#line 437
    }
    else
    {

#line 437
        cone_0 = _S115 == 3U;

#line 437
    }

#line 437
    bool _S117;
    if(!cone_0)
    {

#line 438
        _S117 = _S115 != 1U;

#line 438
    }
    else
    {

#line 438
        _S117 = false;

#line 438
    }

#line 438
    if(_S117)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_0->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_0->range_0 * lamp_0->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_2 = window_0 * window_0;

#line 447
    float shape_3;
    if(cone_0)
    {
        float edge_0 = saturate(- dot(toLamp_1, lamp_0->direction_0) * lamp_0->spotScaleBias_0.x + lamp_0->spotScaleBias_0.y);

        if(_S116)
        {

#line 452
            shape_3 = edge_0 * edge_0;

#line 452
        }
        else
        {

#line 452
            shape_3 = edge_0;

#line 452
        }

#line 452
        shape_3 = shape_2 * shape_3;

#line 448
    }
    else
    {

#line 448
        shape_3 = shape_2;

#line 448
    }

#line 454
    if(shape_3 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S118 = lamp_0->intensity_0 * shape_3 * fogMeanInverseSquare_0(towards_1, direction_2, length_1, radius_1) * fogPhase_0(g_2, dot(direction_2, toLamp_1));

#line 459
    float _S119 = fogLampVisibility_0(lamp_0->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_11);


    return lamp_0->color_0 * float3((_S118 * _S119)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_0, float2 ndc_1, float viewDepth_2, float3 middle_1, float3 direction_3, float length_2, float radius_2, KernelContext_0 thread* kernelContext_12)
{

    thread uint first_1 = 0U;
    thread uint count_2 = 0U;

#line 470
    float _S120 = medium_0->scattered_0;

#line 470
    bool _S121;
    if((medium_0->scattered_0) <= 0.0)
    {

#line 471
        _S121 = true;

#line 471
    }
    else
    {

#line 471
        bool _S122 = fogLampList_0(ndc_1, viewDepth_2, &first_1, &count_2, kernelContext_12);

#line 471
        _S121 = !_S122;

#line 471
    }

#line 471
    if(_S121)
    {
        return float3(0.0) ;
    }
    float _S123 = medium_0->scatteredAnisotropy_0 / max(_S120, 9.99999971718068537e-10);

#line 475
    float4 _S124 = fogWord_0(97U, kernelContext_12);
    uint _S125 = uint(_S124.x);

#line 476
    float4 _S126 = fogWord_0(100U, kernelContext_12);
    uint _S127 = uint(_S126.y);
    float3 _S128 = float3(0.0) ;

#line 478
    uint entry_0 = 0U;

#line 478
    float3 arriving_0 = _S128;
    for(;;)
    {

)cy_msl"
    R"cy_msl(#line 479
        if(entry_0 < 64U)
        {
        }
        else
        {

#line 479
            break;
        }
        if(entry_0 >= count_2)
        {

#line 481
            _S121 = true;

#line 481
        }
        else
        {

#line 481
            _S121 = (first_1 + entry_0) >= _S127;

#line 481
        }

#line 481
        if(_S121)
        {
            break;
        }
        uint index_5 = kernelContext_12->cyFogSet_0->clusterIndices_0[first_1 + entry_0];
        if(index_5 < _S125)
        {

#line 486
            thread Light_0 _S129 = kernelContext_12->cyFogSet_0->lights_0[index_5];

#line 486
            float3 _S130 = fogLampAt_0(&_S129, middle_1, direction_3, length_2, radius_2, _S123, kernelContext_12);

#line 486
            arriving_0 = arriving_0 + _S130;

#line 486
        }

#line 479
        entry_0 = entry_0 + 1U;

#line 479
    }

#line 491
    return medium_0->scattering_0 * arriving_0;
}


#line 525
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 525
    thread KernelContext_0 kernelContext_13;

#line 525
    (&kernelContext_13)->cyFogSet_0 = cyFogSet_1;

#line 525
    float4 _S131 = fogWord_0(0U, &kernelContext_13);

#line 525
    float4 _S132 = fogWord_0(1U, &kernelContext_13);

#line 525
    float4 _S133 = fogWord_0(2U, &kernelContext_13);

#line 525
    float4 _S134 = fogWord_0(3U, &kernelContext_13);

#line 525
    float4 _S135 = fogWord_0(4U, &kernelContext_13);

#line 532
    uint width_0 = uint(_S134.x);
    uint height_0 = uint(_S134.y);
    uint _S136 = uint(_S134.z);
    uint _S137 = id_0.x;

#line 535
    bool _S138;

#line 535
    if(_S137 == 0U)
    {

#line 535
        _S138 = (id_0.y) == 0U;

#line 535
    }
    else
    {

#line 535
        _S138 = false;

#line 535
    }

#line 535
    uint slice_1;

#line 535
    if(_S138)
    {

#line 535
        slice_1 = 0U;

#line 546
        for(;;)
        {

#line 546
            if(slice_1 < 6U)
            {
            }
            else
            {

#line 546
                break;
            }
            uint2 _S139 = uint2(slice_1, 0U);

#line 548
            float4 _S140 = fogWord_0(slice_1, &kernelContext_13);

#line 548
            (&kernelContext_13)->cyFogSet_0->output_0.write(_S140,_S139);

#line 546
            slice_1 = slice_1 + 1U;

#line 546
        }

#line 535
    }

#line 552
    if(_S137 >= width_0)
    {

#line 552
        _S138 = true;

#line 552
    }
    else
    {

#line 552
        _S138 = (id_0.y) >= height_0;

#line 552
    }

#line 552
    if(_S138)
    {
        return;
    }

    float _S141 = float(width_0);

#line 557
    float ndcX_0 = (float(_S137) + 0.5) / _S141 * 2.0 - 1.0;
    uint _S142 = id_0.y;

#line 558
    float ndcY_0 = (float(_S142) + 0.5) / float(height_0) * 2.0 - 1.0;

    float3 _S143 = _S131.xyz;

#line 560
    float _S144 = _S132.w;

#line 560
    float3 direction_4 = normalize(_S143 + _S132.xyz * float3((ndcX_0 * _S144))  + _S133.xyz * float3((ndcY_0 * _S133.w)) );
    float _S145 = max(dot(direction_4, _S143), 0.00100000004749745);

#line 561
    float4 _S146 = fogWord_0(7U, &kernelContext_13);

    float _S147 = dot(direction_4, _S146.xyz);

#line 563
    float4 _S148 = fogWord_0(5U, &kernelContext_13);
    float3 _S149 = _S148.xyz;

#line 564
    float4 _S150 = fogWord_0(6U, &kernelContext_13);
    float3 _S151 = _S150.xyz;

#line 565
    float4 _S152 = fogWord_0(8U, &kernelContext_13);
    float3 _S153 = _S152.xyz;

#line 566
    float4 _S154 = fogWord_0(9U, &kernelContext_13);
    float3 _S155 = _S154.xyz;

#line 567
    float4 _S156 = fogWord_0(9U, &kernelContext_13);

    bool _S157 = (_S156.w) > 0.5;

#line 569
    float4 _S158 = fogWord_0(8U, &kernelContext_13);
    bool _S159 = (_S158.w) > 0.5;
    float _S160 = _S144 / _S141;
    uint _S161 = max(uint(_S135.z), 1U);

#line 581
    float3 _S162 = float3(0.0) ;

#line 581
    float previous_0 = 0.0;

#line 581
    slice_1 = 0U;

#line 581
    float carried_0 = 1.0;

#line 581
    float3 scattered_2 = _S162;
    for(;;)
    {

#line 582
        if(slice_1 < _S136)
        {
        }
        else
        {

#line 582
            break;
        }
        float distance_1 = fogSliceDepth_0(_S134, _S135, slice_1) / _S145;
        float _S163 = max(distance_1 - previous_0, 0.0) / float(_S161);

#line 585
        uint sub_0 = 0U;

#line 594
        for(;;)
        {

#line 594
            if(sub_0 < _S161)
            {
            }
            else
            {

#line 594
                break;
            }
            float along_1 = previous_0 + (float(sub_0) + 0.5) * _S163;
            float3 point_0 = _S149 + direction_4 * float3(along_1) ;
            float3 _S164 = point_0 + _S151;

#line 598
            FogMediumSample_0 _S165 = fogSampleMedium_0(_S164, _S147, &kernelContext_13);

#line 598
            float _S166 = fogShadowVisibility_0(point_0, &kernelContext_13);

#line 598
            float3 lit_0;

            if(_S157)
            {

#line 600
                float3 _S167 = fogIndirectAt_0(_S164, &kernelContext_13);

#line 600
                lit_0 = _S167;

#line 600
            }
            else
            {

#line 600
                lit_0 = _S155;

)cy_msl"
    R"cy_msl(#line 600
            }

            float3 source_0 = _S165.sunScattering_0 * _S153 * float3(_S166)  + _S165.scattering_0 * lit_0 + _S165.emission_0;

#line 602
            float3 source_1;
            if(_S159)
            {
                float2 _S168 = float2(ndcX_0, ndcY_0);

#line 605
                float _S169 = along_1 * _S145;

                float _S170 = max(along_1 * _S160, 0.05000000074505806);

#line 607
                thread FogMediumSample_0 _S171 = _S165;

#line 607
                float3 _S172 = fogLampLight_0(&_S171, _S168, _S169, point_0, direction_4, _S163, _S170, &kernelContext_13);

#line 607
                source_1 = source_0 + _S172;

#line 603
            }
            else
            {

#line 603
                source_1 = source_0;

#line 603
            }

#line 622
            float extinction_3 = max(_S165.extinction_0, 0.0) * _S163;
            float sliceTransmittance_0 = exp(- extinction_3);

#line 623
            float integrated_0;

            if(extinction_3 > 9.99999997475242708e-07)
            {

#line 625
                integrated_0 = (1.0 - sliceTransmittance_0) / max(_S165.extinction_0, 9.99999997475242708e-07);

#line 625
            }
            else
            {

#line 625
                integrated_0 = _S163;

#line 625
            }

            float3 scattered_3 = scattered_2 + source_1 * float3(integrated_0)  * float3(carried_0) ;
            float carried_1 = carried_0 * sliceTransmittance_0;

#line 594
            sub_0 = sub_0 + 1U;

#line 594
            carried_0 = carried_1;

#line 594
            scattered_2 = scattered_3;

#line 594
        }

#line 637
        uint row_0 = 1U + slice_1 * height_0 + _S142;
        (&kernelContext_13)->cyFogSet_0->output_0.write(float4(carried_0, carried_0, carried_0, 1.0),uint2(_S137, row_0));
        (&kernelContext_13)->cyFogSet_0->output_0.write(float4(scattered_2, 1.0),uint2(width_0 + _S137, row_0));

#line 582
        uint slice_2 = slice_1 + 1U;

#line 582
        previous_0 = distance_1;

#line 582
        slice_1 = slice_2;

#line 582
    }

#line 642
    return;
}

)cy_msl";

/// volumetric_fog_table.metal, 38064 bytes.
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


#line 92 "src/rendering/fog/shaders/fog_march.slang"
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


#line 92
struct KernelContext_0
{
    CyFogSet_default_0 constant* cyFogSet_0;
};


#line 117
float4 fogWord_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyFogSet_0->words_0[index_0];
}


#line 117
float4 fogWord_1(uint index_1, KernelContext_0 thread* kernelContext_1)
{
    return kernelContext_1->cyFogSet_0->words_0[index_1];
}


#line 158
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


#line 503 "src/rendering/fog/shaders/fog_march.slang"
void fogAirStretch_0(float3 direction_1, float nearDistance_0, float farDistance_0, float3 thread* extinction_0, float3 thread* source_0, KernelContext_0 thread* kernelContext_2)
{

#line 504
    float4 device* table_words_3 = kernelContext_2->cyFogSet_0->air_0;

#line 504
    CyAerialPerspective_0 _S23 = cyAerialPerspectiveAt_0(table_words_3, direction_1 * float3(nearDistance_0) );

#line 504
    CyAerialPerspective_0 _S24 = cyAerialPerspectiveAt_0(table_words_3, direction_1 * float3(farDistance_0) );

#line 511
    float3 _S25 = float3(9.99999997475242708e-07) ;

#line 511
    float3 nearT_1 = max(_S23.transmittance_0, _S25);

    float3 added_0 = max(_S24.inScattering_0 - _S23.inScattering_0, float3(0.0) ) / nearT_1;

#line 513
    float3 _S26 = float3(max(farDistance_0 - nearDistance_0, 9.99999997475242708e-07)) ;
    float3 _S27 = - log(max(saturate(_S24.transmittance_0 / nearT_1), _S25)) / _S26;

#line 514
    *extinction_0 = _S27;
    float3 x_1 = _S27 * _S26;
    float _S28 = x_1.x;

#line 516
    float _S29;

#line 516
    if(_S28 < 0.00100000004749745)
    {

)cy_msl"
    R"cy_msl(#line 516
        _S29 = 1.0 - 0.5 * _S28;

#line 516
    }
    else
    {

#line 516
        _S29 = (1.0 - exp(- _S28)) / _S28;

#line 516
    }
    float _S30 = x_1.y;

#line 517
    float _S31;

#line 517
    if(_S30 < 0.00100000004749745)
    {

#line 517
        _S31 = 1.0 - 0.5 * _S30;

#line 517
    }
    else
    {

#line 517
        _S31 = (1.0 - exp(- _S30)) / _S30;

#line 517
    }
    float _S32 = x_1.z;

#line 518
    float _S33;

#line 518
    if(_S32 < 0.00100000004749745)
    {

#line 518
        _S33 = 1.0 - 0.5 * _S32;

#line 518
    }
    else
    {

#line 518
        _S33 = (1.0 - exp(- _S32)) / _S32;

#line 518
    }
    *source_0 = added_0 / (_S26 * float3(_S29, _S31, _S33));
    return;
}


#line 165
float fogPhase_0(float g_0, float cosTheta_0)
{
    float clamped_1 = clamp(g_0, -0.99000000953674316, 0.99000000953674316);
    float squared_0 = clamped_1 * clamped_1;
    float denominator_0 = 1.0 + squared_0 - 2.0 * clamped_1 * cosTheta_0;
    return (1.0 - squared_0) / (12.56637096405029297 * denominator_0 * sqrt(max(denominator_0, 9.99999997475242708e-07)));
}


#line 201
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


#line 174
float3 fogRotate_0(float4 q_0, float3 v_0)
{
    float3 _S34 = q_0.xyz;

#line 176
    float3 t_0 = cross(_S34, v_0) * float3(2.0) ;
    return v_0 + t_0 * float3(q_0.w)  + cross(_S34, t_0);
}


float fogInsideDistance_0(float shape_5, float3 size_0, float3 local_0)
{
    float _S35 = local_0.x;

#line 183
    float _S36 = local_0.z;

#line 183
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


#line 230
FogMediumSample_0 fogSampleMedium_0(float3 world_0, float cosToSun_1, KernelContext_0 thread* kernelContext_3)
{
    thread FogMediumSample_0 sample_1;
    (&sample_1)->extinction_1 = 0.0;
    float3 _S39 = float3(0.0) ;

#line 234
    (&sample_1)->scattering_0 = _S39;
    (&sample_1)->sunScattering_0 = _S39;
    (&sample_1)->emission_0 = _S39;
    (&sample_1)->scattered_0 = 0.0;
    (&sample_1)->scatteredAnisotropy_0 = 0.0;

#line 238
    float4 _S40 = fogWord_0(15U, kernelContext_3);


    float _S41 = _S40.x;

#line 241
    if(_S41 > 0.0)
    {

        float extinction_3 = _S41 * exp(- max(world_0.y - _S40.y, 0.0) / max(_S40.z, 0.00100000004749745));

#line 244
        float4 _S42 = fogWord_0(16U, kernelContext_3);
        fogAddMedium_0(&sample_1, extinction_3, _S42.xyz, _S40.w, _S39, cosToSun_1);

#line 241
    }

#line 241
    float4 _S43 = fogWord_0(6U, kernelContext_3);

#line 247
    uint _S44 = min(uint(_S43.w), 16U);

#line 247
    uint index_2 = 0U;
    for(;;)
    {

#line 248
        if(index_2 < _S44)
        {
        }
        else
        {

#line 248
            break;
        }
        uint base_0 = 17U + index_2 * 5U;

#line 250
        float4 _S45 = fogWord_0(base_0, kernelContext_3);

#line 250
        float4 _S46 = fogWord_0(base_0 + 1U, kernelContext_3);

#line 250
        float4 _S47 = fogWord_0(base_0 + 2U, kernelContext_3);

#line 250
        float4 _S48 = fogWord_0(base_0 + 3U, kernelContext_3);

#line 250
        float4 _S49 = fogWord_0(base_0 + 4U, kernelContext_3);

#line 256
        float inside_0 = fogInsideDistance_0(_S45.w, _S46.xyz, fogRotate_0(_S49, world_0 - _S45.xyz));
        if(inside_0 <= 0.0)
        {
            index_2 = index_2 + 1U;

#line 248
            continue;
        }

#line 261
        float _S50 = _S46.w;

#line 261
        float coverage_0;

#line 261
        if(_S50 <= 0.0)
        {

#line 261
            coverage_0 = 1.0;

#line 261
        }
        else
        {

#line 261
            coverage_0 = saturate(inside_0 / _S50);

#line 261
        }
        fogAddMedium_0(&sample_1, _S47.w * coverage_0, _S47.xyz, _S48.w, _S48.xyz * float3(coverage_0) , cosToSun_1);

#line 248
        index_2 = index_2 + 1U;

#line 248
    }

#line 264
    return sample_1;
}

float fogLit_0(float reference_0, int2 corner_0, int2 texel_2, int extent_0, KernelContext_0 thread* kernelContext_4)
{
    int _S51 = extent_0 - int(1);
    int3 _S52 = int3(corner_0 + clamp(texel_2, int2(int(0), int(0)), int2(_S51, _S51)), int(0));

#line 270
    float _S53;

#line 270
    if(reference_0 >= ((kernelContext_4->cyFogSet_0->shadowMap_0).read(vec<uint,2>(((_S52)).xy), uint(((_S52)).z)).x))
    {

#line 270
        _S53 = 1.0;

#line 270
    }
    else
    {

#line 270
        _S53 = 0.0;

#line 270
    }

#line 270
    return _S53;
}



float fogMapVisibility_0(uint index_3, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_5)
{

#line 275
    float4 _S54 = fogWord_1(142U, kernelContext_5);

    float2 _S55 = _S54.xy;

#line 277
    float4 _S56 = fogWord_1(14U, kernelContext_5);
    float size_1 = _S56.y;

)cy_msl"
    R"cy_msl(#line 278
    float4 _S57 = fogWord_1(14U, kernelContext_5);
    float bias_0 = _S57.x;
    float2 uv_0 = place_0.xy;

#line 280
    float2 uv_1;

#line 280
    float2 corner_1;

#line 280
    float size_2;

#line 280
    float bias_1;
    if(index_3 < count_0)
    {
        uint _S58 = 2U * index_3;

#line 283
        float4 _S59 = fogWord_1(143U + _S58, kernelContext_5);

#line 283
        float4 _S60 = fogWord_1(141U, kernelContext_5);
        float side_0 = _S60.w;
        float _S61 = _S59.x;

#line 285
        float bias_2 = bias_0 * (size_1 / (side_0 * _S61));

#line 285
        float4 _S62 = fogWord_1(144U + _S58, kernelContext_5);

        float2 _S63 = _S62.xy;

#line 287
        uv_1 = uv_0 * float2(_S61)  + _S59.yz;

#line 287
        size_2 = side_0;

#line 287
        corner_1 = _S63;

#line 287
        bias_1 = bias_2;

#line 281
    }
    else
    {

#line 281
        uv_1 = uv_0;

#line 281
        size_2 = size_1;

#line 281
        corner_1 = _S55;

#line 281
        bias_1 = bias_0;

#line 281
    }

#line 290
    float _S64 = uv_1.x;

#line 290
    bool _S65;

#line 290
    if(_S64 < 0.0)
    {

#line 290
        _S65 = true;

#line 290
    }
    else
    {

#line 290
        _S65 = _S64 > 1.0;

#line 290
    }

#line 290
    if(_S65)
    {

#line 290
        _S65 = true;

#line 290
    }
    else
    {

#line 290
        _S65 = (uv_1.y) < 0.0;

#line 290
    }

#line 290
    if(_S65)
    {

#line 290
        _S65 = true;

#line 290
    }
    else
    {

#line 290
        _S65 = (uv_1.y) > 1.0;

#line 290
    }

#line 290
    if(_S65)
    {
        return 1.0;
    }
    float reference_1 = place_0.z + bias_1;
    int extent_1 = int(size_2);
    int2 _S66 = int2(corner_1);
    float2 t_1 = uv_1 * float2(size_2)  - float2(0.5) ;
    float2 f_0 = floor(t_1);
    int2 _S67 = int2(f_0);
    float2 a_0 = t_1 - f_0;

#line 300
    float _S68 = fogLit_0(reference_1, _S66, _S67, extent_1, kernelContext_5);

#line 300
    float _S69 = fogLit_0(reference_1, _S66, _S67 + int2(int(1), int(0)), extent_1, kernelContext_5);

    float _S70 = a_0.x;

#line 301
    float top_0 = mix(_S68, _S69, _S70);

#line 301
    float _S71 = fogLit_0(reference_1, _S66, _S67 + int2(int(0), int(1)), extent_1, kernelContext_5);

#line 301
    float _S72 = fogLit_0(reference_1, _S66, _S67 + int2(int(1), int(1)), extent_1, kernelContext_5);



    return mix(top_0, mix(_S71, _S72, _S70), a_0.y);
}


float fogShadowVisibility_0(float3 relative_0, KernelContext_0 thread* kernelContext_6)
{

#line 309
    bool _S73;

#line 309
    float4 _S74 = fogWord_1(7U, kernelContext_6);

    if((_S74.w) < 0.5)
    {
        return 1.0;
    }
    float4 p_0 = float4(relative_0, 1.0);

#line 315
    float4 _S75 = fogWord_1(10U, kernelContext_6);
    float _S76 = dot(_S75, p_0);

#line 316
    float4 _S77 = fogWord_1(11U, kernelContext_6);

#line 316
    float _S78 = dot(_S77, p_0);

#line 316
    float4 _S79 = fogWord_1(12U, kernelContext_6);

#line 316
    float _S80 = dot(_S79, p_0);

#line 316
    float4 _S81 = fogWord_1(13U, kernelContext_6);
    float _S82 = dot(_S81, p_0);
    if(_S82 <= 0.0)
    {
        return 1.0;
    }
    float3 _S83 = float3(_S76, _S78, _S80) / float3(_S82) ;

#line 322
    float4 _S84 = fogWord_1(141U, kernelContext_6);

    uint _S85 = min(uint(_S84.x), 4U);
    float away_0 = length(relative_0);

#line 325
    uint index_4 = 0U;

    for(;;)
    {

#line 327
        bool _S86 = index_4 < _S85;

#line 327
        _S73 = _S86;

#line 327
        bool _S87;

#line 327
        if(_S86)
        {

#line 327
            float4 _S88 = fogWord_1(143U + 2U * index_4, kernelContext_6);

#line 327
            _S87 = away_0 >= (_S88.w);

#line 327
        }
        else
        {

#line 327
            _S87 = false;

#line 327
        }

#line 327
        if(_S87)
        {
        }
        else
        {

#line 327
            break;
        }

#line 327
        index_4 = index_4 + 1U;

#line 327
    }

#line 327
    float own_0;

#line 332
    if(_S73)
    {

#line 332
        float4 _S89 = fogWord_1(143U + 2U * index_4, kernelContext_6);

        float reach_0 = _S89.w;
        float _S90 = max(reach_0 * _S84.y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((away_0 - (reach_0 - _S90)) / _S90);
        if((index_4 + 1U) == _S85)
        {

#line 337
            own_0 = _S84.z;

#line 337
        }
        else
        {

#line 337
            own_0 = 1.0;

#line 337
        }

#line 337
        own_0 = own_1 * own_0;

#line 332
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 332
        own_0 = 1.0;

#line 332
    }

#line 332
    uint step_0 = 0U;

#line 332
    float visible_0 = 0.0;

#line 342
    for(;;)
    {

#line 342
        if(step_0 < 2U)
        {
        }
        else
        {

#line 342
            break;
        }

#line 342
        float share_0;

        if(step_0 == 0U)
        {

#line 344
            share_0 = own_0;

#line 344
        }
        else
        {

#line 344
            share_0 = 1.0 - own_0;

#line 344
        }
        if(share_0 > 0.0)
        {

#line 345
            float _S91 = fogMapVisibility_0(index_4 + step_0, _S85, _S83, kernelContext_6);

#line 345
            visible_0 = visible_0 + share_0 * _S91;

#line 345
        }

#line 342
        step_0 = step_0 + 1U;

#line 342
    }

#line 350
    return visible_0;
}


#line 124
float3 fogIndirectPoint_0(uint3 cell_0, float4 dims_0, KernelContext_0 thread* kernelContext_7)
{

#line 124
    float4 _S92 = fogWord_1(153U + ((cell_0.z * uint(dims_0.y) + cell_0.y) * uint(dims_0.x) + cell_0.x), kernelContext_7);


    return _S92.xyz;
}

float3 fogIndirectAt_0(float3 world_1, KernelContext_0 thread* kernelContext_8)
{

#line 130
    float4 _S93 = fogWord_1(151U, kernelContext_8);

#line 130
    float4 _S94 = fogWord_1(152U, kernelContext_8);

#line 135
    float3 _S95 = _S94.xyz;

#line 135
    float3 coordinate_0 = clamp((world_1 - _S93.xyz) / float3(max(_S93.w, 9.99999997475242708e-07)) , float3(0.0) , _S95 - float3(1.0) );
    float3 lowF_0 = floor(coordinate_0);
    uint3 _S96 = uint3(lowF_0);

#line 137
    uint3 _S97 = uint3(1U) ;
    uint3 high_0 = min(_S96 + _S97, uint3(_S95) - _S97);
    float3 t_2 = coordinate_0 - lowF_0;
    uint _S98 = _S96.x;

#line 140
    uint _S99 = _S96.y;

#line 140
    uint _S100 = _S96.z;

#line 140
    float3 _S101 = fogIndirectPoint_0(uint3(_S98, _S99, _S100), _S94, kernelContext_8);
    uint _S102 = high_0.x;

#line 141
    float3 _S103 = fogIndirectPoint_0(uint3(_S102, _S99, _S100), _S94, kernelContext_8);
    uint _S104 = high_0.y;

#line 142
    float3 _S105 = fogIndirectPoint_0(uint3(_S98, _S104, _S100), _S94, kernelContext_8);

#line 142
    float3 _S106 = fogIndirectPoint_0(uint3(_S102, _S104, _S100), _S94, kernelContext_8);

    uint _S107 = high_0.z;

#line 144
    float3 _S108 = fogIndirectPoint_0(uint3(_S98, _S99, _S107), _S94, kernelContext_8);

#line 144
    float3 _S109 = fogIndirectPoint_0(uint3(_S102, _S99, _S107), _S94, kernelContext_8);

#line 144
    float3 _S110 = fogIndirectPoint_0(uint3(_S98, _S104, _S107), _S94, kernelContext_8);

#line 144
    float3 _S111 = fogIndirectPoint_0(uint3(_S102, _S104, _S107), _S94, kernelContext_8);

#line 144
    float3 _S112 = float3(t_2.x) ;



    float3 x00_0 = _S101 + (_S103 - _S101) * _S112;

    float3 x01_0 = _S108 + (_S109 - _S108) * _S112;

#line 150
    float3 _S113 = float3(t_2.y) ;

    float3 y0_1 = x00_0 + (_S105 + (_S106 - _S105) * _S112 - x00_0) * _S113;

    return y0_1 + (x01_0 + (_S110 + (_S111 - _S110) * _S112 - x01_0) * _S113 - y0_1) * float3(t_2.z) ;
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


#line 355 "src/rendering/fog/shaders/fog_march.slang"
bool fogLampList_0(float2 ndc_0, float viewDepth_1, uint thread* first_1, uint thread* count_1, KernelContext_0 thread* kernelContext_9)
{

#line 355
    float4 _S114 = fogWord_0(97U, kernelContext_9);

#line 355
    float4 _S115 = fogWord_0(98U, kernelContext_9);

#line 355
    float4 _S116 = fogWord_0(99U, kernelContext_9);

#line 355
    float4 _S117 = fogWord_0(100U, kernelContext_9);

#line 361
    thread ClusterGrid_0 grid_2;
    uint3 _S118 = uint3(_S115.xyz);

#line 362
    (&grid_2)->dimensions_0 = _S118;
    (&grid_2)->maxLightsPerCluster_0 = uint(_S114.z);
    (&grid_2)->nearPlane_0 = _S116.x;
    (&grid_2)->farPlane_0 = _S116.y;
    (&grid_2)->sliceScale_0 = _S116.z;
    (&grid_2)->sliceBias_0 = _S116.w;
    *first_1 = 0U;
    *count_1 = 0U;

    uint2 tile_0 = min(uint2(float2(ndc_0.x * 0.5 + 0.5, 0.5 - ndc_0.y * 0.5) * _S115.xy), _S118.xy - uint2(1U) );

#line 371
    thread ClusterGrid_0 _S119 = grid_2;

#line 371
    uint _S120 = clusterSliceOf_0(&_S119, viewDepth_1);
    uint3 coord_1 = uint3(tile_0, _S120);

#line 372
    thread ClusterGrid_0 _S121 = grid_2;

#line 372
    uint _S122 = clusterIndexOf_0(&_S121, coord_1);
    uint header_0 = _S122 * uint(_S114.w);
    if(header_0 >= uint(_S117.x))
    {
        return false;
    }
    uint2 list_0 = kernelContext_9->cyFogSet_0->clusterHeaders_0[header_0];
    *first_1 = list_0.x;
    uint _S123 = min(list_0.y, min((&grid_2)->maxLightsPerCluster_0, 64U));

#line 380
    *count_1 = _S123;

#line 380
    bool _S124;
    if(_S123 > 0U)
    {

#line 381
        _S124 = (*first_1) < uint(_S117.y);

#line 381
    }
    else
    {

#line 381
        _S124 = false;

#line 381
    }

#line 381
    return _S124;
}


#line 423
float fogMeanInverseSquare_0(float3 towards_0, float3 direction_2, float length_0, float radius_0)
{
    float along_0 = dot(towards_0, direction_2);

    float _S125 = max(sqrt(max(dot(towards_0, towards_0) - along_0 * along_0, 0.0)), radius_0);
    float _S126 = max(length_0, 0.00009999999747379);


    float _S127 = _S125 * _S126;

#line 431
    return atan2(_S127, _S125 * _S125 + (-0.5 * _S126 - along_0) * (0.5 * _S126 - along_0)) / _S127;
}


#line 384
float fogLampLit_0(float reference_2, float2 texel_3, float4 tile_1, KernelContext_0 thread* kernelContext_10)
{

    int3 _S128 = int3(int2(tile_1.xy + clamp(texel_3, float2(0.0) , float2((tile_1.z - 1.0)) )), int(0));

#line 387
    float _S129;

#line 387
    if(reference_2 >= ((kernelContext_10->cyFogSet_0->lampShadows_0).read(vec<uint,2>(((_S128)).xy), uint(((_S128)).z)).x))
    {

#line 387
        _S129 = 1.0;

#line 387
    }
    else
    {

#line 387
        _S129 = 0.0;

)cy_msl"
    R"cy_msl(#line 387
    }

#line 387
    return _S129;
}


float fogLampVisibility_0(uint slot_0, float3 relative_1, float3 toLamp_0, float distance_0, KernelContext_0 thread* kernelContext_11)
{

#line 391
    float4 _S130 = fogWord_1(97U, kernelContext_11);

    if(slot_0 >= (min(uint(_S130.y), 8U)))
    {
        return 1.0;
    }
    uint base_1 = 101U + slot_0 * 5U;

#line 397
    float4 _S131 = fogWord_1(base_1 + 4U, kernelContext_11);

    float4 p_1 = float4(relative_1 + toLamp_0 * float3((_S131.w / max(distance_0, 0.00009999999747379))) , 1.0);

#line 399
    float4 _S132 = fogWord_1(base_1, kernelContext_11);
    float _S133 = dot(_S132, p_1);

#line 400
    float4 _S134 = fogWord_1(base_1 + 1U, kernelContext_11);

#line 400
    float _S135 = dot(_S134, p_1);

#line 400
    float4 _S136 = fogWord_1(base_1 + 2U, kernelContext_11);
    float _S137 = dot(_S136, p_1);

#line 401
    float4 _S138 = fogWord_1(base_1 + 3U, kernelContext_11);

#line 401
    float _S139 = dot(_S138, p_1);
    if(_S139 <= 0.0)
    {
        return 1.0;
    }
    float2 uv_2 = float2(_S133, _S135) / float2(_S139) ;
    float _S140 = uv_2.x;

#line 407
    bool _S141;

#line 407
    if(_S140 < 0.0)
    {

#line 407
        _S141 = true;

#line 407
    }
    else
    {

#line 407
        _S141 = _S140 > 1.0;

#line 407
    }

#line 407
    if(_S141)
    {

#line 407
        _S141 = true;

#line 407
    }
    else
    {

#line 407
        _S141 = (uv_2.y) < 0.0;

#line 407
    }

#line 407
    if(_S141)
    {

#line 407
        _S141 = true;

#line 407
    }
    else
    {

#line 407
        _S141 = (uv_2.y) > 1.0;

#line 407
    }

#line 407
    if(_S141)
    {
        return 1.0;
    }
    float reference_3 = _S137 / _S139;
    float2 t_3 = uv_2 * float2(_S131.z)  - float2(0.5) ;
    float2 f_1 = floor(t_3);
    float2 a_1 = t_3 - f_1;

#line 414
    float _S142 = fogLampLit_0(reference_3, f_1, _S131, kernelContext_11);

#line 414
    float _S143 = fogLampLit_0(reference_3, f_1 + float2(1.0, 0.0), _S131, kernelContext_11);

    float _S144 = a_1.x;

#line 415
    float top_1 = mix(_S142, _S143, _S144);

#line 415
    float _S145 = fogLampLit_0(reference_3, f_1 + float2(0.0, 1.0), _S131, kernelContext_11);

#line 415
    float _S146 = fogLampLit_0(reference_3, f_1 + float2(1.0, 1.0), _S131, kernelContext_11);



    return mix(top_1, mix(_S145, _S146, _S144), a_1.y);
}


#line 435
float3 fogLampAt_0(const Light_0 thread* lamp_0, float3 middle_0, float3 direction_3, float length_1, float radius_1, float g_2, KernelContext_0 thread* kernelContext_12)
{

#line 435
    uint _S147 = lamp_0->kind_0;

    bool _S148 = (lamp_0->kind_0) == 2U;

#line 437
    bool cone_0;

#line 437
    if(_S148)
    {

#line 437
        cone_0 = true;

#line 437
    }
    else
    {

#line 437
        cone_0 = _S147 == 3U;

#line 437
    }

#line 437
    bool _S149;
    if(!cone_0)
    {

#line 438
        _S149 = _S147 != 1U;

#line 438
    }
    else
    {

#line 438
        _S149 = false;

#line 438
    }

#line 438
    if(_S149)
    {
        return float3(0.0) ;
    }
    float3 towards_1 = lamp_0->positionRelativeToCamera_0 - middle_0;
    float squared_1 = dot(towards_1, towards_1);
    float3 toLamp_1 = towards_1 * float3(rsqrt(max(squared_1, 9.99999993922529029e-09))) ;
    float factor_0 = squared_1 / max(lamp_0->range_0 * lamp_0->range_0, 9.99999997475242708e-07);
    float window_0 = saturate(1.0 - factor_0 * factor_0);
    float shape_6 = window_0 * window_0;

#line 447
    float shape_7;
    if(cone_0)
    {
        float edge_0 = saturate(- dot(toLamp_1, lamp_0->direction_0) * lamp_0->spotScaleBias_0.x + lamp_0->spotScaleBias_0.y);

        if(_S148)
        {

#line 452
            shape_7 = edge_0 * edge_0;

#line 452
        }
        else
        {

#line 452
            shape_7 = edge_0;

#line 452
        }

#line 452
        shape_7 = shape_6 * shape_7;

#line 448
    }
    else
    {

#line 448
        shape_7 = shape_6;

#line 448
    }

#line 454
    if(shape_7 <= 0.0)
    {
        return float3(0.0) ;
    }

    float _S150 = lamp_0->intensity_0 * shape_7 * fogMeanInverseSquare_0(towards_1, direction_3, length_1, radius_1) * fogPhase_0(g_2, dot(direction_3, toLamp_1));

#line 459
    float _S151 = fogLampVisibility_0(lamp_0->shapeWord_0, middle_0, towards_1, sqrt(squared_1), kernelContext_12);


    return lamp_0->color_0 * float3((_S150 * _S151)) ;
}


float3 fogLampLight_0(const FogMediumSample_0 thread* medium_0, float2 ndc_1, float viewDepth_2, float3 middle_1, float3 direction_4, float length_2, float radius_2, KernelContext_0 thread* kernelContext_13)
{

    thread uint first_2 = 0U;
    thread uint count_2 = 0U;

#line 470
    float _S152 = medium_0->scattered_0;

#line 470
    bool _S153;
    if((medium_0->scattered_0) <= 0.0)
    {

#line 471
        _S153 = true;

#line 471
    }
    else
    {

#line 471
        bool _S154 = fogLampList_0(ndc_1, viewDepth_2, &first_2, &count_2, kernelContext_13);

#line 471
        _S153 = !_S154;

#line 471
    }

#line 471
    if(_S153)
    {
        return float3(0.0) ;
    }
    float _S155 = medium_0->scatteredAnisotropy_0 / max(_S152, 9.99999971718068537e-10);

#line 475
    float4 _S156 = fogWord_0(97U, kernelContext_13);
    uint _S157 = uint(_S156.x);

#line 476
    float4 _S158 = fogWord_0(100U, kernelContext_13);
    uint _S159 = uint(_S158.y);
    float3 _S160 = float3(0.0) ;

)cy_msl"
    R"cy_msl(#line 478
    uint entry_0 = 0U;

#line 478
    float3 arriving_0 = _S160;
    for(;;)
    {

#line 479
        if(entry_0 < 64U)
        {
        }
        else
        {

#line 479
            break;
        }
        if(entry_0 >= count_2)
        {

#line 481
            _S153 = true;

#line 481
        }
        else
        {

#line 481
            _S153 = (first_2 + entry_0) >= _S159;

#line 481
        }

#line 481
        if(_S153)
        {
            break;
        }
        uint index_5 = kernelContext_13->cyFogSet_0->clusterIndices_0[first_2 + entry_0];
        if(index_5 < _S157)
        {

#line 486
            thread Light_0 _S161 = kernelContext_13->cyFogSet_0->lights_0[index_5];

#line 486
            float3 _S162 = fogLampAt_0(&_S161, middle_1, direction_4, length_2, radius_2, _S155, kernelContext_13);

#line 486
            arriving_0 = arriving_0 + _S162;

#line 486
        }

#line 479
        entry_0 = entry_0 + 1U;

#line 479
    }

#line 491
    return medium_0->scattering_0 * arriving_0;
}


#line 525
[[kernel]] void cyVolumetricFog(uint3 id_0 [[thread_position_in_grid]], CyFogSet_default_0 constant* cyFogSet_1 [[buffer(0)]])
{

#line 525
    thread KernelContext_0 kernelContext_14;

#line 525
    (&kernelContext_14)->cyFogSet_0 = cyFogSet_1;

#line 525
    float4 _S163 = fogWord_0(0U, &kernelContext_14);

#line 525
    float4 _S164 = fogWord_0(1U, &kernelContext_14);

#line 525
    float4 _S165 = fogWord_0(2U, &kernelContext_14);

#line 525
    float4 _S166 = fogWord_0(3U, &kernelContext_14);

#line 525
    float4 _S167 = fogWord_0(4U, &kernelContext_14);

#line 532
    uint width_1 = uint(_S166.x);
    uint height_0 = uint(_S166.y);
    uint _S168 = uint(_S166.z);
    uint _S169 = id_0.x;

#line 535
    bool _S170;

#line 535
    if(_S169 == 0U)
    {

#line 535
        _S170 = (id_0.y) == 0U;

#line 535
    }
    else
    {

#line 535
        _S170 = false;

#line 535
    }

#line 535
    uint slice_4;

#line 535
    if(_S170)
    {

#line 535
        slice_4 = 0U;

#line 540
        for(;;)
        {

#line 540
            if(slice_4 < 4U)
            {
            }
            else
            {

#line 540
                break;
            }
            float4 device* _S171 = (&kernelContext_14)->cyFogSet_0->table_0+slice_4;

#line 542
            float4 _S172 = fogWord_0(slice_4, &kernelContext_14);

#line 542
            *_S171 = _S172;

#line 540
            slice_4 = slice_4 + 1U;

#line 540
        }



        *((&kernelContext_14)->cyFogSet_0->table_0+4U) = float4(_S167.x, _S167.y, 1.0, 0.0);

#line 535
    }

#line 552
    if(_S169 >= width_1)
    {

#line 552
        _S170 = true;

#line 552
    }
    else
    {

#line 552
        _S170 = (id_0.y) >= height_0;

#line 552
    }

#line 552
    if(_S170)
    {
        return;
    }

    float _S173 = float(width_1);

#line 557
    float ndcX_0 = (float(_S169) + 0.5) / _S173 * 2.0 - 1.0;
    uint _S174 = id_0.y;

#line 558
    float ndcY_0 = (float(_S174) + 0.5) / float(height_0) * 2.0 - 1.0;

    float3 _S175 = _S163.xyz;

#line 560
    float _S176 = _S164.w;

#line 560
    float3 direction_5 = normalize(_S175 + _S164.xyz * float3((ndcX_0 * _S176))  + _S165.xyz * float3((ndcY_0 * _S165.w)) );
    float _S177 = max(dot(direction_5, _S175), 0.00100000004749745);

#line 561
    float4 _S178 = fogWord_0(7U, &kernelContext_14);

    float _S179 = dot(direction_5, _S178.xyz);

#line 563
    float4 _S180 = fogWord_0(5U, &kernelContext_14);
    float3 _S181 = _S180.xyz;

#line 564
    float4 _S182 = fogWord_0(6U, &kernelContext_14);
    float3 _S183 = _S182.xyz;

#line 565
    float4 _S184 = fogWord_0(8U, &kernelContext_14);
    float3 _S185 = _S184.xyz;

#line 566
    float4 _S186 = fogWord_0(9U, &kernelContext_14);
    float3 _S187 = _S186.xyz;

#line 567
    float4 _S188 = fogWord_0(9U, &kernelContext_14);

    bool _S189 = (_S188.w) > 0.5;

#line 569
    float4 _S190 = fogWord_0(8U, &kernelContext_14);
    bool _S191 = (_S190.w) > 0.5;
    float _S192 = _S176 / _S173;
    uint _S193 = max(uint(_S167.z), 1U);



    bool _S194 = (_S167.w) > 0.5;
    float3 _S195 = float3(1.0) ;



    float3 _S196 = float3(0.0) ;

#line 581
    float previous_0 = 0.0;

#line 581
    slice_4 = 0U;

#line 581
    float3 carried_0 = _S195;

#line 581
    float3 scattered_2 = _S196;
    for(;;)
    {

#line 582
        if(slice_4 < _S168)
        {
        }
        else
        {

#line 582
            break;
        }
        float distance_1 = fogSliceDepth_0(_S166, _S167, slice_4) / _S177;
        float _S197 = max(distance_1 - previous_0, 0.0) / float(_S193);

        thread float3 airExtinction_0 = _S196;
        thread float3 airSource_0 = _S196;
        if(_S194)
        {

#line 589
            fogAirStretch_0(direction_5, previous_0, distance_1, &airExtinction_0, &airSource_0, &kernelContext_14);

#line 589
        }

#line 589
        uint sub_0 = 0U;

#line 594
        for(;;)
        {

#line 594
            if(sub_0 < _S193)
            {
            }
            else
            {

#line 594
                break;
            }
            float along_1 = previous_0 + (float(sub_0) + 0.5) * _S197;
            float3 point_0 = _S181 + direction_5 * float3(along_1) ;
            float3 _S198 = point_0 + _S183;

)cy_msl"
    R"cy_msl(#line 598
            FogMediumSample_0 _S199 = fogSampleMedium_0(_S198, _S179, &kernelContext_14);

#line 598
            float _S200 = fogShadowVisibility_0(point_0, &kernelContext_14);

#line 598
            float3 lit_0;

            if(_S189)
            {

#line 600
                float3 _S201 = fogIndirectAt_0(_S198, &kernelContext_14);

#line 600
                lit_0 = _S201;

#line 600
            }
            else
            {

#line 600
                lit_0 = _S187;

#line 600
            }

            float3 source_1 = _S199.sunScattering_0 * _S185 * float3(_S200)  + _S199.scattering_0 * lit_0 + _S199.emission_0;

#line 602
            float3 source_2;
            if(_S191)
            {
                float2 _S202 = float2(ndcX_0, ndcY_0);

#line 605
                float _S203 = along_1 * _S177;

                float _S204 = max(along_1 * _S192, 0.05000000074505806);

#line 607
                thread FogMediumSample_0 _S205 = _S199;

#line 607
                float3 _S206 = fogLampLight_0(&_S205, _S202, _S203, point_0, direction_5, _S197, _S204, &kernelContext_14);

#line 607
                source_2 = source_1 + _S206;

#line 603
            }
            else
            {

#line 603
                source_2 = source_1;

#line 603
            }

#line 611
            float3 extinction3_0 = (float3(max(_S199.extinction_1, 0.0))  + airExtinction_0) * float3(_S197) ;
            float3 transmitted_0 = exp(- extinction3_0);
            float3 sigma_0 = max(float3(_S199.extinction_1)  + airExtinction_0, float3(9.99999997475242708e-07) );

#line 613
            float _S207;

            if((extinction3_0.x) > 9.99999997475242708e-07)
            {

#line 615
                _S207 = (1.0 - transmitted_0.x) / sigma_0.x;

#line 615
            }
            else
            {

#line 615
                _S207 = _S197;

#line 615
            }

#line 615
            float _S208;
            if((extinction3_0.y) > 9.99999997475242708e-07)
            {

#line 616
                _S208 = (1.0 - transmitted_0.y) / sigma_0.y;

#line 616
            }
            else
            {

#line 616
                _S208 = _S197;

#line 616
            }

#line 616
            float _S209;
            if((extinction3_0.z) > 9.99999997475242708e-07)
            {

#line 617
                _S209 = (1.0 - transmitted_0.z) / sigma_0.z;

#line 617
            }
            else
            {

#line 617
                _S209 = _S197;

#line 617
            }
            float3 scattered_3 = scattered_2 + (source_2 + airSource_0) * float3(_S207, _S208, _S209) * carried_0;
            float3 carried_1 = carried_0 * transmitted_0;

#line 594
            sub_0 = sub_0 + 1U;

#line 594
            carried_0 = carried_1;

#line 594
            scattered_2 = scattered_3;

#line 594
        }

#line 634
        uint _S210 = 5U + (slice_4 * height_0 * width_1 + _S174 * width_1 + _S169) * 2U;

#line 634
        *((&kernelContext_14)->cyFogSet_0->table_0+_S210) = float4(carried_0, 0.0);
        *((&kernelContext_14)->cyFogSet_0->table_0+(_S210 + 1U)) = float4(scattered_2, 0.0);

#line 582
        uint slice_5 = slice_4 + 1U;

#line 582
        previous_0 = distance_1;

#line 582
        slice_4 = slice_5;

#line 582
    }

#line 642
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
