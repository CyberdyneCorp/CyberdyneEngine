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

/// underside_vertex.metal, 1585 bytes.
inline constexpr char kUndersideVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 3268 "core.meta.slang"
struct undersideVertex_Result_0
{
    float4 clip_0 [[position]];
    float3 world_0 [[user(TEXCOORD)]];
    float3 normal_0 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
};


#line 3268
struct vertexInput_0
{
    float3 position_0 [[attribute(0)]];
    float3 normal_1 [[attribute(1)]];
};


#line 7 "water_params.slang"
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


#line 63 "water_under.slang"
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_2;
    float3 color_1;
};


#line 453 "core"
[[vertex]] undersideVertex_Result_0 undersideVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 89 "water_under.slang"
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_2 = _S1.normal_1;
    (&output_0)->color_1 = float3(0.0) ;

#line 95
    thread undersideVertex_Result_0 _S3;

#line 95
    (&_S3)->clip_0 = output_0.clip_1;

#line 95
    (&_S3)->world_0 = output_0.world_1;

#line 95
    (&_S3)->normal_0 = output_0.normal_2;

#line 95
    (&_S3)->color_0 = output_0.color_1;

#line 95
    return _S3;
}

)cy_msl";

/// underside_fragment.metal, 66530 bytes.
inline const auto kUndersideFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 25 "water_params.slang"
struct WaterParams_0
{
    float4 inverse0_0;
    float4 inverse1_0;
    float4 inverse2_0;
    float4 inverse3_0;
    float4 viewport_0;
    float4 extinction_0;
    float4 inScatter_0;
    float4 surface_0;
    float4 caustic_0;
    float4 opticalDetail_0;
    float4 probeHorizon_0;
    float4 probeZenith_0;
    float4 probeGround_0;
    array<float4, int(16)> trains_0;
    array<float4, int(4)> phases_0;
    array<float4, int(48)> ripples_0;
    float4 dive_0;
    float4 mesh_0;
    float4 sea_0;
};


#line 36 "water_under.slang"
struct UnderWaterInputs_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> fog_0;
    WaterParams_0 device* params_0;
    texture2d<float, access::sample> sunMap_0;
    float4 device* sun_0;
    float4 device* underwater_0;
};


#line 7 "water_params.slang"
struct WorldPush_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 row3_0;
    float4 light_0;
    float4 eye_0;
    float4 sun_1;
    float4 ambient_0;
};


#line 99 "../../../src/rendering/shaders/cy/field.slang"
struct WaterCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
};


#line 99
struct KernelContext_0
{
    UnderWaterInputs_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
    float surfaceLevel_0;
    float3 sunHere_0;
};


#line 7 "water_air.slang"
float4 BodyFog_texel_0(int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

#line 7
    int3 _S1 = int3(coordinate_0, int(0));

#line 7
    return ((kernelContext_0->water_0->fog_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)));
}


#line 65 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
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
    int row0_1 = int(_S7 + y0_0);
    int row1_1 = int(_S7 + min(y0_0 + 1U, height_0 - 1U));
    int _S8 = column_0 + int(x0_0);

#line 91
    float4 _S9 = BodyFog_texel_0(int2(_S8, row0_1), kernelContext_1);

#line 91
    float3 _S10 = _S9.xyz;
    int _S11 = column_0 + int(_S6);

#line 92
    float4 _S12 = BodyFog_texel_0(int2(_S11, row0_1), kernelContext_1);

#line 91
    float3 bottom_0 = cyFogLerp_0(_S10, _S12.xyz, tx_0);

#line 91
    float4 _S13 = BodyFog_texel_0(int2(_S8, row1_1), kernelContext_1);

    float3 _S14 = _S13.xyz;

#line 93
    float4 _S15 = BodyFog_texel_0(int2(_S11, row1_1), kernelContext_1);

    return cyFogLerp_0(bottom_0, cyFogLerp_0(_S14, _S15.xyz, tx_0), ty_0);
}


#line 48
struct CyFogAtPoint_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 7 "water_air.slang"
float4 BodyFog_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

#line 7
    int3 _S16 = int3(coordinate_1, int(0));

#line 7
    return ((kernelContext_2->water_0->fog_0).read(vec<uint,2>(((_S16)).xy), uint(((_S16)).z)));
}


#line 70 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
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
    float4 _S20 = BodyFog_texel_1(int2(int(0), int(0)), kernelContext_3);

#line 104
    float4 _S21 = BodyFog_texel_1(int2(int(1), int(0)), kernelContext_3);

#line 104
    float4 _S22 = BodyFog_texel_1(int2(int(2), int(0)), kernelContext_3);

#line 104
    float4 _S23 = BodyFog_texel_1(int2(int(3), int(0)), kernelContext_3);

#line 104
    float4 _S24 = BodyFog_texel_1(int2(int(4), int(0)), kernelContext_3);

#line 104
    float4 _S25 = BodyFog_texel_1(int2(int(5), int(0)), kernelContext_3);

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

)cy_msl",
    R"cy_msl(#line 141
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


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S37 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_0 = _S37;
    v_0.x = v_0.x + _S37.y * _S37.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    uint3 _S38 = v_0 ^ (v_0 >> (uint3(16U) ));

#line 21
    v_0 = _S38;
    v_0.x = v_0.x + _S38.y * _S38.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    return v_0;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S39 = floor(position_0);
    float3 _S40 = position_0 - _S39;
    float3 _S41 = _S40 * _S40 * (float3(3.0)  - float3(2.0)  * _S40);
    uint3 _S42 = uint3(int3(_S39) + int3(int(1024)) );

#line 41
    uint corner_0 = 0U;

#line 41
    float result_1 = 0.0;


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
        uint3 _S43 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S44 = mix(float3(1.0)  - _S41, _S41, float3(_S43));
        float result_2 = result_1 + float((hashPcg3d_0(_S42 + _S43).x) >> 8U) * 5.9604644775390625e-08 * _S44.x * _S44.y * _S44.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_1 = result_2;

#line 44
    }

#line 51
    return result_1;
}


#line 103 "water_under.slang"
float depthOf_0(float3 place_0, KernelContext_0 thread* kernelContext_4)
{
    float4 _S45 = kernelContext_4->water_0->underwater_0[int(0)];
    return _S45.z + dot(_S45.xy, place_0.xz) - place_0.y;
}



float depthAtGlass_0(float3 place_1, KernelContext_0 thread* kernelContext_5)
{
    uint _S46 = uint(kernelContext_5->water_0->underwater_0[int(2)].y);

#line 113
    uint i_0 = 0U;
    for(;;)
    {

#line 114
        if(i_0 < _S46)
        {
        }
        else
        {

#line 114
            break;
        }
        uint _S47 = 3U * i_0;

#line 116
        float3 _S48 = kernelContext_5->water_0->underwater_0[3U + _S47].xyz;
        float3 _S49 = kernelContext_5->water_0->underwater_0[4U + _S47].xyz - _S48;
        float3 _S50 = kernelContext_5->water_0->underwater_0[5U + _S47].xyz - _S48;
        float _S51 = _S49.x;

#line 119
        float _S52 = _S50.z;

#line 119
        float _S53 = _S49.z;

#line 119
        float _S54 = _S50.x;

#line 119
        float _S55 = _S51 * _S52 - _S53 * _S54;
        if((abs(_S55)) < 9.99999971718068537e-10)
        {

#line 121
            i_0 = i_0 + 1U;

#line 114
            continue;
        }

#line 122
        float2 _S56 = place_1.xz - _S48.xz;
        float _S57 = _S56.x;

#line 123
        float _S58 = _S56.y;

#line 123
        float _S59 = (_S57 * _S52 - _S58 * _S54) / _S55;
        float _S60 = (_S51 * _S58 - _S53 * _S57) / _S55;

#line 124
        bool _S61;
        if((min(_S59, _S60)) >= -0.00009999999747379)
        {

#line 125
            _S61 = (_S59 + _S60) <= 1.00010001659393311;

#line 125
        }
        else
        {

#line 125
            _S61 = false;

#line 125
        }

#line 125
        if(_S61)
        {

#line 126
            return _S48.y + _S59 * _S49.y + _S60 * _S50.y - place_1.y;
        }

#line 114
        i_0 = i_0 + 1U;

#line 114
    }

#line 114
    float _S62 = depthOf_0(place_1, kernelContext_5);

#line 128
    return _S62;
}


#line 13 "water_sun.slang"
float sunInMap_0(uint index_0, uint count_0, float3 place_2, KernelContext_0 thread* kernelContext_6)
{
    float2 _S63 = kernelContext_6->water_0->sun_0[int(6)].xy;
    float side_0 = kernelContext_6->water_0->sun_0[int(4)].y;
    float bias_0 = kernelContext_6->water_0->sun_0[int(4)].x;
    float2 uv_0 = place_2.xy;

#line 18
    float2 uv_1;

#line 18
    float2 corner_1;

#line 18
    float side_1;

#line 18
    float bias_1;
    if(index_0 < count_0)
    {
        uint _S64 = 2U * index_0;

#line 21
        float4 _S65 = kernelContext_6->water_0->sun_0[7U + _S64];

        float _S66 = _S65.x;

#line 23
        float bias_2 = bias_0 * (side_0 / (kernelContext_6->water_0->sun_0[int(5)].w * _S66));
        float _S67 = kernelContext_6->water_0->sun_0[int(5)].w;
        float2 _S68 = kernelContext_6->water_0->sun_0[8U + _S64].xy;

#line 25
        uv_1 = uv_0 * float2(_S66)  + _S65.yz;

#line 25
        side_1 = _S67;

#line 25
        corner_1 = _S68;

#line 25
        bias_1 = bias_2;

#line 19
    }
    else
    {

#line 19
        uv_1 = uv_0;

#line 19
        side_1 = side_0;

#line 19
        corner_1 = _S63;

#line 19
        bias_1 = bias_0;

#line 19
    }

#line 19
    bool _S69;

#line 28
    if(any(uv_1 < (float2(0.0) )))
    {

#line 28
        _S69 = true;

#line 28
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 28
        _S69 = any(uv_1 > (float2(1.0) ));

#line 28
    }

#line 28
    if(_S69)
    {

#line 29
        return 1.0;
    }

#line 30
    float2 _S70 = uv_1 * float2(side_1)  - float2(0.5) ;
    float2 _S71 = floor(_S70);

#line 31
    int2 _S72 = int2(_S71);
    float2 _S73 = _S70 - _S71;

#line 32
    uint tap_0 = 0U;

#line 32
    float lit_0 = 0.0;

    for(;;)
    {

#line 34
        if(tap_0 < 4U)
        {
        }
        else
        {

#line 34
            break;
        }
        int2 _S74 = int2(int(tap_0 & 1U), int(tap_0 >> 1U));

        float2 _S75 = mix(float2(1.0)  - _S73, _S73, float2(_S74));
        int3 _S76 = int3(int2(corner_1) + clamp(_S72 + _S74, int2(int(0)) , int2((int(side_1) - int(1))) ), int(0));

#line 39
        float _S77;
        if((place_2.z + bias_1) >= ((kernelContext_6->water_0->sunMap_0).read(vec<uint,2>(((_S76)).xy), uint(((_S76)).z)).x))
        {

#line 40
            _S77 = _S75.x * _S75.y;

#line 40
        }
        else
        {

#line 40
            _S77 = 0.0;

#line 40
        }

#line 40
        float lit_1 = lit_0 + _S77;

#line 34
        tap_0 = tap_0 + 1U;

#line 34
        lit_0 = lit_1;

#line 34
    }

#line 42
    return lit_0;
}


