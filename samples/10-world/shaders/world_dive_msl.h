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

/// world_dive_fragment.metal, 71289 bytes.
inline const auto kWorldDiveFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 112 "world.slang"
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


#line 222 "world.slang"
uint WorldDecalSource_word_0(uint index_0, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cloudShadow_0->decals_0[index_0];
}


#line 113 "../../../src/rendering/shaders/cy/decal.slang"
float3 wordFloat3_0(uint index_1, KernelContext_0 thread* kernelContext_1)
{

#line 113
    uint _S1 = WorldDecalSource_word_0(index_1, kernelContext_1);

    float _S2 = (as_type<float>((_S1)));

#line 115
    uint _S3 = WorldDecalSource_word_0(index_1 + 1U, kernelContext_1);

#line 115
    float _S4 = (as_type<float>((_S3)));

#line 115
    uint _S5 = WorldDecalSource_word_0(index_1 + 2U, kernelContext_1);

#line 115
    return float3(_S2, _S4, (as_type<float>((_S5))));
}


#line 108
float wordFloat_0(uint index_2, KernelContext_0 thread* kernelContext_2)
{

#line 108
    uint _S6 = WorldDecalSource_word_0(index_2, kernelContext_2);

    return (as_type<float>((_S6)));
}


#line 71
struct CyDecalReceiver_0
{
    float3 relativePosition_0;
    float3 geometricNormal_0;
    float eyeDistance_0;
    uint channels_0;
};


#line 85
struct CyDecalSurface_0
{
    float3 albedo_0;
    float roughness_0;
    float metallic_0;
    float3 emission_0;
    float3 normal_0;
};


#line 222 "world.slang"
uint WorldDecalSource_word_1(uint index_3, KernelContext_0 thread* kernelContext_3)
{
    return kernelContext_3->cloudShadow_0->decals_0[index_3];
}


#line 192 "../../../src/rendering/shaders/cy/decal.slang"
float cyDecalAngleFade_0(float cosine_0, float limit_0)
{

#line 192
    bool _S7;

    if(cosine_0 <= 0.0)
    {

#line 194
        _S7 = true;

#line 194
    }
    else
    {

#line 194
        _S7 = cosine_0 <= limit_0;

#line 194
    }

#line 194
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


#line 226 "world.slang"
float WorldDecalSource_mask_0(uint slot_0, float2 uv_0)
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


#line 147 "../../../src/rendering/shaders/cy/decal.slang"
float decalFbm_0(float2 uv_1, float frequency_0, uint seed_0)
{
    float _S19 = float(seed_0 % 4096U) * 1.61800003051757812;

#line 149
    uint octave_0 = 0U;

#line 149
    float scale_0 = frequency_0;

#line 149
    float amplitude_0 = 0.5;

#line 149
    float sum_0 = 0.0;



    for(;;)
    {

#line 153
        if(octave_0 < 3U)
        {
        }
        else
        {

#line 153
            break;
        }
        float sum_1 = sum_0 + valueNoise_0(float3(uv_1 * float2(scale_0) , _S19)) * amplitude_0;
        float amplitude_1 = amplitude_0 * 0.5;
        float scale_1 = scale_0 * 2.02999997138977051;

#line 153
        octave_0 = octave_0 + 1U;

#line 153
        scale_0 = scale_1;

#line 153
        amplitude_0 = amplitude_1;

#line 153
        sum_0 = sum_1;

#line 153
    }

#line 159
    return sum_0 / 0.875;
}


#line 167
float cyDecalShapeCoverage_0(uint shape_0, float2 uv_2, float a_0, float b_0, uint seed_1)
{
    float _S20 = length(uv_2 - float2(0.5) ) * 2.0;
    if(shape_0 == 1U)
    {

        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S20 + (decalFbm_0(uv_2, a_0, seed_1) - 0.5) * b_0);
    }
    if(shape_0 == 2U)
    {

        return 1.0 - smoothstep(b_0 * 0.69999998807907104, b_0, abs(_S20 - a_0));
    }
    if(shape_0 == 3U)
    {

)cy_msl",
    R"cy_msl(        return smoothstep(b_0, b_0 + 0.11999999731779099, decalFbm_0(uv_2, a_0, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S20));
    }
    return 1.0;
}


#line 220
void cyApplyDecal_0(uint rank_0, const CyDecalReceiver_0 thread* receiver_0, CyDecalSurface_0 thread* surface_0, KernelContext_0 thread* kernelContext_4)
{

#line 221
    uint _S21 = WorldDecalSource_word_1(4U, kernelContext_4);

    uint _S22 = _S21 + rank_0 * 36U;

#line 223
    uint _S23 = WorldDecalSource_word_1(_S22 + 28U, kernelContext_4);
    if((_S23 & (receiver_0->channels_0)) == 0U)
    {
        return;
    }

#line 226
    float3 _S24 = wordFloat3_0(_S22 + 4U, kernelContext_4);

#line 226
    float3 _S25 = wordFloat3_0(_S22 + 8U, kernelContext_4);

#line 226
    float3 _S26 = wordFloat3_0(_S22 + 12U, kernelContext_4);

#line 226
    float3 _S27 = receiver_0->relativePosition_0;

#line 226
    float3 _S28 = wordFloat3_0(_S22, kernelContext_4);

#line 231
    float3 _S29 = _S27 - _S28;
    float _S30 = dot(_S29, _S24);

#line 232
    float _S31 = dot(_S29, _S25);

#line 232
    float _S32 = dot(_S29, _S26);


    if(any((abs(float3(_S30, _S31, _S32))) > (float3(1.0) )))
    {
        return;
    }



    float _S33 = dot(receiver_0->geometricNormal_0, normalize(_S26));

#line 242
    float _S34 = wordFloat_0(_S22 + 3U, kernelContext_4);

#line 242
    float weight_0 = cyDecalAngleFade_0(_S33, _S34);

#line 242
    float _S35 = receiver_0->eyeDistance_0;

#line 242
    float _S36 = wordFloat_0(_S22 + 24U, kernelContext_4);

#line 242
    float _S37 = wordFloat_0(_S22 + 25U, kernelContext_4);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S35, _S36, _S37);

#line 243
    float _S38 = wordFloat_0(_S22 + 34U, kernelContext_4);

#line 243
    float weight_2;


    if(_S38 > 0.0)
    {

#line 246
        weight_2 = weight_1 * (1.0 - smoothstep(1.0 - _S38, 1.0, abs(_S32)));

#line 246
    }
    else
    {

#line 246
        weight_2 = weight_1;

#line 246
    }



    if(weight_2 <= 0.0)
    {
        return;
    }

#line 252
    float2 _S39 = float2(0.5) ;


    float2 _S40 = float2(_S30, _S31) * _S39 + _S39;

#line 255
    uint _S41 = WorldDecalSource_word_1(_S22 + 29U, kernelContext_4);

#line 255
    float _S42 = wordFloat_0(_S22 + 30U, kernelContext_4);

#line 255
    float _S43 = wordFloat_0(_S22 + 31U, kernelContext_4);

#line 255
    uint _S44 = WorldDecalSource_word_1(_S22 + 35U, kernelContext_4);

#line 255
    uint _S45 = WorldDecalSource_word_1(_S22 + 32U, kernelContext_4);

#line 255
    float _S46;

#line 261
    if(_S45 == 4294967295U)
    {

#line 261
        _S46 = 1.0;

#line 261
    }
    else
    {

#line 261
        _S46 = WorldDecalSource_mask_0(_S45, _S40);

#line 261
    }

    float _S47 = weight_2 * (cyDecalShapeCoverage_0(_S41, _S40, _S42, _S43, _S44) * _S46);
    if(_S47 <= 0.0)
    {
        return;
    }

