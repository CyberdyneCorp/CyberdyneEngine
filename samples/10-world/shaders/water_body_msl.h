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

/// body_vertex.metal, 1929 bytes.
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
    float4 flow_0 [[user(TEXCOORD_3)]];
    float4 shape_0 [[user(TEXCOORD_4)]];
};


#line 3268
struct vertexInput_0
{
    float3 position_0 [[attribute(0)]];
    float4 flow_1 [[attribute(1)]];
    float4 shape_1 [[attribute(2)]];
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


#line 67 "water_body.slang"
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_1;
    float3 color_1;
    float4 flow_2;
    float4 shape_2;
};


#line 453 "core"
[[vertex]] bodyVertex_Result_0 bodyVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 90 "water_body.slang"
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_1 = float3(0.0, 1.0, 0.0);

    (&output_0)->color_1 = float3(0.01999999955296516, 0.0, 0.0);
    (&output_0)->flow_2 = _S1.flow_1;
    (&output_0)->shape_2 = _S1.shape_1;

#line 99
    thread bodyVertex_Result_0 _S3;

#line 99
    (&_S3)->clip_0 = output_0.clip_1;

#line 99
    (&_S3)->world_0 = output_0.world_1;

#line 99
    (&_S3)->normal_0 = output_0.normal_1;

#line 99
    (&_S3)->color_0 = output_0.color_1;

#line 99
    (&_S3)->flow_0 = output_0.flow_2;

#line 99
    (&_S3)->shape_0 = output_0.shape_2;

#line 99
    return _S3;
}

)cy_msl";

/// lake_fragment.metal, 96382 bytes.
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


#line 49 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct WaterBodySurface_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> fog_0;
    WaterParams_0 device* params_0;
    texture2d<float, access::sample> sunMap_0;
    float4 device* sun_0;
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
    WaterBodySurface_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
    float surfaceLevel_0;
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


#line 7 "water_air.slang"
float4 BodyFog_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

#line 7
    int3 _S16 = int3(coordinate_1, int(0));

#line 7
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


#line 7 "water_air.slang"
float4 BodyFog_texel_2(int2 coordinate_2, KernelContext_0 thread* kernelContext_5)
{

#line 7
    int3 _S31 = int3(coordinate_2, int(0));

#line 7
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


#line 13 "water_sun.slang"
float sunInMap_0(uint index_5, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_9)
{
    float2 _S132 = kernelContext_9->water_0->sun_0[int(6)].xy;
    float side_0 = kernelContext_9->water_0->sun_0[int(4)].y;
    float bias_0 = kernelContext_9->water_0->sun_0[int(4)].x;
    float2 uv_0 = place_0.xy;

#line 18
    float2 uv_1;

#line 18
    float2 corner_1;

#line 18
    float side_1;

#line 18
    float bias_1;
    if(index_5 < count_0)
    {
        uint _S133 = 2U * index_5;

#line 21
        float4 _S134 = kernelContext_9->water_0->sun_0[7U + _S133];

        float _S135 = _S134.x;

#line 23
        float bias_2 = bias_0 * (side_0 / (kernelContext_9->water_0->sun_0[int(5)].w * _S135));
        float _S136 = kernelContext_9->water_0->sun_0[int(5)].w;
        float2 _S137 = kernelContext_9->water_0->sun_0[8U + _S133].xy;

#line 25
        uv_1 = uv_0 * float2(_S135)  + _S134.yz;

#line 25
        side_1 = _S136;

#line 25
        corner_1 = _S137;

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
        corner_1 = _S132;

#line 19
        bias_1 = bias_0;

#line 19
    }

#line 19
    bool _S138;

#line 28
    if(any(uv_1 < (float2(0.0) )))
    {

#line 28
        _S138 = true;

#line 28
    }
    else
    {

#line 28
        _S138 = any(uv_1 > (float2(1.0) ));

#line 28
    }

#line 28
    if(_S138)
    {

#line 29
        return 1.0;
    }

#line 30
    float2 _S139 = uv_1 * float2(side_1)  - float2(0.5) ;
    float2 _S140 = floor(_S139);

#line 31
    int2 _S141 = int2(_S140);
    float2 _S142 = _S139 - _S140;

#line 32
    uint tap_0 = 0U;

#line 32
    float lit_0 = 0.0;

    for(;;)
    {

)cy_msl",
    R"cy_msl(#line 34
        if(tap_0 < 4U)
        {
        }
        else
        {

#line 34
            break;
        }
        int2 _S143 = int2(int(tap_0 & 1U), int(tap_0 >> 1U));

        float2 _S144 = mix(float2(1.0)  - _S142, _S142, float2(_S143));
        int3 _S145 = int3(int2(corner_1) + clamp(_S141 + _S143, int2(int(0)) , int2((int(side_1) - int(1))) ), int(0));

#line 39
        float _S146;
        if((place_0.z + bias_1) >= ((kernelContext_9->water_0->sunMap_0).read(vec<uint,2>(((_S145)).xy), uint(((_S145)).z)).x))
        {

#line 40
            _S146 = _S144.x * _S144.y;

#line 40
        }
        else
        {

#line 40
            _S146 = 0.0;

#line 40
        }

#line 40
        float lit_1 = lit_0 + _S146;

#line 34
        tap_0 = tap_0 + 1U;

#line 34
        lit_0 = lit_1;

#line 34
    }

#line 42
    return lit_0;
}


float sunReaches_0(float3 world_1, KernelContext_0 thread* kernelContext_10)
{

#line 46
    bool _S147;

    if((kernelContext_10->water_0->sun_0[int(4)].z) < 0.5)
    {

#line 49
        return 1.0;
    }

#line 50
    float4 _S148 = float4(world_1, 1.0);
    float _S149 = dot(kernelContext_10->water_0->sun_0[int(3)], _S148);
    if(_S149 <= 0.0)
    {

#line 53
        return 1.0;
    }
    float3 _S150 = float3(dot(kernelContext_10->water_0->sun_0[int(0)], _S148), dot(kernelContext_10->water_0->sun_0[int(1)], _S148), dot(kernelContext_10->water_0->sun_0[int(2)], _S148)) / float3(_S149) ;
    uint _S151 = min(uint(kernelContext_10->water_0->sun_0[int(5)].x), 4U);
    float _S152 = length(world_1);

#line 57
    uint index_6 = 0U;

    for(;;)
    {

#line 59
        bool _S153 = index_6 < _S151;

#line 59
        _S147 = _S153;

#line 59
        bool _S154;

#line 59
        if(_S153)
        {

#line 59
            _S154 = _S152 >= (kernelContext_10->water_0->sun_0[7U + 2U * index_6].w);

#line 59
        }
        else
        {

#line 59
            _S154 = false;

#line 59
        }

#line 59
        if(_S154)
        {
        }
        else
        {

#line 59
            break;
        }

#line 59
        index_6 = index_6 + 1U;

#line 59
    }

#line 59
    float own_0;


    if(_S147)
    {
        float _S155 = kernelContext_10->water_0->sun_0[7U + 2U * index_6].w;
        float _S156 = max(_S155 * kernelContext_10->water_0->sun_0[int(5)].y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((_S152 - (_S155 - _S156)) / _S156);
        if((index_6 + 1U) == _S151)
        {

#line 67
            own_0 = kernelContext_10->water_0->sun_0[int(5)].z;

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
        float _S157 = sunInMap_0(index_6, _S151, _S150, kernelContext_10);

#line 70
        lit_2 = own_0 * _S157;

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
        float _S158 = 1.0 - own_0;

#line 73
        float _S159 = sunInMap_0(index_6 + 1U, _S151, _S150, kernelContext_10);

#line 73
        lit_2 = lit_2 + _S158 * _S159;

#line 72
    }

    return lit_2;
}


#line 28 "water_shading.slang"
float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_11)
{
    if((kernelContext_11->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_11->push_0->ambient_0.w) ;
    }
    float3 _S160 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S160 / (float3(1.0)  - _S160);
}


#line 28
float3 untonemap_1(float3 display_1, KernelContext_0 thread* kernelContext_12)
{
    if((kernelContext_12->push_0->ambient_0.w) > 0.0)
    {
        return display_1 / float3(kernelContext_12->push_0->ambient_0.w) ;
    }
    float3 _S161 = min(pow(saturate(display_1), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S161 / (float3(1.0)  - _S161);
}


#line 313
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S162 = roughness_0 * roughness_0;

    float _S163 = _S162 / max(_S162, 1.0 - (1.0 - _S162) * normalDotHalf_0 * normalDotHalf_0);
    return _S163 * _S163;
}


#line 269 "water_body.slang"
float sunOnRipples_0(float3 normal_0, float3 toEye_0, float unresolvedSlope_0, KernelContext_0 thread* kernelContext_13)
{

    float _S164 = saturate(dot(normal_0, normalize(- kernelContext_13->push_0->light_0.xyz + toEye_0)));
    float _S165 = 0.5 * unresolvedSlope_0;

#line 273
    float _S166 = 0.0020000000949949 + _S165;
    float _S167 = 0.02999999932944775 + _S165;


    return (0.89999997615814209 * boundedWaterHighlight_0(_S164, sqrt(_S166)) * min(0.00300000002607703 / _S166, 1.0) + 0.10000000149011612 * boundedWaterHighlight_0(_S164, sqrt(_S167)) * min(0.02999999932944775 / _S167, 1.0)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_13->push_0->light_0.y);
}


#line 149 "water_shading.slang"
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 579
float bubbleHoles_0(float2 p_0, float openness_0)
{
    float2 _S168 = floor(p_0);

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

)cy_msl",
    R"cy_msl(#line 585
                break;
            }
            float2 _S169 = _S168 + float2(float(x_5), float(y_4));

            float3 _S170 = float3((hashPcg3d_0(uint3(int3(int2(_S169) + int2(int(4096)) , int(7))))) >> (uint3(8U) )) * float3(5.9604644775390625e-08) ;

            float _S171 = openness_0 * (0.34999999403953552 + 0.44999998807907104 * _S170.z);
            float _S172 = max(hole_0, 1.0 - smoothstep(0.55000001192092896 * _S171, _S171, length(p_0 - (_S169 + float2(0.15000000596046448)  + float2(0.69999998807907104)  * _S170.xy))));

#line 585
            int x_6 = x_5 + int(1);

#line 585
            hole_0 = _S172;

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


#line 602
float foamLace_0(float2 xz_1, float seconds_1, float pixelMetres_0)
{
    float3 _S173 = float3(xz_1 * float2(0.89999997615814209) , seconds_1 * 0.05000000074505806);
    float2 _S174 = float2(valueNoise_0(_S173), valueNoise_0(_S173 + float3(31.0) )) - float2(0.5) ;
    float _S175 = smoothstep(0.15000000596046448, 0.85000002384185791, valueNoise_0(float3(xz_1 * float2(0.44999998807907104)  + float2(57.0) , seconds_1 * 0.03999999910593033)));

    array<float, int(2)> _S176 = { 0.2199999988079071, 0.75 };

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
        float2 _S177 = float2(0.10999999940395355, -0.07000000029802322) * float2(seconds_1) ;

#line 611
        float _S178;

#line 611
        if(i_0 == 0U)
        {

#line 611
            _S178 = 1.0;

#line 611
        }
        else
        {

#line 611
            _S178 = 0.60000002384185791;

#line 611
        }



        float lace_1 = lace_0 * mix(0.60000002384185791, 1.0 - bubbleHoles_0((xz_1 + _S174 * float2((0.80000001192092896 * _S176[i_0])) ) / float2(_S176[i_0])  + _S177 * float2(_S178)  + float2((float(i_0) * 17.29999923706054688)) , mix(0.55000001192092896, 1.14999997615814209, _S175)), 1.0 - smoothstep(0.18000000715255737, 0.40000000596046448, pixelMetres_0 / _S176[i_0]));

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
    bool _S179;

    if(i_1 == int(1))
    {

#line 77
        _S179 = true;

#line 77
    }
    else
    {

#line 77
        _S179 = i_1 == int(5);

#line 77
    }

#line 77
    float _S180;

#line 77
    if(_S179)
    {

#line 77
        _S180 = 0.5;

#line 77
    }
    else
    {

#line 77
        _S180 = -0.5;

#line 77
    }

#line 77
    return _S180;
}




float shoreTapZ_0(int i_2)
{

#line 83
    bool _S181;
    if(i_2 == int(0))
    {

#line 84
        _S181 = true;

#line 84
    }
    else
    {

#line 84
        _S181 = i_2 == int(3);

#line 84
    }

#line 84
    if(_S181)
    {

#line 85
        return 0.0;
    }

#line 85
    float _S182;

    if(i_2 < int(3))
    {

#line 87
        _S182 = 0.86602538824081421;

#line 87
    }
    else
    {

#line 87
        _S182 = -0.86602538824081421;

#line 87
    }

#line 87
    return _S182;
}


#line 98
bool shoreTapUsable_0(float tapHeight_0, float centreBedHeight_0, float apartMetres_0)
{

#line 99
    float rise_0 = tapHeight_0 - centreBedHeight_0;

#line 99
    bool _S183;
    if(rise_0 <= 1.39999997615814209)
    {

#line 100
        _S183 = rise_0 >= -1.39999997615814209;

#line 100
    }
    else
    {

#line 100
        _S183 = false;

#line 100
    }

#line 100
    if(_S183)
    {

#line 100
        _S183 = apartMetres_0 <= 5.59999990463256836;

#line 100
    }
    else
    {

#line 100
        _S183 = false;

#line 100
    }

#line 100
    return _S183;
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

)cy_msl",
    R"cy_msl(#line 27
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
    float _S184 = 0.47999998927116394 + 0.51999998092651367 * crest_0;

#line 51
    float source_0;
    if(coastalTag_0 >= 0.99989998340606689)
    {

#line 53
        if(coastalTag_0 > 1.0)
        {

#line 53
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
        source_0 = _S184;

#line 52
    }



    return wet_0 * edge_0 * source_0 * (0.10000000149011612 + 0.89999997615814209 * lace_3);
}


#line 11
float swashCoverage_0(float column_3, float foam_2)
{


    float t_1 = saturate(column_3 * 5.0);

    float film_0 = t_1 * t_1 * (3.0 - 2.0 * t_1);
    float _S185 = (1.0 - film_0) * foam_2;

#line 18
    float _S186;

#line 18
    if(t_1 < 0.10000000149011612)
    {

#line 18
        _S186 = t_1 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S186 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S185 * _S186;
}


#line 16 "water_shading.slang"
float3 tonemap_0(float3 radiance_1, KernelContext_0 thread* kernelContext_14)
{
    if((kernelContext_14->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_1 * float3(kernelContext_14->push_0->ambient_0.w) , float3(65504.0) );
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
    float3 world_2 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
    float4 flow_0 [[user(TEXCOORD_3)]];
    float4 shape_3 [[user(TEXCOORD_4)]];
};


#line 157
struct SurfaceDetail_0
{
    float3 normal_2;
    float folding_0;
    float unresolvedSlope_1;
};


#line 157
SurfaceDetail_0 detailSurface_0(WaterParams_0 device* _S187, uint _S188, float3 _S189, float2 _S190, KernelContext_0 thread* kernelContext_15)
{

#line 157
    WaterParams_0 device* _S191 = _S187+_S188;

#line 183
    float2 _S192 = dfdx(_S190);
    float2 _S193 = dfdy(_S190);
    float _S194 = length(_S190 - kernelContext_15->push_0->eye_0.xz);

#line 185
    float4 _S195 = _S191->mesh_0;
    float _S196 = max(_S191->mesh_0.x, _S191->mesh_0.y * _S194);
    float _S197 = _S191->mesh_0.z;

#line 187
    float _S198;

#line 187
    if(_S197 > 0.0)
    {

#line 187
        _S198 = 1.0 - smoothstep(0.5 * _S197, _S197, _S194);

#line 187
    }
    else
    {

#line 187
        _S198 = 1.0;

#line 187
    }

    float2 _S199 = float2(0.0) ;

#line 194
    thread SurfaceDetail_0 result_5;
    (&result_5)->folding_0 = 0.0;
    (&result_5)->unresolvedSlope_1 = 0.0;

#line 196
    float4 _S200 = _S191->sea_0;


    uint _S201 = max(uint(_S191->sea_0.z), 1U);
    float _S202 = sqrt(float(_S201));

#line 200
    uint n_0 = 0U;

#line 200
    float2 carried_0 = _S190;

#line 200
    float2 slope_0 = _S199;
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

        thread float4 train_0 = _S191->ripples_0[47U - n_0];
        train_0.w = train_0.w * _S202;
        float _S203 = length(train_0.xy);
        float _S204 = max(_S203, 0.00009999999747379);

#line 207
        float _S205 = 6.28318548202514648 / _S204;
        float _S206 = _S198 * smoothstep(3.0, 5.0, _S205 / _S196);

        float _S207 = 1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(train_0.xy, _S192)), abs(dot(train_0.xy, _S193))));



        float _S208 = _S195.w;

#line 214
        float _S209 = train_0.w * mix(_S208, 1.0, _S206);
        (&result_5)->unresolvedSlope_1 = (&result_5)->unresolvedSlope_1 + (1.0 - _S207) * 0.5 * _S209 * _S209 * _S203 * _S203;

#line 215
        bool _S210;


        if(_S206 >= 1.0)
        {

#line 218
            _S210 = true;

#line 218
        }
        else
        {

#line 218
            _S210 = _S207 <= 0.0;

#line 218
        }

#line 218
        if(_S210)
        {

#line 219
            n_0 = n_0 + _S201;

#line 201
            continue;
        }

#line 220
        float _S211 = train_0.w * (1.0 - _S206) * _S208;
        float _S212 = dot(train_0.xy, carried_0) + train_0.z;
        float _S213 = _S211 * _S207;
        float _S214 = sin(_S212);
        float2 slope_1 = slope_0 - train_0.xy * float2((_S213 * _S214)) ;
        float _S215 = _S200.y;

#line 225
        float2 carried_1 = carried_0 - train_0.xy * float2((3.0 * _S215 * _S211 * _S214 / _S204)) ;

        if(_S205 > 0.30000001192092896)
        {
            (&result_5)->folding_0 = (&result_5)->folding_0 + _S215 * _S213 * _S203 * cos(_S212) * smoothstep(0.30000001192092896, 1.0, _S205);

#line 227
        }

#line 227
        carried_0 = carried_1;

#line 227
        slope_0 = slope_1;

#line 201
        n_0 = n_0 + _S201;

#line 201
    }