float sunReaches_0(float3 world_0, KernelContext_0 thread* kernelContext_7)
{

#line 46
    bool _S78;

    if((kernelContext_7->water_0->sun_0[int(4)].z) < 0.5)
    {

#line 49
        return 1.0;
    }

#line 50
    float4 _S79 = float4(world_0, 1.0);
    float _S80 = dot(kernelContext_7->water_0->sun_0[int(3)], _S79);
    if(_S80 <= 0.0)
    {

#line 53
        return 1.0;
    }
    float3 _S81 = float3(dot(kernelContext_7->water_0->sun_0[int(0)], _S79), dot(kernelContext_7->water_0->sun_0[int(1)], _S79), dot(kernelContext_7->water_0->sun_0[int(2)], _S79)) / float3(_S80) ;
    uint _S82 = min(uint(kernelContext_7->water_0->sun_0[int(5)].x), 4U);
    float _S83 = length(world_0);

#line 57
    uint index_1 = 0U;

    for(;;)
    {

#line 59
        bool _S84 = index_1 < _S82;

#line 59
        _S78 = _S84;

#line 59
        bool _S85;

#line 59
        if(_S84)
        {

#line 59
            _S85 = _S83 >= (kernelContext_7->water_0->sun_0[7U + 2U * index_1].w);

#line 59
        }
        else
        {

#line 59
            _S85 = false;

#line 59
        }

#line 59
        if(_S85)
        {
        }
        else
        {

#line 59
            break;
        }

#line 59
        index_1 = index_1 + 1U;

#line 59
    }

#line 59
    float own_0;


    if(_S78)
    {
        float _S86 = kernelContext_7->water_0->sun_0[7U + 2U * index_1].w;
        float _S87 = max(_S86 * kernelContext_7->water_0->sun_0[int(5)].y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((_S83 - (_S86 - _S87)) / _S87);
        if((index_1 + 1U) == _S82)
        {

#line 67
            own_0 = kernelContext_7->water_0->sun_0[int(5)].z;

#line 67
        }
        else
        {

#line 67
            own_0 = 1.0;

#line 67
        }

#line 67
        own_0 = own_1 * own_0;

#line 62
    }
    else
    {

#line 62
        own_0 = 1.0;

#line 62
    }

#line 62
    float lit_2;

#line 70
    if(own_0 > 0.0)
    {

#line 70
        float _S88 = sunInMap_0(index_1, _S82, _S81, kernelContext_7);

#line 70
        lit_2 = own_0 * _S88;

#line 70
    }
    else
    {

#line 70
        lit_2 = 0.0;

#line 70
    }

    if(own_0 < 1.0)
    {

#line 73
        float _S89 = 1.0 - own_0;

#line 73
        float _S90 = sunInMap_0(index_1 + 1U, _S82, _S81, kernelContext_7);

#line 73
        lit_2 = lit_2 + _S89 * _S90;

#line 72
    }

    return lit_2;
}


#line 148 "../../../src/rendering/shaders/cy/field.slang"
bool cyFieldIsImage_0(uint device* image_words_0)
{

#line 148
    bool _S91;

    if(image_words_0[int(0)] == 1129924164U)
    {

#line 150
        _S91 = image_words_0[int(1)] == 1U;

#line 150
    }
    else
    {

#line 150
        _S91 = false;

#line 150
    }

#line 150
    return _S91;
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

)cy_msl",
    R"cy_msl(#line 166
    uint index_2 = 0U;
    for(;;)
    {

#line 167
        if(index_2 < 4U)
        {
        }
        else
        {

#line 167
            break;
        }
        (&header_0)->defaults_0[index_2] = (as_type<float>((image_words_1[9U + index_2])));

#line 167
        index_2 = index_2 + 1U;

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
    int _S92 = value_2 % divisor_0;

#line 315
    bool _S93;

#line 315
    if(_S92 != int(0))
    {

#line 315
        _S93 = (value_2 < int(0)) != (divisor_0 < int(0));

#line 315
    }
    else
    {

#line 315
        _S93 = false;

#line 315
    }

#line 315
    int _S94;

#line 315
    if(_S93)
    {

#line 315
        _S94 = quotient_0 - int(1);

#line 315
    }
    else
    {

#line 315
        _S94 = quotient_0;

#line 315
    }

#line 315
    return _S94;
}


#line 280
bool cyFieldFindEntry_0(uint device* image_words_2, const CyFieldHeader_0 thread* header_1, uint layer_0, int tileX_0, int tileZ_0, uint thread* payloadWords_0)
{

    *payloadWords_0 = 0U;

#line 283
    uint low_0 = 0U;

#line 283
    uint high_0 = header_1->entries_0;


    for(;;)
    {

#line 286
        if(low_0 < high_0)
        {
        }
        else
        {

#line 286
            break;
        }
        uint middle_0 = low_0 + (high_0 - low_0) / 2U;
        uint base_0 = 16U + middle_0 * 4U;
        uint entryLayer_0 = image_words_2[base_0];
        int entryX_0 = (as_type<int>((image_words_2[base_0 + 1U])));
        int entryZ_0 = (as_type<int>((image_words_2[base_0 + 2U])));

#line 292
        bool _S95;
        if(entryLayer_0 < layer_0)
        {

#line 293
            _S95 = true;

#line 293
        }
        else
        {

#line 293
            if(entryLayer_0 == layer_0)
            {

#line 293
                _S95 = entryZ_0 < tileZ_0;

#line 293
            }
            else
            {

#line 293
                _S95 = false;

#line 293
            }

#line 293
        }

#line 293
        bool before_0;

#line 293
        bool _S96;

#line 293
        if(_S95)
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
                _S96 = entryX_0 < tileX_0;

#line 294
            }
            else
            {

#line 294
                _S96 = false;

#line 294
            }

#line 294
            before_0 = _S96;

#line 293
        }

        if(before_0)
        {

#line 295
            low_0 = middle_0 + 1U;


            continue;
        }
        if(entryLayer_0 == layer_0)
        {

#line 300
            _S96 = entryZ_0 == tileZ_0;

#line 300
        }
        else
        {

#line 300
            _S96 = false;

#line 300
        }

#line 300
        bool _S97;

#line 300
        if(_S96)
        {

#line 300
            _S97 = entryX_0 == tileX_0;

#line 300
        }
        else
        {

#line 300
            _S97 = false;

#line 300
        }

#line 300
        if(_S97)
        {
            *payloadWords_0 = image_words_2[base_0 + 3U];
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

CyFieldLattice_0 cyFieldLattice_0(const CyFieldHeader_0 thread* header_2, float x_0, float y_0, float z_0)
{
    thread CyFieldLattice_0 lattice_0;
    (&lattice_0)->i0_0 = int(0);
    (&lattice_0)->k0_0 = int(0);
    (&lattice_0)->j0_0 = int(0);
    (&lattice_0)->fx_0 = 0.0;
    (&lattice_0)->fz_0 = 0.0;
    (&lattice_0)->fy_0 = 0.0;
    bool _S98 = (header_2->interpolation_0) == 1U;

)cy_msl",
    R"cy_msl(#line 368
    (&lattice_0)->linear_0 = _S98;
    if(_S98)
    {

#line 376
        float u_0 = x_0 / header_2->cellMetres_0 - 0.5;
        float w_0 = z_0 / header_2->cellMetres_0 - 0.5;
        int _S99 = cyFieldIfloor_0(u_0);

#line 378
        (&lattice_0)->i0_0 = _S99;
        int _S100 = cyFieldIfloor_0(w_0);

#line 379
        (&lattice_0)->k0_0 = _S100;
        (&lattice_0)->fx_0 = u_0 - float(_S99);
        (&lattice_0)->fz_0 = w_0 - float(_S100);

#line 369
    }
    else
    {

#line 385
        (&lattice_0)->i0_0 = cyFieldIfloor_0(x_0 / header_2->cellMetres_0);
        (&lattice_0)->k0_0 = cyFieldIfloor_0(z_0 / header_2->cellMetres_0);

#line 369
    }

#line 389
    float vertical_0 = (y_0 - header_2->verticalOrigin_0) / header_2->verticalMetres_0;

#line 389
    bool _S101;
    if((&lattice_0)->linear_0)
    {

#line 390
        _S101 = (header_2->verticalCells_0) > 1U;

#line 390
    }
    else
    {

#line 390
        _S101 = false;

#line 390
    }

#line 390
    if(_S101)
    {
        float v_1 = vertical_0 - 0.5;
        int _S102 = cyFieldIfloor_0(v_1);

#line 393
        (&lattice_0)->j0_0 = _S102;
        (&lattice_0)->fy_0 = v_1 - float(_S102);

#line 390
    }
    else
    {

#line 398
        (&lattice_0)->j0_0 = cyFieldIfloor_0(vertical_0);

#line 390
    }

#line 400
    return lattice_0;
}


#line 323
int cyFieldClampI32_0(int value_3, int low_1, int high_1)
{
    if(value_3 < low_1)
    {
        return low_1;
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
    bool _S103;

    if(encoding_1 == 2U)
    {

#line 183
        _S103 = true;

#line 183
    }
    else
    {

#line 183
        _S103 = encoding_1 == 4U;

#line 183
    }

#line 183
    if(_S103)
    {
        return 2U;
    }
    if(encoding_1 == 1U)
    {

#line 187
        _S103 = true;

#line 187
    }
    else
    {

#line 187
        _S103 = encoding_1 == 3U;

#line 187
    }

#line 187
    if(_S103)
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
    uint _S104 = byteOffset_0 >> 2U;
    return (image_words_3[_S104] >> shift_0) | (image_words_3[_S104 + 1U] << (32U - shift_0));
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
    uint _S105 = header_3->encoding_0;
    uint _S106 = cyFieldEncodingStride_0(header_3->encoding_0);

#line 234
    float _S107 = header_3->rangeMin_0;
    float _S108 = header_3->rangeMax_0 - header_3->rangeMin_0;

#line 235
    uint index_3 = 0U;
    for(;;)
    {

#line 236
        if(index_3 < (header_3->components_0))
        {
        }
        else
        {

#line 236
            break;
        }
        uint offset_1 = byteOffset_3 + index_3 * _S106;

#line 238
        float value_4;

#line 249
        if(_S105 == 0U)
        {

#line 249
            value_4 = (as_type<float>((cyFieldLoadU32_0(image_words_6, offset_1))));

#line 249
        }
        else
        {

            if(_S105 == 1U)
            {

#line 253
                value_4 = _S107 + float(cyFieldLoadByte_0(image_words_6, offset_1)) / 255.0 * _S108;

#line 253
            }
            else
            {

                if(_S105 == 2U)
                {

#line 257
                    value_4 = _S107 + float(cyFieldLoadU16_0(image_words_6, offset_1)) / 65535.0 * _S108;

#line 257
                }
                else
                {

#line 265
                    if(_S105 == 3U)
                    {

#line 265
                        value_4 = float(cyFieldLoadByte_0(image_words_6, offset_1));

#line 265
                    }
                    else
                    {

#line 265
                        value_4 = float(cyFieldLoadU16_0(image_words_6, offset_1));

#line 265
                    }

#line 257
                }

#line 253
            }

#line 249
        }

#line 273
        out_0[index_3] = value_4;

#line 236
        index_3 = index_3 + 1U;

#line 236
    }

#line 275
    return out_0;
}


#line 404
struct CyFieldTile_0
{
    uint layer_1;
    int x_1;
    int z_1;
    uint payload_0;
};


)cy_msl",
    R"cy_msl(

float4 cyFieldReadPoint_0(uint device* image_words_7, const CyFieldHeader_0 thread* header_4, const CyFieldTile_0 thread* centre_0, int gi_0, int gk_0, int gj_0)
{


    int j_0 = cyFieldClampI32_0(gj_0, int(0), int(header_4->verticalCells_0) - int(1));
    int tileX_1 = cyFieldFloorDiv_0(gi_0, int(16));
    int tileZ_1 = cyFieldFloorDiv_0(gk_0, int(16));

#line 421
    uint _S109 = centre_0->payload_0;

#line 421
    int _S110 = centre_0->x_1;

#line 421
    bool _S111;

    if(tileX_1 != (centre_0->x_1))
    {

#line 423
        _S111 = true;

#line 423
    }
    else
    {

#line 423
        _S111 = tileZ_1 != (centre_0->z_1);

#line 423
    }

#line 423
    int tileX_2;

#line 423
    int tileZ_2;

#line 423
    uint payload_1;

#line 423
    if(_S111)
    {
        thread uint found_0 = 0U;

#line 425
        bool _S112 = cyFieldFindEntry_0(image_words_7, header_4, centre_0->layer_1, tileX_1, tileZ_1, &found_0);
        if(_S112)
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
            tileX_2 = _S110;

#line 426
            tileZ_2 = centre_0->z_1;

#line 426
            payload_1 = _S109;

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
        payload_1 = _S109;

#line 423
    }

#line 423
    float4 _S113 = cyFieldDecodePoint_0(image_words_7, header_4, payload_1 * 4U + (uint(j_0) * 16U * 16U + uint(cyFieldClampI32_0(gk_0 - tileZ_2 * int(16), int(0), int(15))) * 16U + uint(cyFieldClampI32_0(gi_0 - tileX_2 * int(16), int(0), int(15)))) * (cyFieldEncodingStride_0(header_4->encoding_0) * header_4->components_0));

#line 442
    return _S113;
}


#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S114;

    if(dy_0 == 0U)
    {

#line 344
        _S114 = 1.0 - fy_1;

#line 344
    }
    else
    {

#line 344
        _S114 = fy_1;

#line 344
    }

#line 344
    return _S114;
}


#line 446
bool cyFieldSampleLayer_0(uint device* image_words_8, const CyFieldHeader_0 thread* header_5, uint layer_2, float x_2, float y_1, float z_2, float4 thread* result_3)
{

    float4 _S115 = float4(0.0, 0.0, 0.0, 0.0);

#line 449
    *result_3 = _S115;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_1 = layer_2;
    int _S116 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_2 / header_5->cellMetres_0), int(16));

#line 453
    (&centre_1)->x_1 = _S116;
    int _S117 = cyFieldFloorDiv_0(cyFieldIfloor_0(z_2 / header_5->cellMetres_0), int(16));

#line 454
    (&centre_1)->z_1 = _S117;
    (&centre_1)->payload_0 = 0U;
    thread uint payload_2 = 0U;

#line 456
    bool _S118 = cyFieldFindEntry_0(image_words_8, header_5, layer_2, _S116, _S117, &payload_2);
    if(!_S118)
    {
        return false;
    }
    (&centre_1)->payload_0 = payload_2;

#line 461
    CyFieldLattice_0 _S119 = cyFieldLattice_0(header_5, x_2, y_1, z_2);


    if(!_S119.linear_0)
    {

#line 464
        thread CyFieldTile_0 _S120 = centre_1;

#line 464
        float4 _S121 = cyFieldReadPoint_0(image_words_8, header_5, &_S120, _S119.i0_0, _S119.k0_0, _S119.j0_0);

        *result_3 = _S121;
        return true;
    }

    thread float4 accumulated_0 = _S115;

#line 470
    uint _S122;
    if((header_5->verticalCells_0) > 1U)
    {

#line 471
        _S122 = 2U;

#line 471
    }
    else
    {

#line 471
        _S122 = 1U;

#line 471
    }

#line 471
    uint dy_1 = 0U;


    for(;;)
    {

#line 474
        if(dy_1 < _S122)
        {
        }
        else
        {

#line 474
            break;
        }
        float _S123 = cyFieldVerticalWeight_0(_S122, dy_1, _S119.fy_0);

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
            float _S124;

            if(dz_0 == 0U)
            {

#line 479
                _S124 = 1.0 - _S119.fz_0;

#line 479
            }
            else
            {

#line 479
                _S124 = _S119.fz_0;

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
                    wx_0 = 1.0 - _S119.fx_0;

#line 482
                }
                else
                {

#line 482
                    wx_0 = _S119.fx_0;

#line 482
                }

                int _S125 = _S119.i0_0 + int(dx_0);

#line 484
                int _S126 = _S119.k0_0 + int(dz_0);
                int _S127 = _S119.j0_0 + int(dy_1);

)cy_msl",
    R"cy_msl(#line 485
                thread CyFieldTile_0 _S128 = centre_1;

#line 485
                float4 _S129 = cyFieldReadPoint_0(image_words_8, header_5, &_S128, _S125, _S126, _S127);
                float _S130 = wx_0 * _S124 * _S123;

