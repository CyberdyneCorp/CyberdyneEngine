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

/// body_vertex.metal, 1560 bytes.
inline constexpr char kBodyVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 3268 "core.meta.slang"
struct bodyVertex_Result_0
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


#line 58 "water_body.slang"
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_1;
    float3 color_1;
};


#line 453 "core"
[[vertex]] bodyVertex_Result_0 bodyVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 72 "water_body.slang"
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_1 = float3(0.0, 1.0, 0.0);

    (&output_0)->color_1 = float3(0.01999999955296516, 0.0, 0.0);

#line 79
    thread bodyVertex_Result_0 _S3;

#line 79
    (&_S3)->clip_0 = output_0.clip_1;

#line 79
    (&_S3)->world_0 = output_0.world_1;

#line 79
    (&_S3)->normal_0 = output_0.normal_1;

#line 79
    (&_S3)->color_0 = output_0.color_1;

#line 79
    return _S3;
}

)cy_msl";

/// lake_fragment.metal, 89448 bytes.
inline const auto kLakeFragmentMsl = join_msl(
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


#line 330 "water_body.slang"
struct WaterBodySurface_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> fog_0;
    WaterParams_0 device* params_0;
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


#line 49 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct WaterCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
};


#line 49
struct KernelContext_0
{
    WaterBodySurface_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
};


#line 85 "water_body.slang"
float4 BodyFog_texel_0(int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

#line 85
    int3 _S1 = int3(coordinate_0, int(0));

#line 85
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


#line 85 "water_body.slang"
float4 BodyFog_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

#line 85
    int3 _S16 = int3(coordinate_1, int(0));

#line 85
    return ((kernelContext_2->water_0->fog_0).read(vec<uint,2>(((_S16)).xy), uint(((_S16)).z)));
}


#line 76 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyFogPlane_1(float4 shape_1, uint slice_1, float2 texel_1, uint which_1, KernelContext_0 thread* kernelContext_3)
{

    float _S17 = shape_1.x;

#line 79
    uint width_1 = uint(_S17);
    float _S18 = shape_1.y;

#line 80
    uint height_1 = uint(_S18);
    float2 clamped_1 = clamp(texel_1, float2(0.0) , float2(_S17 - 1.0, _S18 - 1.0));
    float _S19 = clamped_1.x;

#line 82
    uint x0_1 = uint(_S19);
    float _S20 = clamped_1.y;

#line 83
    uint y0_1 = uint(_S20);
    uint _S21 = min(x0_1 + 1U, width_1 - 1U);

    float tx_1 = _S19 - float(x0_1);
    float ty_1 = _S20 - float(y0_1);
    int column_1 = int(which_1 * width_1);
    uint _S22 = 1U + slice_1 * height_1;

#line 89
    int row0_2 = int(_S22 + y0_1);
    int row1_2 = int(_S22 + min(y0_1 + 1U, height_1 - 1U));
    int _S23 = column_1 + int(x0_1);

#line 91
    float4 _S24 = BodyFog_texel_1(int2(_S23, row0_2), kernelContext_3);

#line 91
    float3 _S25 = _S24.xyz;
    int _S26 = column_1 + int(_S21);

#line 92
    float4 _S27 = BodyFog_texel_1(int2(_S26, row0_2), kernelContext_3);

#line 91
    float3 bottom_1 = cyFogLerp_0(_S25, _S27.xyz, tx_1);

#line 91
    float4 _S28 = BodyFog_texel_1(int2(_S23, row1_2), kernelContext_3);

    float3 _S29 = _S28.xyz;

#line 93
    float4 _S30 = BodyFog_texel_1(int2(_S26, row1_2), kernelContext_3);

    return cyFogLerp_0(bottom_1, cyFogLerp_0(_S29, _S30.xyz, tx_1), ty_1);
}


#line 621 "water_shading.slang"
struct WaterFoam_0
{
    float base_0;
    float total_0;
    float filmColumn_0;
};


#line 714
float3 foamRadiance_0(const WaterFoam_0 thread* foam_0, float3 direct_0, float lambert_0, KernelContext_0 thread* kernelContext_4)
{
    float3 radiance_0 = float3(0.89999997615814209)  * (kernelContext_4->push_0->ambient_0.xyz + direct_0 * float3(lambert_0) );

#line 724
    return mix(radiance_0, mix(radiance_0, float3(dot(radiance_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((foam_0->total_0 - foam_0->base_0) / max(foam_0->total_0, 0.00009999999747379))) );
}


#line 48 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
struct CyFogAtPoint_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 85 "water_body.slang"
float4 BodyFog_texel_2(int2 coordinate_2, KernelContext_0 thread* kernelContext_5)
{

#line 85
    int3 _S31 = int3(coordinate_2, int(0));

#line 85
    return ((kernelContext_5->water_0->fog_0).read(vec<uint,2>(((_S31)).xy), uint(((_S31)).z)));
}


#line 70 "../../../src/rendering/shaders/cy/volumetric_fog.slang"
float cyFogSliceDepth_0(float4 shape_2, float4 planes_0, float slice_2)
{
    float _S32 = shape_2.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_2 + 1.0, _S32) / _S32, max(shape_2.w, 1.0)));
}


#line 100
CyFogAtPoint_0 cyFogAt_0(float3 relativePosition_0, KernelContext_0 thread* kernelContext_6)
{
    thread CyFogAtPoint_0 result_0;
    float3 _S33 = float3(1.0) ;

#line 103
    (&result_0)->transmittance_0 = _S33;
    float3 _S34 = float3(0.0) ;

#line 104
    (&result_0)->inScattering_0 = _S34;

#line 104
    float4 _S35 = BodyFog_texel_2(int2(int(0), int(0)), kernelContext_6);

#line 104
    float4 _S36 = BodyFog_texel_2(int2(int(1), int(0)), kernelContext_6);

#line 104
    float4 _S37 = BodyFog_texel_2(int2(int(2), int(0)), kernelContext_6);

#line 104
    float4 _S38 = BodyFog_texel_2(int2(int(3), int(0)), kernelContext_6);

#line 104
    float4 _S39 = BodyFog_texel_2(int2(int(4), int(0)), kernelContext_6);

#line 104
    float4 _S40 = BodyFog_texel_2(int2(int(5), int(0)), kernelContext_6);

#line 111
    float3 offset_0 = relativePosition_0 - _S40.xyz;
    float depth_0 = dot(offset_0, _S35.xyz);

)cy_msl",
    R"cy_msl(#line 112
    bool _S41;
    if((_S35.w) < 0.5)
    {

#line 113
        _S41 = true;

#line 113
    }
    else
    {

#line 113
        _S41 = depth_0 <= 0.0;

#line 113
    }

#line 113
    if(_S41)
    {
        return result_0;
    }



    float2 texel_2 = float2((dot(offset_0, _S36.xyz) / (depth_0 * _S36.w) * 0.5 + 0.5) * _S38.x - 0.5, (dot(offset_0, _S37.xyz) / (depth_0 * _S37.w) * 0.5 + 0.5) * _S38.y - 0.5);



    float _S42 = _S38.z;

#line 124
    uint last_0 = uint(_S42) - 1U;
    float first_0 = cyFogSliceDepth_0(_S38, _S39, 0.0);



    float _S43 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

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
        float _S44 = _S39.x;


        uint _S45 = min(uint(max(pow(saturate((depth_0 - _S44) / max(_S39.y - _S44, 9.99999997475242708e-07)), 1.0 / max(_S38.w, 1.0)) * _S42 - 1.0, 0.0)), last_0);

#line 135
        float3 _S46 = cyFogPlane_0(_S38, _S45, texel_2, 0U, kernelContext_6);

#line 135
        float3 _S47 = cyFogPlane_0(_S38, _S45, texel_2, 1U, kernelContext_6);


        uint _S48 = _S45 + 1U;

#line 138
        uint _S49 = min(_S48, last_0);
        float nearEdge_0 = cyFogSliceDepth_0(_S38, _S39, float(_S45));
        float farEdge_0 = cyFogSliceDepth_0(_S38, _S39, float(_S48));
        if(_S45 == last_0)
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
        farSlice_0 = _S49;

#line 141
        nearT_0 = _S46;

#line 141
        nearS_0 = _S47;

#line 130
    }
    else
    {

#line 130
        farSlice_0 = 0U;

#line 130
        nearT_0 = _S33;

#line 130
        fraction_0 = _S43;

#line 130
        nearS_0 = _S34;

#line 130
    }

#line 130
    float3 _S50 = cyFogPlane_0(_S38, farSlice_0, texel_2, 0U, kernelContext_6);

#line 130
    float3 _S51 = cyFogPlane_0(_S38, farSlice_0, texel_2, 1U, kernelContext_6);

#line 145
    (&result_0)->transmittance_0 = cyFogLerp_0(nearT_0, _S50, fraction_0);
    (&result_0)->inScattering_0 = cyFogLerp_0(nearS_0, _S51, fraction_0);
    return result_0;
}


#line 100
CyFogAtPoint_0 cyFogAt_1(float3 relativePosition_1, KernelContext_0 thread* kernelContext_7)
{
    thread CyFogAtPoint_0 result_1;
    float3 _S52 = float3(1.0) ;

#line 103
    (&result_1)->transmittance_0 = _S52;
    float3 _S53 = float3(0.0) ;

#line 104
    (&result_1)->inScattering_0 = _S53;

#line 104
    float4 _S54 = BodyFog_texel_0(int2(int(0), int(0)), kernelContext_7);

#line 104
    float4 _S55 = BodyFog_texel_0(int2(int(1), int(0)), kernelContext_7);

#line 104
    float4 _S56 = BodyFog_texel_0(int2(int(2), int(0)), kernelContext_7);

#line 104
    float4 _S57 = BodyFog_texel_0(int2(int(3), int(0)), kernelContext_7);

#line 104
    float4 _S58 = BodyFog_texel_0(int2(int(4), int(0)), kernelContext_7);

#line 104
    float4 _S59 = BodyFog_texel_0(int2(int(5), int(0)), kernelContext_7);

#line 111
    float3 offset_1 = relativePosition_1 - _S59.xyz;
    float depth_1 = dot(offset_1, _S54.xyz);

#line 112
    bool _S60;
    if((_S54.w) < 0.5)
    {

#line 113
        _S60 = true;

#line 113
    }
    else
    {

#line 113
        _S60 = depth_1 <= 0.0;

#line 113
    }

#line 113
    if(_S60)
    {
        return result_1;
    }



    float2 texel_3 = float2((dot(offset_1, _S55.xyz) / (depth_1 * _S55.w) * 0.5 + 0.5) * _S57.x - 0.5, (dot(offset_1, _S56.xyz) / (depth_1 * _S56.w) * 0.5 + 0.5) * _S57.y - 0.5);



    float _S61 = _S57.z;

#line 124
    uint last_1 = uint(_S61) - 1U;
    float first_1 = cyFogSliceDepth_0(_S57, _S58, 0.0);



    float _S62 = saturate(depth_1 / max(first_1, 9.99999997475242708e-07));

#line 129
    float fraction_1;

#line 129
    uint farSlice_1;

#line 129
    float3 nearT_1;

#line 129
    float3 nearS_1;
    if(depth_1 > first_1)
    {
        float _S63 = _S58.x;


        uint _S64 = min(uint(max(pow(saturate((depth_1 - _S63) / max(_S58.y - _S63, 9.99999997475242708e-07)), 1.0 / max(_S57.w, 1.0)) * _S61 - 1.0, 0.0)), last_1);

#line 135
        float3 _S65 = cyFogPlane_1(_S57, _S64, texel_3, 0U, kernelContext_7);

#line 135
        float3 _S66 = cyFogPlane_1(_S57, _S64, texel_3, 1U, kernelContext_7);


        uint _S67 = _S64 + 1U;

#line 138
        uint _S68 = min(_S67, last_1);
        float nearEdge_1 = cyFogSliceDepth_0(_S57, _S58, float(_S64));
        float farEdge_1 = cyFogSliceDepth_0(_S57, _S58, float(_S67));
        if(_S64 == last_1)
        {

#line 141
            fraction_1 = 1.0;

#line 141
        }
        else
        {

#line 141
            fraction_1 = saturate((depth_1 - nearEdge_1) / max(farEdge_1 - nearEdge_1, 9.99999997475242708e-07));

#line 141
        }

#line 141
        farSlice_1 = _S68;

#line 141
        nearT_1 = _S65;

#line 141
        nearS_1 = _S66;

#line 130
    }
    else
    {

#line 130
        farSlice_1 = 0U;

#line 130
        nearT_1 = _S52;

#line 130
        fraction_1 = _S62;

#line 130
        nearS_1 = _S53;

#line 130
    }

#line 130
    float3 _S69 = cyFogPlane_1(_S57, farSlice_1, texel_3, 0U, kernelContext_7);

#line 130
    float3 _S70 = cyFogPlane_1(_S57, farSlice_1, texel_3, 1U, kernelContext_7);

#line 145
    (&result_1)->transmittance_0 = cyFogLerp_0(nearT_1, _S69, fraction_1);
    (&result_1)->inScattering_0 = cyFogLerp_0(nearS_1, _S70, fraction_1);
    return result_1;
}


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S71 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

)cy_msl",
    R"cy_msl(#line 17
    thread uint3 v_0 = _S71;
    v_0.x = v_0.x + _S71.y * _S71.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    uint3 _S72 = v_0 ^ (v_0 >> (uint3(16U) ));