#line 234
    if((_S189.y) < 0.0)
    {

#line 234
        _S198 = -1.0;

)cy_msl",
    R"cy_msl(#line 234
    }
    else
    {

#line 234
        _S198 = 1.0;

#line 234
    }
    float3 _S216 = _S189 * float3(_S198) ;

    float2 _S217 = - _S216.xz / float2(max(_S216.y, 0.05000000074505806))  + slope_0;
    (&result_5)->normal_2 = normalize(float3(- _S217.x, 1.0, - _S217.y)) * float3(_S198) ;
    return result_5;
}


#line 239
SurfaceDetail_0 windRipples_0(WaterParams_0 device* _S218, uint _S219, float3 _S220, float2 _S221, KernelContext_0 thread* kernelContext_16)
{

#line 239
    WaterParams_0 device* _S222 = _S218+_S219;

#line 9 "water_ripples.slang"
    float2 _S223 = _S221 + _S222->opticalDetail_0.yz;
    float _S224 = _S222->surface_0.y;
    float3 _S225 = float3(_S223 * float2(0.31000000238418579) , _S224 * 0.05000000074505806);
    float3 _S226 = float3(_S223 * float2(0.08299999684095383) , _S224 * 0.01999999955296516);

#line 12
    float2 _S227 = float2(0.5) ;

#line 12
    SurfaceDetail_0 _S228 = detailSurface_0(_S218, _S219, _S220, _S221 + (float2(0.89999997615814209)  * (float2(valueNoise_0(_S225), valueNoise_0(_S225 + float3(19.0) )) - _S227) + float2(4.0)  * (float2(valueNoise_0(_S226), valueNoise_0(_S226 + float3(43.0) )) - _S227)), kernelContext_16);


    thread SurfaceDetail_0 detail_0 = _S228;


    float _S229 = mix(0.34999999403953552, 1.25, smoothstep(0.25, 0.75, 0.5 * valueNoise_0(float3(_S223 * float2(0.03500000014901161) , _S224 * 0.05999999865889549)) + 0.5 * valueNoise_0(float3(_S223 * float2(0.10999999940395355)  + float2(7.0) , _S224 * 0.10999999940395355))));
    (&detail_0)->normal_2 = normalize(float3((&detail_0)->normal_2.x * _S229, (&detail_0)->normal_2.y, (&detail_0)->normal_2.z * _S229));

    (&detail_0)->unresolvedSlope_1 = (&detail_0)->unresolvedSlope_1 * (_S229 * _S229);
    return detail_0;
}


#line 67 "water_body.slang"
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_3;
    float3 normal_3;
    float3 color_1;
    float4 flow_1;
    float4 shape_4;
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


#line 281 "water_body.slang"
struct BodyLight_0
{
    float3 own_2;
    float3 reflected_0;
    float fresnel_0;
    float3 direct_1;
    WaterBed_0 bed_1;
};


#line 281
float3 worldAt_0(WaterParams_0 device* _S230, uint _S231, float2 _S232, float _S233)
{

#line 281
    WaterParams_0 device* _S234 = _S230+_S231;

#line 75 "water_shading.slang"
    float4 _S235 = float4(_S232.x * 2.0 / _S234->viewport_0.x - 1.0, 1.0 - _S232.y * 2.0 / _S234->viewport_0.y, _S233, 1.0);



    return float3(dot(_S234->inverse0_0, _S235), dot(_S234->inverse1_0, _S235), dot(_S234->inverse2_0, _S235)) / float3(dot(_S234->inverse3_0, _S235)) ;
}


#line 79
int2 clampPixel_0(WaterParams_0 device* _S236, uint _S237, int2 _S238)
{



    return clamp(_S238, int2(int(0), int(0)), int2((_S236+_S237)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 84
WaterBed_0 findWaterBed_0(const VertexOutput_0 thread* _S239, WaterParams_0 device* _S240, uint _S241, float3 _S242, float3 _S243, KernelContext_0 thread* kernelContext_17)
{

#line 84
    WaterParams_0 device* _S244 = _S240+_S241;

#line 350
    thread WaterBed_0 result_6;

#line 350
    float4 _S245 = _S239->clip_0;
    int2 _S246 = int2(_S239->clip_0.xy);

#line 351
    (&result_6)->pixel_0 = _S246;
    int3 _S247 = int3(_S246, int(0));

#line 352
    float _S248 = ((kernelContext_17->water_0->refractionDepth_0).read(vec<uint,2>(((_S247)).xy), uint(((_S247)).z)).x);
    bool _S249 = _S248 > 0.0;

#line 353
    (&result_6)->hasBed_0 = _S249;

#line 353
    float2 _S250 = float2(0.5) ;

#line 353
    float3 _S251 = worldAt_0(_S240, _S241, float2(_S246) + _S250, _S248);

    (&result_6)->straightBed_0 = _S251;

#line 355
    float _S252;
    if(_S249)
    {

#line 356
        _S252 = max(_S239->world_3.y - _S251.y, 0.0);

#line 356
    }
    else
    {

#line 356
        _S252 = 10000.0;

#line 356
    }

#line 356
    (&result_6)->column_4 = _S252;

    float3 _S253 = dfdx(_S251);
    float3 _S254 = dfdy(_S251);
    (&result_6)->footprint_0 = max(length(_S253.xz), length(_S254.xz));
    float3 _S255 = cross(_S253, _S254);
    float _S256 = abs(_S255.y) / max(length(_S255), 9.99999997475242708e-07);
    if((&result_6)->hasBed_0)
    {

#line 363
        _S252 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S256);

#line 363
    }
    else
    {

#line 363
        _S252 = 0.0;

#line 363
    }

#line 363
    (&result_6)->wall_0 = _S252;

    if((&result_6)->hasBed_0)
    {

#line 365
        _S252 = _S244->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, (&result_6)->column_4));

#line 365
    }
    else
    {

#line 365
        _S252 = 0.0;

#line 365
    }

#line 364
    (&result_6)->shallow_0 = _S252;



    float2 _S257 = _S242.xz;

#line 368
    float _S258 = _S244->viewport_0.z;

#line 368
    float2 _S259 = _S257 * float2(_S258)  * float2(saturate((&result_6)->column_4 * 0.5)) ;
    float2 _S260 = (_S243.xz - _S257) * float2((_S252 * 0.25999999046325684 * _S258)) ;
    float2 _S261 = _S259 + _S260;

#line 370
    (&result_6)->bend_0 = _S261;

#line 370
    int2 _S262 = clampPixel_0(_S240, _S241, (&result_6)->pixel_0 + int2(round(_S261)));
    (&result_6)->bentPixel_0 = _S262;
    int3 _S263 = int3(_S262, int(0));

#line 372
    float _S264 = ((kernelContext_17->water_0->refractionDepth_0).read(vec<uint,2>(((_S263)).xy), uint(((_S263)).z)).x);

#line 372
    (&result_6)->bentDepth_0 = _S264;

#line 372
    bool _S265;

    if(_S264 > (_S245.z))
    {

#line 374
        _S265 = true;

#line 374
    }
    else
    {

#line 374
        if((&result_6)->hasBed_0)
        {

#line 374
            _S265 = ((&result_6)->bentDepth_0) <= 0.0;

#line 374
        }
        else
        {

#line 374
            _S265 = false;

#line 374
        }

#line 374
    }

#line 374
    if(_S265)
    {
        (&result_6)->bentPixel_0 = (&result_6)->pixel_0;
        (&result_6)->bentDepth_0 = _S248;

#line 374
    }

#line 374
    float3 _S266 = worldAt_0(_S240, _S241, float2((&result_6)->bentPixel_0) + _S250, (&result_6)->bentDepth_0);

#line 379
    (&result_6)->bed_0 = _S266;
    if(((&result_6)->bentDepth_0) > 0.0)
    {

#line 380
        _S252 = length((&result_6)->bed_0 - _S239->world_3);

#line 380
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 380
        _S252 = 10000.0;

#line 380
    }

#line 380
    (&result_6)->path_0 = _S252;
    return result_6;
}


#line 381
float3 shallowBedFilter_0(WaterParams_0 device* _S267, uint _S268, float2 _S269, float _S270, float _S271, float _S272, float3 _S273, KernelContext_0 thread* kernelContext_18)
{

#line 93
    float2 _S274 = clamp(_S269, float2(0.0) , (_S267+_S268)->viewport_0.xy - float2(1.0) );
    int2 _S275 = int2(floor(_S274));
    float2 _S276 = fract(_S274);
    float _S277 = clamp(0.34999999403953552 + _S272, 0.34999999403953552, 1.29999995231628418);
    float3 _S278 = float3(0.0) ;

#line 97
    int y_5 = int(0);

#line 97
    float3 sum_0 = _S278;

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

#line 99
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
            int2 _S279 = clampPixel_0(_S267, _S268, _S275 + int2(x_8, y_5));


            int3 _S280 = int3(_S279, int(0));

#line 104
            float _S281 = ((kernelContext_18->water_0->refractionDepth_0).read(vec<uint,2>(((_S280)).xy), uint(((_S280)).z)).x);

#line 104
            bool _S282;
            if(_S281 <= 0.0)
            {

#line 105
                _S282 = true;

#line 105
            }
            else
            {

#line 105
                _S282 = _S281 > _S270;

#line 105
            }

#line 105
            if(_S282)
            {

#line 106
                x_8 = x_8 + int(1);

#line 101
                continue;
            }

#line 101
            float3 _S283 = worldAt_0(_S267, _S268, float2(_S279) + float2(0.5) , _S281);

#line 107
            float _S284 = _S283.y;
            if(_S284 > (kernelContext_18->surfaceLevel_0 + 0.05999999865889549))
            {

#line 109
                x_8 = x_8 + int(1);

#line 101
                continue;
            }

#line 110
            float _S285 = 1.0 - smoothstep(0.10000000149011612, _S277, abs(_S284 - _S271));

#line 110
            float _S286;
            if(x_8 == int(0))
            {

#line 111
                _S286 = 1.0 - _S276.x;

#line 111
            }
            else
            {

#line 111
                _S286 = _S276.x;

#line 111
            }

#line 111
            float _S287;

#line 111
            if(y_5 == int(0))
            {

#line 111
                _S287 = 1.0 - _S276.y;

#line 111
            }
            else
            {

#line 111
                _S287 = _S276.y;

#line 111
            }

#line 111
            float _S288 = _S286 * _S287 * _S285;

#line 111
            float3 _S289 = untonemap_1(((kernelContext_18->water_0->refraction_0).read(vec<uint,2>(((_S280)).xy), uint(((_S280)).z))).xyz, kernelContext_18);

            float total_3 = total_2 + _S288;

#line 113
            sum_1 = sum_1 + float3(_S288)  * _S289;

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
        sum_0 = _S273;

#line 116
    }

#line 116
    return sum_0;
}


#line 116
float causticFocus_0(WaterParams_0 device* _S290, uint _S291, float2 _S292, float _S293, float _S294)
{

#line 116
    WaterParams_0 device* _S295 = _S290+_S291;

#line 116
    float4 _S296 = _S295->caustic_0;

#line 134
    uint _S297 = min(uint(_S295->caustic_0.x), 16U);

#line 134
    uint index_7 = 0U;

#line 134
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 135
        if(index_7 < _S297)
        {
        }
        else
        {

#line 135
            break;
        }


        float _S298 = _S295->trains_0[index_7].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S298 * _S294 * 0.63661974668502808) * _S295->trains_0[index_7].w * _S298 * _S298 * cos(dot(_S295->trains_0[index_7].xy, _S292) * _S298 + _S295->phases_0[index_7 / 4U][index_7 % 4U]);

#line 135
        index_7 = index_7 + 1U;

#line 135
        laplacian_0 = laplacian_1;

#line 135
    }

#line 144
    return min(1.0 / max(abs(1.0 + _S293 * _S295->surface_0.w * laplacian_0), 0.00009999999747379), _S296.y);
}


#line 144
float causticGain_0(WaterParams_0 device* _S299, uint _S300, const WaterBed_0 thread* _S301, float3 _S302, KernelContext_0 thread* kernelContext_19)
{

#line 144
    WaterParams_0 device* _S303 = _S299+_S300;

#line 144
    float3 _S304 = _S301->bed_0;

#line 388
    float _S305 = max(kernelContext_19->surfaceLevel_0 - _S301->bed_0.y, 0.0);
    float3 _S306 = _S302 * float3(saturate(- kernelContext_19->push_0->light_0.y)) ;
    float3 _S307 = float3(1.0) ;

#line 390
    float _S308 = dot(_S306, _S307) / max(dot(_S306 + kernelContext_19->push_0->ambient_0.xyz, _S307), 9.99999997475242708e-07);
    float _S309 = exp(- _S303->extinction_0.y * _S305);

#line 391
    float _S310 = _S301->shallow_0;


    bool _S311 = (_S301->shallow_0) > 0.0;

#line 394
    float focus_0;

    if(_S311)
    {

)cy_msl",
    R"cy_msl(#line 396
        focus_0 = mix(_S301->footprint_0, max(_S301->footprint_0, 0.34999999403953552 + 0.15999999642372131 * _S305), _S310);

#line 396
    }
    else
    {

#line 396
        focus_0 = _S301->footprint_0;

#line 396
    }

#line 396
    float _S312 = causticFocus_0(_S299, _S300, _S304.xz, _S305, focus_0);


    if(_S311)
    {

#line 399
        focus_0 = 1.0 + (_S312 - 1.0) * (1.0 - 0.46000000834465027 * _S310);

#line 399
    }
    else
    {

#line 399
        focus_0 = _S312;

#line 399
    }



    return 1.0 + _S303->surface_0.z * _S308 * _S309 * (focus_0 - 1.0);
}