#line 486
                uint index_4 = 0U;
                for(;;)
                {

#line 487
                    if(index_4 < (header_5->components_0))
                    {
                    }
                    else
                    {

#line 487
                        break;
                    }
                    accumulated_0[index_4] = accumulated_0[index_4] + _S129[index_4] * _S130;

#line 487
                    index_4 = index_4 + 1U;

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


float4 cyFieldCombine_0(uint rule_1, float4 base_1, float4 delta_0, uint components_1)
{
    thread float4 out_1 = base_1;

#line 501
    uint index_5 = 0U;
    for(;;)
    {

#line 502
        if(index_5 < components_1)
        {
        }
        else
        {

#line 502
            break;
        }

#line 502
        uint _S131 = index_5;

#line 502
        uint _S132 = index_5;



        if(rule_1 == 0U)
        {
            out_1[index_5] = delta_0[_S132];

#line 506
        }
        else
        {

            if(rule_1 == 1U)
            {
                out_1[index_5] = base_1[_S131] + delta_0[_S132];

#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_5] = base_1[_S131] * delta_0[_S132];

#line 514
                }
                else
                {

#line 514
                    float _S133;



                    if(rule_1 == 3U)
                    {
                        if((base_1[_S131]) > (delta_0[_S132]))
                        {

#line 520
                            _S133 = base_1[_S131];

#line 520
                        }
                        else
                        {

#line 520
                            _S133 = delta_0[_S132];

#line 520
                        }

#line 520
                        out_1[index_5] = _S133;

#line 518
                    }
                    else
                    {

                        if(rule_1 == 4U)
                        {
                            if((base_1[_S131]) < (delta_0[_S132]))
                            {

#line 524
                                _S133 = base_1[_S131];

#line 524
                            }
                            else
                            {

#line 524
                                _S133 = delta_0[_S132];

#line 524
                            }

#line 524
                            out_1[index_5] = _S133;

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
        index_5 = index_5 + 1U;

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
CyFieldSample_0 cyFieldSample_0(uint device* image_words_9, float x_3, float y_2, float z_3)
{
    thread CyFieldSample_0 answer_0;
    float4 _S134 = float4(0.0, 0.0, 0.0, 0.0);

#line 537
    (&answer_0)->value_5 = _S134;
    (&answer_0)->resolved_0 = false;
    if(!cyFieldIsImage_0(image_words_9))
    {
        return answer_0;
    }

#line 541
    CyFieldHeader_0 _S135 = cyFieldReadHeader_0(image_words_9);

#line 541
    uint index_6 = 0U;


    for(;;)
    {

#line 544
        if(index_6 < 4U)
        {
        }
        else
        {

#line 544
            break;
        }
        (&answer_0)->value_5[index_6] = _S135.defaults_0[index_6];

#line 544
        index_6 = index_6 + 1U;

#line 544
    }

#line 549
    thread float4 base_2 = _S134;
    thread float4 delta_1 = _S134;

#line 550
    thread CyFieldHeader_0 _S136 = _S135;

#line 550
    bool _S137 = cyFieldSampleLayer_0(image_words_9, &_S136, 0U, x_3, y_2, z_3, &base_2);

#line 550
    thread CyFieldHeader_0 _S138 = _S135;

#line 550
    bool _S139 = cyFieldSampleLayer_0(image_words_9, &_S138, 1U, x_3, y_2, z_3, &delta_1);


    bool _S140 = !_S137;

#line 553
    bool _S141;

#line 553
    if(_S140)
    {

#line 553
        _S141 = !_S139;

#line 553
    }
    else
    {

#line 553
        _S141 = false;

#line 553
    }

#line 553
    if(_S141)
    {
        return answer_0;
    }
    (&answer_0)->resolved_0 = true;
    if(_S140)
    {

#line 558
        index_6 = 0U;

        for(;;)
        {

#line 560
            if(index_6 < 4U)
            {
            }
            else
            {

)cy_msl",
    R"cy_msl(#line 560
                break;
            }
            base_2[index_6] = _S135.defaults_0[index_6];

#line 560
            index_6 = index_6 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S139)
    {
        (&answer_0)->value_5 = base_2;
        return answer_0;
    }
    (&answer_0)->value_5 = cyFieldCombine_0(_S135.rule_0, base_2, delta_1, _S135.components_0);
    return answer_0;
}


#line 35 "../../../src/rendering/shaders/cy/cloud_shadow.slang"
float cyCloudShadowAtImage_0(uint device* image_words_10, float x_4, float y_3, float z_4)
{

#line 35
    CyFieldSample_0 _S142 = cyFieldSample_0(image_words_10, x_4, y_3, z_4);

#line 41
    return saturate(_S142.value_5.x);
}


#line 38 "water_shading.slang"
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_8)
{
    float4 placement_1 = kernelContext_8->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 43
    float _S143 = cyCloudShadowAtImage_0(kernelContext_8->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S143;
}


#line 153 "water_under.slang"
float3 sunAbout_0(KernelContext_0 thread* kernelContext_9)
{
    array<float3, int(4)> _S144 = { float3(1.5, 0.0, 0.60000002384185791), float3(-0.60000002384185791, 0.0, 1.5), float3(-1.5, 0.0, -0.60000002384185791), float3(0.60000002384185791, 0.0, -1.5) };

#line 155
    uint i_1 = 0U;

#line 155
    float lit_3 = 0.0;


    for(;;)
    {

#line 158
        if(i_1 < 4U)
        {
        }
        else
        {

#line 158
            break;
        }

#line 158
        float _S145 = sunReaches_0(_S144[i_1], kernelContext_9);
        float lit_4 = lit_3 + 0.25 * _S145;

#line 158
        i_1 = i_1 + 1U;

#line 158
        lit_3 = lit_4;

#line 158
    }

    float3 _S146 = kernelContext_9->push_0->sun_1.xyz;

#line 160
    float _S147 = sunThroughClouds_0(float3(0.0) , kernelContext_9);

#line 160
    return _S146 * float3(_S147)  * float3(lit_3) ;
}


#line 146
float3 climbing_0(float3 light_1, float below_0, KernelContext_0 thread* kernelContext_10)
{
    float _S148 = saturate(below_0 / max(kernelContext_10->water_0->underwater_0[int(2)].x, 1.0));
    return light_1 * float3(mix(0.34999999403953552, 1.0, _S148 * _S148 * (3.0 - 2.0 * _S148))) ;
}


#line 16 "water_shading.slang"
float3 tonemap_0(float3 radiance_0, KernelContext_0 thread* kernelContext_11)
{
    if((kernelContext_11->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_0 * float3(kernelContext_11->push_0->ambient_0.w) , float3(65504.0) );
    }

    return pow(saturate(radiance_0 / (float3(1.0)  + radiance_0)), float3(0.45454543828964233) );
}



float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_12)
{
    if((kernelContext_12->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_12->push_0->ambient_0.w) ;
    }
    float3 _S149 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S149 / (float3(1.0)  - _S149);
}


#line 313
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S150 = roughness_0 * roughness_0;

    float _S151 = _S150 / max(_S150, 1.0 - (1.0 - _S150) * normalDotHalf_0 * normalDotHalf_0);
    return _S151 * _S151;
}


#line 318
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 318
struct pixelInput_0
{
    float3 world_2 [[user(TEXCOORD)]];
    float3 normal_0 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
};


#line 157
struct SurfaceDetail_0
{
    float3 normal_1;
    float folding_0;
    float unresolvedSlope_0;
};


#line 157
SurfaceDetail_0 detailSurface_0(WaterParams_0 device* _S152, int _S153, float3 _S154, float2 _S155, KernelContext_0 thread* kernelContext_13)
{

#line 157
    WaterParams_0 device* _S156 = _S152+_S153;

#line 183
    float2 _S157 = dfdx(_S155);
    float2 _S158 = dfdy(_S155);
    float _S159 = length(_S155 - kernelContext_13->push_0->eye_0.xz);

#line 185
    float4 _S160 = _S156->mesh_0;
    float _S161 = max(_S156->mesh_0.x, _S156->mesh_0.y * _S159);
    float _S162 = _S156->mesh_0.z;

#line 187
    float _S163;

#line 187
    if(_S162 > 0.0)
    {

#line 187
        _S163 = 1.0 - smoothstep(0.5 * _S162, _S162, _S159);

#line 187
    }
    else
    {

#line 187
        _S163 = 1.0;

#line 187
    }

    float2 _S164 = float2(0.0) ;

#line 194
    thread SurfaceDetail_0 result_4;
    (&result_4)->folding_0 = 0.0;
    (&result_4)->unresolvedSlope_0 = 0.0;

#line 196
    float4 _S165 = _S156->sea_0;


    uint _S166 = max(uint(_S156->sea_0.z), 1U);
    float _S167 = sqrt(float(_S166));

#line 200
    uint n_0 = 0U;

#line 200
    float2 carried_0 = _S155;

#line 200
    float2 slope_0 = _S164;
    for(;;)
    {

#line 201
        if(n_0 < 48U)
        {
        }
        else
        {

#line 201
            break;
        }

        thread float4 train_0 = _S156->ripples_0[47U - n_0];
        train_0.w = train_0.w * _S167;
        float _S168 = length(train_0.xy);
        float _S169 = max(_S168, 0.00009999999747379);

#line 207
        float _S170 = 6.28318548202514648 / _S169;
        float _S171 = _S163 * smoothstep(3.0, 5.0, _S170 / _S161);

        float _S172 = 1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(train_0.xy, _S157)), abs(dot(train_0.xy, _S158))));



        float _S173 = _S160.w;

#line 214
        float _S174 = train_0.w * mix(_S173, 1.0, _S171);
        (&result_4)->unresolvedSlope_0 = (&result_4)->unresolvedSlope_0 + (1.0 - _S172) * 0.5 * _S174 * _S174 * _S168 * _S168;

#line 215
        bool _S175;


        if(_S171 >= 1.0)
        {

#line 218
            _S175 = true;

#line 218
        }
        else
        {

#line 218
            _S175 = _S172 <= 0.0;

#line 218
        }

#line 218
        if(_S175)
        {

#line 219
            n_0 = n_0 + _S166;

#line 201
            continue;
        }

#line 220
        float _S176 = train_0.w * (1.0 - _S171) * _S173;
        float _S177 = dot(train_0.xy, carried_0) + train_0.z;
        float _S178 = _S176 * _S172;
        float _S179 = sin(_S177);
        float2 slope_1 = slope_0 - train_0.xy * float2((_S178 * _S179)) ;
        float _S180 = _S165.y;

)cy_msl",
    R"cy_msl(#line 225
        float2 carried_1 = carried_0 - train_0.xy * float2((3.0 * _S180 * _S176 * _S179 / _S169)) ;

        if(_S170 > 0.30000001192092896)
        {
            (&result_4)->folding_0 = (&result_4)->folding_0 + _S180 * _S178 * _S168 * cos(_S177) * smoothstep(0.30000001192092896, 1.0, _S170);

#line 227
        }

#line 227
        carried_0 = carried_1;

#line 227
        slope_0 = slope_1;

#line 201
        n_0 = n_0 + _S166;

#line 201
    }

#line 234
    if((_S154.y) < 0.0)
    {

#line 234
        _S163 = -1.0;

#line 234
    }
    else
    {

#line 234
        _S163 = 1.0;

#line 234
    }
    float3 _S181 = _S154 * float3(_S163) ;

    float2 _S182 = - _S181.xz / float2(max(_S181.y, 0.05000000074505806))  + slope_0;
    (&result_4)->normal_1 = normalize(float3(- _S182.x, 1.0, - _S182.y)) * float3(_S163) ;
    return result_4;
}


#line 239
SurfaceDetail_0 windRipples_0(WaterParams_0 device* _S183, int _S184, float3 _S185, float2 _S186, KernelContext_0 thread* kernelContext_14)
{

#line 239
    WaterParams_0 device* _S187 = _S183+_S184;

#line 9 "water_ripples.slang"
    float2 _S188 = _S186 + _S187->opticalDetail_0.yz;
    float _S189 = _S187->surface_0.y;
    float3 _S190 = float3(_S188 * float2(0.31000000238418579) , _S189 * 0.05000000074505806);
    float3 _S191 = float3(_S188 * float2(0.08299999684095383) , _S189 * 0.01999999955296516);

#line 12
    float2 _S192 = float2(0.5) ;

#line 12
    SurfaceDetail_0 _S193 = detailSurface_0(_S183, _S184, _S185, _S186 + (float2(0.89999997615814209)  * (float2(valueNoise_0(_S190), valueNoise_0(_S190 + float3(19.0) )) - _S192) + float2(4.0)  * (float2(valueNoise_0(_S191), valueNoise_0(_S191 + float3(43.0) )) - _S192)), kernelContext_14);


    thread SurfaceDetail_0 detail_0 = _S193;


    float _S194 = mix(0.34999999403953552, 1.25, smoothstep(0.25, 0.75, 0.5 * valueNoise_0(float3(_S188 * float2(0.03500000014901161) , _S189 * 0.05999999865889549)) + 0.5 * valueNoise_0(float3(_S188 * float2(0.10999999940395355)  + float2(7.0) , _S189 * 0.10999999940395355))));
    (&detail_0)->normal_1 = normalize(float3((&detail_0)->normal_1.x * _S194, (&detail_0)->normal_1.y, (&detail_0)->normal_1.z * _S194));

    (&detail_0)->unresolvedSlope_0 = (&detail_0)->unresolvedSlope_0 * (_S194 * _S194);
    return detail_0;
}


#line 22
float3 worldAt_0(WaterParams_0 device* _S195, int _S196, float2 _S197, float _S198)
{

#line 22
    WaterParams_0 device* _S199 = _S195+_S196;

#line 75 "water_shading.slang"
    float4 _S200 = float4(_S197.x * 2.0 / _S199->viewport_0.x - 1.0, 1.0 - _S197.y * 2.0 / _S199->viewport_0.y, _S198, 1.0);



    return float3(dot(_S199->inverse0_0, _S200), dot(_S199->inverse1_0, _S200), dot(_S199->inverse2_0, _S200)) / float3(dot(_S199->inverse3_0, _S200)) ;
}


#line 79
float beginsUnder_0(WaterParams_0 device* _S201, int _S202, float2 _S203, float thread* _S204, KernelContext_0 thread* kernelContext_15)
{

#line 134 "water_under.slang"
    *_S204 = 1.0e+06;
    if((kernelContext_15->water_0->underwater_0[int(2)].z) > 0.5)
    {

#line 136
        return 1.0;
    }

#line 136
    float3 _S205 = worldAt_0(_S201, _S202, _S203, 1.0);

#line 136
    float _S206 = depthAtGlass_0(_S205, kernelContext_15);

#line 136
    float3 _S207 = worldAt_0(_S201, _S202, _S203 + float2(1.0, 0.0), 1.0);

#line 136
    float _S208 = depthAtGlass_0(_S207, kernelContext_15);

#line 136
    float3 _S209 = worldAt_0(_S201, _S202, _S203 + float2(0.0, 1.0), 1.0);

#line 136
    float _S210 = depthAtGlass_0(_S209, kernelContext_15);

#line 141
    float _S211 = _S206 / max(length(float2(_S208, _S210) - float2(_S206) ), 1.00000001168609742e-07);

#line 141
    *_S204 = _S211;
    return saturate(_S211 + 0.5);
}


#line 142
float3 waterLight_0(WaterParams_0 device* _S212, int _S213, float _S214, float3 _S215, float _S216, KernelContext_0 thread* kernelContext_16)
{

#line 142
    WaterParams_0 device* _S217 = _S212+_S213;

#line 170
    float3 _S218 = max(_S217->extinction_0.xyz, float3(0.00009999999747379) );
    float3 _S219 = kernelContext_16->water_0->underwater_0[int(1)].xyz;
    float3 _S220 = max(_S218 - _S219 * float3(_S215.y) , _S218 * float3(0.05000000074505806) );
    return _S217->inScatter_0.xyz * (kernelContext_16->push_0->ambient_0.xyz + kernelContext_16->sunHere_0 * float3(saturate(- kernelContext_16->push_0->light_0.y)) ) * exp(- _S219 * float3(max(_S214, 0.0)) ) * (_S218 / _S220) * (float3(1.0)  - exp(- _S220 * float3(_S216) ));
}


#line 262
struct Looked_0
{
    float3 light_2;
    float3 place_3;
    float seen_0;
    bool sky_0;
};


#line 262
float3 projected_0(WaterParams_0 device* _S221, int _S222, float3 _S223, float thread* _S224, KernelContext_0 thread* kernelContext_17)
{

#line 262
    WaterParams_0 device* _S225 = _S221+_S222;

#line 7 "water_picture.slang"
    float4 _S226 = float4(_S223, 1.0);
    float _S227 = dot(kernelContext_17->push_0->row3_0, _S226);

#line 8
    *_S224 = _S227;
    float3 _S228 = float3(dot(kernelContext_17->push_0->row0_0, _S226), dot(kernelContext_17->push_0->row1_0, _S226), dot(kernelContext_17->push_0->row2_0, _S226)) / float3(_S227) ;
    return float3((_S228.xy * float2(0.5, -0.5) + float2(0.5) ) * _S225->viewport_0.xy, _S228.z);
}


#line 10
int2 clampPixel_0(WaterParams_0 device* _S229, int _S230, int2 _S231)
{

#line 84 "water_shading.slang"
    return clamp(_S231, int2(int(0), int(0)), int2((_S229+_S230)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 84
float behind_0(WaterParams_0 device* _S232, int _S233, float3 _S234, bool thread* _S235, KernelContext_0 thread* kernelContext_18)
{

#line 84
    WaterParams_0 device* _S236 = _S232+_S233;

#line 84
    int2 _S237 = clampPixel_0(_S232, _S233, int2(_S234.xy));

#line 17 "water_picture.slang"
    int3 _S238 = int3(_S237, int(0));

#line 17
    float _S239 = ((kernelContext_18->water_0->refractionDepth_0).read(vec<uint,2>(((_S238)).xy), uint(((_S238)).z)).x);
    bool _S240 = _S239 <= 0.0;

#line 18
    *_S235 = _S240;



    float2 _S241 = float3((float2(_S237) + float2(0.5) ) / _S236->viewport_0.xy * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0).xy;

#line 22
    float _S242 = 1.0 / dot(_S236->inverse3_0, float4(_S241, max(_S239, 1.00000001168609742e-07), 1.0));
    float _S243 = 1.0 / dot(_S236->inverse3_0, float4(_S241, max(_S234.z, 1.00000001168609742e-07), 1.0));

#line 23
    float _S244;
    if(_S240)
    {

#line 24
        _S244 = -1.0;

#line 24
    }
    else
    {

#line 24
        _S244 = _S243 - _S242;

#line 24
    }

#line 24
    return _S244;
}


#line 24
Looked_0 lookAlong_0(WaterParams_0 device* _S245, int _S246, float3 _S247, float3 _S248, float _S249, float _S250, KernelContext_0 thread* kernelContext_19)
{

#line 24
    bool _S251;

#line 24
    WaterParams_0 device* _S252 = _S245+_S246;

#line 275 "water_under.slang"
    thread Looked_0 result_5;
    (&result_5)->light_2 = float3(0.0) ;
    (&result_5)->place_3 = _S247;
    (&result_5)->seen_0 = 0.0;
    (&result_5)->sky_0 = false;
    float _S253 = dot(kernelContext_19->push_0->row3_0.xyz, _S248);
    float _S254 = dot(kernelContext_19->push_0->row3_0, float4(_S247, 1.0));

#line 281
    float met_0;
    if(_S253 < 0.0)
    {

#line 282
        met_0 = min(_S249, 0.94999998807907104 * _S254 / - _S253);

#line 282
    }
    else
    {

#line 282
        met_0 = _S249;

#line 282
    }
    thread float w_1;

#line 283
    float3 _S255 = projected_0(_S245, _S246, _S247, &w_1, kernelContext_19);

#line 283
    float3 _S256 = projected_0(_S245, _S246, _S247 + _S248 * float3(met_0) , &w_1, kernelContext_19);



    float2 _S257 = _S255.xy;

#line 287
    float2 _S258 = _S256.xy - _S257;
    float2 _S259 = _S252->viewport_0.xy;

#line 288
    float2 _S260 = select(- _S257 / min(_S258, float2(-0.00009999999747379) ), (_S259 - float2(1.0)  - _S257) / max(_S258, float2(0.00009999999747379) ), _S258 > (float2(0.0) ));

    float3 _S261 = mix(_S255, _S256, float3(saturate(min(_S260.x, _S260.y))) );

#line 290
    met_0 = -1.0;

#line 290
    float past_0 = 0.0;

)cy_msl",
    R"cy_msl(#line 290
    uint i_2 = 1U;


    for(;;)
    {

#line 293
        if(i_2 <= 16U)
        {

#line 293
            _S251 = met_0 < 0.0;

#line 293
        }
        else
        {

#line 293
            _S251 = false;

#line 293
        }

#line 293
        if(_S251)
        {
        }
        else
        {

#line 293
            break;
        }
        float _S262 = float(i_2) / 16.0;
        float _S263 = _S262 * _S262;

#line 296
        float3 _S264 = mix(_S255, _S261, float3(_S263) );
        thread bool sky_1;

#line 297
        float _S265 = behind_0(_S245, _S246, _S264, &sky_1, kernelContext_19);


        float _S266 = abs(1.0 / dot(_S252->inverse3_0, float4(0.0, 0.0, max(_S264.z, 1.00000001168609742e-07), 1.0)) - 1.0 / dot(_S252->inverse3_0, float4(0.0, 0.0, max(mix(_S255, _S261, float3(past_0) ).z, 1.00000001168609742e-07), 1.0)));

#line 300
        bool _S267;

        if(_S265 > 0.0)
        {

#line 302
            _S267 = _S265 < (2.0 * _S266 + _S250);

#line 302
        }
        else
        {

#line 302
            _S267 = false;

#line 302
        }

#line 302
        if(_S267)
        {

#line 302
            met_0 = _S263;

#line 302
        }
        else
        {

#line 302
            past_0 = _S263;

#line 302
        }

#line 293
        i_2 = i_2 + 1U;

#line 293
    }

#line 293
    i_2 = 0U;

#line 307
    for(;;)
    {

#line 307
        if(i_2 < 4U)
        {

#line 307
            _S251 = met_0 >= 0.0;

#line 307
        }
        else
        {

#line 307
            _S251 = false;

#line 307
        }

#line 307
        if(_S251)
        {
        }
        else
        {

#line 307
            break;
        }
        float _S268 = 0.5 * (past_0 + met_0);
        thread bool sky_2;

#line 310
        float _S269 = behind_0(_S245, _S246, mix(_S255, _S261, float3(_S268) ), &sky_2, kernelContext_19);
        if(_S269 > 0.0)
        {

#line 311
            met_0 = _S268;

#line 311
        }
        else
        {

#line 311
            past_0 = _S268;

#line 311
        }

#line 307
        i_2 = i_2 + 1U;

#line 307
    }

#line 316
    if(met_0 < 0.0)
    {

#line 316
        met_0 = 1.0;

#line 316
    }

#line 316
    float2 _S270 = mix(_S255, _S261, float3(met_0) ).xy;
    float2 _S271 = _S270 / _S259;
    float _S272 = _S271.x;

#line 318
    float _S273 = _S271.y;

#line 318
    float _S274 = min(min(_S272, 1.0 - _S272), min(_S273, 1.0 - _S273));

#line 318
    int2 _S275 = clampPixel_0(_S245, _S246, int2(_S270));

    int3 _S276 = int3(_S275, int(0));

#line 320
    float _S277 = ((kernelContext_19->water_0->refractionDepth_0).read(vec<uint,2>(((_S276)).xy), uint(((_S276)).z)).x);
    (&result_5)->sky_0 = _S277 <= 0.0;

    (&result_5)->seen_0 = smoothstep(0.0, 0.20000000298023224, _S274);

#line 323
    float3 _S278 = untonemap_0(((kernelContext_19->water_0->refraction_0).read(vec<uint,2>(((_S276)).xy), uint(((_S276)).z))).xyz, kernelContext_19);
    (&result_5)->light_2 = _S278;

#line 324
    float3 _S279 = worldAt_0(_S245, _S246, float2(_S275) + float2(0.5) , max(_S277, 1.00000001168609742e-07));
    (&result_5)->place_3 = _S279;
    return result_5;
}


#line 326
CyFogAtPoint_0 fogTo_0(WaterParams_0 device* _S280, int _S281, float3 _S282, KernelContext_0 thread* kernelContext_20)
{

#line 326
    WaterParams_0 device* _S283 = _S280+_S281;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_0;
    (&clear_0)->transmittance_0 = float3(1.0) ;
    (&clear_0)->inScattering_0 = float3(0.0) ;
    if((_S283->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_0;
    }

#line 16
    CyFogAtPoint_0 _S284 = cyFogAt_0(_S282, kernelContext_20);

    thread CyFogAtPoint_0 air_0 = _S284;

#line 18
    float3 _S285 = untonemap_0((&air_0)->inScattering_0, kernelContext_20);
    (&air_0)->inScattering_0 = _S285;
    return air_0;
}


#line 20
float3 withoutAir_0(WaterParams_0 device* _S286, int _S287, float3 _S288, float3 _S289, KernelContext_0 thread* kernelContext_21)
{

#line 20
    CyFogAtPoint_0 _S290 = fogTo_0(_S286, _S287, _S289, kernelContext_21);

#line 39
    return max(_S288 - _S290.inScattering_0, float3(0.0) ) / max(_S290.transmittance_0, float3(0.01999999955296516) );
}


#line 39
float causticFocus_0(WaterParams_0 device* _S291, int _S292, float2 _S293, float _S294, float _S295)
{

#line 39
    WaterParams_0 device* _S296 = _S291+_S292;

#line 39
    float4 _S297 = _S296->caustic_0;

#line 134 "water_shading.slang"
    uint _S298 = min(uint(_S296->caustic_0.x), 16U);

#line 134
    uint index_7 = 0U;

#line 134
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 135
        if(index_7 < _S298)
        {
        }
        else
        {

#line 135
            break;
        }


        float _S299 = _S296->trains_0[index_7].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S299 * _S295 * 0.63661974668502808) * _S296->trains_0[index_7].w * _S299 * _S299 * cos(dot(_S296->trains_0[index_7].xy, _S293) * _S299 + _S296->phases_0[index_7 / 4U][index_7 % 4U]);

#line 135
        index_7 = index_7 + 1U;

#line 135
        laplacian_0 = laplacian_1;

#line 135
    }

#line 144
    return min(1.0 / max(abs(1.0 + _S294 * _S296->surface_0.w * laplacian_0), 0.00009999999747379), _S297.y);
}


#line 144
float netOfLight_0(WaterParams_0 device* _S300, int _S301, float3 _S302, float _S303, float _S304)
{

#line 144
    WaterParams_0 device* _S305 = _S300+_S301;

#line 181 "water_under.slang"
    float2 _S306 = _S302.xz;

)cy_msl",
    R"cy_msl(#line 181
    float2 _S307 = _S306 + _S305->opticalDetail_0.yz;
    float _S308 = _S305->surface_0.y;
    float3 _S309 = float3(_S307 * float2(0.55000001192092896) , _S308 * 0.15000000596046448);
    float3 _S310 = float3(_S307 * float2(0.17000000178813934)  + float2(5.0) , _S308 * 0.05999999865889549);

#line 184
    float2 _S311 = float2(0.5) ;

#line 184
    float _S312 = causticFocus_0(_S300, _S301, _S306 + (float2(1.10000002384185791)  * (float2(valueNoise_0(_S309), valueNoise_0(_S309 + float3(29.0) )) - _S311) + float2(3.20000004768371582)  * (float2(valueNoise_0(_S310), valueNoise_0(_S310 + float3(61.0) )) - _S311)), _S303, max(_S304, 0.11999999731779099 + 0.05999999865889549 * _S303));



    return _S312;
}


#line 188
float3 sunkenLight_0(WaterParams_0 device* _S313, int _S314, float3 _S315, float3 _S316, float _S317, float _S318, KernelContext_0 thread* kernelContext_22)
{

#line 188
    WaterParams_0 device* _S319 = _S313+_S314;

#line 188
    float3 _S320 = withoutAir_0(_S313, _S314, _S315, _S316, kernelContext_22);

#line 188
    float _S321 = depthOf_0(_S316, kernelContext_22);

#line 196
    float _S322 = max(_S321, 0.0);
    float3 _S323 = kernelContext_22->push_0->sun_1.xyz * float3(saturate(- kernelContext_22->push_0->light_0.y)) ;

    float _S324 = _S319->surface_0.z;

#line 199
    bool _S325;

#line 199
    if(_S324 > 0.0)
    {

#line 199
        _S325 = _S318 > 0.0;

#line 199
    }
    else
    {

#line 199
        _S325 = false;

#line 199
    }

#line 199
    float net_0;

#line 199
    if(_S325)
    {
        float3 _S326 = float3(1.0) ;

#line 201
        float _S327 = dot(_S323, _S326) / max(dot(_S323 + kernelContext_22->push_0->ambient_0.xyz, _S326), 9.99999997475242708e-07);

#line 201
        float _S328 = netOfLight_0(_S313, _S314, _S316, _S322, _S317);

        float _S329 = _S324 * _S327 * exp(- _S319->extinction_0.y * _S322) * (_S328 - 1.0);

#line 203
        float _S330 = sunReaches_0(_S316, kernelContext_22);

#line 203
        net_0 = 1.0 + _S329 * _S330 * _S318 * smoothstep(0.0, 0.15000000596046448, _S322);

#line 199
    }
    else
    {

#line 199
        net_0 = 1.0;

#line 199
    }

#line 206
    return _S320 * exp(- kernelContext_22->water_0->underwater_0[int(1)].xyz * float3(_S322) ) * float3(max(net_0, 0.0)) ;
}


#line 206
float3 oceanSkyProbe_0(WaterParams_0 device* _S331, int _S332, float3 _S333, float _S334)
{

#line 206
    WaterParams_0 device* _S335 = _S331+_S332;

#line 305 "water_shading.slang"
    float _S336 = mix(clamp(_S333.y, -1.0, 1.0), 0.27000001072883606, _S334 * _S334);


    return mix(mix(_S335->probeHorizon_0.xyz, _S335->probeZenith_0.xyz, float3(sqrt(max(0.0, _S336))) ), _S335->probeGround_0.xyz, float3(saturate(- _S336)) );
}


#line 308
CyFogAtPoint_0 fogTo_1(WaterParams_0 device* _S337, int _S338, float3 _S339, KernelContext_0 thread* kernelContext_23)
{

#line 308
    WaterParams_0 device* _S340 = _S337+_S338;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_1;
    (&clear_1)->transmittance_0 = float3(1.0) ;
    (&clear_1)->inScattering_0 = float3(0.0) ;
    if((_S340->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_1;
    }

#line 16
    CyFogAtPoint_0 _S341 = cyFogAt_0(_S339, kernelContext_23);

    thread CyFogAtPoint_0 air_1 = _S341;

#line 18
    float3 _S342 = untonemap_0((&air_1)->inScattering_0, kernelContext_23);
    (&air_1)->inScattering_0 = _S342;
    return air_1;
}


#line 20
CyFogAtPoint_0 fogBeforeSky_0(WaterParams_0 device* _S343, int _S344, float3 _S345, KernelContext_0 thread* kernelContext_24)
{

#line 27
    if(((_S343+_S344)->opticalDetail_0.w) < 0.5)
    {

#line 27
        CyFogAtPoint_0 _S346 = fogTo_1(_S343, _S344, _S345, kernelContext_24);
        return _S346;
    }

#line 29
    int3 _S347 = int3(int(0), int(0), int(0));

#line 29
    float3 _S348 = ((kernelContext_24->water_0->fog_0).read(vec<uint,2>(((_S347)).xy), uint(((_S347)).z))).xyz;

#line 29
    CyFogAtPoint_0 _S349 = fogTo_1(_S343, _S344, (_S345 + _S348 * float3(max(0.30000001192092896 - dot(_S345, _S348), 0.0)) ) * float3(9000.0) , kernelContext_24);

    return _S349;
}


#line 331 "water_under.slang"
[[fragment]] pixelOutput_0 undersideFragment(pixelInput_0 _S350 [[stage_in]], float4 clip_0 [[position]], UnderWaterInputs_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 331
    thread KernelContext_0 kernelContext_25;

#line 331
    (&kernelContext_25)->water_0 = water_1;

#line 331
    (&kernelContext_25)->push_0 = push_1;

#line 331
    (&kernelContext_25)->cloudShadow_0 = cloudShadow_1;

#line 331
    WaterParams_0 device* _S351 = water_1->params_0;

#line 331
    WaterParams_0 device* _S352 = water_1->params_0+int(0);


    float _S353 = _S350.world_2.y;

#line 334
    (&kernelContext_25)->surfaceLevel_0 = _S353;
    float3 _S354 = normalize(_S350.normal_0);

#line 335
    SurfaceDetail_0 detail_1;

    if((water_1->underwater_0[int(1)].w) > 0.5)
    {

#line 337
        SurfaceDetail_0 _S355 = windRipples_0(_S351, int(0), _S354, _S350.world_2.xz, &kernelContext_25);

#line 337
        detail_1 = _S355;

#line 337
    }
    else
    {

#line 337
        SurfaceDetail_0 _S356 = detailSurface_0(_S351, int(0), _S354, _S350.world_2.xz, &kernelContext_25);

#line 337
        detail_1 = _S356;

#line 337
    }



    thread float below_1;

#line 341
    float _S357 = beginsUnder_0(_S351, int(0), clip_0.xy, &below_1, &kernelContext_25);

    if(_S357 <= 0.0)
    {

#line 344
        discard_fragment();

#line 343
    }

#line 343
    float3 _S358 = sunAbout_0(&kernelContext_25);


    (&kernelContext_25)->sunHere_0 = _S358;
    float _S359 = length(_S350.world_2);
    float3 _S360 = _S350.world_2 / float3(max(_S359, 0.00009999999747379)) ;

#line 348
    float4 _S361 = _S352->extinction_0;
    float3 _S362 = - _S352->extinction_0.xyz;

#line 349
    float3 _S363 = exp(_S362 * float3(_S359) );

#line 349
    float _S364 = depthOf_0(float3(0.0) , &kernelContext_25);

#line 349
    float3 _S365 = waterLight_0(_S351, int(0), max(_S364, 0.0), _S360, _S359, &kernelContext_25);

    if(all(_S363 < (float3(0.00050000002374873) )))
    {

#line 351
        float3 _S366 = climbing_0(_S365, below_1, &kernelContext_25);

#line 351
        float3 _S367 = tonemap_0(_S366, &kernelContext_25);

#line 351
        pixelOutput_0 _S368 = { float4(_S367, _S357) };
        return _S368;
    }


    float3 normal_2 = normalize(detail_1.normal_1 + _S360 * float3(max(0.01999999955296516 - dot(detail_1.normal_1, _S360), 0.0)) );
    float _S369 = 1.0 / (1.0 - _S352->surface_0.w);
    float _S370 = saturate(dot(normal_2, _S360));
    float _S371 = 1.0 - _S369 * _S369 * (1.0 - _S370 * _S370);


    float3 mirrored_0 = reflect(_S360, normal_2);
    float3 mirrored_1 = normalize(float3(mirrored_0.x, min(mirrored_0.y, -0.01999999955296516), mirrored_0.z));

#line 363
    Looked_0 _S372 = lookAlong_0(_S351, int(0), _S350.world_2, mirrored_1, min(3.5 / max(min(_S361.x, min(_S361.y, _S361.z)), 0.01999999955296516), 60.0), 1000.0, &kernelContext_25);

#line 363
    float3 _S373 = waterLight_0(_S351, int(0), 0.0, mirrored_1, 10000.0, &kernelContext_25);

#line 363
    bool _S374;

#line 368
    if((_S372.seen_0) > 0.0)
    {

#line 368
        _S374 = !_S372.sky_0;

#line 368
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 368
        _S374 = false;

#line 368
    }

#line 368
    float3 mirror_0;

#line 368
    if(_S374)
    {
        float _S375 = length(_S372.place_3 - _S350.world_2);

#line 370
        float3 _S376 = waterLight_0(_S351, int(0), 0.0, mirrored_1, _S375, &kernelContext_25);

#line 370
        float3 _S377 = sunkenLight_0(_S351, int(0), _S372.light_2, _S372.place_3, 0.10000000149011612 + 0.01999999955296516 * _S375, 0.0, &kernelContext_25);

#line 370
        mirror_0 = mix(_S373, _S376 + _S377 * exp(_S362 * float3(_S375) ), float3((_S372.seen_0 * smoothstep(0.0, 0.30000001192092896, _S353 - _S372.place_3.y))) );

#line 368
    }
    else
    {

#line 368
        mirror_0 = _S373;

#line 368
    }

#line 368
    float3 light_3;

#line 380
    if(_S371 > 0.0)
    {
        float _S378 = sqrt(_S371);
        float _S379 = _S369 * _S370;

#line 383
        float3 _S380 = normalize(float3(_S369)  * _S360 + float3((_S378 - _S379))  * normal_2);
        float3 _S381 = normalize(float3(_S380.x, max(_S380.y, 0.00999999977648258), _S380.z));
        float _S382 = min(sqrt(0.01999999955296516 + detail_1.unresolvedSlope_0), 1.0);

#line 385
        float3 _S383 = oceanSkyProbe_0(_S351, int(0), _S381, _S382);

#line 385
        CyFogAtPoint_0 _S384 = fogBeforeSky_0(_S351, int(0), _S381, &kernelContext_25);


        float3 above_0 = _S383 * _S384.transmittance_0 + _S384.inScattering_0;

#line 388
        Looked_0 _S385 = lookAlong_0(_S351, int(0), _S350.world_2, _S381, 3000.0, 0.5, &kernelContext_25);

        float3 above_1 = mix(above_0, min(_S385.light_2, float3(8.0) ), float3(_S385.seen_0) );
        float3 _S386 = (&kernelContext_25)->push_0->sun_1.xyz;

#line 391
        float _S387 = sunThroughClouds_0(_S350.world_2, &kernelContext_25);

#line 391
        float3 _S388 = _S386 * float3(_S387) ;

#line 391
        float _S389 = sunReaches_0(_S350.world_2, &kernelContext_25);



        float _S390 = (_S379 - _S378) / max(_S379 + _S378, 0.00000999999974738);
        float _S391 = _S369 * _S378;

#line 396
        float _S392 = (_S370 - _S391) / max(_S370 + _S391, 0.00000999999974738);

#line 396
        light_3 = mix(above_1 + _S388 * float3(_S389)  * float3((&kernelContext_25)->push_0->sun_1.w)  * float3(boundedWaterHighlight_0(saturate(dot(_S380, - (&kernelContext_25)->push_0->light_0.xyz)), 0.11999999731779099 + _S382 * 0.30000001192092896))  * float3(step(0.0, - (&kernelContext_25)->push_0->light_0.y)) , mirror_0, float3(saturate(0.5 * (_S390 * _S390 + _S392 * _S392))) );

#line 380
    }
    else
    {

#line 380
        light_3 = mirror_0;

#line 380
    }

#line 380
    float3 _S393 = climbing_0(light_3 * _S363 + _S365, below_1, &kernelContext_25);

#line 380
    float3 _S394 = tonemap_0(_S393, &kernelContext_25);

#line 380
    pixelOutput_0 _S395 = { float4(_S394, _S357) };

#line 399
    return _S395;
}

)cy_msl");

/// medium_fragment.metal, 50333 bytes.
inline constexpr char kMediumFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 25 "water_params.slang"
struct WaterParams_0
{
    float4 inverse0_0;
    float4 inverse1_0;
    float4 inverse2_0;
    float4 inverse3_0;
    float4 viewport_0;
    float4 extinction_0;
    float4 inScatter_0;
    float4 surface_0;
    float4 caustic_0;
    float4 opticalDetail_0;
    float4 probeHorizon_0;
    float4 probeZenith_0;
    float4 probeGround_0;
    array<float4, int(16)> trains_0;
    array<float4, int(4)> phases_0;
    array<float4, int(48)> ripples_0;
    float4 dive_0;
    float4 mesh_0;
    float4 sea_0;
};


#line 36 "water_under.slang"
struct UnderWaterInputs_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> fog_0;
    WaterParams_0 device* params_0;
    texture2d<float, access::sample> sunMap_0;
    float4 device* sun_0;
    float4 device* underwater_0;
};