#line 266
    float3 _S48 = wordFloat3_0(_S22 + 16U, kernelContext_4);

#line 266
    float3 _S49 = wordFloat3_0(_S22 + 20U, kernelContext_4);

#line 271
    float3 _S50 = surface_0->albedo_0;

#line 271
    float _S51 = wordFloat_0(_S22 + 7U, kernelContext_4);

#line 271
    surface_0->albedo_0 = mix(_S50, _S48, float3((_S47 * _S51)) );
    float _S52 = surface_0->roughness_0;

#line 272
    float _S53 = wordFloat_0(_S22 + 19U, kernelContext_4);

#line 272
    float _S54 = wordFloat_0(_S22 + 11U, kernelContext_4);

#line 272
    surface_0->roughness_0 = mix(_S52, _S53, _S47 * _S54);

    float _S55 = surface_0->metallic_0;

#line 274
    float _S56 = wordFloat_0(_S22 + 23U, kernelContext_4);

#line 274
    float _S57 = wordFloat_0(_S22 + 26U, kernelContext_4);

#line 274
    surface_0->metallic_0 = mix(_S55, _S56, _S47 * _S57);

    float3 _S58 = surface_0->emission_0;

#line 276
    float _S59 = wordFloat_0(_S22 + 27U, kernelContext_4);

#line 276
    surface_0->emission_0 = mix(_S58, _S49, float3((_S47 * _S59)) );

#line 276
    float _S60 = wordFloat_0(_S22 + 33U, kernelContext_4);

#line 276
    float _S61 = wordFloat_0(_S22 + 15U, kernelContext_4);

#line 284
    float _S62 = _S60 * _S61 * weight_2;
    if(_S62 > 0.0)
    {

        float2 _S63 = float2(0.00390625, 0.0);

        float2 _S64 = float2(0.0, 0.00390625);



        float3 _S65 = float3(_S62)  * (float3(((cyDecalShapeCoverage_0(_S41, _S40 + _S63, _S42, _S43, _S44) - cyDecalShapeCoverage_0(_S41, _S40 - _S63, _S42, _S43, _S44)) / 0.0078125 * (length(_S24) * 0.5)))  * normalize(_S24) + float3(((cyDecalShapeCoverage_0(_S41, _S40 + _S64, _S42, _S43, _S44) - cyDecalShapeCoverage_0(_S41, _S40 - _S64, _S42, _S43, _S44)) / 0.0078125 * (length(_S25) * 0.5)))  * normalize(_S25));


        surface_0->normal_0 = normalize(surface_0->normal_0 - (_S65 - surface_0->normal_0 * float3(dot(surface_0->normal_0, _S65)) ));

#line 285
    }

#line 299
    return;
}


#line 334
uint cyDecalTableListEntry_0(uint index_4, KernelContext_0 thread* kernelContext_5)
{

#line 334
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


#line 306 "../../../src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(float3 relativePosition_1, float2 pixel_1, KernelContext_0 thread* kernelContext_6)
{

#line 306
    uint _S70 = WorldDecalSource_word_1(5U, kernelContext_6);

    if(_S70 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

#line 312
    uint _S71 = WorldDecalSource_word_1(8U, kernelContext_6);

#line 312
    uint _S72 = WorldDecalSource_word_1(9U, kernelContext_6);

#line 312
    uint _S73 = WorldDecalSource_word_1(10U, kernelContext_6);
    (&grid_3)->dimensions_0 = uint3(_S71, _S72, _S73);

#line 313
    uint _S74 = WorldDecalSource_word_1(11U, kernelContext_6);
    (&grid_3)->maxLightsPerCluster_0 = _S74;

)cy_msl",
    R"cy_msl(#line 314
    float _S75 = wordFloat_0(12U, kernelContext_6);
    (&grid_3)->sliceScale_0 = _S75;

#line 315
    float _S76 = wordFloat_0(13U, kernelContext_6);
    (&grid_3)->sliceBias_0 = _S76;

#line 316
    float _S77 = wordFloat_0(14U, kernelContext_6);
    (&grid_3)->nearPlane_0 = _S77;

#line 317
    float _S78 = wordFloat_0(15U, kernelContext_6);
    (&grid_3)->farPlane_0 = _S78;
    if(_S73 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 321
    uint _S79 = WorldDecalSource_word_1(16U, kernelContext_6);

#line 321
    uint _S80 = WorldDecalSource_word_1(17U, kernelContext_6);

    uint2 _S81 = uint2(_S79, _S80);

#line 323
    float3 _S82 = wordFloat3_0(18U, kernelContext_6);

#line 323
    float _S83 = wordFloat_0(21U, kernelContext_6);
    float4 _S84 = float4(_S82, _S83);
    float _S85 = dot(_S84.xyz, relativePosition_1) + _S84.w;
    uint2 _S86 = uint2(pixel_1);

#line 326
    thread ClusterGrid_0 _S87 = grid_3;

#line 326
    uint3 _S88 = clusterCoordOf_0(&_S87, _S86, _S81, _S85);

#line 326
    thread ClusterGrid_0 _S89 = grid_3;

#line 326
    uint _S90 = clusterIndexOf_0(&_S89, _S88);

#line 326
    uint _S91 = WorldDecalSource_word_1(6U, kernelContext_6);

    uint _S92 = _S91 + _S90 * 2U;

#line 328
    uint _S93 = WorldDecalSource_word_1(_S92, kernelContext_6);

#line 328
    uint _S94 = WorldDecalSource_word_1(_S92 + 1U, kernelContext_6);
    return uint2(_S93, _S94);
}


#line 285 "world.slang"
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

#line 78
    return mix(mix(_S118, _S122, _S129), mix(_S126, mix(_S127, _S128, _S117), _S129), _S111.z);
}


#line 135 "../../../src/rendering/shaders/cy/decal.slang"
uint cyDecalCount_0(KernelContext_0 thread* kernelContext_10)
{

#line 135
    uint _S130 = WorldDecalSource_word_0(0U, kernelContext_10);

#line 135
    uint _S131;

)cy_msl",
    R"cy_msl(    if(_S130 == 1129923651U)
    {

#line 137
        uint _S132 = WorldDecalSource_word_0(2U, kernelContext_10);

#line 137
        _S131 = _S132;

#line 137
    }
    else
    {

#line 137
        _S131 = 0U;

#line 137
    }

#line 137
    return _S131;
}


#line 341
void cyApplyTableDecals_0(const CyDecalReceiver_0 thread* receiver_1, float2 pixel_2, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_11)
{

#line 342
    uint _S133 = cyDecalCount_0(kernelContext_11);


    if(_S133 == 0U)
    {
        return;
    }

#line 347
    uint2 _S134 = cyDecalTableList_0(receiver_1->relativePosition_0, pixel_2, kernelContext_11);

#line 347
    uint slot_1 = 0U;


    for(;;)
    {

#line 350
        if(slot_1 < (_S134.y))
        {
        }
        else
        {

#line 350
            break;
        }

#line 350
        uint _S135 = cyDecalTableListEntry_0(_S134.x + slot_1, kernelContext_11);


        if(_S135 < _S133)
        {

#line 353
            cyApplyDecal_0(_S135, receiver_1, surface_1, kernelContext_11);

#line 353
        }

#line 350
        slot_1 = slot_1 + 1U;

#line 350
    }

#line 358
    return;
}


#line 285 "world.slang"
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


