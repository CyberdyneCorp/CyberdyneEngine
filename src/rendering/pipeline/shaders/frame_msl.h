#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the rendering frame. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

#include <cstddef>
#include <initializer_list>

namespace cy::rendering::pipeline {

namespace detail {

/// One MSL module assembled from several raw-string chunks. See embed_msl.py for why.
template <std::size_t Size>
struct MslText {
    char text[Size];
};

template <std::size_t... Sizes>
consteval MslText<(Sizes + ...) - sizeof...(Sizes) + 1> join_msl(const char (&... chunks)[Sizes]) {
    MslText<(Sizes + ...) - sizeof...(Sizes) + 1> joined{};
    std::size_t at = 0;
    for (const char* chunk : {static_cast<const char*>(chunks)...}) {
        for (; *chunk != '\0'; ++chunk) {
            joined.text[at++] = *chunk;
        }
    }
    return joined;
}

}  // namespace detail

/// DepthVertex.metal, 8420 bytes.
inline constexpr char kFrameDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 486 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 696
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 698
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 699
        _S4 = *current_0;

#line 699
    }
    else
    {

#line 699
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 699
    }

#line 699
    thread CyInstanceTransform_0 _S5 = _S4;

#line 699
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S7 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S8 = _S7.x;

#line 26
    float _S9 = _S7.y;

#line 26
    float _S10 = 1.0 - abs(_S8) - abs(_S9);

#line 26
    thread float3 normal_0 = float3(_S8, _S9, _S10);
    float _S11 = saturate(- _S10);
    float2 _S12 = float2(_S8, _S9);

#line 28
    normal_0.xy = _S12 + select(float2(_S11) , float2(- _S11) , _S12 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cyDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 679
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 679
[[vertex]] cyDepthVertex_Result_0 cyDepthVertex(vertexInput_0 _S13 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 679
    thread KernelContext_0 kernelContext_2;

#line 679
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 679
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 707
    CyDrawInstance_0 _S14 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S15 = cyFrameView_1->instances_0[_S14.instanceSlot_0];

#line 708
    thread CyInstanceTransform_0 _S16 = _S15;

#line 708
    float3 _S17 = transformToRelative_0(&_S16, _S13.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 709
    float4 _S18 = transformToClip_0(_S17, &kernelContext_2);

    (&output_0)->position_1 = _S18;
    (&output_0)->currentClip_1 = _S18;

#line 712
    thread CyInstanceTransform_0 _S19 = _S15;

#line 712
    float3 _S20 = previousRelativeOf_0(_S14.instanceSlot_0, &_S19, _S13.previousModelPosition_1, &kernelContext_2);
    float4 _S21 = float4(_S20, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S21));



    float3 _S22 = decodeOctahedral_0(_S13.packedNormal_0.xy);

#line 718
    thread CyInstanceTransform_0 _S23 = _S15;

#line 718
    float3 _S24 = rotateToRelative_0(&_S23, _S22);

#line 718
    (&output_0)->normal_2 = _S24;

#line 718
    thread cyDepthVertex_Result_0 _S25;

#line 718
    (&_S25)->position_0 = output_0.position_1;

#line 718
    (&_S25)->normal_1 = output_0.normal_2;

#line 718
    (&_S25)->currentClip_0 = output_0.currentClip_1;

#line 718
    (&_S25)->previousClip_0 = output_0.previousClip_1;

#line 718
    return _S25;
}

)cy_msl";

/// DepthFragment.metal, 4907 bytes.
inline constexpr char kFrameDepthFragmentMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 12 "src/rendering/shaders/cy/packing.slang"
float2 encodeOctahedral_0(float3 normal_0)
{
    float3 _S1 = normal_0 / float3((abs(normal_0.x) + abs(normal_0.y) + abs(normal_0.z))) ;
    float2 _S2 = _S1.xy;

#line 15
    float2 encoded_0;
    if((_S1.z) < 0.0)
    {

#line 16
        encoded_0 = (float2(1.0)  - abs(_S1.yx)) * select(float2(-1.0) , float2(1.0) , _S2 >= (float2(0.0) ));

#line 16
    }
    else
    {

#line 16
        encoded_0 = _S2;

#line 16
    }

#line 16
    float2 _S3 = float2(0.5) ;



    return encoded_0 * _S3 + _S3;
}


#line 722 "src/rendering/shaders/cy/frame.slang"
struct CyDepthOutput_0
{
    float4 normalRoughness_0 [[color(0)]];
    float2 velocity_0 [[color(1)]];
};


#line 722
struct pixelInput_0
{
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 729
[[fragment]] CyDepthOutput_0 cyDepthFragment(pixelInput_0 _S4 [[stage_in]], float4 position_0 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_0 [[buffer(1)]])
{
    thread CyDepthOutput_0 output_0;
    (&output_0)->normalRoughness_0 = float4(encodeOctahedral_0(normalize(_S4.normal_1)), 1.0, 1.0);

#line 740
    float2 _S5 = _S4.currentClip_0.xy / float2(_S4.currentClip_0.w)  - cyFrameView_0->frame_0->temporalJitter_0.xy * float2(2.0)  * cyFrameView_0->frame_0->extentAndInverse_0.zw;

    float2 _S6 = _S4.previousClip_0.xy / float2(_S4.previousClip_0.w) ;
    (&output_0)->velocity_0 = float2((_S6.x - _S5.x) * 0.5, (_S5.y - _S6.y) * 0.5);

    return output_0;
}

)cy_msl";

/// ShadowVertex.metal, 5496 bytes.
inline constexpr char kFrameShadowVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 493 "src/rendering/shaders/cy/frame.slang"
float4 transformToShadowClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow3_0, _S2));
}


#line 496
struct cyShadowVertex_Result_0
{
    float4 position_0 [[position]];
};


#line 496
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
};


#line 654
struct CyShadowVertex_0
{
    float4 position_1;
};


#line 654
[[vertex]] cyShadowVertex_Result_0 cyShadowVertex(vertexInput_0 _S3 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 654
    thread KernelContext_0 kernelContext_1;

#line 654
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 654
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 664
    thread CyShadowVertex_0 output_0;

#line 664
    thread CyInstanceTransform_0 _S4 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

#line 664
    float3 _S5 = transformToRelative_0(&_S4, _S3.modelPosition_1);

#line 664
    float4 _S6 = transformToShadowClip_0(_S5, &kernelContext_1);
    (&output_0)->position_1 = _S6;

#line 665
    thread cyShadowVertex_Result_0 _S7;

#line 665
    (&_S7)->position_0 = output_0.position_1;

#line 665
    return _S7;
}

)cy_msl";

/// ShadowFragment.metal, 372 bytes.
inline constexpr char kFrameShadowFragmentMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 90 "core"
struct pixelOutput_0
{
    float output_0 [[color(0)]];
};


#line 670 "src/rendering/shaders/cy/frame.slang"
[[fragment]] pixelOutput_0 cyShadowFragment(float4 position_0 [[position]])
{

#line 670
    pixelOutput_0 _S1 = { position_0.z };

    return _S1;
}

)cy_msl";

/// ForwardVertex.metal, 7546 bytes.
inline constexpr char kFrameForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 486 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S3 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S4 = _S3.x;

#line 26
    float _S5 = _S3.y;

#line 26
    float _S6 = 1.0 - abs(_S4) - abs(_S5);

#line 26
    thread float3 normal_0 = float3(_S4, _S5, _S6);
    float _S7 = saturate(- _S6);
    float2 _S8 = float2(_S4, _S5);

#line 28
    normal_0.xy = _S8 + select(float2(_S7) , float2(- _S7) , _S8 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cyForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 750
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 750
[[vertex]] cyForwardVertex_Result_0 cyForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 750
    thread KernelContext_0 kernelContext_1;

#line 750
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 750
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 771
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 773
    thread CyInstanceTransform_0 _S11 = _S10;

#line 773
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 774
    float4 _S13 = transformToClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;



    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 779
    thread CyInstanceTransform_0 _S15 = _S10;

#line 779
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 779
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 782
    thread cyForwardVertex_Result_0 _S17;

#line 782
    (&_S17)->position_0 = output_0.position_1;

#line 782
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 782
    (&_S17)->normal_1 = output_0.normal_2;

#line 782
    (&_S17)->uv_0 = output_0.uv_2;

#line 782
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 782
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 782
    return _S17;
}

)cy_msl";

/// ForwardFragment.metal, 132239 bytes.
inline constexpr auto kFrameForwardFragmentMslText = detail::join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 1824 "src/rendering/shaders/cy/frame.slang"
struct CyFrameFogVolume_0
{
    uint slot_0;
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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 14 "src/rendering/shaders/cy/globals.slang"
struct CyGlobalsData_0
{
    float timeSeconds_0;
    float deltaSeconds_0;
    float exposureStops_0;
    float windStrength_0;
    float4 windDirectionAndSpeed_0;
};


#line 4463 "hlsl.meta.slang"
struct _Array_default_Texture2D128_0
{
    array<texture2d<float, access::sample>, int(128)> data_0;
};


#line 1187
struct CyFrameGlobalSet_default_0
{
    CyGlobalsData_0 constant* globals_0 [[id(0)]];
    array<texture2d<float, access::sample>, 128> textures_0 [[id(1)]];
    sampler sampler_0 [[id(129)]];
};


#line 1187
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyFrameGlobalSet_default_0 constant* cyFrameGlobals_0;
};


#line 1827 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_0(const CyFrameFogVolume_0 thread* this_0, int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

    int3 _S1 = int3(coordinate_0, int(0));

#line 1830
    return ((kernelContext_0->cyFrameGlobals_0->textures_0[this_0->slot_0]).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)));
}


#line 65 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyFogLerp_0(float3 a_0, float3 b_0, float t_0)
{
    return a_0 + (b_0 - a_0) * float3(t_0) ;
}


#line 76
float3 cyFogPlane_0(const CyFrameFogVolume_0 thread* source_0, float4 shape_0, uint slice_0, float2 texel_0, uint which_0, KernelContext_0 thread* kernelContext_1)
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
    float4 _S9 = CyFrameFogVolume_texel_0(source_0, int2(_S8, row0_1), kernelContext_1);

#line 91
    float3 _S10 = _S9.xyz;
    int _S11 = column_0 + int(_S6);

#line 92
    float4 _S12 = CyFrameFogVolume_texel_0(source_0, int2(_S11, row0_1), kernelContext_1);

#line 91
    float3 bottom_0 = cyFogLerp_0(_S10, _S12.xyz, tx_0);

#line 91
    float4 _S13 = CyFrameFogVolume_texel_0(source_0, int2(_S8, row1_1), kernelContext_1);

    float3 _S14 = _S13.xyz;

#line 93
    float4 _S15 = CyFrameFogVolume_texel_0(source_0, int2(_S11, row1_1), kernelContext_1);

    return cyFogLerp_0(bottom_0, cyFogLerp_0(_S14, _S15.xyz, tx_0), ty_0);
}


#line 48
struct CyFogAtPoint_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 1827 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_1(const CyFrameFogVolume_0 thread* this_1, int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

    int3 _S16 = int3(coordinate_1, int(0));

#line 1830
    return ((kernelContext_2->cyFrameGlobals_0->textures_0[this_1->slot_0]).read(vec<uint,2>(((_S16)).xy), uint(((_S16)).z)));
}


#line 70 "src/rendering/shaders/cy/volumetric_fog.slang"
float cyFogSliceDepth_0(float4 shape_1, float4 planes_0, float slice_1)
{
    float _S17 = shape_1.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_1 + 1.0, _S17) / _S17, max(shape_1.w, 1.0)));
}


#line 100
CyFogAtPoint_0 cyFogAt_0(const CyFrameFogVolume_0 thread* source_1, float3 relativePosition_0, KernelContext_0 thread* kernelContext_3)
{
    thread CyFogAtPoint_0 result_0;
    float3 _S18 = float3(1.0) ;

#line 103
    (&result_0)->transmittance_0 = _S18;
    float3 _S19 = float3(0.0) ;

#line 104
    (&result_0)->inScattering_0 = _S19;

#line 104
    float4 _S20 = CyFrameFogVolume_texel_1(source_1, int2(int(0), int(0)), kernelContext_3);

#line 104
    float4 _S21 = CyFrameFogVolume_texel_1(source_1, int2(int(1), int(0)), kernelContext_3);

#line 104
    float4 _S22 = CyFrameFogVolume_texel_1(source_1, int2(int(2), int(0)), kernelContext_3);

#line 104
    float4 _S23 = CyFrameFogVolume_texel_1(source_1, int2(int(3), int(0)), kernelContext_3);

#line 104
    float4 _S24 = CyFrameFogVolume_texel_1(source_1, int2(int(4), int(0)), kernelContext_3);

#line 104
    float4 _S25 = CyFrameFogVolume_texel_1(source_1, int2(int(5), int(0)), kernelContext_3);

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
        float3 _S31 = cyFogPlane_0(source_1, _S23, _S30, texel_1, 0U, kernelContext_3);

#line 135
        float3 _S32 = cyFogPlane_0(source_1, _S23, _S30, texel_1, 1U, kernelContext_3);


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
    float3 _S35 = cyFogPlane_0(source_1, _S23, farSlice_0, texel_1, 0U, kernelContext_3);

#line 130
    float3 _S36 = cyFogPlane_0(source_1, _S23, farSlice_0, texel_1, 1U, kernelContext_3);

#line 145
    (&result_0)->transmittance_0 = cyFogLerp_0(nearT_0, _S35, fraction_0);
    (&result_0)->inScattering_0 = cyFogLerp_0(nearS_0, _S36, fraction_0);
    return result_0;
}


#line 788 "src/rendering/shaders/cy/frame.slang"
struct CyFrameShadowMap_0
{
    uint slot_1;
};


#line 6 "src/rendering/shaders/cy/sampling.slang"
float radicalInverseBase2_0(uint index_0)
{

    uint bits_0 = (index_0 << 16U) | (index_0 >> 16U);
    uint bits_1 = ((bits_0 & 1431655765U) << 1U) | ((bits_0 & 2863311530U) >> 1U);
    uint bits_2 = ((bits_1 & 858993459U) << 2U) | ((bits_1 & 3435973836U) >> 2U);
    uint bits_3 = ((bits_2 & 252645135U) << 4U) | ((bits_2 & 4042322160U) >> 4U);

    return float(((bits_3 & 16711935U) << 8U) | ((bits_3 & 4278255360U) >> 8U)) * 2.32830643653869629e-10;
}

float2 hammersley_0(uint index_1, uint count_0)
{
    return float2(float(index_1) / float(count_0), radicalInverseBase2_0(index_1));
}


#line 106 "src/rendering/shaders/cy/shadow.slang"
float2 shadowDiscTap_0(int index_2, int count_1, float cosine_0, float sine_0)
{
    float2 _S37 = hammersley_0(uint(index_2), uint(count_1));

    float _S38 = _S37.y * 6.28318548202514648;
    float2 _S39 = float2(cos(_S38), sin(_S38)) * float2(sqrt(_S37.x)) ;
    float _S40 = _S39.x;

#line 112
    float _S41 = _S39.y;

#line 112
    return float2(_S40 * cosine_0 - _S41 * sine_0, _S40 * sine_0 + _S41 * cosine_0);
}


#line 458 "src/rendering/shaders/cy/frame.slang"
float4 cyMaterialSampleTextureLevel_0(uint bindlessIndex_0, float2 uv_0, float level_0, KernelContext_0 thread* kernelContext_4)
{
    return ((kernelContext_4->cyFrameGlobals_0->textures_0[bindlessIndex_0]).sample((kernelContext_4->cyFrameGlobals_0->sampler_0), (uv_0), level((level_0))));
}


#line 791
float CyFrameShadowMap_storedDepth_0(const CyFrameShadowMap_0 thread* this_2, float2 uv_1, KernelContext_0 thread* kernelContext_5)
{

#line 791
    float4 _S42 = cyMaterialSampleTextureLevel_0(this_2->slot_1, uv_1, 0.0, kernelContext_5);

    return _S42.x;
}


#line 149 "src/rendering/shaders/cy/shadow.slang"
float pcssFilter_0(const CyFrameShadowMap_0 thread* source_2, float2 uv_2, float receiver_0, float radius_0, float rotation_0, int taps_0, KernelContext_0 thread* kernelContext_6)
{

    float _S43 = cos(rotation_0);
    float _S44 = sin(rotation_0);

#line 153
    int index_3 = int(0);

#line 153
    float lit_0 = 0.0;

    for(;;)
    {

#line 155
        if(index_3 < taps_0)
        {
        }
        else
        {

#line 155
            break;
        }

#line 155
        float _S45 = CyFrameShadowMap_storedDepth_0(source_2, uv_2 + shadowDiscTap_0(index_3, taps_0, _S43, _S44) * float2(radius_0) , kernelContext_6);

#line 155
        float _S46;


        if(receiver_0 >= _S45)
        {

#line 158
            _S46 = 1.0;

#line 158
        }
        else
        {

#line 158
            _S46 = 0.0;

#line 158
        }

#line 158
        float lit_1 = lit_0 + _S46;

#line 155
        index_3 = index_3 + int(1);

#line 155
        lit_0 = lit_1;

#line 155
    }

#line 160
    return lit_0 / float(taps_0);
}


#line 89
struct PcssBlockers_0
{
    float averageDepth_0;
    float count_2;
};


#line 791 "src/rendering/shaders/cy/frame.slang"
float CyFrameShadowMap_storedDepth_1(const CyFrameShadowMap_0 thread* this_3, float2 uv_3, KernelContext_0 thread* kernelContext_7)
{

#line 791
    float4 _S47 = cyMaterialSampleTextureLevel_0(this_3->slot_1, uv_3, 0.0, kernelContext_7);

    return _S47.x;
}


#line 116 "src/rendering/shaders/cy/shadow.slang"
PcssBlockers_0 pcssBlockerSearch_0(const CyFrameShadowMap_0 thread* source_3, float2 uv_4, float receiver_1, float searchRadius_0, float rotation_1, int taps_1, KernelContext_0 thread* kernelContext_8)
{


    float _S48 = cos(rotation_1);
    float _S49 = sin(rotation_1);
    thread PcssBlockers_0 result_1;
    (&result_1)->averageDepth_0 = 0.0;
    (&result_1)->count_2 = 0.0;

#line 124
    int index_4 = int(0);
    for(;;)
    {

#line 125
        if(index_4 < taps_1)
        {
        }
        else
        {

#line 125
            break;
        }

#line 125
        float _S50 = CyFrameShadowMap_storedDepth_1(source_3, uv_4 + shadowDiscTap_0(index_4, taps_1, _S48, _S49) * float2(searchRadius_0) , kernelContext_8);


        if(_S50 > receiver_1)
        {
            (&result_1)->averageDepth_0 = (&result_1)->averageDepth_0 + _S50;
            (&result_1)->count_2 = (&result_1)->count_2 + 1.0;

#line 128
        }

#line 125
        index_4 = index_4 + int(1);

#line 125
    }

#line 134
    if(((&result_1)->count_2) > 0.0)
    {
        (&result_1)->averageDepth_0 = (&result_1)->averageDepth_0 / (&result_1)->count_2;

#line 134
    }



    return result_1;
}


#line 128 "src/rendering/shaders/cy/decal.slang"
float2 cyDecalWordUv_0(uint index_5, uint rows_0)
{

    return (float2(float(index_5 % 1024U), float(index_5 / 1024U)) + float2(0.5) ) / float2(1024.0, float(max(rows_0, 1U)));
}


#line 121
uint cyDecalWordFromTexel_0(float4 texel_2)
{
    uint4 _S51 = uint4(round(saturate(texel_2) * float4(255.0) ));
    return (((_S51.x) | ((_S51.y) << 8U)) | ((_S51.z) << 16U)) | ((_S51.w) << 24U);
}


#line 1738 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_0(uint index_6, KernelContext_0 thread* kernelContext_9)
{

#line 1738
    float4 _S52 = cyMaterialSampleTextureLevel_0(kernelContext_9->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_6, kernelContext_9->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_9);


    return cyDecalWordFromTexel_0(_S52);
}


#line 113 "src/rendering/shaders/cy/decal.slang"
float3 wordFloat3_0(uint index_7, KernelContext_0 thread* kernelContext_10)
{

#line 113
    uint _S53 = CyFrameDecalSource_word_0(index_7, kernelContext_10);

)cy_msl",
    R"cy_msl(    float _S54 = (as_type<float>((_S53)));

#line 115
    uint _S55 = CyFrameDecalSource_word_0(index_7 + 1U, kernelContext_10);

#line 115
    float _S56 = (as_type<float>((_S55)));

#line 115
    uint _S57 = CyFrameDecalSource_word_0(index_7 + 2U, kernelContext_10);

#line 115
    return float3(_S54, _S56, (as_type<float>((_S57))));
}


#line 108
float wordFloat_0(uint index_8, KernelContext_0 thread* kernelContext_11)
{

#line 108
    uint _S58 = CyFrameDecalSource_word_0(index_8, kernelContext_11);

    return (as_type<float>((_S58)));
}


#line 151 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyApplyFog_0(const CyFrameFogVolume_0 thread* source_4, float3 radiance_0, float3 relativePosition_1, KernelContext_0 thread* kernelContext_12)
{

#line 151
    CyFogAtPoint_0 _S59 = cyFogAt_0(source_4, relativePosition_1, kernelContext_12);


    return radiance_0 * _S59.transmittance_0 + _S59.inScattering_0;
}


#line 164 "src/rendering/shaders/cy/shadow.slang"
struct PcssShape_0
{
    float penumbraPerDepth_0;
    float minRadius_0;
    float maxRadius_0;
    int blockerTaps_0;
    int filterTaps_0;
};


#line 143
float pcssPenumbraRadius_0(float receiver_2, float averageBlocker_0, float penumbraPerDepth_1)
{
    return max(averageBlocker_0 - receiver_2, 0.0) * penumbraPerDepth_1;
}