#line 21
    v_0 = _S72;
    v_0.x = v_0.x + _S72.y * _S72.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    return v_0;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S73 = floor(position_0);
    float3 _S74 = position_0 - _S73;
    float3 _S75 = _S74 * _S74 * (float3(3.0)  - float3(2.0)  * _S74);
    uint3 _S76 = uint3(int3(_S73) + int3(int(1024)) );

#line 41
    uint corner_0 = 0U;

#line 41
    float result_2 = 0.0;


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
        uint3 _S77 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S78 = mix(float3(1.0)  - _S75, _S75, float3(_S77));
        float result_3 = result_2 + float((hashPcg3d_0(_S76 + _S77).x) >> 8U) * 5.9604644775390625e-08 * _S78.x * _S78.y * _S78.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 148 "../../../src/rendering/shaders/cy/field.slang"
bool cyFieldIsImage_0(uint device* image_words_0)
{

#line 148
    bool _S79;

    if(image_words_0[int(0)] == 1129924164U)
    {

#line 150
        _S79 = image_words_0[int(1)] == 1U;

#line 150
    }
    else
    {

#line 150
        _S79 = false;

#line 150
    }

#line 150
    return _S79;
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
    uint index_0 = 0U;
    for(;;)
    {

#line 167
        if(index_0 < 4U)
        {
        }
        else
        {

#line 167
            break;
        }
        (&header_0)->defaults_0[index_0] = (as_type<float>((image_words_1[9U + index_0])));

#line 167
        index_0 = index_0 + 1U;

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
    int _S80 = value_2 % divisor_0;

#line 315
    bool _S81;

#line 315
    if(_S80 != int(0))
    {

#line 315
        _S81 = (value_2 < int(0)) != (divisor_0 < int(0));

#line 315
    }
    else
    {

#line 315
        _S81 = false;

#line 315
    }

#line 315
    int _S82;

#line 315
    if(_S81)
    {

#line 315
        _S82 = quotient_0 - int(1);

#line 315
    }
    else
    {

#line 315
        _S82 = quotient_0;

#line 315
    }

#line 315
    return _S82;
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
        uint base_1 = 16U + middle_0 * 4U;
        uint entryLayer_0 = image_words_2[base_1];
        int entryX_0 = (as_type<int>((image_words_2[base_1 + 1U])));
        int entryZ_0 = (as_type<int>((image_words_2[base_1 + 2U])));

#line 292
        bool _S83;
        if(entryLayer_0 < layer_0)
        {

#line 293
            _S83 = true;

#line 293
        }
        else
        {

#line 293
            if(entryLayer_0 == layer_0)
            {

#line 293
                _S83 = entryZ_0 < tileZ_0;

#line 293
            }
            else
            {

#line 293
                _S83 = false;

#line 293
            }

#line 293
        }

#line 293
        bool before_0;

#line 293
        bool _S84;

#line 293
        if(_S83)
        {

#line 293
            before_0 = true;

)cy_msl",
    R"cy_msl(#line 293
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
                _S84 = entryX_0 < tileX_0;

#line 294
            }
            else
            {

#line 294
                _S84 = false;

#line 294
            }

#line 294
            before_0 = _S84;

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
            _S84 = entryZ_0 == tileZ_0;

#line 300
        }
        else
        {

#line 300
            _S84 = false;

#line 300
        }

#line 300
        bool _S85;

#line 300
        if(_S84)
        {

#line 300
            _S85 = entryX_0 == tileX_0;

#line 300
        }
        else
        {

#line 300
            _S85 = false;

#line 300
        }