#line 115
float3 cyMarchCloudBrickWithBudget_0(float3 direction_0, float3 clear_0, float3 toSun_0, float3 sunRadiance_0, float3 ambientRadiance_0, uint requestedSteps_0, float2 eyeHorizontal_0, uint shadowStyle_0, KernelContext_0 thread* kernelContext_13)
{

#line 121
    thread CloudBrick_0 brick_1;

#line 121
    uint _S145 = WorldCloudBrickSource_word_1(0U, kernelContext_13);
    (&brick_1)->width_1 = _S145;
    if(_S145 == 0U)
    {

#line 124
        return clear_0;
    }

#line 124
    uint _S146 = WorldCloudBrickSource_word_1(1U, kernelContext_13);
    (&brick_1)->height_1 = _S146;

#line 125
    uint _S147 = WorldCloudBrickSource_word_1(2U, kernelContext_13);
    (&brick_1)->base_1 = _S147;

#line 126
    uint _S148 = WorldCloudBrickSource_word_1(3U, kernelContext_13);
    (&brick_1)->bottom_0 = (as_type<float>((_S148)));

#line 127
    uint _S149 = WorldCloudBrickSource_word_1(4U, kernelContext_13);
    (&brick_1)->top_0 = (as_type<float>((_S149)));

#line 128
    uint _S150 = WorldCloudBrickSource_word_1(5U, kernelContext_13);
    (&brick_1)->radius_0 = (as_type<float>((_S150)));

#line 129
    uint _S151 = WorldCloudBrickSource_word_1(6U, kernelContext_13);
    float _S152 = (as_type<float>((_S151)));

#line 130
    (&brick_1)->eyeAltitude_0 = _S152;

#line 130
    uint _S153 = WorldCloudBrickSource_word_1(7U, kernelContext_13);
    float _S154 = (as_type<float>((_S153)));

#line 131
    (&brick_1)->planetRadius_0 = _S154;

#line 131
    uint _S155 = WorldCloudBrickSource_word_1(8U, kernelContext_13);
    (&brick_1)->nearRadius_0 = (as_type<float>((_S155)));

#line 132
    uint _S156 = WorldCloudBrickSource_word_1(9U, kernelContext_13);
    (&brick_1)->nearCells_0 = float(_S156);

#line 133
    uint _S157 = WorldCloudBrickSource_word_1(10U, kernelContext_13);
    float _S158 = (as_type<float>((_S157)));

#line 134
    uint _S159 = WorldCloudBrickSource_word_1(11U, kernelContext_13);

#line 134
    (&brick_1)->latticeOrigin_0 = float2(_S158, (as_type<float>((_S159))));

    float _S160 = direction_0.y;

#line 136
    float2 _S161 = cloudShell_0(0.0, _S152, _S154, _S160);

    float _S162 = _S161.x;

#line 138
    bool _S163;

#line 138
    if(_S162 >= 0.0)
    {

#line 138
        _S163 = _S162 <= (_S161.y);

#line 138
    }
    else
    {

#line 138
        _S163 = false;

#line 138
    }

#line 138
    float _S164;

#line 138
    if(_S163)
    {

#line 138
        _S164 = _S162;

#line 138
    }
    else
    {

#line 138
        _S164 = (&brick_1)->radius_0;

#line 138
    }
    float2 _S165 = cloudShell_0((&brick_1)->bottom_0, (&brick_1)->eyeAltitude_0, (&brick_1)->planetRadius_0, _S160);
    float2 _S166 = cloudShell_0((&brick_1)->top_0, (&brick_1)->eyeAltitude_0, (&brick_1)->planetRadius_0, _S160);
    float _S167 = _S166.y;

#line 141
    if(_S167 <= 0.0)
    {

#line 142
        return clear_0;
    }

#line 142
    float farDistance_0;

#line 142
    float nearDistance_0;


    if(((&brick_1)->eyeAltitude_0) < ((&brick_1)->bottom_0))
    {

#line 146
        float _S168 = max(_S165.y, 0.0);

)cy_msl",
    R"cy_msl(#line 146
        farDistance_0 = _S167;

#line 146
        nearDistance_0 = _S168;

#line 145
    }
    else
    {

#line 147
        if(((&brick_1)->eyeAltitude_0) > ((&brick_1)->top_0))
        {
            float _S169 = _S166.x;

#line 149
            if(_S169 < 0.0)
            {

#line 150
                return clear_0;
            }
            float _S170 = _S165.x;

#line 152
            if(_S170 >= 0.0)
            {

#line 152
                _S163 = _S170 <= (_S165.y);

#line 152
            }
            else
            {

#line 152
                _S163 = false;

#line 152
            }

#line 152
            if(_S163)
            {

#line 152
                farDistance_0 = _S170;

#line 152
            }
            else
            {

#line 152
                farDistance_0 = _S167;

#line 152
            }

#line 152
            nearDistance_0 = _S169;

#line 147
        }
        else
        {

#line 147
            farDistance_0 = _S167;

#line 147
            nearDistance_0 = 0.0;

#line 147
        }

#line 145
    }

#line 155
    float _S171 = min(farDistance_0, min(_S164, (&brick_1)->radius_0));
    if(_S171 <= nearDistance_0)
    {

#line 157
        return clear_0;
    }
    float _S172 = clamp(dot(direction_0, toSun_0), -1.0, 1.0);



    float _S173 = mix(560.0, 1080.0, 1.0 - smoothstep(0.05999999865889549, 0.5, toSun_0.y));
    float _S174 = 0.5 * _S173;

#line 164
    float _S175 = 220.0 + _S174;
    float _S176 = 0.68999999761581421 * cloudPhase_0(_S172, 0.47999998927116394) + 0.20999999344348907 * cloudPhase_0(_S172, -0.18000000715255737);

#line 170
    float _S177 = clamp((&brick_1)->nearRadius_0 / max(max(abs(direction_0.x), abs(direction_0.z)), 0.00000999999974738), nearDistance_0, _S171);


    float _S178 = smoothstep(0.64999997615814209, 0.98000001907348633, _S172);
    float _S179 = 1.0 / ((&brick_1)->top_0 - (&brick_1)->bottom_0);
    float _S180 = 1.0 / (&brick_1)->radius_0;
    uint _S181 = clamp(requestedSteps_0, 40U, 112U);
    bool _S182 = _S181 == 112U;


    if(_S182)
    {

#line 180
        _S164 = 0.15999999642372131;

#line 180
    }
    else
    {

#line 180
        _S164 = 0.25;

#line 180
    }
    bool _S183 = _S181 > 40U;
    if(_S183)
    {

#line 182
        _S164 = mix(0.5 - _S164, 0.5 + _S164, valueNoise_0(direction_0 * float3(1138.0)  + float3(29.0) ));

#line 182
    }
    else
    {

#line 182
        _S164 = 0.5;

#line 182
    }

#line 182
    uint _S184;

    if(_S177 >= _S171)
    {

#line 184
        _S184 = _S181;

#line 184
    }
    else
    {

#line 185
        if(_S177 <= nearDistance_0)
        {

#line 185
            _S184 = 0U;

#line 185
        }
        else
        {

#line 185
            _S184 = _S181 * 13U / 20U;

#line 185
        }

#line 184
    }

    float _S185 = _S177 - nearDistance_0;