#line 403
float3 refractedRadiance_0(const VertexOutput_0 thread* _S313, WaterParams_0 device* _S314, uint _S315, float4 device* _S316, const WaterBed_0 thread* _S317, float3 _S318, float3 _S319, KernelContext_0 thread* kernelContext_20)
{

#line 403
    WaterParams_0 device* _S320 = _S314+_S315;

#line 403
    float _S321 = _S317->shallow_0;

#line 437
    bool _S322 = (_S317->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_0;



    if(_S322)
    {

#line 441
        bedRadiance_0 = _S320->extinction_0.xyz * (float3(1.0)  - float3(_S321)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_0 = _S320->extinction_0.xyz;

#line 441
    }

    float3 _S323 = exp(- bedRadiance_0 * float3(_S317->path_0) );
    int3 _S324 = int3(_S317->bentPixel_0, int(0));

#line 444
    float3 _S325 = untonemap_1(((kernelContext_20->water_0->refraction_0).read(vec<uint,2>(((_S324)).xy), uint(((_S324)).z))).xyz, kernelContext_20);
    if((_S317->bentDepth_0) > 0.0)
    {
        if(_S322)
        {

#line 447
            float3 _S326 = shallowBedFilter_0(_S314, _S315, float2(_S317->pixel_0) + _S317->bend_0, _S313->clip_0.z, _S317->bed_0.y, _S317->footprint_0, _S325, kernelContext_20);

#line 447
            bedRadiance_0 = mix(_S325, _S326, float3(_S321) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_0 = _S325;

#line 447
        }

#line 457
        if((_S320->surface_0.z) > 0.0)
        {

#line 457
            float _S327 = causticGain_0(_S314, _S315, _S317, _S318, kernelContext_20);

#line 457
            bedRadiance_0 = bedRadiance_0 * float3(_S327) ;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_0 = _S325;

#line 445
    }

#line 462
    return bedRadiance_0 * _S323 + (float3(1.0)  - _S323) * _S320->inScatter_0.xyz * _S319;
}


#line 462
CyFogAtPoint_0 fogTo_0(WaterParams_0 device* _S328, uint _S329, float3 _S330, KernelContext_0 thread* kernelContext_21)
{

#line 462
    WaterParams_0 device* _S331 = _S328+_S329;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_0;
    (&clear_0)->transmittance_0 = float3(1.0) ;
    (&clear_0)->inScattering_0 = float3(0.0) ;
    if((_S331->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_0;
    }

#line 16
    CyFogAtPoint_0 _S332 = cyFogAt_1(_S330, kernelContext_21);

    thread CyFogAtPoint_0 air_0 = _S332;

#line 18
    float3 _S333 = untonemap_1((&air_0)->inScattering_0, kernelContext_21);
    (&air_0)->inScattering_0 = _S333;
    return air_0;
}


#line 20
float3 withoutAir_0(WaterParams_0 device* _S334, uint _S335, float3 _S336, float3 _S337, KernelContext_0 thread* kernelContext_22)
{

#line 20
    CyFogAtPoint_0 _S338 = fogTo_0(_S334, _S335, _S337, kernelContext_22);

#line 39
    return max(_S336 - _S338.inScattering_0, float3(0.0) ) / max(_S338.transmittance_0, float3(0.01999999955296516) );
}


#line 39
float waterFresnel_0(WaterParams_0 device* _S339, uint _S340, float3 _S341, float3 _S342)
{

#line 39
    WaterParams_0 device* _S343 = _S339+_S340;

#line 512 "water_shading.slang"
    float _S344 = _S343->inScatter_0.w;
    float _S345 = 1.0 - saturate(dot(_S341, _S342));

#line 519
    return _S344 + (1.0 - _S344) * (pow(_S345, 5.0) / (1.0 + 2.59999990463256836 * _S343->caustic_0.z * _S343->caustic_0.w * _S345 * _S345));
}


#line 519
float3 oceanSkyProbe_0(WaterParams_0 device* _S346, uint _S347, float3 _S348, float _S349)
{

#line 519
    WaterParams_0 device* _S350 = _S346+_S347;

#line 305
    float _S351 = mix(clamp(_S348.y, -1.0, 1.0), 0.27000001072883606, _S349 * _S349);


    return mix(mix(_S350->probeHorizon_0.xyz, _S350->probeZenith_0.xyz, float3(sqrt(max(0.0, _S351))) ), _S350->probeGround_0.xyz, float3(saturate(- _S351)) );
}


#line 308
CyFogAtPoint_0 fogTo_1(WaterParams_0 device* _S352, uint _S353, float3 _S354, KernelContext_0 thread* kernelContext_23)
{

#line 308
    WaterParams_0 device* _S355 = _S352+_S353;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_1;
    (&clear_1)->transmittance_0 = float3(1.0) ;
    (&clear_1)->inScattering_0 = float3(0.0) ;
    if((_S355->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_1;
    }

#line 16
    CyFogAtPoint_0 _S356 = cyFogAt_0(_S354, kernelContext_23);

    thread CyFogAtPoint_0 air_1 = _S356;

#line 18
    float3 _S357 = untonemap_0((&air_1)->inScattering_0, kernelContext_23);
    (&air_1)->inScattering_0 = _S357;
    return air_1;
}


#line 20
CyFogAtPoint_0 fogBeforeSky_0(WaterParams_0 device* _S358, uint _S359, float3 _S360, KernelContext_0 thread* kernelContext_24)
{

#line 27
    if(((_S358+_S359)->opticalDetail_0.w) < 0.5)
    {

#line 27
        CyFogAtPoint_0 _S361 = fogTo_1(_S358, _S359, _S360, kernelContext_24);
        return _S361;
    }

#line 29
    int3 _S362 = int3(int(0), int(0), int(0));

#line 29
    float3 _S363 = ((kernelContext_24->water_0->fog_0).read(vec<uint,2>(((_S362)).xy), uint(((_S362)).z))).xyz;

#line 29
    CyFogAtPoint_0 _S364 = fogTo_1(_S358, _S359, (_S360 + _S363 * float3(max(0.30000001192092896 - dot(_S360, _S363), 0.0)) ) * float3(9000.0) , kernelContext_24);

    return _S364;
}


#line 111 "water_body.slang"
struct Traced_0
{
    float2 at_0;
    float seen_0;
};


#line 111
float3 projected_0(WaterParams_0 device* _S365, uint _S366, float3 _S367, float thread* _S368, KernelContext_0 thread* kernelContext_25)
{

#line 111
    WaterParams_0 device* _S369 = _S365+_S366;

#line 7 "water_picture.slang"
    float4 _S370 = float4(_S367, 1.0);
    float _S371 = dot(kernelContext_25->push_0->row3_0, _S370);

#line 8
    *_S368 = _S371;
    float3 _S372 = float3(dot(kernelContext_25->push_0->row0_0, _S370), dot(kernelContext_25->push_0->row1_0, _S370), dot(kernelContext_25->push_0->row2_0, _S370)) / float3(_S371) ;
    return float3((_S372.xy * float2(0.5, -0.5) + float2(0.5) ) * _S369->viewport_0.xy, _S372.z);
}


#line 10
float behind_0(WaterParams_0 device* _S373, uint _S374, float3 _S375, bool thread* _S376, KernelContext_0 thread* kernelContext_26)
{

#line 10
    WaterParams_0 device* _S377 = _S373+_S374;

#line 10
    int2 _S378 = clampPixel_0(_S373, _S374, int2(_S375.xy));

#line 17
    int3 _S379 = int3(_S378, int(0));

#line 17
    float _S380 = ((kernelContext_26->water_0->refractionDepth_0).read(vec<uint,2>(((_S379)).xy), uint(((_S379)).z)).x);
    bool _S381 = _S380 <= 0.0;

)cy_msl",
    R"cy_msl(#line 18
    *_S376 = _S381;



    float2 _S382 = float3((float2(_S378) + float2(0.5) ) / _S377->viewport_0.xy * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0).xy;

#line 22
    float _S383 = 1.0 / dot(_S377->inverse3_0, float4(_S382, max(_S380, 1.00000001168609742e-07), 1.0));
    float _S384 = 1.0 / dot(_S377->inverse3_0, float4(_S382, max(_S375.z, 1.00000001168609742e-07), 1.0));

#line 23
    float _S385;
    if(_S381)
    {

#line 24
        _S385 = -1.0;

#line 24
    }
    else
    {

#line 24
        _S385 = _S384 - _S383;

#line 24
    }

#line 24
    return _S385;
}


#line 24
bool climbs_0(WaterParams_0 device* _S386, uint _S387, float3 _S388, float2 _S389, float thread* _S390, KernelContext_0 thread* kernelContext_27)
{

#line 24
    int2 _S391 = clampPixel_0(_S386, _S387, int2(_S389));

#line 125 "water_body.slang"
    int3 _S392 = int3(_S391, int(0));

#line 125
    float _S393 = ((kernelContext_27->water_0->refractionDepth_0).read(vec<uint,2>(((_S392)).xy), uint(((_S392)).z)).x);

#line 125
    float3 _S394 = worldAt_0(_S386, _S387, float2(_S391) + float2(0.5) , max(_S393, 1.00000001168609742e-07));
    float3 _S395 = _S394 - _S388;
    *_S390 = _S395.y / max(length(_S395.xz), 0.10000000149011612);
    return _S393 > 0.0;
}


#line 128
Traced_0 goesOn_0(WaterParams_0 device* _S396, uint _S397, float3 _S398, float3 _S399, float2 _S400, KernelContext_0 thread* kernelContext_28)
{

#line 136
    thread Traced_0 result_7;
    (&result_7)->at_0 = _S400;
    (&result_7)->seen_0 = 0.0;
    float _S401 = _S399.y / max(length(_S399.xz), 0.05000000074505806);

#line 139
    float before_1 = -1000.0;

#line 139
    uint i_3 = 0U;

    for(;;)
    {

#line 141
        if(i_3 <= 6U)
        {
        }
        else
        {

#line 141
            break;
        }
        float _S402 = _S400.y;

#line 143
        float _S403 = _S402 * (1.0 - float(i_3) / 6.0);

#line 143
        float2 _S404 = float2(_S400.x, _S403);
        thread float climb_0;

#line 144
        bool _S405 = climbs_0(_S396, _S397, _S398, _S404, &climb_0, kernelContext_28);
        if(!_S405)
        {

#line 146
            break;
        }

#line 147
        if(climb_0 >= _S401)
        {
            float _S406 = saturate((climb_0 - _S401) / max(climb_0 - before_1, 0.00009999999747379));
            if(i_3 == 0U)
            {

#line 150
                before_1 = _S403;

#line 150
            }
            else
            {

#line 150
                before_1 = _S403 + _S406 * _S402 / 6.0;

#line 150
            }

#line 150
            (&result_7)->at_0.y = before_1;
            (&result_7)->seen_0 = 1.0;
            return result_7;
        }
        float _S407 = climb_0;
        (&result_7)->at_0 = _S404;
        (&result_7)->seen_0 = 1.0 - smoothstep(0.05000000074505806, 0.60000002384185791, _S401 - climb_0);

#line 141
        uint i_4 = i_3 + 1U;

#line 141
        before_1 = _S407;

#line 141
        i_3 = i_4;

#line 141
    }

#line 158
    return result_7;
}


#line 158
Traced_0 trace_0(WaterParams_0 device* _S408, uint _S409, float3 _S410, float3 _S411, KernelContext_0 thread* kernelContext_29)
{

#line 158
    float met_0;

#line 158
    bool _S412;

#line 158
    WaterParams_0 device* _S413 = _S408+_S409;

#line 163
    thread Traced_0 result_8;
    (&result_8)->at_0 = float2(0.0) ;
    (&result_8)->seen_0 = 0.0;
    thread float w0_0;
    thread float w1_0;

    float _S414 = dot(kernelContext_29->push_0->row3_0.xyz, _S411);
    float _S415 = dot(kernelContext_29->push_0->row3_0, float4(_S410, 1.0));

#line 170
    float past_0;
    if(_S414 < 0.0)
    {

#line 171
        past_0 = min(4000.0, 0.94999998807907104 * _S415 / - _S414);

#line 171
    }
    else
    {

#line 171
        past_0 = 4000.0;

#line 171
    }

#line 171
    float3 _S416 = projected_0(_S408, _S409, _S410, &w0_0, kernelContext_29);

#line 171
    float3 _S417 = projected_0(_S408, _S409, _S410 + _S411 * float3(past_0) , &w1_0, kernelContext_29);

#line 178
    float2 _S418 = _S416.xy;

#line 178
    float2 _S419 = _S417.xy - _S418;
    float2 _S420 = select(- _S418 / min(_S419, float2(-0.00009999999747379) ), (_S413->viewport_0.xy - float2(1.0)  - _S418) / max(_S419, float2(0.00009999999747379) ), _S419 > (float2(0.0) ));

    float _S421 = saturate(min(_S420.x, _S420.y));

#line 181
    past_0 = 0.0;

#line 181
    uint i_5 = 1U;
    for(;;)
    {

#line 182
        if(i_5 <= 28U)
        {
        }
        else
        {

#line 182
            met_0 = -1.0;

#line 182
            break;
        }
        float _S422 = float(i_5) / 28.0;
        float _S423 = _S422 * _S422 * _S421;
        float3 _S424 = mix(_S416, _S417, float3(_S423) );
        thread bool sky_0;

#line 187
        float _S425 = behind_0(_S408, _S409, _S424, &sky_0, kernelContext_29);



        float _S426 = abs(1.0 / dot(_S413->inverse3_0, float4(0.0, 0.0, max(_S424.z, 1.00000001168609742e-07), 1.0)) - 1.0 / dot(_S413->inverse3_0, float4(0.0, 0.0, max(mix(_S416, _S417, float3(past_0) ).z, 1.00000001168609742e-07), 1.0)));

        if(_S425 > 0.0)
        {

#line 193
            _S412 = _S425 < (2.0 * _S426 + 1.0);

#line 193
        }
        else
        {

#line 193
            _S412 = false;

#line 193
        }

#line 193
        if(_S412)
        {

#line 193
            met_0 = _S423;


            break;
        }

#line 182
        uint i_6 = i_5 + 1U;

#line 182
        past_0 = _S423;

#line 182
        i_5 = i_6;

#line 182
    }

#line 200
    if(met_0 < 0.0)
    {

        float2 _S427 = mix(_S416, _S417, float3(_S421) ).xy;

#line 203
        texture2d<float, access::sample> _S428 = kernelContext_29->water_0->refractionDepth_0;

#line 203
        int2 _S429 = clampPixel_0(_S408, _S409, int2(_S427));
        int3 _S430 = int3(_S429, int(0));

#line 204
        float _S431 = ((_S428).read(vec<uint,2>(((_S430)).xy), uint(((_S430)).z)).x);
        if(_S421 < 1.0)
        {

#line 205
            _S412 = true;

)cy_msl",
    R"cy_msl(#line 205
        }
        else
        {

#line 205
            _S412 = _S431 > 0.0;

#line 205
        }

#line 205
        if(_S412)
        {

#line 205
            Traced_0 _S432 = goesOn_0(_S408, _S409, _S410, _S411, _S427, kernelContext_29);
            return _S432;
        }

#line 207
        (&result_8)->at_0 = _S427;
        (&result_8)->seen_0 = 1.0;
        return result_8;
    }

#line 209
    i_5 = 0U;

    for(;;)
    {

#line 211
        if(i_5 < 5U)
        {
        }
        else
        {

#line 211
            break;
        }
        float _S433 = 0.5 * (past_0 + met_0);
        thread bool sky_1;

#line 214
        float _S434 = behind_0(_S408, _S409, mix(_S416, _S417, float3(_S433) ), &sky_1, kernelContext_29);
        if(_S434 > 0.0)
        {

#line 215
            met_0 = _S433;

#line 215
        }
        else
        {

#line 215
            past_0 = _S433;

#line 215
        }

#line 211
        i_5 = i_5 + 1U;

#line 211
    }

#line 220
    (&result_8)->at_0 = mix(_S416, _S417, float3(met_0) ).xy;
    (&result_8)->seen_0 = 1.0;
    return result_8;
}


#line 231
float3 pictureAround_0(WaterParams_0 device* _S435, uint _S436, float2 _S437, float _S438, KernelContext_0 thread* kernelContext_30)
{

#line 228
    float2 _S439 = _S437 - float2(0.5) ;
    float _S440 = 0.5 + 2.5 * _S438 * (_S435+_S436)->viewport_0.y / 1080.0;
    float3 _S441 = float3(0.0) ;
    array<float2, int(4)> _S442 = { float2(0.34999999403953552, 0.93999999761581421), float2(-0.93999999761581421, 0.34999999403953552), float2(-0.34999999403953552, -0.93999999761581421), float2(0.93999999761581421, -0.34999999403953552) };

#line 231
    uint i_7 = 0U;

#line 231
    float3 sum_2 = _S441;

    for(;;)
    {

#line 233
        if(i_7 < 4U)
        {
        }
        else
        {

#line 233
            break;
        }

#line 233
        int2 _S443 = clampPixel_0(_S435, _S436, int2(round(_S439 + _S442[i_7] * float2(_S440) )));



        int3 _S444 = int3(_S443, int(0));

#line 237
        float3 _S445 = untonemap_1(((kernelContext_30->water_0->refraction_0).read(vec<uint,2>(((_S444)).xy), uint(((_S444)).z))).xyz, kernelContext_30);

#line 237
        float3 sum_3 = sum_2 + min(_S445, float3(8.0) );

#line 233
        i_7 = i_7 + 1U;

#line 233
        sum_2 = sum_3;

#line 233
    }

#line 239
    return sum_2 * float3(0.25) ;
}


#line 239
float3 reflectedWorld_0(WaterParams_0 device* _S446, uint _S447, float3 _S448, float3 _S449, float3 _S450, float _S451, KernelContext_0 thread* kernelContext_31)
{

#line 245
    float3 ray_0 = reflect(- _S450, _S449);

    float3 ray_1 = normalize(float3(ray_0.x, max(abs(ray_0.y), 0.01999999955296516), ray_0.z));
    float _S452 = (_S446+_S447)->caustic_0.w;

#line 248
    float _S453 = min(sqrt(_S452 * _S452 + _S451), 1.0);

#line 248
    float3 _S454 = oceanSkyProbe_0(_S446, _S447, ray_1, _S453);

#line 248
    CyFogAtPoint_0 _S455 = fogBeforeSky_0(_S446, _S447, ray_1, kernelContext_31);


    float3 sky_2 = _S454 * _S455.transmittance_0 + _S455.inScattering_0;

#line 251
    Traced_0 _S456 = trace_0(_S446, _S447, _S448, ray_1, kernelContext_31);

    if((_S456.seen_0) <= 0.0)
    {

#line 254
        return sky_2;
    }

#line 254
    float3 _S457 = pictureAround_0(_S446, _S447, _S456.at_0, _S453, kernelContext_31);
    return mix(sky_2, _S457, float3(_S456.seen_0) );
}


#line 255
BodyLight_0 bodyLight_0(const VertexOutput_0 thread* _S458, WaterParams_0 device* _S459, uint _S460, const SurfaceDetail_0 thread* _S461, KernelContext_0 thread* kernelContext_32)
{

#line 255
    WaterParams_0 device* _S462 = _S459+_S460;

#line 255
    float3 _S463 = _S458->world_3;

#line 293
    float3 _S464 = normalize(kernelContext_32->push_0->eye_0.xyz - _S458->world_3);

#line 293
    float3 _S465 = _S461->normal_2;

#line 292
    thread BodyLight_0 light_1;


    float3 _S466 = kernelContext_32->push_0->sun_1.xyz;

#line 295
    float _S467 = sunThroughClouds_0(_S458->world_3, kernelContext_32);

#line 295
    float3 _S468 = _S466 * float3(_S467) ;

#line 295
    float _S469 = sunReaches_0(_S463, kernelContext_32);

#line 295
    float3 _S470 = _S468 * float3(_S469) ;

#line 295
    (&light_1)->direct_1 = _S470;
    float3 _S471 = kernelContext_32->push_0->ambient_0.xyz + _S470 * float3(saturate(- kernelContext_32->push_0->light_0.y)) ;

#line 296
    float4 device* noTable_words_0 = kernelContext_32->cloudShadow_0->aerial_0;

#line 296
    WaterBed_0 _S472 = findWaterBed_0(_S458, _S459, _S460, normalize(mix(_S458->normal_3, _S465, float3(0.5) )), _S465, kernelContext_32);

#line 296
    thread WaterBed_0 _S473 = _S472;

#line 296
    float3 _S474 = refractedRadiance_0(_S458, _S459, _S460, noTable_words_0, &_S473, _S470, _S471, kernelContext_32);

#line 296
    bool _S475;

#line 305
    if((_S462->opticalDetail_0.w) > 0.5)
    {

#line 305
        _S475 = (_S472.bentDepth_0) > 0.0;

#line 305
    }
    else
    {

#line 305
        _S475 = false;

#line 305
    }

#line 305
    float3 refracted_0;

#line 305
    if(_S475)
    {

        int3 _S476 = int3(_S472.bentPixel_0, int(0));

#line 308
        float3 _S477 = untonemap_1(((kernelContext_32->water_0->refraction_0).read(vec<uint,2>(((_S476)).xy), uint(((_S476)).z))).xyz, kernelContext_32);
        float3 _S478 = exp(- _S462->extinction_0.xyz * float3(_S472.path_0) );

#line 309
        float3 _S479 = withoutAir_0(_S459, _S460, _S477, _S472.bed_0, kernelContext_32);

#line 309
        refracted_0 = max(_S474 + (_S479 - _S477) * _S478, float3(0.0) );

#line 305
    }
    else
    {

#line 305
        refracted_0 = _S474;

#line 305
    }

#line 305
    float _S480 = waterFresnel_0(_S459, _S460, _S465, _S464);

#line 313
    (&light_1)->fresnel_0 = _S480;

    float3 _S481 = (&light_1)->direct_1 * float3(kernelContext_32->push_0->sun_1.w) ;

#line 315
    float _S482 = _S461->unresolvedSlope_1;

#line 315
    float _S483 = sunOnRipples_0(_S465, _S464, _S461->unresolvedSlope_1, kernelContext_32);

#line 315
    float3 _S484 = _S481 * float3(_S483) ;

#line 315
    float3 _S485 = reflectedWorld_0(_S459, _S460, _S463, _S465, _S464, _S482, kernelContext_32);
    (&light_1)->reflected_0 = _S485;
    (&light_1)->own_2 = float3((1.0 - _S480))  * refracted_0 + _S484;
    (&light_1)->bed_1 = _S472;
    return light_1;
}


#line 319
float trailFoam_0(const VertexOutput_0 thread* _S486, WaterParams_0 device* _S487, uint _S488, const WaterBed_0 thread* _S489, float _S490, float _S491)
{

)cy_msl",
    R"cy_msl(#line 319
    WaterParams_0 device* _S492 = _S487+_S488;

#line 633 "water_shading.slang"
    float _S493 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S486->color_1.y));
    if(_S493 <= 0.0)
    {
        return 0.0;
    }



    float _S494 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S486->world_3.xz * float2(1.89999997615814209) , _S492->surface_0.y * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S491));
    float _S495 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S490 - 0.5) * 2.0);