#line 181
float pcssVisibility_0(const CyFrameShadowMap_0 thread* source_5, float2 uv_5, float receiver_3, const PcssShape_0 thread* shape_2, float rotation_2, KernelContext_0 thread* kernelContext_13)
{

#line 182
    float _S60 = shape_2->penumbraPerDepth_0;

#line 182
    float _S61 = shape_2->minRadius_0;

#line 182
    float _S62 = shape_2->maxRadius_0;

#line 182
    PcssBlockers_0 _S63 = pcssBlockerSearch_0(source_5, uv_5, receiver_3, clamp((1.0 - receiver_3) * shape_2->penumbraPerDepth_0, shape_2->minRadius_0, shape_2->maxRadius_0), rotation_2, shape_2->blockerTaps_0, kernelContext_13);

#line 189
    if((_S63.count_2) == 0.0)
    {
        return 1.0;
    }

#line 191
    float _S64 = pcssFilter_0(source_5, uv_5, receiver_3, clamp(pcssPenumbraRadius_0(receiver_3, _S63.averageDepth_0, _S60), _S61, _S62), rotation_2, shape_2->filterTaps_0, kernelContext_13);



    return _S64;
}


#line 71 "src/rendering/shaders/cy/decal.slang"
struct CyDecalReceiver_0
{
    float3 relativePosition_2;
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


#line 1738 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_1(uint index_9, KernelContext_0 thread* kernelContext_14)
{

#line 1738
    float4 _S65 = cyMaterialSampleTextureLevel_0(kernelContext_14->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_9, kernelContext_14->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_14);


    return cyDecalWordFromTexel_0(_S65);
}


#line 192 "src/rendering/shaders/cy/decal.slang"
float cyDecalAngleFade_0(float cosine_1, float limit_0)
{

#line 192
    bool _S66;

    if(cosine_1 <= 0.0)
    {

#line 194
        _S66 = true;

#line 194
    }
    else
    {

#line 194
        _S66 = cosine_1 <= limit_0;

#line 194
    }

#line 194
    if(_S66)
    {
        return 0.0;
    }
    float _S67 = (cosine_1 - limit_0) / max(1.0 - limit_0, 0.00009999999747379);
    return _S67 * _S67 * (3.0 - 2.0 * _S67);
}


float cyDecalDistanceFade_0(float metres_0, float start_0, float end_0)
{
    float _S68 = max(end_0, start_0 + 0.00009999999747379);
    if(metres_0 <= start_0)
    {
        return 1.0;
    }
    if(metres_0 >= _S68)
    {
        return 0.0;
    }
    float _S69 = 1.0 - (metres_0 - start_0) / (_S68 - start_0);
    return _S69 * _S69 * (3.0 - 2.0 * _S69);
}


#line 458 "src/rendering/shaders/cy/frame.slang"
float4 cyMaterialSampleTextureLevel_1(uint bindlessIndex_1, float2 uv_6, float level_1, KernelContext_0 thread* kernelContext_15)
{
    return ((kernelContext_15->cyFrameGlobals_0->textures_0[bindlessIndex_1]).sample((kernelContext_15->cyFrameGlobals_0->sampler_0), (uv_6), level((level_1))));
}


#line 1743
float CyFrameDecalSource_mask_0(uint slot_2, float2 uv_7, KernelContext_0 thread* kernelContext_16)
{

#line 1743
    float4 _S70 = cyMaterialSampleTextureLevel_1(slot_2, uv_7, 0.0, kernelContext_16);

    return _S70.w;
}


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S71 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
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


#line 147 "src/rendering/shaders/cy/decal.slang"
float decalFbm_0(float2 uv_8, float frequency_0, uint seed_0)
{
    float _S79 = float(seed_0 % 4096U) * 1.61800003051757812;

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
        float sum_1 = sum_0 + valueNoise_0(float3(uv_8 * float2(scale_0) , _S79)) * amplitude_0;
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
float cyDecalShapeCoverage_0(uint shape_3, float2 uv_9, float a_1, float b_1, uint seed_1)
{
    float _S80 = length(uv_9 - float2(0.5) ) * 2.0;
    if(shape_3 == 1U)
    {

        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S80 + (decalFbm_0(uv_9, a_1, seed_1) - 0.5) * b_1);
    }
    if(shape_3 == 2U)
    {

        return 1.0 - smoothstep(b_1 * 0.69999998807907104, b_1, abs(_S80 - a_1));
    }
    if(shape_3 == 3U)
    {

        return smoothstep(b_1, b_1 + 0.11999999731779099, decalFbm_0(uv_9, a_1, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S80));
    }
    return 1.0;
}


#line 220
void cyApplyDecal_0(uint rank_0, const CyDecalReceiver_0 thread* receiver_4, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_17)
{

#line 221
    uint _S81 = CyFrameDecalSource_word_1(4U, kernelContext_17);

    uint _S82 = _S81 + rank_0 * 36U;

#line 223
    uint _S83 = CyFrameDecalSource_word_1(_S82 + 28U, kernelContext_17);
    if((_S83 & (receiver_4->channels_0)) == 0U)
    {
        return;
    }

#line 226
    float3 _S84 = wordFloat3_0(_S82 + 4U, kernelContext_17);

#line 226
    float3 _S85 = wordFloat3_0(_S82 + 8U, kernelContext_17);

#line 226
    float3 _S86 = wordFloat3_0(_S82 + 12U, kernelContext_17);

#line 226
    float3 _S87 = receiver_4->relativePosition_2;

#line 226
    float3 _S88 = wordFloat3_0(_S82, kernelContext_17);

#line 231
    float3 _S89 = _S87 - _S88;
    float _S90 = dot(_S89, _S84);

#line 232
    float _S91 = dot(_S89, _S85);

#line 232
    float _S92 = dot(_S89, _S86);


    if(any((abs(float3(_S90, _S91, _S92))) > (float3(1.0) )))
    {
        return;
    }



    float _S93 = dot(receiver_4->geometricNormal_0, normalize(_S86));

#line 242
    float _S94 = wordFloat_0(_S82 + 3U, kernelContext_17);

#line 242
    float weight_0 = cyDecalAngleFade_0(_S93, _S94);

#line 242
    float _S95 = receiver_4->eyeDistance_0;

#line 242
    float _S96 = wordFloat_0(_S82 + 24U, kernelContext_17);

#line 242
    float _S97 = wordFloat_0(_S82 + 25U, kernelContext_17);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S95, _S96, _S97);

#line 243
    float _S98 = wordFloat_0(_S82 + 34U, kernelContext_17);

#line 243
    float weight_2;


    if(_S98 > 0.0)
    {

#line 246
        weight_2 = weight_1 * (1.0 - smoothstep(1.0 - _S98, 1.0, abs(_S92)));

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
    float2 _S99 = float2(0.5) ;


    float2 _S100 = float2(_S90, _S91) * _S99 + _S99;

#line 255
    uint _S101 = CyFrameDecalSource_word_1(_S82 + 29U, kernelContext_17);

#line 255
    float _S102 = wordFloat_0(_S82 + 30U, kernelContext_17);

#line 255
    float _S103 = wordFloat_0(_S82 + 31U, kernelContext_17);

#line 255
    uint _S104 = CyFrameDecalSource_word_1(_S82 + 35U, kernelContext_17);

#line 255
    uint _S105 = CyFrameDecalSource_word_1(_S82 + 32U, kernelContext_17);

#line 255
    float _S106;

#line 261
    if(_S105 == 4294967295U)
    {

#line 261
        _S106 = 1.0;

#line 261
    }
    else
    {

#line 261
        float _S107 = CyFrameDecalSource_mask_0(_S105, _S100, kernelContext_17);

#line 261
        _S106 = _S107;

#line 261
    }

    float _S108 = weight_2 * (cyDecalShapeCoverage_0(_S101, _S100, _S102, _S103, _S104) * _S106);
    if(_S108 <= 0.0)
    {
        return;
    }

#line 266
    float3 _S109 = wordFloat3_0(_S82 + 16U, kernelContext_17);

#line 266
    float3 _S110 = wordFloat3_0(_S82 + 20U, kernelContext_17);

#line 271
    float3 _S111 = surface_1->albedo_0;

#line 271
    float _S112 = wordFloat_0(_S82 + 7U, kernelContext_17);

#line 271
    surface_1->albedo_0 = mix(_S111, _S109, float3((_S108 * _S112)) );
    float _S113 = surface_1->roughness_0;

#line 272
    float _S114 = wordFloat_0(_S82 + 19U, kernelContext_17);

#line 272
    float _S115 = wordFloat_0(_S82 + 11U, kernelContext_17);

#line 272
    surface_1->roughness_0 = mix(_S113, _S114, _S108 * _S115);

    float _S116 = surface_1->metallic_0;

#line 274
    float _S117 = wordFloat_0(_S82 + 23U, kernelContext_17);

#line 274
    float _S118 = wordFloat_0(_S82 + 26U, kernelContext_17);

#line 274
    surface_1->metallic_0 = mix(_S116, _S117, _S108 * _S118);

    float3 _S119 = surface_1->emission_0;

#line 276
    float _S120 = wordFloat_0(_S82 + 27U, kernelContext_17);

#line 276
    surface_1->emission_0 = mix(_S119, _S110, float3((_S108 * _S120)) );

#line 276
    float _S121 = wordFloat_0(_S82 + 33U, kernelContext_17);

#line 276
    float _S122 = wordFloat_0(_S82 + 15U, kernelContext_17);

#line 284
    float _S123 = _S121 * _S122 * weight_2;
    if(_S123 > 0.0)
    {

        float2 _S124 = float2(0.00390625, 0.0);

        float2 _S125 = float2(0.0, 0.00390625);



        float3 _S126 = float3(_S123)  * (float3(((cyDecalShapeCoverage_0(_S101, _S100 + _S124, _S102, _S103, _S104) - cyDecalShapeCoverage_0(_S101, _S100 - _S124, _S102, _S103, _S104)) / 0.0078125 * (length(_S84) * 0.5)))  * normalize(_S84) + float3(((cyDecalShapeCoverage_0(_S101, _S100 + _S125, _S102, _S103, _S104) - cyDecalShapeCoverage_0(_S101, _S100 - _S125, _S102, _S103, _S104)) / 0.0078125 * (length(_S85) * 0.5)))  * normalize(_S85));


        surface_1->normal_0 = normalize(surface_1->normal_0 - (_S126 - surface_1->normal_0 * float3(dot(surface_1->normal_0, _S126)) ));

#line 285
    }

#line 299
    return;
}


#line 334
uint cyDecalTableListEntry_0(uint index_10, KernelContext_0 thread* kernelContext_18)
{

#line 334
    uint _S127 = CyFrameDecalSource_word_0(index_10, kernelContext_18);

    return _S127;
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{

    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_0(const ClusterGrid_0 thread* grid_1, uint2 pixel_0, uint2 renderExtent_0, float viewDepth_1)
{
    uint2 _S128 = grid_1->dimensions_0.xy;
    uint2 _S129 = min(uint2(float2(pixel_0) / float2(renderExtent_0) * float2(_S128)), _S128 - uint2(1U) );

#line 31
    uint _S130 = clusterSliceOf_0(grid_1, viewDepth_1);

#line 31
    return uint3(_S129, _S130);
}



uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_2, uint3 coord_0)
{
    return coord_0.x + grid_2->dimensions_0.x * (coord_0.y + grid_2->dimensions_0.y * coord_0.z);
}


#line 306 "src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(float3 relativePosition_3, float2 pixel_1, KernelContext_0 thread* kernelContext_19)
{

#line 306
    uint _S131 = CyFrameDecalSource_word_1(5U, kernelContext_19);

    if(_S131 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

#line 312
    uint _S132 = CyFrameDecalSource_word_1(8U, kernelContext_19);

#line 312
    uint _S133 = CyFrameDecalSource_word_1(9U, kernelContext_19);

#line 312
    uint _S134 = CyFrameDecalSource_word_1(10U, kernelContext_19);
    (&grid_3)->dimensions_0 = uint3(_S132, _S133, _S134);

#line 313
    uint _S135 = CyFrameDecalSource_word_1(11U, kernelContext_19);
    (&grid_3)->maxLightsPerCluster_0 = _S135;

#line 314
    float _S136 = wordFloat_0(12U, kernelContext_19);
    (&grid_3)->sliceScale_0 = _S136;

#line 315
    float _S137 = wordFloat_0(13U, kernelContext_19);
    (&grid_3)->sliceBias_0 = _S137;

#line 316
    float _S138 = wordFloat_0(14U, kernelContext_19);
    (&grid_3)->nearPlane_0 = _S138;

#line 317
    float _S139 = wordFloat_0(15U, kernelContext_19);
    (&grid_3)->farPlane_0 = _S139;
    if(_S134 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 321
    uint _S140 = CyFrameDecalSource_word_1(16U, kernelContext_19);

#line 321
    uint _S141 = CyFrameDecalSource_word_1(17U, kernelContext_19);

    uint2 _S142 = uint2(_S140, _S141);

#line 323
    float3 _S143 = wordFloat3_0(18U, kernelContext_19);

#line 323
    float _S144 = wordFloat_0(21U, kernelContext_19);
    float4 _S145 = float4(_S143, _S144);
    float _S146 = dot(_S145.xyz, relativePosition_3) + _S145.w;
    uint2 _S147 = uint2(pixel_1);

#line 326
    thread ClusterGrid_0 _S148 = grid_3;

#line 326
    uint3 _S149 = clusterCoordOf_0(&_S148, _S147, _S142, _S146);

#line 326
    thread ClusterGrid_0 _S150 = grid_3;

#line 326
    uint _S151 = clusterIndexOf_0(&_S150, _S149);

#line 326
    uint _S152 = CyFrameDecalSource_word_1(6U, kernelContext_19);

    uint _S153 = _S152 + _S151 * 2U;

#line 328
    uint _S154 = CyFrameDecalSource_word_1(_S153, kernelContext_19);

#line 328
    uint _S155 = CyFrameDecalSource_word_1(_S153 + 1U, kernelContext_19);
    return uint2(_S154, _S155);
}


#line 135
uint cyDecalCount_0(KernelContext_0 thread* kernelContext_20)
{

#line 135
    uint _S156 = CyFrameDecalSource_word_0(0U, kernelContext_20);

#line 135
    uint _S157;

    if(_S156 == 1129923651U)
    {

#line 137
        uint _S158 = CyFrameDecalSource_word_0(2U, kernelContext_20);

#line 137
        _S157 = _S158;

#line 137
    }
    else
    {

#line 137
        _S157 = 0U;

#line 137
    }

#line 137
    return _S157;
}


#line 540 "src/rendering/shaders/cy/frame.slang"
uint readMaterialUint_0(uint material_1, uint wordOffset_0, KernelContext_0 thread* kernelContext_21)
{
)cy_msl",
    R"cy_msl(    return kernelContext_21->cyFrameView_0->materialWords_0[material_1 * kernelContext_21->cyFrameView_0->frame_0->counts_0.y + wordOffset_0];
}


#line 550
uint materialTextureSlot_0(uint material_2, uint wordOffset_1, KernelContext_0 thread* kernelContext_22)
{
    if(wordOffset_1 == 4294967295U)
    {
        return 4294967295U;
    }

#line 554
    uint _S159 = readMaterialUint_0(material_2, wordOffset_1, kernelContext_22);

    return _S159;
}


#line 453
float4 cyMaterialSampleTexture_0(uint bindlessIndex_2, float2 uv_10, KernelContext_0 thread* kernelContext_23)
{
    return ((kernelContext_23->cyFrameGlobals_0->textures_0[bindlessIndex_2]).sample((kernelContext_23->cyFrameGlobals_0->sampler_0), (uv_10)));
}


#line 750
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_4;
    float3 normal_1;
    float2 uv_11;
    [[flat]] uint drawIndex_0;
    float2 lightmapUv_0;
};


#line 624
float3 surfaceNormalOf_0(uint material_3, const CyForwardVertex_0 thread* input_0, KernelContext_0 thread* kernelContext_24)
{
    float3 _S160 = normalize(input_0->normal_1);

#line 626
    uint _S161 = materialTextureSlot_0(material_3, kernelContext_24->cyFrameView_0->frame_0->materialTextures_0.y, kernelContext_24);

    if(_S161 == 4294967295U)
    {
        return _S160;
    }

#line 630
    float2 _S162 = input_0->uv_11;

#line 630
    float4 _S163 = cyMaterialSampleTexture_0(_S161, input_0->uv_11, kernelContext_24);

    float3 _S164 = _S163.xyz * float3(2.0)  - float3(1.0) ;
    float3 _S165 = dfdx(input_0->relativePosition_4);

    float2 _S166 = dfdx(_S162);
    float2 _S167 = dfdy(_S162);
    float3 _S168 = cross(dfdy(input_0->relativePosition_4), _S160);
    float3 _S169 = cross(_S160, _S165);

#line 638
    float _S170;
    if((dot(_S165, _S168)) < 0.0)
    {

#line 639
        _S170 = -1.0;

#line 639
    }
    else
    {

#line 639
        _S170 = 1.0;

#line 639
    }
    float3 _S171 = (_S168 * float3(_S166.x)  + _S169 * float3(_S167.x) ) * float3(_S170) ;
    float3 _S172 = (_S168 * float3(_S166.y)  + _S169 * float3(_S167.y) ) * float3(_S170) ;
    float _S173 = max(dot(_S171, _S171), dot(_S172, _S172));
    if(_S173 <= 0.0)
    {
        return _S160;
    }
    float _S174 = rsqrt(_S173);
    return normalize(_S171 * float3((_S164.x * _S174))  - _S172 * float3((_S164.y * _S174))  + _S160 * float3(_S164.z) );
}


#line 74 "src/rendering/shaders/cy/material.slang"
struct Surface_0
{
    float3 albedo_1;
    float3 normal_2;
    float roughness_1;
    float metallic_1;
    float3 emission_1;
    float occlusion_0;
    float opacity_0;
};




Surface_0 defaultSurface_0()
{
    thread Surface_0 surface_2;
    (&surface_2)->albedo_1 = float3(0.5) ;
    (&surface_2)->normal_2 = float3(0.0, 0.0, 1.0);
    (&surface_2)->roughness_1 = 0.5;
    (&surface_2)->metallic_1 = 0.0;
    (&surface_2)->emission_1 = float3(0.0) ;
    (&surface_2)->occlusion_0 = 1.0;
    (&surface_2)->opacity_0 = 1.0;
    return surface_2;
}


#line 530 "src/rendering/shaders/cy/frame.slang"
float3 readMaterialFloat3_0(uint material_4, uint wordOffset_2, KernelContext_0 thread* kernelContext_25)
{
    uint _S175 = material_4 * kernelContext_25->cyFrameView_0->frame_0->counts_0.y + wordOffset_2;
    return float3((as_type<float>((kernelContext_25->cyFrameView_0->materialWords_0[_S175]))), (as_type<float>((kernelContext_25->cyFrameView_0->materialWords_0[_S175 + 1U]))), (as_type<float>((kernelContext_25->cyFrameView_0->materialWords_0[_S175 + 2U]))));
}


#line 525
float readMaterialFloat_0(uint material_5, uint wordOffset_3, KernelContext_0 thread* kernelContext_26)
{
    return (as_type<float>((kernelContext_26->cyFrameView_0->materialWords_0[material_5 * kernelContext_26->cyFrameView_0->frame_0->counts_0.y + wordOffset_3])));
}


#line 586
Surface_0 surfaceOf_0(uint material_6, float3 tint_1, float2 uv_12, KernelContext_0 thread* kernelContext_27)
{
    thread Surface_0 surface_3 = defaultSurface_0();

#line 588
    float3 _S176 = readMaterialFloat3_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialOffsets_0.x, kernelContext_27);
    (&surface_3)->albedo_1 = _S176 * tint_1;

#line 589
    float _S177 = readMaterialFloat_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialOffsets_0.y, kernelContext_27);
    (&surface_3)->roughness_1 = clamp(_S177, 0.01999999955296516, 1.0);

#line 590
    float _S178 = readMaterialFloat_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialOffsets_0.z, kernelContext_27);
    (&surface_3)->metallic_1 = saturate(_S178);

#line 591
    float3 _S179 = readMaterialFloat3_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialOffsets_0.w, kernelContext_27);
    (&surface_3)->emission_1 = _S179;

#line 592
    uint _S180 = materialTextureSlot_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialTextures_0.x, kernelContext_27);


    if(_S180 != 4294967295U)
    {

#line 595
        float4 _S181 = cyMaterialSampleTexture_0(_S180, uv_12, kernelContext_27);

        (&surface_3)->albedo_1 = (&surface_3)->albedo_1 * _S181.xyz;

#line 595
    }

#line 595
    uint _S182 = materialTextureSlot_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialTextures_0.z, kernelContext_27);

#line 600
    if(_S182 != 4294967295U)
    {

#line 600
        float4 _S183 = cyMaterialSampleTexture_0(_S182, uv_12, kernelContext_27);

        float3 _S184 = _S183.xyz;
        (&surface_3)->occlusion_0 = _S184.x;
        (&surface_3)->roughness_1 = clamp((&surface_3)->roughness_1 * _S184.y, 0.01999999955296516, 1.0);
        (&surface_3)->metallic_1 = (&surface_3)->metallic_1 * _S184.z;

#line 600
    }

#line 600
    uint _S185 = materialTextureSlot_0(material_6, kernelContext_27->cyFrameView_0->frame_0->materialTextures_0.w, kernelContext_27);

#line 608
    if(_S185 != 4294967295U)
    {

#line 608
        float4 _S186 = cyMaterialSampleTexture_0(_S185, uv_12, kernelContext_27);

        (&surface_3)->emission_1 = (&surface_3)->emission_1 * _S186.xyz;

#line 608
    }



    return surface_3;
}


#line 1847
float2 lightmapCoordinate_0(uint address_0, float2 uv2_0, KernelContext_0 thread* kernelContext_28)
{
    float _S187 = float(kernelContext_28->cyFrameView_0->frame_0->lightmapLayout_0.x);

    float _S188 = float(kernelContext_28->cyFrameView_0->frame_0->lightmapLayout_0.z);

#line 1851
    float2 _S189 = float2(float(kernelContext_28->cyFrameView_0->frame_0->lightmapLayout_0.x / 128U)) ;

#line 1857
    return (float2(float(address_0 & 127U), float((address_0 >> 7U) & 127U)) * _S189 + float2(_S188)  + uv2_0 * (float2(float(((address_0 >> 14U) & 127U) + 1U), float(((address_0 >> 21U) & 127U) + 1U)) * _S189 - float2((2.0 * _S188)) ) + float2(0.0, float((address_0 >> 28U) - 1U) * _S187)) / float2(_S187, _S187 * float(kernelContext_28->cyFrameView_0->frame_0->lightmapLayout_0.y));
}