#line 186
    float _S186 = _S185 / float(max(_S184, 1U));
    float _S187 = (_S171 - _S177) / float(max(_S181 - _S184, 1U));
    float _S188 = (&brick_1)->planetRadius_0 + (&brick_1)->eyeAltitude_0;


    if(shadowStyle_0 == 1U)
    {

#line 191
        farDistance_0 = 0.55000001192092896;

#line 191
    }
    else
    {

#line 192
        if(shadowStyle_0 == 2U)
        {

#line 192
            farDistance_0 = 1.60000002384185791;

#line 192
        }
        else
        {

#line 192
            farDistance_0 = 1.0;

#line 192
        }

#line 191
    }


    float3 _S189 = float3(0.0) ;

#line 194
    uint i_0 = 0U;

#line 194
    float transmittance_0 = 1.0;

#line 194
    float3 scatter_0 = _S189;
    for(;;)
    {

#line 195
        if(i_0 < _S181)
        {
        }
        else
        {

#line 195
            break;
        }
        bool _S190 = i_0 < _S184;

#line 197
        float step_0;
        if(_S190)
        {

#line 198
            step_0 = _S186;

#line 198
        }
        else
        {

#line 198
            step_0 = _S187;

#line 198
        }

#line 198
        uint _S191;
        if(_S190)
        {

#line 199
            _S191 = i_0;

#line 199
        }
        else
        {

#line 199
            _S191 = i_0 - _S184;

#line 199
        }


        if(_S183)
        {

#line 202
            _S163 = (_S191 & 1U) != 0U;

#line 202
        }
        else
        {

#line 202
            _S163 = false;

#line 202
        }

)cy_msl",
    R"cy_msl(#line 202
        float _S192;

#line 202
        if(_S163)
        {

#line 202
            _S192 = 1.0 - _S164;

#line 202
        }
        else
        {

#line 202
            _S192 = _S164;

#line 202
        }

#line 202
        float _S193;
        if(_S190)
        {

#line 203
            _S193 = nearDistance_0 + (float(i_0) + _S192) * step_0;

#line 203
        }
        else
        {

#line 203
            _S193 = _S177 + (float(i_0 - _S184) + _S192) * step_0;

#line 203
        }

#line 203
        bool _S194;

        if(_S183)
        {

#line 205
            _S194 = !_S182;

#line 205
        }
        else
        {

#line 205
            _S194 = false;

#line 205
        }

#line 205
        bool _S195;

#line 205
        if(_S194)
        {

#line 205
            _S195 = _S190;

#line 205
        }
        else
        {

#line 205
            _S195 = false;

#line 205
        }

#line 205
        float distance_0;

#line 205
        float step_1;

#line 205
        if(_S195)
        {


            float _S196 = 1.0 / float(_S184);
            float _S197 = float(i_0) * _S196;
            float _S198 = float(i_0 + 1U) * _S196;
            float _S199 = _S197 * (0.62000000476837158 + 0.37999999523162842 * _S197);
            float _S200 = _S198 * (0.62000000476837158 + 0.37999999523162842 * _S198);
            float _S201 = (_S200 - _S199) * _S185;

#line 214
            distance_0 = nearDistance_0 + mix(_S199, _S200, _S192) * _S185;

#line 214
            step_1 = _S201;

#line 205
        }
        else
        {

#line 205
            distance_0 = _S193;

#line 205
            step_1 = step_0;

#line 205
        }

#line 217
        thread float3 point_1 = direction_0 * float3(distance_0) ;
        float _S202 = (2.0 * _S188 * _S160 + distance_0) * distance_0;
        point_1.y = (&brick_1)->eyeAltitude_0 + _S202 / (sqrt(_S188 * _S188 + _S202) + _S188);

#line 219
        thread CloudBrick_0 _S203 = brick_1;

#line 219
        float _S204 = brickDensity_0(point_1, &_S203, kernelContext_13);


        float density_0 = _S204 * (1.0 - smoothstep(0.74000000953674316, 1.0, distance_0 / (&brick_1)->radius_0));
        if(density_0 < 9.99999997475242708e-07)
        {

#line 224
            i_0 = i_0 + 1U;

#line 195
            continue;
        }

#line 195
        bool _S205;

#line 228
        if(_S181 >= 64U)
        {

#line 228
            _S205 = density_0 < 0.01200000010430813;

#line 228
        }
        else
        {

#line 228
            _S205 = false;

#line 228
        }

#line 228
        bool _S206;

#line 228
        if(_S205)
        {

#line 228
            _S206 = distance_0 < 22000.0;

#line 228
        }
        else
        {

#line 228
            _S206 = false;

#line 228
        }

#line 228
        float density_1;

#line 228
        float tau_0;

#line 228
        if(_S206)
        {
            float3 _S207 = float3(point_1.x + eyeHorizontal_0.x, point_1.y, point_1.z + eyeHorizontal_0.y);
            float _S208 = valueNoise_0(_S207 / float3(165.0) );


            if(_S182)
            {

#line 234
                density_1 = 1.0 - smoothstep(71.0, 214.0, step_1);

#line 234
            }
            else
            {

#line 234
                density_1 = 0.0;

#line 234
            }
            if(density_1 > 0.0)
            {

#line 235
                tau_0 = valueNoise_0(_S207 / float3(71.0)  + float3(13.0) );

#line 235
            }
            else
            {

#line 235
                tau_0 = 0.5;

#line 235
            }

#line 235
            density_1 = density_0 * (1.0 - 0.75999999046325684 * ((1.0 - smoothstep(0.0020000000949949, 0.01200000010430813, density_0)) * (1.0 - smoothstep(12000.0, 22000.0, distance_0))) * (1.0 - smoothstep(0.15000000596046448, 0.77999997138977051, 0.72000002861022949 * _S208 + 0.2800000011920929 * mix(0.5, tau_0, density_1))));

#line 228
        }
        else
        {

#line 228
            density_1 = density_0;

#line 228
        }

#line 246
        if(_S182)
        {
            float3 _S209 = point_1 + toSun_0 * float3(55.0) ;

#line 248
            thread CloudBrick_0 _S210 = brick_1;

#line 248
            float _S211 = brickDensity_0(_S209, &_S210, kernelContext_13);
            float3 _S212 = point_1 + toSun_0 * float3(165.0) ;

#line 249
            thread CloudBrick_0 _S213 = brick_1;

#line 249
            float _S214 = brickDensity_0(_S212, &_S213, kernelContext_13);

#line 249
            float _S215 = _S211 + _S214;
            float3 _S216 = point_1 + toSun_0 * float3((220.0 + 0.25 * _S173)) ;

#line 250
            thread CloudBrick_0 _S217 = brick_1;

#line 250
            float _S218 = brickDensity_0(_S216, &_S217, kernelContext_13);
            float3 _S219 = point_1 + toSun_0 * float3((220.0 + 0.75 * _S173)) ;

#line 251
            thread CloudBrick_0 _S220 = brick_1;

#line 251
            float _S221 = brickDensity_0(_S219, &_S220, kernelContext_13);

#line 251
            tau_0 = _S215 * 110.0 + (_S218 + _S221) * _S174;

#line 246
        }
        else
        {

#line 256
            float3 _S222 = point_1 + toSun_0 * float3(110.0) ;

#line 256
            thread CloudBrick_0 _S223 = brick_1;

#line 256
            float _S224 = brickDensity_0(_S222, &_S223, kernelContext_13);

#line 256
            float _S225 = _S224 * 220.0;
            float3 _S226 = point_1 + toSun_0 * float3(_S175) ;

#line 257
            thread CloudBrick_0 _S227 = brick_1;

)cy_msl",
    R"cy_msl(#line 257
            float _S228 = brickDensity_0(_S226, &_S227, kernelContext_13);

#line 257
            tau_0 = _S225 + _S228 * _S173;

#line 246
        }