#line 642
    float _S496;
    if(_S489->hasBed_0)
    {

#line 643
        _S496 = smoothstep(0.34999999403953552, 2.29999995231628418, _S489->column_4);

#line 643
    }
    else
    {

#line 643
        _S496 = 1.0;

#line 643
    }
    return _S492->caustic_0.z * _S493 * (0.07000000029802322 + 0.87999999523162842 * _S494 * _S495) * _S496;
}


#line 644
float smoothedShoreColumn_0(const VertexOutput_0 thread* _S497, WaterParams_0 device* _S498, uint _S499, const WaterBed_0 thread* _S500, float _S501, KernelContext_0 thread* kernelContext_33)
{

#line 553
    float _S502 = clamp(1.39999997615814209 / max(_S501, 0.00100000004749745), 1.0, 24.0);

#line 553
    float3 _S503 = _S500->straightBed_0;
    float _S504 = _S500->straightBed_0.y;

#line 554
    int i_8 = int(0);

#line 554
    float heightSum_0 = _S504;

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
        int2 _S505 = clampPixel_0(_S498, _S499, _S500->pixel_0 + int2(round(float2(shoreTapX_0(i_8), shoreTapZ_0(i_8)) * float2(_S502) )));



        int3 _S506 = int3(_S505, int(0));

#line 560
        float _S507 = ((kernelContext_33->water_0->refractionDepth_0).read(vec<uint,2>(((_S506)).xy), uint(((_S506)).z)).x);
        if(_S507 <= 0.0)
        {

#line 562
            i_8 = i_8 + int(1);

#line 556
            continue;
        }

#line 556
        float3 _S508 = worldAt_0(_S498, _S499, float2(_S505) + float2(0.5) , _S507);

#line 564
        float _S509 = _S508.y;

#line 564
        if(!shoreTapUsable_0(_S509, _S504, length(_S508.xz - _S503.xz)))
        {

#line 565
            i_8 = i_8 + int(1);

#line 556
            continue;
        }

#line 567
        float weight_1 = weight_0 + 1.0;

#line 567
        heightSum_0 = heightSum_0 + _S509;

#line 567
        weight_0 = weight_1;

#line 556
        i_8 = i_8 + int(1);

#line 556
    }

#line 572
    float _S510 = max(_S497->world_3.y - heightSum_0 / weight_0, 0.0);

    return mix(_S510, max(_S510, length(_S503.xz - _S497->world_3.xz)), _S500->wall_0);
}


#line 574
WaterFoam_0 waterFoam_0(const VertexOutput_0 thread* _S511, WaterParams_0 device* _S512, uint _S513, const WaterBed_0 thread* _S514, float _S515, KernelContext_0 thread* kernelContext_34)
{

#line 574
    WaterParams_0 device* _S516 = _S512+_S513;

#line 652
    thread WaterFoam_0 result_9;

#line 652
    float _S517 = _S514->column_4;
    (&result_9)->filmColumn_0 = _S514->column_4;
    float open_0 = saturate((_S511->color_1.x - 0.01999999955296516) / 0.82999998331069946);

#line 672
    float open_1 = saturate(open_0 + max(_S515 - 0.11999999731779099, 0.0) * smoothstep(0.01999999955296516, 0.20000000298023224, open_0 + _S515));

#line 672
    float3 _S518 = _S511->world_3;
    float2 _S519 = _S511->world_3.xz;

#line 673
    float2 _S520 = _S519 + _S516->opticalDetail_0.yz;
    float _S521 = _S516->surface_0.y;

#line 674
    float _S522 = foamBreakup_0(_S520 * float2(1.70000004768371582)  + float2(2.0) , _S521);
    float _S523 = max(length(dfdx(_S519)), length(dfdy(_S519)));


    float _S524 = _S511->color_1.z;

#line 678
    float _S525 = saturate(_S524 - 1.0);

#line 678
    bool _S526;

    if(open_1 > 0.05999999865889549)
    {

#line 680
        _S526 = true;

#line 680
    }
    else
    {

#line 680
        _S526 = _S525 > 0.0;

#line 680
    }

#line 680
    if(_S526)
    {

#line 680
        _S526 = true;

#line 680
    }
    else
    {

#line 680
        if(_S514->hasBed_0)
        {

#line 680
            _S526 = _S517 < (2.0 * _S516->extinction_0.w);

#line 680
        }
        else
        {

#line 680
            _S526 = false;

#line 680
        }

#line 680
    }

#line 680
    bool _S527;

    if(_S526)
    {

#line 682
        _S527 = (_S516->sea_0.z) < 4.0;

#line 682
    }
    else
    {

#line 682
        _S527 = false;

#line 682
    }

#line 682
    float shore_0;
    if(_S527)
    {

#line 683
        shore_0 = foamLace_0(_S520, _S521, _S523);

#line 683
    }
    else
    {

#line 684
        if(_S526)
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

    float _S528 = lacedFoam_0(smoothstep(0.05999999865889549, 0.43999999761581421, open_1) * (0.55000001192092896 + 0.44999998807907104 * _S522), shore_0);

#line 685
    float _S529 = trailFoam_0(_S511, _S512, _S513, _S514, _S522, _S523);

    float _S530 = _S516->caustic_0.z;

    float _S531 = max(mix(open_1, _S528, _S530), mix(_S525, lacedFoam_0(_S525 * (0.69999998807907104 + 0.30000001192092896 * _S522), shore_0), _S530));

#line 689
    bool _S532 = _S514->hasBed_0;

    if(_S514->hasBed_0)
    {

#line 691
        _S526 = _S517 < (2.0 * _S516->extinction_0.w);

#line 691
    }
    else
    {

#line 691
        _S526 = false;

#line 691
    }

)cy_msl",
    R"cy_msl(#line 691
    float _S533;
    if(_S526)
    {

#line 692
        float _S534 = smoothedShoreColumn_0(_S511, _S512, _S513, _S514, _S523, kernelContext_34);

#line 692
        _S533 = _S534;

#line 692
    }
    else
    {

#line 692
        _S533 = _S517;

#line 692
    }

    (&result_9)->filmColumn_0 = _S533;
    if(_S532)
    {

#line 695
        _S526 = _S533 < (_S516->extinction_0.w);

#line 695
    }
    else
    {

#line 695
        _S526 = false;

#line 695
    }

#line 695
    if(_S526)
    {
        float _S535 = _S533 / _S516->extinction_0.w;
        float _S536 = smoothstep(0.00999999977648258, 0.2199999988079071, _S518.y - kernelContext_34->surfaceLevel_0);



        float _S537 = mix(0.5, (_S522 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S523));
        (&result_9)->filmColumn_0 = shoreFilm_0(_S533, _S537);

#line 703
        shore_0 = mix((1.0 - _S535) * _S522, lacedFoam_0(shoreFoam_0(_S535, _S536, _S537, _S524), shore_0), _S530);

#line 695
    }
    else
    {

#line 695
        shore_0 = 0.0;

#line 695
    }

#line 707
    float _S538 = max(shore_0, _S531);

#line 707
    (&result_9)->base_0 = _S538;
    (&result_9)->total_0 = max(_S538, _S529);
    return result_9;
}


#line 709
float3 throughFog_0(WaterParams_0 device* _S539, uint _S540, float3 _S541, float3 _S542, float3 _S543, float _S544, float3 _S545, float _S546, KernelContext_0 thread* kernelContext_35)
{

#line 709
    CyFogAtPoint_0 _S547 = fogTo_0(_S539, _S540, _S541, kernelContext_35);

#line 264 "water_body.slang"
    return mix(float3(_S544)  * _S543 + _S542 * _S547.transmittance_0 + float3((1.0 - _S544))  * _S547.inScattering_0, _S545 * _S547.transmittance_0 + _S547.inScattering_0, float3(_S546) );
}


#line 264
float4 withFoam_0(const VertexOutput_0 thread* _S548, WaterParams_0 device* _S549, uint _S550, const BodyLight_0 thread* _S551, const WaterFoam_0 thread* _S552, float _S553, KernelContext_0 thread* kernelContext_36)
{

#line 264
    float3 _S554 = foamRadiance_0(_S552, _S551->direct_1, saturate(dot(_S548->normal_3, - kernelContext_36->push_0->light_0.xyz)), kernelContext_36);

#line 264
    float _S555;

#line 327
    if((&_S551->bed_1)->hasBed_0)
    {

#line 327
        _S555 = swashCoverage_0(_S552->filmColumn_0, saturate(_S552->total_0));

#line 327
    }
    else
    {

#line 327
        _S555 = 1.0;

#line 327
    }

#line 327
    float3 _S556 = throughFog_0(_S549, _S550, _S548->world_3, _S551->own_2, _S551->reflected_0, _S551->fresnel_0, _S554, _S552->total_0, kernelContext_36);

#line 327
    float3 _S557 = tonemap_0(_S556, kernelContext_36);
    return float4(_S557, _S555 * _S553);
}




[[fragment]] pixelOutput_0 lakeFragment(pixelInput_0 _S558 [[stage_in]], float4 clip_1 [[position]], WaterBodySurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 334
    thread KernelContext_0 kernelContext_37;

#line 334
    (&kernelContext_37)->water_0 = water_1;

#line 334
    (&kernelContext_37)->push_0 = push_1;

#line 334
    (&kernelContext_37)->cloudShadow_0 = cloudShadow_1;

    uint _S559 = uint(push_1->eye_0.w);

#line 336
    WaterParams_0 device* _S560 = water_1->params_0;

#line 336
    WaterParams_0 device* _S561 = water_1->params_0+_S559;
    (&kernelContext_37)->surfaceLevel_0 = _S561->surface_0.x;

#line 337
    SurfaceDetail_0 _S562 = windRipples_0(water_1->params_0, _S559, _S558.normal_1, _S558.world_2.xz, &kernelContext_37);

#line 337
    thread VertexOutput_0 _S563;

#line 337
    (&_S563)->clip_0 = clip_1;

#line 337
    (&_S563)->world_3 = _S558.world_2;

#line 337
    (&_S563)->normal_3 = _S558.normal_1;

#line 337
    (&_S563)->color_1 = _S558.color_0;

#line 337
    (&_S563)->flow_1 = _S558.flow_0;

#line 337
    (&_S563)->shape_4 = _S558.shape_3;

#line 337
    thread SurfaceDetail_0 _S564 = _S562;

#line 337
    BodyLight_0 _S565 = bodyLight_0(&_S563, _S560, _S559, &_S564, &kernelContext_37);

#line 337
    thread VertexOutput_0 _S566;

#line 337
    (&_S566)->clip_0 = clip_1;

#line 337
    (&_S566)->world_3 = _S558.world_2;

#line 337
    (&_S566)->normal_3 = _S558.normal_1;

#line 337
    (&_S566)->color_1 = _S558.color_0;

#line 337
    (&_S566)->flow_1 = _S558.flow_0;

#line 337
    (&_S566)->shape_4 = _S558.shape_3;

#line 337
    thread WaterBed_0 _S567 = _S565.bed_1;

#line 337
    WaterFoam_0 _S568 = waterFoam_0(&_S566, _S560, _S559, &_S567, 0.0, &kernelContext_37);

    thread WaterFoam_0 foam_3 = _S568;
    float _S569 = _S561->sea_0.w;

#line 340
    (&foam_3)->total_0 = (&foam_3)->total_0 * _S569;
    (&foam_3)->base_0 = (&foam_3)->base_0 * _S569;

#line 341
    thread VertexOutput_0 _S570;

#line 341
    (&_S570)->clip_0 = clip_1;

#line 341
    (&_S570)->world_3 = _S558.world_2;

#line 341
    (&_S570)->normal_3 = _S558.normal_1;

#line 341
    (&_S570)->color_1 = _S558.color_0;

#line 341
    (&_S570)->flow_1 = _S558.flow_0;

#line 341
    (&_S570)->shape_4 = _S558.shape_3;

#line 341
    thread BodyLight_0 _S571 = _S565;

#line 341
    thread WaterFoam_0 _S572 = foam_3;

#line 341
    float4 _S573 = withFoam_0(&_S570, _S560, _S559, &_S571, &_S572, 1.0, &kernelContext_37);

#line 341
    pixelOutput_0 _S574 = { _S573 };
    return _S574;
}

)cy_msl");