#line 300
        if(_S85)
        {
            *payloadWords_0 = image_words_2[base_1 + 3U];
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
    bool _S86 = (header_2->interpolation_0) == 1U;

#line 368
    (&lattice_0)->linear_0 = _S86;
    if(_S86)
    {

#line 376
        float u_0 = x_0 / header_2->cellMetres_0 - 0.5;
        float w_0 = z_0 / header_2->cellMetres_0 - 0.5;
        int _S87 = cyFieldIfloor_0(u_0);

#line 378
        (&lattice_0)->i0_0 = _S87;
        int _S88 = cyFieldIfloor_0(w_0);

#line 379
        (&lattice_0)->k0_0 = _S88;
        (&lattice_0)->fx_0 = u_0 - float(_S87);
        (&lattice_0)->fz_0 = w_0 - float(_S88);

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
    bool _S89;
    if((&lattice_0)->linear_0)
    {

#line 390
        _S89 = (header_2->verticalCells_0) > 1U;

#line 390
    }
    else
    {

#line 390
        _S89 = false;

#line 390
    }

#line 390
    if(_S89)
    {
        float v_1 = vertical_0 - 0.5;
        int _S90 = cyFieldIfloor_0(v_1);

#line 393
        (&lattice_0)->j0_0 = _S90;
        (&lattice_0)->fy_0 = v_1 - float(_S90);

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
    bool _S91;

    if(encoding_1 == 2U)
    {

#line 183
        _S91 = true;

#line 183
    }
    else
    {

#line 183
        _S91 = encoding_1 == 4U;

#line 183
    }

#line 183
    if(_S91)
    {
        return 2U;
    }
    if(encoding_1 == 1U)
    {

#line 187
        _S91 = true;

#line 187
    }
    else
    {

#line 187
        _S91 = encoding_1 == 3U;

#line 187
    }

#line 187
    if(_S91)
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
    uint _S92 = byteOffset_0 >> 2U;
    return (image_words_3[_S92] >> shift_0) | (image_words_3[_S92 + 1U] << (32U - shift_0));
}


)cy_msl",
    R"cy_msl(#line 203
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
    uint _S93 = header_3->encoding_0;
    uint _S94 = cyFieldEncodingStride_0(header_3->encoding_0);

#line 234
    float _S95 = header_3->rangeMin_0;
    float _S96 = header_3->rangeMax_0 - header_3->rangeMin_0;

#line 235
    uint index_1 = 0U;
    for(;;)
    {

#line 236
        if(index_1 < (header_3->components_0))
        {
        }
        else
        {

#line 236
            break;
        }
        uint offset_2 = byteOffset_3 + index_1 * _S94;

#line 238
        float value_4;

#line 249
        if(_S93 == 0U)
        {

#line 249
            value_4 = (as_type<float>((cyFieldLoadU32_0(image_words_6, offset_2))));

#line 249
        }
        else
        {

            if(_S93 == 1U)
            {

#line 253
                value_4 = _S95 + float(cyFieldLoadByte_0(image_words_6, offset_2)) / 255.0 * _S96;

#line 253
            }
            else
            {

                if(_S93 == 2U)
                {

#line 257
                    value_4 = _S95 + float(cyFieldLoadU16_0(image_words_6, offset_2)) / 65535.0 * _S96;

#line 257
                }
                else
                {

#line 265
                    if(_S93 == 3U)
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
        out_0[index_1] = value_4;

#line 236
        index_1 = index_1 + 1U;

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
    uint _S97 = centre_0->payload_0;

#line 421
    int _S98 = centre_0->x_1;

#line 421
    bool _S99;

    if(tileX_1 != (centre_0->x_1))
    {

#line 423
        _S99 = true;

#line 423
    }
    else
    {

#line 423
        _S99 = tileZ_1 != (centre_0->z_1);

#line 423
    }

#line 423
    int tileX_2;

#line 423
    int tileZ_2;

#line 423
    uint payload_1;

#line 423
    if(_S99)
    {
        thread uint found_0 = 0U;

#line 425
        bool _S100 = cyFieldFindEntry_0(image_words_7, header_4, centre_0->layer_1, tileX_1, tileZ_1, &found_0);
        if(_S100)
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
            tileX_2 = _S98;

#line 426
            tileZ_2 = centre_0->z_1;

#line 426
            payload_1 = _S97;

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
        payload_1 = _S97;

#line 423
    }

#line 423
    float4 _S101 = cyFieldDecodePoint_0(image_words_7, header_4, payload_1 * 4U + (uint(j_0) * 16U * 16U + uint(cyFieldClampI32_0(gk_0 - tileZ_2 * int(16), int(0), int(15))) * 16U + uint(cyFieldClampI32_0(gi_0 - tileX_2 * int(16), int(0), int(15)))) * (cyFieldEncodingStride_0(header_4->encoding_0) * header_4->components_0));

#line 442
    return _S101;
}


#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S102;

    if(dy_0 == 0U)
    {

#line 344
        _S102 = 1.0 - fy_1;

#line 344
    }
    else
    {

#line 344
        _S102 = fy_1;

#line 344
    }

#line 344
    return _S102;
}


#line 446
bool cyFieldSampleLayer_0(uint device* image_words_8, const CyFieldHeader_0 thread* header_5, uint layer_2, float x_2, float y_1, float z_2, float4 thread* result_4)
{

    float4 _S103 = float4(0.0, 0.0, 0.0, 0.0);

#line 449
    *result_4 = _S103;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_1 = layer_2;
    int _S104 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_2 / header_5->cellMetres_0), int(16));

#line 453
    (&centre_1)->x_1 = _S104;
    int _S105 = cyFieldFloorDiv_0(cyFieldIfloor_0(z_2 / header_5->cellMetres_0), int(16));

#line 454
    (&centre_1)->z_1 = _S105;
    (&centre_1)->payload_0 = 0U;
    thread uint payload_2 = 0U;

#line 456
    bool _S106 = cyFieldFindEntry_0(image_words_8, header_5, layer_2, _S104, _S105, &payload_2);
    if(!_S106)
    {
        return false;
    }
    (&centre_1)->payload_0 = payload_2;

)cy_msl",
    R"cy_msl(#line 461
    CyFieldLattice_0 _S107 = cyFieldLattice_0(header_5, x_2, y_1, z_2);


    if(!_S107.linear_0)
    {

#line 464
        thread CyFieldTile_0 _S108 = centre_1;

#line 464
        float4 _S109 = cyFieldReadPoint_0(image_words_8, header_5, &_S108, _S107.i0_0, _S107.k0_0, _S107.j0_0);

        *result_4 = _S109;
        return true;
    }

    thread float4 accumulated_0 = _S103;

#line 470
    uint _S110;
    if((header_5->verticalCells_0) > 1U)
    {

#line 471
        _S110 = 2U;

#line 471
    }
    else
    {

#line 471
        _S110 = 1U;

#line 471
    }

#line 471
    uint dy_1 = 0U;


    for(;;)
    {

#line 474
        if(dy_1 < _S110)
        {
        }
        else
        {

#line 474
            break;
        }
        float _S111 = cyFieldVerticalWeight_0(_S110, dy_1, _S107.fy_0);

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
            float _S112;

            if(dz_0 == 0U)
            {

#line 479
                _S112 = 1.0 - _S107.fz_0;

#line 479
            }
            else
            {

#line 479
                _S112 = _S107.fz_0;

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
                    wx_0 = 1.0 - _S107.fx_0;

#line 482
                }
                else
                {

#line 482
                    wx_0 = _S107.fx_0;

#line 482
                }

                int _S113 = _S107.i0_0 + int(dx_0);

#line 484
                int _S114 = _S107.k0_0 + int(dz_0);
                int _S115 = _S107.j0_0 + int(dy_1);

#line 485
                thread CyFieldTile_0 _S116 = centre_1;

#line 485
                float4 _S117 = cyFieldReadPoint_0(image_words_8, header_5, &_S116, _S113, _S114, _S115);
                float _S118 = wx_0 * _S112 * _S111;

#line 486
                uint index_2 = 0U;
                for(;;)
                {

#line 487
                    if(index_2 < (header_5->components_0))
                    {
                    }
                    else
                    {

#line 487
                        break;
                    }
                    accumulated_0[index_2] = accumulated_0[index_2] + _S117[index_2] * _S118;

#line 487
                    index_2 = index_2 + 1U;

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
    *result_4 = accumulated_0;
    return true;
}


float4 cyFieldCombine_0(uint rule_1, float4 base_2, float4 delta_0, uint components_1)
{
    thread float4 out_1 = base_2;

#line 501
    uint index_3 = 0U;
    for(;;)
    {

#line 502
        if(index_3 < components_1)
        {
        }
        else
        {

#line 502
            break;
        }

#line 502
        uint _S119 = index_3;

#line 502
        uint _S120 = index_3;



        if(rule_1 == 0U)
        {
            out_1[index_3] = delta_0[_S120];

#line 506
        }
        else
        {

            if(rule_1 == 1U)
            {
                out_1[index_3] = base_2[_S119] + delta_0[_S120];

#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_3] = base_2[_S119] * delta_0[_S120];

#line 514
                }
                else
                {

#line 514
                    float _S121;



                    if(rule_1 == 3U)
                    {
                        if((base_2[_S119]) > (delta_0[_S120]))
                        {

#line 520
                            _S121 = base_2[_S119];

#line 520
                        }
                        else
                        {

#line 520
                            _S121 = delta_0[_S120];

#line 520
                        }

#line 520
                        out_1[index_3] = _S121;

#line 518
                    }
                    else
                    {

                        if(rule_1 == 4U)
                        {
                            if((base_2[_S119]) < (delta_0[_S120]))
                            {

#line 524
                                _S121 = base_2[_S119];

#line 524
                            }
                            else
                            {

#line 524
                                _S121 = delta_0[_S120];

#line 524
                            }

#line 524
                            out_1[index_3] = _S121;

#line 522
                        }

)cy_msl",
    R"cy_msl(#line 518
                    }

#line 514
                }

#line 510
            }

#line 506
        }

#line 502
        index_3 = index_3 + 1U;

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
    float4 _S122 = float4(0.0, 0.0, 0.0, 0.0);

#line 537
    (&answer_0)->value_5 = _S122;
    (&answer_0)->resolved_0 = false;
    if(!cyFieldIsImage_0(image_words_9))
    {
        return answer_0;
    }

#line 541
    CyFieldHeader_0 _S123 = cyFieldReadHeader_0(image_words_9);

#line 541
    uint index_4 = 0U;


    for(;;)
    {

#line 544
        if(index_4 < 4U)
        {
        }
        else
        {

#line 544
            break;
        }
        (&answer_0)->value_5[index_4] = _S123.defaults_0[index_4];

#line 544
        index_4 = index_4 + 1U;

#line 544
    }

#line 549
    thread float4 base_3 = _S122;
    thread float4 delta_1 = _S122;

#line 550
    thread CyFieldHeader_0 _S124 = _S123;

#line 550
    bool _S125 = cyFieldSampleLayer_0(image_words_9, &_S124, 0U, x_3, y_2, z_3, &base_3);

#line 550
    thread CyFieldHeader_0 _S126 = _S123;

#line 550
    bool _S127 = cyFieldSampleLayer_0(image_words_9, &_S126, 1U, x_3, y_2, z_3, &delta_1);


    bool _S128 = !_S125;

#line 553
    bool _S129;

#line 553
    if(_S128)
    {

#line 553
        _S129 = !_S127;

#line 553
    }
    else
    {

#line 553
        _S129 = false;

#line 553
    }

#line 553
    if(_S129)
    {
        return answer_0;
    }
    (&answer_0)->resolved_0 = true;
    if(_S128)
    {

#line 558
        index_4 = 0U;

        for(;;)
        {

#line 560
            if(index_4 < 4U)
            {
            }
            else
            {

#line 560
                break;
            }
            base_3[index_4] = _S123.defaults_0[index_4];

#line 560
            index_4 = index_4 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S127)
    {
        (&answer_0)->value_5 = base_3;
        return answer_0;
    }
    (&answer_0)->value_5 = cyFieldCombine_0(_S123.rule_0, base_3, delta_1, _S123.components_0);
    return answer_0;
}


#line 35 "../../../src/rendering/shaders/cy/cloud_shadow.slang"
float cyCloudShadowAtImage_0(uint device* image_words_10, float x_4, float y_3, float z_4)
{

#line 35
    CyFieldSample_0 _S130 = cyFieldSample_0(image_words_10, x_4, y_3, z_4);

#line 41
    return saturate(_S130.value_5.x);
}


#line 38 "water_shading.slang"
float sunThroughClouds_0(float3 world_0, KernelContext_0 thread* kernelContext_8)
{
    float4 placement_1 = kernelContext_8->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 43
    float _S131 = cyCloudShadowAtImage_0(kernelContext_8->cloudShadow_0->field_0, world_0.x + placement_1.x, world_0.y, world_0.z + placement_1.y);



    return _S131;
}


#line 28
float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_9)
{
    if((kernelContext_9->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_9->push_0->ambient_0.w) ;
    }
    float3 _S132 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S132 / (float3(1.0)  - _S132);
}


#line 28
float3 untonemap_1(float3 display_1, KernelContext_0 thread* kernelContext_10)
{
    if((kernelContext_10->push_0->ambient_0.w) > 0.0)
    {
        return display_1 / float3(kernelContext_10->push_0->ambient_0.w) ;
    }
    float3 _S133 = min(pow(saturate(display_1), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S133 / (float3(1.0)  - _S133);
}


#line 313
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S134 = roughness_0 * roughness_0;

    float _S135 = _S134 / max(_S134, 1.0 - (1.0 - _S134) * normalDotHalf_0 * normalDotHalf_0);
    return _S135 * _S135;
}


#line 149
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 579
float bubbleHoles_0(float2 p_0, float openness_0)
{
    float2 _S136 = floor(p_0);

#line 581
    float hole_0 = 0.0;

#line 581
    int y_4 = int(-1);

    for(;;)
    {

#line 583
        if(y_4 <= int(1))
        {
        }
        else
        {

#line 583
            break;
        }

#line 583
        int x_5 = int(-1);

        for(;;)
        {

#line 585
            if(x_5 <= int(1))
            {
            }
            else
            {

#line 585
                break;
            }
            float2 _S137 = _S136 + float2(float(x_5), float(y_4));

            float3 _S138 = float3((hashPcg3d_0(uint3(int3(int2(_S137) + int2(int(4096)) , int(7))))) >> (uint3(8U) )) * float3(5.9604644775390625e-08) ;

            float _S139 = openness_0 * (0.34999999403953552 + 0.44999998807907104 * _S138.z);
            float _S140 = max(hole_0, 1.0 - smoothstep(0.55000001192092896 * _S139, _S139, length(p_0 - (_S137 + float2(0.15000000596046448)  + float2(0.69999998807907104)  * _S138.xy))));

#line 585
            int x_6 = x_5 + int(1);

#line 585
            hole_0 = _S140;

#line 585
            x_5 = x_6;

#line 585
        }

#line 583
        y_4 = y_4 + int(1);

#line 583
    }

#line 595
    return hole_0;
}

)cy_msl",
    R"cy_msl(
#line 602
float foamLace_0(float2 xz_1, float seconds_1, float pixelMetres_0)
{
    float3 _S141 = float3(xz_1 * float2(0.89999997615814209) , seconds_1 * 0.05000000074505806);
    float2 _S142 = float2(valueNoise_0(_S141), valueNoise_0(_S141 + float3(31.0) )) - float2(0.5) ;
    float _S143 = smoothstep(0.15000000596046448, 0.85000002384185791, valueNoise_0(float3(xz_1 * float2(0.44999998807907104)  + float2(57.0) , seconds_1 * 0.03999999910593033)));

    array<float, int(2)> _S144 = { 0.2199999988079071, 0.75 };

#line 608
    uint i_0 = 0U;

#line 608
    float lace_0 = 1.0;
    for(;;)
    {

#line 609
        if(i_0 < 2U)
        {
        }
        else
        {

#line 609
            break;
        }
        float2 _S145 = float2(0.10999999940395355, -0.07000000029802322) * float2(seconds_1) ;

#line 611
        float _S146;

#line 611
        if(i_0 == 0U)
        {

#line 611
            _S146 = 1.0;

#line 611
        }
        else
        {

#line 611
            _S146 = 0.60000002384185791;

#line 611
        }



        float lace_1 = lace_0 * mix(0.60000002384185791, 1.0 - bubbleHoles_0((xz_1 + _S142 * float2((0.80000001192092896 * _S144[i_0])) ) / float2(_S144[i_0])  + _S145 * float2(_S146)  + float2((float(i_0) * 17.29999923706054688)) , mix(0.55000001192092896, 1.14999997615814209, _S143)), 1.0 - smoothstep(0.18000000715255737, 0.40000000596046448, pixelMetres_0 / _S144[i_0]));

#line 609
        i_0 = i_0 + 1U;

#line 609
        lace_0 = lace_1;

#line 609
    }

#line 617
    return lace_0;
}


#line 111 "swash_coverage.slang"
float lacedFoam_0(float foam_1, float lace_2)
{



    return saturate(foam_1 * (0.30000001192092896 + 0.94999998807907104 * lace_2));
}


#line 70
float shoreTapX_0(int i_1)
{

#line 71
    if(i_1 == int(0))
    {

#line 72
        return 1.0;
    }
    if(i_1 == int(3))
    {

#line 75
        return -1.0;
    }

#line 75
    bool _S147;

    if(i_1 == int(1))
    {

#line 77
        _S147 = true;

#line 77
    }
    else
    {

#line 77
        _S147 = i_1 == int(5);

#line 77
    }

#line 77
    float _S148;

#line 77
    if(_S147)
    {

#line 77
        _S148 = 0.5;

#line 77
    }
    else
    {

#line 77
        _S148 = -0.5;

#line 77
    }

#line 77
    return _S148;
}




float shoreTapZ_0(int i_2)
{

#line 83
    bool _S149;
    if(i_2 == int(0))
    {

#line 84
        _S149 = true;

#line 84
    }
    else
    {

#line 84
        _S149 = i_2 == int(3);

#line 84
    }

#line 84
    if(_S149)
    {

#line 85
        return 0.0;
    }

#line 85
    float _S150;

    if(i_2 < int(3))
    {

#line 87
        _S150 = 0.86602538824081421;

#line 87
    }
    else
    {

#line 87
        _S150 = -0.86602538824081421;

#line 87
    }

#line 87
    return _S150;
}


#line 98
bool shoreTapUsable_0(float tapHeight_0, float centreBedHeight_0, float apartMetres_0)
{

#line 99
    float rise_0 = tapHeight_0 - centreBedHeight_0;

#line 99
    bool _S151;
    if(rise_0 <= 1.39999997615814209)
    {

#line 100
        _S151 = rise_0 >= -1.39999997615814209;

#line 100
    }
    else
    {

#line 100
        _S151 = false;

#line 100
    }

#line 100
    if(_S151)
    {

#line 100
        _S151 = apartMetres_0 <= 5.59999990463256836;

#line 100
    }
    else
    {

#line 100
        _S151 = false;

#line 100
    }

#line 100
    return _S151;
}


#line 26
float shoreFilm_0(float column_2, float grain_0)
{

#line 26
    float tip_0;
    if(column_2 < 0.20000000298023224)
    {

#line 27
        tip_0 = 1.0 - 5.0 * column_2;

#line 27
    }
    else
    {

#line 27
        tip_0 = 0.0;

#line 27
    }
    return column_2 * (1.0 - 0.85000002384185791 * tip_0 * tip_0 * (1.0 - grain_0));
}


#line 40
float shoreRamp_0(float lo_0, float hi_0, float x_7)
{

#line 41
    return smoothstep(lo_0, hi_0, x_7);
}

float shoreFoam_0(float depth_2, float crest_0, float grain_1, float coastalTag_0)
{

    float front_0 = 0.03500000014901161 + 0.11999999731779099 * grain_1;
    float wet_0 = shoreRamp_0(0.0, 0.02500000037252903, depth_2);
    float edge_0 = 1.0 - shoreRamp_0(front_0, front_0 + 0.18000000715255737 + 0.20000000298023224 * crest_0, depth_2);
    float lace_3 = shoreRamp_0(0.2800000011920929, 0.75999999046325684, grain_1 + 0.15000000596046448 * crest_0 - 0.40000000596046448 * depth_2);
    float _S152 = 0.47999998927116394 + 0.51999998092651367 * crest_0;

#line 51
    float source_0;
    if(coastalTag_0 >= 0.99989998340606689)
    {

#line 53
        if(coastalTag_0 > 1.0)
        {

)cy_msl",
    R"cy_msl(#line 53
            source_0 = coastalTag_0 - 1.0;

#line 53
        }
        else
        {

#line 53
            source_0 = 0.0;

#line 53
        }

#line 53
        source_0 = source_0 + (1.0 - source_0) * 0.77999997138977051 * crest_0;

#line 52
    }
    else
    {

#line 52
        source_0 = _S152;

#line 52
    }



    return wet_0 * edge_0 * source_0 * (0.10000000149011612 + 0.89999997615814209 * lace_3);
}