#line 1934
float3 lightmapDensityHue_0(bool lightmapped_0, float2 uv_13, float3 relativePosition_5, KernelContext_0 thread* kernelContext_29)
{
    if(!lightmapped_0)
    {
        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737);
    }


    float2 _S190 = uv_13 * float2(float(kernelContext_29->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_29->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_29->cyFrameView_0->frame_0->lightmapLayout_0.y));
    float2 _S191 = dfdx(_S190);

#line 1943
    float2 _S192 = dfdy(_S190);
    float3 _S193 = dfdx(relativePosition_5);
    float3 _S194 = dfdy(relativePosition_5);

    float _S195 = clamp(log2(max(sqrt(dot(_S191, _S191) + dot(_S192, _S192)) / max(sqrt(dot(_S193, _S193) + dot(_S194, _S194)), 9.99999971718068537e-10), 9.99999971718068537e-10) / max((as_type<float>((kernelContext_29->cyFrameView_0->frame_0->lightmapDebug_0.y))), 9.99999997475242708e-07)), -1.0, 1.0);

#line 1947
    float3 _S196;
    if(_S195 < 0.0)
    {

#line 1948
        _S196 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(0.10000000149011612, 0.25, 1.0), float3(- _S195) );

#line 1948
    }
    else
    {

#line 1948
        _S196 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(1.0, 0.15000000596046448, 0.10000000149011612), float3(_S195) );

#line 1948
    }

    uint2 _S197 = uint2(floor(_S190));
    if(((_S197.x + _S197.y) & 1U) == 0U)
    {
    }
    else
    {

#line 1951
        _S196 = _S196 * float3(0.55000001192092896) ;

#line 1951
    }

#line 1951
    return _S196;
}


#line 1918
float frameExposureStops_0(KernelContext_0 thread* kernelContext_30)
{

    return kernelContext_30->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 1918
float frameExposureStops_1(KernelContext_0 thread* kernelContext_31)
{

    return kernelContext_31->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 1929
float3 lightmapDensityColour_0(bool lightmapped_1, float2 uv_14, float3 relativePosition_6, KernelContext_0 thread* kernelContext_32)
{

#line 1929
    float3 _S198 = lightmapDensityHue_0(lightmapped_1, uv_14, relativePosition_6, kernelContext_32);

#line 1929
    float _S199 = frameExposureStops_1(kernelContext_32);

    return _S198 * float3(exp2(- _S199)) ;
}


#line 1956
float3 lightmapChartColour_0(bool lightmapped_2, uint address_1, float2 uv_15, KernelContext_0 thread* kernelContext_33)
{
    if(!lightmapped_2)
    {

#line 1958
        float _S200 = frameExposureStops_0(kernelContext_33);

        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737) * float3(exp2(- _S200)) ;
    }



    float _S201 = float(((address_1 * 2654435761U) ^ (address_1 >> 15U)) >> 8U) * 3.5762786865234375e-07;
    float _S202 = fract(_S201);
    uint _S203 = uint(_S201) % 6U;
    float _S204 = 0.89999997615814209 * (1.0 - 0.64999997615814209 * (1.0 - _S202));

#line 1968
    float3 _S205 = float3(0.89999997615814209, _S204, 0.31499999761581421);

#line 1968
    float3 colour_0;
    if(_S203 == 1U)
    {

#line 1969
        colour_0 = float3(0.89999997615814209 * (1.0 - 0.64999997615814209 * _S202), 0.89999997615814209, 0.31499999761581421);

#line 1969
    }
    else
    {

#line 1969
        colour_0 = _S205;

#line 1969
    }
    if(_S203 == 2U)
    {

#line 1970
        colour_0 = float3(0.31499999761581421, 0.89999997615814209, _S204);

#line 1970
    }
    if(_S203 == 3U)
    {

#line 1971
        colour_0 = float3(0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S202), 0.89999997615814209);

#line 1971
    }
    if(_S203 == 4U)
    {

#line 1972
        colour_0 = float3(_S204, 0.31499999761581421, 0.89999997615814209);

#line 1972
    }
    if(_S203 == 5U)
    {

#line 1973
        colour_0 = float3(0.89999997615814209, 0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S202));

#line 1973
    }


    uint2 _S206 = uint2(floor(uv_15 * float2(float(kernelContext_33->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_33->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_33->cyFrameView_0->frame_0->lightmapLayout_0.y))));

#line 1976
    float _S207;
    if(((_S206.x + _S206.y) & 1U) == 0U)
    {

#line 1977
        _S207 = 1.0;

#line 1977
    }
    else
    {

#line 1977
        _S207 = 0.69999998807907104;

#line 1977
    }
    float3 _S208 = colour_0 * float3(_S207) ;

#line 1978
    float _S209 = frameExposureStops_0(kernelContext_33);