/// river_fragment.metal, 91082 bytes.
inline const auto kRiverFragmentMsl = join_msl(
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


#line 49 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct WaterBodySurface_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> fog_0;
    WaterParams_0 device* params_0;
    texture2d<float, access::sample> sunMap_0;
    float4 device* sun_0;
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
    WaterBodySurface_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
    float surfaceLevel_0;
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


#line 7 "water_air.slang"
float4 BodyFog_texel_1(int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

#line 7
    int3 _S16 = int3(coordinate_1, int(0));

#line 7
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


#line 7 "water_air.slang"
float4 BodyFog_texel_2(int2 coordinate_2, KernelContext_0 thread* kernelContext_5)
{

#line 7
    int3 _S31 = int3(coordinate_2, int(0));

#line 7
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


#line 13 "water_sun.slang"
float sunInMap_0(uint index_5, uint count_0, float3 place_0, KernelContext_0 thread* kernelContext_9)
{
    float2 _S132 = kernelContext_9->water_0->sun_0[int(6)].xy;
    float side_0 = kernelContext_9->water_0->sun_0[int(4)].y;
    float bias_0 = kernelContext_9->water_0->sun_0[int(4)].x;
    float2 uv_0 = place_0.xy;

#line 18
    float2 uv_1;

#line 18
    float2 corner_1;

#line 18
    float side_1;

#line 18
    float bias_1;
    if(index_5 < count_0)
    {
        uint _S133 = 2U * index_5;

#line 21
        float4 _S134 = kernelContext_9->water_0->sun_0[7U + _S133];

        float _S135 = _S134.x;

#line 23
        float bias_2 = bias_0 * (side_0 / (kernelContext_9->water_0->sun_0[int(5)].w * _S135));
        float _S136 = kernelContext_9->water_0->sun_0[int(5)].w;
        float2 _S137 = kernelContext_9->water_0->sun_0[8U + _S133].xy;

#line 25
        uv_1 = uv_0 * float2(_S135)  + _S134.yz;

#line 25
        side_1 = _S136;

#line 25
        corner_1 = _S137;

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
        corner_1 = _S132;

#line 19
        bias_1 = bias_0;

#line 19
    }

#line 19
    bool _S138;

#line 28
    if(any(uv_1 < (float2(0.0) )))
    {

#line 28
        _S138 = true;

#line 28
    }
    else
    {

#line 28
        _S138 = any(uv_1 > (float2(1.0) ));

#line 28
    }

#line 28
    if(_S138)
    {

#line 29
        return 1.0;
    }

#line 30
    float2 _S139 = uv_1 * float2(side_1)  - float2(0.5) ;
    float2 _S140 = floor(_S139);

#line 31
    int2 _S141 = int2(_S140);
    float2 _S142 = _S139 - _S140;

#line 32
    uint tap_0 = 0U;

#line 32
    float lit_0 = 0.0;

    for(;;)
    {

)cy_msl",
    R"cy_msl(#line 34
        if(tap_0 < 4U)
        {
        }
        else
        {

#line 34
            break;
        }
        int2 _S143 = int2(int(tap_0 & 1U), int(tap_0 >> 1U));

        float2 _S144 = mix(float2(1.0)  - _S142, _S142, float2(_S143));
        int3 _S145 = int3(int2(corner_1) + clamp(_S141 + _S143, int2(int(0)) , int2((int(side_1) - int(1))) ), int(0));

#line 39
        float _S146;
        if((place_0.z + bias_1) >= ((kernelContext_9->water_0->sunMap_0).read(vec<uint,2>(((_S145)).xy), uint(((_S145)).z)).x))
        {

#line 40
            _S146 = _S144.x * _S144.y;

#line 40
        }
        else
        {

#line 40
            _S146 = 0.0;

#line 40
        }

#line 40
        float lit_1 = lit_0 + _S146;

#line 34
        tap_0 = tap_0 + 1U;

#line 34
        lit_0 = lit_1;

#line 34
    }

#line 42
    return lit_0;
}


float sunReaches_0(float3 world_1, KernelContext_0 thread* kernelContext_10)
{

#line 46
    bool _S147;

    if((kernelContext_10->water_0->sun_0[int(4)].z) < 0.5)
    {

#line 49
        return 1.0;
    }

#line 50
    float4 _S148 = float4(world_1, 1.0);
    float _S149 = dot(kernelContext_10->water_0->sun_0[int(3)], _S148);
    if(_S149 <= 0.0)
    {

#line 53
        return 1.0;
    }
    float3 _S150 = float3(dot(kernelContext_10->water_0->sun_0[int(0)], _S148), dot(kernelContext_10->water_0->sun_0[int(1)], _S148), dot(kernelContext_10->water_0->sun_0[int(2)], _S148)) / float3(_S149) ;
    uint _S151 = min(uint(kernelContext_10->water_0->sun_0[int(5)].x), 4U);
    float _S152 = length(world_1);

#line 57
    uint index_6 = 0U;

    for(;;)
    {

#line 59
        bool _S153 = index_6 < _S151;

#line 59
        _S147 = _S153;

#line 59
        bool _S154;

#line 59
        if(_S153)
        {

#line 59
            _S154 = _S152 >= (kernelContext_10->water_0->sun_0[7U + 2U * index_6].w);

#line 59
        }
        else
        {

#line 59
            _S154 = false;

#line 59
        }

#line 59
        if(_S154)
        {
        }
        else
        {

#line 59
            break;
        }

#line 59
        index_6 = index_6 + 1U;

#line 59
    }

#line 59
    float own_0;


    if(_S147)
    {
        float _S155 = kernelContext_10->water_0->sun_0[7U + 2U * index_6].w;
        float _S156 = max(_S155 * kernelContext_10->water_0->sun_0[int(5)].y, 0.00100000004749745);
        float own_1 = 1.0 - saturate((_S152 - (_S155 - _S156)) / _S156);
        if((index_6 + 1U) == _S151)
        {

#line 67
            own_0 = kernelContext_10->water_0->sun_0[int(5)].z;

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
        float _S157 = sunInMap_0(index_6, _S151, _S150, kernelContext_10);

#line 70
        lit_2 = own_0 * _S157;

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
        float _S158 = 1.0 - own_0;

#line 73
        float _S159 = sunInMap_0(index_6 + 1U, _S151, _S150, kernelContext_10);

#line 73
        lit_2 = lit_2 + _S158 * _S159;

#line 72
    }

    return lit_2;
}


#line 28 "water_shading.slang"
float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_11)
{
    if((kernelContext_11->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_11->push_0->ambient_0.w) ;
    }
    float3 _S160 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S160 / (float3(1.0)  - _S160);
}


#line 28
float3 untonemap_1(float3 display_1, KernelContext_0 thread* kernelContext_12)
{
    if((kernelContext_12->push_0->ambient_0.w) > 0.0)
    {
        return display_1 / float3(kernelContext_12->push_0->ambient_0.w) ;
    }
    float3 _S161 = min(pow(saturate(display_1), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S161 / (float3(1.0)  - _S161);
}


#line 313
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S162 = roughness_0 * roughness_0;

    float _S163 = _S162 / max(_S162, 1.0 - (1.0 - _S162) * normalDotHalf_0 * normalDotHalf_0);
    return _S163 * _S163;
}


#line 269 "water_body.slang"
float sunOnRipples_0(float3 normal_0, float3 toEye_0, float unresolvedSlope_0, KernelContext_0 thread* kernelContext_13)
{

    float _S164 = saturate(dot(normal_0, normalize(- kernelContext_13->push_0->light_0.xyz + toEye_0)));
    float _S165 = 0.5 * unresolvedSlope_0;

#line 273
    float _S166 = 0.0020000000949949 + _S165;
    float _S167 = 0.02999999932944775 + _S165;


    return (0.89999997615814209 * boundedWaterHighlight_0(_S164, sqrt(_S166)) * min(0.00300000002607703 / _S166, 1.0) + 0.10000000149011612 * boundedWaterHighlight_0(_S164, sqrt(_S167)) * min(0.02999999932944775 / _S167, 1.0)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_13->push_0->light_0.y);
}


#line 70 "swash_coverage.slang"
float shoreTapX_0(int i_0)
{

#line 71
    if(i_0 == int(0))
    {

#line 72
        return 1.0;
    }
    if(i_0 == int(3))
    {

#line 75
        return -1.0;
    }

#line 75
    bool _S168;

    if(i_0 == int(1))
    {

#line 77
        _S168 = true;

#line 77
    }
    else
    {

#line 77
        _S168 = i_0 == int(5);

#line 77
    }

#line 77
    float _S169;

)cy_msl",
    R"cy_msl(#line 77
    if(_S168)
    {

#line 77
        _S169 = 0.5;

#line 77
    }
    else
    {

#line 77
        _S169 = -0.5;

#line 77
    }

#line 77
    return _S169;
}




float shoreTapZ_0(int i_1)
{

#line 83
    bool _S170;
    if(i_1 == int(0))
    {

#line 84
        _S170 = true;

#line 84
    }
    else
    {

#line 84
        _S170 = i_1 == int(3);

#line 84
    }

#line 84
    if(_S170)
    {

#line 85
        return 0.0;
    }

#line 85
    float _S171;

    if(i_1 < int(3))
    {

#line 87
        _S171 = 0.86602538824081421;

#line 87
    }
    else
    {

#line 87
        _S171 = -0.86602538824081421;

#line 87
    }

#line 87
    return _S171;
}


#line 98
bool shoreTapUsable_0(float tapHeight_0, float centreBedHeight_0, float apartMetres_0)
{

#line 99
    float rise_0 = tapHeight_0 - centreBedHeight_0;

#line 99
    bool _S172;
    if(rise_0 <= 1.39999997615814209)
    {

#line 100
        _S172 = rise_0 >= -1.39999997615814209;

#line 100
    }
    else
    {

#line 100
        _S172 = false;

#line 100
    }

#line 100
    if(_S172)
    {

#line 100
        _S172 = apartMetres_0 <= 5.59999990463256836;

#line 100
    }
    else
    {

#line 100
        _S172 = false;

#line 100
    }

#line 100
    return _S172;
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


#line 361 "water_body.slang"
float whiteWater_0(float2 at_0, float seconds_0, float pixelMetres_0)
{
    float3 _S173 = float3(at_0 * float2(0.34999999403953552, 0.80000001192092896), seconds_0 * 0.25);
    float2 _S174 = at_0 + float2(0.89999997615814209)  * (float2(valueNoise_0(_S173), valueNoise_0(_S173 + float3(23.0) )) - float2(0.5) );


    float2 _S175 = float2(0.55000001192092896, 1.70000004768371582);

#line 367
    uint octave_0 = 0U;

#line 367
    float2 scale_0 = _S175;

#line 367
    float share_0 = 0.5;

#line 367
    float white_0 = 0.0;
    for(;;)
    {

#line 368
        if(octave_0 < 4U)
        {
        }
        else
        {

#line 368
            break;
        }



        float white_1 = white_0 + share_0 * mix(1.0 - abs(2.0 * valueNoise_0(float3(_S174 * scale_0 + float2((float(octave_0) * 13.69999980926513672)) , seconds_0 * 0.40000000596046448)) - 1.0) * 1.60000002384185791, 0.5, smoothstep(0.25, 0.69999998807907104, pixelMetres_0 * scale_0.y));
        float share_1 = share_0 * 0.55000001192092896;
        float2 scale_1 = scale_0 * float2(2.29999995231628418, 2.09999990463256836);

#line 368
        octave_0 = octave_0 + 1U;

#line 368
        scale_0 = scale_1;

#line 368
        share_0 = share_1;

#line 368
        white_0 = white_1;

#line 368
    }

#line 377
    return white_0 / 0.98000001907348633;
}


#line 11 "swash_coverage.slang"
float swashCoverage_0(float column_3, float foam_1)
{


    float t_1 = saturate(column_3 * 5.0);

    float film_0 = t_1 * t_1 * (3.0 - 2.0 * t_1);
    float _S176 = (1.0 - film_0) * foam_1;

#line 18
    float _S177;

#line 18
    if(t_1 < 0.10000000149011612)
    {

#line 18
        _S177 = t_1 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S177 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S176 * _S177;
}


#line 16 "water_shading.slang"
float3 tonemap_0(float3 radiance_1, KernelContext_0 thread* kernelContext_14)
{
    if((kernelContext_14->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_1 * float3(kernelContext_14->push_0->ambient_0.w) , float3(65504.0) );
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
    float3 world_2 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
    float4 flow_0 [[user(TEXCOORD_3)]];
    float4 shape_3 [[user(TEXCOORD_4)]];
};


#line 67 "water_body.slang"
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_3;
    float3 normal_2;
    float3 color_1;
    float4 flow_1;
    float4 shape_4;
};


#line 157 "water_shading.slang"
struct SurfaceDetail_0
{
    float3 normal_3;
    float folding_0;
    float unresolvedSlope_1;
};

)cy_msl",
    R"cy_msl(
#line 157
SurfaceDetail_0 detailSurface_0(WaterParams_0 device* _S178, uint _S179, float3 _S180, float2 _S181, KernelContext_0 thread* kernelContext_15)
{

#line 157
    WaterParams_0 device* _S182 = _S178+_S179;

#line 183
    float2 _S183 = dfdx(_S181);
    float2 _S184 = dfdy(_S181);
    float _S185 = length(_S181 - kernelContext_15->push_0->eye_0.xz);

#line 185
    float4 _S186 = _S182->mesh_0;
    float _S187 = max(_S182->mesh_0.x, _S182->mesh_0.y * _S185);
    float _S188 = _S182->mesh_0.z;

#line 187
    float _S189;

#line 187
    if(_S188 > 0.0)
    {

#line 187
        _S189 = 1.0 - smoothstep(0.5 * _S188, _S188, _S185);

#line 187
    }
    else
    {

#line 187
        _S189 = 1.0;

#line 187
    }

    float2 _S190 = float2(0.0) ;

#line 194
    thread SurfaceDetail_0 result_5;
    (&result_5)->folding_0 = 0.0;
    (&result_5)->unresolvedSlope_1 = 0.0;

#line 196
    float4 _S191 = _S182->sea_0;


    uint _S192 = max(uint(_S182->sea_0.z), 1U);
    float _S193 = sqrt(float(_S192));

#line 200
    uint n_0 = 0U;

#line 200
    float2 carried_0 = _S181;

#line 200
    float2 slope_0 = _S190;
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

        thread float4 train_0 = _S182->ripples_0[47U - n_0];
        train_0.w = train_0.w * _S193;
        float _S194 = length(train_0.xy);
        float _S195 = max(_S194, 0.00009999999747379);

#line 207
        float _S196 = 6.28318548202514648 / _S195;
        float _S197 = _S189 * smoothstep(3.0, 5.0, _S196 / _S187);

        float _S198 = 1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(train_0.xy, _S183)), abs(dot(train_0.xy, _S184))));



        float _S199 = _S186.w;

#line 214
        float _S200 = train_0.w * mix(_S199, 1.0, _S197);
        (&result_5)->unresolvedSlope_1 = (&result_5)->unresolvedSlope_1 + (1.0 - _S198) * 0.5 * _S200 * _S200 * _S194 * _S194;

#line 215
        bool _S201;


        if(_S197 >= 1.0)
        {

#line 218
            _S201 = true;

#line 218
        }
        else
        {

#line 218
            _S201 = _S198 <= 0.0;

#line 218
        }

#line 218
        if(_S201)
        {

#line 219
            n_0 = n_0 + _S192;

#line 201
            continue;
        }

#line 220
        float _S202 = train_0.w * (1.0 - _S197) * _S199;
        float _S203 = dot(train_0.xy, carried_0) + train_0.z;
        float _S204 = _S202 * _S198;
        float _S205 = sin(_S203);
        float2 slope_1 = slope_0 - train_0.xy * float2((_S204 * _S205)) ;
        float _S206 = _S191.y;

#line 225
        float2 carried_1 = carried_0 - train_0.xy * float2((3.0 * _S206 * _S202 * _S205 / _S195)) ;

        if(_S196 > 0.30000001192092896)
        {
            (&result_5)->folding_0 = (&result_5)->folding_0 + _S206 * _S204 * _S194 * cos(_S203) * smoothstep(0.30000001192092896, 1.0, _S196);

#line 227
        }

#line 227
        carried_0 = carried_1;

#line 227
        slope_0 = slope_1;

#line 201
        n_0 = n_0 + _S192;

#line 201
    }

