#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

#include <array>

namespace cy::sample::world {

#ifndef CY_SAMPLE_WORLD_JOIN_MSL
#    define CY_SAMPLE_WORLD_JOIN_MSL
template <usize... Sizes>
constexpr auto join_msl(const char (&... parts)[Sizes]) {
    std::array<char, (Sizes + ...) - sizeof...(Sizes) + 1> output{};
    usize at = 0;
    const auto append = [&]<usize Size>(const char (&part)[Size]) {
        for (usize i = 0; i + 1 < Size; ++i) {
            output[at++] = part[i];
        }
    };
    (append(parts), ...);
    return output;
}
#endif

/// world_dive_fragment.metal, 71510 bytes.
inline const auto kWorldDiveFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 113 "world.slang"
struct WorldPush_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 row3_0;
    float4 light_0;
    float4 eye_0;
    float4 sun_0;
    float4 ambient_0;
};


#line 49 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct WorldCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
    uint device* decals_0;
};


#line 49
struct KernelContext_0
{
    WorldPush_0 constant* push_0;
    WorldCloudShadow_default_0 constant* cloudShadow_0;
};


#line 223 "world.slang"
uint WorldDecalSource_word_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cloudShadow_0->decals_0[index_0];
}


#line 119 "../../../src/rendering/shaders/cy/decal.slang"
float3 wordFloat3_0(uint index_1, KernelContext_0 thread* kernelContext_1)
{

#line 119
    uint _S1 = WorldDecalSource_word_0(index_1, kernelContext_1);

    float _S2 = (as_type<float>((_S1)));

#line 121
    uint _S3 = WorldDecalSource_word_0(index_1 + 1U, kernelContext_1);

#line 121
    float _S4 = (as_type<float>((_S3)));

#line 121
    uint _S5 = WorldDecalSource_word_0(index_1 + 2U, kernelContext_1);

#line 121
    return float3(_S2, _S4, (as_type<float>((_S5))));
}


#line 114
float wordFloat_0(uint index_2, KernelContext_0 thread* kernelContext_2)
{

#line 114
    uint _S6 = WorldDecalSource_word_0(index_2, kernelContext_2);

    return (as_type<float>((_S6)));
}


#line 75
struct CyDecalReceiver_0
{
    float3 relativePosition_0;
    float3 geometricNormal_0;
    float eyeDistance_0;
    uint channels_0;
};


#line 89
struct CyDecalSurface_0
{
    float3 albedo_0;
    float roughness_0;
    float metallic_0;
    float3 emission_0;
    float3 normal_0;
};


#line 223 "world.slang"
uint WorldDecalSource_word_1(uint index_3, KernelContext_0 thread* kernelContext_3)
{
    return kernelContext_3->cloudShadow_0->decals_0[index_3];
}


#line 198 "../../../src/rendering/shaders/cy/decal.slang"
float cyDecalAngleFade_0(float cosine_0, float limit_0)
{

#line 198
    bool _S7;

    if(cosine_0 <= 0.0)
    {

#line 200
        _S7 = true;

#line 200
    }
    else
    {

#line 200
        _S7 = cosine_0 <= limit_0;

#line 200
    }

#line 200
    if(_S7)
    {
        return 0.0;
    }
    float _S8 = (cosine_0 - limit_0) / max(1.0 - limit_0, 0.00009999999747379);
    return _S8 * _S8 * (3.0 - 2.0 * _S8);
}


float cyDecalDistanceFade_0(float metres_0, float start_0, float end_0)
{
    float _S9 = max(end_0, start_0 + 0.00009999999747379);
    if(metres_0 <= start_0)
    {
        return 1.0;
    }
    if(metres_0 >= _S9)
    {
        return 0.0;
    }
    float _S10 = 1.0 - (metres_0 - start_0) / (_S9 - start_0);
    return _S10 * _S10 * (3.0 - 2.0 * _S10);
}


#line 231 "world.slang"
float4 WorldDecalSource_image_0(uint slot_0, float2 uv_0, float3 axisX_0, float3 axisY_0)
{
    return float4(1.0) ;
}


#line 227
float WorldDecalSource_mask_0(uint slot_1, float2 uv_1)
{
    return 1.0;
}


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S11 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_0 = _S11;
    v_0.x = v_0.x + _S11.y * _S11.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    uint3 _S12 = v_0 ^ (v_0 >> (uint3(16U) ));

#line 21
    v_0 = _S12;
    v_0.x = v_0.x + _S12.y * _S12.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    return v_0;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S13 = floor(position_0);
    float3 _S14 = position_0 - _S13;
    float3 _S15 = _S14 * _S14 * (float3(3.0)  - float3(2.0)  * _S14);
    uint3 _S16 = uint3(int3(_S13) + int3(int(1024)) );

#line 41
    uint corner_0 = 0U;

#line 41
    float result_0 = 0.0;


    for(;;)
    {

#line 44
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 44
            break;
        }
        uint3 _S17 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S18 = mix(float3(1.0)  - _S15, _S15, float3(_S17));
        float result_1 = result_0 + float((hashPcg3d_0(_S16 + _S17).x) >> 8U) * 5.9604644775390625e-08 * _S18.x * _S18.y * _S18.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_0 = result_1;

#line 44
    }

#line 51
    return result_0;
}


#line 153 "../../../src/rendering/shaders/cy/decal.slang"
float decalFbm_0(float2 uv_2, float frequency_0, uint seed_0)
{
    float _S19 = float(seed_0 % 4096U) * 1.61800003051757812;

#line 155
    uint octave_0 = 0U;

#line 155
    float scale_0 = frequency_0;

#line 155
    float amplitude_0 = 0.5;

#line 155
    float sum_0 = 0.0;



    for(;;)
    {

#line 159
        if(octave_0 < 3U)
        {
        }
        else
        {

#line 159
            break;
        }
        float sum_1 = sum_0 + valueNoise_0(float3(uv_2 * float2(scale_0) , _S19)) * amplitude_0;
        float amplitude_1 = amplitude_0 * 0.5;
        float scale_1 = scale_0 * 2.02999997138977051;

#line 159
        octave_0 = octave_0 + 1U;

#line 159
        scale_0 = scale_1;

#line 159
        amplitude_0 = amplitude_1;

#line 159
        sum_0 = sum_1;

#line 159
    }

#line 165
    return sum_0 / 0.875;
}


#line 173
float cyDecalShapeCoverage_0(uint shape_0, float2 uv_3, float a_0, float b_0, uint seed_1)
{
    float _S20 = length(uv_3 - float2(0.5) ) * 2.0;
    if(shape_0 == 1U)
    {

)cy_msl",
    R"cy_msl(        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S20 + (decalFbm_0(uv_3, a_0, seed_1) - 0.5) * b_0);
    }
    if(shape_0 == 2U)
    {

        return 1.0 - smoothstep(b_0 * 0.69999998807907104, b_0, abs(_S20 - a_0));
    }
    if(shape_0 == 3U)
    {

        return smoothstep(b_0, b_0 + 0.11999999731779099, decalFbm_0(uv_3, a_0, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S20));
    }
    return 1.0;
}


#line 226
void cyApplyDecal_0(uint rank_0, const CyDecalReceiver_0 thread* receiver_0, CyDecalSurface_0 thread* surface_0, KernelContext_0 thread* kernelContext_4)
{

#line 227
    uint _S21 = WorldDecalSource_word_1(4U, kernelContext_4);

    uint _S22 = _S21 + rank_0 * 36U;

#line 229
    uint _S23 = WorldDecalSource_word_1(_S22 + 28U, kernelContext_4);
    if((_S23 & (receiver_0->channels_0)) == 0U)
    {
        return;
    }

#line 232
    float3 _S24 = wordFloat3_0(_S22 + 4U, kernelContext_4);

#line 232
    float3 _S25 = wordFloat3_0(_S22 + 8U, kernelContext_4);

#line 232
    float3 _S26 = wordFloat3_0(_S22 + 12U, kernelContext_4);

#line 232
    float3 _S27 = receiver_0->relativePosition_0;

#line 232
    float3 _S28 = wordFloat3_0(_S22, kernelContext_4);

#line 237
    float3 _S29 = _S27 - _S28;
    float _S30 = dot(_S29, _S24);

#line 238
    float _S31 = dot(_S29, _S25);

#line 238
    float _S32 = dot(_S29, _S26);


    if(any((abs(float3(_S30, _S31, _S32))) > (float3(1.0) )))
    {
        return;
    }



    float _S33 = dot(receiver_0->geometricNormal_0, normalize(_S26));

#line 248
    float _S34 = wordFloat_0(_S22 + 3U, kernelContext_4);

#line 248
    float weight_0 = cyDecalAngleFade_0(_S33, _S34);

#line 248
    float _S35 = receiver_0->eyeDistance_0;

#line 248
    float _S36 = wordFloat_0(_S22 + 24U, kernelContext_4);

#line 248
    float _S37 = wordFloat_0(_S22 + 25U, kernelContext_4);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S35, _S36, _S37);

#line 249
    float _S38 = wordFloat_0(_S22 + 34U, kernelContext_4);

#line 249
    float weight_2;


    if(_S38 > 0.0)
    {

#line 252
        weight_2 = weight_1 * (1.0 - smoothstep(1.0 - _S38, 1.0, abs(_S32)));

#line 252
    }
    else
    {

#line 252
        weight_2 = weight_1;

#line 252
    }



    if(weight_2 <= 0.0)
    {
        return;
    }

#line 258
    float2 _S39 = float2(0.5) ;


    float2 _S40 = float2(_S30, _S31) * _S39 + _S39;

#line 261
    uint _S41 = WorldDecalSource_word_1(_S22 + 29U, kernelContext_4);

#line 261
    float _S42 = wordFloat_0(_S22 + 30U, kernelContext_4);

#line 261
    float _S43 = wordFloat_0(_S22 + 31U, kernelContext_4);

#line 261
    uint _S44 = WorldDecalSource_word_1(_S22 + 35U, kernelContext_4);

#line 261
    uint _S45 = WorldDecalSource_word_1(_S22 + 32U, kernelContext_4);

#line 267
    thread float4 painted_0 = float4(1.0) ;
    if(_S45 != 4294967295U)
    {
        if((_S45 & 2147483648U) != 0U)
        {
            painted_0 = WorldDecalSource_image_0(_S45 & 2147483647U, _S40, _S24, _S25);

#line 270
        }
        else
        {



            painted_0.w = WorldDecalSource_mask_0(_S45, _S40);

#line 270
        }

#line 268
    }