#line 1978
    return _S208 * float3(exp2(- _S209)) ;
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_1(const ClusterGrid_0 constant* grid_4, float viewDepth_2)
{

    return uint(clamp(log2(max(viewDepth_2, grid_4->nearPlane_0)) * grid_4->sliceScale_0 + grid_4->sliceBias_0, 0.0, float(grid_4->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_1(const ClusterGrid_0 constant* grid_5, uint2 pixel_2, uint2 renderExtent_1, float viewDepth_3)
{
    uint2 _S210 = grid_5->dimensions_0.xy;
    uint2 _S211 = min(uint2(float2(pixel_2) / float2(renderExtent_1) * float2(_S210)), _S210 - uint2(1U) );

#line 31
    uint _S212 = clusterSliceOf_1(grid_5, viewDepth_3);

#line 31
    return uint3(_S211, _S212);
}



uint clusterIndexOf_1(const ClusterGrid_0 constant* grid_6, uint3 coord_1)
{
    return coord_1.x + grid_6->dimensions_0.x * (coord_1.y + grid_6->dimensions_0.y * coord_1.z);
}


#line 517 "src/rendering/shaders/cy/frame.slang"
float viewDepthOf_0(float3 relative_0, KernelContext_0 thread* kernelContext_34)
{



    return - dot(kernelContext_34->cyFrameView_0->frame_0->relativeToViewRow2_0, float4(relative_0, 1.0));
}


#line 1751
void applyFrameDecals_0(Surface_0 thread* surface_4, float3 thread* normal_3, float3 relativePosition_7, float2 fragmentCentre_0, uint receiverChannels_0, KernelContext_0 thread* kernelContext_35)
{


    thread CyDecalReceiver_0 receiver_5;
    (&receiver_5)->relativePosition_2 = relativePosition_7;
    (&receiver_5)->geometricNormal_0 = *normal_3;
    (&receiver_5)->eyeDistance_0 = length(relativePosition_7);
    (&receiver_5)->channels_0 = receiverChannels_0;
    thread CyDecalSurface_0 decalled_0;
    (&decalled_0)->albedo_0 = surface_4->albedo_1;
    (&decalled_0)->roughness_0 = surface_4->roughness_1;
    (&decalled_0)->metallic_0 = surface_4->metallic_1;
    (&decalled_0)->emission_0 = surface_4->emission_1;
    (&decalled_0)->normal_0 = *normal_3;

#line 1770
    uint _S213 = kernelContext_35->cyFrameView_0->frame_0->decalControl_0.z;

#line 1770
    uint _S214 = cyDecalCount_0(kernelContext_35);


    uint2 _S215 = uint2(0U, _S214);

#line 1773
    uint2 list_0;

#line 1773
    uint mode_0;
    if((_S213 & 2U) != 0U)
    {

#line 1774
        list_0 = _S215;

#line 1774
        mode_0 = 0U;

#line 1774
    }
    else
    {

        if((_S213 & 1U) != 0U)
        {

            if(_S214 != 0U)
            {

#line 1781
                uint2 _S216 = cyDecalTableList_0(relativePosition_7, fragmentCentre_0, kernelContext_35);

#line 1781
                list_0 = _S216;

#line 1781
            }
            else
            {

#line 1781
                list_0 = uint2(0U) ;

#line 1781
            }

#line 1781
            mode_0 = 1U;

#line 1778
        }
        else
        {

#line 1778
            bool _S217;

#line 1783
            if((kernelContext_35->cyFrameView_0->frame_0->counts_0.w) != 0U)
            {

#line 1783
                _S217 = ((&kernelContext_35->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) != 0U;

#line 1783
            }
            else
            {

#line 1783
                _S217 = false;

#line 1783
            }

#line 1783
            if(_S217)
            {
                uint2 _S218 = uint2(kernelContext_35->cyFrameView_0->frame_0->extentAndInverse_0.xy);
                uint2 _S219 = uint2(fragmentCentre_0);

#line 1786
                float _S220 = viewDepthOf_0(relativePosition_7, kernelContext_35);

#line 1786
                uint3 _S221 = clusterCoordOf_1(&kernelContext_35->cyFrameView_0->frame_0->clusterGrid_0, _S219, _S218, _S220);

#line 1786
                uint _S222 = clusterIndexOf_1(&kernelContext_35->cyFrameView_0->frame_0->clusterGrid_0, _S221);

#line 1786
                list_0 = kernelContext_35->cyFrameView_0->clusterHeaders_0[_S222 * kernelContext_35->cyFrameView_0->frame_0->counts_0.z + 1U];

#line 1786
                mode_0 = 2U;

#line 1783
            }
            else
            {

#line 1783
                list_0 = _S215;

#line 1783
                mode_0 = 0U;

#line 1783
            }

#line 1778
        }

#line 1774
    }

#line 1774
    uint slot_3 = 0U;

#line 1794
    for(;;)
    {

#line 1794
        if(slot_3 < (list_0.y))
        {
        }
        else
        {

#line 1794
            break;
        }

#line 1794
        uint rank_1;


        if(mode_0 == 1U)
        {

#line 1797
            uint _S223 = cyDecalTableListEntry_0(list_0.x + slot_3, kernelContext_35);

#line 1797
            rank_1 = _S223;

#line 1797
        }
        else
        {

)cy_msl",
    R"cy_msl(            if(mode_0 == 2U)
            {

#line 1801
                rank_1 = kernelContext_35->cyFrameView_0->clusterIndices_0[list_0.x + slot_3];

#line 1801
            }
            else
            {

#line 1801
                rank_1 = slot_3;

#line 1801
            }

#line 1797
        }

#line 1805
        if(rank_1 < _S214)
        {

#line 1805
            thread CyDecalReceiver_0 _S224 = receiver_5;

#line 1805
            cyApplyDecal_0(rank_1, &_S224, &decalled_0, kernelContext_35);

#line 1805
        }

#line 1794
        slot_3 = slot_3 + 1U;

#line 1794
    }

#line 1811
    surface_4->albedo_1 = (&decalled_0)->albedo_0;
    surface_4->roughness_1 = clamp((&decalled_0)->roughness_0, 0.01999999955296516, 1.0);
    surface_4->metallic_1 = saturate((&decalled_0)->metallic_0);
    surface_4->emission_1 = (&decalled_0)->emission_0;
    *normal_3 = (&decalled_0)->normal_0;
    return;
}


#line 1211
struct CyBakedLights_0
{
    bool active_0;
    float4 mask_0;
};


#line 1890
CyBakedLights_0 bakedLightsOf_0(bool lightmapped_3, float2 uv_16, KernelContext_0 thread* kernelContext_36)
{
    thread CyBakedLights_0 baked_0;
    (&baked_0)->active_0 = lightmapped_3;
    (&baked_0)->mask_0 = float4(1.0) ;

#line 1894
    bool _S225;
    if(lightmapped_3)
    {

#line 1895
        _S225 = (kernelContext_36->cyFrameView_0->frame_0->lightmapLayout_0.w) != 4294967295U;

#line 1895
    }
    else
    {

#line 1895
        _S225 = false;

#line 1895
    }

#line 1895
    if(_S225)
    {

#line 1895
        float4 _S226 = cyMaterialSampleTexture_0(kernelContext_36->cyFrameView_0->frame_0->lightmapLayout_0.w, uv_16, kernelContext_36);

        (&baked_0)->mask_0 = _S226;

#line 1895
    }



    return baked_0;
}


#line 486
float4 transformToClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_37)
{
    float4 _S227 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_37->cyFrameView_0->frame_0->relativeToClipRow0_0, _S227), dot(kernelContext_37->cyFrameView_0->frame_0->relativeToClipRow1_0, _S227), dot(kernelContext_37->cyFrameView_0->frame_0->relativeToClipRow2_0, _S227), dot(kernelContext_37->cyFrameView_0->frame_0->relativeToClipRow3_0, _S227));
}


#line 1406
float2 frameClusterPixel_0(uint instanceFlags_0, float3 relativePosition_8, float2 fragmentCentre_1, KernelContext_0 thread* kernelContext_38)
{
    if((instanceFlags_0 & 256U) == 0U)
    {
        return fragmentCentre_1;
    }

#line 1410
    float4 _S228 = transformToClip_0(relativePosition_8, kernelContext_38);


    float _S229 = _S228.w;

#line 1413
    bool _S230;

#line 1413
    if(_S229 <= 0.0)
    {

#line 1413
        _S230 = true;

#line 1413
    }
    else
    {

#line 1413
        float _S231 = viewDepthOf_0(relativePosition_8, kernelContext_38);

#line 1413
        _S230 = _S231 < ((&kernelContext_38->cyFrameView_0->frame_0->clusterGrid_0)->nearPlane_0);

#line 1413
    }

#line 1413
    if(_S230)
    {
        return float2(-1.0, -1.0);
    }
    float2 _S232 = _S228.xy / float2(_S229) ;
    float _S233 = _S232.x;

#line 1418
    if((abs(_S233)) > 1.0)
    {

#line 1418
        _S230 = true;

#line 1418
    }
    else
    {

#line 1418
        _S230 = (abs(_S232.y)) > 1.0;

#line 1418
    }

#line 1418
    if(_S230)
    {
        return float2(-1.0, -1.0);
    }
    return float2(_S233 * 0.5 + 0.5, 0.5 - _S232.y * 0.5) * kernelContext_38->cyFrameView_0->frame_0->extentAndInverse_0.xy;
}


#line 1046
float3 receiverPlane_0(float3 relativePosition_9, float3 fallback_0)
{
    float3 _S234 = cross(dfdx(relativePosition_9), dfdy(relativePosition_9));
    float _S235 = dot(_S234, _S234);

#line 1049
    float3 _S236;
    if(_S235 > 0.0)
    {

#line 1050
        _S236 = _S234 * float3(rsqrt(_S235)) ;

#line 1050
    }
    else
    {

#line 1050
        _S236 = fallback_0;

#line 1050
    }

#line 1050
    return _S236;
}


#line 1064
struct CySpotReceiver_0
{
    bool active_1;
    float3 plane_0;
    float3 normal_4;
};


#line 1235
CySpotReceiver_0 spotReceiverOf_0(uint instanceFlags_1, float3 relativePosition_10, float3 normal_5, KernelContext_0 thread* kernelContext_39)
{
    thread CySpotReceiver_0 receiver_6;

#line 1237
    bool _S237;
    if((kernelContext_39->cyFrameView_0->frame_0->spotShadowControl_0.y) != 0U)
    {

#line 1238
        _S237 = true;

#line 1238
    }
    else
    {

#line 1238
        _S237 = (kernelContext_39->cyFrameView_0->frame_0->lampShadowControl_0.y) != 0U;

#line 1238
    }

#line 1238
    if(_S237)
    {

#line 1238
        _S237 = (instanceFlags_1 & 8U) != 0U;

#line 1238
    }
    else
    {

#line 1238
        _S237 = false;

#line 1238
    }

#line 1238
    (&receiver_6)->active_1 = _S237;

    (&receiver_6)->plane_0 = normal_5;
    (&receiver_6)->normal_4 = normal_5;
    if(_S237)
    {
        (&receiver_6)->plane_0 = receiverPlane_0(relativePosition_10, normal_5);

#line 1242
    }



    return receiver_6;
}


#line 61 "src/rendering/shaders/cy/light.slang"
float distanceAttenuation_0(float distanceSquared_0, float range_1)
{
    float _S238 = distanceSquared_0 / max(range_1 * range_1, 9.99999997475242708e-07);
    float _S239 = saturate(1.0 - _S238 * _S238);
    return _S239 * _S239 / max(distanceSquared_0, 0.00009999999747379);
}


#line 52
struct LightSample_0
{
    float3 direction_1;
    float3 illuminance_0;
    float attenuation_0;
};


#line 68
LightSample_0 evaluateLight_0(const Light_0 thread* light_0, float3 surfaceRelativeToCamera_0)
{
    thread LightSample_0 result_4;

#line 70
    uint _S240 = light_0->kind_0;
    if((light_0->kind_0) == 0U)
    {
        (&result_4)->direction_1 = - light_0->direction_0;
        (&result_4)->attenuation_0 = 1.0;
        (&result_4)->illuminance_0 = light_0->color_0 * float3(light_0->intensity_0) ;
        return result_4;
    }

    float3 _S241 = light_0->positionRelativeToCamera_0 - surfaceRelativeToCamera_0;
    float _S242 = dot(_S241, _S241);
    (&result_4)->direction_1 = _S241 * float3(rsqrt(max(_S242, 9.99999993922529029e-09))) ;
    (&result_4)->attenuation_0 = distanceAttenuation_0(_S242, light_0->range_0);

    if(_S240 == 2U)
    {

        float _S243 = saturate(dot(- (&result_4)->direction_1, light_0->direction_0) * light_0->spotScaleBias_0.x + light_0->spotScaleBias_0.y);
        (&result_4)->attenuation_0 = (&result_4)->attenuation_0 * (_S243 * _S243);

#line 84
    }
    else
    {



        if(_S240 == 3U)
        {

            (&result_4)->attenuation_0 = (&result_4)->attenuation_0 * saturate(dot(- (&result_4)->direction_1, light_0->direction_0) * light_0->spotScaleBias_0.x + light_0->spotScaleBias_0.y);

#line 90
        }

#line 84
    }

#line 95
    (&result_4)->illuminance_0 = light_0->color_0 * float3((light_0->intensity_0 * (&result_4)->attenuation_0)) ;
    return result_4;
}


#line 836 "src/rendering/shaders/cy/frame.slang"
struct CySunMaps_0
{
    uint count_3;
    uint index_11;
    float next_0;
};


CySunMaps_0 cySunShadowMaps_0(float3 relativePosition_11, KernelContext_0 thread* kernelContext_40)
{
    thread CySunMaps_0 maps_0;
    uint _S244 = min((kernelContext_40->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U);

#line 847
    (&maps_0)->count_3 = _S244;
    (&maps_0)->index_11 = _S244;
    (&maps_0)->next_0 = 0.0;
    float _S245 = length(relativePosition_11);

#line 850
    uint candidate_0 = 0U;
    for(;;)
    {

#line 851
        if(candidate_0 < ((&maps_0)->count_3))
        {
        }
        else
        {

#line 851
            break;
        }
        float _S246 = kernelContext_40->cyFrameView_0->frame_0->sunCascades_0[candidate_0].w;
        if(_S245 < _S246)
        {
            float _S247 = max(_S246 * kernelContext_40->cyFrameView_0->frame_0->sunCascadeBlend_0.x, 0.00100000004749745);
            (&maps_0)->next_0 = saturate((_S245 - (_S246 - _S247)) / _S247);
            if((candidate_0 + 1U) == ((&maps_0)->count_3))
            {
                (&maps_0)->next_0 = 1.0 - (1.0 - (&maps_0)->next_0) * kernelContext_40->cyFrameView_0->frame_0->sunCascadeBlend_0.y;

#line 858
            }



            (&maps_0)->index_11 = candidate_0;
            break;
        }

#line 851
        candidate_0 = candidate_0 + 1U;

#line 851
    }

#line 866
    return maps_0;
}


struct CySunPlace_0
{
    float2 texel_3;
    float reference_0;
    float texelDepth_0;
    int2 corner_1;
    int side_0;
    bool inside_0;
};




CySunPlace_0 cySunPlace_0(uint map_0, float3 relativePosition_12, KernelContext_0 thread* kernelContext_41)
{
    float4 _S248 = float4(relativePosition_12, 1.0);
    float2 at_0 = float2(dot(kernelContext_41->cyFrameView_0->frame_0->shadowToClipRow0_0, _S248), dot(kernelContext_41->cyFrameView_0->frame_0->shadowToClipRow1_0, _S248));
    thread CySunPlace_0 place_0;
    uint _S249 = kernelContext_41->cyFrameView_0->frame_0->sunCascadeControl_0.y;
    uint side_1 = kernelContext_41->cyFrameView_0->frame_0->shadowControl_0.z;

    float _S250 = 0.5 / float(max(side_1, 1U));

#line 891
    uint corner_2;

#line 891
    uint side_2;

#line 891
    float texelDepth_1;

#line 891
    float2 at_1;
    if(map_0 < (min((kernelContext_41->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U)))
    {

        float _S251 = kernelContext_41->cyFrameView_0->frame_0->sunCascades_0[map_0].x;

#line 895
        float2 _S252 = at_0 * float2(_S251)  + kernelContext_41->cyFrameView_0->frame_0->sunCascades_0[map_0].yz;

        uint side_3 = kernelContext_41->cyFrameView_0->frame_0->sunCascadeControl_0.z;
        float _S253 = 0.5 / (_S251 * float(max(side_3, 1U)));

#line 898
        corner_2 = kernelContext_41->cyFrameView_0->frame_0->sunCascadeCorners_0[map_0];

#line 898
        side_2 = side_3;

#line 898
        texelDepth_1 = _S253;

#line 898
        at_1 = _S252;

#line 892
    }
    else
    {

#line 892
        corner_2 = _S249;

#line 892
        side_2 = side_1;

#line 892
        texelDepth_1 = _S250;

#line 892
        at_1 = at_0;

#line 892
    }

#line 900
    (&place_0)->corner_1 = int2(int(corner_2 & 65535U), int(corner_2 >> 16U));
    (&place_0)->side_0 = int(side_2);
    (&place_0)->texelDepth_0 = texelDepth_1;
    (&place_0)->inside_0 = all((abs(at_1)) <= (float2(1.0) ));

#line 903
    float2 _S254 = float2(0.5) ;
    (&place_0)->texel_3 = (float2(at_1.x, - at_1.y) * _S254 + _S254) * float2(float(side_2))  - _S254;
    (&place_0)->reference_0 = dot(kernelContext_41->cyFrameView_0->frame_0->shadowToClipRow2_0, _S248) + 2.0 * texelDepth_1;
    return place_0;
}


#line 469
float4 cyMaterialLoadTexture_0(uint bindlessIndex_3, uint2 texel_4, KernelContext_0 thread* kernelContext_42)
{
    int3 _S255 = int3(int2(texel_4), int(0));

#line 471
    return ((kernelContext_42->cyFrameGlobals_0->textures_0[bindlessIndex_3]).read(vec<uint,2>(((_S255)).xy), uint(((_S255)).z)));
}


#line 910
float cySunDepth_0(const CySunPlace_0 thread* place_1, int2 texel_5, KernelContext_0 thread* kernelContext_43)
{
    int _S256 = place_1->side_0 - int(1);

#line 912
    float4 _S257 = cyMaterialLoadTexture_0(kernelContext_43->cyFrameView_0->frame_0->shadowControl_0.x, uint2(place_1->corner_1 + clamp(texel_5, int2(int(0), int(0)), int2(_S256, _S256))), kernelContext_43);
    return _S257.x;
}


float sunMapVisibility_0(uint map_1, float3 relativePosition_13, KernelContext_0 thread* kernelContext_44)
{

#line 917
    CySunPlace_0 _S258 = cySunPlace_0(map_1, relativePosition_13, kernelContext_44);


    if(!_S258.inside_0)
    {
        return 1.0;
    }
    float2 _S259 = floor(_S258.texel_3);
    float2 _S260 = _S258.texel_3 - _S259;
    float _S261 = _S260.x;

#line 926
    float4 _S262 = float4(3.0) ;

#line 926
    float4 _S263 = float4(1.0 - _S261, 1.0, 1.0, _S261) / _S262;
    float _S264 = _S260.y;

#line 927
    float4 _S265 = float4(1.0 - _S264, 1.0, 1.0, _S264) / _S262;

#line 927
    int y_0 = int(0);

#line 927
    float visible_0 = 0.0;

    for(;;)
    {

#line 929
        if(y_0 < int(4))
        {
        }
        else
        {

#line 929
            break;
        }

#line 929
        int x_0 = int(0);

        for(;;)
        {

#line 931
            if(x_0 < int(4))
            {
            }
            else
            {

#line 931
                break;
            }
            int2 _S266 = int2(_S259) + int2(x_0 - int(1), y_0 - int(1));

#line 933
            thread CySunPlace_0 _S267 = _S258;

#line 933
            float _S268 = cySunDepth_0(&_S267, _S266, kernelContext_44);

#line 933
            float _S269;
            if((_S258.reference_0) >= _S268)
            {

#line 934
                _S269 = _S263[x_0] * _S265[y_0];

#line 934
            }
            else
            {

#line 934
                _S269 = 0.0;

#line 934
            }

#line 934
            float visible_1 = visible_0 + _S269;

#line 931
            x_0 = x_0 + int(1);

#line 931
            visible_0 = visible_1;

#line 931
        }

#line 929
        y_0 = y_0 + int(1);

#line 929
    }

#line 937
    return visible_0;
}

float sunCascadeVisibility_0(float3 relativePosition_14, float3 normal_6, KernelContext_0 thread* kernelContext_45)
{

#line 940
    CySunMaps_0 _S270 = cySunShadowMaps_0(relativePosition_14, kernelContext_45);


    float3 _S271 = relativePosition_14 + normal_6 * float3(0.00499999988824129) ;

#line 943
    uint step_0 = 0U;

#line 943
    float visible_2 = 0.0;



    for(;;)
    {

#line 947
        if(step_0 < 2U)
        {
        }
        else
        {

#line 947
            break;
        }

#line 947
        float _S272;

        if(step_0 == 0U)
        {

#line 949
            _S272 = 1.0 - _S270.next_0;

#line 949
        }
        else
        {

#line 949
            _S272 = _S270.next_0;

#line 949
        }
        if(_S272 > 0.0)
        {

#line 950
            float _S273 = sunMapVisibility_0(_S270.index_11 + step_0, _S271, kernelContext_45);

#line 950
            visible_2 = visible_2 + _S272 * _S273;

#line 950
        }

#line 947
        step_0 = step_0 + 1U;

#line 947
    }

#line 955
    return visible_2;
}


#line 493
float4 transformToShadowClip_0(float3 relative_2, KernelContext_0 thread* kernelContext_46)
{
    float4 _S274 = float4(relative_2, 1.0);
    return float4(dot(kernelContext_46->cyFrameView_0->frame_0->shadowToClipRow0_0, _S274), dot(kernelContext_46->cyFrameView_0->frame_0->shadowToClipRow1_0, _S274), dot(kernelContext_46->cyFrameView_0->frame_0->shadowToClipRow2_0, _S274), dot(kernelContext_46->cyFrameView_0->frame_0->shadowToClipRow3_0, _S274));
}


#line 98 "src/rendering/shaders/cy/shadow.slang"
float shadowDiscRotation_0(float2 pixel_3)
{

    return fract(52.98291778564453125 * fract(dot(pixel_3, float2(0.06711056083440781, 0.00583714991807938)))) * 6.28318548202514648;
}


#line 799 "src/rendering/shaders/cy/frame.slang"
float softShadowVisibility_0(float2 uv_17, float reference_1, float2 pixel_4, KernelContext_0 thread* kernelContext_47)
{
    thread CyFrameShadowMap_0 map_2;
    (&map_2)->slot_1 = kernelContext_47->cyFrameView_0->frame_0->shadowControl_0.x;
    thread PcssShape_0 shape_4;
    (&shape_4)->penumbraPerDepth_0 = kernelContext_47->cyFrameView_0->frame_0->softShadowShape_0.x;
    (&shape_4)->minRadius_0 = kernelContext_47->cyFrameView_0->frame_0->softShadowShape_0.y;
    (&shape_4)->maxRadius_0 = kernelContext_47->cyFrameView_0->frame_0->softShadowShape_0.z;
    (&shape_4)->blockerTaps_0 = int(max(kernelContext_47->cyFrameView_0->frame_0->softShadowControl_0.z, 1U));
    (&shape_4)->filterTaps_0 = int(max(kernelContext_47->cyFrameView_0->frame_0->softShadowControl_0.w, 1U));
    float _S275 = shadowDiscRotation_0(pixel_4);

#line 809
    thread CyFrameShadowMap_0 _S276 = map_2;

#line 809
    thread PcssShape_0 _S277 = shape_4;

#line 809
    float _S278 = pcssVisibility_0(&_S276, uv_17, reference_1, &_S277, _S275, kernelContext_47);

#line 809
    return _S278;
}


#line 986
)cy_msl",
    R"cy_msl(float directionalShadowVisibility_0(float3 relativePosition_15, float3 normal_7, float2 fragmentCentre_2, KernelContext_0 thread* kernelContext_48)
{

#line 986
    bool _S279;

    if((kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.w) == 0U)
    {

#line 988
        _S279 = true;

#line 988
    }
    else
    {

#line 988
        _S279 = (kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.x) == 4294967295U;

#line 988
    }

#line 988
    if(_S279)
    {
        return 1.0;
    }
    if(((kernelContext_48->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 2147483648U) != 0U)
    {

#line 992
        float _S280 = sunCascadeVisibility_0(relativePosition_15, normal_7, kernelContext_48);

        return _S280;
    }

#line 994
    float4 _S281 = transformToShadowClip_0(relativePosition_15 + normal_7 * float3(0.00499999988824129) , kernelContext_48);


    float _S282 = _S281.w;

#line 997
    if(_S282 <= 0.0)
    {
        return 1.0;
    }
    float3 _S283 = _S281.xyz / float3(_S282) ;
    float _S284 = _S283.x * 0.5 + 0.5;

#line 1002
    float _S285 = 0.5 - _S283.y * 0.5;

#line 1002
    float2 _S286 = float2(_S284, _S285);
    if(_S284 < 0.0)
    {

#line 1003
        _S279 = true;

#line 1003
    }
    else
    {

#line 1003
        _S279 = _S284 > 1.0;

#line 1003
    }

#line 1003
    if(_S279)
    {

#line 1003
        _S279 = true;

#line 1003
    }
    else
    {

#line 1003
        _S279 = _S285 < 0.0;

#line 1003
    }

#line 1003
    if(_S279)
    {

#line 1003
        _S279 = true;

#line 1003
    }
    else
    {

#line 1003
        _S279 = _S285 > 1.0;

#line 1003
    }

#line 1003
    if(_S279)
    {
        return 1.0;
    }
    float _S287 = 1.0 / float(max(kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.z, 1U));
    float _S288 = _S283.z + 0.00050000002374873;
    if(((kernelContext_48->cyFrameView_0->frame_0->softShadowControl_0.x) & 1U) != 0U)
    {

#line 1009
        float _S289 = softShadowVisibility_0(_S286, _S288, fragmentCentre_2, kernelContext_48);

        return _S289;
    }

#line 1011
    int y_1 = int(-1);

#line 1011
    float visible_3 = 0.0;


    for(;;)
    {

#line 1014
        if(y_1 <= int(1))
        {
        }
        else
        {

#line 1014
            break;
        }

#line 1014
        int x_1 = int(-1);

        for(;;)
        {

#line 1016
            if(x_1 <= int(1))
            {
            }
            else
            {

#line 1016
                break;
            }

#line 1016
            float4 _S290 = cyMaterialSampleTextureLevel_0(kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.x, _S286 + float2(float(x_1), float(y_1)) * float2(_S287) , 0.0, kernelContext_48);

#line 1016
            float _S291;



            if(_S288 >= (_S290.x))
            {

#line 1020
                _S291 = 1.0;

#line 1020
            }
            else
            {

#line 1020
                _S291 = 0.0;

#line 1020
            }

#line 1020
            float visible_4 = visible_3 + _S291;

#line 1016
            x_1 = x_1 + int(1);

#line 1016
            visible_3 = visible_4;

#line 1016
        }

#line 1014
        y_1 = y_1 + int(1);

#line 1014
    }

#line 1023
    return visible_3 / 9.0;
}


#line 815
float contactShadowVisibility_0(float2 fragmentCentre_3, KernelContext_0 thread* kernelContext_49)
{

#line 815
    bool _S292;

    if(((kernelContext_49->cyFrameView_0->frame_0->softShadowControl_0.x) & 2U) == 0U)
    {

#line 817
        _S292 = true;

#line 817
    }
    else
    {

#line 817
        _S292 = (kernelContext_49->cyFrameView_0->frame_0->softShadowControl_0.y) == 4294967295U;

#line 817
    }

#line 817
    if(_S292)
    {

        return 1.0;
    }

#line 820
    float4 _S293 = cyMaterialSampleTextureLevel_0(kernelContext_49->cyFrameView_0->frame_0->softShadowControl_0.y, fragmentCentre_3 * kernelContext_49->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_49);


    return _S293.x;
}


#line 1351
float frameContactVisibility_0(uint instanceFlags_2, float2 fragmentCentre_4, KernelContext_0 thread* kernelContext_50)
{

#line 1351
    bool _S294;

    if((instanceFlags_2 & 256U) != 0U)
    {

#line 1353
        _S294 = ((kernelContext_50->cyFrameView_0->frame_0->viewmodelControl_0.x) & 1U) == 0U;

#line 1353
    }
    else
    {

#line 1353
        _S294 = false;

#line 1353
    }

#line 1353
    if(_S294)
    {

        return 1.0;
    }

#line 1356
    float _S295 = contactShadowVisibility_0(fragmentCentre_4, kernelContext_50);

    return _S295;
}


#line 1219
float bakedLightFactor_0(uint index_12, float4 mask_1, KernelContext_0 thread* kernelContext_51)
{

#line 1219
    bool _S296;

    if(index_12 < 128U)
    {

#line 1221
        _S296 = (((kernelContext_51->cyFrameView_0->frame_0->lightmapDirectLights_0[index_12 >> 5U]) >> (index_12 & 31U)) & 1U) != 0U;

#line 1221
    }
    else
    {

#line 1221
        _S296 = false;

#line 1221
    }

#line 1221
    if(_S296)
    {
        return 0.0;
    }

#line 1223
    uint channel_0 = 0U;

    for(;;)
    {

#line 1225
        if(channel_0 < 4U)
        {
        }
        else
        {

#line 1225
            break;
        }
        if((kernelContext_51->cyFrameView_0->frame_0->lightmapShadowLights_0[channel_0]) == index_12)
        {
            return mask_1[channel_0];
        }

#line 1225
        channel_0 = channel_0 + 1U;

#line 1225
    }

#line 1232
    return 1.0;
}


#line 61 "src/rendering/shaders/cy/brdf.slang"
float3 computeF0_0(float3 albedo_2, float metallic_2)
{
    return mix(float3(0.03999999910593033) , albedo_2, float3(metallic_2) );
}


#line 39
float3 diffuseLambert_0(float3 albedo_3)
{
    return albedo_3 * float3(0.31830987334251404) ;
}


#line 11
float distributionGgx_0(float normalDotHalf_0, float roughness_2)
{
    float _S297 = roughness_2 * roughness_2;
    float _S298 = _S297 * _S297;
    float _S299 = normalDotHalf_0 * normalDotHalf_0 * (_S298 - 1.0) + 1.0;
    return _S298 / max(3.14159274101257324 * _S299 * _S299, 1.00000001168609742e-07);
}


float visibilitySmithGgxCorrelated_0(float normalDotView_0, float normalDotLight_0, float roughness_3)
{

    float _S300 = roughness_3 * roughness_3;
    float _S301 = _S300 * _S300;
    float _S302 = 1.0 - _S301;



    return 0.5 / max(normalDotLight_0 * sqrt(normalDotView_0 * normalDotView_0 * _S302 + _S301) + normalDotView_0 * sqrt(normalDotLight_0 * normalDotLight_0 * _S302 + _S301), 1.00000001168609742e-07);
}

float3 fresnelSchlick_0(float3 f0_0, float viewDotHalf_0)
{

    return f0_0 + (float3(1.0)  - f0_0) * float3(pow(saturate(1.0 - viewDotHalf_0), 5.0)) ;
}


#line 45
float3 specularGgx_0(float3 normal_8, float3 view_0, float3 light_1, float roughness_4, float3 f0_1)
{
    float3 _S303 = normalize(view_0 + light_1);

#line 56
    return float3((distributionGgx_0(saturate(dot(normal_8, _S303)), roughness_4) * visibilitySmithGgxCorrelated_0(saturate(dot(normal_8, view_0)) + 0.00000999999974738, saturate(dot(normal_8, light_1)), roughness_4)))  * fresnelSchlick_0(f0_1, saturate(dot(view_0, _S303)));
}


#line 108 "src/rendering/shaders/cy/material.slang"
float3 shadeSurfaceWithLight_0(const Surface_0 thread* surface_5, float3 worldNormal_0, float3 viewDirection_0, const LightSample_0 thread* sample_0)
{

#line 109
    float3 _S304 = sample_0->direction_1;

    float _S305 = saturate(dot(worldNormal_0, sample_0->direction_1));
    if(_S305 <= 0.0)
    {
        return float3(0.0) ;
    }

#line 120
    return (diffuseLambert_0(surface_5->albedo_1 * float3((1.0 - surface_5->metallic_1)) ) + specularGgx_0(worldNormal_0, viewDirection_0, _S304, surface_5->roughness_1, computeF0_0(surface_5->albedo_1, surface_5->metallic_1))) * sample_0->illuminance_0 * float3(_S305) ;
}


#line 1362 "src/rendering/shaders/cy/frame.slang"
float3 directionalContribution_0(uint global_0, const Surface_0 thread* surface_6, float3 relativePosition_16, float3 normal_9, float3 viewDir_0, float2 fragmentCentre_5, uint instanceFlags_3, const CyBakedLights_0 thread* baked_1, KernelContext_0 thread* kernelContext_52)
{
    thread Light_0 _S306 = kernelContext_52->cyFrameView_0->lights_0[global_0];

#line 1364
    LightSample_0 _S307 = evaluateLight_0(&_S306, relativePosition_16);

#line 1364
    bool _S308;

#line 1370
    if(global_0 == (kernelContext_52->cyFrameView_0->frame_0->shadowControl_0.y))
    {

#line 1370
        _S308 = (instanceFlags_3 & 8U) != 0U;

#line 1370
    }
    else
    {

#line 1370
        _S308 = false;

#line 1370
    }

#line 1370
    float visibility_0;
    if(_S308)
    {

#line 1371
        float _S309 = directionalShadowVisibility_0(relativePosition_16, normal_9, fragmentCentre_5, kernelContext_52);

#line 1371
        float _S310 = frameContactVisibility_0(instanceFlags_3, fragmentCentre_5, kernelContext_52);

#line 1371
        visibility_0 = min(_S309, _S310);

#line 1371
    }
    else
    {

#line 1371
        visibility_0 = 1.0;

#line 1371
    }

#line 1378
    if(baked_1->active_0)
    {

#line 1378
        float _S311 = bakedLightFactor_0(global_0, baked_1->mask_0, kernelContext_52);

#line 1378
        visibility_0 = min(visibility_0, _S311);

#line 1378
    }

#line 1378
    thread LightSample_0 _S312 = _S307;

#line 1378
    float3 _S313 = shadeSurfaceWithLight_0(surface_6, normal_9, viewDir_0, &_S312);



    return _S313 * float3(visibility_0) ;
}


#line 1390
struct LocalLightWalk_0
{
    uint count_4;
    uint offset_1;
    bool clustered_0;
    bool stochastic_0;
    uint selected_0;
    float weight_3;
};


#line 1425
LocalLightWalk_0 localLightWalk_0(float3 relativePosition_17, float2 clusterPixel_0, float2 fragmentCentre_6, KernelContext_0 thread* kernelContext_53)
{
    thread LocalLightWalk_0 walk_0;
    (&walk_0)->count_4 = kernelContext_53->cyFrameView_0->frame_0->counts_0.x;
    (&walk_0)->offset_1 = 0U;
    (&walk_0)->clustered_0 = false;
    (&walk_0)->stochastic_0 = false;
    (&walk_0)->selected_0 = 0U;
    (&walk_0)->weight_3 = 0.0;

#line 1433
    bool _S314;


    if(((kernelContext_53->cyFrameView_0->frame_0->lightingControl_0.w) & 1U) != 0U)
    {

#line 1436
        float4 _S315 = cyMaterialSampleTextureLevel_0(kernelContext_53->cyFrameView_0->frame_0->lightingControl_0.z, fragmentCentre_6 * kernelContext_53->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_53);



        (&walk_0)->stochastic_0 = true;
        (&walk_0)->weight_3 = _S315.y;
        float _S316 = _S315.x;

#line 1442
        if(_S316 >= 0.0)
        {

#line 1442
            _S314 = ((&walk_0)->weight_3) > 0.0;

#line 1442
        }
        else
        {

#line 1442
            _S314 = false;

#line 1442
        }

#line 1442
        if(_S314)
        {

#line 1442
            _S314 = _S316 < float((&walk_0)->count_4);

#line 1442
        }
        else
        {

#line 1442
            _S314 = false;

#line 1442
        }

#line 1442
        uint _S317;
        if(_S314)
        {

#line 1443
            _S317 = uint(_S316);

#line 1443
        }
        else
        {

#line 1443
            _S317 = 0U;

#line 1443
        }

#line 1443
        (&walk_0)->selected_0 = _S317;
        if(_S314)
        {

#line 1444
            _S317 = 1U;

#line 1444
        }
        else
        {

#line 1444
            _S317 = 0U;

#line 1444
        }

#line 1444
        (&walk_0)->count_4 = _S317;
        return walk_0;
    }
    if((kernelContext_53->cyFrameView_0->frame_0->counts_0.w) == 0U)
    {

#line 1447
        _S314 = true;

#line 1447
    }
    else
    {

#line 1447
        _S314 = ((&kernelContext_53->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) == 0U;

#line 1447
    }

#line 1447
    if(_S314)
    {

#line 1447
        _S314 = true;

#line 1447
    }
    else
    {

#line 1447
        _S314 = (clusterPixel_0.x) < 0.0;

#line 1447
    }

#line 1447
    if(_S314)
    {
        return walk_0;
    }
    uint2 _S318 = uint2(kernelContext_53->cyFrameView_0->frame_0->extentAndInverse_0.xy);
    uint2 _S319 = uint2(clusterPixel_0);

#line 1452
    float _S320 = viewDepthOf_0(relativePosition_17, kernelContext_53);

#line 1452
    uint3 _S321 = clusterCoordOf_1(&kernelContext_53->cyFrameView_0->frame_0->clusterGrid_0, _S319, _S318, _S320);

#line 1452
    uint _S322 = clusterIndexOf_1(&kernelContext_53->cyFrameView_0->frame_0->clusterGrid_0, _S321);

#line 1457
    uint2 _S323 = kernelContext_53->cyFrameView_0->clusterHeaders_0[_S322 * kernelContext_53->cyFrameView_0->frame_0->counts_0.z];
    (&walk_0)->clustered_0 = true;
    (&walk_0)->offset_1 = _S323.x;
    (&walk_0)->count_4 = _S323.y;
    return walk_0;
}

uint localLightIndex_0(const LocalLightWalk_0 thread* walk_1, uint slot_4, KernelContext_0 thread* kernelContext_54)
{
    if(walk_1->stochastic_0)
    {
        return walk_1->selected_0;
    }

#line 1468
    uint _S324;

    if(walk_1->clustered_0)
    {

#line 1470
        _S324 = kernelContext_54->cyFrameView_0->clusterIndices_0[walk_1->offset_1 + slot_4];

#line 1470
    }
    else
    {

#line 1470
        _S324 = slot_4;

#line 1470
    }

#line 1470
    return _S324;
}


#line 114 "src/rendering/shaders/cy/light.slang"
bool isAreaLight_0(uint kind_1)
{
    uint _S325 = kind_1 & 255U;

#line 116
    bool _S326;
    if(_S325 >= 4U)
    {

#line 117
        _S326 = _S325 <= 7U;

#line 117
    }
    else
    {

#line 117
        _S326 = false;

#line 117
    }

#line 117
    return _S326;
}


#line 1260 "src/rendering/shaders/cy/frame.slang"
float4 frameLtcTexel_0(uint x_2, uint y_2, KernelContext_0 thread* kernelContext_55)
{

#line 1260
    float4 _S327 = cyMaterialSampleTextureLevel_0(kernelContext_55->cyFrameView_0->frame_0->lightingControl_0.x, float2((float(x_2) + 0.5) / 24.0, (float(y_2) + 0.5) / 48.0), 0.0, kernelContext_55);



    return _S327;
}


#line 144 "src/rendering/shaders/cy/light.slang"
struct AreaLtc_0
{
    float4 transform_0;
    float magnitude_0;
};


#line 1268 "src/rendering/shaders/cy/frame.slang"
AreaLtc_0 frameAreaLtc_0(float roughness_5, float cosTheta_0, KernelContext_0 thread* kernelContext_56)
{



    float _S328 = clamp(sqrt(saturate(roughness_5)) * 24.0 - 0.5, 0.0, 23.0);
    float _S329 = clamp(sqrt(saturate(1.0 - cosTheta_0)) * 24.0 - 0.5, 0.0, 23.0);
    uint _S330 = uint(_S328);
    uint _S331 = uint(_S329);
    uint _S332 = min(_S330 + 1U, 23U);
    uint _S333 = min(_S331 + 1U, 23U);
    float _S334 = _S328 - float(_S330);
    float _S335 = _S329 - float(_S331);

#line 1280
    float4 _S336 = frameLtcTexel_0(_S330, _S331, kernelContext_56);

#line 1280
    float4 _S337 = frameLtcTexel_0(_S332, _S331, kernelContext_56);
    float4 _S338 = float4(_S334) ;

#line 1281
    float4 _S339 = mix(_S336, _S337, _S338);

#line 1281
    float4 _S340 = frameLtcTexel_0(_S330, _S333, kernelContext_56);

#line 1281
    float4 _S341 = frameLtcTexel_0(_S332, _S333, kernelContext_56);
    float4 _S342 = mix(_S340, _S341, _S338);
    uint _S343 = _S331 + 24U;

#line 1283
    float4 _S344 = frameLtcTexel_0(_S330, _S343, kernelContext_56);

#line 1283
    float4 _S345 = frameLtcTexel_0(_S332, _S343, kernelContext_56);

#line 1283
    float4 _S346 = mix(_S344, _S345, _S338);

    uint _S347 = _S333 + 24U;

#line 1285
    float4 _S348 = frameLtcTexel_0(_S330, _S347, kernelContext_56);

#line 1285
    float4 _S349 = frameLtcTexel_0(_S332, _S347, kernelContext_56);
    float4 _S350 = float4(_S335) ;

#line 1286
    float4 _S351 = mix(_S346, mix(_S348, _S349, _S338), _S350);
    thread AreaLtc_0 entry_0;
    (&entry_0)->transform_0 = mix(_S339, _S342, _S350);
    (&entry_0)->magnitude_0 = _S351.x;
    return entry_0;
}


#line 362 "src/rendering/shaders/cy/light.slang"
float areaLightWindow_0(const Light_0 thread* light_2, float3 surfaceRelativeToCamera_1)
{
    float3 _S352 = light_2->positionRelativeToCamera_0 - surfaceRelativeToCamera_1;
    float _S353 = dot(_S352, _S352) / max(light_2->range_0 * light_2->range_0, 9.99999997475242708e-07);
)cy_msl",
    R"cy_msl(    float _S354 = saturate(1.0 - _S353 * _S353);
    return _S354 * _S354;
}


#line 161
float3 unitOr_0(float3 value_1, float3 fallback_1)
{
    float _S355 = dot(value_1, value_1);

#line 163
    float3 _S356;
    if(_S355 > 9.99999968265522539e-21)
    {

#line 164
        _S356 = value_1 * float3(rsqrt(_S355)) ;

#line 164
    }
    else
    {

#line 164
        _S356 = fallback_1;

#line 164
    }

#line 164
    return _S356;
}


#line 120
float signNotZero_0(float value_2)
{

#line 120
    float _S357;

    if(value_2 >= 0.0)
    {

#line 122
        _S357 = 1.0;

#line 122
    }
    else
    {

#line 122
        _S357 = -1.0;

#line 122
    }

#line 122
    return _S357;
}


float3 decodeAreaTangent_0(uint word_0)
{
    float _S358 = max(float(int(word_0 << 16U) >> 16U) / 32767.0, -1.0);
    float _S359 = max(float(int(word_0) >> 16U) / 32767.0, -1.0);
    float _S360 = 1.0 - abs(_S358) - abs(_S359);

#line 130
    thread float3 unit_0 = float3(_S358, _S359, _S360);
    if(_S360 < 0.0)
    {

        float _S361 = (1.0 - abs(unit_0.x)) * signNotZero_0(unit_0.y);
        unit_0.x = (1.0 - abs(unit_0.y)) * signNotZero_0(unit_0.x);
        unit_0.y = _S361;

#line 131
    }

#line 138
    float _S362 = dot(unit_0, unit_0);

#line 138
    float3 _S363;
    if(_S362 > 0.0)
    {

#line 139
        _S363 = unit_0 * float3(rsqrt(_S362)) ;

#line 139
    }
    else
    {

#line 139
        _S363 = float3(1.0, 0.0, 0.0);

#line 139
    }

#line 139
    return _S363;
}


#line 168
float3 facingPerpendicular_0(float3 axis_0, float3 towards_0)
{

#line 168
    float3 _S364;

    if((abs(axis_0.y)) < 0.99000000953674316)
    {

#line 170
        _S364 = float3(0.0, 1.0, 0.0);

#line 170
    }
    else
    {

#line 170
        _S364 = float3(1.0, 0.0, 0.0);

#line 170
    }
    return unitOr_0(cross(axis_0, towards_0), normalize(cross(axis_0, _S364)));
}


#line 152
struct AreaQuad_0
{
    float3 corner0_0;
    float3 corner1_0;
    float3 corner2_0;
    float3 corner3_0;
    bool lit_2;
};


#line 175
AreaQuad_0 areaLightQuad_0(const Light_0 thread* light_3, float3 surfaceRelativeToCamera_2)
{

    uint _S365 = (light_3->kind_0) & 255U;
    float3 _S366 = light_3->positionRelativeToCamera_0 - surfaceRelativeToCamera_2;
    float3 _S367 = unitOr_0(light_3->direction_0, float3(0.0, -1.0, 0.0));


    float extentX_0 = light_3->spotScaleBias_0.x;
    float extentY_0 = light_3->spotScaleBias_0.y;
    bool _S368 = ((light_3->kind_0) & 256U) == 0U;

#line 185
    bool singleSided_0;
    if(_S365 == 4U)
    {

#line 186
        singleSided_0 = true;

#line 186
    }
    else
    {

#line 186
        singleSided_0 = _S365 == 5U;

#line 186
    }

#line 186
    float3 axisX_0;

#line 186
    float3 axisY_0;

#line 186
    float extentX_1;

#line 186
    float extentY_1;

#line 186
    if(singleSided_0)
    {
        float3 _S369 = decodeAreaTangent_0(light_3->shapeWord_0);
        float3 axisX_1 = unitOr_0(_S369 - _S367 * float3(dot(_S369, _S367)) , facingPerpendicular_0(_S367, _S366));
        float3 _S370 = cross(_S367, axisX_1);
        if(_S365 == 5U)
        {

            float extentY_2 = extentY_0 * 0.88622695207595825;

#line 194
            extentX_1 = extentX_0 * 0.88622695207595825;

#line 194
            extentY_1 = extentY_2;

#line 191
        }
        else
        {

#line 191
            extentX_1 = extentX_0;

#line 191
            extentY_1 = extentY_0;

#line 191
        }

#line 191
        axisX_0 = axisX_1;

#line 191
        axisY_0 = _S370;

#line 191
        singleSided_0 = _S368;

#line 186
    }
    else
    {

#line 197
        if(_S365 == 7U)
        {

#line 197
            axisX_0 = facingPerpendicular_0(_S367, _S366);

#line 197
            axisY_0 = _S367;

#line 197
            extentX_1 = extentY_0;

#line 197
            extentY_1 = extentX_0;

#line 197
        }
        else
        {

#line 210
            float extentX_2 = extentX_0 * 0.88622695207595825;

            float3 _S371 = float3(0.0, 0.0, 1.0);

#line 212
            float3 _S372 = unitOr_0(_S366, _S371);
            float3 axisX_2 = unitOr_0(cross(_S371, _S372), float3(1.0, 0.0, 0.0));
            float3 _S373 = cross(_S372, axisX_2);

#line 214
            axisX_0 = axisX_2;

#line 214
            axisY_0 = _S373;

#line 214
            extentX_1 = extentX_2;

#line 214
            extentY_1 = extentX_2;

#line 197
        }

#line 197
        singleSided_0 = false;

#line 186
    }

#line 217
    thread AreaQuad_0 quad_0;
    float3 _S374 = axisX_0 * float3(extentX_1) ;

#line 218
    float3 _S375 = _S366 - _S374;

#line 218
    float3 _S376 = axisY_0 * float3(extentY_1) ;

#line 218
    (&quad_0)->corner0_0 = _S375 - _S376;
    float3 _S377 = _S366 + _S374;

#line 219
    (&quad_0)->corner1_0 = _S377 - _S376;
    (&quad_0)->corner2_0 = _S377 + _S376;
    (&quad_0)->corner3_0 = _S375 + _S376;


    if(!singleSided_0)
    {

#line 224
        singleSided_0 = true;

#line 224
    }
    else
    {

#line 224
        singleSided_0 = (dot(cross(axisX_0, axisY_0), _S366)) <= 0.0;

#line 224
    }

#line 224
    (&quad_0)->lit_2 = singleSided_0;
    return quad_0;
}


float3 edgeVector_0(float3 a_2, float3 b_2)
{

    float _S378 = acos(clamp(dot(a_2, b_2), -1.0, 1.0));
    float3 _S379 = cross(a_2, b_2);
    float _S380 = length(_S379);

#line 234
    float _S381;
    if(_S380 > 9.99999997475242708e-07)
    {

#line 235
        _S381 = _S378 / _S380;

#line 235
    }
    else
    {

#line 235
        _S381 = 1.0;

#line 235
    }
    return _S379 * float3(_S381) ;
}


#line 243
struct PolygonIntegral_0
{
    float integral_0;
    float3 direction_2;
};

PolygonIntegral_0 cosinePolygonVector_0(float3 c0_0, float3 c1_0, float3 c2_0, float3 c3_0)
{
    thread PolygonIntegral_0 result_5;
    (&result_5)->integral_0 = 0.0;
    float3 _S382 = float3(0.0, 0.0, 1.0);

#line 253
    (&result_5)->direction_2 = _S382;
    array<float3, int(4)> _S383 = { unitOr_0(c0_0, _S382), unitOr_0(c1_0, _S382), unitOr_0(c2_0, _S382), unitOr_0(c3_0, _S382) };

    thread array<float3, int(5)> clipped_0;

#line 256
    uint index_13 = 0U;

#line 256
    uint written_0 = 0U;

    for(;;)
    {

#line 258
        if(index_13 < 4U)
        {
        }
        else
        {

#line 258
            break;
        }

#line 258
        uint _S384 = index_13;


        uint _S385 = index_13 + 1U;

#line 261
        uint _S386 = _S385 % 4U;
        float _S387 = _S383[index_13].z;

#line 262
        bool _S388 = _S387 > 0.0;
        float _S389 = _S383[_S386].z;

#line 263
        bool _S390 = _S389 > 0.0;

#line 263
        uint written_1;
        if(_S388)
        {
            clipped_0[written_0] = _S383[_S384];

#line 266
            written_1 = written_0 + 1U;

#line 264
        }
        else
        {

#line 264
            written_1 = written_0;

#line 264
        }

#line 269
        if(_S388 != _S390)
        {

            clipped_0[written_1] = _S383[_S384] + (_S383[_S386] - _S383[_S384]) * float3((_S387 / (_S387 - _S389))) ;

#line 272
            written_0 = written_1 + 1U;

#line 269
        }
        else
        {

#line 269
            written_0 = written_1;

#line 269
        }

#line 258
        index_13 = _S385;

#line 258
    }

#line 276
    if(written_0 < 3U)
    {
        return result_5;
    }
    float3 _S391 = float3(0.0) ;

#line 280
    index_13 = 0U;

#line 280
    float3 sum_2 = _S391;
    for(;;)
    {

#line 281
        if(index_13 < written_0)
        {
        }
        else
        {

#line 281
            break;
        }
        float3 _S392 = unitOr_0(clipped_0[index_13], _S382);
        uint _S393 = index_13 + 1U;

#line 284
        uint _S394 = _S393 % written_0;
        float3 sum_3 = sum_2 + edgeVector_0(_S392, unitOr_0(clipped_0[_S394], _S382));

#line 281
        index_13 = _S393;

#line 281
        sum_2 = sum_3;

#line 281
    }

#line 287
    if((sum_2.z) < 0.0)
    {

#line 287
        sum_2 = - sum_2;

#line 287
    }



    (&result_5)->integral_0 = sum_2.z / 6.28318548202514648;
    (&result_5)->direction_2 = unitOr_0(sum_2, _S382);
    return result_5;
}


float cosinePolygonIntegral_0(float3 c0_1, float3 c1_1, float3 c2_1, float3 c3_1)
{
    PolygonIntegral_0 _S395 = cosinePolygonVector_0(c0_1, c1_1, c2_1, c3_1);

#line 299
    return _S395.integral_0;
}


float areaFormFactor_0(const AreaQuad_0 thread* quad_1, float3 normal_10)
{
    if(!quad_1->lit_2)
    {
        return 0.0;
    }

#line 307
    float3 _S396;

    if((abs(normal_10.z)) < 0.99900001287460327)
    {

#line 309
        _S396 = float3(0.0, 0.0, 1.0);

#line 309
    }
    else
    {

#line 309
        _S396 = float3(1.0, 0.0, 0.0);

#line 309
    }
    float3 _S397 = unitOr_0(cross(_S396, normal_10), float3(1.0, 0.0, 0.0));
    float3 _S398 = cross(normal_10, _S397);
    float _S399 = cosinePolygonIntegral_0(float3(dot(quad_1->corner0_0, _S397), dot(quad_1->corner0_0, _S398), dot(quad_1->corner0_0, normal_10)), float3(dot(quad_1->corner1_0, _S397), dot(quad_1->corner1_0, _S398), dot(quad_1->corner1_0, normal_10)), float3(dot(quad_1->corner2_0, _S397), dot(quad_1->corner2_0, _S398), dot(quad_1->corner2_0, normal_10)), float3(dot(quad_1->corner3_0, _S397), dot(quad_1->corner3_0, _S398), dot(quad_1->corner3_0, normal_10)));

#line 312
    return _S399;
}


#line 322
PolygonIntegral_0 areaSpecularIntegral_0(const AreaQuad_0 thread* quad_2, float3 normal_11, float3 view_1, const AreaLtc_0 thread* ltc_0)
{
    thread PolygonIntegral_0 result_6;
    (&result_6)->integral_0 = 0.0;
    (&result_6)->direction_2 = normal_11;
    if(!quad_2->lit_2)
    {
        return result_6;
    }

    float3 _S400 = unitOr_0(view_1 - normal_11 * float3(clamp(dot(normal_11, view_1), 0.00100000004749745, 1.0)) , float3(1.0, 0.0, 0.0));
    float3 _S401 = cross(normal_11, _S400);

#line 333
    float4 _S402 = ltc_0->transform_0;

    thread array<float3, int(4)> local_0;
    array<float3, int(4)> _S403 = { quad_2->corner0_0, quad_2->corner1_0, quad_2->corner2_0, quad_2->corner3_0 };

#line 336
    uint index_14 = 0U;
    for(;;)
    {

#line 337
        if(index_14 < 4U)
        {
        }
        else
        {

#line 337
            break;
        }

        float _S404 = dot(_S403[index_14], _S400);

#line 340
        float _S405 = dot(_S403[index_14], normal_11);

        local_0[index_14] = float3(_S402.x * _S404 + _S402.y * _S405, _S402.z * dot(_S403[index_14], _S401), _S402.w * _S404 + _S405);

#line 337
        index_14 = index_14 + 1U;

#line 337
    }

#line 345
    PolygonIntegral_0 _S406 = cosinePolygonVector_0(local_0[int(0)], local_0[int(1)], local_0[int(2)], local_0[int(3)]);


    float _S407 = _S402.x;

#line 348
    float _S408 = _S402.y;

#line 348
    float _S409 = _S402.w;

#line 348
    float _S410 = _S407 - _S408 * _S409;

#line 348
    bool _S411;
    if((abs(_S410)) >= 9.99999993922529029e-09)
    {

#line 349
        _S411 = (abs(_S402.z)) >= 9.99999993922529029e-09;

#line 349
    }
    else
    {

#line 349
        _S411 = false;

#line 349
    }

#line 349
    float3 gathered_0;

#line 349
    if(_S411)
    {
        float _S412 = _S406.direction_2.x;

#line 351
        float _S413 = _S406.direction_2.z;

#line 351
        gathered_0 = unitOr_0(float3((_S412 - _S408 * _S413) / _S410, _S406.direction_2.y / _S402.z, (_S407 * _S413 - _S409 * _S412) / _S410), _S406.direction_2);

#line 349
    }
    else
    {

#line 349
        gathered_0 = _S406.direction_2;

#line 349
    }

#line 355
    (&result_6)->integral_0 = _S406.integral_0;
    (&result_6)->direction_2 = unitOr_0(_S400 * float3(gathered_0.x)  + _S401 * float3(gathered_0.y)  + normal_11 * float3(gathered_0.z) , normal_11);

    return result_6;
}


#line 371
struct AreaShading_0
{
    float3 diffuse_0;
    float3 specular_0;
};


AreaShading_0 shadeAreaLight_0(const Light_0 thread* light_4, float3 surfaceRelativeToCamera_3, float3 normal_12, float3 view_2, float3 albedo_4, float roughness_6, float metallic_3, bool hasLtc_0, const AreaLtc_0 thread* ltc_1)
{


    thread AreaShading_0 result_7;
    float3 _S414 = float3(0.0) ;

#line 383
    (&result_7)->diffuse_0 = _S414;
    (&result_7)->specular_0 = _S414;

#line 384
    float _S415 = areaLightWindow_0(light_4, surfaceRelativeToCamera_3);

    if(_S415 <= 0.0)
    {
        return result_7;
    }

#line 388
    AreaQuad_0 _S416 = areaLightQuad_0(light_4, surfaceRelativeToCamera_3);


    float3 _S417 = light_4->color_0 * float3((light_4->intensity_0 * _S415)) ;
    float3 _S418 = albedo_4 * float3((1.0 - metallic_3))  * _S417;

#line 392
    thread AreaQuad_0 _S419 = _S416;

#line 392
    float _S420 = areaFormFactor_0(&_S419, normal_12);

#line 392
    (&result_7)->diffuse_0 = _S418 * float3(_S420) ;
    if(!hasLtc_0)
    {
        return result_7;
    }

#line 395
    thread AreaQuad_0 _S421 = _S416;

#line 395
    PolygonIntegral_0 _S422 = areaSpecularIntegral_0(&_S421, normal_12, view_2, ltc_1);

#line 402
    float3 _S423 = mix(float3(0.03999999910593033) , albedo_4, float3(metallic_3) );

    (&result_7)->specular_0 = (_S423 + (float3(1.0)  - _S423) * float3(pow(1.0 - saturate(dot(view_2, unitOr_0(view_2 + _S422.direction_2, normal_12))), 5.0)) ) * _S417 * float3((_S422.integral_0 * ltc_1->magnitude_0)) ;
    return result_7;
}


#line 1294 "src/rendering/shaders/cy/frame.slang"
AreaShading_0 frameAreaShading_0(uint index_15, const Surface_0 thread* surface_7, float3 relativePosition_18, float3 normal_13, float3 viewDir_1, KernelContext_0 thread* kernelContext_57)
{

    bool _S424 = (kernelContext_57->cyFrameView_0->frame_0->lightingControl_0.x) != 4294967295U;
    thread AreaLtc_0 ltc_2;
    (&ltc_2)->transform_0 = float4(1.0, 0.0, 1.0, 0.0);
    (&ltc_2)->magnitude_0 = 1.0;
    if(_S424)
    {

#line 1301
        AreaLtc_0 _S425 = frameAreaLtc_0(surface_7->roughness_1, clamp(dot(normal_13, viewDir_1), 0.00100000004749745, 1.0), kernelContext_57);

        ltc_2 = _S425;

#line 1301
    }

#line 1301
    thread Light_0 _S426 = kernelContext_57->cyFrameView_0->lights_0[index_15];

#line 1301
    thread AreaLtc_0 _S427 = ltc_2;

#line 1301
    AreaShading_0 _S428 = shadeAreaLight_0(&_S426, relativePosition_18, normal_13, viewDir_1, surface_7->albedo_1, surface_7->roughness_1, surface_7->metallic_1, _S424, &_S427);



    return _S428;
}


#line 21 "src/rendering/shaders/cy/spot_shadow_bias.slang"
float slopeSine_0(float3 plane_1, float3 towards_1)
{
    float _S429 = dot(plane_1, towards_1);
    return sqrt(saturate(1.0 - _S429 * _S429));
}



float3 cySpotShadowOffset_0(float3 plane_2, float3 normal_14, float3 towards_2, float reach_0)
{
    float _S430 = dot(plane_2, normal_14);

#line 31
    float _S431;
    if((abs(_S430)) > 0.5)
    {

#line 32
        _S431 = _S430;

#line 32
    }
    else
    {

#line 32
        _S431 = dot(plane_2, towards_2);

#line 32
    }
    bool _S432 = _S431 < 0.0;

#line 33
    float3 _S433;

#line 33
    if(_S432)
    {

#line 33
        _S433 = - plane_2;

#line 33
    }
    else
    {

#line 33
        _S433 = plane_2;

#line 33
    }
    if(_S432)
    {

#line 34
        _S431 = - _S430;

#line 34
    }
    else
    {

#line 34
        _S431 = _S430;

#line 34
    }
    float _S434 = reach_0 * slopeSine_0(plane_2, towards_2);
    float _S435 = reach_0 * slopeSine_0(normal_14, towards_2);
    float _S436 = 1.0 - _S431 * _S431;
    if(_S436 < 0.00100000004749745)
    {
        return _S433 * float3(max(_S434, _S435)) ;
    }

    float _S437 = _S434 - _S431 * _S435;
    float _S438 = _S435 - _S431 * _S434;
    if(_S438 <= 0.0)
    {
        return _S433 * float3(_S434) ;
    }
    if(_S437 <= 0.0)
    {
        return normal_14 * float3(_S435) ;
    }
    return (_S433 * float3(_S437)  + normal_14 * float3(_S438) ) / float3(_S436) ;
}


#line 1053 "src/rendering/shaders/cy/frame.slang"
float spotShadowDepth_0(uint map_3, int2 texel_6, KernelContext_0 thread* kernelContext_58)
{

#line 1053
)cy_msl",
    R"cy_msl(    float4 _S439 = cyMaterialLoadTexture_0(kernelContext_58->cyFrameView_0->frame_0->spotShadowControl_0.x, uint2(int2(int(map_3 % 4U), int(map_3 / 4U)) * int2(int(512))  + clamp(texel_6, int2(int(0), int(0)), int2(int(511), int(511)))), kernelContext_58);

#line 1059
    return _S439.x;
}


#line 1073
float spotShadowVisibility_0(uint map_4, float3 relativePosition_19, const CySpotReceiver_0 thread* receiver_7, float3 towards_3, KernelContext_0 thread* kernelContext_59)
{

#line 1074
    bool _S440;

    if(map_4 >= (min(kernelContext_59->cyFrameView_0->frame_0->spotShadowControl_0.y, 8U)))
    {

#line 1076
        _S440 = true;

#line 1076
    }
    else
    {

#line 1076
        _S440 = (kernelContext_59->cyFrameView_0->frame_0->spotShadowControl_0.x) == 4294967295U;

#line 1076
    }

#line 1076
    if(_S440)
    {

        return 1.0;
    }
    uint _S441 = map_4 * 4U;
    float4 _S442 = kernelContext_59->cyFrameView_0->frame_0->spotShadowToClip_0[_S441];
    float4 _S443 = kernelContext_59->cyFrameView_0->frame_0->spotShadowToClip_0[_S441 + 1U];
    float4 _S444 = kernelContext_59->cyFrameView_0->frame_0->spotShadowToClip_0[_S441 + 2U];
    float4 _S445 = kernelContext_59->cyFrameView_0->frame_0->spotShadowToClip_0[_S441 + 3U];
    float _S446 = dot(kernelContext_59->cyFrameView_0->frame_0->spotShadowToClip_0[_S441 + 3U], float4(relativePosition_19, 1.0));
    if(_S446 <= 0.0)
    {
        return 1.0;
    }


    float3 _S447 = _S442.xyz;

    float4 _S448 = float4(relativePosition_19 + (cySpotShadowOffset_0(receiver_7->plane_0, receiver_7->normal_4, towards_3, 2.0) + towards_3 * float3(0.5) ) * float3((2.0 * _S446 * rsqrt(max(dot(_S447, _S447), 9.999999960041972e-13)) / 512.0)) , 1.0);
    float _S449 = dot(_S442, _S448);

#line 1096
    float _S450 = dot(_S443, _S448);

#line 1096
    float _S451 = dot(_S444, _S448);

#line 1096
    float _S452 = dot(_S445, _S448);
    if(_S452 <= 0.0)
    {
        return 1.0;
    }
    float3 _S453 = float3(_S449, _S450, _S451) / float3(_S452) ;
    float _S454 = _S453.x;

#line 1102
    if((abs(_S454)) > 1.0)
    {

#line 1102
        _S440 = true;

#line 1102
    }
    else
    {

#line 1102
        _S440 = (abs(_S453.y)) > 1.0;

#line 1102
    }

#line 1102
    if(_S440)
    {
        return 1.0;
    }
    float2 _S455 = float2(_S454 * 0.5 + 0.5, 0.5 - _S453.y * 0.5) * float2(512.0)  - float2(0.5) ;
    float2 _S456 = floor(_S455);
    float2 _S457 = _S455 - _S456;

    float _S458 = _S457.x;

#line 1110
    float4 _S459 = float4(3.0) ;

#line 1110
    float4 _S460 = float4(1.0 - _S458, 1.0, 1.0, _S458) / _S459;
    float _S461 = _S457.y;

#line 1111
    float4 _S462 = float4(1.0 - _S461, 1.0, 1.0, _S461) / _S459;

#line 1111
    int y_3 = int(0);

#line 1111
    float visible_5 = 0.0;

    for(;;)
    {

#line 1113
        if(y_3 < int(4))
        {
        }
        else
        {

#line 1113
            break;
        }

#line 1113
        int x_3 = int(0);

        for(;;)
        {

#line 1115
            if(x_3 < int(4))
            {
            }
            else
            {

#line 1115
                break;
            }

#line 1115
            float _S463 = spotShadowDepth_0(map_4, int2(_S456) + int2(x_3 - int(1), y_3 - int(1)), kernelContext_59);

#line 1115
            float _S464;


            if((_S453.z) >= _S463)
            {

#line 1118
                _S464 = _S460[x_3] * _S462[y_3];

#line 1118
            }
            else
            {

#line 1118
                _S464 = 0.0;

#line 1118
            }

#line 1118
            float visible_6 = visible_5 + _S464;

#line 1115
            x_3 = x_3 + int(1);

#line 1115
            visible_5 = visible_6;

#line 1115
        }

#line 1113
        y_3 = y_3 + int(1);

#line 1113
    }

#line 1121
    return visible_5;
}


#line 1132
float4 cyLampFace_0(float3 from_0)
{
    float3 _S465 = abs(from_0);
    float _S466 = _S465.x;

#line 1135
    float _S467 = _S465.y;

#line 1135
    bool _S468;

#line 1135
    if(_S466 >= _S467)
    {

#line 1135
        _S468 = _S466 >= (_S465.z);

#line 1135
    }
    else
    {

#line 1135
        _S468 = false;

#line 1135
    }

#line 1135
    float4 _S469;

#line 1135
    if(_S468)
    {
        if((from_0.x) >= 0.0)
        {

#line 1137
            _S469 = float4(- from_0.z, from_0.y, _S466, 0.0);

#line 1137
        }
        else
        {

#line 1137
            _S469 = float4(from_0.z, from_0.y, _S466, 1.0);

#line 1137
        }

#line 1137
        return _S469;
    }

    float _S470 = _S465.z;

#line 1140
    if(_S467 >= _S470)
    {
        if((from_0.y) >= 0.0)
        {

#line 1142
            _S469 = float4(- from_0.x, from_0.z, _S467, 2.0);

#line 1142
        }
        else
        {

#line 1142
            _S469 = float4(from_0.x, from_0.z, _S467, 3.0);

#line 1142
        }

#line 1142
        return _S469;
    }

    if((from_0.z) >= 0.0)
    {

#line 1145
        _S469 = float4(from_0.x, from_0.y, _S470, 4.0);

#line 1145
    }
    else
    {

#line 1145
        _S469 = float4(- from_0.x, from_0.y, _S470, 5.0);

#line 1145
    }

#line 1145
    return _S469;
}


float lampShadowDepth_0(uint2 corner_3, int side_4, int2 texel_7, KernelContext_0 thread* kernelContext_60)
{
    int _S471 = side_4 - int(1);

#line 1151
    float4 _S472 = cyMaterialLoadTexture_0(kernelContext_60->cyFrameView_0->frame_0->lampShadowControl_0.x, corner_3 + uint2(clamp(texel_7, int2(int(0), int(0)), int2(_S471, _S471))), kernelContext_60);
    return _S472.x;
}


float lampShadowVisibility_0(const Light_0 thread* lamp_0, float3 relativePosition_20, const CySpotReceiver_0 thread* receiver_8, float3 towards_4, KernelContext_0 thread* kernelContext_61)
{

#line 1157
    uint _S473 = lamp_0->shapeWord_0;

#line 1157
    bool _S474;

    if((lamp_0->shapeWord_0) >= (min(kernelContext_61->cyFrameView_0->frame_0->lampShadowControl_0.y, 32U)))
    {

#line 1159
        _S474 = true;

#line 1159
    }
    else
    {

#line 1159
        _S474 = (kernelContext_61->cyFrameView_0->frame_0->lampShadowControl_0.x) == 4294967295U;

#line 1159
    }

#line 1159
    if(_S474)
    {

        return 1.0;
    }
    uint4 _S475 = kernelContext_61->cyFrameView_0->frame_0->lampShadows_0[_S473];
    uint _S476 = kernelContext_61->cyFrameView_0->frame_0->lampShadows_0[_S473].y;

#line 1165
    if(_S476 == 0U)
    {
        return 1.0;
    }
    float _S477 = float(_S476);
    float _S478 = 1.0 - 8.0 / _S477;
    float3 _S479 = relativePosition_20 - lamp_0->positionRelativeToCamera_0;

    float _S480 = 2.0 * max(max(abs(_S479.x), abs(_S479.y)), abs(_S479.z)) / (_S478 * _S477);

    float4 _S481 = cyLampFace_0(_S479 + (cySpotShadowOffset_0(receiver_8->plane_0, receiver_8->normal_4, towards_4, 2.0) + towards_4 * float3(0.5) ) * float3(_S480) );
    float _S482 = _S481.z;

#line 1176
    if(_S482 <= 0.10000000149011612)
    {
        return 1.0;
    }
    float2 _S483 = _S481.xy * float2((_S478 / _S482)) ;
    float _S484 = 0.10000000149011612 / (lamp_0->range_0 - 0.10000000149011612);
    float _S485 = _S484 * (lamp_0->range_0 / _S482 - 1.0);

    float _S486 = _S484 * lamp_0->range_0 * _S480 / (_S482 * _S482);
    uint _S487 = uint(_S481.w);
    uint _S488 = _S475.x;

#line 1186
    uint2 _S489 = uint2(_S488 & 65535U, _S488 >> 16U) + uint2(_S487 % 3U, _S487 / 3U) * uint2(_S476) ;

    float2 _S490 = float2(_S483.x * 0.5 + 0.5, 0.5 - _S483.y * 0.5) * float2(_S477)  - float2(0.5) ;
    float2 _S491 = floor(_S490);
    float2 _S492 = _S490 - _S491;
    float _S493 = _S492.x;

#line 1191
    float4 _S494 = float4(3.0) ;

#line 1191
    float4 _S495 = float4(1.0 - _S493, 1.0, 1.0, _S493) / _S494;
    float _S496 = _S492.y;

#line 1192
    float4 _S497 = float4(1.0 - _S496, 1.0, 1.0, _S496) / _S494;

#line 1192
    int y_4 = int(0);

#line 1192
    float visible_7 = 0.0;

    for(;;)
    {

#line 1194
        if(y_4 < int(4))
        {
        }
        else
        {

#line 1194
            break;
        }

#line 1194
        int x_4 = int(0);

        for(;;)
        {

#line 1196
            if(x_4 < int(4))
            {
            }
            else
            {

#line 1196
                break;
            }
            int _S498 = x_4 - int(1);

#line 1198
            int _S499 = y_4 - int(1);

#line 1198
            float _S500 = lampShadowDepth_0(_S489, int(_S476), int2(_S491) + int2(_S498, _S499), kernelContext_61);


            float2 _S501 = abs(float2(float(_S498), float(_S499)) - _S492);

#line 1201
            float _S502;

            if((_S485 + _S486 * max(_S501.x, _S501.y)) >= _S500)
            {

#line 1203
                _S502 = _S495[x_4] * _S497[y_4];

#line 1203
            }
            else
            {

#line 1203
                _S502 = 0.0;

#line 1203
            }

#line 1203
            float visible_8 = visible_7 + _S502;

#line 1196
            x_4 = x_4 + int(1);

#line 1196
            visible_7 = visible_8;

#line 1196
        }

#line 1194
        y_4 = y_4 + int(1);

#line 1194
    }

#line 1206
    return mix(1.0, visible_7, (as_type<float>((_S475.w))));
}


#line 1320
LightSample_0 shadowedLightSample_0(uint index_16, float3 relativePosition_21, const CySpotReceiver_0 thread* receiver_9, const CyBakedLights_0 thread* baked_2, KernelContext_0 thread* kernelContext_62)
{

#line 1321
    thread Light_0 _S503 = kernelContext_62->cyFrameView_0->lights_0[index_16];

#line 1321
    LightSample_0 _S504 = evaluateLight_0(&_S503, relativePosition_21);

    thread LightSample_0 sample_1 = _S504;

#line 1323
    float visibility_1;
    if(baked_2->active_0)
    {

#line 1324
        float _S505 = bakedLightFactor_0(index_16, baked_2->mask_0, kernelContext_62);

#line 1324
        visibility_1 = _S505;

#line 1324
    }
    else
    {

#line 1324
        visibility_1 = 1.0;

#line 1324
    }

#line 1324
    bool _S506;

    if(receiver_9->active_1)
    {

#line 1326
        _S506 = ((&sample_1)->attenuation_0) > 0.0;

#line 1326
    }
    else
    {

#line 1326
        _S506 = false;

#line 1326
    }

#line 1326
    if(_S506)
    {

#line 1326
        _S506 = (dot(receiver_9->normal_4, (&sample_1)->direction_1)) > 0.0;

#line 1326
    }
    else
    {

#line 1326
        _S506 = false;

#line 1326
    }

#line 1326
    if(_S506)
    {
        if((kernelContext_62->cyFrameView_0->lights_0[index_16].kind_0) == 2U)
        {

#line 1328
            float _S507 = spotShadowVisibility_0(kernelContext_62->cyFrameView_0->lights_0[index_16].shapeWord_0, relativePosition_21, receiver_9, (&sample_1)->direction_1, kernelContext_62);

#line 1328
            visibility_1 = min(visibility_1, _S507);

#line 1328
        }
        else
        {



            if((kernelContext_62->cyFrameView_0->lights_0[index_16].kind_0) == 1U)
            {

#line 1334
                thread Light_0 _S508 = kernelContext_62->cyFrameView_0->lights_0[index_16];

#line 1334
                float _S509 = lampShadowVisibility_0(&_S508, relativePosition_21, receiver_9, (&sample_1)->direction_1, kernelContext_62);

#line 1334
                visibility_1 = min(visibility_1, _S509);

#line 1334
            }

#line 1328
        }

#line 1326
    }

#line 1340
    if(visibility_1 != 1.0)
    {
        (&sample_1)->illuminance_0 = (&sample_1)->illuminance_0 * float3(visibility_1) ;

#line 1340
    }



    return sample_1;
}


#line 1473
float3 accumulateLights_0(const Surface_0 thread* surface_8, float3 relativePosition_22, float3 normal_15, float3 viewDir_2, float2 fragmentCentre_7, uint instanceFlags_4, const CyBakedLights_0 thread* baked_3, KernelContext_0 thread* kernelContext_63)
{

#line 1474
    bool _S510;

#line 1474
    float2 _S511 = frameClusterPixel_0(instanceFlags_4, relativePosition_22, fragmentCentre_7, kernelContext_63);

#line 1474
    CySpotReceiver_0 _S512 = spotReceiverOf_0(instanceFlags_4, relativePosition_22, normal_15, kernelContext_63);



    float3 _S513 = float3(0.0) ;
    uint _S514 = kernelContext_63->cyFrameView_0->frame_0->counts_0.x;

#line 1494
    bool _S515 = ((kernelContext_63->cyFrameView_0->frame_0->directionalLights_0.w) & 2147483648U) != 0U;

#line 1494
    uint _S516;
    if(_S515)
    {

#line 1495
        _S516 = min((kernelContext_63->cyFrameView_0->frame_0->directionalLights_0.w) & 255U, 3U);

#line 1495
    }
    else
    {

#line 1495
        _S516 = _S514;

#line 1495
    }

#line 1495
    uint slot_5 = 0U;

#line 1495
    float3 lit_3 = _S513;
    for(;;)
    {

#line 1496
        if(slot_5 < _S516)
        {
        }
        else
        {

#line 1496
            break;
        }

#line 1496
        uint _S517;

        if(_S515)
        {

#line 1498
            _S517 = kernelContext_63->cyFrameView_0->frame_0->directionalLights_0[slot_5];

#line 1498
        }
        else
        {

#line 1498
            _S517 = slot_5;

#line 1498
        }
        if(!_S515)
        {

#line 1499
            _S510 = (kernelContext_63->cyFrameView_0->lights_0[_S517].kind_0) != 0U;

#line 1499
        }
        else
        {

#line 1499
            _S510 = false;

#line 1499
        }

#line 1499
        if(_S510)
        {
            slot_5 = slot_5 + 1U;

#line 1496
            continue;
        }

#line 1496
        float3 _S518 = directionalContribution_0(_S517, surface_8, relativePosition_22, normal_15, viewDir_2, fragmentCentre_7, instanceFlags_4, baked_3, kernelContext_63);

#line 1496
        lit_3 = lit_3 + _S518;

#line 1496
        slot_5 = slot_5 + 1U;

#line 1496
    }

#line 1496
    LocalLightWalk_0 _S519 = localLightWalk_0(relativePosition_22, _S511, fragmentCentre_7, kernelContext_63);

#line 1496
    float3 sampled_0;

#line 1513
    if(_S519.stochastic_0)
    {

#line 1513
        float4 _S520 = cyMaterialSampleTextureLevel_0(kernelContext_63->cyFrameView_0->frame_0->lightingControl_0.y, fragmentCentre_7 * kernelContext_63->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_63);

#line 1513
        sampled_0 = surface_8->albedo_1 * float3((1.0 - surface_8->metallic_1))  * float3(0.31830987334251404)  * _S520.xyz;

#line 1513
    }
    else
    {

#line 1513
        sampled_0 = _S513;

#line 1513
    }

#line 1513
    slot_5 = 0U;

#line 1519
    for(;;)
    {

#line 1519
        if(slot_5 < (_S519.count_4))
        {
        }
        else
        {

#line 1519
            break;
        }

#line 1519
        thread LocalLightWalk_0 _S521 = _S519;

#line 1519
        uint _S522 = localLightIndex_0(&_S521, slot_5, kernelContext_63);


        if(_S522 >= _S514)
        {

#line 1522
            _S510 = true;

#line 1522
        }
        else
        {

#line 1522
            _S510 = (kernelContext_63->cyFrameView_0->lights_0[_S522].kind_0) == 0U;

#line 1522
        }

#line 1522
        bool _S523;

#line 1522
        if(_S510)
        {

#line 1522
            _S523 = true;

#line 1522
        }
        else
        {

#line 1522
            _S523 = (kernelContext_63->cyFrameView_0->lights_0[_S522].kind_0) == 8U;

#line 1522
        }

#line 1522
        if(_S523)
        {

            slot_5 = slot_5 + 1U;

#line 1519
            continue;
        }

#line 1531
        float3 _S524 = kernelContext_63->cyFrameView_0->lights_0[_S522].positionRelativeToCamera_0 - relativePosition_22;

#line 1531
        bool _S525;
        if(_S519.clustered_0)
        {

#line 1532
            _S525 = (dot(_S524, _S524)) >= (kernelContext_63->cyFrameView_0->lights_0[_S522].range_0 * kernelContext_63->cyFrameView_0->lights_0[_S522].range_0);

#line 1532
        }
        else
        {

#line 1532
            _S525 = false;

#line 1532
        }

#line 1532
        if(_S525)
        {
            slot_5 = slot_5 + 1U;

#line 1519
            continue;
        }

#line 1536
        if(isAreaLight_0(kernelContext_63->cyFrameView_0->lights_0[_S522].kind_0))
        {

#line 1536
            AreaShading_0 _S526 = frameAreaShading_0(_S522, surface_8, relativePosition_22, normal_15, viewDir_2, kernelContext_63);


)cy_msl",
    R"cy_msl(            if(_S519.stochastic_0)
            {

#line 1539
                sampled_0 = sampled_0 + _S526.specular_0 * float3(_S519.weight_3) ;


                slot_5 = slot_5 + 1U;

#line 1519
                continue;
            }

#line 1519
            float _S527;

#line 1545
            if(baked_3->active_0)
            {

#line 1545
                float _S528 = bakedLightFactor_0(_S522, baked_3->mask_0, kernelContext_63);

#line 1545
                _S527 = _S528;

#line 1545
            }
            else
            {

#line 1545
                _S527 = 1.0;

#line 1545
            }

#line 1545
            lit_3 = lit_3 + (_S526.diffuse_0 + _S526.specular_0) * float3(_S527) ;

            slot_5 = slot_5 + 1U;

#line 1519
            continue;
        }

#line 1549
        if(_S519.stochastic_0)
        {

#line 1549
            thread Light_0 _S529 = kernelContext_63->cyFrameView_0->lights_0[_S522];

#line 1549
            LightSample_0 _S530 = evaluateLight_0(&_S529, relativePosition_22);

#line 1549
            sampled_0 = sampled_0 + specularGgx_0(normal_15, viewDir_2, _S530.direction_1, surface_8->roughness_1, computeF0_0(surface_8->albedo_1, surface_8->metallic_1)) * _S530.illuminance_0 * float3(saturate(dot(normal_15, _S530.direction_1)))  * float3(_S519.weight_3) ;

#line 1556
            slot_5 = slot_5 + 1U;

#line 1519
            continue;
        }

#line 1519
        thread CySpotReceiver_0 _S531 = _S512;

#line 1519
        LightSample_0 _S532 = shadowedLightSample_0(_S522, relativePosition_22, &_S531, baked_3, kernelContext_63);

#line 1519
        thread LightSample_0 _S533 = _S532;

#line 1519
        float3 _S534 = shadeSurfaceWithLight_0(surface_8, normal_15, viewDir_2, &_S533);

#line 1519
        lit_3 = lit_3 + _S534;

#line 1519
        slot_5 = slot_5 + 1U;

#line 1519
    }

#line 1561
    if(_S519.stochastic_0)
    {

#line 1561
        lit_3 = lit_3 + sampled_0;

#line 1561
    }

#line 1561
    return lit_3;
}


#line 1867
float3 lightmapAmbient_0(float2 uv_18, float3 normal_16, KernelContext_0 thread* kernelContext_64)
{

#line 1867
    float4 _S535 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.x, uv_18, kernelContext_64);


    uint _S536 = kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.w;
    if(_S536 == 2U)
    {

#line 1871
        float4 _S537 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.y, uv_18, kernelContext_64);



        return _S535.xyz * float3((max(0.0, 1.0 + dot(_S537.xyz, normal_16)) / max(_S537.w, 0.00100000004749745))) ;
    }
    if(_S536 == 3U)
    {

#line 1877
        float4 _S538 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.y, uv_18, kernelContext_64);

