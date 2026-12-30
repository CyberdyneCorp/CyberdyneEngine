#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the particle renderer. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::particles {

/// cyStripVertex.metal, 7345 bytes.
inline constexpr char kStripVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 70 "src/rendering/shaders/cy/strip.slang"
constant array<float2, int(6)> kCorners_0 = { float2(0.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0), float2(0.0, -1.0), float2(1.0, 1.0), float2(0.0, 1.0) };

#line 44
struct CyStripVertex_0
{
    float4 positionAndWidth_0;
    float4 color_0;
    float4 alongAndStrip_0;
};


#line 10 "src/rendering/shaders/cy/cluster.slang"
struct ClusterGrid_0
{
    packed_uint3 dimensions_0;
    uint maxLightsPerCluster_0;
    float nearPlane_0;
    float farPlane_0;
    float sliceScale_0;
    float sliceBias_0;
};


#line 131 "src/rendering/shaders/cy/frame.slang"
struct CyFrameData_0
{
    float4 relativeToClipRow0_0;
    float4 relativeToClipRow1_0;
    float4 relativeToClipRow2_0;
    float4 relativeToClipRow3_0;
    float4 previousRelativeToClipRow0_0;
    float4 previousRelativeToClipRow1_0;
    float4 previousRelativeToClipRow2_0;
    float4 previousRelativeToClipRow3_0;
    float4 relativeToViewRow0_0;
    float4 relativeToViewRow1_0;
    float4 relativeToViewRow2_0;
    float4 relativeToViewRow3_0;
    float4 ambientAndOcclusion_0;
    float4 extentAndInverse_0;
    ClusterGrid_0 clusterGrid_0;
    uint4 counts_0;
    uint4 materialOffsets_0;
    float4 temporalFeedback_0;
    float4 temporalJitter_0;
    uint4 materialTextures_0;
    float4 shadowToClipRow0_0;
    float4 shadowToClipRow1_0;
    float4 shadowToClipRow2_0;
    float4 shadowToClipRow3_0;
    uint4 shadowControl_0;
    uint4 occlusionControl_0;
    uint4 softShadowControl_0;
    float4 softShadowShape_0;
    uint4 probeVolumeControl_0;
    float4 probeVolumeOrigin_0;
    float4 probeVolumeParams_0;
    uint4 decalControl_0;
    uint4 volumetricFogControl_0;
    uint4 motionControl_0;
    uint4 lightmapControl_0;
    uint4 lightmapLayout_0;
    uint4 lightmapShadowLights_0;
    uint4 lightmapDirectLights_0;
    uint4 lightmapDebug_0;
    uint4 giControl_0;
    uint4 lightingControl_0;
    uint4 directionalLights_0;
    float4 viewmodelToClipRow0_0;
    float4 viewmodelToClipRow1_0;
    float4 viewmodelToClipRow2_0;
    float4 viewmodelToClipRow3_0;
    float4 previousViewmodelToClipRow0_0;
    float4 previousViewmodelToClipRow1_0;
    float4 previousViewmodelToClipRow2_0;
    float4 previousViewmodelToClipRow3_0;
    uint4 viewmodelControl_0;
    uint4 spotShadowControl_0;
    array<float4, int(32)> spotShadowToClip_0;
    uint4 sunCascadeControl_0;
    uint4 sunCascadeCorners_0;
    float4 sunCascadeBlend_0;
    array<float4, int(4)> sunCascades_0;
    uint4 lampShadowControl_0;
    array<uint4, int(32)> lampShadows_0;
    array<float4, int(2)> spotShadowSizes_0;
};


#line 34 "src/rendering/shaders/cy/light.slang"
struct Light_0
{
    packed_float3 positionRelativeToCamera_0;
    float range_0;
    packed_float3 direction_0;
    float intensity_0;
    packed_float3 color_1;
    uint kind_0;
    float2 spotScaleBias_0;
    uint shapeWord_0;
    uint layerMask_0;
};


#line 404 "src/rendering/shaders/cy/frame.slang"
struct CyDrawInstance_0
{
    uint instanceSlot_0;
    uint material_0;
    uint parameterOffset_0;
    uint giAddress_0;
    uint layerMask_1;
    uint lodAndFade_0;
    uint surface_0;
    uint flags_0;
};


struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


struct CyFrameViewSet_default_0
{
    CyFrameData_0 constant* frame_0;
    Light_0 device* lights_0;
    uint2 device* clusterHeaders_0;
    uint device* clusterIndices_0;
    CyDrawInstance_0 device* drawInstances_0;
    CyInstanceTransform_0 device* instances_0;
    uint device* materialWords_0;
};


#line 426
struct KernelContext_0
{
    CyStripVertex_0 device* cyStrips_0;
    CyFrameViewSet_default_0 constant* cyFrameView_0;
};


#line 492
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S1 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S1), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S1), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S1), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S1));
}