#line 280
    float _S46 = weight_2 * (cyDecalShapeCoverage_0(_S41, _S40, _S42, _S43, _S44) * painted_0.w);
    if(_S46 <= 0.0)
    {
        return;
    }

#line 283
    float3 _S47 = wordFloat3_0(_S22 + 16U, kernelContext_4);


    float3 _S48 = _S47 * painted_0.xyz;

#line 286
    float3 _S49 = wordFloat3_0(_S22 + 20U, kernelContext_4);

    float3 _S50 = surface_0->albedo_0;

#line 288
    float _S51 = wordFloat_0(_S22 + 7U, kernelContext_4);

#line 288
    surface_0->albedo_0 = mix(_S50, _S48, float3((_S46 * _S51)) );
    float _S52 = surface_0->roughness_0;

#line 289
    float _S53 = wordFloat_0(_S22 + 19U, kernelContext_4);

#line 289
    float _S54 = wordFloat_0(_S22 + 11U, kernelContext_4);

#line 289
    surface_0->roughness_0 = mix(_S52, _S53, _S46 * _S54);

    float _S55 = surface_0->metallic_0;

#line 291
    float _S56 = wordFloat_0(_S22 + 23U, kernelContext_4);

#line 291
    float _S57 = wordFloat_0(_S22 + 26U, kernelContext_4);

#line 291
    surface_0->metallic_0 = mix(_S55, _S56, _S46 * _S57);

    float3 _S58 = surface_0->emission_0;

#line 293
    float _S59 = wordFloat_0(_S22 + 27U, kernelContext_4);

#line 293
    surface_0->emission_0 = mix(_S58, _S49, float3((_S46 * _S59)) );

#line 293
    float _S60 = wordFloat_0(_S22 + 33U, kernelContext_4);

#line 293
    float _S61 = wordFloat_0(_S22 + 15U, kernelContext_4);

#line 301
    float _S62 = _S60 * _S61 * weight_2;
    if(_S62 > 0.0)
    {

        float2 _S63 = float2(0.00390625, 0.0);

        float2 _S64 = float2(0.0, 0.00390625);



        float3 _S65 = float3(_S62)  * (float3(((cyDecalShapeCoverage_0(_S41, _S40 + _S63, _S42, _S43, _S44) - cyDecalShapeCoverage_0(_S41, _S40 - _S63, _S42, _S43, _S44)) / 0.0078125 * (length(_S24) * 0.5)))  * normalize(_S24) + float3(((cyDecalShapeCoverage_0(_S41, _S40 + _S64, _S42, _S43, _S44) - cyDecalShapeCoverage_0(_S41, _S40 - _S64, _S42, _S43, _S44)) / 0.0078125 * (length(_S25) * 0.5)))  * normalize(_S25));


        surface_0->normal_0 = normalize(surface_0->normal_0 - (_S65 - surface_0->normal_0 * float3(dot(surface_0->normal_0, _S65)) ));

#line 302
    }

#line 316
    return;
}


#line 351
uint cyDecalTableListEntry_0(uint index_4, KernelContext_0 thread* kernelContext_5)
{

#line 351
    uint _S66 = WorldDecalSource_word_0(index_4, kernelContext_5);

    return _S66;
}


#line 10 "../../../src/rendering/shaders/cy/cluster.slang"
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


uint3 clusterCoordOf_0(const ClusterGrid_0 thread* grid_1, uint2 pixel_0, uint2 renderExtent_0, float viewDepth_1)
{
    uint2 _S67 = grid_1->dimensions_0.xy;
    uint2 _S68 = min(uint2(float2(pixel_0) / float2(renderExtent_0) * float2(_S67)), _S67 - uint2(1U) );

#line 31
    uint _S69 = clusterSliceOf_0(grid_1, viewDepth_1);

#line 31
    return uint3(_S68, _S69);
}



uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_2, uint3 coord_0)
{
    return coord_0.x + grid_2->dimensions_0.x * (coord_0.y + grid_2->dimensions_0.y * coord_0.z);
}


#line 323 "../../../src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(float3 relativePosition_1, float2 pixel_1, KernelContext_0 thread* kernelContext_6)
{

#line 323
    uint _S70 = WorldDecalSource_word_1(5U, kernelContext_6);

    if(_S70 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

)cy_msl",
    R"cy_msl(#line 329
    uint _S71 = WorldDecalSource_word_1(8U, kernelContext_6);

#line 329
    uint _S72 = WorldDecalSource_word_1(9U, kernelContext_6);

#line 329
    uint _S73 = WorldDecalSource_word_1(10U, kernelContext_6);
    (&grid_3)->dimensions_0 = uint3(_S71, _S72, _S73);

#line 330
    uint _S74 = WorldDecalSource_word_1(11U, kernelContext_6);
    (&grid_3)->maxLightsPerCluster_0 = _S74;

#line 331
    float _S75 = wordFloat_0(12U, kernelContext_6);
    (&grid_3)->sliceScale_0 = _S75;

#line 332
    float _S76 = wordFloat_0(13U, kernelContext_6);
    (&grid_3)->sliceBias_0 = _S76;

#line 333
    float _S77 = wordFloat_0(14U, kernelContext_6);
    (&grid_3)->nearPlane_0 = _S77;

#line 334
    float _S78 = wordFloat_0(15U, kernelContext_6);
    (&grid_3)->farPlane_0 = _S78;
    if(_S73 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 338
    uint _S79 = WorldDecalSource_word_1(16U, kernelContext_6);

#line 338
    uint _S80 = WorldDecalSource_word_1(17U, kernelContext_6);

    uint2 _S81 = uint2(_S79, _S80);

#line 340
    float3 _S82 = wordFloat3_0(18U, kernelContext_6);

#line 340
    float _S83 = wordFloat_0(21U, kernelContext_6);
    float4 _S84 = float4(_S82, _S83);
    float _S85 = dot(_S84.xyz, relativePosition_1) + _S84.w;
    uint2 _S86 = uint2(pixel_1);

#line 343
    thread ClusterGrid_0 _S87 = grid_3;

#line 343
    uint3 _S88 = clusterCoordOf_0(&_S87, _S86, _S81, _S85);

#line 343
    thread ClusterGrid_0 _S89 = grid_3;

#line 343
    uint _S90 = clusterIndexOf_0(&_S89, _S88);

#line 343
    uint _S91 = WorldDecalSource_word_1(6U, kernelContext_6);

    uint _S92 = _S91 + _S90 * 2U;

#line 345
    uint _S93 = WorldDecalSource_word_1(_S92, kernelContext_6);

#line 345
    uint _S94 = WorldDecalSource_word_1(_S92 + 1U, kernelContext_6);
    return uint2(_S93, _S94);
}


#line 290 "world.slang"
uint WorldCloudBrickSource_word_0(uint index_5, KernelContext_0 thread* kernelContext_7)
{
    return kernelContext_7->cloudShadow_0->decals_0[index_5];
}


#line 21 "../../../src/rendering/shaders/cy/volumetric_cloud.slang"
float densityWord_0(uint3 p_0, uint width_0, uint height_0, uint base_0, KernelContext_0 thread* kernelContext_8)
{

#line 21
    uint _S95 = WorldCloudBrickSource_word_0(base_0 + (p_0.z * height_0 + p_0.y) * width_0 + p_0.x, kernelContext_8);

    return (as_type<float>((_S95)));
}


#line 37
struct CloudBrick_0
{
    uint width_1;
    uint height_1;
    uint base_1;
    float bottom_0;
    float top_0;
    float radius_0;
    float eyeAltitude_0;
    float planetRadius_0;
    float nearRadius_0;
    float nearCells_0;
    float2 latticeOrigin_0;
};


#line 27
float brickAxis_0(float position_1, float nearRadius_1, float farRadius_0, float nearCells_1, float halfWidth_0)
{
    float _S96 = abs(position_1);

#line 29
    float _S97;

    if(_S96 <= nearRadius_1)
    {

#line 31
        _S97 = _S96 * (nearCells_1 / nearRadius_1);

#line 31
    }
    else
    {

#line 31
        _S97 = nearCells_1 + (_S96 - nearRadius_1) * ((halfWidth_0 - nearCells_1) / (farRadius_0 - nearRadius_1));

#line 31
    }


    if(position_1 < 0.0)
    {

#line 34
        _S97 = - _S97;

#line 34
    }

#line 34
    return halfWidth_0 + _S97;
}


#line 52
float brickDensity_0(float3 point_0, const CloudBrick_0 thread* brick_0, KernelContext_0 thread* kernelContext_9)
{

#line 52
    thread float3 _S98 = point_0;

    _S98.xz = point_0.xz - brick_0->latticeOrigin_0;

#line 54
    float _S99 = brick_0->radius_0;

#line 54
    bool _S100;
    if((abs(_S98.x)) > (brick_0->radius_0))
    {

#line 55
        _S100 = true;

#line 55
    }
    else
    {

#line 55
        _S100 = (abs(_S98.z)) > _S99;

#line 55
    }

#line 55
    if(_S100)
    {

#line 55
        _S100 = true;

#line 55
    }
    else
    {

#line 55
        _S100 = (_S98.y) < (brick_0->bottom_0);

#line 55
    }
    if(_S100)
    {

#line 56
        _S100 = true;

#line 56
    }
    else
    {

#line 56
        _S100 = (_S98.y) > (brick_0->top_0);

#line 56
    }

#line 55
    if(_S100)
    {
        return 0.0;
    }

#line 57
    uint _S101 = brick_0->width_1;

#line 57
    uint _S102 = brick_0->height_1;

#line 57
    uint _S103 = brick_0->base_1;



    uint _S104 = brick_0->width_1 - 1U;

#line 61
    float _S105 = float(_S104) * 0.5;
    uint _S106 = brick_0->height_1 - 1U;

#line 62
    uint3 _S107 = uint3(_S104, _S106, _S104);
    float3 _S108 = clamp(float3(brickAxis_0(_S98.x, brick_0->nearRadius_0, _S99, brick_0->nearCells_0, _S105), (_S98.y - brick_0->bottom_0) * (float(_S106) / (brick_0->top_0 - brick_0->bottom_0)), brickAxis_0(_S98.z, brick_0->nearRadius_0, _S99, brick_0->nearCells_0, _S105)), float3(0.0) , float3(_S107));



    uint3 _S109 = uint3(floor(_S108));
    uint3 _S110 = min(_S109 + uint3(1U) , _S107);
    float3 _S111 = fract(_S108);

#line 69
    float _S112 = densityWord_0(_S109, brick_0->width_1, brick_0->height_1, brick_0->base_1, kernelContext_9);

    uint _S113 = _S110.x;

#line 71
    uint _S114 = _S109.y;

#line 71
    uint _S115 = _S109.z;

#line 71
    float _S116 = densityWord_0(uint3(_S113, _S114, _S115), _S101, _S102, _S103, kernelContext_9);

#line 71
    float _S117 = _S111.x;

#line 70
    float _S118 = mix(_S112, _S116, _S117);

    uint _S119 = _S109.x;

#line 72
    float _S120 = densityWord_0(uint3(_S119, _S110.y, _S115), _S101, _S102, _S103, kernelContext_9);

#line 72
    float _S121 = densityWord_0(uint3(_S110.xy, _S115), _S101, _S102, _S103, kernelContext_9);

#line 72
    float _S122 = mix(_S120, _S121, _S117);

    uint _S123 = _S110.z;

#line 74
    float _S124 = densityWord_0(uint3(_S109.xy, _S123), _S101, _S102, _S103, kernelContext_9);

#line 74
    float _S125 = densityWord_0(uint3(_S113, _S114, _S123), _S101, _S102, _S103, kernelContext_9);

#line 74
    float _S126 = mix(_S124, _S125, _S117);

#line 74
    float _S127 = densityWord_0(uint3(_S119, _S110.yz), _S101, _S102, _S103, kernelContext_9);

#line 74
    float _S128 = densityWord_0(_S110, _S101, _S102, _S103, kernelContext_9);



    float _S129 = _S111.y;

)cy_msl",
    R"cy_msl(#line 78
    return mix(mix(_S118, _S122, _S129), mix(_S126, mix(_S127, _S128, _S117), _S129), _S111.z);
}