#line 7 "water_params.slang"
struct WorldPush_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 row3_0;
    float4 light_0;
    float4 eye_0;
    float4 sun_1;
    float4 ambient_0;
};


#line 99 "../../../src/rendering/shaders/cy/field.slang"
struct WaterCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
};


#line 99
struct KernelContext_0
{
    UnderWaterInputs_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
    float surfaceLevel_0;
    float3 sunHere_0;
};


#line 7 "water_air.slang"
float4 BodyFog_texel_0(int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

#line 7
    int3 _S1 = int3(coordinate_0, int(0));

#line 7
    return ((kernelContext_0->water_0->fog_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)));
}


#line 65 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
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
    int row0_1 = int(_S7 + y0_0);
    int row1_1 = int(_S7 + min(y0_0 + 1U, height_0 - 1U));
    int _S8 = column_0 + int(x0_0);

#line 91
    float4 _S9 = BodyFog_texel_0(int2(_S8, row0_1), kernelContext_1);

#line 91
    float3 _S10 = _S9.xyz;
    int _S11 = column_0 + int(_S6);

#line 92
    float4 _S12 = BodyFog_texel_0(int2(_S11, row0_1), kernelContext_1);

#line 91
    float3 bottom_0 = cyFogLerp_0(_S10, _S12.xyz, tx_0);