#line 259
        float _S229 = tau_0 * farDistance_0;
        float _S230 = exp(-0.23999999463558197 * _S229);
        float _S231 = exp(- _S229);

#line 274
        float _S232 = exp(- density_1 * step_1);

        float3 scatter_1 = scatter_0 + mix((ambientRadiance_0 * float3((1.22000002861022949 + 0.40000000596046448 * _S230))  + sunRadiance_0 * float3((0.30000001192092896 * _S230 * (1.0 - 0.25 * exp(-220.0 * density_1)))) ) * float3((1.0 - (1.0 - smoothstep(0.05999999865889549, 0.57999998331069946, (point_1.y - (&brick_1)->bottom_0) * _S179)) * (0.11999999731779099 + 0.20000000298023224 * (1.0 - _S230))))  + sunRadiance_0 * float3(((0.72000002861022949 + 0.20000000298023224 * (_S178 * _S231 * transmittance_0)) * _S176 * _S231)) , clear_0, float3((smoothstep(0.25999999046325684, 1.0, distance_0 * _S180) * 0.86000001430511475)) ) * float3((transmittance_0 * (1.0 - _S232))) ;
        float transmittance_1 = transmittance_0 * _S232;
        if(transmittance_1 < 0.00499999988824129)
        {

#line 278
            transmittance_0 = transmittance_1;

#line 278
            scatter_0 = scatter_1;
            break;
        }

#line 279
        transmittance_0 = transmittance_1;

#line 279
        scatter_0 = scatter_1;

#line 195
        i_0 = i_0 + 1U;

#line 195
    }

#line 281
    return clear_0 * float3(transmittance_0)  + scatter_0;
}


#line 199 "world.slang"
float3 tonemap_0(float3 radiance_0)
{

    return pow(saturate(radiance_0 / (float3(1.0)  + radiance_0)), float3(0.45454543828964233) );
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
    float _S233 = signedDepth_0 + 0.03999999910593033;
    return _S233 * _S233 / 0.15999999642372131;
}

float cySubmergedLength_0(float3 eye_1, float3 point_2, float waterHeight_0)
{
    float _S234 = waterHeight_0 - eye_1.y;
    float _S235 = waterHeight_0 - point_2.y;
    float _S236 = _S235 - _S234;

#line 19
    float _S237;

    if((abs(_S236)) < 0.00000999999974738)
    {

#line 21
        _S237 = saturate((_S234 + 0.03999999910593033) / 0.07999999821186066);

#line 21
    }
    else
    {

#line 21
        _S237 = saturate((waterLengthPrimitive_0(_S235) - waterLengthPrimitive_0(_S234)) / _S236);

#line 21
    }


    return length(point_2 - eye_1) * _S237;
}


float3 cyThroughWater_0(float3 source_0, float3 extinction_0, float3 background_0, float metres_1)
{
    float3 _S238 = exp(- max(extinction_0, float3(0.0) ) * float3(max(metres_1, 0.0)) );
    return background_0 * _S238 + (float3(1.0)  - _S238) * source_0;
}


#line 58 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
bool cyAerialPerspectiveEnabled_0(float4 device* table_words_0)
{
    return (table_words_0[int(0)].w) > 0.5;
}

float cyAerialSliceDepth_0(float4 shape_1, float4 planes_0, float slice_0)
{
    float _S239 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S239) / _S239, max(shape_1.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_1, float4 shape_2, uint slice_1, uint x_0, uint y_0, uint which_0)
{

    uint width_2 = uint(shape_2.x);


    return table_words_1[5U + (slice_1 * uint(shape_2.y) * width_2 + y_0 * width_2 + x_0) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_2, float4 shape_3, uint slice_2, float2 texel_0, uint which_1)
{

    float _S240 = shape_3.x;
    float _S241 = shape_3.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S240 - 1.0, _S241 - 1.0));
    float _S242 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S242);
    float _S243 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S243);
    uint _S244 = min(x0_0 + 1U, uint(_S240) - 1U);
    uint _S245 = min(y0_0 + 1U, uint(_S241) - 1U);



    float3 _S246 = float3((_S242 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_2, shape_3, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_2, shape_3, slice_2, _S244, y0_0, which_1), _S246), mix(cyAerialFetch_0(table_words_2, shape_3, slice_2, x0_0, _S245, which_1), cyAerialFetch_0(table_words_2, shape_3, slice_2, _S244, _S245, which_1), _S246), float3((_S243 - float(y0_0))) );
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
    float3 _S247 = float3(1.0) ;

#line 102
    (&result_2)->transmittance_2 = _S247;
    float3 _S248 = float3(0.0) ;

#line 103
    (&result_2)->inScattering_0 = _S248;

    float4 forward_0 = table_words_3[int(0)];
    float4 right_0 = table_words_3[int(1)];
    float4 up_0 = table_words_3[int(2)];
    float4 shape_4 = table_words_3[int(3)];
    float4 planes_1 = table_words_3[int(4)];
    float depth_0 = dot(offset_0, forward_0.xyz);

#line 110
    bool _S249;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S249 = true;

#line 111
    }
    else
    {

#line 111
        _S249 = depth_0 <= 0.0;

#line 111
    }

#line 111
    if(_S249)
    {
        return result_2;
    }



    float2 texel_1 = float2((dot(offset_0, right_0.xyz) / (depth_0 * right_0.w) * 0.5 + 0.5) * shape_4.x - 0.5, (dot(offset_0, up_0.xyz) / (depth_0 * up_0.w) * 0.5 + 0.5) * shape_4.y - 0.5);



    float _S250 = shape_4.z;

#line 122
    uint last_0 = uint(_S250) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_4, planes_1, 0.0);



    float _S251 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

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
        float _S252 = planes_1.x;


        uint _S253 = min(uint(max(pow(saturate((depth_0 - _S252) / max(planes_1.y - _S252, 9.99999997475242708e-07)), 1.0 / max(shape_4.w, 1.0)) * _S250 - 1.0, 0.0)), last_0);

#line 133
        float3 _S254 = cyAerialPlane_0(table_words_3, shape_4, _S253, texel_1, 0U);

#line 133
        float3 _S255 = cyAerialPlane_0(table_words_3, shape_4, _S253, texel_1, 1U);


        uint _S256 = _S253 + 1U;

#line 136
        uint _S257 = min(_S256, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_4, planes_1, float(_S253));
        float farEdge_0 = cyAerialSliceDepth_0(shape_4, planes_1, float(_S256));
        if(_S253 == last_0)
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
        farSlice_0 = _S257;

#line 139
        nearT_0 = _S254;

#line 139
        nearS_0 = _S255;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S247;

#line 128
        fraction_0 = _S251;

)cy_msl",
    R"cy_msl(#line 128
        nearS_0 = _S248;

#line 128
    }

#line 128
    float3 _S258 = cyAerialPlane_0(table_words_3, shape_4, farSlice_0, texel_1, 1U);

#line 143
    float3 _S259 = float3(fraction_0) ;

#line 143
    (&result_2)->transmittance_2 = mix(nearT_0, cyAerialPlane_0(table_words_3, shape_4, farSlice_0, texel_1, 0U), _S259);
    (&result_2)->inScattering_0 = mix(nearS_0, _S258, _S259);
    return result_2;
}


float3 cyApplyAerialPerspective_0(float4 device* table_words_4, float3 radiance_1, float3 offset_1)
{

#line 150
    CyAerialPerspective_0 _S260 = cyAerialPerspectiveAt_0(table_words_4, offset_1);


    return radiance_1 * _S260.transmittance_2 + _S260.inScattering_0;
}