#line 141 "../../../src/rendering/shaders/cy/decal.slang"
uint cyDecalCount_0(KernelContext_0 thread* kernelContext_10)
{

#line 141
    uint _S130 = WorldDecalSource_word_0(0U, kernelContext_10);

#line 141
    uint _S131;

    if(_S130 == 1129923651U)
    {

#line 143
        uint _S132 = WorldDecalSource_word_0(2U, kernelContext_10);

#line 143
        _S131 = _S132;

#line 143
    }
    else
    {

#line 143
        _S131 = 0U;

#line 143
    }

#line 143
    return _S131;
}


#line 358
void cyApplyTableDecals_0(const CyDecalReceiver_0 thread* receiver_1, float2 pixel_2, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_11)
{

#line 359
    uint _S133 = cyDecalCount_0(kernelContext_11);


    if(_S133 == 0U)
    {
        return;
    }

#line 364
    uint2 _S134 = cyDecalTableList_0(receiver_1->relativePosition_0, pixel_2, kernelContext_11);

#line 364
    uint slot_2 = 0U;


    for(;;)
    {

#line 367
        if(slot_2 < (_S134.y))
        {
        }
        else
        {

#line 367
            break;
        }

#line 367
        uint _S135 = cyDecalTableListEntry_0(_S134.x + slot_2, kernelContext_11);


        if(_S135 < _S133)
        {

#line 370
            cyApplyDecal_0(_S135, receiver_1, surface_1, kernelContext_11);

#line 370
        }

#line 367
        slot_2 = slot_2 + 1U;

#line 367
    }

#line 375
    return;
}


#line 290 "world.slang"
uint WorldCloudBrickSource_word_1(uint index_6, KernelContext_0 thread* kernelContext_12)
{
    return kernelContext_12->cloudShadow_0->decals_0[index_6];
}


#line 83 "../../../src/rendering/shaders/cy/volumetric_cloud.slang"
float2 cloudShell_0(float altitude_0, float eyeAltitude_1, float planetRadius_1, float vertical_0)
{
    float _S136 = (planetRadius_1 + eyeAltitude_1) * vertical_0;
    float _S137 = (eyeAltitude_1 - altitude_0) * (2.0 * planetRadius_1 + eyeAltitude_1 + altitude_0);
    float _S138 = _S136 * _S136 - _S137;
    if(_S138 < 0.0)
    {

#line 89
        return float2(1.0, -1.0);
    }

#line 90
    float _S139 = sqrt(_S138);
    float _S140 = - _S136;

#line 91
    float _S141;

#line 91
    if(_S136 < 0.0)
    {

#line 91
        _S141 = - _S139;

#line 91
    }
    else
    {

#line 91
        _S141 = _S139;

#line 91
    }

#line 91
    float _S142 = _S140 - _S141;
    if((abs(_S142)) > 9.99999997475242708e-07)
    {

#line 92
        _S141 = _S137 / _S142;

#line 92
    }
    else
    {

#line 92
        _S141 = _S140;

#line 92
    }
    return float2(min(_S142, _S141), max(_S142, _S141));
}




float cloudPhase_0(float cosine_1, float anisotropy_0)
{
    float _S143 = anisotropy_0 * anisotropy_0;
    float _S144 = max(1.0 + _S143 - 2.0 * anisotropy_0 * cosine_1, 0.02500000037252903);
    return (1.0 - _S143) / (_S144 * sqrt(_S144));
}


float cloudOctavePhase_0(float cosine_2, float eccentricity_0)
{
    return 0.68999999761581421 * cloudPhase_0(cosine_2, 0.47999998927116394 * eccentricity_0) + 0.20999999344348907 * cloudPhase_0(cosine_2, -0.18000000715255737 * eccentricity_0);
}


#line 124
float cloudOctaves_0(float lightDepth_0, float phase0_0, float phase1_0, float phase2_0)
{

    return phase0_0 * exp(- lightDepth_0) + 0.5 * phase1_0 * exp(-0.5 * lightDepth_0) + 0.25 * phase2_0 * exp(-0.25 * lightDepth_0);
}