#line 78 "src/rendering/shaders/cy/strip.slang"
float3 sideAt_0(float3 position_0, float3 tangent_0)
{
    float3 _S2 = cross(tangent_0, - position_0);
    float _S3 = dot(_S2, _S2);

#line 81
    float3 _S4;
    if(_S3 > 9.999999960041972e-13)
    {

#line 82
        _S4 = _S2 * float3(rsqrt(_S3)) ;

#line 82
    }
    else
    {

#line 82
        _S4 = float3(0.0, 0.0, 0.0);

#line 82
    }

#line 82
    return _S4;
}


#line 82
struct cyStripVertex_Result_0
{
    float4 position_1 [[position]];
    float2 coordinates_0 [[user(TEXCOORD)]];
    float4 color_2 [[user(TEXCOORD_1)]];
};


#line 60
struct CyStripOutput_0
{
    float4 position_2;
    float2 coordinates_1;
    float4 color_3;
};


#line 60
[[vertex]] cyStripVertex_Result_0 cyStripVertex(uint vertexId_0 [[vertex_id]], CyStripVertex_0 device* cyStrips_1 [[buffer(0)]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]])
{

#line 60
    CyStripOutput_0 _S5;

#line 60
    thread KernelContext_0 kernelContext_1;

#line 60
    (&kernelContext_1)->cyStrips_0 = cyStrips_1;

#line 60
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 60
    for(;;)
    {

#line 92
        uint _S6 = vertexId_0 / 6U;
        uint _S7 = vertexId_0 % 6U;
        CyStripVertex_0 _S8 = (&kernelContext_1)->cyStrips_0[_S6];
        CyStripVertex_0 _S9 = (&kernelContext_1)->cyStrips_0[_S6 + 1U];

#line 95
        CyStripVertex_0 _S10;

        if((kCorners_0[_S7].x) > 0.5)
        {

#line 97
            _S10 = _S9;

#line 97
        }
        else
        {

#line 97
            _S10 = _S8;

#line 97
        }

#line 97
        CyStripVertex_0 _S11 = _S10;
        float3 _S12 = _S10.positionAndWidth_0.xyz;

        thread CyStripOutput_0 output_0;
        float _S13 = kCorners_0[_S7].y;

#line 101
        (&output_0)->coordinates_1 = float2(_S10.alongAndStrip_0.x, _S13);
        (&output_0)->color_3 = _S10.color_0;

#line 107
        float3 _S14 = _S8.positionAndWidth_0.xyz;

#line 107
        float3 _S15 = _S9.positionAndWidth_0.xyz - _S14;

#line 107
        bool _S16;
        if(!((as_type<uint>((_S8.alongAndStrip_0.y))) == (as_type<uint>((_S9.alongAndStrip_0.y)))))
        {

#line 108
            _S16 = true;

#line 108
        }
        else
        {

#line 108
            _S16 = (dot(_S15, _S15)) <= 9.999999960041972e-13;

#line 108
        }

#line 108
        if(_S16)
        {

#line 108
            float4 _S17 = transformToClip_0(_S14, &kernelContext_1);

            (&output_0)->position_2 = _S17;

#line 110
            _S5 = output_0;
            break;
        }

#line 111
        float4 _S18 = transformToClip_0(_S12 + sideAt_0(_S12, _S15) * float3((_S13 * _S11.positionAndWidth_0.w)) , &kernelContext_1);



        (&output_0)->position_2 = _S18;

#line 115
        _S5 = output_0;
        break;
    }

#line 116
    thread cyStripVertex_Result_0 _S19;

#line 116
    (&_S19)->position_1 = _S5.position_2;

#line 116
    (&_S19)->coordinates_0 = _S5.coordinates_1;

#line 116
    (&_S19)->color_2 = _S5.color_3;

#line 116
    return _S19;
}

)cy_msl";

/// cyStripFragment.metal, 756 bytes.
inline constexpr char kStripFragmentMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 14 "src/rendering/shaders/cy/globals.slang"
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 34 "src/rendering/shaders/cy/light.slang"
struct pixelInput_0
{
    float2 coordinates_0 [[user(TEXCOORD)]];
    float4 color_0 [[user(TEXCOORD_1)]];
};


#line 120 "src/rendering/shaders/cy/strip.slang"
[[fragment]] pixelOutput_0 cyStripFragment(pixelInput_0 _S1 [[stage_in]], float4 position_0 [[position]])
{


    float _S2 = _S1.coordinates_0.y;

#line 124
    pixelOutput_0 _S3 = { float4(_S1.color_0.xyz * float3((_S1.color_0.w * saturate(1.0 - _S2 * _S2) * saturate(1.0 - _S1.coordinates_0.x))) , 0.0) };

#line 133
    return _S3;
}

)cy_msl";

}  // namespace cy::rendering::particles