#line 1877
        float4 _S539 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.z, uv_18, kernelContext_64);



        return float3(max(0.0, _S535.w + dot(_S535.xyz, normal_16)), max(0.0, _S538.w + dot(_S538.xyz, normal_16)), max(0.0, _S539.w + dot(_S539.xyz, normal_16)));
    }


    return _S535.xyz;
}


#line 1645
float4 probeVolumeTexel_0(uint3 probe_0, uint texel_8, KernelContext_0 thread* kernelContext_65)
{
    uint3 _S540 = kernelContext_65->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    uint _S541 = _S540.y;

#line 1649
    float4 _S542 = cyMaterialSampleTextureLevel_0(kernelContext_65->cyFrameView_0->frame_0->probeVolumeControl_0.x, (float2(float(probe_0.x * 5U + texel_8), float(probe_0.y + _S541 * probe_0.z)) + float2(0.5) ) / float2(float(_S540.x * 5U), float(_S541 * _S540.z)), 0.0, kernelContext_65);


    return _S542;
}



float probeVisibility_0(float4 distances0_0, float4 distances1_0, float3 probePosition_0, float3 position_2, float3 normal_17, float3 query_0, KernelContext_0 thread* kernelContext_66)
{

    float3 _S543 = probePosition_0 - position_2;
    float _S544 = dot(_S543, _S543);

#line 1661
    float3 _S545;
    if(_S544 > 9.999999960041972e-13)
    {

#line 1662
        _S545 = _S543 * float3(rsqrt(_S544)) ;

#line 1662
    }
    else
    {

#line 1662
        _S545 = normal_17;

#line 1662
    }
    float _S546 = max(0.00009999999747379, (dot(_S545, normal_17) + 1.0) * 0.5);
    float _S547 = _S546 * _S546 + 0.20000000298023224;



    float3 _S548 = query_0 - probePosition_0;

#line 1668
    float _S549;
    if((_S548.x) >= 0.0)
    {

#line 1669
        _S549 = distances0_0.y;

#line 1669
    }
    else
    {

#line 1669
        _S549 = distances0_0.z;

#line 1669
    }

#line 1669
    float _S550;
    if((_S548.y) >= 0.0)
    {

#line 1670
        _S550 = distances0_0.w;

#line 1670
    }
    else
    {

#line 1670
        _S550 = distances1_0.x;

#line 1670
    }

#line 1670
    float _S551;
    if((_S548.z) >= 0.0)
    {

#line 1671
        _S551 = distances1_0.y;

#line 1671
    }
    else
    {

#line 1671
        _S551 = distances1_0.z;

#line 1671
    }

#line 1671
    float3 _S552 = float3(kernelContext_66->cyFrameView_0->frame_0->probeVolumeParams_0.z) ;

    float3 _S553 = saturate((float3(_S549, _S550, _S551) + _S552 - abs(_S548)) / _S552);
    return _S547 * min(_S553.x, min(_S553.y, _S553.z));
}