#line 11
float swashCoverage_0(float column_3, float foam_2)
{


    float t_1 = saturate(column_3 * 5.0);

    float film_0 = t_1 * t_1 * (3.0 - 2.0 * t_1);
    float _S153 = (1.0 - film_0) * foam_2;

#line 18
    float _S154;

#line 18
    if(t_1 < 0.10000000149011612)
    {

#line 18
        _S154 = t_1 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S154 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S153 * _S154;
}


#line 16 "water_shading.slang"
float3 tonemap_0(float3 radiance_1, KernelContext_0 thread* kernelContext_11)
{
    if((kernelContext_11->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_1 * float3(kernelContext_11->push_0->ambient_0.w) , float3(65504.0) );
    }

    return pow(saturate(radiance_1 / (float3(1.0)  + radiance_1)), float3(0.45454543828964233) );
}


#line 23
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 23
struct pixelInput_0
{
    float3 world_1 [[user(TEXCOORD)]];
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
SurfaceDetail_0 detailSurface_0(WaterParams_0 device* _S155, uint _S156, float3 _S157, float2 _S158, KernelContext_0 thread* kernelContext_12)
{

#line 157
    WaterParams_0 device* _S159 = _S155+_S156;

#line 183
    float2 _S160 = dfdx(_S158);
    float2 _S161 = dfdy(_S158);
    float _S162 = length(_S158 - kernelContext_12->push_0->eye_0.xz);

#line 185
    float4 _S163 = _S159->mesh_0;
    float _S164 = max(_S159->mesh_0.x, _S159->mesh_0.y * _S162);
    float _S165 = _S159->mesh_0.z;

#line 187
    float _S166;

#line 187
    if(_S165 > 0.0)
    {

#line 187
        _S166 = 1.0 - smoothstep(0.5 * _S165, _S165, _S162);

#line 187
    }
    else
    {

#line 187
        _S166 = 1.0;

#line 187
    }

    float2 _S167 = float2(0.0) ;

#line 194
    thread SurfaceDetail_0 result_5;
    (&result_5)->folding_0 = 0.0;
    (&result_5)->unresolvedSlope_0 = 0.0;

#line 196
    float4 _S168 = _S159->sea_0;


    uint _S169 = max(uint(_S159->sea_0.z), 1U);
    float _S170 = sqrt(float(_S169));

#line 200
    uint n_0 = 0U;

#line 200
    float2 carried_0 = _S158;

#line 200
    float2 slope_0 = _S167;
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

        thread float4 train_0 = _S159->ripples_0[47U - n_0];
        train_0.w = train_0.w * _S170;
        float _S171 = length(train_0.xy);
        float _S172 = max(_S171, 0.00009999999747379);

#line 207
        float _S173 = 6.28318548202514648 / _S172;
        float _S174 = _S166 * smoothstep(3.0, 5.0, _S173 / _S164);

        float _S175 = 1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(train_0.xy, _S160)), abs(dot(train_0.xy, _S161))));



        float _S176 = _S163.w;

#line 214
        float _S177 = train_0.w * mix(_S176, 1.0, _S174);
        (&result_5)->unresolvedSlope_0 = (&result_5)->unresolvedSlope_0 + (1.0 - _S175) * 0.5 * _S177 * _S177 * _S171 * _S171;

#line 215
        bool _S178;


        if(_S174 >= 1.0)
        {

#line 218
            _S178 = true;

#line 218
        }
        else
        {

#line 218
            _S178 = _S175 <= 0.0;

#line 218
        }

#line 218
        if(_S178)
        {

#line 219
            n_0 = n_0 + _S169;

#line 201
            continue;
        }

#line 220
        float _S179 = train_0.w * (1.0 - _S174) * _S176;
        float _S180 = dot(train_0.xy, carried_0) + train_0.z;
        float _S181 = _S179 * _S175;
        float _S182 = sin(_S180);
        float2 slope_1 = slope_0 - train_0.xy * float2((_S181 * _S182)) ;
        float _S183 = _S168.y;

#line 225
        float2 carried_1 = carried_0 - train_0.xy * float2((3.0 * _S183 * _S179 * _S182 / _S172)) ;

        if(_S173 > 0.30000001192092896)
        {
            (&result_5)->folding_0 = (&result_5)->folding_0 + _S183 * _S181 * _S171 * cos(_S180) * smoothstep(0.30000001192092896, 1.0, _S173);

#line 227
        }

#line 227
        carried_0 = carried_1;

#line 227
        slope_0 = slope_1;

#line 201
        n_0 = n_0 + _S169;

#line 201
    }

#line 234
    if((_S157.y) < 0.0)
    {

#line 234
        _S166 = -1.0;

#line 234
    }
    else
    {

#line 234
        _S166 = 1.0;

#line 234
    }
    float3 _S184 = _S157 * float3(_S166) ;

    float2 _S185 = - _S184.xz / float2(max(_S184.y, 0.05000000074505806))  + slope_0;
    (&result_5)->normal_1 = normalize(float3(- _S185.x, 1.0, - _S185.y)) * float3(_S166) ;
    return result_5;
}


#line 239
SurfaceDetail_0 windRipples_0(WaterParams_0 device* _S186, uint _S187, float3 _S188, float2 _S189, KernelContext_0 thread* kernelContext_13)
{

#line 239
    WaterParams_0 device* _S190 = _S186+_S187;

#line 302 "water_body.slang"
    float2 _S191 = _S189 + _S190->opticalDetail_0.yz;
    float _S192 = _S190->surface_0.y;
    float3 _S193 = float3(_S191 * float2(0.31000000238418579) , _S192 * 0.05000000074505806);
    float3 _S194 = float3(_S191 * float2(0.08299999684095383) , _S192 * 0.01999999955296516);

#line 305
    float2 _S195 = float2(0.5) ;

)cy_msl",
    R"cy_msl(#line 305
    SurfaceDetail_0 _S196 = detailSurface_0(_S186, _S187, _S188, _S189 + (float2(0.89999997615814209)  * (float2(valueNoise_0(_S193), valueNoise_0(_S193 + float3(19.0) )) - _S195) + float2(4.0)  * (float2(valueNoise_0(_S194), valueNoise_0(_S194 + float3(43.0) )) - _S195)), kernelContext_13);


    thread SurfaceDetail_0 detail_0 = _S196;


    float _S197 = mix(0.34999999403953552, 1.25, smoothstep(0.25, 0.75, 0.5 * valueNoise_0(float3(_S191 * float2(0.03500000014901161) , _S192 * 0.05999999865889549)) + 0.5 * valueNoise_0(float3(_S191 * float2(0.10999999940395355)  + float2(7.0) , _S192 * 0.10999999940395355))));
    (&detail_0)->normal_1 = normalize(float3((&detail_0)->normal_1.x * _S197, (&detail_0)->normal_1.y, (&detail_0)->normal_1.z * _S197));

    (&detail_0)->unresolvedSlope_0 = (&detail_0)->unresolvedSlope_0 * (_S197 * _S197);
    return detail_0;
}


#line 58
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_2;
    float3 normal_2;
    float3 color_1;
};


#line 325 "water_shading.slang"
struct WaterBed_0
{
    int2 pixel_0;
    bool hasBed_0;
    float3 straightBed_0;
    float column_4;
    float footprint_0;
    float wall_0;
    float shallow_0;
    float2 bend_0;
    int2 bentPixel_0;
    float bentDepth_0;
    float3 bed_0;
    float path_0;
};


#line 325
float3 worldAt_0(WaterParams_0 device* _S198, uint _S199, float2 _S200, float _S201)
{

#line 325
    WaterParams_0 device* _S202 = _S198+_S199;

#line 75
    float4 _S203 = float4(_S200.x * 2.0 / _S202->viewport_0.x - 1.0, 1.0 - _S200.y * 2.0 / _S202->viewport_0.y, _S201, 1.0);



    return float3(dot(_S202->inverse0_0, _S203), dot(_S202->inverse1_0, _S203), dot(_S202->inverse2_0, _S203)) / float3(dot(_S202->inverse3_0, _S203)) ;
}