#line 233 "world.slang"
float3 throughAir_0(float3 lit_0, float3 world_0, KernelContext_0 thread* kernelContext_14)
{

#line 233
    float4 device* table_words_5 = kernelContext_14->cloudShadow_0->aerial_0;



    if(!cyAerialPerspectiveEnabled_0(table_words_5))
    {
        return lit_0;
    }
    return cyApplyAerialPerspective_0(table_words_5, lit_0, world_0 - kernelContext_14->push_0->eye_0.xyz);
}


#line 264
float3 viewMedium_0(float3 lit_1, float3 point_3, bool emissive_0, KernelContext_0 thread* kernelContext_15)
{
    if((kernelContext_15->push_0->ambient_0.w) > 0.5)
    {
        float4 _S261 = kernelContext_15->cloudShadow_0->placement_0[int(1)];
        float4 _S262 = kernelContext_15->cloudShadow_0->placement_0[int(2)];
        float _S263 = cySubmergedLength_0(kernelContext_15->push_0->eye_0.xyz, point_3, _S262.w);
        if(_S263 > 0.0)
        {


            return cyThroughWater_0(_S262.xyz * (kernelContext_15->push_0->ambient_0.xyz + float3(0.34999999403953552)  * (kernelContext_15->push_0->sun_0.xyz * float3(saturate(- kernelContext_15->push_0->light_0.y)) )) * float3(_S261.w) , _S261.xyz, lit_1, _S263);
        }

#line 266
    }

#line 266
    float3 _S264;

#line 278
    if(emissive_0)
    {

#line 278
        _S264 = lit_1;

#line 278
    }
    else
    {

#line 278
        float3 _S265 = throughAir_0(lit_1, point_3, kernelContext_15);

#line 278
        _S264 = _S265;

#line 278
    }

#line 278
    return _S264;
}


#line 245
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

#line 255
        return 0.0;
    }

#line 256
    uint2 _S266 = uint2(p_1);
    float2 f_0 = fract(p_1);

#line 257
    float _S267 = sandCell_0(_S266, kernelContext_17);

#line 257
    float _S268 = sandCell_0(_S266 + uint2(1U, 0U), kernelContext_17);
    float _S269 = f_0.x;

#line 258
    float low_0 = mix(_S267, _S268, _S269);

#line 258
    float _S270 = sandCell_0(_S266 + uint2(0U, 1U), kernelContext_17);

#line 258
    float _S271 = sandCell_0(_S266 + uint2(1U, 1U), kernelContext_17);

    return mix(low_0, mix(_S270, _S271, _S269), f_0.y) * smoothstep(0.0, 6.0, min(margin_0.x, margin_0.y));
}


#line 148 "../../../src/rendering/shaders/cy/field.slang"
bool cyFieldIsImage_0(uint device* image_words_0)
{

#line 148
    bool _S272;

    if(image_words_0[int(0)] == 1129924164U)
    {

#line 150
        _S272 = image_words_0[int(1)] == 1U;

#line 150
    }
    else
    {

#line 150
        _S272 = false;

#line 150
    }

#line 150
    return _S272;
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
    int _S273 = value_2 % divisor_0;

#line 315
    bool _S274;

#line 315
    if(_S273 != int(0))
    {

#line 315
        _S274 = (value_2 < int(0)) != (divisor_0 < int(0));

#line 315
    }
    else
    {

#line 315
        _S274 = false;

#line 315
    }

#line 315
    int _S275;

#line 315
    if(_S274)
    {

#line 315
        _S275 = quotient_0 - int(1);

#line 315
    }
    else
    {

#line 315
        _S275 = quotient_0;

#line 315
    }

#line 315
    return _S275;
}


#line 280
bool cyFieldFindEntry_0(uint device* image_words_2, const CyFieldHeader_0 thread* header_1, uint layer_0, int tileX_0, int tileZ_0, uint thread* payloadWords_0)
{

)cy_msl",
    R"cy_msl(    *payloadWords_0 = 0U;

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
        bool _S276;
        if(entryLayer_0 < layer_0)
        {

#line 293
            _S276 = true;

#line 293
        }
        else
        {

#line 293
            if(entryLayer_0 == layer_0)
            {

#line 293
                _S276 = entryZ_0 < tileZ_0;

#line 293
            }
            else
            {

#line 293
                _S276 = false;

#line 293
            }

#line 293
        }

#line 293
        bool before_0;

#line 293
        bool _S277;

#line 293
        if(_S276)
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
                _S277 = entryX_0 < tileX_0;

#line 294
            }
            else
            {

#line 294
                _S277 = false;

#line 294
            }

#line 294
            before_0 = _S277;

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
            _S277 = entryZ_0 == tileZ_0;

#line 300
        }
        else
        {

#line 300
            _S277 = false;

#line 300
        }

#line 300
        bool _S278;

#line 300
        if(_S277)
        {

#line 300
            _S278 = entryX_0 == tileX_0;

#line 300
        }
        else
        {

#line 300
            _S278 = false;

#line 300
        }

#line 300
        if(_S278)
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
    bool _S279 = (header_2->interpolation_0) == 1U;