#line 234
    if((_S180.y) < 0.0)
    {

#line 234
        _S189 = -1.0;

#line 234
    }
    else
    {

#line 234
        _S189 = 1.0;

#line 234
    }
    float3 _S207 = _S180 * float3(_S189) ;

    float2 _S208 = - _S207.xz / float2(max(_S207.y, 0.05000000074505806))  + slope_0;
    (&result_5)->normal_3 = normalize(float3(- _S208.x, 1.0, - _S208.y)) * float3(_S189) ;
    return result_5;
}


#line 239
SurfaceDetail_0 windRipples_0(WaterParams_0 device* _S209, uint _S210, float3 _S211, float2 _S212, KernelContext_0 thread* kernelContext_16)
{

#line 239
    WaterParams_0 device* _S213 = _S209+_S210;

#line 9 "water_ripples.slang"
    float2 _S214 = _S212 + _S213->opticalDetail_0.yz;
    float _S215 = _S213->surface_0.y;
    float3 _S216 = float3(_S214 * float2(0.31000000238418579) , _S215 * 0.05000000074505806);
    float3 _S217 = float3(_S214 * float2(0.08299999684095383) , _S215 * 0.01999999955296516);

#line 12
    float2 _S218 = float2(0.5) ;

#line 12
    SurfaceDetail_0 _S219 = detailSurface_0(_S209, _S210, _S211, _S212 + (float2(0.89999997615814209)  * (float2(valueNoise_0(_S216), valueNoise_0(_S216 + float3(19.0) )) - _S218) + float2(4.0)  * (float2(valueNoise_0(_S217), valueNoise_0(_S217 + float3(43.0) )) - _S218)), kernelContext_16);


    thread SurfaceDetail_0 detail_0 = _S219;


    float _S220 = mix(0.34999999403953552, 1.25, smoothstep(0.25, 0.75, 0.5 * valueNoise_0(float3(_S214 * float2(0.03500000014901161) , _S215 * 0.05999999865889549)) + 0.5 * valueNoise_0(float3(_S214 * float2(0.10999999940395355)  + float2(7.0) , _S215 * 0.10999999940395355))));
    (&detail_0)->normal_3 = normalize(float3((&detail_0)->normal_3.x * _S220, (&detail_0)->normal_3.y, (&detail_0)->normal_3.z * _S220));

    (&detail_0)->unresolvedSlope_1 = (&detail_0)->unresolvedSlope_1 * (_S220 * _S220);
    return detail_0;
}


#line 22
SurfaceDetail_0 riverRipples_0(WaterParams_0 device* _S221, uint _S222, float2 _S223, float2 _S224, float _S225, float _S226, float _S227, KernelContext_0 thread* kernelContext_17)
{

#line 22
    SurfaceDetail_0 _S228 = windRipples_0(_S221, _S222, float3(0.0, 1.0, 0.0), _S223, kernelContext_17);

#line 350 "water_body.slang"
    thread SurfaceDetail_0 detail_1 = _S228;
    float _S229 = 0.34999999403953552 + 0.64999997615814209 * saturate(_S226 / 1.5) + 1.60000002384185791 * _S227;
    float2 _S230 = - (&detail_1)->normal_3.xz / float2(max((&detail_1)->normal_3.y, 0.05000000074505806))  * float2(_S229) ;
    float2 _S231 = _S224 * float2((_S230.x - _S225))  + float2(- _S224.y, _S224.x) * float2(_S230.y) ;
    (&detail_1)->normal_3 = normalize(float3(- _S231.x, 1.0, - _S231.y));
    (&detail_1)->unresolvedSlope_1 = (&detail_1)->unresolvedSlope_1 * (_S229 * _S229);
    return detail_1;
}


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


#line 281 "water_body.slang"
struct BodyLight_0
{
    float3 own_2;
    float3 reflected_0;
    float fresnel_0;
    float3 direct_1;
    WaterBed_0 bed_1;
};


#line 281
float3 worldAt_0(WaterParams_0 device* _S232, uint _S233, float2 _S234, float _S235)
{

#line 281
    WaterParams_0 device* _S236 = _S232+_S233;

#line 75 "water_shading.slang"
    float4 _S237 = float4(_S234.x * 2.0 / _S236->viewport_0.x - 1.0, 1.0 - _S234.y * 2.0 / _S236->viewport_0.y, _S235, 1.0);



    return float3(dot(_S236->inverse0_0, _S237), dot(_S236->inverse1_0, _S237), dot(_S236->inverse2_0, _S237)) / float3(dot(_S236->inverse3_0, _S237)) ;
}


#line 79
int2 clampPixel_0(WaterParams_0 device* _S238, uint _S239, int2 _S240)
{



    return clamp(_S240, int2(int(0), int(0)), int2((_S238+_S239)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 84
WaterBed_0 findWaterBed_0(const VertexOutput_0 thread* _S241, WaterParams_0 device* _S242, uint _S243, float3 _S244, float3 _S245, KernelContext_0 thread* kernelContext_18)
{

#line 84
    WaterParams_0 device* _S246 = _S242+_S243;

#line 350
    thread WaterBed_0 result_6;

#line 350
    float4 _S247 = _S241->clip_0;
    int2 _S248 = int2(_S241->clip_0.xy);

#line 351
    (&result_6)->pixel_0 = _S248;
    int3 _S249 = int3(_S248, int(0));

)cy_msl",
    R"cy_msl(#line 352
    float _S250 = ((kernelContext_18->water_0->refractionDepth_0).read(vec<uint,2>(((_S249)).xy), uint(((_S249)).z)).x);
    bool _S251 = _S250 > 0.0;

#line 353
    (&result_6)->hasBed_0 = _S251;

#line 353
    float2 _S252 = float2(0.5) ;

#line 353
    float3 _S253 = worldAt_0(_S242, _S243, float2(_S248) + _S252, _S250);

    (&result_6)->straightBed_0 = _S253;

#line 355
    float _S254;
    if(_S251)
    {

#line 356
        _S254 = max(_S241->world_3.y - _S253.y, 0.0);

#line 356
    }
    else
    {

#line 356
        _S254 = 10000.0;

#line 356
    }

#line 356
    (&result_6)->column_4 = _S254;

    float3 _S255 = dfdx(_S253);
    float3 _S256 = dfdy(_S253);
    (&result_6)->footprint_0 = max(length(_S255.xz), length(_S256.xz));
    float3 _S257 = cross(_S255, _S256);
    float _S258 = abs(_S257.y) / max(length(_S257), 9.99999997475242708e-07);
    if((&result_6)->hasBed_0)
    {

#line 363
        _S254 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S258);

#line 363
    }
    else
    {

#line 363
        _S254 = 0.0;

#line 363
    }

#line 363
    (&result_6)->wall_0 = _S254;

    if((&result_6)->hasBed_0)
    {

#line 365
        _S254 = _S246->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, (&result_6)->column_4));

#line 365
    }
    else
    {

#line 365
        _S254 = 0.0;

#line 365
    }

#line 364
    (&result_6)->shallow_0 = _S254;



    float2 _S259 = _S244.xz;

#line 368
    float _S260 = _S246->viewport_0.z;

#line 368
    float2 _S261 = _S259 * float2(_S260)  * float2(saturate((&result_6)->column_4 * 0.5)) ;
    float2 _S262 = (_S245.xz - _S259) * float2((_S254 * 0.25999999046325684 * _S260)) ;
    float2 _S263 = _S261 + _S262;

#line 370
    (&result_6)->bend_0 = _S263;

#line 370
    int2 _S264 = clampPixel_0(_S242, _S243, (&result_6)->pixel_0 + int2(round(_S263)));
    (&result_6)->bentPixel_0 = _S264;
    int3 _S265 = int3(_S264, int(0));

#line 372
    float _S266 = ((kernelContext_18->water_0->refractionDepth_0).read(vec<uint,2>(((_S265)).xy), uint(((_S265)).z)).x);

#line 372
    (&result_6)->bentDepth_0 = _S266;

#line 372
    bool _S267;

    if(_S266 > (_S247.z))
    {

#line 374
        _S267 = true;

#line 374
    }
    else
    {

#line 374
        if((&result_6)->hasBed_0)
        {

#line 374
            _S267 = ((&result_6)->bentDepth_0) <= 0.0;

#line 374
        }
        else
        {

#line 374
            _S267 = false;

#line 374
        }

#line 374
    }

#line 374
    if(_S267)
    {
        (&result_6)->bentPixel_0 = (&result_6)->pixel_0;
        (&result_6)->bentDepth_0 = _S250;

#line 374
    }

#line 374
    float3 _S268 = worldAt_0(_S242, _S243, float2((&result_6)->bentPixel_0) + _S252, (&result_6)->bentDepth_0);

#line 379
    (&result_6)->bed_0 = _S268;
    if(((&result_6)->bentDepth_0) > 0.0)
    {

#line 380
        _S254 = length((&result_6)->bed_0 - _S241->world_3);

#line 380
    }
    else
    {

#line 380
        _S254 = 10000.0;

#line 380
    }

#line 380
    (&result_6)->path_0 = _S254;
    return result_6;
}


#line 381
float3 shallowBedFilter_0(WaterParams_0 device* _S269, uint _S270, float2 _S271, float _S272, float _S273, float _S274, float3 _S275, KernelContext_0 thread* kernelContext_19)
{

#line 93
    float2 _S276 = clamp(_S271, float2(0.0) , (_S269+_S270)->viewport_0.xy - float2(1.0) );
    int2 _S277 = int2(floor(_S276));
    float2 _S278 = fract(_S276);
    float _S279 = clamp(0.34999999403953552 + _S274, 0.34999999403953552, 1.29999995231628418);
    float3 _S280 = float3(0.0) ;

#line 97
    int y_4 = int(0);

#line 97
    float3 sum_0 = _S280;

#line 97
    float total_1 = 0.0;

    for(;;)
    {

#line 99
        if(y_4 < int(2))
        {
        }
        else
        {

#line 99
            break;
        }

#line 99
        int x_5 = int(0);

#line 99
        float3 sum_1 = sum_0;

#line 99
        float total_2 = total_1;

        for(;;)
        {

#line 101
            if(x_5 < int(2))
            {
            }
            else
            {

#line 101
                break;
            }

#line 101
            int2 _S281 = clampPixel_0(_S269, _S270, _S277 + int2(x_5, y_4));


            int3 _S282 = int3(_S281, int(0));

#line 104
            float _S283 = ((kernelContext_19->water_0->refractionDepth_0).read(vec<uint,2>(((_S282)).xy), uint(((_S282)).z)).x);

#line 104
            bool _S284;
            if(_S283 <= 0.0)
            {

#line 105
                _S284 = true;

#line 105
            }
            else
            {

#line 105
                _S284 = _S283 > _S272;

#line 105
            }

#line 105
            if(_S284)
            {

#line 106
                x_5 = x_5 + int(1);

#line 101
                continue;
            }

#line 101
            float3 _S285 = worldAt_0(_S269, _S270, float2(_S281) + float2(0.5) , _S283);

#line 107
            float _S286 = _S285.y;
            if(_S286 > (kernelContext_19->surfaceLevel_0 + 0.05999999865889549))
            {

#line 109
                x_5 = x_5 + int(1);

#line 101
                continue;
            }

#line 110
            float _S287 = 1.0 - smoothstep(0.10000000149011612, _S279, abs(_S286 - _S273));

#line 110
            float _S288;
            if(x_5 == int(0))
            {

#line 111
                _S288 = 1.0 - _S278.x;

)cy_msl",
    R"cy_msl(#line 111
            }
            else
            {

#line 111
                _S288 = _S278.x;

#line 111
            }

#line 111
            float _S289;

#line 111
            if(y_4 == int(0))
            {

#line 111
                _S289 = 1.0 - _S278.y;

#line 111
            }
            else
            {

#line 111
                _S289 = _S278.y;

#line 111
            }

#line 111
            float _S290 = _S288 * _S289 * _S287;

#line 111
            float3 _S291 = untonemap_1(((kernelContext_19->water_0->refraction_0).read(vec<uint,2>(((_S282)).xy), uint(((_S282)).z))).xyz, kernelContext_19);

            float total_3 = total_2 + _S290;

#line 113
            sum_1 = sum_1 + float3(_S290)  * _S291;

#line 113
            total_2 = total_3;

#line 101
            x_5 = x_5 + int(1);

#line 101
        }

#line 99
        y_4 = y_4 + int(1);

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
        sum_0 = _S275;

#line 116
    }

#line 116
    return sum_0;
}


#line 116
float causticFocus_0(WaterParams_0 device* _S292, uint _S293, float2 _S294, float _S295, float _S296)
{

#line 116
    WaterParams_0 device* _S297 = _S292+_S293;

#line 116
    float4 _S298 = _S297->caustic_0;

#line 134
    uint _S299 = min(uint(_S297->caustic_0.x), 16U);

#line 134
    uint index_7 = 0U;

#line 134
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 135
        if(index_7 < _S299)
        {
        }
        else
        {

#line 135
            break;
        }


        float _S300 = _S297->trains_0[index_7].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S300 * _S296 * 0.63661974668502808) * _S297->trains_0[index_7].w * _S300 * _S300 * cos(dot(_S297->trains_0[index_7].xy, _S294) * _S300 + _S297->phases_0[index_7 / 4U][index_7 % 4U]);

#line 135
        index_7 = index_7 + 1U;

#line 135
        laplacian_0 = laplacian_1;

#line 135
    }

#line 144
    return min(1.0 / max(abs(1.0 + _S295 * _S297->surface_0.w * laplacian_0), 0.00009999999747379), _S298.y);
}


#line 144
float causticGain_0(WaterParams_0 device* _S301, uint _S302, const WaterBed_0 thread* _S303, float3 _S304, KernelContext_0 thread* kernelContext_20)
{

#line 144
    WaterParams_0 device* _S305 = _S301+_S302;

#line 144
    float3 _S306 = _S303->bed_0;

#line 388
    float _S307 = max(kernelContext_20->surfaceLevel_0 - _S303->bed_0.y, 0.0);
    float3 _S308 = _S304 * float3(saturate(- kernelContext_20->push_0->light_0.y)) ;
    float3 _S309 = float3(1.0) ;

#line 390
    float _S310 = dot(_S308, _S309) / max(dot(_S308 + kernelContext_20->push_0->ambient_0.xyz, _S309), 9.99999997475242708e-07);
    float _S311 = exp(- _S305->extinction_0.y * _S307);

#line 391
    float _S312 = _S303->shallow_0;


    bool _S313 = (_S303->shallow_0) > 0.0;

#line 394
    float focus_0;

    if(_S313)
    {

#line 396
        focus_0 = mix(_S303->footprint_0, max(_S303->footprint_0, 0.34999999403953552 + 0.15999999642372131 * _S307), _S312);

#line 396
    }
    else
    {

#line 396
        focus_0 = _S303->footprint_0;

#line 396
    }

#line 396
    float _S314 = causticFocus_0(_S301, _S302, _S306.xz, _S307, focus_0);


    if(_S313)
    {

#line 399
        focus_0 = 1.0 + (_S314 - 1.0) * (1.0 - 0.46000000834465027 * _S312);

#line 399
    }
    else
    {

#line 399
        focus_0 = _S314;

#line 399
    }



    return 1.0 + _S305->surface_0.z * _S310 * _S311 * (focus_0 - 1.0);
}