#line 79
int2 clampPixel_0(WaterParams_0 device* _S204, uint _S205, int2 _S206)
{



    return clamp(_S206, int2(int(0), int(0)), int2((_S204+_S205)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 84
WaterBed_0 findWaterBed_0(const VertexOutput_0 thread* _S207, WaterParams_0 device* _S208, uint _S209, float3 _S210, float3 _S211, KernelContext_0 thread* kernelContext_14)
{

#line 84
    WaterParams_0 device* _S212 = _S208+_S209;

#line 350
    thread WaterBed_0 result_6;

#line 350
    float4 _S213 = _S207->clip_0;
    int2 _S214 = int2(_S207->clip_0.xy);

#line 351
    (&result_6)->pixel_0 = _S214;
    int3 _S215 = int3(_S214, int(0));

#line 352
    float _S216 = ((kernelContext_14->water_0->refractionDepth_0).read(vec<uint,2>(((_S215)).xy), uint(((_S215)).z)).x);
    bool _S217 = _S216 > 0.0;

#line 353
    (&result_6)->hasBed_0 = _S217;

#line 353
    float2 _S218 = float2(0.5) ;

#line 353
    float3 _S219 = worldAt_0(_S208, _S209, float2(_S214) + _S218, _S216);

    (&result_6)->straightBed_0 = _S219;

#line 355
    float _S220;
    if(_S217)
    {

#line 356
        _S220 = max(_S207->world_2.y - _S219.y, 0.0);

#line 356
    }
    else
    {

#line 356
        _S220 = 10000.0;

#line 356
    }

#line 356
    (&result_6)->column_4 = _S220;

    float3 _S221 = dfdx(_S219);
    float3 _S222 = dfdy(_S219);
    (&result_6)->footprint_0 = max(length(_S221.xz), length(_S222.xz));
    float3 _S223 = cross(_S221, _S222);
    float _S224 = abs(_S223.y) / max(length(_S223), 9.99999997475242708e-07);
    if((&result_6)->hasBed_0)
    {

#line 363
        _S220 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S224);

#line 363
    }
    else
    {

#line 363
        _S220 = 0.0;

#line 363
    }

#line 363
    (&result_6)->wall_0 = _S220;

    if((&result_6)->hasBed_0)
    {

#line 365
        _S220 = _S212->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, (&result_6)->column_4));

#line 365
    }
    else
    {

#line 365
        _S220 = 0.0;

#line 365
    }

#line 364
    (&result_6)->shallow_0 = _S220;



    float2 _S225 = _S210.xz;

#line 368
    float _S226 = _S212->viewport_0.z;

#line 368
    float2 _S227 = _S225 * float2(_S226)  * float2(saturate((&result_6)->column_4 * 0.5)) ;
    float2 _S228 = (_S211.xz - _S225) * float2((_S220 * 0.25999999046325684 * _S226)) ;
    float2 _S229 = _S227 + _S228;

#line 370
    (&result_6)->bend_0 = _S229;

#line 370
    int2 _S230 = clampPixel_0(_S208, _S209, (&result_6)->pixel_0 + int2(round(_S229)));
    (&result_6)->bentPixel_0 = _S230;
    int3 _S231 = int3(_S230, int(0));

#line 372
    float _S232 = ((kernelContext_14->water_0->refractionDepth_0).read(vec<uint,2>(((_S231)).xy), uint(((_S231)).z)).x);

#line 372
    (&result_6)->bentDepth_0 = _S232;

#line 372
    bool _S233;

    if(_S232 > (_S213.z))
    {

#line 374
        _S233 = true;

#line 374
    }
    else
    {

#line 374
        if((&result_6)->hasBed_0)
        {

#line 374
            _S233 = ((&result_6)->bentDepth_0) <= 0.0;

#line 374
        }
        else
        {

#line 374
            _S233 = false;

#line 374
        }

#line 374
    }

#line 374
    if(_S233)
    {
        (&result_6)->bentPixel_0 = (&result_6)->pixel_0;
        (&result_6)->bentDepth_0 = _S216;

#line 374
    }

#line 374
    float3 _S234 = worldAt_0(_S208, _S209, float2((&result_6)->bentPixel_0) + _S218, (&result_6)->bentDepth_0);

#line 379
    (&result_6)->bed_0 = _S234;
    if(((&result_6)->bentDepth_0) > 0.0)
    {

#line 380
        _S220 = length((&result_6)->bed_0 - _S207->world_2);

#line 380
    }
    else
    {

#line 380
        _S220 = 10000.0;

#line 380
    }

#line 380
    (&result_6)->path_0 = _S220;
    return result_6;
}


#line 381
float3 shallowBedFilter_0(WaterParams_0 device* _S235, uint _S236, float2 _S237, float _S238, float _S239, float _S240, float3 _S241, KernelContext_0 thread* kernelContext_15)
{

#line 381
    WaterParams_0 device* _S242 = _S235+_S236;

#line 93
    float2 _S243 = clamp(_S237, float2(0.0) , _S242->viewport_0.xy - float2(1.0) );
    int2 _S244 = int2(floor(_S243));
    float2 _S245 = fract(_S243);
    float _S246 = clamp(0.34999999403953552 + _S240, 0.34999999403953552, 1.29999995231628418);
    float3 _S247 = float3(0.0) ;

#line 97
    int y_5 = int(0);

#line 97
    float3 sum_0 = _S247;

#line 97
    float total_1 = 0.0;

    for(;;)
    {

#line 99
        if(y_5 < int(2))
        {
        }
        else
        {

#line 99
            break;
        }

)cy_msl",
    R"cy_msl(#line 99
        int x_8 = int(0);

#line 99
        float3 sum_1 = sum_0;

#line 99
        float total_2 = total_1;

        for(;;)
        {

#line 101
            if(x_8 < int(2))
            {
            }
            else
            {

#line 101
                break;
            }

#line 101
            int2 _S248 = clampPixel_0(_S235, _S236, _S244 + int2(x_8, y_5));


            int3 _S249 = int3(_S248, int(0));

#line 104
            float _S250 = ((kernelContext_15->water_0->refractionDepth_0).read(vec<uint,2>(((_S249)).xy), uint(((_S249)).z)).x);

#line 104
            bool _S251;
            if(_S250 <= 0.0)
            {

#line 105
                _S251 = true;

#line 105
            }
            else
            {

#line 105
                _S251 = _S250 > _S238;

#line 105
            }

#line 105
            if(_S251)
            {

#line 106
                x_8 = x_8 + int(1);

#line 101
                continue;
            }

#line 101
            float3 _S252 = worldAt_0(_S235, _S236, float2(_S248) + float2(0.5) , _S250);

#line 107
            float _S253 = _S252.y;
            if(_S253 > (_S242->surface_0.x + 0.05999999865889549))
            {

#line 109
                x_8 = x_8 + int(1);

#line 101
                continue;
            }

#line 110
            float _S254 = 1.0 - smoothstep(0.10000000149011612, _S246, abs(_S253 - _S239));

#line 110
            float _S255;
            if(x_8 == int(0))
            {

#line 111
                _S255 = 1.0 - _S245.x;

#line 111
            }
            else
            {

#line 111
                _S255 = _S245.x;

#line 111
            }

#line 111
            float _S256;

#line 111
            if(y_5 == int(0))
            {

#line 111
                _S256 = 1.0 - _S245.y;

#line 111
            }
            else
            {

#line 111
                _S256 = _S245.y;

#line 111
            }

#line 111
            float _S257 = _S255 * _S256 * _S254;

#line 111
            float3 _S258 = untonemap_1(((kernelContext_15->water_0->refraction_0).read(vec<uint,2>(((_S249)).xy), uint(((_S249)).z))).xyz, kernelContext_15);

            float total_3 = total_2 + _S257;

#line 113
            sum_1 = sum_1 + float3(_S257)  * _S258;

#line 113
            total_2 = total_3;

#line 101
            x_8 = x_8 + int(1);

#line 101
        }

#line 99
        y_5 = y_5 + int(1);

#line 99
        sum_0 = sum_1;

#line 99
        total_1 = total_2;

#line 99
    }

#line 116
    if(total_1 > 0.00999999977648258)
    {

#line 116
        sum_0 = sum_0 / float3(total_1) ;

#line 116
    }
    else
    {

#line 116
        sum_0 = _S241;

#line 116
    }

#line 116
    return sum_0;
}


#line 116
float causticFocus_0(WaterParams_0 device* _S259, uint _S260, float2 _S261, float _S262, float _S263)
{

#line 116
    WaterParams_0 device* _S264 = _S259+_S260;

#line 116
    float4 _S265 = _S264->caustic_0;

#line 134
    uint _S266 = min(uint(_S264->caustic_0.x), 16U);

#line 134
    uint index_5 = 0U;

#line 134
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 135
        if(index_5 < _S266)
        {
        }
        else
        {

#line 135
            break;
        }


        float _S267 = _S264->trains_0[index_5].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S267 * _S263 * 0.63661974668502808) * _S264->trains_0[index_5].w * _S267 * _S267 * cos(dot(_S264->trains_0[index_5].xy, _S261) * _S267 + _S264->phases_0[index_5 / 4U][index_5 % 4U]);

#line 135
        index_5 = index_5 + 1U;

#line 135
        laplacian_0 = laplacian_1;

#line 135
    }

#line 144
    return min(1.0 / max(abs(1.0 + _S262 * _S264->surface_0.w * laplacian_0), 0.00009999999747379), _S265.y);
}


#line 144
float causticGain_0(WaterParams_0 device* _S268, uint _S269, const WaterBed_0 thread* _S270, float3 _S271, KernelContext_0 thread* kernelContext_16)
{

#line 144
    WaterParams_0 device* _S272 = _S268+_S269;

#line 144
    float4 _S273 = _S272->surface_0;

#line 144
    float3 _S274 = _S270->bed_0;

#line 388
    float _S275 = max(_S272->surface_0.x - _S270->bed_0.y, 0.0);
    float3 _S276 = _S271 * float3(saturate(- kernelContext_16->push_0->light_0.y)) ;
    float3 _S277 = float3(1.0) ;

#line 390
    float _S278 = dot(_S276, _S277) / max(dot(_S276 + kernelContext_16->push_0->ambient_0.xyz, _S277), 9.99999997475242708e-07);
    float _S279 = exp(- _S272->extinction_0.y * _S275);

#line 391
    float _S280 = _S270->shallow_0;


    bool _S281 = (_S270->shallow_0) > 0.0;

#line 394
    float focus_0;

    if(_S281)
    {

#line 396
        focus_0 = mix(_S270->footprint_0, max(_S270->footprint_0, 0.34999999403953552 + 0.15999999642372131 * _S275), _S280);

#line 396
    }
    else
    {

#line 396
        focus_0 = _S270->footprint_0;

#line 396
    }

#line 396
    float _S282 = causticFocus_0(_S268, _S269, _S274.xz, _S275, focus_0);


    if(_S281)
    {

#line 399
        focus_0 = 1.0 + (_S282 - 1.0) * (1.0 - 0.46000000834465027 * _S280);

#line 399
    }
    else
    {

#line 399
        focus_0 = _S282;

#line 399
    }



    return 1.0 + _S273.z * _S278 * _S279 * (focus_0 - 1.0);
}


)cy_msl",
    R"cy_msl(#line 403