#line 91
    float4 _S13 = BodyFog_texel_0(int2(_S8, row1_1), kernelContext_1);

    float3 _S14 = _S13.xyz;

#line 93
    float4 _S15 = BodyFog_texel_0(int2(_S11, row1_1), kernelContext_1);

    return cyFogLerp_0(bottom_0, cyFogLerp_0(_S14, _S15.xyz, tx_0), ty_0);
}


#line 48
struct CyFogAtPoint_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 7 "water_air.slang"
float4 BodyFog_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

#line 7
    int3 _S16 = int3(coordinate_1, int(0));

#line 7
    return ((kernelContext_2->water_0->fog_0).read(vec<uint,2>(((_S16)).xy), uint(((_S16)).z)));
}


#line 70 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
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
    float4 _S20 = BodyFog_texel_1(int2(int(0), int(0)), kernelContext_3);

#line 104
    float4 _S21 = BodyFog_texel_1(int2(int(1), int(0)), kernelContext_3);

#line 104
    float4 _S22 = BodyFog_texel_1(int2(int(2), int(0)), kernelContext_3);

#line 104
    float4 _S23 = BodyFog_texel_1(int2(int(3), int(0)), kernelContext_3);

#line 104
    float4 _S24 = BodyFog_texel_1(int2(int(4), int(0)), kernelContext_3);

#line 104
    float4 _S25 = BodyFog_texel_1(int2(int(5), int(0)), kernelContext_3);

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

)cy_msl"
    R"cy_msl(#line 141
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


#line 103 "water_under.slang"
float depthOf_0(float3 place_0, KernelContext_0 thread* kernelContext_4)
{
    float4 _S37 = kernelContext_4->water_0->underwater_0[int(0)];
    return _S37.z + dot(_S37.xy, place_0.xz) - place_0.y;
}