float3 probeVolumeAmbient_0(float3 position_3, float3 normal_18, float3 flat_0, KernelContext_0 thread* kernelContext_67)
{
    uint3 _S554 = kernelContext_67->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    float3 _S555 = position_3 + normal_18 * float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeParams_0.y) ;

#line 1683
    float3 _S556 = float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeOrigin_0.w) ;
    float3 _S557 = (_S555 - kernelContext_67->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz) / _S556;

#line 1684
    float3 _S558 = float3(1.0) ;
    float3 _S559 = float3(_S554) - _S558;
    float3 _S560 = float3(0.0) ;

#line 1686
    float3 _S561 = max(max(- _S557, _S557 - _S559), _S560);
    float _S562 = saturate(1.0 - max(_S561.x, max(_S561.y, _S561.z)));
    if(_S562 <= 0.0)
    {
        return flat_0;
    }
    float3 _S563 = clamp(_S557, _S560, _S559);
    uint3 _S564 = min(uint3(floor(_S563)), uint3(max(int3(_S554) - int3(int(2)) , int3(int(0)) )));
    float3 _S565 = _S563 - float3(_S564);


    float4 _S566 = float4(0.28209498524665833, 0.32573533058166504 * normal_18.y, 0.32573533058166504 * normal_18.z, 0.32573533058166504 * normal_18.x);