float3 refractedRadiance_0(const VertexOutput_0 thread* _S283, WaterParams_0 device* _S284, uint _S285, float4 device* _S286, const WaterBed_0 thread* _S287, float3 _S288, float3 _S289, KernelContext_0 thread* kernelContext_17)
{

#line 403
    WaterParams_0 device* _S290 = _S284+_S285;

#line 403
    float _S291 = _S287->shallow_0;

#line 437
    bool _S292 = (_S287->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_0;



    if(_S292)
    {

#line 441
        bedRadiance_0 = _S290->extinction_0.xyz * (float3(1.0)  - float3(_S291)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_0 = _S290->extinction_0.xyz;

#line 441
    }

    float3 _S293 = exp(- bedRadiance_0 * float3(_S287->path_0) );
    int3 _S294 = int3(_S287->bentPixel_0, int(0));

#line 444
    float3 _S295 = untonemap_1(((kernelContext_17->water_0->refraction_0).read(vec<uint,2>(((_S294)).xy), uint(((_S294)).z))).xyz, kernelContext_17);
    if((_S287->bentDepth_0) > 0.0)
    {
        if(_S292)
        {

#line 447
            float3 _S296 = shallowBedFilter_0(_S284, _S285, float2(_S287->pixel_0) + _S287->bend_0, _S283->clip_0.z, _S287->bed_0.y, _S287->footprint_0, _S295, kernelContext_17);

#line 447
            bedRadiance_0 = mix(_S295, _S296, float3(_S291) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_0 = _S295;

#line 447
        }

#line 457
        if((_S290->surface_0.z) > 0.0)
        {

#line 457
            float _S297 = causticGain_0(_S284, _S285, _S287, _S288, kernelContext_17);

#line 457
            bedRadiance_0 = bedRadiance_0 * float3(_S297) ;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_0 = _S295;

#line 445
    }

#line 462
    return bedRadiance_0 * _S293 + (float3(1.0)  - _S293) * _S290->inScatter_0.xyz * _S289;
}


#line 462
CyFogAtPoint_0 fogTo_0(WaterParams_0 device* _S298, uint _S299, float3 _S300, KernelContext_0 thread* kernelContext_18)
{

#line 462
    WaterParams_0 device* _S301 = _S298+_S299;

#line 90 "water_body.slang"
    thread CyFogAtPoint_0 clear_0;
    (&clear_0)->transmittance_0 = float3(1.0) ;
    (&clear_0)->inScattering_0 = float3(0.0) ;
    if((_S301->opticalDetail_0.w) < 0.5)
    {

#line 94
        return clear_0;
    }

#line 94
    CyFogAtPoint_0 _S302 = cyFogAt_1(_S300, kernelContext_18);

    thread CyFogAtPoint_0 air_0 = _S302;

#line 96
    float3 _S303 = untonemap_1((&air_0)->inScattering_0, kernelContext_18);
    (&air_0)->inScattering_0 = _S303;
    return air_0;
}


#line 98
float3 withoutAir_0(WaterParams_0 device* _S304, uint _S305, float3 _S306, float3 _S307, KernelContext_0 thread* kernelContext_19)
{

#line 98
    CyFogAtPoint_0 _S308 = fogTo_0(_S304, _S305, _S307, kernelContext_19);

#line 117
    return max(_S306 - _S308.inScattering_0, float3(0.0) ) / max(_S308.transmittance_0, float3(0.01999999955296516) );
}


#line 117
float waterFresnel_0(WaterParams_0 device* _S309, uint _S310, float3 _S311, float3 _S312)
{

#line 117
    WaterParams_0 device* _S313 = _S309+_S310;

#line 512 "water_shading.slang"
    float _S314 = _S313->inScatter_0.w;
    float _S315 = 1.0 - saturate(dot(_S311, _S312));

#line 519
    return _S314 + (1.0 - _S314) * (pow(_S315, 5.0) / (1.0 + 2.59999990463256836 * _S313->caustic_0.z * _S313->caustic_0.w * _S315 * _S315));
}


#line 519
float sunHighlight_0(WaterParams_0 device* _S316, uint _S317, float3 _S318, float3 _S319, float3 _S320, float _S321, KernelContext_0 thread* kernelContext_20)
{

#line 527
    float3 _S322 = normalize(- kernelContext_20->push_0->light_0.xyz + _S320);

#line 533
    float _S323 = saturate(dot(_S319, _S322));


    float _S324 = 0.5 * _S321;

#line 536
    float _S325 = sqrt(0.00810000021010637 + _S324);
    float _S326 = sqrt(0.04839999973773956 + _S324);

#line 543
    return mix(pow(saturate(dot(_S318, _S322)), 120.0), (0.93999999761581421 * (boundedWaterHighlight_0(_S323, _S325) * (0.00810000021010637 / (_S325 * _S325))) + 0.05999999865889549 * (boundedWaterHighlight_0(_S323, _S326) * (0.04839999973773956 / (_S326 * _S326)))) * smoothstep(0.0, 0.05999999865889549, - kernelContext_20->push_0->light_0.y), (_S316+_S317)->caustic_0.z);
}


#line 543
float3 oceanSkyProbe_0(WaterParams_0 device* _S327, uint _S328, float3 _S329, float _S330)
{

#line 543
    WaterParams_0 device* _S331 = _S327+_S328;

#line 305
    float _S332 = mix(clamp(_S329.y, -1.0, 1.0), 0.27000001072883606, _S330 * _S330);


    return mix(mix(_S331->probeHorizon_0.xyz, _S331->probeZenith_0.xyz, float3(sqrt(max(0.0, _S332))) ), _S331->probeGround_0.xyz, float3(saturate(- _S332)) );
}


#line 308
CyFogAtPoint_0 fogTo_1(WaterParams_0 device* _S333, uint _S334, float3 _S335, KernelContext_0 thread* kernelContext_21)
{

#line 308
    WaterParams_0 device* _S336 = _S333+_S334;

#line 90 "water_body.slang"
    thread CyFogAtPoint_0 clear_1;
    (&clear_1)->transmittance_0 = float3(1.0) ;
    (&clear_1)->inScattering_0 = float3(0.0) ;
    if((_S336->opticalDetail_0.w) < 0.5)
    {

#line 94
        return clear_1;
    }

#line 94
    CyFogAtPoint_0 _S337 = cyFogAt_0(_S335, kernelContext_21);

    thread CyFogAtPoint_0 air_1 = _S337;

#line 96
    float3 _S338 = untonemap_0((&air_1)->inScattering_0, kernelContext_21);
    (&air_1)->inScattering_0 = _S338;
    return air_1;
}


#line 98
CyFogAtPoint_0 fogBeforeSky_0(WaterParams_0 device* _S339, uint _S340, float3 _S341, KernelContext_0 thread* kernelContext_22)
{

#line 105
    if(((_S339+_S340)->opticalDetail_0.w) < 0.5)
    {

#line 105
        CyFogAtPoint_0 _S342 = fogTo_1(_S339, _S340, _S341, kernelContext_22);
        return _S342;
    }

#line 107
    int3 _S343 = int3(int(0), int(0), int(0));

#line 107
    float3 _S344 = ((kernelContext_22->water_0->fog_0).read(vec<uint,2>(((_S343)).xy), uint(((_S343)).z))).xyz;

#line 107
    CyFogAtPoint_0 _S345 = fogTo_1(_S339, _S340, (_S341 + _S344 * float3(max(0.30000001192092896 - dot(_S341, _S344), 0.0)) ) * float3(9000.0) , kernelContext_22);

    return _S345;
}


#line 128
struct Traced_0
{
    float2 at_0;
    float seen_0;
};


#line 128
float3 projected_0(WaterParams_0 device* _S346, uint _S347, float3 _S348, float thread* _S349, KernelContext_0 thread* kernelContext_23)
{

#line 128
    WaterParams_0 device* _S350 = _S346+_S347;

#line 138
    float4 _S351 = float4(_S348, 1.0);
    float _S352 = dot(kernelContext_23->push_0->row3_0, _S351);

#line 139
    *_S349 = _S352;
    float3 _S353 = float3(dot(kernelContext_23->push_0->row0_0, _S351), dot(kernelContext_23->push_0->row1_0, _S351), dot(kernelContext_23->push_0->row2_0, _S351)) / float3(_S352) ;
    return float3((_S353.xy * float2(0.5, -0.5) + float2(0.5) ) * _S350->viewport_0.xy, _S353.z);
}


#line 218
float behind_0(WaterParams_0 device* _S354, uint _S355, float3 _S356, bool thread* _S357, KernelContext_0 thread* kernelContext_24)
{

#line 218
    WaterParams_0 device* _S358 = _S354+_S355;

#line 218
    int2 _S359 = clampPixel_0(_S354, _S355, int2(_S356.xy));

#line 148
    int3 _S360 = int3(_S359, int(0));

#line 148
    float _S361 = ((kernelContext_24->water_0->refractionDepth_0).read(vec<uint,2>(((_S360)).xy), uint(((_S360)).z)).x);
    bool _S362 = _S361 <= 0.0;

#line 149
    *_S357 = _S362;



    float2 _S363 = float3((float2(_S359) + float2(0.5) ) / _S358->viewport_0.xy * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0).xy;

#line 153
    float _S364 = 1.0 / dot(_S358->inverse3_0, float4(_S363, max(_S361, 1.00000001168609742e-07), 1.0));
    float _S365 = 1.0 / dot(_S358->inverse3_0, float4(_S363, max(_S356.z, 1.00000001168609742e-07), 1.0));

#line 154
    float _S366;
    if(_S362)
    {

)cy_msl",
    R"cy_msl(#line 155
        _S366 = -1.0;

#line 155
    }
    else
    {

#line 155
        _S366 = _S365 - _S364;

#line 155
    }

#line 155
    return _S366;
}


#line 155
bool climbs_0(WaterParams_0 device* _S367, uint _S368, float3 _S369, float2 _S370, float thread* _S371, KernelContext_0 thread* kernelContext_25)
{

#line 155
    int2 _S372 = clampPixel_0(_S367, _S368, int2(_S370));

#line 164
    int3 _S373 = int3(_S372, int(0));

#line 164
    float _S374 = ((kernelContext_25->water_0->refractionDepth_0).read(vec<uint,2>(((_S373)).xy), uint(((_S373)).z)).x);

#line 164
    float3 _S375 = worldAt_0(_S367, _S368, float2(_S372) + float2(0.5) , max(_S374, 1.00000001168609742e-07));
    float3 _S376 = _S375 - _S369;
    *_S371 = _S376.y / max(length(_S376.xz), 0.10000000149011612);
    return _S374 > 0.0;
}


#line 167
Traced_0 goesOn_0(WaterParams_0 device* _S377, uint _S378, float3 _S379, float3 _S380, float2 _S381, KernelContext_0 thread* kernelContext_26)
{

#line 175
    thread Traced_0 result_7;
    (&result_7)->at_0 = _S381;
    (&result_7)->seen_0 = 0.0;
    float _S382 = _S380.y / max(length(_S380.xz), 0.05000000074505806);

#line 178
    float before_1 = -1000.0;

#line 178
    uint i_3 = 0U;

    for(;;)
    {

#line 180
        if(i_3 <= 6U)
        {
        }
        else
        {

#line 180
            break;
        }
        float _S383 = _S381.y;

#line 182
        float _S384 = _S383 * (1.0 - float(i_3) / 6.0);

#line 182
        float2 _S385 = float2(_S381.x, _S384);
        thread float climb_0;

#line 183
        bool _S386 = climbs_0(_S377, _S378, _S379, _S385, &climb_0, kernelContext_26);
        if(!_S386)
        {

#line 185
            break;
        }

#line 186
        if(climb_0 >= _S382)
        {
            float _S387 = saturate((climb_0 - _S382) / max(climb_0 - before_1, 0.00009999999747379));
            if(i_3 == 0U)
            {

#line 189
                before_1 = _S384;

#line 189
            }
            else
            {

#line 189
                before_1 = _S384 + _S387 * _S383 / 6.0;

#line 189
            }

#line 189
            (&result_7)->at_0.y = before_1;
            (&result_7)->seen_0 = 1.0;
            return result_7;
        }
        float _S388 = climb_0;
        (&result_7)->at_0 = _S385;
        (&result_7)->seen_0 = 1.0 - smoothstep(0.05000000074505806, 0.60000002384185791, _S382 - climb_0);

#line 180
        uint i_4 = i_3 + 1U;

#line 180
        before_1 = _S388;

#line 180
        i_3 = i_4;

#line 180
    }

#line 197
    return result_7;
}


#line 197
Traced_0 trace_0(WaterParams_0 device* _S389, uint _S390, float3 _S391, float3 _S392, KernelContext_0 thread* kernelContext_27)
{

#line 197
    float met_0;

#line 197
    bool _S393;

#line 197
    WaterParams_0 device* _S394 = _S389+_S390;

#line 202
    thread Traced_0 result_8;
    (&result_8)->at_0 = float2(0.0) ;
    (&result_8)->seen_0 = 0.0;
    thread float w0_0;
    thread float w1_0;

    float _S395 = dot(kernelContext_27->push_0->row3_0.xyz, _S392);
    float _S396 = dot(kernelContext_27->push_0->row3_0, float4(_S391, 1.0));

#line 209
    float past_0;
    if(_S395 < 0.0)
    {

#line 210
        past_0 = min(4000.0, 0.94999998807907104 * _S396 / - _S395);

#line 210
    }
    else
    {

#line 210
        past_0 = 4000.0;

#line 210
    }

#line 210
    float3 _S397 = projected_0(_S389, _S390, _S391, &w0_0, kernelContext_27);

#line 210
    float3 _S398 = projected_0(_S389, _S390, _S391 + _S392 * float3(past_0) , &w1_0, kernelContext_27);

#line 217
    float2 _S399 = _S397.xy;

#line 217
    float2 _S400 = _S398.xy - _S399;
    float2 _S401 = select(- _S399 / min(_S400, float2(-0.00009999999747379) ), (_S394->viewport_0.xy - float2(1.0)  - _S399) / max(_S400, float2(0.00009999999747379) ), _S400 > (float2(0.0) ));

    float _S402 = saturate(min(_S401.x, _S401.y));

#line 220
    past_0 = 0.0;

#line 220
    uint i_5 = 1U;
    for(;;)
    {

#line 221
        if(i_5 <= 28U)
        {
        }
        else
        {

#line 221
            met_0 = -1.0;

#line 221
            break;
        }
        float _S403 = float(i_5) / 28.0;
        float _S404 = _S403 * _S403 * _S402;
        float3 _S405 = mix(_S397, _S398, float3(_S404) );
        thread bool sky_0;

#line 226
        float _S406 = behind_0(_S389, _S390, _S405, &sky_0, kernelContext_27);



        float _S407 = abs(1.0 / dot(_S394->inverse3_0, float4(0.0, 0.0, max(_S405.z, 1.00000001168609742e-07), 1.0)) - 1.0 / dot(_S394->inverse3_0, float4(0.0, 0.0, max(mix(_S397, _S398, float3(past_0) ).z, 1.00000001168609742e-07), 1.0)));

        if(_S406 > 0.0)
        {

#line 232
            _S393 = _S406 < (2.0 * _S407 + 1.0);

#line 232
        }
        else
        {

#line 232
            _S393 = false;

#line 232
        }

#line 232
        if(_S393)
        {

#line 232
            met_0 = _S404;


            break;
        }

#line 221
        uint i_6 = i_5 + 1U;

#line 221
        past_0 = _S404;

#line 221
        i_5 = i_6;

#line 221
    }

#line 239
    if(met_0 < 0.0)
    {

        float2 _S408 = mix(_S397, _S398, float3(_S402) ).xy;

#line 242
        texture2d<float, access::sample> _S409 = kernelContext_27->water_0->refractionDepth_0;

#line 242
        int2 _S410 = clampPixel_0(_S389, _S390, int2(_S408));
        int3 _S411 = int3(_S410, int(0));

#line 243
        float _S412 = ((_S409).read(vec<uint,2>(((_S411)).xy), uint(((_S411)).z)).x);
        if(_S402 < 1.0)
        {

#line 244
            _S393 = true;

#line 244
        }
        else
        {

#line 244
            _S393 = _S412 > 0.0;

#line 244
        }

#line 244
        if(_S393)
        {

#line 244
            Traced_0 _S413 = goesOn_0(_S389, _S390, _S391, _S392, _S408, kernelContext_27);
            return _S413;
        }

)cy_msl",
    R"cy_msl(#line 246
        (&result_8)->at_0 = _S408;
        (&result_8)->seen_0 = 1.0;
        return result_8;
    }

#line 248
    i_5 = 0U;

    for(;;)
    {

#line 250
        if(i_5 < 5U)
        {
        }
        else
        {

#line 250
            break;
        }
        float _S414 = 0.5 * (past_0 + met_0);
        thread bool sky_1;

#line 253
        float _S415 = behind_0(_S389, _S390, mix(_S397, _S398, float3(_S414) ), &sky_1, kernelContext_27);
        if(_S415 > 0.0)
        {

#line 254
            met_0 = _S414;

#line 254
        }
        else
        {

#line 254
            past_0 = _S414;

#line 254
        }

#line 250
        i_5 = i_5 + 1U;

#line 250
    }

#line 259
    (&result_8)->at_0 = mix(_S397, _S398, float3(met_0) ).xy;
    (&result_8)->seen_0 = 1.0;
    return result_8;
}


#line 270
float3 pictureAround_0(WaterParams_0 device* _S416, uint _S417, float2 _S418, float _S419, KernelContext_0 thread* kernelContext_28)
{

#line 267
    float2 _S420 = _S418 - float2(0.5) ;
    float _S421 = 0.5 + 2.5 * _S419 * (_S416+_S417)->viewport_0.y / 1080.0;
    float3 _S422 = float3(0.0) ;
    array<float2, int(4)> _S423 = { float2(0.34999999403953552, 0.93999999761581421), float2(-0.93999999761581421, 0.34999999403953552), float2(-0.34999999403953552, -0.93999999761581421), float2(0.93999999761581421, -0.34999999403953552) };

#line 270
    uint i_7 = 0U;

#line 270
    float3 sum_2 = _S422;

    for(;;)
    {

#line 272
        if(i_7 < 4U)
        {
        }
        else
        {

#line 272
            break;
        }

#line 272
        int2 _S424 = clampPixel_0(_S416, _S417, int2(round(_S420 + _S423[i_7] * float2(_S421) )));



        int3 _S425 = int3(_S424, int(0));

#line 276
        float3 _S426 = untonemap_1(((kernelContext_28->water_0->refraction_0).read(vec<uint,2>(((_S425)).xy), uint(((_S425)).z))).xyz, kernelContext_28);

#line 276
        float3 sum_3 = sum_2 + min(_S426, float3(8.0) );

#line 272
        i_7 = i_7 + 1U;

#line 272
        sum_2 = sum_3;

#line 272
    }

#line 278
    return sum_2 * float3(0.25) ;
}


#line 278
float3 reflectedWorld_0(WaterParams_0 device* _S427, uint _S428, float3 _S429, float3 _S430, float3 _S431, float _S432, KernelContext_0 thread* kernelContext_29)
{

#line 284
    float3 ray_0 = reflect(- _S431, _S430);

    float3 ray_1 = normalize(float3(ray_0.x, max(abs(ray_0.y), 0.01999999955296516), ray_0.z));
    float _S433 = (_S427+_S428)->caustic_0.w;

#line 287
    float _S434 = min(sqrt(_S433 * _S433 + _S432), 1.0);

#line 287
    float3 _S435 = oceanSkyProbe_0(_S427, _S428, ray_1, _S434);

#line 287
    CyFogAtPoint_0 _S436 = fogBeforeSky_0(_S427, _S428, ray_1, kernelContext_29);


    float3 sky_2 = _S435 * _S436.transmittance_0 + _S436.inScattering_0;

#line 290
    Traced_0 _S437 = trace_0(_S427, _S428, _S429, ray_1, kernelContext_29);

    if((_S437.seen_0) <= 0.0)
    {

#line 293
        return sky_2;
    }

#line 293
    float3 _S438 = pictureAround_0(_S427, _S428, _S437.at_0, _S434, kernelContext_29);
    return mix(sky_2, _S438, float3(_S437.seen_0) );
}


#line 294
float trailFoam_0(const VertexOutput_0 thread* _S439, WaterParams_0 device* _S440, uint _S441, const WaterBed_0 thread* _S442, float _S443, float _S444)
{

#line 294
    WaterParams_0 device* _S445 = _S440+_S441;

#line 633 "water_shading.slang"
    float _S446 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S439->color_1.y));
    if(_S446 <= 0.0)
    {
        return 0.0;
    }



    float _S447 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S439->world_2.xz * float2(1.89999997615814209) , _S445->surface_0.y * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S444));
    float _S448 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S443 - 0.5) * 2.0);