float depthAtGlass_0(float3 place_1, KernelContext_0 thread* kernelContext_5)
{
    uint _S38 = uint(kernelContext_5->water_0->underwater_0[int(2)].y);

#line 113
    uint i_0 = 0U;
    for(;;)
    {

#line 114
        if(i_0 < _S38)
        {
        }
        else
        {

#line 114
            break;
        }
        uint _S39 = 3U * i_0;

#line 116
        float3 _S40 = kernelContext_5->water_0->underwater_0[3U + _S39].xyz;
        float3 _S41 = kernelContext_5->water_0->underwater_0[4U + _S39].xyz - _S40;
        float3 _S42 = kernelContext_5->water_0->underwater_0[5U + _S39].xyz - _S40;
        float _S43 = _S41.x;

#line 119
        float _S44 = _S42.z;

#line 119
        float _S45 = _S41.z;

#line 119
        float _S46 = _S42.x;

#line 119
        float _S47 = _S43 * _S44 - _S45 * _S46;
        if((abs(_S47)) < 9.99999971718068537e-10)
        {

#line 121
            i_0 = i_0 + 1U;

#line 114
            continue;
        }

#line 122
        float2 _S48 = place_1.xz - _S40.xz;
        float _S49 = _S48.x;

#line 123
        float _S50 = _S48.y;

#line 123
        float _S51 = (_S49 * _S44 - _S50 * _S46) / _S47;
        float _S52 = (_S43 * _S50 - _S45 * _S49) / _S47;

#line 124
        bool _S53;
        if((min(_S51, _S52)) >= -0.00009999999747379)
        {

#line 125
            _S53 = (_S51 + _S52) <= 1.00010001659393311;

#line 125
        }
        else
        {

#line 125
            _S53 = false;

#line 125
        }

#line 125
        if(_S53)
        {

#line 126
            return _S40.y + _S51 * _S41.y + _S52 * _S42.y - place_1.y;
        }

#line 114
        i_0 = i_0 + 1U;

#line 114
    }

#line 114
    float _S54 = depthOf_0(place_1, kernelContext_5);

#line 128
    return _S54;
}


#line 13 "water_sun.slang"
float sunInMap_0(uint index_0, uint count_0, float3 place_2, KernelContext_0 thread* kernelContext_6)
{
    float2 _S55 = kernelContext_6->water_0->sun_0[int(6)].xy;
    float side_0 = kernelContext_6->water_0->sun_0[int(4)].y;
    float bias_0 = kernelContext_6->water_0->sun_0[int(4)].x;
    float2 uv_0 = place_2.xy;

#line 18
    float2 uv_1;

#line 18
    float2 corner_0;

#line 18
    float side_1;

#line 18
    float bias_1;
    if(index_0 < count_0)
    {
        uint _S56 = 2U * index_0;

#line 21
        float4 _S57 = kernelContext_6->water_0->sun_0[7U + _S56];

        float _S58 = _S57.x;

#line 23
        float bias_2 = bias_0 * (side_0 / (kernelContext_6->water_0->sun_0[int(5)].w * _S58));
        float _S59 = kernelContext_6->water_0->sun_0[int(5)].w;
        float2 _S60 = kernelContext_6->water_0->sun_0[8U + _S56].xy;

#line 25
        uv_1 = uv_0 * float2(_S58)  + _S57.yz;

#line 25
        side_1 = _S59;

#line 25
        corner_0 = _S60;

#line 25
        bias_1 = bias_2;

#line 19
    }
    else
    {

#line 19
        uv_1 = uv_0;

#line 19
        side_1 = side_0;

#line 19
        corner_0 = _S55;

#line 19
        bias_1 = bias_0;

#line 19
    }

#line 19
    bool _S61;

#line 28
    if(any(uv_1 < (float2(0.0) )))
    {

#line 28
        _S61 = true;

#line 28
    }
    else
    {

#line 28
        _S61 = any(uv_1 > (float2(1.0) ));

#line 28
    }

#line 28
    if(_S61)
    {

#line 29
        return 1.0;
    }

#line 30
    float2 _S62 = uv_1 * float2(side_1)  - float2(0.5) ;
    float2 _S63 = floor(_S62);

#line 31
    int2 _S64 = int2(_S63);
    float2 _S65 = _S62 - _S63;

#line 32
    uint tap_0 = 0U;

#line 32
    float lit_0 = 0.0;

    for(;;)
    {

#line 34
        if(tap_0 < 4U)
        {
        }
        else
        {

#line 34
            break;
        }
        int2 _S66 = int2(int(tap_0 & 1U), int(tap_0 >> 1U));

        float2 _S67 = mix(float2(1.0)  - _S65, _S65, float2(_S66));
        int3 _S68 = int3(int2(corner_0) + clamp(_S64 + _S66, int2(int(0)) , int2((int(side_1) - int(1))) ), int(0));

#line 39
        float _S69;
        if((place_2.z + bias_1) >= ((kernelContext_6->water_0->sunMap_0).read(vec<uint,2>(((_S68)).xy), uint(((_S68)).z)).x))
        {

#line 40
            _S69 = _S67.x * _S67.y;

#line 40
        }
        else
        {

#line 40
            _S69 = 0.0;

#line 40
        }

#line 40
        float lit_1 = lit_0 + _S69;

)cy_msl"
    R"cy_msl(#line 34
        tap_0 = tap_0 + 1U;

#line 34
        lit_0 = lit_1;

#line 34
    }

#line 42
    return lit_0;
}


float sunReaches_0(float3 world_0, KernelContext_0 thread* kernelContext_7)
{

#line 46
    bool _S70;

    if((kernelContext_7->water_0->sun_0[int(4)].z) < 0.5)
    {

#line 49
        return 1.0;
    }

#line 50
    float4 _S71 = float4(world_0, 1.0);
    float _S72 = dot(kernelContext_7->water_0->sun_0[int(3)], _S71);
    if(_S72 <= 0.0)
    {

#line 53
        return 1.0;
    }
    float3 _S73 = float3(dot(kernelContext_7->water_0->sun_0[int(0)], _S71), dot(kernelContext_7->water_0->sun_0[int(1)], _S71), dot(kernelContext_7->water_0->sun_0[int(2)], _S71)) / float3(_S72) ;
    uint _S74 = min(uint(kernelContext_7->water_0->sun_0[int(5)].x), 4U);
    float _S75 = length(world_0);

#line 57
    uint index_1 = 0U;

    for(;;)
    {

#line 59
        bool _S76 = index_1 < _S74;

#line 59
        _S70 = _S76;

#line 59
        bool _S77;

#line 59
        if(_S76)
        {

#line 59
            _S77 = _S75 >= (kernelContext_7->water_0->sun_0[7U + 2U * index_1].w);

#line 59
        }
        else
        {

#line 59
            _S77 = false;

#line 59
        }

#line 59
        if(_S77)
        {
        }
        else
        {

#line 59
            break;
        }

#line 59
        index_1 = index_1 + 1U;

#line 59
    }

#line 59
    float own_0;


    if(_S70)
    {
        float _S78 = kernelContext_7->water_0->sun_0[7U + 2U * index_1].w;
        float _S79 = max(_S78 * kernelContext_7->water_0->sun_0[int(5)].y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((_S75 - (_S78 - _S79)) / _S79);
        if((index_1 + 1U) == _S74)
        {

#line 67
            own_0 = kernelContext_7->water_0->sun_0[int(5)].z;

#line 67
        }
        else
        {

#line 67
            own_0 = 1.0;

#line 67
        }

#line 67
        own_0 = own_1 * own_0;

#line 62
    }
    else
    {

#line 62
        own_0 = 1.0;

#line 62
    }

#line 62
    float lit_2;

#line 70
    if(own_0 > 0.0)
    {

#line 70
        float _S80 = sunInMap_0(index_1, _S74, _S73, kernelContext_7);

#line 70
        lit_2 = own_0 * _S80;

#line 70
    }
    else
    {

#line 70
        lit_2 = 0.0;

#line 70
    }

    if(own_0 < 1.0)
    {

#line 73
        float _S81 = 1.0 - own_0;

#line 73
        float _S82 = sunInMap_0(index_1 + 1U, _S74, _S73, kernelContext_7);

#line 73
        lit_2 = lit_2 + _S81 * _S82;

#line 72
    }

    return lit_2;
}


#line 148 "../../../src/rendering/shaders/cy/field.slang"
bool cyFieldIsImage_0(uint device* image_words_0)
{

#line 148
    bool _S83;

    if(image_words_0[int(0)] == 1129924164U)
    {

#line 150
        _S83 = image_words_0[int(1)] == 1U;

#line 150
    }
    else
    {

#line 150
        _S83 = false;

#line 150
    }

#line 150
    return _S83;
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
    uint index_2 = 0U;
    for(;;)
    {

#line 167
        if(index_2 < 4U)
        {
        }
        else
        {

#line 167
            break;
        }
        (&header_0)->defaults_0[index_2] = (as_type<float>((image_words_1[9U + index_2])));

#line 167
        index_2 = index_2 + 1U;

#line 167
    }



    (&header_0)->entries_0 = image_words_1[int(13)];
    (&header_0)->originTileX_0 = (as_type<int>((image_words_1[int(14)])));
    (&header_0)->originTileZ_0 = (as_type<int>((image_words_1[int(15)])));
    return header_0;
}


#line 318
int cyFieldIfloor_0(float value_0)
{
    return int(floor(value_0));
}


#line 312
int cyFieldFloorDiv_0(int value_1, int divisor_0)
{
    int quotient_0 = value_1 / divisor_0;
    int _S84 = value_1 % divisor_0;

#line 315
    bool _S85;

#line 315
    if(_S84 != int(0))
    {

#line 315
        _S85 = (value_1 < int(0)) != (divisor_0 < int(0));

#line 315
    }
    else
    {

)cy_msl"
    R"cy_msl(#line 315
        _S85 = false;

#line 315
    }

#line 315
    int _S86;

#line 315
    if(_S85)
    {

#line 315
        _S86 = quotient_0 - int(1);

#line 315
    }
    else
    {

#line 315
        _S86 = quotient_0;

#line 315
    }

#line 315
    return _S86;
}


#line 280
bool cyFieldFindEntry_0(uint device* image_words_2, const CyFieldHeader_0 thread* header_1, uint layer_0, int tileX_0, int tileZ_0, uint thread* payloadWords_0)
{

    *payloadWords_0 = 0U;

#line 283
    uint low_0 = 0U;

#line 283
    uint high_0 = header_1->entries_0;


    for(;;)
    {

#line 286
        if(low_0 < high_0)
        {
        }
        else
        {

#line 286
            break;
        }
        uint middle_0 = low_0 + (high_0 - low_0) / 2U;
        uint base_0 = 16U + middle_0 * 4U;
        uint entryLayer_0 = image_words_2[base_0];
        int entryX_0 = (as_type<int>((image_words_2[base_0 + 1U])));
        int entryZ_0 = (as_type<int>((image_words_2[base_0 + 2U])));

#line 292
        bool _S87;
        if(entryLayer_0 < layer_0)
        {

#line 293
            _S87 = true;

#line 293
        }
        else
        {

#line 293
            if(entryLayer_0 == layer_0)
            {

#line 293
                _S87 = entryZ_0 < tileZ_0;

#line 293
            }
            else
            {

#line 293
                _S87 = false;

#line 293
            }

#line 293
        }

#line 293
        bool before_0;

#line 293
        bool _S88;

#line 293
        if(_S87)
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
                _S88 = entryX_0 < tileX_0;

#line 294
            }
            else
            {

#line 294
                _S88 = false;

#line 294
            }

#line 294
            before_0 = _S88;

#line 293
        }

        if(before_0)
        {

#line 295
            low_0 = middle_0 + 1U;


            continue;
        }
        if(entryLayer_0 == layer_0)
        {

#line 300
            _S88 = entryZ_0 == tileZ_0;

#line 300
        }
        else
        {

#line 300
            _S88 = false;

#line 300
        }

#line 300
        bool _S89;

#line 300
        if(_S88)
        {

#line 300
            _S89 = entryX_0 == tileX_0;

#line 300
        }
        else
        {

#line 300
            _S89 = false;

#line 300
        }

#line 300
        if(_S89)
        {
            *payloadWords_0 = image_words_2[base_0 + 3U];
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

CyFieldLattice_0 cyFieldLattice_0(const CyFieldHeader_0 thread* header_2, float x_0, float y_0, float z_0)
{
    thread CyFieldLattice_0 lattice_0;
    (&lattice_0)->i0_0 = int(0);
    (&lattice_0)->k0_0 = int(0);
    (&lattice_0)->j0_0 = int(0);
    (&lattice_0)->fx_0 = 0.0;
    (&lattice_0)->fz_0 = 0.0;
    (&lattice_0)->fy_0 = 0.0;
    bool _S90 = (header_2->interpolation_0) == 1U;

#line 368
    (&lattice_0)->linear_0 = _S90;
    if(_S90)
    {

#line 376
        float u_0 = x_0 / header_2->cellMetres_0 - 0.5;
        float w_0 = z_0 / header_2->cellMetres_0 - 0.5;
        int _S91 = cyFieldIfloor_0(u_0);

#line 378
        (&lattice_0)->i0_0 = _S91;
        int _S92 = cyFieldIfloor_0(w_0);

#line 379
        (&lattice_0)->k0_0 = _S92;
        (&lattice_0)->fx_0 = u_0 - float(_S91);
        (&lattice_0)->fz_0 = w_0 - float(_S92);

#line 369
    }
    else
    {

#line 385
        (&lattice_0)->i0_0 = cyFieldIfloor_0(x_0 / header_2->cellMetres_0);
        (&lattice_0)->k0_0 = cyFieldIfloor_0(z_0 / header_2->cellMetres_0);

#line 369
    }

#line 389
    float vertical_0 = (y_0 - header_2->verticalOrigin_0) / header_2->verticalMetres_0;

#line 389
    bool _S93;
    if((&lattice_0)->linear_0)
    {

#line 390
        _S93 = (header_2->verticalCells_0) > 1U;

#line 390
    }
    else
    {

#line 390
        _S93 = false;

#line 390
    }

#line 390
    if(_S93)
    {
        float v_0 = vertical_0 - 0.5;
        int _S94 = cyFieldIfloor_0(v_0);

)cy_msl"
    R"cy_msl(#line 393
        (&lattice_0)->j0_0 = _S94;
        (&lattice_0)->fy_0 = v_0 - float(_S94);

#line 390
    }
    else
    {

#line 398
        (&lattice_0)->j0_0 = cyFieldIfloor_0(vertical_0);

#line 390
    }

#line 400
    return lattice_0;
}


#line 323
int cyFieldClampI32_0(int value_2, int low_1, int high_1)
{
    if(value_2 < low_1)
    {
        return low_1;
    }
    if(high_1 < value_2)
    {
        return high_1;
    }
    return value_2;
}