#line 153
float3 cyMarchCloudBrickWithBudget_0(float3 direction_0, float3 clear_0, float3 toSun_0, float3 sunRadiance_0, float3 ambientRadiance_0, uint requestedSteps_0, float2 eyeHorizontal_0, float rayOffset_0, uint shadowStyle_0, KernelContext_0 thread* kernelContext_13)
{

#line 159
    thread CloudBrick_0 brick_1;

#line 159
    uint _S145 = WorldCloudBrickSource_word_1(0U, kernelContext_13);
    (&brick_1)->width_1 = _S145;
    if(_S145 == 0U)
    {

#line 162
        return clear_0;
    }

#line 162
    uint _S146 = WorldCloudBrickSource_word_1(1U, kernelContext_13);
    (&brick_1)->height_1 = _S146;

#line 163
    uint _S147 = WorldCloudBrickSource_word_1(2U, kernelContext_13);
    (&brick_1)->base_1 = _S147;

#line 164
    uint _S148 = WorldCloudBrickSource_word_1(3U, kernelContext_13);
    (&brick_1)->bottom_0 = (as_type<float>((_S148)));

#line 165
    uint _S149 = WorldCloudBrickSource_word_1(4U, kernelContext_13);
    (&brick_1)->top_0 = (as_type<float>((_S149)));

#line 166
    uint _S150 = WorldCloudBrickSource_word_1(5U, kernelContext_13);
    (&brick_1)->radius_0 = (as_type<float>((_S150)));

#line 167
    uint _S151 = WorldCloudBrickSource_word_1(6U, kernelContext_13);
    float _S152 = (as_type<float>((_S151)));

#line 168
    (&brick_1)->eyeAltitude_0 = _S152;

#line 168
    uint _S153 = WorldCloudBrickSource_word_1(7U, kernelContext_13);
    float _S154 = (as_type<float>((_S153)));

#line 169
    (&brick_1)->planetRadius_0 = _S154;

#line 169
    uint _S155 = WorldCloudBrickSource_word_1(8U, kernelContext_13);
    (&brick_1)->nearRadius_0 = (as_type<float>((_S155)));

#line 170
    uint _S156 = WorldCloudBrickSource_word_1(9U, kernelContext_13);
    (&brick_1)->nearCells_0 = float(_S156);

#line 171
    uint _S157 = WorldCloudBrickSource_word_1(10U, kernelContext_13);
    float _S158 = (as_type<float>((_S157)));

#line 172
    uint _S159 = WorldCloudBrickSource_word_1(11U, kernelContext_13);

#line 172
    (&brick_1)->latticeOrigin_0 = float2(_S158, (as_type<float>((_S159))));

    float _S160 = direction_0.y;

#line 174
    float2 _S161 = cloudShell_0(0.0, _S152, _S154, _S160);

    float _S162 = _S161.x;

#line 176
    bool _S163;

#line 176
    if(_S162 >= 0.0)
    {

#line 176
        _S163 = _S162 <= (_S161.y);

#line 176
    }
    else
    {

#line 176
        _S163 = false;

#line 176
    }

#line 176
    float _S164;

#line 176
    if(_S163)
    {

#line 176
        _S164 = _S162;

#line 176
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 176
        _S164 = (&brick_1)->radius_0;

#line 176
    }
    float2 _S165 = cloudShell_0((&brick_1)->bottom_0, (&brick_1)->eyeAltitude_0, (&brick_1)->planetRadius_0, _S160);
    float2 _S166 = cloudShell_0((&brick_1)->top_0, (&brick_1)->eyeAltitude_0, (&brick_1)->planetRadius_0, _S160);
    float _S167 = _S166.y;

#line 179
    if(_S167 <= 0.0)
    {

#line 180
        return clear_0;
    }

#line 180
    float farDistance_0;

#line 180
    float nearDistance_0;


    if(((&brick_1)->eyeAltitude_0) < ((&brick_1)->bottom_0))
    {

#line 184
        float _S168 = max(_S165.y, 0.0);

#line 184
        farDistance_0 = _S167;

#line 184
        nearDistance_0 = _S168;

#line 183
    }
    else
    {

#line 185
        if(((&brick_1)->eyeAltitude_0) > ((&brick_1)->top_0))
        {
            float _S169 = _S166.x;

#line 187
            if(_S169 < 0.0)
            {

#line 188
                return clear_0;
            }
            float _S170 = _S165.x;

#line 190
            if(_S170 >= 0.0)
            {

#line 190
                _S163 = _S170 <= (_S165.y);

#line 190
            }
            else
            {

#line 190
                _S163 = false;

#line 190
            }

#line 190
            if(_S163)
            {

#line 190
                farDistance_0 = _S170;

#line 190
            }
            else
            {

#line 190
                farDistance_0 = _S167;

#line 190
            }

#line 190
            nearDistance_0 = _S169;

#line 185
        }
        else
        {

#line 185
            farDistance_0 = _S167;

#line 185
            nearDistance_0 = 0.0;

#line 185
        }

#line 183
    }

#line 193
    float _S171 = min(farDistance_0, min(_S164, (&brick_1)->radius_0));
    if(_S171 <= nearDistance_0)
    {

#line 195
        return clear_0;
    }
    float _S172 = clamp(dot(direction_0, toSun_0), -1.0, 1.0);



    float _S173 = mix(560.0, 1080.0, 1.0 - smoothstep(0.05999999865889549, 0.5, toSun_0.y));
    float _S174 = 0.5 * _S173;

#line 202
    float _S175 = 220.0 + _S174;
    float _S176 = cloudOctavePhase_0(_S172, 1.0);
    float _S177 = cloudOctavePhase_0(_S172, 0.5);
    float _S178 = cloudOctavePhase_0(_S172, 0.25);


    float _S179 = 0.5 * saturate(0.5 - 0.5 * _S172);



    float _S180 = clamp((&brick_1)->nearRadius_0 / max(max(abs(direction_0.x), abs(direction_0.z)), 0.00000999999974738), nearDistance_0, _S171);


    float _S181 = smoothstep(0.64999997615814209, 0.98000001907348633, _S172);
    float _S182 = 1.0 / ((&brick_1)->top_0 - (&brick_1)->bottom_0);
    float _S183 = 1.0 / (&brick_1)->radius_0;
    uint _S184 = clamp(requestedSteps_0, 40U, 112U);
    bool _S185 = _S184 == 112U;


    bool _S186 = _S184 > 40U;

#line 222
    if(_S186)
    {

#line 222
        _S164 = saturate(rayOffset_0);

#line 222
    }
    else
    {

#line 222
        _S164 = 0.5;

#line 222
    }

#line 222
    uint _S187;
    if(_S180 >= _S171)
    {

#line 223
        _S187 = _S184;

#line 223
    }
    else
    {

#line 224
        if(_S180 <= nearDistance_0)
        {

#line 224
            _S187 = 0U;

#line 224
        }
        else
        {

#line 224
            _S187 = _S184 * 13U / 20U;

#line 224
        }

#line 223
    }

    float _S188 = _S180 - nearDistance_0;

#line 225
    float _S189 = _S188 / float(max(_S187, 1U));
    float _S190 = (_S171 - _S180) / float(max(_S184 - _S187, 1U));
    float _S191 = (&brick_1)->planetRadius_0 + (&brick_1)->eyeAltitude_0;


    if(shadowStyle_0 == 1U)
    {

#line 230
        farDistance_0 = 0.55000001192092896;

#line 230
    }
    else
    {

#line 231
        if(shadowStyle_0 == 2U)
        {

#line 231
            farDistance_0 = 1.60000002384185791;

#line 231
        }
        else
        {

#line 231
            farDistance_0 = 1.0;

#line 231
        }

#line 230
    }


    float3 _S192 = float3(0.0) ;

#line 233
    uint i_0 = 0U;

#line 233
    float transmittance_0 = 1.0;

#line 233
    float3 scatter_0 = _S192;
    for(;;)
    {

#line 234
        if(i_0 < _S184)
        {
        }
        else
        {

#line 234
            break;
        }
        bool _S193 = i_0 < _S187;

#line 236
        float step_0;
        if(_S193)
        {

#line 237
            step_0 = _S189;

#line 237
        }
        else
        {

#line 237
            step_0 = _S190;

#line 237
        }

#line 237
        float _S194;
        if(_S193)
        {

#line 238
            _S194 = nearDistance_0 + (float(i_0) + _S164) * step_0;

#line 238
        }
        else
        {

#line 238
            _S194 = _S180 + (float(i_0 - _S187) + _S164) * step_0;

)cy_msl",
    R"cy_msl(#line 238
        }

        if(_S186)
        {

#line 240
            _S163 = !_S185;

#line 240
        }
        else
        {

#line 240
            _S163 = false;

#line 240
        }

#line 240
        bool _S195;

#line 240
        if(_S163)
        {

#line 240
            _S195 = _S193;

#line 240
        }
        else
        {

#line 240
            _S195 = false;

#line 240
        }

#line 240
        float distance_0;

#line 240
        float step_1;

#line 240
        if(_S195)
        {


            float _S196 = 1.0 / float(_S187);
            float _S197 = float(i_0) * _S196;
            float _S198 = float(i_0 + 1U) * _S196;
            float _S199 = _S197 * (0.62000000476837158 + 0.37999999523162842 * _S197);
            float _S200 = _S198 * (0.62000000476837158 + 0.37999999523162842 * _S198);
            float _S201 = (_S200 - _S199) * _S188;

#line 249
            distance_0 = nearDistance_0 + mix(_S199, _S200, _S164) * _S188;

#line 249
            step_1 = _S201;

#line 240
        }
        else
        {

#line 240
            distance_0 = _S194;

#line 240
            step_1 = step_0;

#line 240
        }

#line 252
        thread float3 point_1 = direction_0 * float3(distance_0) ;
        float _S202 = (2.0 * _S191 * _S160 + distance_0) * distance_0;
        point_1.y = (&brick_1)->eyeAltitude_0 + _S202 / (sqrt(_S191 * _S191 + _S202) + _S191);

#line 254
        thread CloudBrick_0 _S203 = brick_1;

#line 254
        float _S204 = brickDensity_0(point_1, &_S203, kernelContext_13);


        float density_0 = _S204 * (1.0 - smoothstep(0.74000000953674316, 1.0, distance_0 / (&brick_1)->radius_0));
        if(density_0 < 9.99999997475242708e-07)
        {

#line 259
            i_0 = i_0 + 1U;

#line 234
            continue;
        }

#line 234
        bool _S205;

#line 263
        if(_S184 >= 64U)
        {

#line 263
            _S205 = density_0 < 0.01200000010430813;

#line 263
        }
        else
        {

#line 263
            _S205 = false;

#line 263
        }

#line 263
        bool _S206;

#line 263
        if(_S205)
        {

#line 263
            _S206 = distance_0 < 22000.0;

#line 263
        }
        else
        {

#line 263
            _S206 = false;

#line 263
        }

#line 263
        float density_1;

#line 263
        float tau_0;

#line 263
        if(_S206)
        {
            float3 _S207 = float3(point_1.x + eyeHorizontal_0.x, point_1.y, point_1.z + eyeHorizontal_0.y);
            float _S208 = valueNoise_0(_S207 / float3(165.0) );


            if(_S185)
            {

#line 269
                density_1 = 1.0 - smoothstep(71.0, 214.0, step_1);

#line 269
            }
            else
            {

#line 269
                density_1 = 0.0;

#line 269
            }
            if(density_1 > 0.0)
            {

#line 270
                tau_0 = valueNoise_0(_S207 / float3(71.0)  + float3(13.0) );

#line 270
            }
            else
            {

#line 270
                tau_0 = 0.5;

#line 270
            }

#line 270
            density_1 = density_0 * (1.0 - 0.75999999046325684 * ((1.0 - smoothstep(0.0020000000949949, 0.01200000010430813, density_0)) * (1.0 - smoothstep(12000.0, 22000.0, distance_0))) * (1.0 - smoothstep(0.15000000596046448, 0.77999997138977051, 0.72000002861022949 * _S208 + 0.2800000011920929 * mix(0.5, tau_0, density_1))));

#line 263
        }
        else
        {

#line 263
            density_1 = density_0;

#line 263
        }

#line 279
        if(_S185)
        {
            float3 _S209 = point_1 + toSun_0 * float3(55.0) ;

#line 281
            thread CloudBrick_0 _S210 = brick_1;

#line 281
            float _S211 = brickDensity_0(_S209, &_S210, kernelContext_13);
            float3 _S212 = point_1 + toSun_0 * float3(165.0) ;

#line 282
            thread CloudBrick_0 _S213 = brick_1;

#line 282
            float _S214 = brickDensity_0(_S212, &_S213, kernelContext_13);

#line 282
            float _S215 = _S211 + _S214;
            float3 _S216 = point_1 + toSun_0 * float3((220.0 + 0.25 * _S173)) ;

#line 283
            thread CloudBrick_0 _S217 = brick_1;

#line 283
            float _S218 = brickDensity_0(_S216, &_S217, kernelContext_13);
            float3 _S219 = point_1 + toSun_0 * float3((220.0 + 0.75 * _S173)) ;

#line 284
            thread CloudBrick_0 _S220 = brick_1;

#line 284
            float _S221 = brickDensity_0(_S219, &_S220, kernelContext_13);

#line 284
            tau_0 = _S215 * 110.0 + (_S218 + _S221) * _S174;

#line 279
        }
        else
        {

#line 289
            float3 _S222 = point_1 + toSun_0 * float3(110.0) ;

#line 289
            thread CloudBrick_0 _S223 = brick_1;

#line 289
            float _S224 = brickDensity_0(_S222, &_S223, kernelContext_13);

#line 289
            float _S225 = _S224 * 220.0;
            float3 _S226 = point_1 + toSun_0 * float3(_S175) ;

#line 290
            thread CloudBrick_0 _S227 = brick_1;

#line 290
            float _S228 = brickDensity_0(_S226, &_S227, kernelContext_13);

#line 290
            tau_0 = _S225 + _S228 * _S173;

#line 279
        }

#line 292
        float _S229 = tau_0 * farDistance_0;

#line 306
        float _S230 = exp(- density_1 * step_1);

        float3 scatter_1 = scatter_0 + mix(ambientRadiance_0 * float3((1.29999995231628418 * mix(0.55000001192092896, 1.0, smoothstep(0.0, 0.85000002384185791, (point_1.y - (&brick_1)->bottom_0) * _S182)) * (0.55000001192092896 + 0.44999998807907104 * exp(-0.11999999731779099 * _S229))))  + sunRadiance_0 * float3(((0.68000000715255737 + 0.11999999731779099 * (_S181 * exp(- _S229) * transmittance_0)) * cloudOctaves_0(_S229, _S176, _S177, _S178) * (1.0 - _S179 * exp(-520.0 * density_1)))) , clear_0, float3((smoothstep(0.25999999046325684, 1.0, distance_0 * _S183) * 0.86000001430511475)) ) * float3((transmittance_0 * (1.0 - _S230))) ;
        float transmittance_1 = transmittance_0 * _S230;
        if(transmittance_1 < 0.00499999988824129)
        {

#line 310
            transmittance_0 = transmittance_1;

#line 310
            scatter_0 = scatter_1;
            break;
        }

#line 311
        transmittance_0 = transmittance_1;

#line 311
        scatter_0 = scatter_1;

#line 234
        i_0 = i_0 + 1U;

#line 234
    }

)cy_msl",
    R"cy_msl(#line 313
    return clear_0 * float3(transmittance_0)  + scatter_0;
}