#line 642
    float _S449;
    if(_S442->hasBed_0)
    {

#line 643
        _S449 = smoothstep(0.34999999403953552, 2.29999995231628418, _S442->column_4);

#line 643
    }
    else
    {

#line 643
        _S449 = 1.0;

#line 643
    }
    return _S445->caustic_0.z * _S446 * (0.07000000029802322 + 0.87999999523162842 * _S447 * _S448) * _S449;
}


#line 644
float smoothedShoreColumn_0(const VertexOutput_0 thread* _S450, WaterParams_0 device* _S451, uint _S452, const WaterBed_0 thread* _S453, float _S454, KernelContext_0 thread* kernelContext_30)
{

#line 553
    float _S455 = clamp(1.39999997615814209 / max(_S454, 0.00100000004749745), 1.0, 24.0);

#line 553
    float3 _S456 = _S453->straightBed_0;
    float _S457 = _S453->straightBed_0.y;

#line 554
    int i_8 = int(0);

#line 554
    float heightSum_0 = _S457;

#line 554
    float weight_0 = 1.0;

    for(;;)
    {

#line 556
        if(i_8 < int(6))
        {
        }
        else
        {

#line 556
            break;
        }

#line 556
        int2 _S458 = clampPixel_0(_S451, _S452, _S453->pixel_0 + int2(round(float2(shoreTapX_0(i_8), shoreTapZ_0(i_8)) * float2(_S455) )));



        int3 _S459 = int3(_S458, int(0));

#line 560
        float _S460 = ((kernelContext_30->water_0->refractionDepth_0).read(vec<uint,2>(((_S459)).xy), uint(((_S459)).z)).x);
        if(_S460 <= 0.0)
        {

#line 562
            i_8 = i_8 + int(1);

#line 556
            continue;
        }

#line 556
        float3 _S461 = worldAt_0(_S451, _S452, float2(_S458) + float2(0.5) , _S460);

#line 564
        float _S462 = _S461.y;

#line 564
        if(!shoreTapUsable_0(_S462, _S457, length(_S461.xz - _S456.xz)))
        {

#line 565
            i_8 = i_8 + int(1);

#line 556
            continue;
        }

#line 567
        float weight_1 = weight_0 + 1.0;

#line 567
        heightSum_0 = heightSum_0 + _S462;

#line 567
        weight_0 = weight_1;

#line 556
        i_8 = i_8 + int(1);

#line 556
    }

#line 572
    float _S463 = max(_S450->world_2.y - heightSum_0 / weight_0, 0.0);

    return mix(_S463, max(_S463, length(_S456.xz - _S450->world_2.xz)), _S453->wall_0);
}