#line 177
uint cyFieldEncodingStride_0(uint encoding_1)
{
    if(encoding_1 == 0U)
    {
        return 4U;
    }

#line 181
    bool _S95;

    if(encoding_1 == 2U)
    {

#line 183
        _S95 = true;

#line 183
    }
    else
    {

#line 183
        _S95 = encoding_1 == 4U;

#line 183
    }

#line 183
    if(_S95)
    {
        return 2U;
    }
    if(encoding_1 == 1U)
    {

#line 187
        _S95 = true;

#line 187
    }
    else
    {

#line 187
        _S95 = encoding_1 == 3U;

#line 187
    }

#line 187
    if(_S95)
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
    uint _S96 = byteOffset_0 >> 2U;
    return (image_words_3[_S96] >> shift_0) | (image_words_3[_S96 + 1U] << (32U - shift_0));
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
    uint _S97 = header_3->encoding_0;
    uint _S98 = cyFieldEncodingStride_0(header_3->encoding_0);

#line 234
    float _S99 = header_3->rangeMin_0;
    float _S100 = header_3->rangeMax_0 - header_3->rangeMin_0;

#line 235
    uint index_3 = 0U;
    for(;;)
    {

#line 236
        if(index_3 < (header_3->components_0))
        {
        }
        else
        {

#line 236
            break;
        }
        uint offset_1 = byteOffset_3 + index_3 * _S98;

#line 238
        float value_3;

#line 249
        if(_S97 == 0U)
        {

#line 249
            value_3 = (as_type<float>((cyFieldLoadU32_0(image_words_6, offset_1))));

#line 249
        }
        else
        {

            if(_S97 == 1U)
            {

#line 253
                value_3 = _S99 + float(cyFieldLoadByte_0(image_words_6, offset_1)) / 255.0 * _S100;

#line 253
            }
            else
            {

                if(_S97 == 2U)
                {

#line 257
                    value_3 = _S99 + float(cyFieldLoadU16_0(image_words_6, offset_1)) / 65535.0 * _S100;

#line 257
                }
                else
                {

#line 265
                    if(_S97 == 3U)
                    {

#line 265
                        value_3 = float(cyFieldLoadByte_0(image_words_6, offset_1));

#line 265
                    }
                    else
                    {

#line 265
                        value_3 = float(cyFieldLoadU16_0(image_words_6, offset_1));

#line 265
                    }

#line 257
                }

#line 253
            }

#line 249
        }

#line 273
        out_0[index_3] = value_3;

#line 236
        index_3 = index_3 + 1U;

#line 236
    }

#line 275
    return out_0;
}


#line 404
struct CyFieldTile_0
{
    uint layer_1;
    int x_1;
    int z_1;
    uint payload_0;
};




float4 cyFieldReadPoint_0(uint device* image_words_7, const CyFieldHeader_0 thread* header_4, const CyFieldTile_0 thread* centre_0, int gi_0, int gk_0, int gj_0)
{


    int j_0 = cyFieldClampI32_0(gj_0, int(0), int(header_4->verticalCells_0) - int(1));
    int tileX_1 = cyFieldFloorDiv_0(gi_0, int(16));
    int tileZ_1 = cyFieldFloorDiv_0(gk_0, int(16));

#line 421
    uint _S101 = centre_0->payload_0;

#line 421
    int _S102 = centre_0->x_1;

#line 421
    bool _S103;

    if(tileX_1 != (centre_0->x_1))
    {

#line 423
        _S103 = true;

#line 423
    }
    else
    {

#line 423
        _S103 = tileZ_1 != (centre_0->z_1);

#line 423
    }

#line 423
    int tileX_2;

#line 423
    int tileZ_2;

#line 423
    uint payload_1;

#line 423
    if(_S103)
    {
        thread uint found_0 = 0U;

#line 425
        bool _S104 = cyFieldFindEntry_0(image_words_7, header_4, centre_0->layer_1, tileX_1, tileZ_1, &found_0);
        if(_S104)
        {

#line 426
            tileX_2 = tileX_1;

#line 426
            tileZ_2 = tileZ_1;

)cy_msl"
    R"cy_msl(#line 426
            payload_1 = found_0;

#line 426
        }
        else
        {

#line 426
            tileX_2 = _S102;

#line 426
            tileZ_2 = centre_0->z_1;

#line 426
            payload_1 = _S101;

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
        payload_1 = _S101;

#line 423
    }

#line 423
    float4 _S105 = cyFieldDecodePoint_0(image_words_7, header_4, payload_1 * 4U + (uint(j_0) * 16U * 16U + uint(cyFieldClampI32_0(gk_0 - tileZ_2 * int(16), int(0), int(15))) * 16U + uint(cyFieldClampI32_0(gi_0 - tileX_2 * int(16), int(0), int(15)))) * (cyFieldEncodingStride_0(header_4->encoding_0) * header_4->components_0));

#line 442
    return _S105;
}


#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S106;

    if(dy_0 == 0U)
    {

#line 344
        _S106 = 1.0 - fy_1;

#line 344
    }
    else
    {

#line 344
        _S106 = fy_1;

#line 344
    }

#line 344
    return _S106;
}


#line 446
bool cyFieldSampleLayer_0(uint device* image_words_8, const CyFieldHeader_0 thread* header_5, uint layer_2, float x_2, float y_1, float z_2, float4 thread* result_1)
{

    float4 _S107 = float4(0.0, 0.0, 0.0, 0.0);

#line 449
    *result_1 = _S107;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_1 = layer_2;
    int _S108 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_2 / header_5->cellMetres_0), int(16));

#line 453
    (&centre_1)->x_1 = _S108;
    int _S109 = cyFieldFloorDiv_0(cyFieldIfloor_0(z_2 / header_5->cellMetres_0), int(16));

#line 454
    (&centre_1)->z_1 = _S109;
    (&centre_1)->payload_0 = 0U;
    thread uint payload_2 = 0U;

#line 456
    bool _S110 = cyFieldFindEntry_0(image_words_8, header_5, layer_2, _S108, _S109, &payload_2);
    if(!_S110)
    {
        return false;
    }
    (&centre_1)->payload_0 = payload_2;

#line 461
    CyFieldLattice_0 _S111 = cyFieldLattice_0(header_5, x_2, y_1, z_2);


    if(!_S111.linear_0)
    {

#line 464
        thread CyFieldTile_0 _S112 = centre_1;

#line 464
        float4 _S113 = cyFieldReadPoint_0(image_words_8, header_5, &_S112, _S111.i0_0, _S111.k0_0, _S111.j0_0);

        *result_1 = _S113;
        return true;
    }

    thread float4 accumulated_0 = _S107;

#line 470
    uint _S114;
    if((header_5->verticalCells_0) > 1U)
    {

#line 471
        _S114 = 2U;

#line 471
    }
    else
    {

#line 471
        _S114 = 1U;

#line 471
    }