#line 142
float cyCloudRayOffset_0(float2 pixel_3)
{
    return fract(52.98291778564453125 * fract(dot(floor(pixel_3), float2(0.06711056083440781, 0.00583714991807938))));
}


#line 7 "../../../src/rendering/shaders/cy/underwater.slang"
float waterLengthPrimitive_0(float signedDepth_0)
{
    if(signedDepth_0 <= -0.03999999910593033)
    {

#line 9
        return 0.0;
    }

#line 10
    if(signedDepth_0 >= 0.03999999910593033)
    {

#line 10
        return signedDepth_0;
    }

#line 11
    float _S231 = signedDepth_0 + 0.03999999910593033;
    return _S231 * _S231 / 0.15999999642372131;
}

float cySubmergedLength_0(float3 eye_1, float3 point_2, float waterHeight_0)
{
    float _S232 = waterHeight_0 - eye_1.y;
    float _S233 = waterHeight_0 - point_2.y;
    float _S234 = _S233 - _S232;

#line 19
    float _S235;

    if((abs(_S234)) < 0.00000999999974738)
    {

#line 21
        _S235 = saturate((_S232 + 0.03999999910593033) / 0.07999999821186066);

#line 21
    }
    else
    {

#line 21
        _S235 = saturate((waterLengthPrimitive_0(_S233) - waterLengthPrimitive_0(_S232)) / _S234);

#line 21
    }


    return length(point_2 - eye_1) * _S235;
}


float3 cyThroughWater_0(float3 source_0, float3 extinction_0, float3 background_0, float metres_1)
{
    float3 _S236 = exp(- max(extinction_0, float3(0.0) ) * float3(max(metres_1, 0.0)) );
    return background_0 * _S236 + (float3(1.0)  - _S236) * source_0;
}


#line 58 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
bool cyAerialPerspectiveEnabled_0(float4 device* table_words_0)
{
    return (table_words_0[int(0)].w) > 0.5;
}

float cyAerialSliceDepth_0(float4 shape_1, float4 planes_0, float slice_0)
{
    float _S237 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S237) / _S237, max(shape_1.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_1, float4 shape_2, uint slice_1, uint x_0, uint y_0, uint which_0)
{

    uint width_2 = uint(shape_2.x);


    return table_words_1[5U + (slice_1 * uint(shape_2.y) * width_2 + y_0 * width_2 + x_0) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_2, float4 shape_3, uint slice_2, float2 texel_0, uint which_1)
{

    float _S238 = shape_3.x;
    float _S239 = shape_3.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S238 - 1.0, _S239 - 1.0));
    float _S240 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S240);
    float _S241 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S241);
    uint _S242 = min(x0_0 + 1U, uint(_S238) - 1U);
    uint _S243 = min(y0_0 + 1U, uint(_S239) - 1U);



    float3 _S244 = float3((_S240 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_2, shape_3, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_2, shape_3, slice_2, _S242, y0_0, which_1), _S244), mix(cyAerialFetch_0(table_words_2, shape_3, slice_2, x0_0, _S243, which_1), cyAerialFetch_0(table_words_2, shape_3, slice_2, _S242, _S243, which_1), _S244), float3((_S241 - float(y0_0))) );
}


#line 42
struct CyAerialPerspective_0
{
    float3 transmittance_2;
    float3 inScattering_0;
};


#line 99
CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_3, float3 offset_0)
{
    thread CyAerialPerspective_0 result_2;
    float3 _S245 = float3(1.0) ;

#line 102
    (&result_2)->transmittance_2 = _S245;
    float3 _S246 = float3(0.0) ;

#line 103
    (&result_2)->inScattering_0 = _S246;

    float4 forward_0 = table_words_3[int(0)];
    float4 right_0 = table_words_3[int(1)];
    float4 up_0 = table_words_3[int(2)];
    float4 shape_4 = table_words_3[int(3)];
    float4 planes_1 = table_words_3[int(4)];
    float depth_0 = dot(offset_0, forward_0.xyz);

#line 110
    bool _S247;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S247 = true;

#line 111
    }
    else
    {

#line 111
        _S247 = depth_0 <= 0.0;

#line 111
    }

#line 111
    if(_S247)
    {
        return result_2;
    }



    float2 texel_1 = float2((dot(offset_0, right_0.xyz) / (depth_0 * right_0.w) * 0.5 + 0.5) * shape_4.x - 0.5, (dot(offset_0, up_0.xyz) / (depth_0 * up_0.w) * 0.5 + 0.5) * shape_4.y - 0.5);



    float _S248 = shape_4.z;

#line 122
    uint last_0 = uint(_S248) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_4, planes_1, 0.0);



    float _S249 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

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
        float _S250 = planes_1.x;


        uint _S251 = min(uint(max(pow(saturate((depth_0 - _S250) / max(planes_1.y - _S250, 9.99999997475242708e-07)), 1.0 / max(shape_4.w, 1.0)) * _S248 - 1.0, 0.0)), last_0);

#line 133
        float3 _S252 = cyAerialPlane_0(table_words_3, shape_4, _S251, texel_1, 0U);

#line 133
        float3 _S253 = cyAerialPlane_0(table_words_3, shape_4, _S251, texel_1, 1U);


        uint _S254 = _S251 + 1U;

#line 136
        uint _S255 = min(_S254, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_4, planes_1, float(_S251));
        float farEdge_0 = cyAerialSliceDepth_0(shape_4, planes_1, float(_S254));
        if(_S251 == last_0)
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
        farSlice_0 = _S255;

#line 139
        nearT_0 = _S252;

#line 139
        nearS_0 = _S253;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S245;

#line 128
        fraction_0 = _S249;

#line 128
        nearS_0 = _S246;

#line 128
    }

#line 128
    float3 _S256 = cyAerialPlane_0(table_words_3, shape_4, farSlice_0, texel_1, 1U);

#line 143
    float3 _S257 = float3(fraction_0) ;

#line 143
    (&result_2)->transmittance_2 = mix(nearT_0, cyAerialPlane_0(table_words_3, shape_4, farSlice_0, texel_1, 0U), _S257);
    (&result_2)->inScattering_0 = mix(nearS_0, _S256, _S257);
    return result_2;
}


float3 cyApplyAerialPerspective_0(float4 device* table_words_4, float3 radiance_0, float3 offset_1)
{

#line 150
    CyAerialPerspective_0 _S258 = cyAerialPerspectiveAt_0(table_words_4, offset_1);


    return radiance_0 * _S258.transmittance_2 + _S258.inScattering_0;
}


#line 238 "world.slang"
float3 throughAir_0(float3 lit_0, float3 world_0, KernelContext_0 thread* kernelContext_14)
{

#line 238
    float4 device* table_words_5 = kernelContext_14->cloudShadow_0->aerial_0;



    if(!cyAerialPerspectiveEnabled_0(table_words_5))
    {
        return lit_0;
    }
    return cyApplyAerialPerspective_0(table_words_5, lit_0, world_0 - kernelContext_14->push_0->eye_0.xyz);
}

)cy_msl",
    R"cy_msl(
#line 269
float3 viewMedium_0(float3 lit_1, float3 point_3, bool emissive_0, KernelContext_0 thread* kernelContext_15)
{
    if((kernelContext_15->push_0->ambient_0.w) > 0.5)
    {
        float4 _S259 = kernelContext_15->cloudShadow_0->placement_0[int(1)];
        float4 _S260 = kernelContext_15->cloudShadow_0->placement_0[int(2)];
        float _S261 = cySubmergedLength_0(kernelContext_15->push_0->eye_0.xyz, point_3, _S260.w);
        if(_S261 > 0.0)
        {


            return cyThroughWater_0(_S260.xyz * (kernelContext_15->push_0->ambient_0.xyz + float3(0.34999999403953552)  * (kernelContext_15->push_0->sun_0.xyz * float3(saturate(- kernelContext_15->push_0->light_0.y)) )) * float3(_S259.w) , _S259.xyz, lit_1, _S261);
        }

#line 271
    }

#line 271
    float3 _S262;

#line 283
    if(emissive_0)
    {

#line 283
        _S262 = lit_1;

#line 283
    }
    else
    {

#line 283
        float3 _S263 = throughAir_0(lit_1, point_3, kernelContext_15);

#line 283
        _S262 = _S263;

#line 283
    }

#line 283
    return _S262;
}


#line 200
float3 tonemap_0(float3 radiance_1)
{

    return pow(saturate(radiance_1 / (float3(1.0)  + radiance_1)), float3(0.45454543828964233) );
}


#line 250
float sandCell_0(uint2 cell_0, KernelContext_0 thread* kernelContext_16)
{
    uint index_7 = cell_0.y * 48U + cell_0.x;
    return kernelContext_16->cloudShadow_0->placement_0[3U + index_7 / 4U][index_7 % 4U];
}

float wetSand_0(float2 world_1, KernelContext_0 thread* kernelContext_17)
{
    float2 p_1 = world_1 * float2(4.0)  + float2(24.0, 80.0);
    float2 margin_0 = min(p_1, float2(47.0, 159.0) - p_1);
    if(any(margin_0 <= (float2(0.0) )))
    {

#line 260
        return 0.0;
    }

#line 261
    uint2 _S264 = uint2(p_1);
    float2 f_0 = fract(p_1);

#line 262
    float _S265 = sandCell_0(_S264, kernelContext_17);

#line 262
    float _S266 = sandCell_0(_S264 + uint2(1U, 0U), kernelContext_17);
    float _S267 = f_0.x;

#line 263
    float low_0 = mix(_S265, _S266, _S267);

#line 263
    float _S268 = sandCell_0(_S264 + uint2(0U, 1U), kernelContext_17);

#line 263
    float _S269 = sandCell_0(_S264 + uint2(1U, 1U), kernelContext_17);

    return mix(low_0, mix(_S268, _S269, _S267), f_0.y) * smoothstep(0.0, 6.0, min(margin_0.x, margin_0.y));
}