#line 574
WaterFoam_0 waterFoam_0(const VertexOutput_0 thread* _S464, WaterParams_0 device* _S465, uint _S466, const WaterBed_0 thread* _S467, float _S468, KernelContext_0 thread* kernelContext_31)
{

#line 574
    WaterParams_0 device* _S469 = _S465+_S466;

#line 652
    thread WaterFoam_0 result_9;

#line 652
    float _S470 = _S467->column_4;
    (&result_9)->filmColumn_0 = _S467->column_4;
    float open_0 = saturate((_S464->color_1.x - 0.01999999955296516) / 0.82999998331069946);

#line 672
    float open_1 = saturate(open_0 + max(_S468 - 0.11999999731779099, 0.0) * smoothstep(0.01999999955296516, 0.20000000298023224, open_0 + _S468));

)cy_msl",
    R"cy_msl(#line 672
    float3 _S471 = _S464->world_2;
    float2 _S472 = _S464->world_2.xz;

#line 673
    float2 _S473 = _S472 + _S469->opticalDetail_0.yz;

#line 673
    float4 _S474 = _S469->surface_0;
    float _S475 = _S469->surface_0.y;

#line 674
    float _S476 = foamBreakup_0(_S473 * float2(1.70000004768371582)  + float2(2.0) , _S475);
    float _S477 = max(length(dfdx(_S472)), length(dfdy(_S472)));


    float _S478 = _S464->color_1.z;

#line 678
    float _S479 = saturate(_S478 - 1.0);

#line 678
    bool _S480;

    if(open_1 > 0.05999999865889549)
    {

#line 680
        _S480 = true;

#line 680
    }
    else
    {

#line 680
        _S480 = _S479 > 0.0;

#line 680
    }

#line 680
    if(_S480)
    {

#line 680
        _S480 = true;

#line 680
    }
    else
    {

#line 680
        if(_S467->hasBed_0)
        {

#line 680
            _S480 = _S470 < (2.0 * _S469->extinction_0.w);

#line 680
        }
        else
        {

#line 680
            _S480 = false;

#line 680
        }

#line 680
    }

#line 680
    bool _S481;

    if(_S480)
    {

#line 682
        _S481 = (_S469->sea_0.z) < 4.0;

#line 682
    }
    else
    {

#line 682
        _S481 = false;

#line 682
    }

#line 682
    float shore_0;
    if(_S481)
    {

#line 683
        shore_0 = foamLace_0(_S473, _S475, _S477);

#line 683
    }
    else
    {

#line 684
        if(_S480)
        {

#line 684
            shore_0 = 0.5;

#line 684
        }
        else
        {

#line 684
            shore_0 = 0.0;

#line 684
        }

#line 683
    }

    float _S482 = lacedFoam_0(smoothstep(0.05999999865889549, 0.43999999761581421, open_1) * (0.55000001192092896 + 0.44999998807907104 * _S476), shore_0);

#line 685
    float _S483 = trailFoam_0(_S464, _S465, _S466, _S467, _S476, _S477);

    float _S484 = _S469->caustic_0.z;

    float _S485 = max(mix(open_1, _S482, _S484), mix(_S479, lacedFoam_0(_S479 * (0.69999998807907104 + 0.30000001192092896 * _S476), shore_0), _S484));

#line 689
    bool _S486 = _S467->hasBed_0;

    if(_S467->hasBed_0)
    {

#line 691
        _S480 = _S470 < (2.0 * _S469->extinction_0.w);

#line 691
    }
    else
    {

#line 691
        _S480 = false;

#line 691
    }

#line 691
    float _S487;
    if(_S480)
    {

#line 692
        float _S488 = smoothedShoreColumn_0(_S464, _S465, _S466, _S467, _S477, kernelContext_31);

#line 692
        _S487 = _S488;

#line 692
    }
    else
    {

#line 692
        _S487 = _S470;

#line 692
    }

    (&result_9)->filmColumn_0 = _S487;
    if(_S486)
    {

#line 695
        _S480 = _S487 < (_S469->extinction_0.w);

#line 695
    }
    else
    {

#line 695
        _S480 = false;

#line 695
    }

#line 695
    if(_S480)
    {
        float _S489 = _S487 / _S469->extinction_0.w;
        float _S490 = smoothstep(0.00999999977648258, 0.2199999988079071, _S471.y - _S474.x);



        float _S491 = mix(0.5, (_S476 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S477));
        (&result_9)->filmColumn_0 = shoreFilm_0(_S487, _S491);

#line 703
        shore_0 = mix((1.0 - _S489) * _S476, lacedFoam_0(shoreFoam_0(_S489, _S490, _S491, _S478), shore_0), _S484);

#line 695
    }
    else
    {

#line 695
        shore_0 = 0.0;

#line 695
    }

#line 707
    float _S492 = max(shore_0, _S485);

#line 707
    (&result_9)->base_0 = _S492;
    (&result_9)->total_0 = max(_S492, _S483);
    return result_9;
}


#line 709
float3 throughFog_0(WaterParams_0 device* _S493, uint _S494, float3 _S495, float3 _S496, float3 _S497, float _S498, float3 _S499, float _S500, KernelContext_0 thread* kernelContext_32)
{

#line 709
    CyFogAtPoint_0 _S501 = fogTo_0(_S493, _S494, _S495, kernelContext_32);

#line 324 "water_body.slang"
    return mix(float3(_S498)  * _S497 + _S496 * _S501.transmittance_0 + float3((1.0 - _S498))  * _S501.inScattering_0, _S499 * _S501.transmittance_0 + _S501.inScattering_0, float3(_S500) );
}


[[fragment]] pixelOutput_0 lakeFragment(pixelInput_0 _S502 [[stage_in]], float4 clip_1 [[position]], WaterBodySurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 328
    thread KernelContext_0 kernelContext_33;

#line 328
    (&kernelContext_33)->water_0 = water_1;

#line 328
    (&kernelContext_33)->push_0 = push_1;

#line 328
    (&kernelContext_33)->cloudShadow_0 = cloudShadow_1;

    uint _S503 = uint(push_1->eye_0.w);

#line 330
    WaterParams_0 device* _S504 = water_1->params_0;

#line 330
    WaterParams_0 device* _S505 = water_1->params_0+_S503;
    float3 _S506 = normalize(push_1->eye_0.xyz - _S502.world_1);

#line 331
    SurfaceDetail_0 _S507 = windRipples_0(water_1->params_0, _S503, _S502.normal_0, _S502.world_1.xz, &kernelContext_33);


    float3 _S508 = (&kernelContext_33)->push_0->sun_0.xyz;

#line 334
    float _S509 = sunThroughClouds_0(_S502.world_1, &kernelContext_33);

#line 334
    float3 _S510 = _S508 * float3(_S509) ;
    float3 _S511 = (&kernelContext_33)->push_0->ambient_0.xyz + _S510 * float3(saturate(- (&kernelContext_33)->push_0->light_0.y)) ;

#line 335
    float4 device* noTable_words_0 = (&kernelContext_33)->cloudShadow_0->aerial_0;

#line 340
    float3 _S512 = normalize(mix(_S502.normal_0, _S507.normal_1, float3(0.5) ));

#line 340
    thread VertexOutput_0 _S513;

#line 340
    (&_S513)->clip_0 = clip_1;

#line 340
    (&_S513)->world_2 = _S502.world_1;

#line 340
    (&_S513)->normal_2 = _S502.normal_0;

#line 340
    (&_S513)->color_1 = _S502.color_0;

)cy_msl",
    R"cy_msl(#line 340
    WaterBed_0 _S514 = findWaterBed_0(&_S513, _S504, _S503, _S512, _S507.normal_1, &kernelContext_33);

#line 340
    thread VertexOutput_0 _S515;

#line 340
    (&_S515)->clip_0 = clip_1;

#line 340
    (&_S515)->world_2 = _S502.world_1;

#line 340
    (&_S515)->normal_2 = _S502.normal_0;

#line 340
    (&_S515)->color_1 = _S502.color_0;

#line 340
    thread WaterBed_0 _S516 = _S514;

#line 340
    float3 _S517 = refractedRadiance_0(&_S515, _S504, _S503, noTable_words_0, &_S516, _S510, _S511, &kernelContext_33);

#line 340
    bool _S518;


    if((_S505->opticalDetail_0.w) > 0.5)
    {

#line 343
        _S518 = (_S514.bentDepth_0) > 0.0;

#line 343
    }
    else
    {

#line 343
        _S518 = false;

#line 343
    }

#line 343
    float3 refracted_0;

#line 343
    if(_S518)
    {

        int3 _S519 = int3(_S514.bentPixel_0, int(0));

#line 346
        float3 _S520 = untonemap_1((((&kernelContext_33)->water_0->refraction_0).read(vec<uint,2>(((_S519)).xy), uint(((_S519)).z))).xyz, &kernelContext_33);
        float3 _S521 = exp(- _S505->extinction_0.xyz * float3(_S514.path_0) );

#line 347
        float3 _S522 = withoutAir_0(_S504, _S503, _S520, _S514.bed_0, &kernelContext_33);

#line 347
        refracted_0 = max(_S517 + (_S522 - _S520) * _S521, float3(0.0) );

#line 343
    }
    else
    {

#line 343
        refracted_0 = _S517;

#line 343
    }

#line 343
    float _S523 = waterFresnel_0(_S504, _S503, _S507.normal_1, _S506);

#line 352
    float3 _S524 = _S510 * float3((&kernelContext_33)->push_0->sun_0.w) ;

#line 352
    float _S525 = sunHighlight_0(_S504, _S503, _S502.normal_0, _S507.normal_1, _S506, _S507.unresolvedSlope_0, &kernelContext_33);

#line 352
    float3 _S526 = _S524 * float3(_S525) ;

#line 352
    float3 _S527 = reflectedWorld_0(_S504, _S503, _S502.world_1, _S507.normal_1, _S506, _S507.unresolvedSlope_0, &kernelContext_33);

#line 352
    thread VertexOutput_0 _S528;

#line 352
    (&_S528)->clip_0 = clip_1;

#line 352
    (&_S528)->world_2 = _S502.world_1;

#line 352
    (&_S528)->normal_2 = _S502.normal_0;

#line 352
    (&_S528)->color_1 = _S502.color_0;

#line 352
    thread WaterBed_0 _S529 = _S514;

#line 352
    WaterFoam_0 _S530 = waterFoam_0(&_S528, _S504, _S503, &_S529, 0.0, &kernelContext_33);



    thread WaterFoam_0 foam_3 = _S530;
    float _S531 = _S505->sea_0.w;

#line 357
    (&foam_3)->total_0 = (&foam_3)->total_0 * _S531;
    (&foam_3)->base_0 = (&foam_3)->base_0 * _S531;
    float _S532 = saturate(dot(_S502.normal_0, - (&kernelContext_33)->push_0->light_0.xyz));

#line 359
    thread WaterFoam_0 _S533 = foam_3;

#line 359
    float3 _S534 = foamRadiance_0(&_S533, _S510, _S532, &kernelContext_33);

#line 359
    float _S535;
    if(_S514.hasBed_0)
    {

#line 360
        _S535 = swashCoverage_0((&foam_3)->filmColumn_0, saturate((&foam_3)->total_0));

#line 360
    }
    else
    {

#line 360
        _S535 = 1.0;

#line 360
    }

#line 360
    float3 _S536 = throughFog_0(_S504, _S503, _S502.world_1, float3((1.0 - _S523))  * refracted_0 + _S526, _S527, _S523, _S534, (&foam_3)->total_0, &kernelContext_33);

#line 360
    float3 _S537 = tonemap_0(_S536, &kernelContext_33);

#line 360
    pixelOutput_0 _S538 = { float4(_S537, _S535) };

    return _S538;
}

)cy_msl");

}  // namespace cy::sample::world