#line 471
    uint dy_1 = 0U;


    for(;;)
    {

#line 474
        if(dy_1 < _S114)
        {
        }
        else
        {

#line 474
            break;
        }
        float _S115 = cyFieldVerticalWeight_0(_S114, dy_1, _S111.fy_0);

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
            float _S116;

            if(dz_0 == 0U)
            {

#line 479
                _S116 = 1.0 - _S111.fz_0;

#line 479
            }
            else
            {

#line 479
                _S116 = _S111.fz_0;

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
                    wx_0 = 1.0 - _S111.fx_0;

#line 482
                }
                else
                {

#line 482
                    wx_0 = _S111.fx_0;

#line 482
                }

                int _S117 = _S111.i0_0 + int(dx_0);

#line 484
                int _S118 = _S111.k0_0 + int(dz_0);
                int _S119 = _S111.j0_0 + int(dy_1);

#line 485
                thread CyFieldTile_0 _S120 = centre_1;

#line 485
                float4 _S121 = cyFieldReadPoint_0(image_words_8, header_5, &_S120, _S117, _S118, _S119);
                float _S122 = wx_0 * _S116 * _S115;

#line 486
                uint index_4 = 0U;
                for(;;)
                {

#line 487
                    if(index_4 < (header_5->components_0))
                    {
                    }
                    else
                    {

#line 487
                        break;
                    }
                    accumulated_0[index_4] = accumulated_0[index_4] + _S121[index_4] * _S122;

#line 487
                    index_4 = index_4 + 1U;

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
    *result_1 = accumulated_0;
    return true;
}


float4 cyFieldCombine_0(uint rule_1, float4 base_1, float4 delta_0, uint components_1)
{
    thread float4 out_1 = base_1;

)cy_msl"
    R"cy_msl(#line 501
    uint index_5 = 0U;
    for(;;)
    {

#line 502
        if(index_5 < components_1)
        {
        }
        else
        {

#line 502
            break;
        }

#line 502
        uint _S123 = index_5;

#line 502
        uint _S124 = index_5;



        if(rule_1 == 0U)
        {
            out_1[index_5] = delta_0[_S124];

#line 506
        }
        else
        {

            if(rule_1 == 1U)
            {
                out_1[index_5] = base_1[_S123] + delta_0[_S124];

#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_5] = base_1[_S123] * delta_0[_S124];

#line 514
                }
                else
                {

#line 514
                    float _S125;



                    if(rule_1 == 3U)
                    {
                        if((base_1[_S123]) > (delta_0[_S124]))
                        {

#line 520
                            _S125 = base_1[_S123];

#line 520
                        }
                        else
                        {

#line 520
                            _S125 = delta_0[_S124];

#line 520
                        }

#line 520
                        out_1[index_5] = _S125;

#line 518
                    }
                    else
                    {

                        if(rule_1 == 4U)
                        {
                            if((base_1[_S123]) < (delta_0[_S124]))
                            {

#line 524
                                _S125 = base_1[_S123];

#line 524
                            }
                            else
                            {

#line 524
                                _S125 = delta_0[_S124];

#line 524
                            }

#line 524
                            out_1[index_5] = _S125;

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
        index_5 = index_5 + 1U;

#line 502
    }

#line 527
    return out_1;
}


#line 142
struct CyFieldSample_0
{
    float4 value_4;
    bool resolved_0;
};


#line 534
CyFieldSample_0 cyFieldSample_0(uint device* image_words_9, float x_3, float y_2, float z_3)
{
    thread CyFieldSample_0 answer_0;
    float4 _S126 = float4(0.0, 0.0, 0.0, 0.0);

#line 537
    (&answer_0)->value_4 = _S126;
    (&answer_0)->resolved_0 = false;
    if(!cyFieldIsImage_0(image_words_9))
    {
        return answer_0;
    }

#line 541
    CyFieldHeader_0 _S127 = cyFieldReadHeader_0(image_words_9);

#line 541
    uint index_6 = 0U;


    for(;;)
    {

#line 544
        if(index_6 < 4U)
        {
        }
        else
        {

#line 544
            break;
        }
        (&answer_0)->value_4[index_6] = _S127.defaults_0[index_6];

#line 544
        index_6 = index_6 + 1U;

#line 544
    }

#line 549
    thread float4 base_2 = _S126;
    thread float4 delta_1 = _S126;

#line 550
    thread CyFieldHeader_0 _S128 = _S127;

#line 550
    bool _S129 = cyFieldSampleLayer_0(image_words_9, &_S128, 0U, x_3, y_2, z_3, &base_2);

#line 550
    thread CyFieldHeader_0 _S130 = _S127;

#line 550
    bool _S131 = cyFieldSampleLayer_0(image_words_9, &_S130, 1U, x_3, y_2, z_3, &delta_1);


    bool _S132 = !_S129;

#line 553
    bool _S133;

#line 553
    if(_S132)
    {

#line 553
        _S133 = !_S131;

#line 553
    }
    else
    {

#line 553
        _S133 = false;

#line 553
    }

#line 553
    if(_S133)
    {
        return answer_0;
    }
    (&answer_0)->resolved_0 = true;
    if(_S132)
    {

#line 558
        index_6 = 0U;

        for(;;)
        {

#line 560
            if(index_6 < 4U)
            {
            }
            else
            {

#line 560
                break;
            }
            base_2[index_6] = _S127.defaults_0[index_6];

#line 560
            index_6 = index_6 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S131)
    {
        (&answer_0)->value_4 = base_2;
        return answer_0;
    }
    (&answer_0)->value_4 = cyFieldCombine_0(_S127.rule_0, base_2, delta_1, _S127.components_0);
    return answer_0;
}


#line 35 "../../../src/rendering/shaders/cy/cloud_shadow.slang"
float cyCloudShadowAtImage_0(uint device* image_words_10, float x_4, float y_3, float z_4)
{

#line 35
    CyFieldSample_0 _S134 = cyFieldSample_0(image_words_10, x_4, y_3, z_4);

#line 41
    return saturate(_S134.value_4.x);
}


#line 38 "water_shading.slang"
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_8)
{
    float4 placement_1 = kernelContext_8->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 43
    float _S135 = cyCloudShadowAtImage_0(kernelContext_8->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S135;
}


#line 153 "water_under.slang"
float3 sunAbout_0(KernelContext_0 thread* kernelContext_9)
{
    array<float3, int(4)> _S136 = { float3(1.5, 0.0, 0.60000002384185791), float3(-0.60000002384185791, 0.0, 1.5), float3(-1.5, 0.0, -0.60000002384185791), float3(0.60000002384185791, 0.0, -1.5) };

)cy_msl"
    R"cy_msl(#line 155
    uint i_1 = 0U;

#line 155
    float lit_3 = 0.0;


    for(;;)
    {

#line 158
        if(i_1 < 4U)
        {
        }
        else
        {

#line 158
            break;
        }

#line 158
        float _S137 = sunReaches_0(_S136[i_1], kernelContext_9);
        float lit_4 = lit_3 + 0.25 * _S137;

#line 158
        i_1 = i_1 + 1U;

#line 158
        lit_3 = lit_4;

#line 158
    }

    float3 _S138 = kernelContext_9->push_0->sun_1.xyz;

#line 160
    float _S139 = sunThroughClouds_0(float3(0.0) , kernelContext_9);

#line 160
    return _S138 * float3(_S139)  * float3(lit_3) ;
}


#line 28 "water_shading.slang"
float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_10)
{
    if((kernelContext_10->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_10->push_0->ambient_0.w) ;
    }
    float3 _S140 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S140 / (float3(1.0)  - _S140);
}


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_5)
{
    uint3 _S141 = value_5 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S141;
    v_1.x = v_1.x + _S141.y * _S141.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S142 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S142;
    v_1.x = v_1.x + _S142.y * _S142.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S143 = floor(position_0);
    float3 _S144 = position_0 - _S143;
    float3 _S145 = _S144 * _S144 * (float3(3.0)  - float3(2.0)  * _S144);
    uint3 _S146 = uint3(int3(_S143) + int3(int(1024)) );

#line 41
    uint corner_1 = 0U;

#line 41
    float result_2 = 0.0;


    for(;;)
    {

#line 44
        if(corner_1 < 8U)
        {
        }
        else
        {

#line 44
            break;
        }
        uint3 _S147 = uint3(corner_1 & 1U, (corner_1 >> 1U) & 1U, (corner_1 >> 2U) & 1U);

        float3 _S148 = mix(float3(1.0)  - _S145, _S145, float3(_S147));
        float result_3 = result_2 + float((hashPcg3d_0(_S146 + _S147).x) >> 8U) * 5.9604644775390625e-08 * _S148.x * _S148.y * _S148.z;

#line 44
        corner_1 = corner_1 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 146 "water_under.slang"
float3 climbing_0(float3 light_1, float below_0, KernelContext_0 thread* kernelContext_11)
{
    float _S149 = saturate(below_0 / max(kernelContext_11->water_0->underwater_0[int(2)].x, 1.0));
    return light_1 * float3(mix(0.34999999403953552, 1.0, _S149 * _S149 * (3.0 - 2.0 * _S149))) ;
}


#line 16 "water_shading.slang"
float3 tonemap_0(float3 radiance_0, KernelContext_0 thread* kernelContext_12)
{
    if((kernelContext_12->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_0 * float3(kernelContext_12->push_0->ambient_0.w) , float3(65504.0) );
    }

    return pow(saturate(radiance_0 / (float3(1.0)  + radiance_0)), float3(0.45454543828964233) );
}


#line 209 "water_under.slang"
struct MediumOutput_0
{
    float4 colour_0 [[color(0)]];
    float depth_1 [[depth(any)]];
};


#line 209
float3 worldAt_0(WaterParams_0 device* _S150, int _S151, float2 _S152, float _S153)
{

#line 209
    WaterParams_0 device* _S154 = _S150+_S151;

#line 75 "water_shading.slang"
    float4 _S155 = float4(_S152.x * 2.0 / _S154->viewport_0.x - 1.0, 1.0 - _S152.y * 2.0 / _S154->viewport_0.y, _S153, 1.0);



    return float3(dot(_S154->inverse0_0, _S155), dot(_S154->inverse1_0, _S155), dot(_S154->inverse2_0, _S155)) / float3(dot(_S154->inverse3_0, _S155)) ;
}


#line 79
float beginsUnder_0(WaterParams_0 device* _S156, int _S157, float2 _S158, float thread* _S159, KernelContext_0 thread* kernelContext_13)
{

#line 134 "water_under.slang"
    *_S159 = 1.0e+06;
    if((kernelContext_13->water_0->underwater_0[int(2)].z) > 0.5)
    {

#line 136
        return 1.0;
    }

#line 136
    float3 _S160 = worldAt_0(_S156, _S157, _S158, 1.0);

#line 136
    float _S161 = depthAtGlass_0(_S160, kernelContext_13);

#line 136
    float3 _S162 = worldAt_0(_S156, _S157, _S158 + float2(1.0, 0.0), 1.0);

#line 136
    float _S163 = depthAtGlass_0(_S162, kernelContext_13);

#line 136
    float3 _S164 = worldAt_0(_S156, _S157, _S158 + float2(0.0, 1.0), 1.0);

#line 136
    float _S165 = depthAtGlass_0(_S164, kernelContext_13);

#line 141
    float _S166 = _S161 / max(length(float2(_S163, _S165) - float2(_S161) ), 1.00000001168609742e-07);

#line 141
    *_S159 = _S166;
    return saturate(_S166 + 0.5);
}


#line 142
float3 waterLight_0(WaterParams_0 device* _S167, int _S168, float _S169, float3 _S170, float _S171, KernelContext_0 thread* kernelContext_14)
{

#line 142
    WaterParams_0 device* _S172 = _S167+_S168;

#line 170
    float3 _S173 = max(_S172->extinction_0.xyz, float3(0.00009999999747379) );
    float3 _S174 = kernelContext_14->water_0->underwater_0[int(1)].xyz;
    float3 _S175 = max(_S173 - _S174 * float3(_S170.y) , _S173 * float3(0.05000000074505806) );
    return _S172->inScatter_0.xyz * (kernelContext_14->push_0->ambient_0.xyz + kernelContext_14->sunHere_0 * float3(saturate(- kernelContext_14->push_0->light_0.y)) ) * exp(- _S174 * float3(max(_S169, 0.0)) ) * (_S173 / _S175) * (float3(1.0)  - exp(- _S175 * float3(_S171) ));
}


#line 173
CyFogAtPoint_0 fogTo_0(WaterParams_0 device* _S176, int _S177, float3 _S178, KernelContext_0 thread* kernelContext_15)
{

#line 173
    WaterParams_0 device* _S179 = _S176+_S177;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_0;
    (&clear_0)->transmittance_0 = float3(1.0) ;
    (&clear_0)->inScattering_0 = float3(0.0) ;
    if((_S179->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_0;
    }

#line 16
    CyFogAtPoint_0 _S180 = cyFogAt_0(_S178, kernelContext_15);

    thread CyFogAtPoint_0 air_0 = _S180;

#line 18
    float3 _S181 = untonemap_0((&air_0)->inScattering_0, kernelContext_15);
    (&air_0)->inScattering_0 = _S181;
    return air_0;
}


#line 20
float3 withoutAir_0(WaterParams_0 device* _S182, int _S183, float3 _S184, float3 _S185, KernelContext_0 thread* kernelContext_16)
{

#line 20
    CyFogAtPoint_0 _S186 = fogTo_0(_S182, _S183, _S185, kernelContext_16);

#line 39
    return max(_S184 - _S186.inScattering_0, float3(0.0) ) / max(_S186.transmittance_0, float3(0.01999999955296516) );
}


#line 39
float causticFocus_0(WaterParams_0 device* _S187, int _S188, float2 _S189, float _S190, float _S191)
{

#line 39
    WaterParams_0 device* _S192 = _S187+_S188;

#line 39
    float4 _S193 = _S192->caustic_0;

#line 134 "water_shading.slang"
    uint _S194 = min(uint(_S192->caustic_0.x), 16U);

#line 134
    uint index_7 = 0U;

#line 134
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 135
        if(index_7 < _S194)
        {
        }
        else
        {

#line 135
            break;
        }


        float _S195 = _S192->trains_0[index_7].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S195 * _S191 * 0.63661974668502808) * _S192->trains_0[index_7].w * _S195 * _S195 * cos(dot(_S192->trains_0[index_7].xy, _S189) * _S195 + _S192->phases_0[index_7 / 4U][index_7 % 4U]);

)cy_msl"
    R"cy_msl(#line 135
        index_7 = index_7 + 1U;

#line 135
        laplacian_0 = laplacian_1;

#line 135
    }

#line 144
    return min(1.0 / max(abs(1.0 + _S190 * _S192->surface_0.w * laplacian_0), 0.00009999999747379), _S193.y);
}


#line 144
float netOfLight_0(WaterParams_0 device* _S196, int _S197, float3 _S198, float _S199, float _S200)
{

#line 144
    WaterParams_0 device* _S201 = _S196+_S197;

#line 181 "water_under.slang"
    float2 _S202 = _S198.xz;

#line 181
    float2 _S203 = _S202 + _S201->opticalDetail_0.yz;
    float _S204 = _S201->surface_0.y;
    float3 _S205 = float3(_S203 * float2(0.55000001192092896) , _S204 * 0.15000000596046448);
    float3 _S206 = float3(_S203 * float2(0.17000000178813934)  + float2(5.0) , _S204 * 0.05999999865889549);

#line 184
    float2 _S207 = float2(0.5) ;

#line 184
    float _S208 = causticFocus_0(_S196, _S197, _S202 + (float2(1.10000002384185791)  * (float2(valueNoise_0(_S205), valueNoise_0(_S205 + float3(29.0) )) - _S207) + float2(3.20000004768371582)  * (float2(valueNoise_0(_S206), valueNoise_0(_S206 + float3(61.0) )) - _S207)), _S199, max(_S200, 0.11999999731779099 + 0.05999999865889549 * _S199));



    return _S208;
}


#line 188
float3 sunkenLight_0(WaterParams_0 device* _S209, int _S210, float3 _S211, float3 _S212, float _S213, float _S214, KernelContext_0 thread* kernelContext_17)
{

#line 188
    WaterParams_0 device* _S215 = _S209+_S210;

#line 188
    float3 _S216 = withoutAir_0(_S209, _S210, _S211, _S212, kernelContext_17);

#line 188
    float _S217 = depthOf_0(_S212, kernelContext_17);

#line 196
    float _S218 = max(_S217, 0.0);
    float3 _S219 = kernelContext_17->push_0->sun_1.xyz * float3(saturate(- kernelContext_17->push_0->light_0.y)) ;

    float _S220 = _S215->surface_0.z;

#line 199
    bool _S221;

#line 199
    if(_S220 > 0.0)
    {

#line 199
        _S221 = _S214 > 0.0;

#line 199
    }
    else
    {

#line 199
        _S221 = false;

#line 199
    }

#line 199
    float net_0;

#line 199
    if(_S221)
    {
        float3 _S222 = float3(1.0) ;

#line 201
        float _S223 = dot(_S219, _S222) / max(dot(_S219 + kernelContext_17->push_0->ambient_0.xyz, _S222), 9.99999997475242708e-07);

#line 201
        float _S224 = netOfLight_0(_S209, _S210, _S212, _S218, _S213);

        float _S225 = _S220 * _S223 * exp(- _S215->extinction_0.y * _S218) * (_S224 - 1.0);

#line 203
        float _S226 = sunReaches_0(_S212, kernelContext_17);

#line 203
        net_0 = 1.0 + _S225 * _S226 * _S214 * smoothstep(0.0, 0.15000000596046448, _S218);

#line 199
    }
    else
    {

#line 199
        net_0 = 1.0;

#line 199
    }

#line 206
    return _S216 * exp(- kernelContext_17->water_0->underwater_0[int(1)].xyz * float3(_S218) ) * float3(max(net_0, 0.0)) ;
}


#line 216
[[fragment]] MediumOutput_0 mediumFragment(float4 clip_0 [[position]], UnderWaterInputs_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 216
    thread KernelContext_0 kernelContext_18;

#line 216
    (&kernelContext_18)->water_0 = water_1;

#line 216
    (&kernelContext_18)->push_0 = push_1;

#line 216
    (&kernelContext_18)->cloudShadow_0 = cloudShadow_1;

#line 216
    WaterParams_0 device* _S227 = water_1->params_0;

#line 216
    WaterParams_0 device* _S228 = water_1->params_0+int(0);


    (&kernelContext_18)->surfaceLevel_0 = water_1->underwater_0[int(0)].z;
    float2 _S229 = clip_0.xy;
    int3 _S230 = int3(int2(_S229), int(0));

#line 221
    float _S231 = ((water_1->refractionDepth_0).read(vec<uint,2>(((_S230)).xy), uint(((_S230)).z)).x);

#line 221
    float3 _S232 = worldAt_0(water_1->params_0, int(0), _S229, max(_S231, 1.00000001168609742e-07));


    float3 _S233 = dfdx(_S232);
    float3 _S234 = dfdy(_S232);
    float3 _S235 = cross(_S233, _S234);
    float _S236 = smoothstep(0.20000000298023224, 0.69999998807907104, abs(_S235.y) / max(length(_S235), 9.99999971718068537e-10));

    thread float below_1;

#line 229
    float _S237 = beginsUnder_0(_S227, int(0), _S229, &below_1, &kernelContext_18);

    if(_S237 <= 0.0)
    {

#line 232
        discard_fragment();

#line 231
    }

#line 231
    float3 _S238 = sunAbout_0(&kernelContext_18);

    (&kernelContext_18)->sunHere_0 = _S238;
    float _S239 = length(_S232);
    float3 _S240 = _S232 / float3(_S239) ;

#line 235
    float _S241 = depthOf_0(float3(0.0) , &kernelContext_18);
    float _S242 = max(_S241, 0.0);

    float _S243 = _S240.y - dot(water_1->underwater_0[int(0)].xy, _S240.xz);
    bool _S244 = _S243 > 0.00009999999747379;

#line 239
    float _S245;

#line 239
    if(_S244)
    {

#line 239
        _S245 = _S242 / _S243 + 0.05000000074505806;

#line 239
    }
    else
    {

#line 239
        _S245 = 1.0e+05;

#line 239
    }

#line 239
    float _S246 = min(_S239, _S245);

#line 239
    float3 _S247 = waterLight_0(_S227, int(0), _S242, _S240, _S246, &kernelContext_18);

    float3 _S248 = exp(- _S228->extinction_0.xyz * float3(_S246) );

#line 241
    bool _S249;
    if(_S231 > 0.0)
    {

#line 242
        _S249 = any(_S248 >= (float3(0.00050000002374873) ));

#line 242
    }
    else
    {

#line 242
        _S249 = false;

#line 242
    }

#line 242
    float3 light_2;

#line 242
    if(_S249)
    {

#line 242
        float3 _S250 = untonemap_0((((&kernelContext_18)->water_0->refraction_0).read(vec<uint,2>(((_S230)).xy), uint(((_S230)).z))).xyz, &kernelContext_18);

#line 242
        float3 _S251 = sunkenLight_0(_S227, int(0), _S250, _S232, max(length(_S233.xz), length(_S234.xz)), _S236, &kernelContext_18);

#line 242
        light_2 = _S247 + _S251 * _S248;

#line 242
    }
    else
    {



        if(_S244)
        {

#line 248
            _S249 = _S246 < 1.0;

#line 248
        }
        else
        {

#line 248
            _S249 = false;

#line 248
        }

#line 248
        if(_S249)
        {

#line 248
            float3 _S252 = untonemap_0((((&kernelContext_18)->water_0->refraction_0).read(vec<uint,2>(((_S230)).xy), uint(((_S230)).z))).xyz, &kernelContext_18);

#line 248
            light_2 = _S247 + _S252 * _S248;

#line 248
        }
        else
        {

#line 248
            light_2 = _S247;

#line 248
        }

#line 242
    }

#line 253
    thread MediumOutput_0 output_0;

)cy_msl"
    R"cy_msl(#line 253
    float3 _S253 = climbing_0(light_2, below_1, &kernelContext_18);

#line 253
    float3 _S254 = tonemap_0(_S253, &kernelContext_18);
    (&output_0)->colour_0 = float4(_S254, _S237);
    (&output_0)->depth_1 = _S231;
    return output_0;
}

)cy_msl";

}  // namespace cy::sample::world