#line 148 "../../../src/rendering/shaders/cy/field.slang"
bool cyFieldIsImage_0(uint device* image_words_0)
{

#line 148
    bool _S270;

    if(image_words_0[int(0)] == 1129924164U)
    {

#line 150
        _S270 = image_words_0[int(1)] == 1U;

#line 150
    }
    else
    {

#line 150
        _S270 = false;

#line 150
    }

#line 150
    return _S270;
}


#line 118
struct CyFieldHeader_0
{
    uint components_0;
    uint encoding_0;
    uint interpolation_0;
    uint rule_0;
    uint verticalCells_0;
    float cellMetres_0;
    float verticalMetres_0;
    float verticalOrigin_0;
    float rangeMin_0;
    float rangeMax_0;
    array<float, int(4)> defaults_0;
    uint entries_0;
    int originTileX_0;
    int originTileZ_0;
};


#line 153
CyFieldHeader_0 cyFieldReadHeader_0(uint device* image_words_1)
{

    uint packed_0 = image_words_1[int(2)];

#line 155
    thread CyFieldHeader_0 header_0;

    (&header_0)->components_0 = packed_0 & 255U;
    (&header_0)->encoding_0 = (packed_0 >> 8U) & 255U;
    (&header_0)->interpolation_0 = (packed_0 >> 16U) & 255U;
    (&header_0)->rule_0 = (packed_0 >> 24U) & 255U;
    (&header_0)->verticalCells_0 = image_words_1[int(3)];
    (&header_0)->cellMetres_0 = (as_type<float>((image_words_1[int(4)])));
    (&header_0)->verticalMetres_0 = (as_type<float>((image_words_1[int(5)])));
    (&header_0)->verticalOrigin_0 = (as_type<float>((image_words_1[int(6)])));
    (&header_0)->rangeMin_0 = (as_type<float>((image_words_1[int(7)])));
    (&header_0)->rangeMax_0 = (as_type<float>((image_words_1[int(8)])));

#line 166
    uint index_8 = 0U;
    for(;;)
    {

#line 167
        if(index_8 < 4U)
        {
        }
        else
        {

#line 167
            break;
        }
        (&header_0)->defaults_0[index_8] = (as_type<float>((image_words_1[9U + index_8])));

#line 167
        index_8 = index_8 + 1U;

#line 167
    }



    (&header_0)->entries_0 = image_words_1[int(13)];
    (&header_0)->originTileX_0 = (as_type<int>((image_words_1[int(14)])));
    (&header_0)->originTileZ_0 = (as_type<int>((image_words_1[int(15)])));
    return header_0;
}


#line 318
int cyFieldIfloor_0(float value_1)
{
    return int(floor(value_1));
}


#line 312
int cyFieldFloorDiv_0(int value_2, int divisor_0)
{
    int quotient_0 = value_2 / divisor_0;
    int _S271 = value_2 % divisor_0;

#line 315
    bool _S272;

#line 315
    if(_S271 != int(0))
    {

#line 315
        _S272 = (value_2 < int(0)) != (divisor_0 < int(0));

#line 315
    }
    else
    {

#line 315
        _S272 = false;

#line 315
    }

#line 315
    int _S273;

#line 315
    if(_S272)
    {

#line 315
        _S273 = quotient_0 - int(1);

#line 315
    }
    else
    {

#line 315
        _S273 = quotient_0;

#line 315
    }

#line 315
    return _S273;
}


#line 280
bool cyFieldFindEntry_0(uint device* image_words_2, const CyFieldHeader_0 thread* header_1, uint layer_0, int tileX_0, int tileZ_0, uint thread* payloadWords_0)
{

    *payloadWords_0 = 0U;

#line 283
    uint low_1 = 0U;

#line 283
    uint high_0 = header_1->entries_0;


    for(;;)
    {

#line 286
        if(low_1 < high_0)
        {
        }
        else
        {

#line 286
            break;
        }
        uint middle_0 = low_1 + (high_0 - low_1) / 2U;
        uint base_2 = 16U + middle_0 * 4U;
        uint entryLayer_0 = image_words_2[base_2];
        int entryX_0 = (as_type<int>((image_words_2[base_2 + 1U])));
        int entryZ_0 = (as_type<int>((image_words_2[base_2 + 2U])));

#line 292
        bool _S274;
        if(entryLayer_0 < layer_0)
        {

#line 293
            _S274 = true;

#line 293
        }
        else
        {

)cy_msl",
    R"cy_msl(#line 293
            if(entryLayer_0 == layer_0)
            {

#line 293
                _S274 = entryZ_0 < tileZ_0;

#line 293
            }
            else
            {

#line 293
                _S274 = false;

#line 293
            }

#line 293
        }

#line 293
        bool before_0;

#line 293
        bool _S275;

#line 293
        if(_S274)
        {

#line 293
            before_0 = true;

#line 293
        }
        else
        {

#line 294
            if(entryLayer_0 == layer_0)
            {

#line 294
                before_0 = entryZ_0 == tileZ_0;

#line 294
            }
            else
            {

#line 294
                before_0 = false;

#line 294
            }

#line 294
            if(before_0)
            {

#line 294
                _S275 = entryX_0 < tileX_0;

#line 294
            }
            else
            {

#line 294
                _S275 = false;

#line 294
            }

#line 294
            before_0 = _S275;

#line 293
        }

        if(before_0)
        {

#line 295
            low_1 = middle_0 + 1U;


            continue;
        }
        if(entryLayer_0 == layer_0)
        {

#line 300
            _S275 = entryZ_0 == tileZ_0;

#line 300
        }
        else
        {

#line 300
            _S275 = false;

#line 300
        }

#line 300
        bool _S276;

#line 300
        if(_S275)
        {

#line 300
            _S276 = entryX_0 == tileX_0;

#line 300
        }
        else
        {

#line 300
            _S276 = false;

#line 300
        }

#line 300
        if(_S276)
        {
            *payloadWords_0 = image_words_2[base_2 + 3U];
            return true;
        }

#line 303
        high_0 = middle_0;

#line 286
    }

#line 307
    return false;
}


#line 348
struct CyFieldLattice_0
{
    int i0_0;
    int k0_0;
    int j0_0;
    float fx_0;
    float fz_0;
    float fy_0;
    bool linear_0;
};

CyFieldLattice_0 cyFieldLattice_0(const CyFieldHeader_0 thread* header_2, float x_1, float y_1, float z_0)
{
    thread CyFieldLattice_0 lattice_0;
    (&lattice_0)->i0_0 = int(0);
    (&lattice_0)->k0_0 = int(0);
    (&lattice_0)->j0_0 = int(0);
    (&lattice_0)->fx_0 = 0.0;
    (&lattice_0)->fz_0 = 0.0;
    (&lattice_0)->fy_0 = 0.0;
    bool _S277 = (header_2->interpolation_0) == 1U;

#line 368
    (&lattice_0)->linear_0 = _S277;
    if(_S277)
    {

#line 376
        float u_0 = x_1 / header_2->cellMetres_0 - 0.5;
        float w_0 = z_0 / header_2->cellMetres_0 - 0.5;
        int _S278 = cyFieldIfloor_0(u_0);

#line 378
        (&lattice_0)->i0_0 = _S278;
        int _S279 = cyFieldIfloor_0(w_0);

#line 379
        (&lattice_0)->k0_0 = _S279;
        (&lattice_0)->fx_0 = u_0 - float(_S278);
        (&lattice_0)->fz_0 = w_0 - float(_S279);

#line 369
    }
    else
    {

#line 385
        (&lattice_0)->i0_0 = cyFieldIfloor_0(x_1 / header_2->cellMetres_0);
        (&lattice_0)->k0_0 = cyFieldIfloor_0(z_0 / header_2->cellMetres_0);

#line 369
    }

#line 389
    float vertical_1 = (y_1 - header_2->verticalOrigin_0) / header_2->verticalMetres_0;

#line 389
    bool _S280;
    if((&lattice_0)->linear_0)
    {

#line 390
        _S280 = (header_2->verticalCells_0) > 1U;

#line 390
    }
    else
    {

#line 390
        _S280 = false;

#line 390
    }

#line 390
    if(_S280)
    {
        float v_1 = vertical_1 - 0.5;
        int _S281 = cyFieldIfloor_0(v_1);

#line 393
        (&lattice_0)->j0_0 = _S281;
        (&lattice_0)->fy_0 = v_1 - float(_S281);

#line 390
    }
    else
    {

#line 398
        (&lattice_0)->j0_0 = cyFieldIfloor_0(vertical_1);

#line 390
    }

#line 400
    return lattice_0;
}


#line 323
int cyFieldClampI32_0(int value_3, int low_2, int high_1)
{
    if(value_3 < low_2)
    {
        return low_2;
    }
    if(high_1 < value_3)
    {
        return high_1;
    }
    return value_3;
}


#line 177
uint cyFieldEncodingStride_0(uint encoding_1)
{
    if(encoding_1 == 0U)
    {
        return 4U;
    }

#line 181
    bool _S282;

    if(encoding_1 == 2U)
    {

#line 183
        _S282 = true;

#line 183
    }
    else
    {

#line 183
        _S282 = encoding_1 == 4U;

#line 183
    }

#line 183
    if(_S282)
    {
        return 2U;
    }
    if(encoding_1 == 1U)
    {

#line 187
        _S282 = true;

)cy_msl",
    R"cy_msl(#line 187
    }
    else
    {

#line 187
        _S282 = encoding_1 == 3U;

#line 187
    }

#line 187
    if(_S282)
    {
        return 1U;
    }
    return 4U;
}


#line 218
uint cyFieldLoadU32_0(uint device* image_words_3, uint byteOffset_0)
{
    uint shift_0 = (byteOffset_0 & 3U) * 8U;
    if(shift_0 == 0U)
    {
        return image_words_3[byteOffset_0 >> 2U];
    }
    uint _S283 = byteOffset_0 >> 2U;
    return (image_words_3[_S283] >> shift_0) | (image_words_3[_S283 + 1U] << (32U - shift_0));
}