#line 368
    (&lattice_0)->linear_0 = _S279;
    if(_S279)
    {

#line 376
        float u_0 = x_1 / header_2->cellMetres_0 - 0.5;
        float w_0 = z_0 / header_2->cellMetres_0 - 0.5;
        int _S280 = cyFieldIfloor_0(u_0);

#line 378
        (&lattice_0)->i0_0 = _S280;
        int _S281 = cyFieldIfloor_0(w_0);

#line 379
        (&lattice_0)->k0_0 = _S281;
        (&lattice_0)->fx_0 = u_0 - float(_S280);
        (&lattice_0)->fz_0 = w_0 - float(_S281);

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
    bool _S282;
    if((&lattice_0)->linear_0)
    {

#line 390
        _S282 = (header_2->verticalCells_0) > 1U;

#line 390
    }
    else
    {

#line 390
        _S282 = false;

#line 390
    }

#line 390
    if(_S282)
    {
        float v_1 = vertical_1 - 0.5;
        int _S283 = cyFieldIfloor_0(v_1);

#line 393
        (&lattice_0)->j0_0 = _S283;
        (&lattice_0)->fy_0 = v_1 - float(_S283);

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

)cy_msl",
    R"cy_msl(
#line 177
uint cyFieldEncodingStride_0(uint encoding_1)
{
    if(encoding_1 == 0U)
    {
        return 4U;
    }

#line 181
    bool _S284;

    if(encoding_1 == 2U)
    {

#line 183
        _S284 = true;

#line 183
    }
    else
    {

#line 183
        _S284 = encoding_1 == 4U;

#line 183
    }

#line 183
    if(_S284)
    {
        return 2U;
    }
    if(encoding_1 == 1U)
    {

#line 187
        _S284 = true;

#line 187
    }
    else
    {

#line 187
        _S284 = encoding_1 == 3U;

#line 187
    }

#line 187
    if(_S284)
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
    uint _S285 = byteOffset_0 >> 2U;
    return (image_words_3[_S285] >> shift_0) | (image_words_3[_S285 + 1U] << (32U - shift_0));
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
    uint _S286 = header_3->encoding_0;
    uint _S287 = cyFieldEncodingStride_0(header_3->encoding_0);

#line 234
    float _S288 = header_3->rangeMin_0;
    float _S289 = header_3->rangeMax_0 - header_3->rangeMin_0;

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
        uint offset_2 = byteOffset_3 + index_9 * _S287;

#line 238
        float value_4;

#line 249
        if(_S286 == 0U)
        {

#line 249
            value_4 = (as_type<float>((cyFieldLoadU32_0(image_words_6, offset_2))));

#line 249
        }
        else
        {

            if(_S286 == 1U)
            {

#line 253
                value_4 = _S288 + float(cyFieldLoadByte_0(image_words_6, offset_2)) / 255.0 * _S289;

#line 253
            }
            else
            {

                if(_S286 == 2U)
                {

#line 257
                    value_4 = _S288 + float(cyFieldLoadU16_0(image_words_6, offset_2)) / 65535.0 * _S289;

#line 257
                }
                else
                {

#line 265
                    if(_S286 == 3U)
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
    uint _S290 = centre_0->payload_0;

#line 421
    int _S291 = centre_0->x_2;

#line 421
    bool _S292;

    if(tileX_1 != (centre_0->x_2))
    {

#line 423
        _S292 = true;

#line 423
    }
    else
    {

#line 423
        _S292 = tileZ_1 != (centre_0->z_1);

#line 423
    }

#line 423
    int tileX_2;

#line 423
    int tileZ_2;

#line 423
    uint payload_1;

#line 423
    if(_S292)
    {
        thread uint found_0 = 0U;

#line 425
        bool _S293 = cyFieldFindEntry_0(image_words_7, header_4, centre_0->layer_1, tileX_1, tileZ_1, &found_0);
        if(_S293)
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
            tileX_2 = _S291;

#line 426
            tileZ_2 = centre_0->z_1;

#line 426
            payload_1 = _S290;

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
        payload_1 = _S290;

)cy_msl",
    R"cy_msl(#line 423
    }

#line 423
    float4 _S294 = cyFieldDecodePoint_0(image_words_7, header_4, payload_1 * 4U + (uint(j_0) * 16U * 16U + uint(cyFieldClampI32_0(gk_0 - tileZ_2 * int(16), int(0), int(15))) * 16U + uint(cyFieldClampI32_0(gi_0 - tileX_2 * int(16), int(0), int(15)))) * (cyFieldEncodingStride_0(header_4->encoding_0) * header_4->components_0));

#line 442
    return _S294;
}


#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S295;

    if(dy_0 == 0U)
    {

#line 344
        _S295 = 1.0 - fy_1;

#line 344
    }
    else
    {

#line 344
        _S295 = fy_1;

#line 344
    }

#line 344
    return _S295;
}


#line 446
bool cyFieldSampleLayer_0(uint device* image_words_8, const CyFieldHeader_0 thread* header_5, uint layer_2, float x_3, float y_2, float z_2, float4 thread* result_3)
{

    float4 _S296 = float4(0.0, 0.0, 0.0, 0.0);

#line 449
    *result_3 = _S296;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_1 = layer_2;
    int _S297 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_3 / header_5->cellMetres_0), int(16));

#line 453
    (&centre_1)->x_2 = _S297;
    int _S298 = cyFieldFloorDiv_0(cyFieldIfloor_0(z_2 / header_5->cellMetres_0), int(16));

#line 454
    (&centre_1)->z_1 = _S298;
    (&centre_1)->payload_0 = 0U;
    thread uint payload_2 = 0U;

#line 456
    bool _S299 = cyFieldFindEntry_0(image_words_8, header_5, layer_2, _S297, _S298, &payload_2);
    if(!_S299)
    {
        return false;
    }
    (&centre_1)->payload_0 = payload_2;

#line 461
    CyFieldLattice_0 _S300 = cyFieldLattice_0(header_5, x_3, y_2, z_2);


    if(!_S300.linear_0)
    {

#line 464
        thread CyFieldTile_0 _S301 = centre_1;

#line 464
        float4 _S302 = cyFieldReadPoint_0(image_words_8, header_5, &_S301, _S300.i0_0, _S300.k0_0, _S300.j0_0);

        *result_3 = _S302;
        return true;
    }

    thread float4 accumulated_0 = _S296;

#line 470
    uint _S303;
    if((header_5->verticalCells_0) > 1U)
    {

#line 471
        _S303 = 2U;

#line 471
    }
    else
    {

#line 471
        _S303 = 1U;

#line 471
    }

#line 471
    uint dy_1 = 0U;


    for(;;)
    {

#line 474
        if(dy_1 < _S303)
        {
        }
        else
        {

#line 474
            break;
        }
        float _S304 = cyFieldVerticalWeight_0(_S303, dy_1, _S300.fy_0);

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
            float _S305;

            if(dz_0 == 0U)
            {

#line 479
                _S305 = 1.0 - _S300.fz_0;

#line 479
            }
            else
            {

#line 479
                _S305 = _S300.fz_0;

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
                    wx_0 = 1.0 - _S300.fx_0;

#line 482
                }
                else
                {

#line 482
                    wx_0 = _S300.fx_0;

#line 482
                }

                int _S306 = _S300.i0_0 + int(dx_0);

#line 484
                int _S307 = _S300.k0_0 + int(dz_0);
                int _S308 = _S300.j0_0 + int(dy_1);

#line 485
                thread CyFieldTile_0 _S309 = centre_1;

#line 485
                float4 _S310 = cyFieldReadPoint_0(image_words_8, header_5, &_S309, _S306, _S307, _S308);
                float _S311 = wx_0 * _S305 * _S304;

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
                    accumulated_0[index_10] = accumulated_0[index_10] + _S310[index_10] * _S311;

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
        uint _S312 = index_11;

#line 502
        uint _S313 = index_11;



        if(rule_1 == 0U)
        {
            out_1[index_11] = delta_0[_S313];

#line 506
        }
        else
        {

            if(rule_1 == 1U)
            {
                out_1[index_11] = base_3[_S312] + delta_0[_S313];

)cy_msl",
    R"cy_msl(#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_11] = base_3[_S312] * delta_0[_S313];

#line 514
                }
                else
                {

#line 514
                    float _S314;



                    if(rule_1 == 3U)
                    {
                        if((base_3[_S312]) > (delta_0[_S313]))
                        {

#line 520
                            _S314 = base_3[_S312];

#line 520
                        }
                        else
                        {

#line 520
                            _S314 = delta_0[_S313];

#line 520
                        }

#line 520
                        out_1[index_11] = _S314;

#line 518
                    }
                    else
                    {

                        if(rule_1 == 4U)
                        {
                            if((base_3[_S312]) < (delta_0[_S313]))
                            {

#line 524
                                _S314 = base_3[_S312];

#line 524
                            }
                            else
                            {

#line 524
                                _S314 = delta_0[_S313];

#line 524
                            }

#line 524
                            out_1[index_11] = _S314;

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
    float4 _S315 = float4(0.0, 0.0, 0.0, 0.0);

#line 537
    (&answer_0)->value_5 = _S315;
    (&answer_0)->resolved_0 = false;
    if(!cyFieldIsImage_0(image_words_9))
    {
        return answer_0;
    }

#line 541
    CyFieldHeader_0 _S316 = cyFieldReadHeader_0(image_words_9);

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
        (&answer_0)->value_5[index_12] = _S316.defaults_0[index_12];

#line 544
        index_12 = index_12 + 1U;

#line 544
    }

#line 549
    thread float4 base_4 = _S315;
    thread float4 delta_1 = _S315;

#line 550
    thread CyFieldHeader_0 _S317 = _S316;

#line 550
    bool _S318 = cyFieldSampleLayer_0(image_words_9, &_S317, 0U, x_4, y_3, z_3, &base_4);

#line 550
    thread CyFieldHeader_0 _S319 = _S316;

#line 550
    bool _S320 = cyFieldSampleLayer_0(image_words_9, &_S319, 1U, x_4, y_3, z_3, &delta_1);


    bool _S321 = !_S318;

#line 553
    bool _S322;

#line 553
    if(_S321)
    {

#line 553
        _S322 = !_S320;

#line 553
    }
    else
    {

#line 553
        _S322 = false;

#line 553
    }

#line 553
    if(_S322)
    {
        return answer_0;
    }
    (&answer_0)->resolved_0 = true;
    if(_S321)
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
            base_4[index_12] = _S316.defaults_0[index_12];

#line 560
            index_12 = index_12 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S320)
    {
        (&answer_0)->value_5 = base_4;
        return answer_0;
    }
    (&answer_0)->value_5 = cyFieldCombine_0(_S316.rule_0, base_4, delta_1, _S316.components_0);
    return answer_0;
}


#line 35 "../../../src/rendering/shaders/cy/cloud_shadow.slang"
float cyCloudShadowAtImage_0(uint device* image_words_10, float x_5, float y_4, float z_4)
{

#line 35
    CyFieldSample_0 _S323 = cyFieldSample_0(image_words_10, x_5, y_4, z_4);

#line 41
    return saturate(_S323.value_5.x);
}


#line 206 "world.slang"
float sunThroughClouds_0(float3 world_2, KernelContext_0 thread* kernelContext_18)
{
    float4 placement_1 = kernelContext_18->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 211
    float _S324 = cyCloudShadowAtImage_0(kernelContext_18->cloudShadow_0->field_0, world_2.x + placement_1.x, world_2.y, world_2.z + placement_1.y);



    return _S324;
}


#line 215
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 215
struct pixelInput_0
{
    float3 world_3 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
};


#line 292
[[fragment]] pixelOutput_0 worldFragment(pixelInput_0 _S325 [[stage_in]], float4 clip_0 [[position]], WorldPush_0 constant* push_1 [[buffer(1)]], WorldCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 292
    thread KernelContext_0 kernelContext_19;

#line 292
    (&kernelContext_19)->push_0 = push_1;

#line 292
    (&kernelContext_19)->cloudShadow_0 = cloudShadow_1;

#line 292
    bool _S326;



    if((push_1->ambient_0.w) < -0.5)
    {

#line 296
        _S326 = (_S325.world_3.y) < ((&kernelContext_19)->cloudShadow_0->placement_0[int(2)].w);

)cy_msl",
    R"cy_msl(#line 296
    }
    else
    {

#line 296
        _S326 = false;

#line 296
    }

#line 296
    if(_S326)
    {

#line 297
        discard_fragment();

#line 296
    }

#line 296
    float3 normal_2;


    if(((&kernelContext_19)->push_0->eye_0.w) > 1.5)
    {

#line 299
        float3 _S327 = cyMarchCloudBrickWithBudget_0(normalize(_S325.world_3 - (&kernelContext_19)->push_0->eye_0.xyz), _S325.color_0, normalize(- (&kernelContext_19)->push_0->light_0.xyz), (&kernelContext_19)->push_0->sun_0.xyz, push_1->ambient_0.xyz, uint((&kernelContext_19)->push_0->light_0.w), (&kernelContext_19)->push_0->eye_0.xz, uint((&kernelContext_19)->push_0->sun_0.w), &kernelContext_19);

#line 308
        if((push_1->ambient_0.w) > 0.5)
        {

#line 308
            normal_2 = _S327;

#line 308
        }
        else
        {

#line 308
            normal_2 = tonemap_0(_S327);

#line 308
        }

#line 308
        pixelOutput_0 _S328 = { float4(normal_2, 1.0) };

#line 308
        return _S328;
    }
    if(((&kernelContext_19)->push_0->eye_0.w) > 0.5)
    {

#line 310
        float3 _S329 = viewMedium_0(_S325.color_0, _S325.world_3, true, &kernelContext_19);

#line 310
        pixelOutput_0 _S330 = { float4(tonemap_0(_S329), 1.0) };

#line 315
        return _S330;
    }

#line 321
    float3 normal_3 = normalize(_S325.normal_1);
    float3 toEye_0 = normalize((&kernelContext_19)->push_0->eye_0.xyz - _S325.world_3);
    if((dot(normal_3, toEye_0)) < 0.0)
    {

#line 323
        normal_2 = - normal_3;

#line 323
    }
    else
    {

#line 323
        normal_2 = normal_3;

#line 323
    }

#line 323
    float3 albedo_1;

#line 333
    if(((&kernelContext_19)->push_0->light_0.w) > 0.5)
    {

#line 333
        float _S331 = wetSand_0(_S325.world_3.xz, &kernelContext_19);

#line 333
        albedo_1 = _S325.color_0 * mix(float3(1.0) , float3(0.34999999403953552, 0.30000001192092896, 0.23999999463558197), float3(_S331) );

#line 333
    }
    else
    {

#line 333
        albedo_1 = _S325.color_0;

#line 333
    }

#line 339
    if(((&kernelContext_19)->push_0->sun_0.w) <= 0.0)
    {

#line 339
        uint _S332 = cyDecalCount_0(&kernelContext_19);

#line 339
        _S326 = _S332 > 0U;

#line 339
    }
    else
    {

#line 339
        _S326 = false;

#line 339
    }

#line 339
    if(_S326)
    {
        thread CyDecalReceiver_0 receiver_2;
        (&receiver_2)->relativePosition_0 = _S325.world_3;
        (&receiver_2)->geometricNormal_0 = normal_2;
        (&receiver_2)->eyeDistance_0 = length(_S325.world_3 - (&kernelContext_19)->push_0->eye_0.xyz);
        (&receiver_2)->channels_0 = 1U;
        thread CyDecalSurface_0 decalled_0;
        (&decalled_0)->albedo_0 = albedo_1;
        (&decalled_0)->roughness_0 = 1.0;
        (&decalled_0)->metallic_0 = 0.0;
        (&decalled_0)->emission_0 = float3(0.0) ;
        (&decalled_0)->normal_0 = normal_2;
        float2 _S333 = clip_0.xy;

#line 352
        thread CyDecalReceiver_0 _S334 = receiver_2;

#line 352
        cyApplyTableDecals_0(&_S334, _S333, &decalled_0, &kernelContext_19);

#line 352
        normal_2 = (&decalled_0)->normal_0;

#line 352
        albedo_1 = (&decalled_0)->albedo_0;

#line 339
    }

#line 359
    float3 _S335 = (&kernelContext_19)->push_0->sun_0.xyz;

#line 359
    float _S336 = sunThroughClouds_0(_S325.world_3, &kernelContext_19);

#line 359
    float3 _S337 = _S335 * float3(_S336) ;

    float3 lit_2 = albedo_1 * (push_1->ambient_0.xyz + _S337 * float3(saturate(dot(normal_2, - (&kernelContext_19)->push_0->light_0.xyz))) );

#line 361
    float3 lit_3;

    if(((&kernelContext_19)->push_0->sun_0.w) > 0.0)
    {

#line 363
        lit_3 = lit_2 + _S337 * float3((pow(saturate(dot(normal_2, normalize(- (&kernelContext_19)->push_0->light_0.xyz + toEye_0))), 120.0) * (&kernelContext_19)->push_0->sun_0.w)) ;

#line 363
    }
    else
    {

#line 363
        lit_3 = lit_2;

#line 363
    }

#line 363
    float3 _S338 = viewMedium_0(lit_3, _S325.world_3, false, &kernelContext_19);

#line 363
    pixelOutput_0 _S339 = { float4(tonemap_0(_S338), 1.0) };

#line 375
    return _S339;
}

)cy_msl");

}  // namespace cy::sample::world