#line 1697
    uint corner_4 = 0U;

#line 1697
    float3 total_0 = _S560;

#line 1697
    float weightSum_0 = 0.0;



    for(;;)
    {

#line 1701
        if(corner_4 < 8U)
        {
        }
        else
        {

#line 1701
            break;
        }
        uint3 _S567 = uint3(corner_4 & 1U, (corner_4 >> 1U) & 1U, (corner_4 >> 2U) & 1U);
        uint3 _S568 = min(_S564 + _S567, _S554 - uint3(1U) );
        float3 _S569 = float3(_S567);
        float3 _S570 = _S569 * _S565 + (_S558 - _S569) * (_S558 - _S565);

#line 1706
        float4 _S571 = probeVolumeTexel_0(_S568, 3U, kernelContext_67);

        float _S572 = _S570.x * _S570.y * _S570.z * _S571.x;
        if(_S572 <= 0.0)
        {
            corner_4 = corner_4 + 1U;

#line 1701
            continue;
        }

#line 1701
        float4 _S573 = probeVolumeTexel_0(_S568, 4U, kernelContext_67);

#line 1701
        float _S574 = probeVisibility_0(_S571, _S573, kernelContext_67->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz + float3(_S568) * _S556, position_3, normal_18, _S555, kernelContext_67);

#line 1716
        float _S575 = _S572 * _S574;

#line 1716
        float4 _S576 = probeVolumeTexel_0(_S568, 0U, kernelContext_67);
        float _S577 = dot(_S576, _S566);

#line 1717
        float4 _S578 = probeVolumeTexel_0(_S568, 1U, kernelContext_67);
        float _S579 = dot(_S578, _S566);

#line 1718
        float4 _S580 = probeVolumeTexel_0(_S568, 2U, kernelContext_67);



        float weightSum_1 = weightSum_0 + _S575;

#line 1722
        total_0 = total_0 + max(float3(_S577, _S579, dot(_S580, _S566)) * float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeParams_0.x) , _S560) * float3(_S575) ;

#line 1722
        weightSum_0 = weightSum_1;

#line 1701
        corner_4 = corner_4 + 1U;

#line 1701
    }

#line 1724
    if(weightSum_0 > 9.99999997475242708e-07)
    {

#line 1724
        total_0 = total_0 / float3(weightSum_0) ;

#line 1724
    }
    else
    {

#line 1724
        total_0 = flat_0;

#line 1724
    }
    return mix(flat_0, total_0, float3(_S562) );
}


#line 1579
float3 frameGiSample_0(uint slot_6, float2 fragmentCentre_8, KernelContext_0 thread* kernelContext_68)
{

#line 1579
    float4 _S581 = cyMaterialSampleTextureLevel_0(slot_6, fragmentCentre_8 * kernelContext_68->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_68);

    return _S581.xyz;
}


#line 1590
float3 frameGiAmbient_0(bool lightmapped_4, float2 fragmentCentre_9, float3 relativePosition_23, float3 normal_19, float3 ambient_0, KernelContext_0 thread* kernelContext_69)
{

    uint _S582 = kernelContext_69->cyFrameView_0->frame_0->giControl_0.z;

#line 1593
    float3 _S583 = frameGiSample_0(kernelContext_69->cyFrameView_0->frame_0->giControl_0.x, fragmentCentre_9, kernelContext_69);

#line 1593
    float3 _S584;

    if(lightmapped_4)
    {
        if((_S582 & 2U) != 0U)
        {

#line 1597
            _S584 = _S583;

#line 1597
        }
        else
        {

#line 1597
            _S584 = ambient_0;

#line 1597
        }

#line 1597
        return _S584;
    }
    if((kernelContext_69->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
    {
        if((_S582 & 4U) != 0U)
        {
            return _S583;
        }
        if((_S582 & 1U) != 0U)
        {

#line 1605
            float3 _S585 = probeVolumeAmbient_0(relativePosition_23, normal_19, _S583, kernelContext_69);

#line 1605
            _S584 = _S585;

#line 1605
        }
        else
        {

#line 1605
            _S584 = ambient_0;

#line 1605
        }

#line 1605
        return _S584;
    }

    if((_S582 & 1U) != 0U)
    {

#line 1608
        _S584 = _S583;

#line 1608
    }
    else
    {

#line 1608
        _S584 = ambient_0;

#line 1608
    }

#line 1608
    return _S584;
}



bool frameGiAdmits_0(bool lightmapped_5, KernelContext_0 thread* kernelContext_70)
{
    uint _S586 = kernelContext_70->cyFrameView_0->frame_0->giControl_0.z;
    if(lightmapped_5)
    {
        return (_S586 & 2U) != 0U;
    }
    return (_S586 & 5U) != 0U;
}




float3 frameEnvironmentBrdf_0(float3 f0_2, float roughness_7, float normalDotView_1)
{


    float4 _S587 = float4(roughness_7)  * float4(-1.0, -0.02749999985098839, -0.57200002670288086, 0.02199999988079071) + float4(1.0, 0.04250000044703484, 1.03999996185302734, -0.03999999910593033);
    float _S588 = _S587.x;
    float2 _S589 = float2(-1.03999996185302734, 1.03999996185302734) * float2((min(_S588 * _S588, exp2(-9.27999973297119141 * normalDotView_1)) * _S588 + _S587.y))  + _S587.zw;
    return f0_2 * float3(_S589.x)  + float3(_S589.y) ;
}


#line 1566
float occlusionVisibility_0(float2 fragmentCentre_10, KernelContext_0 thread* kernelContext_71)
{

#line 1566
    float4 _S590 = cyMaterialSampleTextureLevel_0(kernelContext_71->cyFrameView_0->frame_0->occlusionControl_0.x, fragmentCentre_10 * kernelContext_71->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_71);


    return _S590.w;
}


#line 1984
float4 cyShadeForward_0(const Surface_0 thread* resolved_0, const CyForwardVertex_0 thread* input_1, KernelContext_0 thread* kernelContext_72)
{
    CyDrawInstance_0 _S591 = kernelContext_72->cyFrameView_0->drawInstances_0[input_1->drawIndex_0];
    thread Surface_0 surface_9 = *resolved_0;

#line 1987
    bool _S592;


    if((_S591.giAddress_0) != 0U)
    {

#line 1990
        _S592 = (kernelContext_72->cyFrameView_0->frame_0->lightmapControl_0.w) != 0U;

#line 1990
    }
    else
    {

#line 1990
        _S592 = false;

#line 1990
    }

#line 1990
    float2 _S593;
    if(_S592)
    {

#line 1991
        float2 _S594 = lightmapCoordinate_0(_S591.giAddress_0, input_1->lightmapUv_0, kernelContext_72);

#line 1991
        _S593 = _S594;

#line 1991
    }
    else
    {

#line 1991
        _S593 = float2(0.0) ;

#line 1991
    }

    if((kernelContext_72->cyFrameView_0->frame_0->lightmapDebug_0.x) == 1U)
    {

#line 1993
        float3 _S595 = lightmapDensityColour_0(_S592, _S593, input_1->relativePosition_4, kernelContext_72);

        return float4(_S595, 1.0);
    }
    if((kernelContext_72->cyFrameView_0->frame_0->lightmapDebug_0.x) == 2U)
    {

#line 1997
        float3 _S596 = lightmapChartColour_0(_S592, _S591.giAddress_0, _S593, kernelContext_72);

        return float4(_S596, 1.0);
    }
    if((kernelContext_72->cyFrameView_0->frame_0->lightmapDebug_0.x) == 3U)
    {

#line 2001
        float4 _S597 = cyMaterialSampleTextureLevel_0(kernelContext_72->cyFrameView_0->frame_0->lightmapDebug_0.z, input_1->position_1.xy * kernelContext_72->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_72);

#line 2007
        if((_S597.w) > 0.0)
        {
            float3 _S598 = _S597.xyz;

#line 2009
            float _S599 = frameExposureStops_0(kernelContext_72);

#line 2009
            return float4(_S598 * float3(exp2(- _S599)) , 1.0);
        }

#line 2001
    }

#line 2013
    thread float3 normal_20 = normalize(input_1->normal_1);



    if((kernelContext_72->cyFrameView_0->frame_0->decalControl_0.x) != 4294967295U)
    {

#line 2017
        applyFrameDecals_0(&surface_9, &normal_20, input_1->relativePosition_4, input_1->position_1.xy, _S591.layerMask_1, kernelContext_72);

#line 2017
    }

#line 2017
    float3 _S600 = input_1->relativePosition_4;

#line 2024
    float3 _S601 = normalize(- input_1->relativePosition_4);

#line 2024
    CyBakedLights_0 _S602 = bakedLightsOf_0(_S592, _S593, kernelContext_72);

#line 2031
    float2 _S603 = input_1->position_1.xy;

#line 2031
    thread Surface_0 _S604 = surface_9;

#line 2031
    thread CyBakedLights_0 _S605 = _S602;

#line 2031
    float3 _S606 = accumulateLights_0(&_S604, _S600, normal_20, _S601, _S603, _S591.flags_0, &_S605, kernelContext_72);

#line 2045
    float3 ambientRadiance_0 = kernelContext_72->cyFrameView_0->frame_0->ambientAndOcclusion_0.xyz;

#line 2045
    float3 ambientRadiance_1;
    if(_S592)
    {

#line 2046
        float3 _S607 = lightmapAmbient_0(_S593, normal_20, kernelContext_72);

#line 2046
        ambientRadiance_1 = _S607;

#line 2046
    }
    else
    {

        if((kernelContext_72->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
        {

#line 2050
            float3 _S608 = probeVolumeAmbient_0(_S600, normal_20, ambientRadiance_0, kernelContext_72);

#line 2050
            ambientRadiance_1 = _S608;

#line 2050
        }
        else
        {

#line 2050
            ambientRadiance_1 = ambientRadiance_0;

#line 2050
        }

#line 2046
    }

#line 2057
    float3 _S609 = float3(0.0) ;
    bool _S610 = (kernelContext_72->cyFrameView_0->frame_0->giControl_0.x) != 4294967295U;

#line 2058
    float3 indirectSpecular_0;
    if(_S610)
    {

#line 2059
        float3 _S611 = frameGiAmbient_0(_S592, _S603, _S600, normal_20, ambientRadiance_1, kernelContext_72);



        if((kernelContext_72->cyFrameView_0->frame_0->giControl_0.y) != 4294967295U)
        {

#line 2063
            bool _S612 = frameGiAdmits_0(_S592, kernelContext_72);

#line 2063
            _S592 = _S612;

#line 2063
        }
        else
        {

#line 2063
            _S592 = false;

#line 2063
        }

#line 2063
        if(_S592)
        {
            float3 _S613 = frameEnvironmentBrdf_0(computeF0_0((&surface_9)->albedo_1, (&surface_9)->metallic_1), (&surface_9)->roughness_1, saturate(dot(normal_20, _S601)));

#line 2065
            float3 _S614 = frameGiSample_0(kernelContext_72->cyFrameView_0->frame_0->giControl_0.y, _S603, kernelContext_72);

#line 2065
)cy_msl",
    R"cy_msl(            indirectSpecular_0 = _S614 * _S613 * float3((&surface_9)->occlusion_0) ;

#line 2063
        }
        else
        {

#line 2063
            indirectSpecular_0 = _S609;

#line 2063
        }

#line 2063
        ambientRadiance_1 = _S611;

#line 2059
    }
    else
    {

#line 2059
        indirectSpecular_0 = _S609;

#line 2059
    }

#line 2072
    float3 ambient_1 = (&surface_9)->albedo_1 * ambientRadiance_1 * float3((&surface_9)->occlusion_0) ;

#line 2072
    float3 color_1;

#line 2072
    float3 ambient_2;
    if((kernelContext_72->cyFrameView_0->frame_0->occlusionControl_0.x) != 4294967295U)
    {

#line 2073
        float _S615 = occlusionVisibility_0(_S603, kernelContext_72);

#line 2073
        float3 _S616 = float3(_S615) ;


        float3 ambient_3 = ambient_1 * _S616;

        float3 indirectSpecular_1 = indirectSpecular_0 * _S616;
        if((kernelContext_72->cyFrameView_0->frame_0->occlusionControl_0.y) != 0U)
        {

#line 2079
            color_1 = _S606 * float3(mix(1.0, _S615, (as_type<float>((kernelContext_72->cyFrameView_0->frame_0->occlusionControl_0.z))))) ;

#line 2079
        }
        else
        {

#line 2079
            color_1 = _S606;

#line 2079
        }

#line 2079
        ambient_2 = ambient_3;

#line 2079
        indirectSpecular_0 = indirectSpecular_1;

#line 2073
    }
    else
    {

#line 2073
        color_1 = _S606;

#line 2073
        ambient_2 = ambient_1;

#line 2073
    }

#line 2085
    float3 color_2 = color_1 + (&surface_9)->emission_1 + ambient_2;
    if(_S610)
    {

#line 2086
        color_1 = color_2 + indirectSpecular_0;

#line 2086
    }
    else
    {

#line 2086
        color_1 = color_2;

#line 2086
    }

#line 2093
    if((kernelContext_72->cyFrameView_0->frame_0->volumetricFogControl_0.x) != 4294967295U)
    {
        thread CyFrameFogVolume_0 fog_0;
        (&fog_0)->slot_0 = kernelContext_72->cyFrameView_0->frame_0->volumetricFogControl_0.x;

#line 2096
        thread CyFrameFogVolume_0 _S617 = fog_0;

#line 2096
        float3 _S618 = cyApplyFog_0(&_S617, color_1, _S600, kernelContext_72);

#line 2096
        color_1 = _S618;

#line 2093
    }

#line 2099
    return float4(color_1, (&surface_9)->opacity_0);
}


#line 2099
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 2099
struct pixelInput_0
{
    float3 relativePosition_24 [[user(TEXCOORD)]];
    float3 normal_21 [[user(TEXCOORD_1)]];
    float2 uv_19 [[user(TEXCOORD_2)]];
    [[flat]] uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_1 [[user(TEXCOORD_4)]];
};


#line 2103
[[fragment]] pixelOutput_0 cyForwardFragment(pixelInput_0 _S619 [[stage_in]], float4 position_4 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyFrameGlobalSet_default_0 constant& cyFrameGlobals_1 [[buffer(0)]])
{

#line 2103
    thread KernelContext_0 kernelContext_73;

#line 2103
    (&kernelContext_73)->cyFrameView_0 = cyFrameView_1;

#line 2103
    (&kernelContext_73)->cyFrameGlobals_0 = &cyFrameGlobals_1;

    CyDrawInstance_0 _S620 = cyFrameView_1->drawInstances_0[_S619.drawIndex_1];
    CyInstanceTransform_0 _S621 = cyFrameView_1->instances_0[_S620.instanceSlot_0];
    thread CyForwardVertex_0 shaded_0;

#line 2107
    (&shaded_0)->position_1 = position_4;

#line 2107
    (&shaded_0)->relativePosition_4 = _S619.relativePosition_24;

#line 2107
    (&shaded_0)->normal_1 = _S619.normal_21;

#line 2107
    (&shaded_0)->uv_11 = _S619.uv_19;

#line 2107
    (&shaded_0)->drawIndex_0 = _S619.drawIndex_1;

#line 2107
    (&shaded_0)->lightmapUv_0 = _S619.lightmapUv_1;

#line 2107
    thread CyForwardVertex_0 _S622;

#line 2107
    (&_S622)->position_1 = position_4;

#line 2107
    (&_S622)->relativePosition_4 = _S619.relativePosition_24;

#line 2107
    (&_S622)->normal_1 = _S619.normal_21;

#line 2107
    (&_S622)->uv_11 = _S619.uv_19;

#line 2107
    (&_S622)->drawIndex_0 = _S619.drawIndex_1;

#line 2107
    (&_S622)->lightmapUv_0 = _S619.lightmapUv_1;

#line 2107
    float3 _S623 = surfaceNormalOf_0(_S620.material_0, &_S622, &kernelContext_73);
    (&shaded_0)->normal_1 = _S623;

#line 2108
    Surface_0 _S624 = surfaceOf_0(_S620.material_0, _S621.tint_0.xyz, _S619.uv_19, &kernelContext_73);

#line 2108
    thread Surface_0 _S625 = _S624;

#line 2108
    thread CyForwardVertex_0 _S626 = shaded_0;

#line 2108
    float4 _S627 = cyShadeForward_0(&_S625, &_S626, &kernelContext_73);

#line 2108
    pixelOutput_0 _S628 = { _S627 };
    return _S628;
}

)cy_msl");
inline constexpr const auto& kFrameForwardFragmentMsl = kFrameForwardFragmentMslText.text;

/// SkinnedDepthVertex.metal, 8622 bytes.
inline constexpr char kFrameSkinnedDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 486 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 696
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 698
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 699
        _S4 = *current_0;

#line 699
    }
    else
    {

#line 699
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 699
    }

#line 699
    thread CyInstanceTransform_0 _S5 = _S4;

#line 699
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2135
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2135
    float2 _S7 = float2(0.5) ;

    return frame_1.xy * _S7 + _S7;
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S8 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S9 = _S8.x;

#line 26
    float _S10 = _S8.y;

#line 26
    float _S11 = 1.0 - abs(_S9) - abs(_S10);

#line 26
    thread float3 normal_0 = float3(_S9, _S10, _S11);
    float _S12 = saturate(- _S11);
    float2 _S13 = float2(_S9, _S10);

#line 28
    normal_0.xy = _S13 + select(float2(_S12) , float2(- _S12) , _S13 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cySkinnedDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 679
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 679
[[vertex]] cySkinnedDepthVertex_Result_0 cySkinnedDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 679
    thread KernelContext_0 kernelContext_2;

#line 679
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 679
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 2144
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2145
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2145
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2146
    float4 _S19 = transformToClip_0(_S18, &kernelContext_2);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2149
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2149
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_2);
    float4 _S22 = float4(_S21, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S22));



    float3 _S23 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S14.frame_2));

#line 2155
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2155
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2155
    (&output_0)->normal_2 = _S25;

#line 2155
    thread cySkinnedDepthVertex_Result_0 _S26;

#line 2155
    (&_S26)->position_0 = output_0.position_1;