#line 203
uint cyFieldLoadByte_0(uint device* image_words_4, uint byteOffset_1)
{
    return (image_words_4[byteOffset_1 >> 2U] >> ((byteOffset_1 & 3U) * 8U)) & 255U;
}

uint cyFieldLoadU16_0(uint device* image_words_5, uint byteOffset_2)
{
    uint shift_1 = (byteOffset_2 & 3U) * 8U;
    if(shift_1 <= 16U)
    {
        return (image_words_5[byteOffset_2 >> 2U] >> shift_1) & 65535U;
    }
    return (cyFieldLoadByte_0(image_words_5, byteOffset_2)) | ((cyFieldLoadByte_0(image_words_5, byteOffset_2 + 1U)) << 8U);
}


#line 231
float4 cyFieldDecodePoint_0(uint device* image_words_6, const CyFieldHeader_0 thread* header_3, uint byteOffset_3)
{
    thread float4 out_0 = float4(0.0, 0.0, 0.0, 0.0);

#line 233
    uint _S284 = header_3->encoding_0;
    uint _S285 = cyFieldEncodingStride_0(header_3->encoding_0);

#line 234
    float _S286 = header_3->rangeMin_0;
    float _S287 = header_3->rangeMax_0 - header_3->rangeMin_0;

#line 235
    uint index_9 = 0U;
    for(;;)
    {

#line 236
        if(index_9 < (header_3->components_0))
        {
        }
        else
        {

#line 236
            break;
        }
        uint offset_2 = byteOffset_3 + index_9 * _S285;

#line 238
        float value_4;

#line 249
        if(_S284 == 0U)
        {

#line 249
            value_4 = (as_type<float>((cyFieldLoadU32_0(image_words_6, offset_2))));

#line 249
        }
        else
        {

            if(_S284 == 1U)
            {

#line 253
                value_4 = _S286 + float(cyFieldLoadByte_0(image_words_6, offset_2)) / 255.0 * _S287;

#line 253
            }
            else
            {

                if(_S284 == 2U)
                {

#line 257
                    value_4 = _S286 + float(cyFieldLoadU16_0(image_words_6, offset_2)) / 65535.0 * _S287;

#line 257
                }
                else
                {

#line 265
                    if(_S284 == 3U)
                    {

#line 265
                        value_4 = float(cyFieldLoadByte_0(image_words_6, offset_2));

#line 265
                    }
                    else
                    {

#line 265
                        value_4 = float(cyFieldLoadU16_0(image_words_6, offset_2));

#line 265
                    }

#line 257
                }

#line 253
            }

#line 249
        }

#line 273
        out_0[index_9] = value_4;

#line 236
        index_9 = index_9 + 1U;

#line 236
    }

#line 275
    return out_0;
}


#line 404
struct CyFieldTile_0
{
    uint layer_1;
    int x_2;
    int z_1;
    uint payload_0;
};




float4 cyFieldReadPoint_0(uint device* image_words_7, const CyFieldHeader_0 thread* header_4, const CyFieldTile_0 thread* centre_0, int gi_0, int gk_0, int gj_0)
{


    int j_0 = cyFieldClampI32_0(gj_0, int(0), int(header_4->verticalCells_0) - int(1));
    int tileX_1 = cyFieldFloorDiv_0(gi_0, int(16));
    int tileZ_1 = cyFieldFloorDiv_0(gk_0, int(16));

#line 421
    uint _S288 = centre_0->payload_0;

#line 421
    int _S289 = centre_0->x_2;

#line 421
    bool _S290;

    if(tileX_1 != (centre_0->x_2))
    {

#line 423
        _S290 = true;

#line 423
    }
    else
    {

#line 423
        _S290 = tileZ_1 != (centre_0->z_1);

#line 423
    }

#line 423
    int tileX_2;

#line 423
    int tileZ_2;

#line 423
    uint payload_1;

#line 423
    if(_S290)
    {
        thread uint found_0 = 0U;

#line 425
        bool _S291 = cyFieldFindEntry_0(image_words_7, header_4, centre_0->layer_1, tileX_1, tileZ_1, &found_0);
        if(_S291)
        {

#line 426
            tileX_2 = tileX_1;

#line 426
            tileZ_2 = tileZ_1;

#line 426
            payload_1 = found_0;

#line 426
        }
        else
        {

#line 426
            tileX_2 = _S289;

#line 426
            tileZ_2 = centre_0->z_1;

#line 426
            payload_1 = _S288;

#line 426
        }

#line 423
    }
    else
    {

#line 423
        tileX_2 = tileX_1;

#line 423
        tileZ_2 = tileZ_1;

#line 423
        payload_1 = _S288;

#line 423
    }

#line 423
    float4 _S292 = cyFieldDecodePoint_0(image_words_7, header_4, payload_1 * 4U + (uint(j_0) * 16U * 16U + uint(cyFieldClampI32_0(gk_0 - tileZ_2 * int(16), int(0), int(15))) * 16U + uint(cyFieldClampI32_0(gi_0 - tileX_2 * int(16), int(0), int(15)))) * (cyFieldEncodingStride_0(header_4->encoding_0) * header_4->components_0));

#line 442
    return _S292;
}


#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S293;

    if(dy_0 == 0U)
    {

#line 344
        _S293 = 1.0 - fy_1;

#line 344
    }
    else
    {

#line 344
        _S293 = fy_1;

#line 344
    }

)cy_msl",
    R"cy_msl(#line 344
    return _S293;
}


#line 446
bool cyFieldSampleLayer_0(uint device* image_words_8, const CyFieldHeader_0 thread* header_5, uint layer_2, float x_3, float y_2, float z_2, float4 thread* result_3)
{

    float4 _S294 = float4(0.0, 0.0, 0.0, 0.0);

#line 449
    *result_3 = _S294;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_1 = layer_2;
    int _S295 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_3 / header_5->cellMetres_0), int(16));

#line 453
    (&centre_1)->x_2 = _S295;
    int _S296 = cyFieldFloorDiv_0(cyFieldIfloor_0(z_2 / header_5->cellMetres_0), int(16));

#line 454
    (&centre_1)->z_1 = _S296;
    (&centre_1)->payload_0 = 0U;
    thread uint payload_2 = 0U;

#line 456
    bool _S297 = cyFieldFindEntry_0(image_words_8, header_5, layer_2, _S295, _S296, &payload_2);
    if(!_S297)
    {
        return false;
    }
    (&centre_1)->payload_0 = payload_2;

#line 461
    CyFieldLattice_0 _S298 = cyFieldLattice_0(header_5, x_3, y_2, z_2);


    if(!_S298.linear_0)
    {

#line 464
        thread CyFieldTile_0 _S299 = centre_1;

#line 464
        float4 _S300 = cyFieldReadPoint_0(image_words_8, header_5, &_S299, _S298.i0_0, _S298.k0_0, _S298.j0_0);

        *result_3 = _S300;
        return true;
    }

    thread float4 accumulated_0 = _S294;

#line 470
    uint _S301;
    if((header_5->verticalCells_0) > 1U)
    {

#line 471
        _S301 = 2U;

#line 471
    }
    else
    {

#line 471
        _S301 = 1U;

#line 471
    }

#line 471
    uint dy_1 = 0U;


    for(;;)
    {

#line 474
        if(dy_1 < _S301)
        {
        }
        else
        {

#line 474
            break;
        }
        float _S302 = cyFieldVerticalWeight_0(_S301, dy_1, _S298.fy_0);

#line 476
        uint dz_0 = 0U;
        for(;;)
        {

#line 477
            if(dz_0 < 2U)
            {
            }
            else
            {

#line 477
                break;
            }

#line 477
            float _S303;

            if(dz_0 == 0U)
            {

#line 479
                _S303 = 1.0 - _S298.fz_0;

#line 479
            }
            else
            {

#line 479
                _S303 = _S298.fz_0;

#line 479
            }

#line 479
            uint dx_0 = 0U;
            for(;;)
            {

#line 480
                if(dx_0 < 2U)
                {
                }
                else
                {

#line 480
                    break;
                }

#line 480
                float wx_0;

                if(dx_0 == 0U)
                {

#line 482
                    wx_0 = 1.0 - _S298.fx_0;

#line 482
                }
                else
                {

#line 482
                    wx_0 = _S298.fx_0;

#line 482
                }

                int _S304 = _S298.i0_0 + int(dx_0);

#line 484
                int _S305 = _S298.k0_0 + int(dz_0);
                int _S306 = _S298.j0_0 + int(dy_1);

#line 485
                thread CyFieldTile_0 _S307 = centre_1;

#line 485
                float4 _S308 = cyFieldReadPoint_0(image_words_8, header_5, &_S307, _S304, _S305, _S306);
                float _S309 = wx_0 * _S303 * _S302;

#line 486
                uint index_10 = 0U;
                for(;;)
                {

#line 487
                    if(index_10 < (header_5->components_0))
                    {
                    }
                    else
                    {

#line 487
                        break;
                    }
                    accumulated_0[index_10] = accumulated_0[index_10] + _S308[index_10] * _S309;

#line 487
                    index_10 = index_10 + 1U;

#line 487
                }

#line 480
                dx_0 = dx_0 + 1U;

#line 480
            }

#line 477
            dz_0 = dz_0 + 1U;

#line 477
        }

#line 474
        dy_1 = dy_1 + 1U;

#line 474
    }

#line 494
    *result_3 = accumulated_0;
    return true;
}