#line 403
float3 refractedRadiance_0(const VertexOutput_0 thread* _S315, WaterParams_0 device* _S316, uint _S317, float4 device* _S318, const WaterBed_0 thread* _S319, float3 _S320, float3 _S321, KernelContext_0 thread* kernelContext_21)
{

#line 403
    WaterParams_0 device* _S322 = _S316+_S317;

#line 403
    float _S323 = _S319->shallow_0;

#line 437
    bool _S324 = (_S319->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_0;



    if(_S324)
    {

#line 441
        bedRadiance_0 = _S322->extinction_0.xyz * (float3(1.0)  - float3(_S323)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_0 = _S322->extinction_0.xyz;

#line 441
    }

    float3 _S325 = exp(- bedRadiance_0 * float3(_S319->path_0) );
    int3 _S326 = int3(_S319->bentPixel_0, int(0));

#line 444
    float3 _S327 = untonemap_1(((kernelContext_21->water_0->refraction_0).read(vec<uint,2>(((_S326)).xy), uint(((_S326)).z))).xyz, kernelContext_21);
    if((_S319->bentDepth_0) > 0.0)
    {
        if(_S324)
        {

#line 447
            float3 _S328 = shallowBedFilter_0(_S316, _S317, float2(_S319->pixel_0) + _S319->bend_0, _S315->clip_0.z, _S319->bed_0.y, _S319->footprint_0, _S327, kernelContext_21);

#line 447
            bedRadiance_0 = mix(_S327, _S328, float3(_S323) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_0 = _S327;

#line 447
        }

#line 457
        if((_S322->surface_0.z) > 0.0)
        {

#line 457
            float _S329 = causticGain_0(_S316, _S317, _S319, _S320, kernelContext_21);

#line 457
            bedRadiance_0 = bedRadiance_0 * float3(_S329) ;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_0 = _S327;

#line 445
    }

#line 462
    return bedRadiance_0 * _S325 + (float3(1.0)  - _S325) * _S322->inScatter_0.xyz * _S321;
}


)cy_msl",
    R"cy_msl(#line 462
CyFogAtPoint_0 fogTo_0(WaterParams_0 device* _S330, uint _S331, float3 _S332, KernelContext_0 thread* kernelContext_22)
{

#line 462
    WaterParams_0 device* _S333 = _S330+_S331;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_0;
    (&clear_0)->transmittance_0 = float3(1.0) ;
    (&clear_0)->inScattering_0 = float3(0.0) ;
    if((_S333->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_0;
    }

#line 16
    CyFogAtPoint_0 _S334 = cyFogAt_1(_S332, kernelContext_22);

    thread CyFogAtPoint_0 air_0 = _S334;

#line 18
    float3 _S335 = untonemap_1((&air_0)->inScattering_0, kernelContext_22);
    (&air_0)->inScattering_0 = _S335;
    return air_0;
}


#line 20
float3 withoutAir_0(WaterParams_0 device* _S336, uint _S337, float3 _S338, float3 _S339, KernelContext_0 thread* kernelContext_23)
{

#line 20
    CyFogAtPoint_0 _S340 = fogTo_0(_S336, _S337, _S339, kernelContext_23);

#line 39
    return max(_S338 - _S340.inScattering_0, float3(0.0) ) / max(_S340.transmittance_0, float3(0.01999999955296516) );
}


#line 39
float waterFresnel_0(WaterParams_0 device* _S341, uint _S342, float3 _S343, float3 _S344)
{

#line 39
    WaterParams_0 device* _S345 = _S341+_S342;

#line 512 "water_shading.slang"
    float _S346 = _S345->inScatter_0.w;
    float _S347 = 1.0 - saturate(dot(_S343, _S344));

#line 519
    return _S346 + (1.0 - _S346) * (pow(_S347, 5.0) / (1.0 + 2.59999990463256836 * _S345->caustic_0.z * _S345->caustic_0.w * _S347 * _S347));
}


#line 519
float3 oceanSkyProbe_0(WaterParams_0 device* _S348, uint _S349, float3 _S350, float _S351)
{

#line 519
    WaterParams_0 device* _S352 = _S348+_S349;

#line 305
    float _S353 = mix(clamp(_S350.y, -1.0, 1.0), 0.27000001072883606, _S351 * _S351);


    return mix(mix(_S352->probeHorizon_0.xyz, _S352->probeZenith_0.xyz, float3(sqrt(max(0.0, _S353))) ), _S352->probeGround_0.xyz, float3(saturate(- _S353)) );
}


#line 308
CyFogAtPoint_0 fogTo_1(WaterParams_0 device* _S354, uint _S355, float3 _S356, KernelContext_0 thread* kernelContext_24)
{

#line 308
    WaterParams_0 device* _S357 = _S354+_S355;

#line 12 "water_air.slang"
    thread CyFogAtPoint_0 clear_1;
    (&clear_1)->transmittance_0 = float3(1.0) ;
    (&clear_1)->inScattering_0 = float3(0.0) ;
    if((_S357->opticalDetail_0.w) < 0.5)
    {

#line 16
        return clear_1;
    }

#line 16
    CyFogAtPoint_0 _S358 = cyFogAt_0(_S356, kernelContext_24);

    thread CyFogAtPoint_0 air_1 = _S358;

#line 18
    float3 _S359 = untonemap_0((&air_1)->inScattering_0, kernelContext_24);
    (&air_1)->inScattering_0 = _S359;
    return air_1;
}


#line 20
CyFogAtPoint_0 fogBeforeSky_0(WaterParams_0 device* _S360, uint _S361, float3 _S362, KernelContext_0 thread* kernelContext_25)
{

#line 27
    if(((_S360+_S361)->opticalDetail_0.w) < 0.5)
    {

#line 27
        CyFogAtPoint_0 _S363 = fogTo_1(_S360, _S361, _S362, kernelContext_25);
        return _S363;
    }

#line 29
    int3 _S364 = int3(int(0), int(0), int(0));

#line 29
    float3 _S365 = ((kernelContext_25->water_0->fog_0).read(vec<uint,2>(((_S364)).xy), uint(((_S364)).z))).xyz;

#line 29
    CyFogAtPoint_0 _S366 = fogTo_1(_S360, _S361, (_S362 + _S365 * float3(max(0.30000001192092896 - dot(_S362, _S365), 0.0)) ) * float3(9000.0) , kernelContext_25);

    return _S366;
}


#line 111 "water_body.slang"
struct Traced_0
{
    float2 at_1;
    float seen_0;
};


#line 111
float3 projected_0(WaterParams_0 device* _S367, uint _S368, float3 _S369, float thread* _S370, KernelContext_0 thread* kernelContext_26)
{

#line 111
    WaterParams_0 device* _S371 = _S367+_S368;

#line 7 "water_picture.slang"
    float4 _S372 = float4(_S369, 1.0);
    float _S373 = dot(kernelContext_26->push_0->row3_0, _S372);

#line 8
    *_S370 = _S373;
    float3 _S374 = float3(dot(kernelContext_26->push_0->row0_0, _S372), dot(kernelContext_26->push_0->row1_0, _S372), dot(kernelContext_26->push_0->row2_0, _S372)) / float3(_S373) ;
    return float3((_S374.xy * float2(0.5, -0.5) + float2(0.5) ) * _S371->viewport_0.xy, _S374.z);
}


#line 10
float behind_0(WaterParams_0 device* _S375, uint _S376, float3 _S377, bool thread* _S378, KernelContext_0 thread* kernelContext_27)
{

#line 10
    WaterParams_0 device* _S379 = _S375+_S376;

#line 10
    int2 _S380 = clampPixel_0(_S375, _S376, int2(_S377.xy));

#line 17
    int3 _S381 = int3(_S380, int(0));

#line 17
    float _S382 = ((kernelContext_27->water_0->refractionDepth_0).read(vec<uint,2>(((_S381)).xy), uint(((_S381)).z)).x);
    bool _S383 = _S382 <= 0.0;

#line 18
    *_S378 = _S383;



    float2 _S384 = float3((float2(_S380) + float2(0.5) ) / _S379->viewport_0.xy * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0).xy;

#line 22
    float _S385 = 1.0 / dot(_S379->inverse3_0, float4(_S384, max(_S382, 1.00000001168609742e-07), 1.0));
    float _S386 = 1.0 / dot(_S379->inverse3_0, float4(_S384, max(_S377.z, 1.00000001168609742e-07), 1.0));

#line 23
    float _S387;
    if(_S383)
    {

#line 24
        _S387 = -1.0;

#line 24
    }
    else
    {

#line 24
        _S387 = _S386 - _S385;

#line 24
    }

#line 24
    return _S387;
}


#line 24
bool climbs_0(WaterParams_0 device* _S388, uint _S389, float3 _S390, float2 _S391, float thread* _S392, KernelContext_0 thread* kernelContext_28)
{

#line 24
    int2 _S393 = clampPixel_0(_S388, _S389, int2(_S391));

#line 125 "water_body.slang"
    int3 _S394 = int3(_S393, int(0));

#line 125
    float _S395 = ((kernelContext_28->water_0->refractionDepth_0).read(vec<uint,2>(((_S394)).xy), uint(((_S394)).z)).x);

#line 125
    float3 _S396 = worldAt_0(_S388, _S389, float2(_S393) + float2(0.5) , max(_S395, 1.00000001168609742e-07));
    float3 _S397 = _S396 - _S390;
    *_S392 = _S397.y / max(length(_S397.xz), 0.10000000149011612);
    return _S395 > 0.0;
}


#line 128
Traced_0 goesOn_0(WaterParams_0 device* _S398, uint _S399, float3 _S400, float3 _S401, float2 _S402, KernelContext_0 thread* kernelContext_29)
{

#line 136
    thread Traced_0 result_7;
    (&result_7)->at_1 = _S402;
    (&result_7)->seen_0 = 0.0;
    float _S403 = _S401.y / max(length(_S401.xz), 0.05000000074505806);

#line 139
    float before_1 = -1000.0;

#line 139
    uint i_2 = 0U;

    for(;;)
    {

#line 141
        if(i_2 <= 6U)
        {
        }
        else
        {

#line 141
            break;
        }
        float _S404 = _S402.y;

#line 143
        float _S405 = _S404 * (1.0 - float(i_2) / 6.0);

#line 143
        float2 _S406 = float2(_S402.x, _S405);
        thread float climb_0;

#line 144
        bool _S407 = climbs_0(_S398, _S399, _S400, _S406, &climb_0, kernelContext_29);
        if(!_S407)
        {

#line 146
            break;
        }

#line 147
        if(climb_0 >= _S403)
        {
            float _S408 = saturate((climb_0 - _S403) / max(climb_0 - before_1, 0.00009999999747379));
            if(i_2 == 0U)
            {

#line 150
                before_1 = _S405;

#line 150
            }
            else
            {

#line 150
                before_1 = _S405 + _S408 * _S404 / 6.0;

#line 150
            }

#line 150
            (&result_7)->at_1.y = before_1;
            (&result_7)->seen_0 = 1.0;
            return result_7;
        }
        float _S409 = climb_0;
        (&result_7)->at_1 = _S406;
        (&result_7)->seen_0 = 1.0 - smoothstep(0.05000000074505806, 0.60000002384185791, _S403 - climb_0);

)cy_msl",
    R"cy_msl(#line 141
        uint i_3 = i_2 + 1U;

#line 141
        before_1 = _S409;

#line 141
        i_2 = i_3;

#line 141
    }

#line 158
    return result_7;
}


#line 158
Traced_0 trace_0(WaterParams_0 device* _S410, uint _S411, float3 _S412, float3 _S413, KernelContext_0 thread* kernelContext_30)
{

#line 158
    float met_0;

#line 158
    bool _S414;

#line 158
    WaterParams_0 device* _S415 = _S410+_S411;

#line 163
    thread Traced_0 result_8;
    (&result_8)->at_1 = float2(0.0) ;
    (&result_8)->seen_0 = 0.0;
    thread float w0_0;
    thread float w1_0;

    float _S416 = dot(kernelContext_30->push_0->row3_0.xyz, _S413);
    float _S417 = dot(kernelContext_30->push_0->row3_0, float4(_S412, 1.0));

#line 170
    float past_0;
    if(_S416 < 0.0)
    {

#line 171
        past_0 = min(4000.0, 0.94999998807907104 * _S417 / - _S416);

#line 171
    }
    else
    {

#line 171
        past_0 = 4000.0;

#line 171
    }

#line 171
    float3 _S418 = projected_0(_S410, _S411, _S412, &w0_0, kernelContext_30);

#line 171
    float3 _S419 = projected_0(_S410, _S411, _S412 + _S413 * float3(past_0) , &w1_0, kernelContext_30);

#line 178
    float2 _S420 = _S418.xy;

#line 178
    float2 _S421 = _S419.xy - _S420;
    float2 _S422 = select(- _S420 / min(_S421, float2(-0.00009999999747379) ), (_S415->viewport_0.xy - float2(1.0)  - _S420) / max(_S421, float2(0.00009999999747379) ), _S421 > (float2(0.0) ));

    float _S423 = saturate(min(_S422.x, _S422.y));

#line 181
    past_0 = 0.0;

#line 181
    uint i_4 = 1U;
    for(;;)
    {

#line 182
        if(i_4 <= 28U)
        {
        }
        else
        {

#line 182
            met_0 = -1.0;

#line 182
            break;
        }
        float _S424 = float(i_4) / 28.0;
        float _S425 = _S424 * _S424 * _S423;
        float3 _S426 = mix(_S418, _S419, float3(_S425) );
        thread bool sky_0;

#line 187
        float _S427 = behind_0(_S410, _S411, _S426, &sky_0, kernelContext_30);



        float _S428 = abs(1.0 / dot(_S415->inverse3_0, float4(0.0, 0.0, max(_S426.z, 1.00000001168609742e-07), 1.0)) - 1.0 / dot(_S415->inverse3_0, float4(0.0, 0.0, max(mix(_S418, _S419, float3(past_0) ).z, 1.00000001168609742e-07), 1.0)));

        if(_S427 > 0.0)
        {

#line 193
            _S414 = _S427 < (2.0 * _S428 + 1.0);

#line 193
        }
        else
        {

#line 193
            _S414 = false;

#line 193
        }

#line 193
        if(_S414)
        {

#line 193
            met_0 = _S425;


            break;
        }

#line 182
        uint i_5 = i_4 + 1U;

#line 182
        past_0 = _S425;

#line 182
        i_4 = i_5;

#line 182
    }

#line 200
    if(met_0 < 0.0)
    {

        float2 _S429 = mix(_S418, _S419, float3(_S423) ).xy;

#line 203
        texture2d<float, access::sample> _S430 = kernelContext_30->water_0->refractionDepth_0;

#line 203
        int2 _S431 = clampPixel_0(_S410, _S411, int2(_S429));
        int3 _S432 = int3(_S431, int(0));

#line 204
        float _S433 = ((_S430).read(vec<uint,2>(((_S432)).xy), uint(((_S432)).z)).x);
        if(_S423 < 1.0)
        {

#line 205
            _S414 = true;

#line 205
        }
        else
        {

#line 205
            _S414 = _S433 > 0.0;

#line 205
        }

#line 205
        if(_S414)
        {

#line 205
            Traced_0 _S434 = goesOn_0(_S410, _S411, _S412, _S413, _S429, kernelContext_30);
            return _S434;
        }

#line 207
        (&result_8)->at_1 = _S429;
        (&result_8)->seen_0 = 1.0;
        return result_8;
    }

#line 209
    i_4 = 0U;

    for(;;)
    {

#line 211
        if(i_4 < 5U)
        {
        }
        else
        {

#line 211
            break;
        }
        float _S435 = 0.5 * (past_0 + met_0);
        thread bool sky_1;

#line 214
        float _S436 = behind_0(_S410, _S411, mix(_S418, _S419, float3(_S435) ), &sky_1, kernelContext_30);
        if(_S436 > 0.0)
        {

#line 215
            met_0 = _S435;

#line 215
        }
        else
        {

#line 215
            past_0 = _S435;

#line 215
        }

#line 211
        i_4 = i_4 + 1U;

#line 211
    }

#line 220
    (&result_8)->at_1 = mix(_S418, _S419, float3(met_0) ).xy;
    (&result_8)->seen_0 = 1.0;
    return result_8;
}


#line 231
float3 pictureAround_0(WaterParams_0 device* _S437, uint _S438, float2 _S439, float _S440, KernelContext_0 thread* kernelContext_31)
{

#line 228
    float2 _S441 = _S439 - float2(0.5) ;
    float _S442 = 0.5 + 2.5 * _S440 * (_S437+_S438)->viewport_0.y / 1080.0;
    float3 _S443 = float3(0.0) ;
    array<float2, int(4)> _S444 = { float2(0.34999999403953552, 0.93999999761581421), float2(-0.93999999761581421, 0.34999999403953552), float2(-0.34999999403953552, -0.93999999761581421), float2(0.93999999761581421, -0.34999999403953552) };

#line 231
    uint i_6 = 0U;

#line 231
    float3 sum_2 = _S443;

    for(;;)
    {

#line 233
        if(i_6 < 4U)
        {
        }
        else
        {

#line 233
            break;
        }

#line 233
        int2 _S445 = clampPixel_0(_S437, _S438, int2(round(_S441 + _S444[i_6] * float2(_S442) )));



        int3 _S446 = int3(_S445, int(0));

#line 237
        float3 _S447 = untonemap_1(((kernelContext_31->water_0->refraction_0).read(vec<uint,2>(((_S446)).xy), uint(((_S446)).z))).xyz, kernelContext_31);

#line 237
        float3 sum_3 = sum_2 + min(_S447, float3(8.0) );

#line 233
        i_6 = i_6 + 1U;

#line 233
        sum_2 = sum_3;

#line 233
    }

#line 239
    return sum_2 * float3(0.25) ;
}

)cy_msl",
    R"cy_msl(
#line 239
float3 reflectedWorld_0(WaterParams_0 device* _S448, uint _S449, float3 _S450, float3 _S451, float3 _S452, float _S453, KernelContext_0 thread* kernelContext_32)
{

#line 245
    float3 ray_0 = reflect(- _S452, _S451);

    float3 ray_1 = normalize(float3(ray_0.x, max(abs(ray_0.y), 0.01999999955296516), ray_0.z));
    float _S454 = (_S448+_S449)->caustic_0.w;

#line 248
    float _S455 = min(sqrt(_S454 * _S454 + _S453), 1.0);

#line 248
    float3 _S456 = oceanSkyProbe_0(_S448, _S449, ray_1, _S455);

#line 248
    CyFogAtPoint_0 _S457 = fogBeforeSky_0(_S448, _S449, ray_1, kernelContext_32);


    float3 sky_2 = _S456 * _S457.transmittance_0 + _S457.inScattering_0;

#line 251
    Traced_0 _S458 = trace_0(_S448, _S449, _S450, ray_1, kernelContext_32);

    if((_S458.seen_0) <= 0.0)
    {

#line 254
        return sky_2;
    }

#line 254
    float3 _S459 = pictureAround_0(_S448, _S449, _S458.at_1, _S455, kernelContext_32);
    return mix(sky_2, _S459, float3(_S458.seen_0) );
}


#line 255
BodyLight_0 bodyLight_0(const VertexOutput_0 thread* _S460, WaterParams_0 device* _S461, uint _S462, const SurfaceDetail_0 thread* _S463, KernelContext_0 thread* kernelContext_33)
{

#line 255
    WaterParams_0 device* _S464 = _S461+_S462;

#line 255
    float3 _S465 = _S460->world_3;

#line 293
    float3 _S466 = normalize(kernelContext_33->push_0->eye_0.xyz - _S460->world_3);

#line 293
    float3 _S467 = _S463->normal_3;

#line 292
    thread BodyLight_0 light_1;


    float3 _S468 = kernelContext_33->push_0->sun_1.xyz;

#line 295
    float _S469 = sunThroughClouds_0(_S460->world_3, kernelContext_33);

#line 295
    float3 _S470 = _S468 * float3(_S469) ;

#line 295
    float _S471 = sunReaches_0(_S465, kernelContext_33);

#line 295
    float3 _S472 = _S470 * float3(_S471) ;

#line 295
    (&light_1)->direct_1 = _S472;
    float3 _S473 = kernelContext_33->push_0->ambient_0.xyz + _S472 * float3(saturate(- kernelContext_33->push_0->light_0.y)) ;

#line 296
    float4 device* noTable_words_0 = kernelContext_33->cloudShadow_0->aerial_0;

#line 296
    WaterBed_0 _S474 = findWaterBed_0(_S460, _S461, _S462, normalize(mix(_S460->normal_2, _S467, float3(0.5) )), _S467, kernelContext_33);

#line 296
    thread WaterBed_0 _S475 = _S474;

#line 296
    float3 _S476 = refractedRadiance_0(_S460, _S461, _S462, noTable_words_0, &_S475, _S472, _S473, kernelContext_33);

#line 296
    bool _S477;

#line 305
    if((_S464->opticalDetail_0.w) > 0.5)
    {

#line 305
        _S477 = (_S474.bentDepth_0) > 0.0;

#line 305
    }
    else
    {

#line 305
        _S477 = false;

#line 305
    }

#line 305
    float3 refracted_0;

#line 305
    if(_S477)
    {

        int3 _S478 = int3(_S474.bentPixel_0, int(0));

#line 308
        float3 _S479 = untonemap_1(((kernelContext_33->water_0->refraction_0).read(vec<uint,2>(((_S478)).xy), uint(((_S478)).z))).xyz, kernelContext_33);
        float3 _S480 = exp(- _S464->extinction_0.xyz * float3(_S474.path_0) );

#line 309
        float3 _S481 = withoutAir_0(_S461, _S462, _S479, _S474.bed_0, kernelContext_33);

#line 309
        refracted_0 = max(_S476 + (_S481 - _S479) * _S480, float3(0.0) );

#line 305
    }
    else
    {

#line 305
        refracted_0 = _S476;

#line 305
    }

#line 305
    float _S482 = waterFresnel_0(_S461, _S462, _S467, _S466);

#line 313
    (&light_1)->fresnel_0 = _S482;

    float3 _S483 = (&light_1)->direct_1 * float3(kernelContext_33->push_0->sun_1.w) ;

#line 315
    float _S484 = _S463->unresolvedSlope_1;

#line 315
    float _S485 = sunOnRipples_0(_S467, _S466, _S463->unresolvedSlope_1, kernelContext_33);

#line 315
    float3 _S486 = _S483 * float3(_S485) ;

#line 315
    float3 _S487 = reflectedWorld_0(_S461, _S462, _S465, _S467, _S466, _S484, kernelContext_33);
    (&light_1)->reflected_0 = _S487;
    (&light_1)->own_2 = float3((1.0 - _S482))  * refracted_0 + _S486;
    (&light_1)->bed_1 = _S474;
    return light_1;
}


#line 319
float smoothedShoreColumn_0(const VertexOutput_0 thread* _S488, WaterParams_0 device* _S489, uint _S490, const WaterBed_0 thread* _S491, float _S492, KernelContext_0 thread* kernelContext_34)
{

#line 553 "water_shading.slang"
    float _S493 = clamp(1.39999997615814209 / max(_S492, 0.00100000004749745), 1.0, 24.0);

#line 553
    float3 _S494 = _S491->straightBed_0;
    float _S495 = _S491->straightBed_0.y;

#line 554
    int i_7 = int(0);

#line 554
    float heightSum_0 = _S495;

#line 554
    float weight_0 = 1.0;

    for(;;)
    {

#line 556
        if(i_7 < int(6))
        {
        }
        else
        {

#line 556
            break;
        }

#line 556
        int2 _S496 = clampPixel_0(_S489, _S490, _S491->pixel_0 + int2(round(float2(shoreTapX_0(i_7), shoreTapZ_0(i_7)) * float2(_S493) )));



        int3 _S497 = int3(_S496, int(0));

#line 560
        float _S498 = ((kernelContext_34->water_0->refractionDepth_0).read(vec<uint,2>(((_S497)).xy), uint(((_S497)).z)).x);
        if(_S498 <= 0.0)
        {

#line 562
            i_7 = i_7 + int(1);

#line 556
            continue;
        }

#line 556
        float3 _S499 = worldAt_0(_S489, _S490, float2(_S496) + float2(0.5) , _S498);

#line 564
        float _S500 = _S499.y;

#line 564
        if(!shoreTapUsable_0(_S500, _S495, length(_S499.xz - _S494.xz)))
        {

#line 565
            i_7 = i_7 + int(1);

#line 556
            continue;
        }

#line 567
        float weight_1 = weight_0 + 1.0;

#line 567
        heightSum_0 = heightSum_0 + _S500;

#line 567
        weight_0 = weight_1;

#line 556
        i_7 = i_7 + int(1);

#line 556
    }

#line 572
    float _S501 = max(_S488->world_3.y - heightSum_0 / weight_0, 0.0);

    return mix(_S501, max(_S501, length(_S494.xz - _S488->world_3.xz)), _S491->wall_0);
}


#line 574
WaterFoam_0 riverFoam_0(const VertexOutput_0 thread* _S502, WaterParams_0 device* _S503, uint _S504, const WaterBed_0 thread* _S505, float2 _S506, KernelContext_0 thread* kernelContext_35)
{

#line 574
    WaterParams_0 device* _S507 = _S503+_S504;

#line 383 "water_body.slang"
    thread WaterFoam_0 foam_2;

#line 383
    float4 _S508 = _S502->flow_1;
    float _S509 = _S502->flow_1.z;
    float2 _S510 = _S502->world_3.xz;

#line 385
    float _S511 = max(length(dfdx(_S510)), length(dfdy(_S510)));

#line 385
    bool _S512;
    if(_S505->hasBed_0)
    {

#line 386
        _S512 = (_S505->column_4) < (2.0 * _S507->extinction_0.w);

#line 386
    }
    else
    {

#line 386
        _S512 = false;

#line 386
    }

#line 386
    float _S513;
    if(_S512)
    {

#line 387
        float _S514 = smoothedShoreColumn_0(_S502, _S503, _S504, _S505, _S511, kernelContext_35);

)cy_msl",
    R"cy_msl(#line 387
        _S513 = _S514;

#line 387
    }
    else
    {

#line 387
        _S513 = _S505->column_4;

#line 387
    }

#line 387
    float _S515;
    if(_S512)
    {

#line 388
        _S515 = 1.0 - smoothstep(0.0, _S507->extinction_0.w, _S513);

#line 388
    }
    else
    {

#line 388
        _S515 = 0.0;

#line 388
    }
    float _S516 = valueNoise_0(float3(_S506 * float2(0.69999998807907104, 1.89999997615814209), 3.0));
    if(_S512)
    {

#line 390
        _S513 = shoreFilm_0(_S513, _S516);

#line 390
    }

#line 390
    (&foam_2)->filmColumn_0 = _S513;

    float _S517 = valueNoise_0(float3(_S506 * float2(0.09000000357627869, 0.40000000596046448), 11.0));

    float _S518 = max(_S508.w * mix(0.55000001192092896, 1.10000002384185791, _S517), 0.62000000476837158 * _S515 * saturate(_S509 / 1.5) * mix(0.60000002384185791, 1.10000002384185791, _S517)) * _S507->sea_0.w;

    (&foam_2)->base_0 = 0.0;
    if(_S518 > 0.00999999977648258)
    {
        float _S519 = 1.0 - 0.6600000262260437 * saturate(_S518);
        float _S520 = whiteWater_0(_S506, _S507->surface_0.y, _S511);

        (&foam_2)->base_0 = smoothstep(_S519 - 0.15999999642372131, _S519 + 0.15999999642372131, _S520) * mix(0.5, 1.0, saturate(_S520)) * saturate(_S518 * 4.0);

#line 397
    }

#line 405
    float _S521 = (&foam_2)->base_0 * saturate(_S502->shape_4.w * 2.0 - 0.60000002384185791);

#line 405
    (&foam_2)->base_0 = _S521;
    (&foam_2)->total_0 = _S521;
    return foam_2;
}


#line 407
float3 throughFog_0(WaterParams_0 device* _S522, uint _S523, float3 _S524, float3 _S525, float3 _S526, float _S527, float3 _S528, float _S529, KernelContext_0 thread* kernelContext_36)
{

#line 407
    CyFogAtPoint_0 _S530 = fogTo_0(_S522, _S523, _S524, kernelContext_36);

#line 264
    return mix(float3(_S527)  * _S526 + _S525 * _S530.transmittance_0 + float3((1.0 - _S527))  * _S530.inScattering_0, _S528 * _S530.transmittance_0 + _S530.inScattering_0, float3(_S529) );
}


#line 264
float4 withFoam_0(const VertexOutput_0 thread* _S531, WaterParams_0 device* _S532, uint _S533, const BodyLight_0 thread* _S534, const WaterFoam_0 thread* _S535, float _S536, KernelContext_0 thread* kernelContext_37)
{

#line 264
    float3 _S537 = foamRadiance_0(_S535, _S534->direct_1, saturate(dot(_S531->normal_2, - kernelContext_37->push_0->light_0.xyz)), kernelContext_37);

#line 264
    float _S538;

#line 327
    if((&_S534->bed_1)->hasBed_0)
    {

#line 327
        _S538 = swashCoverage_0(_S535->filmColumn_0, saturate(_S535->total_0));

#line 327
    }
    else
    {

#line 327
        _S538 = 1.0;

#line 327
    }

#line 327
    float3 _S539 = throughFog_0(_S532, _S533, _S531->world_3, _S534->own_2, _S534->reflected_0, _S534->fresnel_0, _S537, _S535->total_0, kernelContext_37);

#line 327
    float3 _S540 = tonemap_0(_S539, kernelContext_37);
    return float4(_S540, _S538 * _S536);
}


#line 411
[[fragment]] pixelOutput_0 riverFragment(pixelInput_0 _S541 [[stage_in]], float4 clip_1 [[position]], WaterBodySurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 411
    thread KernelContext_0 kernelContext_38;

#line 411
    (&kernelContext_38)->water_0 = water_1;

#line 411
    (&kernelContext_38)->push_0 = push_1;

#line 411
    (&kernelContext_38)->cloudShadow_0 = cloudShadow_1;

#line 411
    thread VertexOutput_0 _S542;

#line 411
    (&_S542)->clip_0 = clip_1;

#line 411
    (&_S542)->world_3 = _S541.world_2;

#line 411
    (&_S542)->normal_2 = _S541.normal_1;

#line 411
    (&_S542)->color_1 = _S541.color_0;

#line 411
    (&_S542)->flow_1 = _S541.flow_0;

#line 411
    (&_S542)->shape_4 = _S541.shape_3;

    uint _S543 = uint(push_1->eye_0.w);

#line 413
    WaterParams_0 device* _S544 = water_1->params_0;

#line 413
    WaterParams_0 device* _S545 = water_1->params_0+_S543;
    (&kernelContext_38)->surfaceLevel_0 = (&_S542)->world_3.y;
    float2 _S546 = normalize((&_S542)->shape_4.xy);
    float _S547 = (&_S542)->shape_4.z;
    (&_S542)->normal_2 = normalize(float3(_S546.x * _S547, 1.0, _S546.y * _S547));


    float2 _S548 = float2((&_S542)->flow_1.x - _S545->sea_0.x * _S545->surface_0.y, (&_S542)->flow_1.y);
    VertexOutput_0 _S549 = _S542;

#line 421
    SurfaceDetail_0 _S550 = riverRipples_0(water_1->params_0, _S543, _S548, _S546, _S547, (&_S542)->flow_1.z, (&_S542)->flow_1.w, &kernelContext_38);

#line 421
    thread VertexOutput_0 _S551 = _S549;

#line 421
    thread SurfaceDetail_0 _S552 = _S550;

#line 421
    BodyLight_0 _S553 = bodyLight_0(&_S551, _S544, _S543, &_S552, &kernelContext_38);

    VertexOutput_0 _S554 = _S542;

#line 423
    thread VertexOutput_0 _S555 = _S542;

#line 423
    thread WaterBed_0 _S556 = _S553.bed_1;

#line 423
    WaterFoam_0 _S557 = riverFoam_0(&_S555, _S544, _S543, &_S556, _S548, &kernelContext_38);

#line 423
    float _S558 = (&_S542)->shape_4.w;

#line 423
    thread VertexOutput_0 _S559 = _S554;

#line 423
    thread BodyLight_0 _S560 = _S553;

#line 423
    thread WaterFoam_0 _S561 = _S557;

#line 423
    float4 _S562 = withFoam_0(&_S559, _S544, _S543, &_S560, &_S561, _S558, &kernelContext_38);

#line 423
    pixelOutput_0 _S563 = { _S562 };

#line 423
    return _S563;
}

)cy_msl");

}  // namespace cy::sample::world