#line 2155
    (&_S26)->normal_1 = output_0.normal_2;

#line 2155
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2155
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2155
    return _S26;
}

)cy_msl";

/// SkinnedForwardVertex.metal, 7746 bytes.
inline constexpr char kFrameSkinnedForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 486 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 2135
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2135
    float2 _S3 = float2(0.5) ;

    return frame_1.xy * _S3 + _S3;
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S4 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S5 = _S4.x;

#line 26
    float _S6 = _S4.y;

#line 26
    float _S7 = 1.0 - abs(_S5) - abs(_S6);

#line 26
    thread float3 normal_0 = float3(_S5, _S6, _S7);
    float _S8 = saturate(- _S7);
    float2 _S9 = float2(_S5, _S6);

#line 28
    normal_0.xy = _S9 + select(float2(_S8) , float2(- _S8) , _S9 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cySkinnedForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 750
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 750
[[vertex]] cySkinnedForwardVertex_Result_0 cySkinnedForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 750
    thread KernelContext_0 kernelContext_1;

#line 750
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 750
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2164
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2166
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2166
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2167
    float4 _S14 = transformToClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2169
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2169
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2169
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2172
    thread cySkinnedForwardVertex_Result_0 _S18;

#line 2172
    (&_S18)->position_0 = output_0.position_1;

#line 2172
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2172
    (&_S18)->normal_1 = output_0.normal_2;

#line 2172
    (&_S18)->uv_0 = output_0.uv_2;

#line 2172
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2172
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2172
    return _S18;
}

)cy_msl";

/// ViewmodelDepthVertex.metal, 8715 bytes.
inline constexpr char kFrameViewmodelDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 2204 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 696
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 698
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 699
        _S4 = *current_0;

#line 699
    }
    else
    {

#line 699
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 699
    }

#line 699
    thread CyInstanceTransform_0 _S5 = _S4;

#line 699
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2211
float4 transformToPreviousViewmodelClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_2)
{
    float4 _S7 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow0_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow1_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow2_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow3_0, _S7));
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S8 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S9 = _S8.x;

#line 26
    float _S10 = _S8.y;

#line 26
    float _S11 = 1.0 - abs(_S9) - abs(_S10);

#line 26
    thread float3 normal_0 = float3(_S9, _S10, _S11);
    float _S12 = saturate(- _S11);
    float2 _S13 = float2(_S9, _S10);

#line 28
    normal_0.xy = _S13 + select(float2(_S12) , float2(- _S12) , _S13 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cyViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 679
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 679
[[vertex]] cyViewmodelDepthVertex_Result_0 cyViewmodelDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 679
    thread KernelContext_0 kernelContext_3;

#line 679
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 679
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2225
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2226
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2226
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2227
    float4 _S19 = transformToViewmodelClip_0(_S18, &kernelContext_3);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2230
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2230
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_3);

#line 2230
    float4 _S22 = transformToPreviousViewmodelClip_0(_S21, &kernelContext_3);
    (&output_0)->previousClip_1 = _S22;

    float3 _S23 = decodeOctahedral_0(_S14.packedNormal_0.xy);

#line 2233
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2233
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2233
    (&output_0)->normal_2 = _S25;

#line 2233
    thread cyViewmodelDepthVertex_Result_0 _S26;

#line 2233
    (&_S26)->position_0 = output_0.position_1;

#line 2233
    (&_S26)->normal_1 = output_0.normal_2;

#line 2233
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2233
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2233
    return _S26;
}

)cy_msl";

/// ViewmodelForwardVertex.metal, 7617 bytes.
inline constexpr char kFrameViewmodelForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 2204 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S3 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S4 = _S3.x;

#line 26
    float _S5 = _S3.y;

#line 26
    float _S6 = 1.0 - abs(_S4) - abs(_S5);

#line 26
    thread float3 normal_0 = float3(_S4, _S5, _S6);
    float _S7 = saturate(- _S6);
    float2 _S8 = float2(_S4, _S5);

#line 28
    normal_0.xy = _S8 + select(float2(_S7) , float2(- _S7) , _S8 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cyViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 750
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 750
[[vertex]] cyViewmodelForwardVertex_Result_0 cyViewmodelForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 750
    thread KernelContext_0 kernelContext_1;

#line 750
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 750
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2244
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2246
    thread CyInstanceTransform_0 _S11 = _S10;

#line 2246
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 2247
    float4 _S13 = transformToViewmodelClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;
    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 2249
    thread CyInstanceTransform_0 _S15 = _S10;

#line 2249
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 2249
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 2252
    thread cyViewmodelForwardVertex_Result_0 _S17;

#line 2252
    (&_S17)->position_0 = output_0.position_1;

#line 2252
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 2252
    (&_S17)->normal_1 = output_0.normal_2;

#line 2252
    (&_S17)->uv_0 = output_0.uv_2;

#line 2252
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 2252
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2252
    return _S17;
}

)cy_msl";

/// SkinnedViewmodelDepthVertex.metal, 8902 bytes.
inline constexpr char kFrameSkinnedViewmodelDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 2204 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 696
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 698
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 699
        _S4 = *current_0;

#line 699
    }
    else
    {

#line 699
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 699
    }

#line 699
    thread CyInstanceTransform_0 _S5 = _S4;

#line 699
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2211
float4 transformToPreviousViewmodelClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_2)
{
    float4 _S7 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow0_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow1_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow2_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow3_0, _S7));
}


#line 2135
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2135
    float2 _S8 = float2(0.5) ;

    return frame_1.xy * _S8 + _S8;
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S9 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S10 = _S9.x;

#line 26
    float _S11 = _S9.y;

#line 26
    float _S12 = 1.0 - abs(_S10) - abs(_S11);

#line 26
    thread float3 normal_0 = float3(_S10, _S11, _S12);
    float _S13 = saturate(- _S12);
    float2 _S14 = float2(_S10, _S11);

#line 28
    normal_0.xy = _S14 + select(float2(_S13) , float2(- _S13) , _S14 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cySkinnedViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 679
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 679
[[vertex]] cySkinnedViewmodelDepthVertex_Result_0 cySkinnedViewmodelDepthVertex(vertexInput_0 _S15 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 679
    thread KernelContext_0 kernelContext_3;

#line 679
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 679
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2261
    CyDrawInstance_0 _S16 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S17 = cyFrameView_1->instances_0[_S16.instanceSlot_0];

#line 2262
    thread CyInstanceTransform_0 _S18 = _S17;

#line 2262
    float3 _S19 = transformToRelative_0(&_S18, _S15.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2263
    float4 _S20 = transformToViewmodelClip_0(_S19, &kernelContext_3);

    (&output_0)->position_1 = _S20;
    (&output_0)->currentClip_1 = _S20;

#line 2266
    thread CyInstanceTransform_0 _S21 = _S17;

#line 2266
    float3 _S22 = previousRelativeOf_0(_S16.instanceSlot_0, &_S21, _S15.previousModelPosition_1, &kernelContext_3);

#line 2266
    float4 _S23 = transformToPreviousViewmodelClip_0(_S22, &kernelContext_3);
    (&output_0)->previousClip_1 = _S23;

    float3 _S24 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S15.frame_2));

#line 2269
    thread CyInstanceTransform_0 _S25 = _S17;

#line 2269
    float3 _S26 = rotateToRelative_0(&_S25, _S24);

#line 2269
    (&output_0)->normal_2 = _S26;

#line 2269
    thread cySkinnedViewmodelDepthVertex_Result_0 _S27;

#line 2269
    (&_S27)->position_0 = output_0.position_1;

#line 2269
    (&_S27)->normal_1 = output_0.normal_2;

#line 2269
    (&_S27)->currentClip_0 = output_0.currentClip_1;

#line 2269
    (&_S27)->previousClip_0 = output_0.previousClip_1;

#line 2269
    return _S27;
}

)cy_msl";

/// SkinnedViewmodelForwardVertex.metal, 7805 bytes.
inline constexpr char kFrameSkinnedViewmodelForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 411 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 502
float3 transformToRelative_0(const CyInstanceTransform_0 thread* instance_0, float3 modelPosition_0)
{
    float4 _S1 = float4(modelPosition_0, 1.0);
    return float3(dot(instance_0->row0_0, _S1), dot(instance_0->row1_0, _S1), dot(instance_0->row2_0, _S1));
}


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
};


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


#line 398 "src/rendering/shaders/cy/frame.slang"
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


#line 420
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


#line 476
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    CyFrameViewSet_default_0 constant* cyFrameView_0;
    CyDrawPush_0 constant* cyDraw_0;
};


#line 2204 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 2135
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2135
    float2 _S3 = float2(0.5) ;

    return frame_1.xy * _S3 + _S3;
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S4 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S5 = _S4.x;

#line 26
    float _S6 = _S4.y;

#line 26
    float _S7 = 1.0 - abs(_S5) - abs(_S6);

#line 26
    thread float3 normal_0 = float3(_S5, _S6, _S7);
    float _S8 = saturate(- _S7);
    float2 _S9 = float2(_S5, _S6);

#line 28
    normal_0.xy = _S9 + select(float2(_S8) , float2(- _S8) , _S9 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 513
struct cySkinnedViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 513
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 750
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 750
[[vertex]] cySkinnedViewmodelForwardVertex_Result_0 cySkinnedViewmodelForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 750
    thread KernelContext_0 kernelContext_1;

#line 750
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 750
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2280
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2282
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2282
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2283
    float4 _S14 = transformToViewmodelClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2285
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2285
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2285
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2288
    thread cySkinnedViewmodelForwardVertex_Result_0 _S18;

#line 2288
    (&_S18)->position_0 = output_0.position_1;

#line 2288
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2288
    (&_S18)->normal_1 = output_0.normal_2;

#line 2288
    (&_S18)->uv_0 = output_0.uv_2;

#line 2288
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2288
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2288
    return _S18;
}

)cy_msl";

/// ResolveVertex.metal, 936 bytes.
inline constexpr char kFrameResolveVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 49 "src/rendering/shaders/cy/fullscreen.slang"
struct fullscreenVertex_Result_0
{
    float4 position_0 [[position]];
    float2 uv_0 [[user(TEXCOORD)]];
};


#line 49
struct FullscreenVertex_0
{
    float4 position_1;
    float2 uv_1;
};


#line 453 "core"
[[vertex]] fullscreenVertex_Result_0 fullscreenVertex(uint vertexId_0 [[vertex_id]])
{

#line 72 "src/rendering/shaders/cy/fullscreen.slang"
    thread FullscreenVertex_0 output_0;
    float2 _S1 = float2(float((vertexId_0 << 1U) & 2U), float(vertexId_0 & 2U));

#line 73
    (&output_0)->uv_1 = _S1;


    (&output_0)->position_1 = float4(_S1 * float2(2.0, -2.0) + float2(-1.0, 1.0), 1.0, 1.0);

#line 76
    thread fullscreenVertex_Result_0 _S2;

#line 76
    (&_S2)->position_0 = output_0.position_1;

#line 76
    (&_S2)->uv_0 = output_0.uv_1;

#line 76
    return _S2;
}

)cy_msl";

/// ResolveFragment.metal, 4987 bytes.
inline constexpr char kFrameResolveFragmentMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 28 "src/rendering/shaders/cy/tonemap.slang"
float3 applyExposure_0(float3 linear_0, float exposureStops_0)
{
    return linear_0 * float3(exp2(exposureStops_0)) ;
}


#line 96 "src/rendering/shaders/cy/fullscreen.slang"
constant int fc_kTonemapOperator_0 [[function_constant(0)]];
constant int kTonemapOperator_0 = is_function_constant_defined(fc_kTonemapOperator_0) ? fc_kTonemapOperator_0 : int(1);

#line 8 "src/rendering/shaders/cy/tonemap.slang"
float3 tonemapReinhard_0(float3 linear_1, float whitePoint_0)
{

#line 8
    float3 _S1 = float3(1.0) ;


    return linear_1 * (_S1 + linear_1 / float3((whitePoint_0 * whitePoint_0)) ) / (_S1 + linear_1);
}



float3 tonemapAcesApproximate_0(float3 linear_2)
{

#line 23
    return saturate(linear_2 * (float3(2.50999999046325684)  * linear_2 + float3(0.02999999932944775) ) / (linear_2 * (float3(2.43000006675720215)  * linear_2 + float3(0.5899999737739563) ) + float3(0.14000000059604645) ));
}


#line 16 "src/rendering/shaders/cy/color.slang"
float3 linearToSrgb_0(float3 linear_3)
{


    return select(float3(1.0549999475479126)  * pow(linear_3, float3(0.4166666567325592) ) - float3(0.05499999970197678) , linear_3 * float3(12.92000007629394531) , linear_3 <= (float3(0.00313080009073019) ));
}


#line 35 "src/rendering/shaders/cy/tonemap.slang"
float ditherThreshold_0(float2 pixel_0)
{
    return fract(52.98291778564453125 * fract(dot(floor(pixel_0), float2(0.06711056083440781, 0.00583714991807938))));
}


#line 9 "src/rendering/shaders/cy/color.slang"
float3 srgbToLinear_0(float3 encoded_0)
{


    return select(pow((encoded_0 + float3(0.05499999970197678) ) / float3(1.0549999475479126) , float3(2.40000009536743164) ), encoded_0 / float3(12.92000007629394531) , encoded_0 <= (float3(0.04044999927282333) ));
}


#line 43 "src/rendering/shaders/cy/tonemap.slang"
float3 ditherForSrgb8_0(float3 colour_0, float2 pixel_1, float amount_0)
{

    return srgbToLinear_0(saturate(linearToSrgb_0(saturate(colour_0)) + float3(((ditherThreshold_0(pixel_1) - 0.5) * (amount_0 / 255.0))) ));
}


#line 90 "core"
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 90
struct pixelInput_0
{
    float2 uv_0 [[user(TEXCOORD)]];
};


#line 81 "src/rendering/shaders/cy/fullscreen.slang"
struct FullscreenPassSet_default_0
{
    texture2d<float, access::sample> sceneColor_0;
    sampler linearClamp_0;
    texture2d<float, access::sample> historyColor_0;
    texture2d<float, access::sample> velocity_0;
    texture2d<float, access::sample> depth_0;
};


#line 15
struct FullscreenGlobalsData_0
{
    float timeSeconds_0;
    float deltaSeconds_0;
    float exposureStops_1;
    float windStrength_0;
    float4 windDirectionAndSpeed_0;
};


#line 1055 "core"
struct FullscreenGlobalSet_default_0
{
    FullscreenGlobalsData_0 constant* data_0;
};


#line 34 "src/rendering/shaders/cy/fullscreen.slang"
struct FullscreenViewData_0
{
    array<float4, int(14)> rows_0;
    array<uint4, int(4)> words_0;
    float4 temporalFeedback_0;
    float4 temporalJitter_0;
};


#line 34
struct FullscreenViewSet_default_0
{
    FullscreenViewData_0 constant* frame_0;
};


#line 34
struct KernelContext_0
{
    FullscreenPassSet_default_0 constant* passSet_0;
    FullscreenGlobalSet_default_0 constant* globalSet_0;
    FullscreenViewSet_default_0 constant* viewSet_0;
};


#line 103
[[fragment]] pixelOutput_0 fullscreenResolve(pixelInput_0 _S2 [[stage_in]], float4 position_0 [[position]], FullscreenPassSet_default_0 constant* passSet_1 [[buffer(2)]], FullscreenGlobalSet_default_0 constant* globalSet_1 [[buffer(0)]], FullscreenViewSet_default_0 constant* viewSet_1 [[buffer(1)]])
{

#line 103
    thread KernelContext_0 kernelContext_0;

#line 103
    (&kernelContext_0)->passSet_0 = passSet_1;

#line 103
    (&kernelContext_0)->globalSet_0 = globalSet_1;

#line 103
    (&kernelContext_0)->viewSet_0 = viewSet_1;


    float3 _S3 = applyExposure_0(((passSet_1->sceneColor_0).sample((passSet_1->linearClamp_0), (_S2.uv_0))).xyz, globalSet_1->data_0->exposureStops_1);

#line 106
    float3 mapped_0;


    if(kTonemapOperator_0 == int(1))
    {

#line 109
        mapped_0 = tonemapReinhard_0(_S3, 4.0);

#line 109
    }
    else
    {

        if(kTonemapOperator_0 == int(2))
        {

#line 113
            mapped_0 = tonemapAcesApproximate_0(_S3);

#line 113
        }
        else
        {

#line 113
            mapped_0 = _S3;

#line 113
        }

#line 109
    }

#line 120
    if(((&kernelContext_0)->viewSet_0->frame_0->rows_0[int(13)].x) < 0.0)
    {

#line 120
        mapped_0 = - mapped_0;

#line 120
    }


    float dither_0 = (&kernelContext_0)->viewSet_0->frame_0->temporalFeedback_0.z;
    if(dither_0 > 0.0)
    {

#line 124
        mapped_0 = ditherForSrgb8_0(mapped_0, position_0.xy, dither_0);

#line 124
    }

#line 124
    pixelOutput_0 _S4 = { float4(mapped_0, 1.0) };

    return _S4;
}

)cy_msl";

/// TemporalFragment.metal, 3816 bytes.
inline constexpr char kFrameTemporalFragmentMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 90 "core"
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 90
struct pixelInput_0
{
    float2 uv_0 [[user(TEXCOORD)]];
};


#line 34 "src/rendering/shaders/cy/fullscreen.slang"
struct FullscreenViewData_0
{
    array<float4, int(14)> rows_0;
    array<uint4, int(4)> words_0;
    float4 temporalFeedback_0;
    float4 temporalJitter_0;
};


#line 1055 "core"
struct FullscreenViewSet_default_0
{
    FullscreenViewData_0 constant* frame_0;
};


#line 1055
struct FullscreenPassSet_default_0
{
    texture2d<float, access::sample> sceneColor_0;
    sampler linearClamp_0;
    texture2d<float, access::sample> historyColor_0;
    texture2d<float, access::sample> velocity_0;
    texture2d<float, access::sample> depth_0;
};


#line 1055
struct KernelContext_0
{
    FullscreenViewSet_default_0 constant* viewSet_0;
    FullscreenPassSet_default_0 constant* passSet_0;
};


#line 142 "src/rendering/shaders/cy/fullscreen.slang"
[[fragment]] pixelOutput_0 temporalResolve(pixelInput_0 _S1 [[stage_in]], float4 position_0 [[position]], FullscreenViewSet_default_0 constant* viewSet_1 [[buffer(1)]], FullscreenPassSet_default_0 constant* passSet_1 [[buffer(2)]])
{

#line 142
    thread KernelContext_0 kernelContext_0;

#line 142
    (&kernelContext_0)->viewSet_0 = viewSet_1;

#line 142
    (&kernelContext_0)->passSet_0 = passSet_1;

    float2 _S2 = viewSet_1->frame_0->rows_0[int(13)].zw;
    float4 _S3 = viewSet_1->frame_0->temporalFeedback_0;
    float4 _S4 = ((passSet_1->sceneColor_0).sample((passSet_1->linearClamp_0), (_S1.uv_0), level((0.0))));

    float3 _S5 = _S4.xyz;

#line 148
    float3 minimum_0 = _S5;

#line 148
    float3 maximum_0 = _S5;

#line 148
    int y_0 = int(-1);

    for(;;)
    {

#line 150
        if(y_0 <= int(1))
        {
        }
        else
        {

#line 150
            break;
        }

#line 150
        int x_0 = int(-1);

        for(;;)
        {

#line 152
            if(x_0 <= int(1))
            {
            }
            else
            {

#line 152
                break;
            }

            float3 _S6 = ((passSet_1->sceneColor_0).sample((passSet_1->linearClamp_0), (_S1.uv_0 + float2(float(x_0), float(y_0)) * _S2), level((0.0)))).xyz;
            float3 _S7 = min(minimum_0, _S6);
            float3 _S8 = max(maximum_0, _S6);

#line 152
            int x_1 = x_0 + int(1);

#line 152
            minimum_0 = _S7;

#line 152
            maximum_0 = _S8;

#line 152
            x_0 = x_1;

#line 152
        }

#line 150
        y_0 = y_0 + int(1);

#line 150
    }

#line 171
    float _S9 = (((&kernelContext_0)->passSet_0->depth_0).sample((passSet_1->linearClamp_0), (_S1.uv_0), level((0.0))).x);
    float2 _S10 = _S1.uv_0 + (((&kernelContext_0)->passSet_0->velocity_0).sample((passSet_1->linearClamp_0), (_S1.uv_0), level((0.0))).xy);

#line 172
    bool _S11;
    if(all(_S10 >= (float2(0.0) )))
    {

#line 173
        _S11 = all(_S10 <= (float2(1.0) ));

#line 173
    }
    else
    {

#line 173
        _S11 = false;

#line 173
    }

    float3 _S12 = clamp((((&kernelContext_0)->passSet_0->historyColor_0).sample((passSet_1->linearClamp_0), (_S10), level((0.0)))).xyz, minimum_0, maximum_0);
    if((_S3.x) > 0.5)
    {
    }
    else
    {

#line 176
        _S11 = false;

#line 176
    }

#line 176
    if(_S11)
    {

#line 176
        _S11 = _S9 > 0.0;

#line 176
    }
    else
    {

#line 176
        _S11 = false;

#line 176
    }

#line 176
    float _S13;

#line 176
    if(_S11)
    {

#line 176
        _S13 = _S3.y;

#line 176
    }
    else
    {

#line 176
        _S13 = 0.0;

#line 176
    }

#line 176
    pixelOutput_0 _S14 = { float4(mix(_S5, _S12, float3(_S13) ), _S4.w) };
    return _S14;
}

)cy_msl";

/// ShadowTileClear.metal, 470 bytes.
inline constexpr char kFrameShadowTileClearMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 90 "core"
struct pixelOutput_0
{
    float output_0 [[color(0)]];
};


#line 49 "src/rendering/shaders/cy/fullscreen.slang"
struct pixelInput_0
{
    float2 uv_0 [[user(TEXCOORD)]];
};


#line 132
[[fragment]] pixelOutput_0 shadowTileClear(pixelInput_0 _S1 [[stage_in]], float4 position_0 [[position]])
{

#line 132
    pixelOutput_0 _S2 = { 0.0 };

    return _S2;
}

)cy_msl";

}  // namespace cy::rendering::pipeline