float4 cyFieldCombine_0(uint rule_1, float4 base_3, float4 delta_0, uint components_1)
{
    thread float4 out_1 = base_3;

#line 501
    uint index_11 = 0U;
    for(;;)
    {

#line 502
        if(index_11 < components_1)
        {
        }
        else
        {

#line 502
            break;
        }

#line 502
        uint _S310 = index_11;

#line 502
        uint _S311 = index_11;



        if(rule_1 == 0U)
        {
            out_1[index_11] = delta_0[_S311];

#line 506
        }
        else
        {

            if(rule_1 == 1U)
            {
                out_1[index_11] = base_3[_S310] + delta_0[_S311];

#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_11] = base_3[_S310] * delta_0[_S311];

#line 514
                }
                else
                {

#line 514
                    float _S312;



                    if(rule_1 == 3U)
                    {
                        if((base_3[_S310]) > (delta_0[_S311]))
                        {

#line 520
                            _S312 = base_3[_S310];

#line 520
                        }
                        else
                        {

#line 520
                            _S312 = delta_0[_S311];

#line 520
                        }

)cy_msl",
    R"cy_msl(#line 520
                        out_1[index_11] = _S312;

#line 518
                    }
                    else
                    {

                        if(rule_1 == 4U)
                        {
                            if((base_3[_S310]) < (delta_0[_S311]))
                            {

#line 524
                                _S312 = base_3[_S310];

#line 524
                            }
                            else
                            {

#line 524
                                _S312 = delta_0[_S311];

#line 524
                            }

#line 524
                            out_1[index_11] = _S312;

#line 522
                        }

#line 518
                    }

#line 514
                }

#line 510
            }

#line 506
        }

#line 502
        index_11 = index_11 + 1U;

#line 502
    }

#line 527
    return out_1;
}


#line 142
struct CyFieldSample_0
{
    float4 value_5;
    bool resolved_0;
};


#line 534
CyFieldSample_0 cyFieldSample_0(uint device* image_words_9, float x_4, float y_3, float z_3)
{
    thread CyFieldSample_0 answer_0;
    float4 _S313 = float4(0.0, 0.0, 0.0, 0.0);

#line 537
    (&answer_0)->value_5 = _S313;
    (&answer_0)->resolved_0 = false;
    if(!cyFieldIsImage_0(image_words_9))
    {
        return answer_0;
    }

#line 541
    CyFieldHeader_0 _S314 = cyFieldReadHeader_0(image_words_9);

#line 541
    uint index_12 = 0U;


    for(;;)
    {

#line 544
        if(index_12 < 4U)
        {
        }
        else
        {

#line 544
            break;
        }
        (&answer_0)->value_5[index_12] = _S314.defaults_0[index_12];

#line 544
        index_12 = index_12 + 1U;

#line 544
    }

#line 549
    thread float4 base_4 = _S313;
    thread float4 delta_1 = _S313;

#line 550
    thread CyFieldHeader_0 _S315 = _S314;

#line 550
    bool _S316 = cyFieldSampleLayer_0(image_words_9, &_S315, 0U, x_4, y_3, z_3, &base_4);

#line 550
    thread CyFieldHeader_0 _S317 = _S314;

#line 550
    bool _S318 = cyFieldSampleLayer_0(image_words_9, &_S317, 1U, x_4, y_3, z_3, &delta_1);


    bool _S319 = !_S316;

#line 553
    bool _S320;

#line 553
    if(_S319)
    {

#line 553
        _S320 = !_S318;

#line 553
    }
    else
    {

#line 553
        _S320 = false;

#line 553
    }

#line 553
    if(_S320)
    {
        return answer_0;
    }
    (&answer_0)->resolved_0 = true;
    if(_S319)
    {

#line 558
        index_12 = 0U;

        for(;;)
        {

#line 560
            if(index_12 < 4U)
            {
            }
            else
            {

#line 560
                break;
            }
            base_4[index_12] = _S314.defaults_0[index_12];

#line 560
            index_12 = index_12 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S318)
    {
        (&answer_0)->value_5 = base_4;
        return answer_0;
    }
    (&answer_0)->value_5 = cyFieldCombine_0(_S314.rule_0, base_4, delta_1, _S314.components_0);
    return answer_0;
}


#line 35 "../../../src/rendering/shaders/cy/cloud_shadow.slang"
float cyCloudShadowAtImage_0(uint device* image_words_10, float x_5, float y_4, float z_4)
{

#line 35
    CyFieldSample_0 _S321 = cyFieldSample_0(image_words_10, x_5, y_4, z_4);

#line 41
    return saturate(_S321.value_5.x);
}


#line 207 "world.slang"
float sunThroughClouds_0(float3 world_2, KernelContext_0 thread* kernelContext_18)
{
    float4 placement_1 = kernelContext_18->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 212
    float _S322 = cyCloudShadowAtImage_0(kernelContext_18->cloudShadow_0->field_0, world_2.x + placement_1.x, world_2.y, world_2.z + placement_1.y);



    return _S322;
}


#line 216
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 216
struct pixelInput_0
{
    float3 world_3 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
};


#line 297
[[fragment]] pixelOutput_0 worldFragment(pixelInput_0 _S323 [[stage_in]], float4 clip_0 [[position]], WorldPush_0 constant* push_1 [[buffer(1)]], WorldCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 297
    thread KernelContext_0 kernelContext_19;

#line 297
    (&kernelContext_19)->push_0 = push_1;

#line 297
    (&kernelContext_19)->cloudShadow_0 = cloudShadow_1;

#line 297
    bool _S324;



    if((push_1->ambient_0.w) < -0.5)
    {

#line 301
        _S324 = (_S323.world_3.y) < ((&kernelContext_19)->cloudShadow_0->placement_0[int(2)].w);

#line 301
    }
    else
    {

#line 301
        _S324 = false;

#line 301
    }

#line 301
    if(_S324)
    {

#line 302
        discard_fragment();

#line 301
    }

#line 301
    float3 normal_2;


    if(((&kernelContext_19)->push_0->eye_0.w) > 1.5)
    {

#line 304
        float3 _S325 = cyMarchCloudBrickWithBudget_0(normalize(_S323.world_3 - (&kernelContext_19)->push_0->eye_0.xyz), _S323.color_0, normalize(- (&kernelContext_19)->push_0->light_0.xyz), (&kernelContext_19)->push_0->sun_0.xyz, push_1->ambient_0.xyz, uint((&kernelContext_19)->push_0->light_0.w), (&kernelContext_19)->push_0->eye_0.xz, cyCloudRayOffset_0(clip_0.xy), uint((&kernelContext_19)->push_0->sun_0.w), &kernelContext_19);

#line 304
        float3 _S326 = viewMedium_0(_S325, _S323.world_3, true, &kernelContext_19);

#line 319
        if(((&kernelContext_19)->push_0->eye_0.w) > 2.5)
        {

)cy_msl",
    R"cy_msl(#line 319
            normal_2 = _S326;

#line 319
        }
        else
        {

#line 319
            normal_2 = tonemap_0(_S326);

#line 319
        }

#line 319
        pixelOutput_0 _S327 = { float4(normal_2, 1.0) };

#line 319
        return _S327;
    }
    if(((&kernelContext_19)->push_0->eye_0.w) > 0.5)
    {

#line 321
        float3 _S328 = viewMedium_0(_S323.color_0, _S323.world_3, true, &kernelContext_19);

#line 321
        pixelOutput_0 _S329 = { float4(tonemap_0(_S328), 1.0) };

#line 326
        return _S329;
    }

#line 332
    float3 normal_3 = normalize(_S323.normal_1);
    float3 toEye_0 = normalize((&kernelContext_19)->push_0->eye_0.xyz - _S323.world_3);
    if((dot(normal_3, toEye_0)) < 0.0)
    {

#line 334
        normal_2 = - normal_3;

#line 334
    }
    else
    {

#line 334
        normal_2 = normal_3;

#line 334
    }

#line 334
    float3 albedo_1;

#line 344
    if(((&kernelContext_19)->push_0->light_0.w) > 0.5)
    {

#line 344
        float _S330 = wetSand_0(_S323.world_3.xz, &kernelContext_19);

#line 344
        albedo_1 = _S323.color_0 * mix(float3(1.0) , float3(0.34999999403953552, 0.30000001192092896, 0.23999999463558197), float3(_S330) );

#line 344
    }
    else
    {

#line 344
        albedo_1 = _S323.color_0;

#line 344
    }

#line 350
    if(((&kernelContext_19)->push_0->sun_0.w) <= 0.0)
    {

#line 350
        uint _S331 = cyDecalCount_0(&kernelContext_19);

#line 350
        _S324 = _S331 > 0U;

#line 350
    }
    else
    {

#line 350
        _S324 = false;

#line 350
    }

#line 350
    if(_S324)
    {
        thread CyDecalReceiver_0 receiver_2;
        (&receiver_2)->relativePosition_0 = _S323.world_3;
        (&receiver_2)->geometricNormal_0 = normal_2;
        (&receiver_2)->eyeDistance_0 = length(_S323.world_3 - (&kernelContext_19)->push_0->eye_0.xyz);
        (&receiver_2)->channels_0 = 1U;
        thread CyDecalSurface_0 decalled_0;
        (&decalled_0)->albedo_0 = albedo_1;
        (&decalled_0)->roughness_0 = 1.0;
        (&decalled_0)->metallic_0 = 0.0;
        (&decalled_0)->emission_0 = float3(0.0) ;
        (&decalled_0)->normal_0 = normal_2;
        float2 _S332 = clip_0.xy;

#line 363
        thread CyDecalReceiver_0 _S333 = receiver_2;

#line 363
        cyApplyTableDecals_0(&_S333, _S332, &decalled_0, &kernelContext_19);

#line 363
        normal_2 = (&decalled_0)->normal_0;

#line 363
        albedo_1 = (&decalled_0)->albedo_0;

#line 350
    }

#line 370
    float3 _S334 = (&kernelContext_19)->push_0->sun_0.xyz;

#line 370
    float _S335 = sunThroughClouds_0(_S323.world_3, &kernelContext_19);

#line 370
    float3 _S336 = _S334 * float3(_S335) ;

    float3 lit_2 = albedo_1 * (push_1->ambient_0.xyz + _S336 * float3(saturate(dot(normal_2, - (&kernelContext_19)->push_0->light_0.xyz))) );

#line 372
    float3 lit_3;

    if(((&kernelContext_19)->push_0->sun_0.w) > 0.0)
    {

#line 374
        lit_3 = lit_2 + _S336 * float3((pow(saturate(dot(normal_2, normalize(- (&kernelContext_19)->push_0->light_0.xyz + toEye_0))), 120.0) * (&kernelContext_19)->push_0->sun_0.w)) ;

#line 374
    }
    else
    {

#line 374
        lit_3 = lit_2;

#line 374
    }

#line 374
    float3 _S337 = viewMedium_0(lit_3, _S323.world_3, false, &kernelContext_19);

#line 374
    pixelOutput_0 _S338 = { float4(tonemap_0(_S337), 1.0) };

#line 386
    return _S338;
}

)cy_msl");

}  // namespace cy::sample::world
