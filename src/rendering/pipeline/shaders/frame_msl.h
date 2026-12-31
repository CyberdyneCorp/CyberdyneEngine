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

/// DepthVertex.metal, 8465 bytes.
inline constexpr char kFrameDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 501 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 711
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 713
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 714
        _S4 = *current_0;

#line 714
    }
    else
    {

#line 714
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 714
    }

#line 714
    thread CyInstanceTransform_0 _S5 = _S4;

#line 714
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cyDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 694
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 694
[[vertex]] cyDepthVertex_Result_0 cyDepthVertex(vertexInput_0 _S13 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 694
    thread KernelContext_0 kernelContext_2;

#line 694
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 694
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 722
    CyDrawInstance_0 _S14 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S15 = cyFrameView_1->instances_0[_S14.instanceSlot_0];

#line 723
    thread CyInstanceTransform_0 _S16 = _S15;

#line 723
    float3 _S17 = transformToRelative_0(&_S16, _S13.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 724
    float4 _S18 = transformToClip_0(_S17, &kernelContext_2);

    (&output_0)->position_1 = _S18;
    (&output_0)->currentClip_1 = _S18;

#line 727
    thread CyInstanceTransform_0 _S19 = _S15;

#line 727
    float3 _S20 = previousRelativeOf_0(_S14.instanceSlot_0, &_S19, _S13.previousModelPosition_1, &kernelContext_2);
    float4 _S21 = float4(_S20, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S21));



    float3 _S22 = decodeOctahedral_0(_S13.packedNormal_0.xy);

#line 733
    thread CyInstanceTransform_0 _S23 = _S15;

#line 733
    float3 _S24 = rotateToRelative_0(&_S23, _S22);

#line 733
    (&output_0)->normal_2 = _S24;

#line 733
    thread cyDepthVertex_Result_0 _S25;

#line 733
    (&_S25)->position_0 = output_0.position_1;

#line 733
    (&_S25)->normal_1 = output_0.normal_2;

#line 733
    (&_S25)->currentClip_0 = output_0.currentClip_1;

#line 733
    (&_S25)->previousClip_0 = output_0.previousClip_1;

#line 733
    return _S25;
}

)cy_msl";

/// DepthFragment.metal, 4952 bytes.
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


#line 737 "src/rendering/shaders/cy/frame.slang"
struct CyDepthOutput_0
{
    float4 normalRoughness_0 [[color(0)]];
    float2 velocity_0 [[color(1)]];
};


#line 737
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 744
[[fragment]] CyDepthOutput_0 cyDepthFragment(pixelInput_0 _S4 [[stage_in]], float4 position_0 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_0 [[buffer(1)]])
{
    thread CyDepthOutput_0 output_0;
    (&output_0)->normalRoughness_0 = float4(encodeOctahedral_0(normalize(_S4.normal_1)), 1.0, 1.0);

#line 755
    float2 _S5 = _S4.currentClip_0.xy / float2(_S4.currentClip_0.w)  - cyFrameView_0->frame_0->temporalJitter_0.xy * float2(2.0)  * cyFrameView_0->frame_0->extentAndInverse_0.zw;

    float2 _S6 = _S4.previousClip_0.xy / float2(_S4.previousClip_0.w) ;
    (&output_0)->velocity_0 = float2((_S6.x - _S5.x) * 0.5, (_S5.y - _S6.y) * 0.5);

    return output_0;
}

)cy_msl";

/// ShadowVertex.metal, 5541 bytes.
inline constexpr char kFrameShadowVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 508 "src/rendering/shaders/cy/frame.slang"
float4 transformToShadowClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow3_0, _S2));
}


#line 511
struct cyShadowVertex_Result_0
{
    float4 position_0 [[position]];
};


#line 511
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
};


#line 669
struct CyShadowVertex_0
{
    float4 position_1;
};


#line 669
[[vertex]] cyShadowVertex_Result_0 cyShadowVertex(vertexInput_0 _S3 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 669
    thread KernelContext_0 kernelContext_1;

#line 669
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 669
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 679
    thread CyShadowVertex_0 output_0;

#line 679
    thread CyInstanceTransform_0 _S4 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

#line 679
    float3 _S5 = transformToRelative_0(&_S4, _S3.modelPosition_1);

#line 679
    float4 _S6 = transformToShadowClip_0(_S5, &kernelContext_1);
    (&output_0)->position_1 = _S6;

#line 680
    thread cyShadowVertex_Result_0 _S7;

#line 680
    (&_S7)->position_0 = output_0.position_1;

#line 680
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


#line 685 "src/rendering/shaders/cy/frame.slang"
[[fragment]] pixelOutput_0 cyShadowFragment(float4 position_0 [[position]])
{

#line 685
    pixelOutput_0 _S1 = { position_0.z };

    return _S1;
}

)cy_msl";

/// ForwardVertex.metal, 7591 bytes.
inline constexpr char kFrameForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 501 "src/rendering/shaders/cy/frame.slang"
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cyForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 765
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 765
[[vertex]] cyForwardVertex_Result_0 cyForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 765
    thread KernelContext_0 kernelContext_1;

#line 765
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 765
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 786
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 788
    thread CyInstanceTransform_0 _S11 = _S10;

#line 788
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 789
    float4 _S13 = transformToClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;



    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 794
    thread CyInstanceTransform_0 _S15 = _S10;

#line 794
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 794
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 797
    thread cyForwardVertex_Result_0 _S17;

#line 797
    (&_S17)->position_0 = output_0.position_1;

#line 797
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 797
    (&_S17)->normal_1 = output_0.normal_2;

#line 797
    (&_S17)->uv_0 = output_0.uv_2;

#line 797
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 797
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 797
    return _S17;
}

)cy_msl";

/// ForwardFragment.metal, 154515 bytes.
inline constexpr auto kFrameForwardFragmentMslText = detail::join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 2085 "src/rendering/shaders/cy/frame.slang"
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 14 "src/rendering/shaders/cy/globals.slang"
struct CyGlobalsData_0
{
    float timeSeconds_0;
    float deltaSeconds_0;
    float exposureStops_0;
    float windStrength_0;
    float4 windDirectionAndSpeed_0;
};


#line 3387 "hlsl.meta.slang"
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


#line 2088 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_0(const CyFrameFogVolume_0 thread* this_0, int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

    int3 _S1 = int3(coordinate_0, int(0));

#line 2091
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


#line 2088 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_1(const CyFrameFogVolume_0 thread* this_1, int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

    int3 _S16 = int3(coordinate_1, int(0));

#line 2091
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


#line 803 "src/rendering/shaders/cy/frame.slang"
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


#line 464 "src/rendering/shaders/cy/frame.slang"
float4 cyMaterialSampleTextureLevel_0(uint bindlessIndex_0, float2 uv_0, float level_0, KernelContext_0 thread* kernelContext_4)
{
    return ((kernelContext_4->cyFrameGlobals_0->textures_0[bindlessIndex_0]).sample((kernelContext_4->cyFrameGlobals_0->sampler_0), (uv_0), level((level_0))));
}


#line 806
float CyFrameShadowMap_storedDepth_0(const CyFrameShadowMap_0 thread* this_2, float2 uv_1, KernelContext_0 thread* kernelContext_5)
{

#line 806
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


#line 806 "src/rendering/shaders/cy/frame.slang"
float CyFrameShadowMap_storedDepth_1(const CyFrameShadowMap_0 thread* this_3, float2 uv_3, KernelContext_0 thread* kernelContext_7)
{

#line 806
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


#line 874 "src/rendering/shaders/cy/frame.slang"
struct CySoftMap_0
{
    uint slot_2;
    uint blocks_0;
    int2 corner_0;
    int side_0;
    float2 at_0;
    float reference_0;
    float step_0;
    float slope_0;
    float widest_0;
    float2 lean_0;
};


#line 475
float4 cyMaterialLoadTexture_0(uint bindlessIndex_1, uint2 texel_2, KernelContext_0 thread* kernelContext_9)
{
    int3 _S51 = int3(int2(texel_2), int(0));

#line 477
    return ((kernelContext_9->cyFrameGlobals_0->textures_0[bindlessIndex_1]).read(vec<uint,2>(((_S51)).xy), uint(((_S51)).z)));
}


#line 921
float softMapDepth_0(const CySoftMap_0 thread* map_0, uint slot_3, int block_0, int2 texel_3, KernelContext_0 thread* kernelContext_10)
{
    int _S52 = map_0->side_0 / block_0;

#line 923
    int _S53 = _S52 - int(1);
    int2 _S54 = map_0->corner_0 / int2(block_0) ;

#line 924
    float4 _S55 = cyMaterialLoadTexture_0(slot_3, uint2(_S54 + clamp(texel_3, int2(int(0), int(0)), int2(_S53, _S53))), kernelContext_10);
    return _S55.x;
}


#line 932
)cy_msl",
    R"cy_msl(float softMapEdge_0(const CySoftMap_0 thread* map_1, KernelContext_0 thread* kernelContext_11)
{

#line 932
    float2 _S56 = map_1->at_0;

#line 932
    float2 _S57 = float2(0.5) ;

#line 932
    float _S58 = map_1->widest_0;

#line 932
    float2 _S59 = float2(16.0) ;


    int2 _S60 = int2(floor((map_1->at_0 + _S57 - float2(map_1->widest_0) ) / _S59));

#line 935
    float _S61 = map_1->slope_0;
    float _S62 = 0.5 / map_1->slope_0;

#line 936
    float _S63 = map_1->reference_0;

#line 936
    float2 _S64 = map_1->lean_0;

    float _S65 = map_1->reference_0 + 8.0 * (abs(map_1->lean_0.x) + abs(map_1->lean_0.y));

#line 938
    float nearest_0 = 0.0;

#line 938
    int y_0 = int(0);

#line 938
    float found_0 = 0.0;

#line 938
    float depth_1 = 0.0;



    for(;;)
    {

#line 942
        if(y_0 < int(3))
        {
        }
        else
        {

#line 942
            break;
        }

#line 942
        int x_0 = int(0);

        for(;;)
        {

#line 944
            if(x_0 < int(3))
            {
            }
            else
            {

#line 944
                break;
            }
            int2 _S66 = _S60 + int2(x_0, y_0);
            float2 _S67 = (float2(_S66) + _S57) * _S59 - _S57 - _S56;
            float _S68 = length(max(abs(_S67) - float2(8.0) , float2(0.0) ));

#line 948
            float _S69 = softMapDepth_0(map_1, map_1->blocks_0, int(16), _S66, kernelContext_11);

#line 948
            float _S70;



            if(_S69 > (max(_S65 + dot(_S64, _S67), _S63 + _S62 * (_S68 - 1.83000004291534424))))
            {

#line 952
                _S70 = saturate((_S58 - _S68) / 16.0);

#line 952
            }
            else
            {

#line 952
                _S70 = 0.0;

#line 952
            }
            float _S71 = max(nearest_0, _S69);
            float found_1 = found_0 + _S70;
            float depth_2 = depth_1 + _S70 * _S69;

#line 944
            int x_1 = x_0 + int(1);

#line 944
            nearest_0 = _S71;

#line 944
            x_0 = x_1;

#line 944
            found_0 = found_1;

#line 944
            depth_1 = depth_2;

#line 944
        }

#line 942
        y_0 = y_0 + int(1);

#line 942
    }

#line 958
    float _S72 = _S61 * (depth_1 / max(found_0, 9.99999997475242708e-07) - _S63);
    if(nearest_0 > _S63)
    {

#line 959
        nearest_0 = 1.83000004291534424;

#line 959
    }
    else
    {

#line 959
        nearest_0 = 0.0;

#line 959
    }
    if(found_0 > 0.0)
    {

#line 960
        nearest_0 = clamp(_S72, 1.83000004291534424, _S58);

#line 960
    }

#line 960
    return nearest_0;
}


#line 932
float softMapEdge_1(const CySoftMap_0 thread* map_2, KernelContext_0 thread* kernelContext_12)
{

#line 932
    float2 _S73 = map_2->at_0;

#line 932
    float2 _S74 = float2(0.5) ;

#line 932
    float _S75 = map_2->widest_0;

#line 932
    float2 _S76 = float2(16.0) ;


    int2 _S77 = int2(floor((map_2->at_0 + _S74 - float2(map_2->widest_0) ) / _S76));

#line 935
    float _S78 = map_2->slope_0;
    float _S79 = 0.5 / map_2->slope_0;

#line 936
    float _S80 = map_2->reference_0;

#line 936
    float2 _S81 = map_2->lean_0;

    float _S82 = map_2->reference_0 + 8.0 * (abs(map_2->lean_0.x) + abs(map_2->lean_0.y));

#line 938
    float nearest_1 = 0.0;

#line 938
    int y_1 = int(0);

#line 938
    float found_2 = 0.0;

#line 938
    float depth_3 = 0.0;



    for(;;)
    {

#line 942
        if(y_1 < int(4))
        {
        }
        else
        {

#line 942
            break;
        }

#line 942
        int x_2 = int(0);

        for(;;)
        {

#line 944
            if(x_2 < int(4))
            {
            }
            else
            {

#line 944
                break;
            }
            int2 _S83 = _S77 + int2(x_2, y_1);
            float2 _S84 = (float2(_S83) + _S74) * _S76 - _S74 - _S73;
            float _S85 = length(max(abs(_S84) - float2(8.0) , float2(0.0) ));

#line 948
            float _S86 = softMapDepth_0(map_2, map_2->blocks_0, int(16), _S83, kernelContext_12);

#line 948
            float _S87;



            if(_S86 > (max(_S82 + dot(_S81, _S84), _S80 + _S79 * (_S85 - 1.83000004291534424))))
            {

#line 952
                _S87 = saturate((_S75 - _S85) / 16.0);

#line 952
            }
            else
            {

#line 952
                _S87 = 0.0;

#line 952
            }
            float _S88 = max(nearest_1, _S86);
            float found_3 = found_2 + _S87;
            float depth_4 = depth_3 + _S87 * _S86;

#line 944
            int x_3 = x_2 + int(1);

#line 944
            nearest_1 = _S88;

#line 944
            x_2 = x_3;

#line 944
            found_2 = found_3;

#line 944
            depth_3 = depth_4;

#line 944
        }

#line 942
        y_1 = y_1 + int(1);

#line 942
    }

#line 958
    float _S89 = _S78 * (depth_3 / max(found_2, 9.99999997475242708e-07) - _S80);
    if(nearest_1 > _S80)
    {

#line 959
        nearest_1 = 1.83000004291534424;

#line 959
    }
    else
    {

#line 959
        nearest_1 = 0.0;

#line 959
    }
    if(found_2 > 0.0)
    {

#line 960
        nearest_1 = clamp(_S89, 1.83000004291534424, _S75);

#line 960
    }

#line 960
    return nearest_1;
}


#line 1981
struct CyFrameDecalSource_0
{
    float3 acrossX_0;
    float3 acrossY_0;
};


#line 134 "src/rendering/shaders/cy/decal.slang"
float2 cyDecalWordUv_0(uint index_5, uint rows_0)
{

    return (float2(float(index_5 % 1024U), float(index_5 / 1024U)) + float2(0.5) ) / float2(1024.0, float(max(rows_0, 1U)));
}


#line 127
uint cyDecalWordFromTexel_0(float4 texel_4)
{
    uint4 _S90 = uint4(round(saturate(texel_4) * float4(255.0) ));
    return (((_S90.x) | ((_S90.y) << 8U)) | ((_S90.z) << 16U)) | ((_S90.w) << 24U);
}


#line 1987 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_0(const CyFrameDecalSource_0 thread* this_4, uint index_6, KernelContext_0 thread* kernelContext_13)
{

#line 1987
    float4 _S91 = cyMaterialSampleTextureLevel_0(kernelContext_13->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_6, kernelContext_13->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_13);


    return cyDecalWordFromTexel_0(_S91);
}


#line 119 "src/rendering/shaders/cy/decal.slang"
float3 wordFloat3_0(const CyFrameDecalSource_0 thread* source_4, uint index_7, KernelContext_0 thread* kernelContext_14)
{

#line 119
    uint _S92 = CyFrameDecalSource_word_0(source_4, index_7, kernelContext_14);

    float _S93 = (as_type<float>((_S92)));

#line 121
    uint _S94 = CyFrameDecalSource_word_0(source_4, index_7 + 1U, kernelContext_14);

#line 121
    float _S95 = (as_type<float>((_S94)));

#line 121
    uint _S96 = CyFrameDecalSource_word_0(source_4, index_7 + 2U, kernelContext_14);

#line 121
    return float3(_S93, _S95, (as_type<float>((_S96))));
}


#line 114
float wordFloat_0(const CyFrameDecalSource_0 thread* source_5, uint index_8, KernelContext_0 thread* kernelContext_15)
{

#line 114
    uint _S97 = CyFrameDecalSource_word_0(source_5, index_8, kernelContext_15);

    return (as_type<float>((_S97)));
}


#line 74 "src/rendering/shaders/cy/material.slang"
struct Surface_0
{
    float3 albedo_0;
    float3 normal_0;
    float roughness_0;
    float metallic_0;
    float3 emission_0;
    float occlusion_0;
    float opacity_0;
};


#line 765 "src/rendering/shaders/cy/frame.slang"
struct CyForwardVertex_0
{
    float4 position_0;
    float3 relativePosition_1;
    float3 normal_1;
    float2 uv_5;
    [[flat]] uint drawIndex_0;
    float2 lightmapUv_0;
};


#line 2108
float2 lightmapCoordinate_0(uint address_0, float2 uv2_0, KernelContext_0 thread* kernelContext_16)
{
    float _S98 = float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.x);

    float _S99 = float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.z);

#line 2112
    float2 _S100 = float2(float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.x / 128U)) ;

#line 2118
    return (float2(float(address_0 & 127U), float((address_0 >> 7U) & 127U)) * _S100 + float2(_S99)  + uv2_0 * (float2(float(((address_0 >> 14U) & 127U) + 1U), float(((address_0 >> 21U) & 127U) + 1U)) * _S100 - float2((2.0 * _S99)) ) + float2(0.0, float((address_0 >> 28U) - 1U) * _S98)) / float2(_S98, _S98 * float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.y));
}


#line 2195
float3 lightmapDensityHue_0(bool lightmapped_0, float2 uv_6, float3 relativePosition_2, KernelContext_0 thread* kernelContext_17)
{
    if(!lightmapped_0)
    {
        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737);
    }


    float2 _S101 = uv_6 * float2(float(kernelContext_17->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_17->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_17->cyFrameView_0->frame_0->lightmapLayout_0.y));
    float2 _S102 = dfdx(_S101);

#line 2204
    float2 _S103 = dfdy(_S101);
    float3 _S104 = dfdx(relativePosition_2);
    float3 _S105 = dfdy(relativePosition_2);

    float _S106 = clamp(log2(max(sqrt(dot(_S102, _S102) + dot(_S103, _S103)) / max(sqrt(dot(_S104, _S104) + dot(_S105, _S105)), 9.99999971718068537e-10), 9.99999971718068537e-10) / max((as_type<float>((kernelContext_17->cyFrameView_0->frame_0->lightmapDebug_0.y))), 9.99999997475242708e-07)), -1.0, 1.0);

#line 2208
    float3 _S107;
    if(_S106 < 0.0)
    {

#line 2209
        _S107 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(0.10000000149011612, 0.25, 1.0), float3(- _S106) );

#line 2209
    }
    else
    {

#line 2209
        _S107 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(1.0, 0.15000000596046448, 0.10000000149011612), float3(_S106) );

#line 2209
    }

    uint2 _S108 = uint2(floor(_S101));
    if(((_S108.x + _S108.y) & 1U) == 0U)
    {
    }
    else
    {

#line 2212
        _S107 = _S107 * float3(0.55000001192092896) ;

#line 2212
    }

#line 2212
    return _S107;
}


#line 2179
float frameExposureStops_0(KernelContext_0 thread* kernelContext_18)
{

    return kernelContext_18->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 2190
float3 lightmapDensityColour_0(bool lightmapped_1, float2 uv_7, float3 relativePosition_3, KernelContext_0 thread* kernelContext_19)
{

#line 2190
    float3 _S109 = lightmapDensityHue_0(lightmapped_1, uv_7, relativePosition_3, kernelContext_19);

#line 2190
    float _S110 = frameExposureStops_0(kernelContext_19);

    return _S109 * float3(exp2(- _S110)) ;
}


#line 2179
float frameExposureStops_1(KernelContext_0 thread* kernelContext_20)
{

    return kernelContext_20->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 2217
float3 lightmapChartColour_0(bool lightmapped_2, uint address_1, float2 uv_8, KernelContext_0 thread* kernelContext_21)
{
    if(!lightmapped_2)
    {

#line 2219
        float _S111 = frameExposureStops_1(kernelContext_21);

        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737) * float3(exp2(- _S111)) ;
    }



    float _S112 = float(((address_1 * 2654435761U) ^ (address_1 >> 15U)) >> 8U) * 3.5762786865234375e-07;
    float _S113 = fract(_S112);
    uint _S114 = uint(_S112) % 6U;
    float _S115 = 0.89999997615814209 * (1.0 - 0.64999997615814209 * (1.0 - _S113));

#line 2229
    float3 _S116 = float3(0.89999997615814209, _S115, 0.31499999761581421);

#line 2229
    float3 colour_0;
    if(_S114 == 1U)
    {

#line 2230
        colour_0 = float3(0.89999997615814209 * (1.0 - 0.64999997615814209 * _S113), 0.89999997615814209, 0.31499999761581421);

#line 2230
    }
    else
    {

#line 2230
        colour_0 = _S116;

#line 2230
    }
    if(_S114 == 2U)
    {

#line 2231
        colour_0 = float3(0.31499999761581421, 0.89999997615814209, _S115);

#line 2231
    }
    if(_S114 == 3U)
    {

#line 2232
        colour_0 = float3(0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S113), 0.89999997615814209);

#line 2232
    }
    if(_S114 == 4U)
    {

#line 2233
        colour_0 = float3(_S115, 0.31499999761581421, 0.89999997615814209);

#line 2233
    }
    if(_S114 == 5U)
    {

#line 2234
        colour_0 = float3(0.89999997615814209, 0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S113));

#line 2234
    }


    uint2 _S117 = uint2(floor(uv_8 * float2(float(kernelContext_21->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_21->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_21->cyFrameView_0->frame_0->lightmapLayout_0.y))));

#line 2237
    float _S118;
    if(((_S117.x + _S117.y) & 1U) == 0U)
    {

#line 2238
        _S118 = 1.0;

#line 2238
    }
    else
    {

#line 2238
        _S118 = 0.69999998807907104;

#line 2238
    }
    float3 _S119 = colour_0 * float3(_S118) ;

#line 2239
    float _S120 = frameExposureStops_1(kernelContext_21);

#line 2239
    return _S119 * float3(exp2(- _S120)) ;
}


#line 75 "src/rendering/shaders/cy/decal.slang"
struct CyDecalReceiver_0
{
    float3 relativePosition_4;
    float3 geometricNormal_0;
    float eyeDistance_0;
    uint channels_0;
};


#line 89
struct CyDecalSurface_0
{
    float3 albedo_1;
    float roughness_1;
    float metallic_1;
    float3 emission_1;
    float3 normal_2;
};


#line 141
uint cyDecalCount_0(const CyFrameDecalSource_0 thread* source_6, KernelContext_0 thread* kernelContext_22)
{

#line 141
    uint _S121 = CyFrameDecalSource_word_0(source_6, 0U, kernelContext_22);

#line 141
    uint _S122;

    if(_S121 == 1129923651U)
    {

#line 143
        uint _S123 = CyFrameDecalSource_word_0(source_6, 2U, kernelContext_22);

#line 143
        _S122 = _S123;

#line 143
    }
    else
    {

#line 143
        _S122 = 0U;

#line 143
    }

#line 143
    return _S122;
}


#line 1987 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_1(const CyFrameDecalSource_0 thread* this_5, uint index_9, KernelContext_0 thread* kernelContext_23)
{

#line 1987
    float4 _S124 = cyMaterialSampleTextureLevel_0(kernelContext_23->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_9, kernelContext_23->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_23);


    return cyDecalWordFromTexel_0(_S124);
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{

    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_0(const ClusterGrid_0 thread* grid_1, uint2 pixel_0, uint2 renderExtent_0, float viewDepth_1)
{
    uint2 _S125 = grid_1->dimensions_0.xy;
    uint2 _S126 = min(uint2(float2(pixel_0) / float2(renderExtent_0) * float2(_S125)), _S125 - uint2(1U) );

#line 31
    uint _S127 = clusterSliceOf_0(grid_1, viewDepth_1);

#line 31
    return uint3(_S126, _S127);
}



uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_2, uint3 coord_0)
{
    return coord_0.x + grid_2->dimensions_0.x * (coord_0.y + grid_2->dimensions_0.y * coord_0.z);
}


#line 323 "src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(const CyFrameDecalSource_0 thread* source_7, float3 relativePosition_5, float2 pixel_1, KernelContext_0 thread* kernelContext_24)
{

#line 323
    uint _S128 = CyFrameDecalSource_word_1(source_7, 5U, kernelContext_24);

    if(_S128 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

#line 329
    uint _S129 = CyFrameDecalSource_word_1(source_7, 8U, kernelContext_24);

#line 329
    uint _S130 = CyFrameDecalSource_word_1(source_7, 9U, kernelContext_24);

#line 329
    uint _S131 = CyFrameDecalSource_word_1(source_7, 10U, kernelContext_24);
    (&grid_3)->dimensions_0 = uint3(_S129, _S130, _S131);

#line 330
    uint _S132 = CyFrameDecalSource_word_1(source_7, 11U, kernelContext_24);
    (&grid_3)->maxLightsPerCluster_0 = _S132;

#line 331
)cy_msl",
    R"cy_msl(    float _S133 = wordFloat_0(source_7, 12U, kernelContext_24);
    (&grid_3)->sliceScale_0 = _S133;

#line 332
    float _S134 = wordFloat_0(source_7, 13U, kernelContext_24);
    (&grid_3)->sliceBias_0 = _S134;

#line 333
    float _S135 = wordFloat_0(source_7, 14U, kernelContext_24);
    (&grid_3)->nearPlane_0 = _S135;

#line 334
    float _S136 = wordFloat_0(source_7, 15U, kernelContext_24);
    (&grid_3)->farPlane_0 = _S136;
    if(_S131 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 338
    uint _S137 = CyFrameDecalSource_word_1(source_7, 16U, kernelContext_24);

#line 338
    uint _S138 = CyFrameDecalSource_word_1(source_7, 17U, kernelContext_24);

    uint2 _S139 = uint2(_S137, _S138);

#line 340
    float3 _S140 = wordFloat3_0(source_7, 18U, kernelContext_24);

#line 340
    float _S141 = wordFloat_0(source_7, 21U, kernelContext_24);
    float4 _S142 = float4(_S140, _S141);
    float _S143 = dot(_S142.xyz, relativePosition_5) + _S142.w;
    uint2 _S144 = uint2(pixel_1);

#line 343
    thread ClusterGrid_0 _S145 = grid_3;

#line 343
    uint3 _S146 = clusterCoordOf_0(&_S145, _S144, _S139, _S143);

#line 343
    thread ClusterGrid_0 _S147 = grid_3;

#line 343
    uint _S148 = clusterIndexOf_0(&_S147, _S146);

#line 343
    uint _S149 = CyFrameDecalSource_word_1(source_7, 6U, kernelContext_24);

    uint _S150 = _S149 + _S148 * 2U;

#line 345
    uint _S151 = CyFrameDecalSource_word_1(source_7, _S150, kernelContext_24);

#line 345
    uint _S152 = CyFrameDecalSource_word_1(source_7, _S150 + 1U, kernelContext_24);
    return uint2(_S151, _S152);
}


#line 532 "src/rendering/shaders/cy/frame.slang"
float viewDepthOf_0(float3 relative_0, KernelContext_0 thread* kernelContext_25)
{



    return - dot(kernelContext_25->cyFrameView_0->frame_0->relativeToViewRow2_0, float4(relative_0, 1.0));
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_1(const ClusterGrid_0 constant* grid_4, float viewDepth_2)
{

    return uint(clamp(log2(max(viewDepth_2, grid_4->nearPlane_0)) * grid_4->sliceScale_0 + grid_4->sliceBias_0, 0.0, float(grid_4->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_1(const ClusterGrid_0 constant* grid_5, uint2 pixel_2, uint2 renderExtent_1, float viewDepth_3)
{
    uint2 _S153 = grid_5->dimensions_0.xy;
    uint2 _S154 = min(uint2(float2(pixel_2) / float2(renderExtent_1) * float2(_S153)), _S153 - uint2(1U) );

#line 31
    uint _S155 = clusterSliceOf_1(grid_5, viewDepth_3);

#line 31
    return uint3(_S154, _S155);
}



uint clusterIndexOf_1(const ClusterGrid_0 constant* grid_6, uint3 coord_1)
{
    return coord_1.x + grid_6->dimensions_0.x * (coord_1.y + grid_6->dimensions_0.y * coord_1.z);
}


#line 351 "src/rendering/shaders/cy/decal.slang"
uint cyDecalTableListEntry_0(const CyFrameDecalSource_0 thread* source_8, uint index_10, KernelContext_0 thread* kernelContext_26)
{

#line 351
    uint _S156 = CyFrameDecalSource_word_0(source_8, index_10, kernelContext_26);

    return _S156;
}


#line 198
float cyDecalAngleFade_0(float cosine_1, float limit_0)
{

#line 198
    bool _S157;

    if(cosine_1 <= 0.0)
    {

#line 200
        _S157 = true;

#line 200
    }
    else
    {

#line 200
        _S157 = cosine_1 <= limit_0;

#line 200
    }

#line 200
    if(_S157)
    {
        return 0.0;
    }
    float _S158 = (cosine_1 - limit_0) / max(1.0 - limit_0, 0.00009999999747379);
    return _S158 * _S158 * (3.0 - 2.0 * _S158);
}


float cyDecalDistanceFade_0(float metres_0, float start_0, float end_0)
{
    float _S159 = max(end_0, start_0 + 0.00009999999747379);
    if(metres_0 <= start_0)
    {
        return 1.0;
    }
    if(metres_0 >= _S159)
    {
        return 0.0;
    }
    float _S160 = 1.0 - (metres_0 - start_0) / (_S159 - start_0);
    return _S160 * _S160 * (3.0 - 2.0 * _S160);
}


#line 481 "src/rendering/shaders/cy/frame.slang"
float2 cyMaterialTextureSize_0(uint bindlessIndex_2, KernelContext_0 thread* kernelContext_27)
{

#line 481
    texture2d<float, access::sample> _S161 = kernelContext_27->cyFrameGlobals_0->textures_0[bindlessIndex_2];

    thread uint width_1;
    thread uint height_1;
    (*((&width_1)) = (_S161).get_width(0)),(*((&height_1)) = (_S161).get_height(0));
    return float2(float(width_1), float(height_1));
}


#line 469
float4 cyMaterialSampleTextureGrad_0(uint bindlessIndex_3, float2 uv_9, float2 uvDdx_0, float2 uvDdy_0, KernelContext_0 thread* kernelContext_28)
{
    return ((kernelContext_28->cyFrameGlobals_0->textures_0[bindlessIndex_3]).sample((kernelContext_28->cyFrameGlobals_0->sampler_0), (uv_9), gradient2d((uvDdx_0), (uvDdy_0))));
}


#line 1996
float4 CyFrameDecalSource_image_0(const CyFrameDecalSource_0 thread* this_6, uint slot_4, float2 uv_10, float3 axisX_0, float3 axisY_0, KernelContext_0 thread* kernelContext_29)
{

#line 1996
    float2 _S162 = float2(0.5) ;

    float2 _S163 = float2(dot(this_6->acrossX_0, axisX_0), dot(this_6->acrossX_0, axisY_0)) * _S162;
    float2 _S164 = float2(dot(this_6->acrossY_0, axisX_0), dot(this_6->acrossY_0, axisY_0)) * _S162;

    float2 _S165 = max(abs(_S163), abs(_S164));

#line 2001
    float2 _S166 = cyMaterialTextureSize_0(slot_4, kernelContext_29);
    float2 _S167 = min(max(_S165, _S162 / _S166), float2(0.5) );

#line 2002
    float4 _S168 = cyMaterialSampleTextureGrad_0(slot_4, clamp(uv_10, _S167, float2(1.0)  - _S167), _S163, _S164, kernelContext_29);

    return _S168;
}


#line 464
float4 cyMaterialSampleTextureLevel_1(uint bindlessIndex_4, float2 uv_11, float level_1, KernelContext_0 thread* kernelContext_30)
{
    return ((kernelContext_30->cyFrameGlobals_0->textures_0[bindlessIndex_4]).sample((kernelContext_30->cyFrameGlobals_0->sampler_0), (uv_11), level((level_1))));
}


#line 1992
float CyFrameDecalSource_mask_0(const CyFrameDecalSource_0 thread* this_7, uint slot_5, float2 uv_12, KernelContext_0 thread* kernelContext_31)
{

#line 1992
    float4 _S169 = cyMaterialSampleTextureLevel_1(slot_5, uv_12, 0.0, kernelContext_31);

    return _S169.w;
}


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S170 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_0 = _S170;
    v_0.x = v_0.x + _S170.y * _S170.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    uint3 _S171 = v_0 ^ (v_0 >> (uint3(16U) ));

#line 21
    v_0 = _S171;
    v_0.x = v_0.x + _S171.y * _S171.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    return v_0;
}


#line 36
float valueNoise_0(float3 position_1)
{
    float3 _S172 = floor(position_1);
    float3 _S173 = position_1 - _S172;
    float3 _S174 = _S173 * _S173 * (float3(3.0)  - float3(2.0)  * _S173);
    uint3 _S175 = uint3(int3(_S172) + int3(int(1024)) );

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
        uint3 _S176 = uint3(corner_1 & 1U, (corner_1 >> 1U) & 1U, (corner_1 >> 2U) & 1U);

        float3 _S177 = mix(float3(1.0)  - _S174, _S174, float3(_S176));
        float result_3 = result_2 + float((hashPcg3d_0(_S175 + _S176).x) >> 8U) * 5.9604644775390625e-08 * _S177.x * _S177.y * _S177.z;

#line 44
        corner_1 = corner_1 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 153 "src/rendering/shaders/cy/decal.slang"
float decalFbm_0(float2 uv_13, float frequency_0, uint seed_0)
{
    float _S178 = float(seed_0 % 4096U) * 1.61800003051757812;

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
        float sum_1 = sum_0 + valueNoise_0(float3(uv_13 * float2(scale_0) , _S178)) * amplitude_0;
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
float cyDecalShapeCoverage_0(uint shape_2, float2 uv_14, float a_1, float b_1, uint seed_1)
{
    float _S179 = length(uv_14 - float2(0.5) ) * 2.0;
    if(shape_2 == 1U)
    {

        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S179 + (decalFbm_0(uv_14, a_1, seed_1) - 0.5) * b_1);
    }
    if(shape_2 == 2U)
    {

        return 1.0 - smoothstep(b_1 * 0.69999998807907104, b_1, abs(_S179 - a_1));
    }
    if(shape_2 == 3U)
    {

        return smoothstep(b_1, b_1 + 0.11999999731779099, decalFbm_0(uv_14, a_1, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S179));
    }
    return 1.0;
}


#line 226
void cyApplyDecal_0(const CyFrameDecalSource_0 thread* source_9, uint rank_0, const CyDecalReceiver_0 thread* receiver_2, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_32)
{

#line 227
    uint _S180 = CyFrameDecalSource_word_1(source_9, 4U, kernelContext_32);

    uint _S181 = _S180 + rank_0 * 36U;

#line 229
    uint _S182 = CyFrameDecalSource_word_1(source_9, _S181 + 28U, kernelContext_32);
    if((_S182 & (receiver_2->channels_0)) == 0U)
    {
        return;
    }

#line 232
    float3 _S183 = wordFloat3_0(source_9, _S181 + 4U, kernelContext_32);

#line 232
    float3 _S184 = wordFloat3_0(source_9, _S181 + 8U, kernelContext_32);

#line 232
    float3 _S185 = wordFloat3_0(source_9, _S181 + 12U, kernelContext_32);

#line 232
    float3 _S186 = receiver_2->relativePosition_4;

#line 232
    float3 _S187 = wordFloat3_0(source_9, _S181, kernelContext_32);

#line 237
    float3 _S188 = _S186 - _S187;
    float _S189 = dot(_S188, _S183);

#line 238
    float _S190 = dot(_S188, _S184);

#line 238
    float _S191 = dot(_S188, _S185);


    if(any((abs(float3(_S189, _S190, _S191))) > (float3(1.0) )))
    {
        return;
    }



    float _S192 = dot(receiver_2->geometricNormal_0, normalize(_S185));

#line 248
    float _S193 = wordFloat_0(source_9, _S181 + 3U, kernelContext_32);

#line 248
    float weight_0 = cyDecalAngleFade_0(_S192, _S193);

#line 248
    float _S194 = receiver_2->eyeDistance_0;

#line 248
    float _S195 = wordFloat_0(source_9, _S181 + 24U, kernelContext_32);

#line 248
    float _S196 = wordFloat_0(source_9, _S181 + 25U, kernelContext_32);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S194, _S195, _S196);

#line 249
    float _S197 = wordFloat_0(source_9, _S181 + 34U, kernelContext_32);

#line 249
    float weight_2;


    if(_S197 > 0.0)
    {

#line 252
        weight_2 = weight_1 * (1.0 - smoothstep(1.0 - _S197, 1.0, abs(_S191)));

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
    float2 _S198 = float2(0.5) ;


    float2 _S199 = float2(_S189, _S190) * _S198 + _S198;

#line 261
    uint _S200 = CyFrameDecalSource_word_1(source_9, _S181 + 29U, kernelContext_32);

#line 261
    float _S201 = wordFloat_0(source_9, _S181 + 30U, kernelContext_32);

#line 261
    float _S202 = wordFloat_0(source_9, _S181 + 31U, kernelContext_32);

#line 261
    uint _S203 = CyFrameDecalSource_word_1(source_9, _S181 + 35U, kernelContext_32);

#line 261
    uint _S204 = CyFrameDecalSource_word_1(source_9, _S181 + 32U, kernelContext_32);

#line 267
    thread float4 painted_0 = float4(1.0) ;
    if(_S204 != 4294967295U)
    {
        if((_S204 & 2147483648U) != 0U)
        {

#line 270
            float4 _S205 = CyFrameDecalSource_image_0(source_9, _S204 & 2147483647U, _S199, _S183, _S184, kernelContext_32);

            painted_0 = _S205;

#line 270
        }
        else
        {

#line 270
            float _S206 = CyFrameDecalSource_mask_0(source_9, _S204, _S199, kernelContext_32);

#line 276
            painted_0.w = _S206;

#line 270
        }

#line 268
    }

#line 280
    float _S207 = weight_2 * (cyDecalShapeCoverage_0(_S200, _S199, _S201, _S202, _S203) * painted_0.w);
    if(_S207 <= 0.0)
    {
        return;
    }

#line 283
    float3 _S208 = wordFloat3_0(source_9, _S181 + 16U, kernelContext_32);


    float3 _S209 = _S208 * painted_0.xyz;

#line 286
    float3 _S210 = wordFloat3_0(source_9, _S181 + 20U, kernelContext_32);

    float3 _S211 = surface_1->albedo_1;

#line 288
    float _S212 = wordFloat_0(source_9, _S181 + 7U, kernelContext_32);

#line 288
    surface_1->albedo_1 = mix(_S211, _S209, float3((_S207 * _S212)) );
    float _S213 = surface_1->roughness_1;

#line 289
    float _S214 = wordFloat_0(source_9, _S181 + 19U, kernelContext_32);

#line 289
    float _S215 = wordFloat_0(source_9, _S181 + 11U, kernelContext_32);

#line 289
    surface_1->roughness_1 = mix(_S213, _S214, _S207 * _S215);

    float _S216 = surface_1->metallic_1;

#line 291
    float _S217 = wordFloat_0(source_9, _S181 + 23U, kernelContext_32);

#line 291
    float _S218 = wordFloat_0(source_9, _S181 + 26U, kernelContext_32);

#line 291
    surface_1->metallic_1 = mix(_S216, _S217, _S207 * _S218);

    float3 _S219 = surface_1->emission_1;

#line 293
    float _S220 = wordFloat_0(source_9, _S181 + 27U, kernelContext_32);

#line 293
    surface_1->emission_1 = mix(_S219, _S210, float3((_S207 * _S220)) );

#line 293
    float _S221 = wordFloat_0(source_9, _S181 + 33U, kernelContext_32);

#line 293
    float _S222 = wordFloat_0(source_9, _S181 + 15U, kernelContext_32);

#line 301
    float _S223 = _S221 * _S222 * weight_2;
    if(_S223 > 0.0)
    {

        float2 _S224 = float2(0.00390625, 0.0);

        float2 _S225 = float2(0.0, 0.00390625);



        float3 _S226 = float3(_S223)  * (float3(((cyDecalShapeCoverage_0(_S200, _S199 + _S224, _S201, _S202, _S203) - cyDecalShapeCoverage_0(_S200, _S199 - _S224, _S201, _S202, _S203)) / 0.0078125 * (length(_S183) * 0.5)))  * normalize(_S183) + float3(((cyDecalShapeCoverage_0(_S200, _S199 + _S225, _S201, _S202, _S203) - cyDecalShapeCoverage_0(_S200, _S199 - _S225, _S201, _S202, _S203)) / 0.0078125 * (length(_S184) * 0.5)))  * normalize(_S184));


        surface_1->normal_2 = normalize(surface_1->normal_2 - (_S226 - surface_1->normal_2 * float3(dot(surface_1->normal_2, _S226)) ));

#line 302
    }

#line 316
    return;
}


#line 2010 "src/rendering/shaders/cy/frame.slang"
void applyFrameDecals_0(Surface_0 thread* surface_2, float3 thread* normal_3, float3 relativePosition_6, float2 fragmentCentre_0, uint receiverChannels_0, KernelContext_0 thread* kernelContext_33)
{

    thread CyFrameDecalSource_0 source_10;
    (&source_10)->acrossX_0 = dfdx(relativePosition_6);
    (&source_10)->acrossY_0 = dfdy(relativePosition_6);
    thread CyDecalReceiver_0 receiver_3;
    (&receiver_3)->relativePosition_4 = relativePosition_6;
    (&receiver_3)->geometricNormal_0 = *normal_3;
    (&receiver_3)->eyeDistance_0 = length(relativePosition_6);
    (&receiver_3)->channels_0 = receiverChannels_0;
    thread CyDecalSurface_0 decalled_0;
    (&decalled_0)->albedo_1 = surface_2->albedo_0;
    (&decalled_0)->roughness_1 = surface_2->roughness_0;
    (&decalled_0)->metallic_1 = surface_2->metallic_0;
    (&decalled_0)->emission_1 = surface_2->emission_0;
    (&decalled_0)->normal_2 = *normal_3;

#line 2031
    uint _S227 = kernelContext_33->cyFrameView_0->frame_0->decalControl_0.z;

#line 2031
    thread CyFrameDecalSource_0 _S228 = source_10;

#line 2031
    uint _S229 = cyDecalCount_0(&_S228, kernelContext_33);


    uint2 _S230 = uint2(0U, _S229);

#line 2034
    uint2 list_0;

#line 2034
    uint mode_0;
    if((_S227 & 2U) != 0U)
    {

#line 2035
        list_0 = _S230;

#line 2035
        mode_0 = 0U;

#line 2035
    }
    else
    {

        if((_S227 & 1U) != 0U)
        {

            if(_S229 != 0U)
            {

#line 2042
)cy_msl",
    R"cy_msl(                thread CyFrameDecalSource_0 _S231 = source_10;

#line 2042
                uint2 _S232 = cyDecalTableList_0(&_S231, relativePosition_6, fragmentCentre_0, kernelContext_33);

#line 2042
                list_0 = _S232;

#line 2042
            }
            else
            {

#line 2042
                list_0 = uint2(0U) ;

#line 2042
            }

#line 2042
            mode_0 = 1U;

#line 2039
        }
        else
        {

#line 2039
            bool _S233;

#line 2044
            if((kernelContext_33->cyFrameView_0->frame_0->counts_0.w) != 0U)
            {

#line 2044
                _S233 = ((&kernelContext_33->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) != 0U;

#line 2044
            }
            else
            {

#line 2044
                _S233 = false;

#line 2044
            }

#line 2044
            if(_S233)
            {
                uint2 _S234 = uint2(kernelContext_33->cyFrameView_0->frame_0->extentAndInverse_0.xy);
                uint2 _S235 = uint2(fragmentCentre_0);

#line 2047
                float _S236 = viewDepthOf_0(relativePosition_6, kernelContext_33);

#line 2047
                uint3 _S237 = clusterCoordOf_1(&kernelContext_33->cyFrameView_0->frame_0->clusterGrid_0, _S235, _S234, _S236);

#line 2047
                uint _S238 = clusterIndexOf_1(&kernelContext_33->cyFrameView_0->frame_0->clusterGrid_0, _S237);

#line 2047
                list_0 = kernelContext_33->cyFrameView_0->clusterHeaders_0[_S238 * kernelContext_33->cyFrameView_0->frame_0->counts_0.z + 1U];

#line 2047
                mode_0 = 2U;

#line 2044
            }
            else
            {

#line 2044
                list_0 = _S230;

#line 2044
                mode_0 = 0U;

#line 2044
            }

#line 2039
        }

#line 2035
    }

#line 2035
    uint slot_6 = 0U;

#line 2055
    for(;;)
    {

#line 2055
        if(slot_6 < (list_0.y))
        {
        }
        else
        {

#line 2055
            break;
        }

#line 2055
        uint rank_1;


        if(mode_0 == 1U)
        {
            uint _S239 = list_0.x + slot_6;

#line 2060
            thread CyFrameDecalSource_0 _S240 = source_10;

#line 2060
            uint _S241 = cyDecalTableListEntry_0(&_S240, _S239, kernelContext_33);

#line 2060
            rank_1 = _S241;

#line 2058
        }
        else
        {

            if(mode_0 == 2U)
            {

#line 2062
                rank_1 = kernelContext_33->cyFrameView_0->clusterIndices_0[list_0.x + slot_6];

#line 2062
            }
            else
            {

#line 2062
                rank_1 = slot_6;

#line 2062
            }

#line 2058
        }

#line 2066
        if(rank_1 < _S229)
        {

#line 2066
            thread CyFrameDecalSource_0 _S242 = source_10;

#line 2066
            thread CyDecalReceiver_0 _S243 = receiver_3;

#line 2066
            cyApplyDecal_0(&_S242, rank_1, &_S243, &decalled_0, kernelContext_33);

#line 2066
        }

#line 2055
        slot_6 = slot_6 + 1U;

#line 2055
    }

#line 2072
    surface_2->albedo_0 = (&decalled_0)->albedo_1;
    surface_2->roughness_0 = clamp((&decalled_0)->roughness_1, 0.01999999955296516, 1.0);
    surface_2->metallic_0 = saturate((&decalled_0)->metallic_1);
    surface_2->emission_0 = (&decalled_0)->emission_1;
    *normal_3 = (&decalled_0)->normal_2;
    return;
}


#line 1454
struct CyBakedLights_0
{
    bool active_0;
    float4 mask_0;
};


#line 459
float4 cyMaterialSampleTexture_0(uint bindlessIndex_5, float2 uv_15, KernelContext_0 thread* kernelContext_34)
{
    return ((kernelContext_34->cyFrameGlobals_0->textures_0[bindlessIndex_5]).sample((kernelContext_34->cyFrameGlobals_0->sampler_0), (uv_15)));
}


#line 2151
CyBakedLights_0 bakedLightsOf_0(bool lightmapped_3, float2 uv_16, KernelContext_0 thread* kernelContext_35)
{
    thread CyBakedLights_0 baked_0;
    (&baked_0)->active_0 = lightmapped_3;
    (&baked_0)->mask_0 = float4(1.0) ;

#line 2155
    bool _S244;
    if(lightmapped_3)
    {

#line 2156
        _S244 = (kernelContext_35->cyFrameView_0->frame_0->lightmapLayout_0.w) != 4294967295U;

#line 2156
    }
    else
    {

#line 2156
        _S244 = false;

#line 2156
    }

#line 2156
    if(_S244)
    {

#line 2156
        float4 _S245 = cyMaterialSampleTexture_0(kernelContext_35->cyFrameView_0->frame_0->lightmapLayout_0.w, uv_16, kernelContext_35);

        (&baked_0)->mask_0 = _S245;

#line 2156
    }



    return baked_0;
}


#line 501
float4 transformToClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_36)
{
    float4 _S246 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_36->cyFrameView_0->frame_0->relativeToClipRow0_0, _S246), dot(kernelContext_36->cyFrameView_0->frame_0->relativeToClipRow1_0, _S246), dot(kernelContext_36->cyFrameView_0->frame_0->relativeToClipRow2_0, _S246), dot(kernelContext_36->cyFrameView_0->frame_0->relativeToClipRow3_0, _S246));
}


#line 1651
float2 frameClusterPixel_0(uint instanceFlags_0, float3 relativePosition_7, float2 fragmentCentre_1, KernelContext_0 thread* kernelContext_37)
{
    if((instanceFlags_0 & 256U) == 0U)
    {
        return fragmentCentre_1;
    }

#line 1655
    float4 _S247 = transformToClip_0(relativePosition_7, kernelContext_37);


    float _S248 = _S247.w;

#line 1658
    bool _S249;

#line 1658
    if(_S248 <= 0.0)
    {

#line 1658
        _S249 = true;

#line 1658
    }
    else
    {

#line 1658
        float _S250 = viewDepthOf_0(relativePosition_7, kernelContext_37);

#line 1658
        _S249 = _S250 < ((&kernelContext_37->cyFrameView_0->frame_0->clusterGrid_0)->nearPlane_0);

#line 1658
    }

#line 1658
    if(_S249)
    {
        return float2(-1.0, -1.0);
    }
    float2 _S251 = _S247.xy / float2(_S248) ;
    float _S252 = _S251.x;

#line 1663
    if((abs(_S252)) > 1.0)
    {

#line 1663
        _S249 = true;

#line 1663
    }
    else
    {

#line 1663
        _S249 = (abs(_S251.y)) > 1.0;

#line 1663
    }

#line 1663
    if(_S249)
    {
        return float2(-1.0, -1.0);
    }
    return float2(_S252 * 0.5 + 0.5, 0.5 - _S251.y * 0.5) * kernelContext_37->cyFrameView_0->frame_0->extentAndInverse_0.xy;
}


#line 1293
struct CySpotReceiver_0
{
    bool active_1;
    float3 plane_0;
    float3 normal_4;
};


#line 860
bool cySizedLights_0()
{



    return true;
}


#line 1272
float3 receiverPlane_0(float3 relativePosition_8, float3 fallback_0)
{
    float3 _S253 = cross(dfdx(relativePosition_8), dfdy(relativePosition_8));
    float _S254 = dot(_S253, _S253);

#line 1275
    float3 _S255;
    if(_S254 > 0.0)
    {

#line 1276
        _S255 = _S253 * float3(rsqrt(_S254)) ;

#line 1276
    }
    else
    {

#line 1276
        _S255 = fallback_0;

#line 1276
    }

#line 1276
    return _S255;
}


#line 1478
CySpotReceiver_0 spotReceiverOf_0(uint instanceFlags_1, float3 relativePosition_9, float3 normal_5, KernelContext_0 thread* kernelContext_38)
{
    thread CySpotReceiver_0 receiver_4;

#line 1480
    bool _S256;
    if((kernelContext_38->cyFrameView_0->frame_0->spotShadowControl_0.y) != 0U)
    {

#line 1481
        _S256 = true;

#line 1481
    }
    else
    {

#line 1482
        if(cySizedLights_0())
        {

#line 1482
            _S256 = (kernelContext_38->cyFrameView_0->frame_0->lampShadowControl_0.y) != 0U;

#line 1482
        }
        else
        {

#line 1482
            _S256 = false;

#line 1482
        }

#line 1481
    }
    if(_S256)
    {

#line 1482
        _S256 = (instanceFlags_1 & 8U) != 0U;

#line 1482
    }
    else
    {

#line 1482
        _S256 = false;

#line 1482
    }

#line 1481
    (&receiver_4)->active_1 = _S256;


    (&receiver_4)->plane_0 = normal_5;
    (&receiver_4)->normal_4 = normal_5;
    if(_S256)
    {
        (&receiver_4)->plane_0 = receiverPlane_0(relativePosition_9, normal_5);

#line 1486
    }



    return receiver_4;
}


#line 52 "src/rendering/shaders/cy/light.slang"
struct LightSample_0
{
    float3 direction_1;
    float3 illuminance_0;
    float attenuation_0;
};



float distanceAttenuation_0(float distanceSquared_0, float range_1)
{
    float _S257 = distanceSquared_0 / max(range_1 * range_1, 9.99999997475242708e-07);
    float _S258 = saturate(1.0 - _S257 * _S257);
    return _S258 * _S258 / max(distanceSquared_0, 0.00009999999747379);
}

LightSample_0 evaluateLight_0(const Light_0 thread* light_0, float3 surfaceRelativeToCamera_0)
{
    thread LightSample_0 result_4;

#line 70
    uint _S259 = light_0->kind_0;
    if((light_0->kind_0) == 0U)
    {
        (&result_4)->direction_1 = - light_0->direction_0;
        (&result_4)->attenuation_0 = 1.0;
        (&result_4)->illuminance_0 = light_0->color_0 * float3(light_0->intensity_0) ;
        return result_4;
    }

    float3 _S260 = light_0->positionRelativeToCamera_0 - surfaceRelativeToCamera_0;
    float _S261 = dot(_S260, _S260);
    (&result_4)->direction_1 = _S260 * float3(rsqrt(max(_S261, 9.99999993922529029e-09))) ;
    (&result_4)->attenuation_0 = distanceAttenuation_0(_S261, light_0->range_0);

    if(_S259 == 2U)
    {

        float _S262 = saturate(dot(- (&result_4)->direction_1, light_0->direction_0) * light_0->spotScaleBias_0.x + light_0->spotScaleBias_0.y);
        (&result_4)->attenuation_0 = (&result_4)->attenuation_0 * (_S262 * _S262);

#line 84
    }
    else
    {



        if(_S259 == 3U)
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


#line 1044 "src/rendering/shaders/cy/frame.slang"
struct CySunMaps_0
{
    uint count_3;
    uint index_11;
    float next_0;
};


CySunMaps_0 cySunShadowMaps_0(float3 relativePosition_10, KernelContext_0 thread* kernelContext_39)
{
    thread CySunMaps_0 maps_0;
    uint _S263 = min((kernelContext_39->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U);

#line 1055
    (&maps_0)->count_3 = _S263;
    (&maps_0)->index_11 = _S263;
    (&maps_0)->next_0 = 0.0;
    float _S264 = length(relativePosition_10);

#line 1058
    uint candidate_0 = 0U;
    for(;;)
    {

#line 1059
        if(candidate_0 < ((&maps_0)->count_3))
        {
        }
        else
        {

#line 1059
            break;
        }
        float _S265 = kernelContext_39->cyFrameView_0->frame_0->sunCascades_0[candidate_0].w;
        if(_S264 < _S265)
        {
            float _S266 = max(_S265 * kernelContext_39->cyFrameView_0->frame_0->sunCascadeBlend_0.x, 0.00100000004749745);
            (&maps_0)->next_0 = saturate((_S264 - (_S265 - _S266)) / _S266);
            if((candidate_0 + 1U) == ((&maps_0)->count_3))
            {
                (&maps_0)->next_0 = 1.0 - (1.0 - (&maps_0)->next_0) * kernelContext_39->cyFrameView_0->frame_0->sunCascadeBlend_0.y;

#line 1066
            }



            (&maps_0)->index_11 = candidate_0;
            break;
        }

#line 1059
        candidate_0 = candidate_0 + 1U;

#line 1059
    }

#line 1074
    return maps_0;
}


struct CySunPlace_0
{
    float2 texel_5;
    float reference_1;
    float texelDepth_0;
    int2 corner_2;
    int side_1;
    bool inside_0;
};




CySunPlace_0 cySunPlace_0(uint map_3, float3 relativePosition_11, KernelContext_0 thread* kernelContext_40)
{
    float4 _S267 = float4(relativePosition_11, 1.0);
    float2 at_1 = float2(dot(kernelContext_40->cyFrameView_0->frame_0->shadowToClipRow0_0, _S267), dot(kernelContext_40->cyFrameView_0->frame_0->shadowToClipRow1_0, _S267));
    thread CySunPlace_0 place_0;
    uint _S268 = kernelContext_40->cyFrameView_0->frame_0->sunCascadeControl_0.y;
    uint side_2 = kernelContext_40->cyFrameView_0->frame_0->shadowControl_0.z;

    float _S269 = 0.5 / float(max(side_2, 1U));

#line 1099
    uint corner_3;

#line 1099
    uint side_3;

#line 1099
    float texelDepth_1;

#line 1099
    float2 at_2;
    if(map_3 < (min((kernelContext_40->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U)))
    {

        float _S270 = kernelContext_40->cyFrameView_0->frame_0->sunCascades_0[map_3].x;

#line 1103
        float2 _S271 = at_1 * float2(_S270)  + kernelContext_40->cyFrameView_0->frame_0->sunCascades_0[map_3].yz;

        uint side_4 = kernelContext_40->cyFrameView_0->frame_0->sunCascadeControl_0.z;
        float _S272 = 0.5 / (_S270 * float(max(side_4, 1U)));

#line 1106
        corner_3 = kernelContext_40->cyFrameView_0->frame_0->sunCascadeCorners_0[map_3];

#line 1106
        side_3 = side_4;

#line 1106
        texelDepth_1 = _S272;

#line 1106
        at_2 = _S271;

#line 1100
    }
    else
    {

#line 1100
        corner_3 = _S268;

#line 1100
        side_3 = side_2;

#line 1100
        texelDepth_1 = _S269;

#line 1100
        at_2 = at_1;

#line 1100
    }

#line 1108
    (&place_0)->corner_2 = int2(int(corner_3 & 65535U), int(corner_3 >> 16U));
    (&place_0)->side_1 = int(side_3);
    (&place_0)->texelDepth_0 = texelDepth_1;
    (&place_0)->inside_0 = all((abs(at_2)) <= (float2(1.0) ));

#line 1111
    float2 _S273 = float2(0.5) ;
    (&place_0)->texel_5 = (float2(at_2.x, - at_2.y) * _S273 + _S273) * float2(float(side_3))  - _S273;
    (&place_0)->reference_1 = dot(kernelContext_40->cyFrameView_0->frame_0->shadowToClipRow2_0, _S267) + 2.0 * texelDepth_1;
    return place_0;
}


#line 966
float softMapTent_0(const CySoftMap_0 thread* map_4, KernelContext_0 thread* kernelContext_41)
{
    float2 _S274 = floor(map_4->at_0);
    float2 _S275 = map_4->at_0 - _S274;
    float _S276 = _S275.x;

#line 970
    float4 _S277 = float4(3.0) ;

#line 970
    float4 _S278 = float4(1.0 - _S276, 1.0, 1.0, _S276) / _S277;
    float _S279 = _S275.y;

#line 971
    float4 _S280 = float4(1.0 - _S279, 1.0, 1.0, _S279) / _S277;

#line 971
    int y_2 = int(0);

#line 971
    float visible_0 = 0.0;

    for(;;)
    {

#line 973
        if(y_2 < int(4))
        {
        }
        else
        {

#line 973
            break;
        }

#line 973
        int x_4 = int(0);

        for(;;)
        {

#line 975
            if(x_4 < int(4))
            {
            }
            else
            {

#line 975
                break;
            }
            int _S281 = x_4 - int(1);

#line 977
            int _S282 = y_2 - int(1);

#line 977
            float _S283 = softMapDepth_0(map_4, map_4->slot_2, int(1), int2(_S274) + int2(_S281, _S282), kernelContext_41);
            float2 _S284 = abs(float2(float(_S281), float(_S282)) - _S275);

#line 978
            float _S285;

            if((map_4->reference_0 + map_4->step_0 * max(_S284.x, _S284.y)) >= _S283)
            {

#line 980
                _S285 = _S278[x_4] * _S280[y_2];

#line 980
            }
            else
            {

#line 980
                _S285 = 0.0;

#line 980
            }

#line 980
            float visible_1 = visible_0 + _S285;

#line 975
            x_4 = x_4 + int(1);

#line 975
            visible_0 = visible_1;

#line 975
        }

#line 973
        y_2 = y_2 + int(1);

#line 973
    }

#line 983
    return visible_0;
}


#line 992
float softMapDisc_0(const CySoftMap_0 thread* map_5, float radius_1, KernelContext_0 thread* kernelContext_42)
{
    float _S286 = 1.25 * radius_1;

#line 994
    int _S287;
    if(_S286 <= 7.5)
    {

#line 995
        _S287 = int(1);

#line 995
    }
    else
    {

#line 995
        if(_S286 <= 15.0)
        {

#line 995
            _S287 = int(2);

#line 995
        }
        else
        {

#line 995
            _S287 = int(4);

#line 995
        }

#line 995
    }

#line 995
    float2 _S288 = map_5->at_0;
    int2 _S289 = int2(ceil(map_5->at_0 / float2(float(_S287))  - float2(3.5) ));
    float _S290 = 0.5 / map_5->slope_0;

#line 997
    int y_3 = int(0);

#line 997
    float all_0 = 0.0;

#line 997
    float hidden_0 = 0.0;


    for(;;)
    {

#line 1000
)cy_msl",
    R"cy_msl(        if(y_3 < int(8))
        {
        }
        else
        {

#line 1000
            break;
        }

#line 1000
        int x_5 = int(0);

        for(;;)
        {

#line 1002
            if(x_5 < int(8))
            {
            }
            else
            {

#line 1002
                break;
            }
            int2 _S291 = (_S289 + int2(x_5, y_3)) * int2(_S287) ;
            float _S292 = length(float2(_S291) - _S288);
            float _S293 = saturate(1.0 - _S292 * _S292 / (_S286 * _S286));
            float _S294 = map_5->step_0 * _S292;

#line 1007
            float _S295 = max(_S294, _S290 * (_S292 - 1.83000004291534424));

#line 1007
            float _S296 = softMapDepth_0(map_5, map_5->slot_2, int(1), _S291, kernelContext_42);

#line 1012
            bool _S297 = _S296 > (map_5->reference_0 + _S295);

#line 1012
            bool _S298;
            if(_S296 > (map_5->reference_0 + _S294))
            {

#line 1013
                _S298 = !_S297;

#line 1013
            }
            else
            {

#line 1013
                _S298 = false;

#line 1013
            }

#line 1013
            float _S299;

#line 1013
            if(_S298)
            {

#line 1013
                _S299 = 0.0;

#line 1013
            }
            else
            {

#line 1013
                _S299 = _S293;

#line 1013
            }

#line 1013
            float all_1 = all_0 + _S299;

#line 1013
            float _S300;
            if(_S297)
            {

#line 1014
                _S300 = _S293;

#line 1014
            }
            else
            {

#line 1014
                _S300 = 0.0;

#line 1014
            }

#line 1014
            float hidden_1 = hidden_0 + _S300;

#line 1002
            x_5 = x_5 + int(1);

#line 1002
            all_0 = all_1;

#line 1002
            hidden_0 = hidden_1;

#line 1002
        }

#line 1000
        y_3 = y_3 + int(1);

#line 1000
    }

#line 1017
    return 1.0 - hidden_0 / max(all_0, 9.99999997475242708e-07);
}


#line 992
float softMapDisc_1(const CySoftMap_0 thread* map_6, float radius_2, KernelContext_0 thread* kernelContext_43)
{
    float _S301 = 1.25 * radius_2;

#line 994
    int _S302;
    if(_S301 <= 7.5)
    {

#line 995
        _S302 = int(1);

#line 995
    }
    else
    {

#line 995
        if(_S301 <= 15.0)
        {

#line 995
            _S302 = int(2);

#line 995
        }
        else
        {

#line 995
            _S302 = int(4);

#line 995
        }

#line 995
    }

#line 995
    float2 _S303 = map_6->at_0;
    int2 _S304 = int2(ceil(map_6->at_0 / float2(float(_S302))  - float2(7.5) ));
    float _S305 = 0.5 / map_6->slope_0;

#line 997
    int y_4 = int(0);

#line 997
    float all_2 = 0.0;

#line 997
    float hidden_2 = 0.0;


    for(;;)
    {

#line 1000
        if(y_4 < int(16))
        {
        }
        else
        {

#line 1000
            break;
        }

#line 1000
        int x_6 = int(0);

        for(;;)
        {

#line 1002
            if(x_6 < int(16))
            {
            }
            else
            {

#line 1002
                break;
            }
            int2 _S306 = (_S304 + int2(x_6, y_4)) * int2(_S302) ;
            float _S307 = length(float2(_S306) - _S303);
            float _S308 = saturate(1.0 - _S307 * _S307 / (_S301 * _S301));
            float _S309 = map_6->step_0 * _S307;

#line 1007
            float _S310 = max(_S309, _S305 * (_S307 - 1.83000004291534424));

#line 1007
            float _S311 = softMapDepth_0(map_6, map_6->slot_2, int(1), _S306, kernelContext_43);

#line 1012
            bool _S312 = _S311 > (map_6->reference_0 + _S310);

#line 1012
            bool _S313;
            if(_S311 > (map_6->reference_0 + _S309))
            {

#line 1013
                _S313 = !_S312;

#line 1013
            }
            else
            {

#line 1013
                _S313 = false;

#line 1013
            }

#line 1013
            float _S314;

#line 1013
            if(_S313)
            {

#line 1013
                _S314 = 0.0;

#line 1013
            }
            else
            {

#line 1013
                _S314 = _S308;

#line 1013
            }

#line 1013
            float all_3 = all_2 + _S314;

#line 1013
            float _S315;
            if(_S312)
            {

#line 1014
                _S315 = _S308;

#line 1014
            }
            else
            {

#line 1014
                _S315 = 0.0;

#line 1014
            }

#line 1014
            float hidden_3 = hidden_2 + _S315;

#line 1002
            x_6 = x_6 + int(1);

#line 1002
            all_2 = all_3;

#line 1002
            hidden_2 = hidden_3;

#line 1002
        }

#line 1000
        y_4 = y_4 + int(1);

#line 1000
    }

#line 1017
    return 1.0 - hidden_2 / max(all_2, 9.99999997475242708e-07);
}

float softMapVisibility_0(const CySoftMap_0 thread* map_7, KernelContext_0 thread* kernelContext_44)
{

#line 1020
    float _S316 = softMapEdge_1(map_7, kernelContext_44);


    if(_S316 <= 0.0)
    {
        return 1.0;
    }
    if(_S316 <= 1.83000004291534424)
    {

#line 1027
        float _S317 = softMapTent_0(map_7, kernelContext_44);

        return _S317;
    }

#line 1029
    float _S318;

    if((1.25 * _S316) <= 3.5)
    {

#line 1031
        float _S319 = softMapDisc_0(map_7, _S316, kernelContext_44);

#line 1031
        _S318 = _S319;

#line 1031
    }
    else
    {

#line 1031
        float _S320 = softMapDisc_1(map_7, _S316, kernelContext_44);

#line 1031
        _S318 = _S320;

#line 1031
    }

#line 1031
    return _S318;
}


#line 1118
float cySunDepth_0(const CySunPlace_0 thread* place_1, int2 texel_6, KernelContext_0 thread* kernelContext_45)
{
    int _S321 = place_1->side_1 - int(1);

#line 1120
    float4 _S322 = cyMaterialLoadTexture_0(kernelContext_45->cyFrameView_0->frame_0->shadowControl_0.x, uint2(place_1->corner_2 + clamp(texel_6, int2(int(0), int(0)), int2(_S321, _S321))), kernelContext_45);
    return _S322.x;
}


float sunMapVisibility_0(uint map_8, float3 relativePosition_12, KernelContext_0 thread* kernelContext_46)
{

#line 1125
    CySunPlace_0 _S323 = cySunPlace_0(map_8, relativePosition_12, kernelContext_46);


    if(!_S323.inside_0)
    {
        return 1.0;
    }

#line 1130
    bool _S324;

    if(cySizedLights_0())
    {

#line 1132
        _S324 = (kernelContext_46->cyFrameView_0->frame_0->sunCascadeBlend_0.z) > 0.0;

#line 1132
    }
    else
    {

#line 1132
        _S324 = false;

#line 1132
    }

#line 1132
    if(_S324)
    {
        thread CySoftMap_0 soft_0;
        (&soft_0)->slot_2 = kernelContext_46->cyFrameView_0->frame_0->shadowControl_0.x;
        (&soft_0)->blocks_0 = kernelContext_46->cyFrameView_0->frame_0->sunCascadeControl_0.w;
        (&soft_0)->corner_0 = _S323.corner_2;
        (&soft_0)->side_0 = _S323.side_1;
        (&soft_0)->at_0 = _S323.texel_5;
        (&soft_0)->reference_0 = _S323.reference_1;
        (&soft_0)->step_0 = _S323.texelDepth_0;
        float _S325 = kernelContext_46->cyFrameView_0->frame_0->sunCascadeBlend_0.z / _S323.texelDepth_0;

#line 1142
        (&soft_0)->slope_0 = _S325;
        (&soft_0)->widest_0 = max(min(min(kernelContext_46->cyFrameView_0->frame_0->sunCascadeBlend_0.w / _S323.texelDepth_0, 22.39999961853027344), _S325 * (1.0 - _S323.reference_1)), 1.83000004291534424);



        (&soft_0)->lean_0 = float2(0.0, 0.0);

#line 1147
        thread CySoftMap_0 _S326 = soft_0;

#line 1147
        float _S327 = softMapVisibility_0(&_S326, kernelContext_46);
        return _S327;
    }
    float2 _S328 = floor(_S323.texel_5);
    float2 _S329 = _S323.texel_5 - _S328;
    float _S330 = _S329.x;

#line 1152
    float4 _S331 = float4(3.0) ;

#line 1152
    float4 _S332 = float4(1.0 - _S330, 1.0, 1.0, _S330) / _S331;
    float _S333 = _S329.y;

#line 1153
    float4 _S334 = float4(1.0 - _S333, 1.0, 1.0, _S333) / _S331;

#line 1153
    int y_5 = int(0);

#line 1153
    float visible_2 = 0.0;

    for(;;)
    {

#line 1155
        if(y_5 < int(4))
        {
        }
        else
        {

#line 1155
            break;
        }

#line 1155
        int x_7 = int(0);

        for(;;)
        {

#line 1157
            if(x_7 < int(4))
            {
            }
            else
            {

#line 1157
                break;
            }
            int2 _S335 = int2(_S328) + int2(x_7 - int(1), y_5 - int(1));

#line 1159
            thread CySunPlace_0 _S336 = _S323;

#line 1159
            float _S337 = cySunDepth_0(&_S336, _S335, kernelContext_46);

#line 1159
            float _S338;
            if((_S323.reference_1) >= _S337)
            {

#line 1160
                _S338 = _S332[x_7] * _S334[y_5];

#line 1160
            }
            else
            {

#line 1160
                _S338 = 0.0;

#line 1160
            }

#line 1160
            float visible_3 = visible_2 + _S338;

#line 1157
            x_7 = x_7 + int(1);

#line 1157
            visible_2 = visible_3;

#line 1157
        }

#line 1155
        y_5 = y_5 + int(1);

#line 1155
    }

#line 1163
    return visible_2;
}

float sunCascadeVisibility_0(float3 relativePosition_13, float3 normal_6, KernelContext_0 thread* kernelContext_47)
{

#line 1166
    CySunMaps_0 _S339 = cySunShadowMaps_0(relativePosition_13, kernelContext_47);


    float3 _S340 = relativePosition_13 + normal_6 * float3(0.00499999988824129) ;

#line 1169
    uint step_1 = 0U;

#line 1169
    float visible_4 = 0.0;



    for(;;)
    {

#line 1173
        if(step_1 < 2U)
        {
        }
        else
        {

#line 1173
            break;
        }

#line 1173
        float _S341;

        if(step_1 == 0U)
        {

#line 1175
            _S341 = 1.0 - _S339.next_0;

#line 1175
        }
        else
        {

#line 1175
            _S341 = _S339.next_0;

#line 1175
        }
        if(_S341 > 0.0)
        {

#line 1176
            float _S342 = sunMapVisibility_0(_S339.index_11 + step_1, _S340, kernelContext_47);

#line 1176
            visible_4 = visible_4 + _S341 * _S342;

#line 1176
        }

#line 1173
        step_1 = step_1 + 1U;

#line 1173
    }

#line 1181
    return visible_4;
}


#line 508
float4 transformToShadowClip_0(float3 relative_2, KernelContext_0 thread* kernelContext_48)
{
    float4 _S343 = float4(relative_2, 1.0);
    return float4(dot(kernelContext_48->cyFrameView_0->frame_0->shadowToClipRow0_0, _S343), dot(kernelContext_48->cyFrameView_0->frame_0->shadowToClipRow1_0, _S343), dot(kernelContext_48->cyFrameView_0->frame_0->shadowToClipRow2_0, _S343), dot(kernelContext_48->cyFrameView_0->frame_0->shadowToClipRow3_0, _S343));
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


#line 98
float shadowDiscRotation_0(float2 pixel_3)
{

    return fract(52.98291778564453125 * fract(dot(pixel_3, float2(0.06711056083440781, 0.00583714991807938)))) * 6.28318548202514648;
}


#line 143
float pcssPenumbraRadius_0(float receiver_5, float averageBlocker_0, float penumbraPerDepth_1)
{
    return max(averageBlocker_0 - receiver_5, 0.0) * penumbraPerDepth_1;
}


#line 181
float pcssVisibility_0(const CyFrameShadowMap_0 thread* source_11, float2 uv_17, float receiver_6, const PcssShape_0 thread* shape_3, float rotation_2, KernelContext_0 thread* kernelContext_49)
{

#line 182
    float _S344 = shape_3->penumbraPerDepth_0;

#line 182
    float _S345 = shape_3->minRadius_0;

#line 182
    float _S346 = shape_3->maxRadius_0;

#line 182
    PcssBlockers_0 _S347 = pcssBlockerSearch_0(source_11, uv_17, receiver_6, clamp((1.0 - receiver_6) * shape_3->penumbraPerDepth_0, shape_3->minRadius_0, shape_3->maxRadius_0), rotation_2, shape_3->blockerTaps_0, kernelContext_49);

#line 189
    if((_S347.count_2) == 0.0)
    {
        return 1.0;
    }

#line 191
    float _S348 = pcssFilter_0(source_11, uv_17, receiver_6, clamp(pcssPenumbraRadius_0(receiver_6, _S347.averageDepth_0, _S344), _S345, _S346), rotation_2, shape_3->filterTaps_0, kernelContext_49);



    return _S348;
}


#line 814 "src/rendering/shaders/cy/frame.slang"
float softShadowVisibility_0(float2 uv_18, float reference_2, float2 pixel_4, KernelContext_0 thread* kernelContext_50)
{
    thread CyFrameShadowMap_0 map_9;
    (&map_9)->slot_1 = kernelContext_50->cyFrameView_0->frame_0->shadowControl_0.x;
    thread PcssShape_0 shape_4;
    (&shape_4)->penumbraPerDepth_0 = kernelContext_50->cyFrameView_0->frame_0->softShadowShape_0.x;
    (&shape_4)->minRadius_0 = kernelContext_50->cyFrameView_0->frame_0->softShadowShape_0.y;
    (&shape_4)->maxRadius_0 = kernelContext_50->cyFrameView_0->frame_0->softShadowShape_0.z;
    (&shape_4)->blockerTaps_0 = int(max(kernelContext_50->cyFrameView_0->frame_0->softShadowControl_0.z, 1U));
    (&shape_4)->filterTaps_0 = int(max(kernelContext_50->cyFrameView_0->frame_0->softShadowControl_0.w, 1U));
    float _S349 = shadowDiscRotation_0(pixel_4);

#line 824
    thread CyFrameShadowMap_0 _S350 = map_9;

#line 824
    thread PcssShape_0 _S351 = shape_4;

#line 824
    float _S352 = pcssVisibility_0(&_S350, uv_18, reference_2, &_S351, _S349, kernelContext_50);

#line 824
    return _S352;
}


#line 1212
float directionalShadowVisibility_0(float3 relativePosition_14, float3 normal_7, float2 fragmentCentre_2, KernelContext_0 thread* kernelContext_51)
{

#line 1212
    bool _S353;

    if((kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.w) == 0U)
    {

#line 1214
        _S353 = true;

#line 1214
    }
    else
    {

#line 1214
        _S353 = (kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.x) == 4294967295U;

#line 1214
    }

#line 1214
    if(_S353)
    {
        return 1.0;
    }
    if(((kernelContext_51->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 2147483648U) != 0U)
    {

#line 1218
        float _S354 = sunCascadeVisibility_0(relativePosition_14, normal_7, kernelContext_51);

        return _S354;
    }

#line 1220
    float4 _S355 = transformToShadowClip_0(relativePosition_14 + normal_7 * float3(0.00499999988824129) , kernelContext_51);


    float _S356 = _S355.w;

#line 1223
    if(_S356 <= 0.0)
    {
        return 1.0;
    }
    float3 _S357 = _S355.xyz / float3(_S356) ;
    float _S358 = _S357.x * 0.5 + 0.5;

#line 1228
    float _S359 = 0.5 - _S357.y * 0.5;

#line 1228
    float2 _S360 = float2(_S358, _S359);
    if(_S358 < 0.0)
    {

#line 1229
        _S353 = true;

#line 1229
    }
    else
    {

#line 1229
        _S353 = _S358 > 1.0;

#line 1229
    }

#line 1229
    if(_S353)
    {

#line 1229
        _S353 = true;

#line 1229
    }
    else
    {

#line 1229
        _S353 = _S359 < 0.0;

#line 1229
    }

#line 1229
    if(_S353)
    {

#line 1229
        _S353 = true;

#line 1229
    }
    else
    {

#line 1229
        _S353 = _S359 > 1.0;

#line 1229
    }

#line 1229
    if(_S353)
    {
        return 1.0;
    }
    float _S361 = 1.0 / float(max(kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.z, 1U));
    float _S362 = _S357.z + 0.00050000002374873;
    if(((kernelContext_51->cyFrameView_0->frame_0->softShadowControl_0.x) & 1U) != 0U)
    {

#line 1235
        float _S363 = softShadowVisibility_0(_S360, _S362, fragmentCentre_2, kernelContext_51);

        return _S363;
    }

#line 1237
    int y_6 = int(-1);

#line 1237
    float visible_5 = 0.0;


    for(;;)
    {

#line 1240
        if(y_6 <= int(1))
        {
        }
        else
        {

#line 1240
            break;
        }

#line 1240
        int x_8 = int(-1);

        for(;;)
        {

#line 1242
            if(x_8 <= int(1))
            {
            }
            else
            {

#line 1242
                break;
            }

#line 1242
            float4 _S364 = cyMaterialSampleTextureLevel_0(kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.x, _S360 + float2(float(x_8), float(y_6)) * float2(_S361) , 0.0, kernelContext_51);

#line 1242
            float _S365;



)cy_msl",
    R"cy_msl(            if(_S362 >= (_S364.x))
            {

#line 1246
                _S365 = 1.0;

#line 1246
            }
            else
            {

#line 1246
                _S365 = 0.0;

#line 1246
            }

#line 1246
            float visible_6 = visible_5 + _S365;

#line 1242
            x_8 = x_8 + int(1);

#line 1242
            visible_5 = visible_6;

#line 1242
        }

#line 1240
        y_6 = y_6 + int(1);

#line 1240
    }

#line 1249
    return visible_5 / 9.0;
}


#line 830
float contactShadowVisibility_0(float2 fragmentCentre_3, KernelContext_0 thread* kernelContext_52)
{

#line 830
    bool _S366;

    if(((kernelContext_52->cyFrameView_0->frame_0->softShadowControl_0.x) & 2U) == 0U)
    {

#line 832
        _S366 = true;

#line 832
    }
    else
    {

#line 832
        _S366 = (kernelContext_52->cyFrameView_0->frame_0->softShadowControl_0.y) == 4294967295U;

#line 832
    }

#line 832
    if(_S366)
    {

        return 1.0;
    }

#line 835
    float4 _S367 = cyMaterialSampleTextureLevel_0(kernelContext_52->cyFrameView_0->frame_0->softShadowControl_0.y, fragmentCentre_3 * kernelContext_52->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_52);


    return _S367.x;
}


#line 1596
float frameContactVisibility_0(uint instanceFlags_2, float2 fragmentCentre_4, KernelContext_0 thread* kernelContext_53)
{

#line 1596
    bool _S368;

    if((instanceFlags_2 & 256U) != 0U)
    {

#line 1598
        _S368 = ((kernelContext_53->cyFrameView_0->frame_0->viewmodelControl_0.x) & 1U) == 0U;

#line 1598
    }
    else
    {

#line 1598
        _S368 = false;

#line 1598
    }

#line 1598
    if(_S368)
    {

        return 1.0;
    }

#line 1601
    float _S369 = contactShadowVisibility_0(fragmentCentre_4, kernelContext_53);

    return _S369;
}


#line 1462
float bakedLightFactor_0(uint index_12, float4 mask_1, KernelContext_0 thread* kernelContext_54)
{

#line 1462
    bool _S370;

    if(index_12 < 128U)
    {

#line 1464
        _S370 = (((kernelContext_54->cyFrameView_0->frame_0->lightmapDirectLights_0[index_12 >> 5U]) >> (index_12 & 31U)) & 1U) != 0U;

#line 1464
    }
    else
    {

#line 1464
        _S370 = false;

#line 1464
    }

#line 1464
    if(_S370)
    {
        return 0.0;
    }

#line 1466
    uint channel_0 = 0U;

    for(;;)
    {

#line 1468
        if(channel_0 < 4U)
        {
        }
        else
        {

#line 1468
            break;
        }
        if((kernelContext_54->cyFrameView_0->frame_0->lightmapShadowLights_0[channel_0]) == index_12)
        {
            return mask_1[channel_0];
        }

#line 1468
        channel_0 = channel_0 + 1U;

#line 1468
    }

#line 1475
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
    float _S371 = roughness_2 * roughness_2;
    float _S372 = _S371 * _S371;
    float _S373 = normalDotHalf_0 * normalDotHalf_0 * (_S372 - 1.0) + 1.0;
    return _S372 / max(3.14159274101257324 * _S373 * _S373, 1.00000001168609742e-07);
}


float visibilitySmithGgxCorrelated_0(float normalDotView_0, float normalDotLight_0, float roughness_3)
{

    float _S374 = roughness_3 * roughness_3;
    float _S375 = _S374 * _S374;
    float _S376 = 1.0 - _S375;



    return 0.5 / max(normalDotLight_0 * sqrt(normalDotView_0 * normalDotView_0 * _S376 + _S375) + normalDotView_0 * sqrt(normalDotLight_0 * normalDotLight_0 * _S376 + _S375), 1.00000001168609742e-07);
}

float3 fresnelSchlick_0(float3 f0_0, float viewDotHalf_0)
{

    return f0_0 + (float3(1.0)  - f0_0) * float3(pow(saturate(1.0 - viewDotHalf_0), 5.0)) ;
}


#line 45
float3 specularGgx_0(float3 normal_8, float3 view_0, float3 light_1, float roughness_4, float3 f0_1)
{
    float3 _S377 = normalize(view_0 + light_1);

#line 56
    return float3((distributionGgx_0(saturate(dot(normal_8, _S377)), roughness_4) * visibilitySmithGgxCorrelated_0(saturate(dot(normal_8, view_0)) + 0.00000999999974738, saturate(dot(normal_8, light_1)), roughness_4)))  * fresnelSchlick_0(f0_1, saturate(dot(view_0, _S377)));
}


#line 108 "src/rendering/shaders/cy/material.slang"
float3 shadeSurfaceWithLight_0(const Surface_0 thread* surface_3, float3 worldNormal_0, float3 viewDirection_0, const LightSample_0 thread* sample_0)
{

#line 109
    float3 _S378 = sample_0->direction_1;

    float _S379 = saturate(dot(worldNormal_0, sample_0->direction_1));
    if(_S379 <= 0.0)
    {
        return float3(0.0) ;
    }

#line 120
    return (diffuseLambert_0(surface_3->albedo_0 * float3((1.0 - surface_3->metallic_0)) ) + specularGgx_0(worldNormal_0, viewDirection_0, _S378, surface_3->roughness_0, computeF0_0(surface_3->albedo_0, surface_3->metallic_0))) * sample_0->illuminance_0 * float3(_S379) ;
}


#line 1607 "src/rendering/shaders/cy/frame.slang"
float3 directionalContribution_0(uint global_0, const Surface_0 thread* surface_4, float3 relativePosition_15, float3 normal_9, float3 viewDir_0, float2 fragmentCentre_5, uint instanceFlags_3, const CyBakedLights_0 thread* baked_1, KernelContext_0 thread* kernelContext_55)
{
    thread Light_0 _S380 = kernelContext_55->cyFrameView_0->lights_0[global_0];

#line 1609
    LightSample_0 _S381 = evaluateLight_0(&_S380, relativePosition_15);

#line 1609
    bool _S382;

#line 1615
    if(global_0 == (kernelContext_55->cyFrameView_0->frame_0->shadowControl_0.y))
    {

#line 1615
        _S382 = (instanceFlags_3 & 8U) != 0U;

#line 1615
    }
    else
    {

#line 1615
        _S382 = false;

#line 1615
    }

#line 1615
    float visibility_0;
    if(_S382)
    {

#line 1616
        float _S383 = directionalShadowVisibility_0(relativePosition_15, normal_9, fragmentCentre_5, kernelContext_55);

#line 1616
        float _S384 = frameContactVisibility_0(instanceFlags_3, fragmentCentre_5, kernelContext_55);

#line 1616
        visibility_0 = min(_S383, _S384);

#line 1616
    }
    else
    {

#line 1616
        visibility_0 = 1.0;

#line 1616
    }

#line 1623
    if(baked_1->active_0)
    {

#line 1623
        float _S385 = bakedLightFactor_0(global_0, baked_1->mask_0, kernelContext_55);

#line 1623
        visibility_0 = min(visibility_0, _S385);

#line 1623
    }

#line 1623
    thread LightSample_0 _S386 = _S381;

#line 1623
    float3 _S387 = shadeSurfaceWithLight_0(surface_4, normal_9, viewDir_0, &_S386);



    return _S387 * float3(visibility_0) ;
}


#line 1635
struct LocalLightWalk_0
{
    uint count_4;
    uint offset_1;
    bool clustered_0;
    bool stochastic_0;
    uint selected_0;
    float weight_3;
};


#line 1670
LocalLightWalk_0 localLightWalk_0(float3 relativePosition_16, float2 clusterPixel_0, float2 fragmentCentre_6, KernelContext_0 thread* kernelContext_56)
{
    thread LocalLightWalk_0 walk_0;
    (&walk_0)->count_4 = kernelContext_56->cyFrameView_0->frame_0->counts_0.x;
    (&walk_0)->offset_1 = 0U;
    (&walk_0)->clustered_0 = false;
    (&walk_0)->stochastic_0 = false;
    (&walk_0)->selected_0 = 0U;
    (&walk_0)->weight_3 = 0.0;

#line 1678
    bool _S388;


    if(((kernelContext_56->cyFrameView_0->frame_0->lightingControl_0.w) & 1U) != 0U)
    {

#line 1681
        float4 _S389 = cyMaterialSampleTextureLevel_0(kernelContext_56->cyFrameView_0->frame_0->lightingControl_0.z, fragmentCentre_6 * kernelContext_56->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_56);



        (&walk_0)->stochastic_0 = true;
        (&walk_0)->weight_3 = _S389.y;
        float _S390 = _S389.x;

#line 1687
        if(_S390 >= 0.0)
        {

#line 1687
            _S388 = ((&walk_0)->weight_3) > 0.0;

#line 1687
        }
        else
        {

#line 1687
            _S388 = false;

#line 1687
        }

#line 1687
        if(_S388)
        {

#line 1687
            _S388 = _S390 < float((&walk_0)->count_4);

#line 1687
        }
        else
        {

#line 1687
            _S388 = false;

#line 1687
        }

#line 1687
        uint _S391;
        if(_S388)
        {

#line 1688
            _S391 = uint(_S390);

#line 1688
        }
        else
        {

#line 1688
            _S391 = 0U;

#line 1688
        }

#line 1688
        (&walk_0)->selected_0 = _S391;
        if(_S388)
        {

#line 1689
            _S391 = 1U;

#line 1689
        }
        else
        {

#line 1689
            _S391 = 0U;

#line 1689
        }

#line 1689
        (&walk_0)->count_4 = _S391;
        return walk_0;
    }
    if((kernelContext_56->cyFrameView_0->frame_0->counts_0.w) == 0U)
    {

#line 1692
        _S388 = true;

#line 1692
    }
    else
    {

#line 1692
        _S388 = ((&kernelContext_56->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) == 0U;

#line 1692
    }

#line 1692
    if(_S388)
    {

#line 1692
        _S388 = true;

#line 1692
    }
    else
    {

#line 1692
        _S388 = (clusterPixel_0.x) < 0.0;

#line 1692
    }

#line 1692
    if(_S388)
    {
        return walk_0;
    }
    uint2 _S392 = uint2(kernelContext_56->cyFrameView_0->frame_0->extentAndInverse_0.xy);
    uint2 _S393 = uint2(clusterPixel_0);

#line 1697
    float _S394 = viewDepthOf_0(relativePosition_16, kernelContext_56);

#line 1697
    uint3 _S395 = clusterCoordOf_1(&kernelContext_56->cyFrameView_0->frame_0->clusterGrid_0, _S393, _S392, _S394);

#line 1697
    uint _S396 = clusterIndexOf_1(&kernelContext_56->cyFrameView_0->frame_0->clusterGrid_0, _S395);

#line 1702
    uint2 _S397 = kernelContext_56->cyFrameView_0->clusterHeaders_0[_S396 * kernelContext_56->cyFrameView_0->frame_0->counts_0.z];
    (&walk_0)->clustered_0 = true;
    (&walk_0)->offset_1 = _S397.x;
    (&walk_0)->count_4 = _S397.y;
    return walk_0;
}

uint localLightIndex_0(const LocalLightWalk_0 thread* walk_1, uint slot_7, KernelContext_0 thread* kernelContext_57)
{
    if(walk_1->stochastic_0)
    {
        return walk_1->selected_0;
    }

#line 1713
    uint _S398;

    if(walk_1->clustered_0)
    {

#line 1715
        _S398 = kernelContext_57->cyFrameView_0->clusterIndices_0[walk_1->offset_1 + slot_7];

#line 1715
    }
    else
    {

#line 1715
        _S398 = slot_7;

#line 1715
    }

#line 1715
    return _S398;
}


#line 114 "src/rendering/shaders/cy/light.slang"
bool isAreaLight_0(uint kind_1)
{
    uint _S399 = kind_1 & 255U;

#line 116
    bool _S400;
    if(_S399 >= 4U)
    {

#line 117
        _S400 = _S399 <= 7U;

#line 117
    }
    else
    {

#line 117
        _S400 = false;

#line 117
    }

#line 117
    return _S400;
}


#line 371
struct AreaShading_0
{
    float3 diffuse_0;
    float3 specular_0;
};


#line 144
struct AreaLtc_0
{
    float4 transform_0;
    float magnitude_0;
};


#line 1504 "src/rendering/shaders/cy/frame.slang"
float4 frameLtcTexel_0(uint x_9, uint y_7, KernelContext_0 thread* kernelContext_58)
{

#line 1504
    float4 _S401 = cyMaterialSampleTextureLevel_0(kernelContext_58->cyFrameView_0->frame_0->lightingControl_0.x, float2((float(x_9) + 0.5) / 24.0, (float(y_7) + 0.5) / 48.0), 0.0, kernelContext_58);



    return _S401;
}


AreaLtc_0 frameAreaLtc_0(float roughness_5, float cosTheta_0, KernelContext_0 thread* kernelContext_59)
{



    float _S402 = clamp(sqrt(saturate(roughness_5)) * 24.0 - 0.5, 0.0, 23.0);
    float _S403 = clamp(sqrt(saturate(1.0 - cosTheta_0)) * 24.0 - 0.5, 0.0, 23.0);
    uint _S404 = uint(_S402);
    uint _S405 = uint(_S403);
    uint _S406 = min(_S404 + 1U, 23U);
    uint _S407 = min(_S405 + 1U, 23U);
    float _S408 = _S402 - float(_S404);
    float _S409 = _S403 - float(_S405);

#line 1524
    float4 _S410 = frameLtcTexel_0(_S404, _S405, kernelContext_59);

#line 1524
    float4 _S411 = frameLtcTexel_0(_S406, _S405, kernelContext_59);
    float4 _S412 = float4(_S408) ;

#line 1525
    float4 _S413 = mix(_S410, _S411, _S412);

#line 1525
    float4 _S414 = frameLtcTexel_0(_S404, _S407, kernelContext_59);

#line 1525
    float4 _S415 = frameLtcTexel_0(_S406, _S407, kernelContext_59);
    float4 _S416 = mix(_S414, _S415, _S412);
    uint _S417 = _S405 + 24U;

#line 1527
    float4 _S418 = frameLtcTexel_0(_S404, _S417, kernelContext_59);

#line 1527
    float4 _S419 = frameLtcTexel_0(_S406, _S417, kernelContext_59);

#line 1527
    float4 _S420 = mix(_S418, _S419, _S412);

    uint _S421 = _S407 + 24U;

#line 1529
    float4 _S422 = frameLtcTexel_0(_S404, _S421, kernelContext_59);

#line 1529
    float4 _S423 = frameLtcTexel_0(_S406, _S421, kernelContext_59);
    float4 _S424 = float4(_S409) ;

#line 1530
    float4 _S425 = mix(_S420, mix(_S422, _S423, _S412), _S424);
    thread AreaLtc_0 entry_0;
    (&entry_0)->transform_0 = mix(_S413, _S416, _S424);
    (&entry_0)->magnitude_0 = _S425.x;
    return entry_0;
}


#line 362 "src/rendering/shaders/cy/light.slang"
float areaLightWindow_0(const Light_0 thread* light_2, float3 surfaceRelativeToCamera_1)
{
    float3 _S426 = light_2->positionRelativeToCamera_0 - surfaceRelativeToCamera_1;
    float _S427 = dot(_S426, _S426) / max(light_2->range_0 * light_2->range_0, 9.99999997475242708e-07);
    float _S428 = saturate(1.0 - _S427 * _S427);
    return _S428 * _S428;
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

float3 unitOr_0(float3 value_1, float3 fallback_1)
{
    float _S429 = dot(value_1, value_1);

#line 163
    float3 _S430;
    if(_S429 > 9.99999968265522539e-21)
    {

#line 164
        _S430 = value_1 * float3(rsqrt(_S429)) ;

#line 164
    }
    else
    {

#line 164
        _S430 = fallback_1;

#line 164
    }

#line 164
    return _S430;
}


#line 120
float signNotZero_0(float value_2)
{

#line 120
    float _S431;

    if(value_2 >= 0.0)
    {

#line 122
        _S431 = 1.0;

#line 122
    }
    else
    {

#line 122
        _S431 = -1.0;

#line 122
    }

#line 122
    return _S431;
}


float3 decodeAreaTangent_0(uint word_0)
{
    float _S432 = max(float(int(word_0 << 16U) >> 16U) / 32767.0, -1.0);
    float _S433 = max(float(int(word_0) >> 16U) / 32767.0, -1.0);
    float _S434 = 1.0 - abs(_S432) - abs(_S433);

#line 130
    thread float3 unit_0 = float3(_S432, _S433, _S434);
    if(_S434 < 0.0)
    {

        float _S435 = (1.0 - abs(unit_0.x)) * signNotZero_0(unit_0.y);
        unit_0.x = (1.0 - abs(unit_0.y)) * signNotZero_0(unit_0.x);
        unit_0.y = _S435;

#line 131
    }

#line 138
    float _S436 = dot(unit_0, unit_0);

#line 138
    float3 _S437;
    if(_S436 > 0.0)
    {

#line 139
        _S437 = unit_0 * float3(rsqrt(_S436)) ;

#line 139
    }
    else
    {

#line 139
        _S437 = float3(1.0, 0.0, 0.0);

#line 139
    }

#line 139
    return _S437;
}


#line 168
float3 facingPerpendicular_0(float3 axis_0, float3 towards_0)
{

#line 168
    float3 _S438;

    if((abs(axis_0.y)) < 0.99000000953674316)
    {

#line 170
        _S438 = float3(0.0, 1.0, 0.0);

#line 170
    }
    else
    {

#line 170
        _S438 = float3(1.0, 0.0, 0.0);

#line 170
    }
    return unitOr_0(cross(axis_0, towards_0), normalize(cross(axis_0, _S438)));
}


AreaQuad_0 areaLightQuad_0(const Light_0 thread* light_3, float3 surfaceRelativeToCamera_2)
{

    uint _S439 = (light_3->kind_0) & 255U;
    float3 _S440 = light_3->positionRelativeToCamera_0 - surfaceRelativeToCamera_2;
    float3 _S441 = unitOr_0(light_3->direction_0, float3(0.0, -1.0, 0.0));


    float extentX_0 = light_3->spotScaleBias_0.x;
    float extentY_0 = light_3->spotScaleBias_0.y;
    bool _S442 = ((light_3->kind_0) & 256U) == 0U;

#line 185
    bool singleSided_0;
    if(_S439 == 4U)
    {

#line 186
        singleSided_0 = true;

#line 186
    }
    else
    {

#line 186
        singleSided_0 = _S439 == 5U;

#line 186
    }

#line 186
    float3 axisX_1;

#line 186
    float3 axisY_1;

#line 186
    float extentX_1;

#line 186
    float extentY_1;

)cy_msl",
    R"cy_msl(#line 186
    if(singleSided_0)
    {
        float3 _S443 = decodeAreaTangent_0(light_3->shapeWord_0);
        float3 axisX_2 = unitOr_0(_S443 - _S441 * float3(dot(_S443, _S441)) , facingPerpendicular_0(_S441, _S440));
        float3 _S444 = cross(_S441, axisX_2);
        if(_S439 == 5U)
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
        axisX_1 = axisX_2;

#line 191
        axisY_1 = _S444;

#line 191
        singleSided_0 = _S442;

#line 186
    }
    else
    {

#line 197
        if(_S439 == 7U)
        {

#line 197
            axisX_1 = facingPerpendicular_0(_S441, _S440);

#line 197
            axisY_1 = _S441;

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

            float3 _S445 = float3(0.0, 0.0, 1.0);

#line 212
            float3 _S446 = unitOr_0(_S440, _S445);
            float3 axisX_3 = unitOr_0(cross(_S445, _S446), float3(1.0, 0.0, 0.0));
            float3 _S447 = cross(_S446, axisX_3);

#line 214
            axisX_1 = axisX_3;

#line 214
            axisY_1 = _S447;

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
    float3 _S448 = axisX_1 * float3(extentX_1) ;

#line 218
    float3 _S449 = _S440 - _S448;

#line 218
    float3 _S450 = axisY_1 * float3(extentY_1) ;

#line 218
    (&quad_0)->corner0_0 = _S449 - _S450;
    float3 _S451 = _S440 + _S448;

#line 219
    (&quad_0)->corner1_0 = _S451 - _S450;
    (&quad_0)->corner2_0 = _S451 + _S450;
    (&quad_0)->corner3_0 = _S449 + _S450;


    if(!singleSided_0)
    {

#line 224
        singleSided_0 = true;

#line 224
    }
    else
    {

#line 224
        singleSided_0 = (dot(cross(axisX_1, axisY_1), _S440)) <= 0.0;

#line 224
    }

#line 224
    (&quad_0)->lit_2 = singleSided_0;
    return quad_0;
}


#line 243
struct PolygonIntegral_0
{
    float integral_0;
    float3 direction_2;
};


#line 229
float3 edgeVector_0(float3 a_2, float3 b_2)
{

    float _S452 = acos(clamp(dot(a_2, b_2), -1.0, 1.0));
    float3 _S453 = cross(a_2, b_2);
    float _S454 = length(_S453);

#line 234
    float _S455;
    if(_S454 > 9.99999997475242708e-07)
    {

#line 235
        _S455 = _S452 / _S454;

#line 235
    }
    else
    {

#line 235
        _S455 = 1.0;

#line 235
    }
    return _S453 * float3(_S455) ;
}


#line 249
PolygonIntegral_0 cosinePolygonVector_0(float3 c0_0, float3 c1_0, float3 c2_0, float3 c3_0)
{
    thread PolygonIntegral_0 result_5;
    (&result_5)->integral_0 = 0.0;
    float3 _S456 = float3(0.0, 0.0, 1.0);

#line 253
    (&result_5)->direction_2 = _S456;
    array<float3, int(4)> _S457 = { unitOr_0(c0_0, _S456), unitOr_0(c1_0, _S456), unitOr_0(c2_0, _S456), unitOr_0(c3_0, _S456) };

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
        uint _S458 = index_13;


        uint _S459 = index_13 + 1U;

#line 261
        uint _S460 = _S459 % 4U;
        float _S461 = _S457[index_13].z;

#line 262
        bool _S462 = _S461 > 0.0;
        float _S463 = _S457[_S460].z;

#line 263
        bool _S464 = _S463 > 0.0;

#line 263
        uint written_1;
        if(_S462)
        {
            clipped_0[written_0] = _S457[_S458];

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
        if(_S462 != _S464)
        {

            clipped_0[written_1] = _S457[_S458] + (_S457[_S460] - _S457[_S458]) * float3((_S461 / (_S461 - _S463))) ;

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
        index_13 = _S459;

#line 258
    }

#line 276
    if(written_0 < 3U)
    {
        return result_5;
    }
    float3 _S465 = float3(0.0) ;

#line 280
    index_13 = 0U;

#line 280
    float3 sum_2 = _S465;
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
        float3 _S466 = unitOr_0(clipped_0[index_13], _S456);
        uint _S467 = index_13 + 1U;

#line 284
        uint _S468 = _S467 % written_0;
        float3 sum_3 = sum_2 + edgeVector_0(_S466, unitOr_0(clipped_0[_S468], _S456));

#line 281
        index_13 = _S467;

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
    (&result_5)->direction_2 = unitOr_0(sum_2, _S456);
    return result_5;
}


float cosinePolygonIntegral_0(float3 c0_1, float3 c1_1, float3 c2_1, float3 c3_1)
{
    PolygonIntegral_0 _S469 = cosinePolygonVector_0(c0_1, c1_1, c2_1, c3_1);

#line 299
    return _S469.integral_0;
}


float areaFormFactor_0(const AreaQuad_0 thread* quad_1, float3 normal_10)
{
    if(!quad_1->lit_2)
    {
        return 0.0;
    }

#line 307
    float3 _S470;

    if((abs(normal_10.z)) < 0.99900001287460327)
    {

#line 309
        _S470 = float3(0.0, 0.0, 1.0);

#line 309
    }
    else
    {

#line 309
        _S470 = float3(1.0, 0.0, 0.0);

#line 309
    }
    float3 _S471 = unitOr_0(cross(_S470, normal_10), float3(1.0, 0.0, 0.0));
    float3 _S472 = cross(normal_10, _S471);
    float _S473 = cosinePolygonIntegral_0(float3(dot(quad_1->corner0_0, _S471), dot(quad_1->corner0_0, _S472), dot(quad_1->corner0_0, normal_10)), float3(dot(quad_1->corner1_0, _S471), dot(quad_1->corner1_0, _S472), dot(quad_1->corner1_0, normal_10)), float3(dot(quad_1->corner2_0, _S471), dot(quad_1->corner2_0, _S472), dot(quad_1->corner2_0, normal_10)), float3(dot(quad_1->corner3_0, _S471), dot(quad_1->corner3_0, _S472), dot(quad_1->corner3_0, normal_10)));

#line 312
    return _S473;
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

    float3 _S474 = unitOr_0(view_1 - normal_11 * float3(clamp(dot(normal_11, view_1), 0.00100000004749745, 1.0)) , float3(1.0, 0.0, 0.0));
    float3 _S475 = cross(normal_11, _S474);

#line 333
    float4 _S476 = ltc_0->transform_0;

    thread array<float3, int(4)> local_0;
    array<float3, int(4)> _S477 = { quad_2->corner0_0, quad_2->corner1_0, quad_2->corner2_0, quad_2->corner3_0 };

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

        float _S478 = dot(_S477[index_14], _S474);

#line 340
        float _S479 = dot(_S477[index_14], normal_11);

        local_0[index_14] = float3(_S476.x * _S478 + _S476.y * _S479, _S476.z * dot(_S477[index_14], _S475), _S476.w * _S478 + _S479);

#line 337
        index_14 = index_14 + 1U;

#line 337
    }

#line 345
    PolygonIntegral_0 _S480 = cosinePolygonVector_0(local_0[int(0)], local_0[int(1)], local_0[int(2)], local_0[int(3)]);


    float _S481 = _S476.x;

#line 348
    float _S482 = _S476.y;

#line 348
    float _S483 = _S476.w;

#line 348
    float _S484 = _S481 - _S482 * _S483;

#line 348
    bool _S485;
    if((abs(_S484)) >= 9.99999993922529029e-09)
    {

#line 349
        _S485 = (abs(_S476.z)) >= 9.99999993922529029e-09;

#line 349
    }
    else
    {

#line 349
        _S485 = false;

#line 349
    }

#line 349
    float3 gathered_0;

#line 349
    if(_S485)
    {
        float _S486 = _S480.direction_2.x;

#line 351
        float _S487 = _S480.direction_2.z;

#line 351
        gathered_0 = unitOr_0(float3((_S486 - _S482 * _S487) / _S484, _S480.direction_2.y / _S476.z, (_S481 * _S487 - _S483 * _S486) / _S484), _S480.direction_2);

#line 349
    }
    else
    {

#line 349
        gathered_0 = _S480.direction_2;

#line 349
    }

#line 355
    (&result_6)->integral_0 = _S480.integral_0;
    (&result_6)->direction_2 = unitOr_0(_S474 * float3(gathered_0.x)  + _S475 * float3(gathered_0.y)  + normal_11 * float3(gathered_0.z) , normal_11);

    return result_6;
}


#line 378
AreaShading_0 shadeAreaLight_0(const Light_0 thread* light_4, float3 surfaceRelativeToCamera_3, float3 normal_12, float3 view_2, float3 albedo_4, float roughness_6, float metallic_3, bool hasLtc_0, const AreaLtc_0 thread* ltc_1)
{


    thread AreaShading_0 result_7;
    float3 _S488 = float3(0.0) ;

#line 383
    (&result_7)->diffuse_0 = _S488;
    (&result_7)->specular_0 = _S488;

#line 384
    float _S489 = areaLightWindow_0(light_4, surfaceRelativeToCamera_3);

    if(_S489 <= 0.0)
    {
        return result_7;
    }

#line 388
    AreaQuad_0 _S490 = areaLightQuad_0(light_4, surfaceRelativeToCamera_3);


    float3 _S491 = light_4->color_0 * float3((light_4->intensity_0 * _S489)) ;
    float3 _S492 = albedo_4 * float3((1.0 - metallic_3))  * _S491;

#line 392
    thread AreaQuad_0 _S493 = _S490;

#line 392
    float _S494 = areaFormFactor_0(&_S493, normal_12);

#line 392
    (&result_7)->diffuse_0 = _S492 * float3(_S494) ;
    if(!hasLtc_0)
    {
        return result_7;
    }

#line 395
    thread AreaQuad_0 _S495 = _S490;

#line 395
    PolygonIntegral_0 _S496 = areaSpecularIntegral_0(&_S495, normal_12, view_2, ltc_1);

#line 402
    float3 _S497 = mix(float3(0.03999999910593033) , albedo_4, float3(metallic_3) );

    (&result_7)->specular_0 = (_S497 + (float3(1.0)  - _S497) * float3(pow(1.0 - saturate(dot(view_2, unitOr_0(view_2 + _S496.direction_2, normal_12))), 5.0)) ) * _S491 * float3((_S496.integral_0 * ltc_1->magnitude_0)) ;
    return result_7;
}


#line 1538 "src/rendering/shaders/cy/frame.slang"
AreaShading_0 frameAreaShading_0(uint index_15, const Surface_0 thread* surface_5, float3 relativePosition_17, float3 normal_13, float3 viewDir_1, KernelContext_0 thread* kernelContext_60)
{

    bool _S498 = (kernelContext_60->cyFrameView_0->frame_0->lightingControl_0.x) != 4294967295U;
    thread AreaLtc_0 ltc_2;
    (&ltc_2)->transform_0 = float4(1.0, 0.0, 1.0, 0.0);
    (&ltc_2)->magnitude_0 = 1.0;
    if(_S498)
    {

#line 1545
        AreaLtc_0 _S499 = frameAreaLtc_0(surface_5->roughness_0, clamp(dot(normal_13, viewDir_1), 0.00100000004749745, 1.0), kernelContext_60);

        ltc_2 = _S499;

#line 1545
    }

#line 1545
    thread Light_0 _S500 = kernelContext_60->cyFrameView_0->lights_0[index_15];

#line 1545
    thread AreaLtc_0 _S501 = ltc_2;

#line 1545
    AreaShading_0 _S502 = shadeAreaLight_0(&_S500, relativePosition_17, normal_13, viewDir_1, surface_5->albedo_0, surface_5->roughness_0, surface_5->metallic_0, _S498, &_S501);



    return _S502;
}


#line 21 "src/rendering/shaders/cy/spot_shadow_bias.slang"
float slopeSine_0(float3 plane_1, float3 towards_1)
{
    float _S503 = dot(plane_1, towards_1);
    return sqrt(saturate(1.0 - _S503 * _S503));
}



float3 cySpotShadowOffset_0(float3 plane_2, float3 normal_14, float3 towards_2, float reach_0)
{
    float _S504 = dot(plane_2, normal_14);

#line 31
    float _S505;
    if((abs(_S504)) > 0.5)
    {

#line 32
        _S505 = _S504;

#line 32
    }
    else
    {

#line 32
        _S505 = dot(plane_2, towards_2);

#line 32
    }
    bool _S506 = _S505 < 0.0;

#line 33
    float3 _S507;

#line 33
    if(_S506)
    {

#line 33
        _S507 = - plane_2;

#line 33
    }
    else
    {

#line 33
        _S507 = plane_2;

#line 33
    }
    if(_S506)
    {

#line 34
        _S505 = - _S504;

#line 34
    }
    else
    {

#line 34
        _S505 = _S504;

#line 34
    }
    float _S508 = reach_0 * slopeSine_0(plane_2, towards_2);
    float _S509 = reach_0 * slopeSine_0(normal_14, towards_2);
    float _S510 = 1.0 - _S505 * _S505;
    if(_S510 < 0.00100000004749745)
    {
        return _S507 * float3(max(_S508, _S509)) ;
    }

    float _S511 = _S508 - _S505 * _S509;
    float _S512 = _S509 - _S505 * _S508;
    if(_S512 <= 0.0)
    {
        return _S507 * float3(_S508) ;
    }
    if(_S511 <= 0.0)
    {
        return normal_14 * float3(_S509) ;
    }
    return (_S507 * float3(_S511)  + normal_14 * float3(_S512) ) / float3(_S510) ;
}


#line 898 "src/rendering/shaders/cy/frame.slang"
float2 softMapLean_0(float3 plane_3, float3 from_0, float depth_5, float3 across_0, float3 down_0, float side_5)
{

    float _S513 = dot(plane_3, from_0);
    float _S514 = 2.0 * depth_5;

#line 902
    float _S515;

#line 902
    if((abs(_S513)) < 0.00009999999747379)
    {

#line 902
        _S515 = 0.00009999999747379;

#line 902
    }
    else
    {

#line 902
        _S515 = _S513;

#line 902
    }
    return float2(dot(plane_3, across_0), dot(plane_3, down_0)) * float2((_S514 / (side_5 * _S515))) ;
}


#line 1020
float softMapVisibility_1(const CySoftMap_0 thread* map_10, KernelContext_0 thread* kernelContext_61)
{

#line 1020
    float _S516 = softMapEdge_0(map_10, kernelContext_61);


    if(_S516 <= 0.0)
    {
        return 1.0;
    }
    if(_S516 <= 1.83000004291534424)
    {

#line 1027
        float _S517 = softMapTent_0(map_10, kernelContext_61);

        return _S517;
    }

#line 1029
    float _S518;

    if((1.25 * _S516) <= 3.5)
    {

#line 1031
        float _S519 = softMapDisc_0(map_10, _S516, kernelContext_61);

#line 1031
        _S518 = _S519;

#line 1031
    }
    else
    {

#line 1031
        float _S520 = softMapDisc_1(map_10, _S516, kernelContext_61);

#line 1031
        _S518 = _S520;

#line 1031
    }

#line 1031
    return _S518;
}


#line 1282
float spotShadowDepth_0(uint map_11, int2 texel_7, KernelContext_0 thread* kernelContext_62)
{

#line 1282
    float4 _S521 = cyMaterialLoadTexture_0(kernelContext_62->cyFrameView_0->frame_0->spotShadowControl_0.x, uint2(int2(int(map_11 % 4U), int(map_11 / 4U)) * int2(int(512))  + clamp(texel_7, int2(int(0), int(0)), int2(int(511), int(511)))), kernelContext_62);

#line 1288
    return _S521.x;
}


#line 1302
float spotShadowVisibility_0(uint map_12, float3 relativePosition_18, const CySpotReceiver_0 thread* receiver_7, float3 towards_3, float3 lamp_0, KernelContext_0 thread* kernelContext_63)
{

#line 1303
    bool _S522;

    if(map_12 >= (min(kernelContext_63->cyFrameView_0->frame_0->spotShadowControl_0.y, 8U)))
    {

#line 1305
        _S522 = true;

#line 1305
    }
    else
    {

#line 1305
        _S522 = (kernelContext_63->cyFrameView_0->frame_0->spotShadowControl_0.x) == 4294967295U;

#line 1305
    }

#line 1305
    if(_S522)
    {

        return 1.0;
    }
    uint _S523 = map_12 * 4U;
    float4 _S524 = kernelContext_63->cyFrameView_0->frame_0->spotShadowToClip_0[_S523];
    float4 _S525 = kernelContext_63->cyFrameView_0->frame_0->spotShadowToClip_0[_S523 + 1U];
    float4 _S526 = kernelContext_63->cyFrameView_0->frame_0->spotShadowToClip_0[_S523 + 2U];
    float4 _S527 = kernelContext_63->cyFrameView_0->frame_0->spotShadowToClip_0[_S523 + 3U];
    float _S528 = dot(kernelContext_63->cyFrameView_0->frame_0->spotShadowToClip_0[_S523 + 3U], float4(relativePosition_18, 1.0));
    if(_S528 <= 0.0)
    {
        return 1.0;
    }


    float3 _S529 = _S524.xyz;

#line 1322
    float _S530 = max(dot(_S529, _S529), 9.999999960041972e-13);

#line 1322
    float _S531 = 2.0 * _S528 * rsqrt(_S530) / 512.0;

)cy_msl",
    R"cy_msl(#line 1322
    float3 _S532 = receiver_7->plane_0;

    float4 _S533 = float4(relativePosition_18 + (cySpotShadowOffset_0(receiver_7->plane_0, receiver_7->normal_4, towards_3, 2.0) + towards_3 * float3(0.5) ) * float3(_S531) , 1.0);
    float _S534 = dot(_S524, _S533);

#line 1325
    float _S535 = dot(_S525, _S533);

#line 1325
    float _S536 = dot(_S526, _S533);

#line 1325
    float _S537 = dot(_S527, _S533);
    if(_S537 <= 0.0)
    {
        return 1.0;
    }
    float3 _S538 = float3(_S534, _S535, _S536) / float3(_S537) ;
    float _S539 = _S538.x;

#line 1331
    if((abs(_S539)) > 1.0)
    {

#line 1331
        _S522 = true;

#line 1331
    }
    else
    {

#line 1331
        _S522 = (abs(_S538.y)) > 1.0;

#line 1331
    }

#line 1331
    if(_S522)
    {
        return 1.0;
    }
    float2 _S540 = float2(_S539 * 0.5 + 0.5, 0.5 - _S538.y * 0.5) * float2(512.0)  - float2(0.5) ;
    uint _S541 = map_12 % 4U;

#line 1336
    float _S542 = kernelContext_63->cyFrameView_0->frame_0->spotShadowSizes_0[map_12 / 4U][_S541];
    if(cySizedLights_0())
    {

#line 1337
        _S522 = _S542 > 0.0;

#line 1337
    }
    else
    {

#line 1337
        _S522 = false;

#line 1337
    }

#line 1337
    if(_S522)
    {

        float3 _S543 = _S527.xyz;
        float _S544 = _S538.z;

#line 1341
        float _S545 = max(_S544 - dot(_S526.xyz, _S543) / max(dot(_S543, _S543), 9.999999960041972e-13), 9.99999971718068537e-10);
        thread CySoftMap_0 soft_1;
        (&soft_1)->slot_2 = kernelContext_63->cyFrameView_0->frame_0->spotShadowControl_0.x;
        (&soft_1)->blocks_0 = kernelContext_63->cyFrameView_0->frame_0->spotShadowControl_0.z;
        (&soft_1)->corner_0 = int2(int(_S541), int(map_12 / 4U)) * int2(int(512)) ;

        (&soft_1)->side_0 = int(512);
        (&soft_1)->at_0 = _S540;
        (&soft_1)->reference_0 = _S544;
        (&soft_1)->step_0 = _S545 * _S531 / _S528;
        (&soft_1)->slope_0 = 0.5 * _S542 / (_S531 * _S545);
        (&soft_1)->widest_0 = 16.0;

#line 1352
        float3 _S546 = float3(_S530) ;


        (&soft_1)->lean_0 = softMapLean_0(_S532, relativePosition_18 - lamp_0, _S545 * _S528, _S529 / _S546, - _S525.xyz / _S546, 512.0);

#line 1355
        thread CySoftMap_0 _S547 = soft_1;

#line 1355
        float _S548 = softMapVisibility_1(&_S547, kernelContext_63);

        return _S548;
    }
    float2 _S549 = floor(_S540);
    float2 _S550 = _S540 - _S549;

    float _S551 = _S550.x;

#line 1362
    float4 _S552 = float4(3.0) ;

#line 1362
    float4 _S553 = float4(1.0 - _S551, 1.0, 1.0, _S551) / _S552;
    float _S554 = _S550.y;

#line 1363
    float4 _S555 = float4(1.0 - _S554, 1.0, 1.0, _S554) / _S552;

#line 1363
    int y_8 = int(0);

#line 1363
    float visible_7 = 0.0;

    for(;;)
    {

#line 1365
        if(y_8 < int(4))
        {
        }
        else
        {

#line 1365
            break;
        }

#line 1365
        int x_10 = int(0);

        for(;;)
        {

#line 1367
            if(x_10 < int(4))
            {
            }
            else
            {

#line 1367
                break;
            }

#line 1367
            float _S556 = spotShadowDepth_0(map_12, int2(_S549) + int2(x_10 - int(1), y_8 - int(1)), kernelContext_63);

#line 1367
            float _S557;


            if((_S538.z) >= _S556)
            {

#line 1370
                _S557 = _S553[x_10] * _S555[y_8];

#line 1370
            }
            else
            {

#line 1370
                _S557 = 0.0;

#line 1370
            }

#line 1370
            float visible_8 = visible_7 + _S557;

#line 1367
            x_10 = x_10 + int(1);

#line 1367
            visible_7 = visible_8;

#line 1367
        }

#line 1365
        y_8 = y_8 + int(1);

#line 1365
    }

#line 1373
    return visible_7;
}


#line 1384
float4 cyLampFace_0(float3 from_1)
{
    float3 _S558 = abs(from_1);
    float _S559 = _S558.x;

#line 1387
    float _S560 = _S558.y;

#line 1387
    bool _S561;

#line 1387
    if(_S559 >= _S560)
    {

#line 1387
        _S561 = _S559 >= (_S558.z);

#line 1387
    }
    else
    {

#line 1387
        _S561 = false;

#line 1387
    }

#line 1387
    float4 _S562;

#line 1387
    if(_S561)
    {
        if((from_1.x) >= 0.0)
        {

#line 1389
            _S562 = float4(- from_1.z, from_1.y, _S559, 0.0);

#line 1389
        }
        else
        {

#line 1389
            _S562 = float4(from_1.z, from_1.y, _S559, 1.0);

#line 1389
        }

#line 1389
        return _S562;
    }

    float _S563 = _S558.z;

#line 1392
    if(_S560 >= _S563)
    {
        if((from_1.y) >= 0.0)
        {

#line 1394
            _S562 = float4(- from_1.x, from_1.z, _S560, 2.0);

#line 1394
        }
        else
        {

#line 1394
            _S562 = float4(from_1.x, from_1.z, _S560, 3.0);

#line 1394
        }

#line 1394
        return _S562;
    }

    if((from_1.z) >= 0.0)
    {

#line 1397
        _S562 = float4(from_1.x, from_1.y, _S563, 4.0);

#line 1397
    }
    else
    {

#line 1397
        _S562 = float4(- from_1.x, from_1.y, _S563, 5.0);

#line 1397
    }

#line 1397
    return _S562;
}


#line 907
float3 cyLampFacePlace_0(int face_0, float2 at_3, float along_0)
{
    switch(face_0)
    {
    case int(0):
        {

#line 911
            return float3(along_0, at_3.y, - at_3.x);
        }
    case int(1):
        {

#line 912
            return float3(- along_0, at_3.y, at_3.x);
        }
    case int(2):
        {

#line 913
            return float3(- at_3.x, along_0, at_3.y);
        }
    case int(3):
        {

#line 914
            return float3(at_3.x, - along_0, at_3.y);
        }
    case int(4):
        {

#line 915
            return float3(at_3.x, at_3.y, along_0);
        }
    default:
        {

#line 916
            return float3(- at_3.x, at_3.y, - along_0);
        }
    }

#line 916
}


#line 1402
float lampShadowVisibility_0(const Light_0 thread* lamp_1, float3 relativePosition_19, const CySpotReceiver_0 thread* receiver_8, float3 towards_4, KernelContext_0 thread* kernelContext_64)
{

#line 1403
    bool _S564;

    if(!cySizedLights_0())
    {

#line 1405
        _S564 = true;

#line 1405
    }
    else
    {

#line 1405
        _S564 = (lamp_1->shapeWord_0) >= (min(kernelContext_64->cyFrameView_0->frame_0->lampShadowControl_0.y, 32U));

#line 1405
    }
    if(_S564)
    {

#line 1406
        _S564 = true;

#line 1406
    }
    else
    {

#line 1406
        _S564 = (kernelContext_64->cyFrameView_0->frame_0->lampShadowControl_0.x) == 4294967295U;

#line 1406
    }

#line 1405
    if(_S564)
    {


        return 1.0;
    }
    uint4 _S565 = kernelContext_64->cyFrameView_0->frame_0->lampShadows_0[lamp_1->shapeWord_0];
    uint _S566 = kernelContext_64->cyFrameView_0->frame_0->lampShadows_0[lamp_1->shapeWord_0].y;

#line 1412
    if(_S566 == 0U)
    {
        return 1.0;
    }
    float _S567 = float(_S566);

    float3 _S568 = relativePosition_19 - lamp_1->positionRelativeToCamera_0;

    float _S569 = 2.0 * max(max(abs(_S568.x), abs(_S568.y)), abs(_S568.z)) / (0.921875 * _S567);

#line 1420
    float3 _S570 = receiver_8->plane_0;

    float4 _S571 = cyLampFace_0(_S568 + (cySpotShadowOffset_0(receiver_8->plane_0, receiver_8->normal_4, towards_4, 2.0) + towards_4 * float3(0.5) ) * float3(_S569) );
    float _S572 = _S571.z;

#line 1423
    if(_S572 <= 0.10000000149011612)
    {
        return 1.0;
    }
    float2 _S573 = _S571.xy * float2((0.921875 / _S572)) ;
    float _S574 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612);
    float _S575 = _S574 * (lamp_1->range_0 / _S572 - 1.0);

    float _S576 = _S574 * lamp_1->range_0 * _S569 / (_S572 * _S572);
    uint _S577 = uint(_S571.w);
    uint _S578 = _S565.x;

#line 1433
    uint2 _S579 = uint2(_S578 & 65535U, _S578 >> 16U) + uint2(_S577 % 3U, _S577 / 3U) * uint2(_S566) ;

    thread CySoftMap_0 soft_2;
    (&soft_2)->slot_2 = kernelContext_64->cyFrameView_0->frame_0->lampShadowControl_0.x;
    (&soft_2)->blocks_0 = kernelContext_64->cyFrameView_0->frame_0->spotShadowControl_0.z;
    (&soft_2)->corner_0 = int2(_S579);
    (&soft_2)->side_0 = int(_S566);
    (&soft_2)->at_0 = float2(_S573.x * 0.5 + 0.5, 0.5 - _S573.y * 0.5) * float2(_S567)  - float2(0.5) ;
    (&soft_2)->reference_0 = _S575;
    (&soft_2)->step_0 = _S576;
    float _S580 = _S575 + _S574;

#line 1443
    (&soft_2)->slope_0 = 0.5 * (as_type<float>((_S565.z))) / (_S569 * _S580);
    (&soft_2)->widest_0 = _S567 * 0.03125;

    int _S581 = int(_S577);

#line 1446
    float3 _S582 = float3(0.921875) ;

#line 1445
    (&soft_2)->lean_0 = softMapLean_0(_S570, _S568, _S580 * _S572, cyLampFacePlace_0(_S581, float2(1.0, 0.0), 0.0) / _S582, cyLampFacePlace_0(_S581, float2(0.0, -1.0), 0.0) / _S582, _S567);

#line 1445
    thread CySoftMap_0 _S583 = soft_2;

#line 1445
    float _S584 = softMapVisibility_1(&_S583, kernelContext_64);



    return mix(1.0, _S584, (as_type<float>((_S565.w))));
}


#line 1564
LightSample_0 shadowedLightSample_0(uint index_16, float3 relativePosition_20, const CySpotReceiver_0 thread* receiver_9, const CyBakedLights_0 thread* baked_2, KernelContext_0 thread* kernelContext_65)
{

#line 1565
    thread Light_0 _S585 = kernelContext_65->cyFrameView_0->lights_0[index_16];

#line 1565
    LightSample_0 _S586 = evaluateLight_0(&_S585, relativePosition_20);

    thread LightSample_0 sample_1 = _S586;

#line 1567
    float visibility_1;
    if(baked_2->active_0)
    {

#line 1568
        float _S587 = bakedLightFactor_0(index_16, baked_2->mask_0, kernelContext_65);

#line 1568
        visibility_1 = _S587;

#line 1568
    }
    else
    {

#line 1568
        visibility_1 = 1.0;

#line 1568
    }

#line 1568
    bool _S588;

    if(receiver_9->active_1)
    {

#line 1570
        _S588 = ((&sample_1)->attenuation_0) > 0.0;

#line 1570
    }
    else
    {

#line 1570
        _S588 = false;

#line 1570
    }

#line 1570
    if(_S588)
    {

#line 1570
        _S588 = (dot(receiver_9->normal_4, (&sample_1)->direction_1)) > 0.0;

#line 1570
    }
    else
    {

#line 1570
        _S588 = false;

#line 1570
    }

#line 1570
    if(_S588)
    {
        if((kernelContext_65->cyFrameView_0->lights_0[index_16].kind_0) == 2U)
        {

#line 1572
            float _S589 = spotShadowVisibility_0(kernelContext_65->cyFrameView_0->lights_0[index_16].shapeWord_0, relativePosition_20, receiver_9, (&sample_1)->direction_1, kernelContext_65->cyFrameView_0->lights_0[index_16].positionRelativeToCamera_0, kernelContext_65);

#line 1572
            visibility_1 = min(visibility_1, _S589);

#line 1572
        }
        else
        {

#line 1579
            if((kernelContext_65->cyFrameView_0->lights_0[index_16].kind_0) == 1U)
            {

#line 1579
                thread Light_0 _S590 = kernelContext_65->cyFrameView_0->lights_0[index_16];

#line 1579
                float _S591 = lampShadowVisibility_0(&_S590, relativePosition_20, receiver_9, (&sample_1)->direction_1, kernelContext_65);

#line 1579
                visibility_1 = min(visibility_1, _S591);

#line 1579
            }

#line 1572
        }

#line 1570
    }

#line 1585
    if(visibility_1 != 1.0)
    {
        (&sample_1)->illuminance_0 = (&sample_1)->illuminance_0 * float3(visibility_1) ;

#line 1585
    }



    return sample_1;
}


#line 1718
float3 accumulateLights_0(const Surface_0 thread* surface_6, float3 relativePosition_21, float3 normal_15, float3 viewDir_2, float2 fragmentCentre_7, uint instanceFlags_4, const CyBakedLights_0 thread* baked_3, KernelContext_0 thread* kernelContext_66)
{

#line 1719
    bool _S592;

#line 1719
    float2 _S593 = frameClusterPixel_0(instanceFlags_4, relativePosition_21, fragmentCentre_7, kernelContext_66);

#line 1719
    CySpotReceiver_0 _S594 = spotReceiverOf_0(instanceFlags_4, relativePosition_21, normal_15, kernelContext_66);



    float3 _S595 = float3(0.0) ;
    uint _S596 = kernelContext_66->cyFrameView_0->frame_0->counts_0.x;

#line 1739
    bool _S597 = ((kernelContext_66->cyFrameView_0->frame_0->directionalLights_0.w) & 2147483648U) != 0U;

#line 1739
    uint _S598;
    if(_S597)
    {

#line 1740
        _S598 = min((kernelContext_66->cyFrameView_0->frame_0->directionalLights_0.w) & 255U, 3U);

#line 1740
    }
    else
    {

#line 1740
        _S598 = _S596;

#line 1740
    }

#line 1740
    uint slot_8 = 0U;

#line 1740
    float3 lit_3 = _S595;
    for(;;)
    {

#line 1741
        if(slot_8 < _S598)
        {
        }
        else
        {

#line 1741
            break;
        }

#line 1741
        uint _S599;

        if(_S597)
        {

#line 1743
            _S599 = kernelContext_66->cyFrameView_0->frame_0->directionalLights_0[slot_8];

#line 1743
        }
        else
        {

#line 1743
            _S599 = slot_8;

#line 1743
        }
        if(!_S597)
        {

#line 1744
            _S592 = (kernelContext_66->cyFrameView_0->lights_0[_S599].kind_0) != 0U;

#line 1744
        }
        else
        {

#line 1744
            _S592 = false;

#line 1744
        }

#line 1744
        if(_S592)
        {
            slot_8 = slot_8 + 1U;

#line 1741
            continue;
        }

#line 1741
        float3 _S600 = directionalContribution_0(_S599, surface_6, relativePosition_21, normal_15, viewDir_2, fragmentCentre_7, instanceFlags_4, baked_3, kernelContext_66);

#line 1741
        lit_3 = lit_3 + _S600;

#line 1741
        slot_8 = slot_8 + 1U;

#line 1741
    }

#line 1741
    LocalLightWalk_0 _S601 = localLightWalk_0(relativePosition_21, _S593, fragmentCentre_7, kernelContext_66);

#line 1741
    float3 sampled_0;

#line 1758
    if(_S601.stochastic_0)
    {

#line 1758
        float4 _S602 = cyMaterialSampleTextureLevel_0(kernelContext_66->cyFrameView_0->frame_0->lightingControl_0.y, fragmentCentre_7 * kernelContext_66->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_66);

#line 1758
        sampled_0 = surface_6->albedo_0 * float3((1.0 - surface_6->metallic_0))  * float3(0.31830987334251404)  * _S602.xyz;

#line 1758
    }
    else
    {

#line 1758
        sampled_0 = _S595;

#line 1758
    }

#line 1758
    slot_8 = 0U;

#line 1764
    for(;;)
    {

#line 1764
        if(slot_8 < (_S601.count_4))
        {
        }
        else
        {

#line 1764
            break;
        }

#line 1764
        thread LocalLightWalk_0 _S603 = _S601;

#line 1764
        uint _S604 = localLightIndex_0(&_S603, slot_8, kernelContext_66);


        if(_S604 >= _S596)
        {

#line 1767
            _S592 = true;

#line 1767
        }
        else
        {

#line 1767
            _S592 = (kernelContext_66->cyFrameView_0->lights_0[_S604].kind_0) == 0U;

#line 1767
        }

#line 1767
        bool _S605;

#line 1767
        if(_S592)
        {

#line 1767
            _S605 = true;

#line 1767
        }
        else
        {

#line 1767
            _S605 = (kernelContext_66->cyFrameView_0->lights_0[_S604].kind_0) == 8U;

#line 1767
        }

#line 1767
        if(_S605)
        {

            slot_8 = slot_8 + 1U;

#line 1764
            continue;
        }

#line 1776
        float3 _S606 = kernelContext_66->cyFrameView_0->lights_0[_S604].positionRelativeToCamera_0 - relativePosition_21;

#line 1776
        bool _S607;
        if(_S601.clustered_0)
        {

#line 1777
            _S607 = (dot(_S606, _S606)) >= (kernelContext_66->cyFrameView_0->lights_0[_S604].range_0 * kernelContext_66->cyFrameView_0->lights_0[_S604].range_0);

#line 1777
        }
        else
        {

#line 1777
            _S607 = false;

#line 1777
        }

#line 1777
        if(_S607)
        {
            slot_8 = slot_8 + 1U;

#line 1764
            continue;
        }

#line 1781
        if(isAreaLight_0(kernelContext_66->cyFrameView_0->lights_0[_S604].kind_0))
        {

#line 1781
            AreaShading_0 _S608 = frameAreaShading_0(_S604, surface_6, relativePosition_21, normal_15, viewDir_2, kernelContext_66);


            if(_S601.stochastic_0)
            {

#line 1784
)cy_msl",
    R"cy_msl(                sampled_0 = sampled_0 + _S608.specular_0 * float3(_S601.weight_3) ;


                slot_8 = slot_8 + 1U;

#line 1764
                continue;
            }

#line 1764
            float _S609;

#line 1790
            if(baked_3->active_0)
            {

#line 1790
                float _S610 = bakedLightFactor_0(_S604, baked_3->mask_0, kernelContext_66);

#line 1790
                _S609 = _S610;

#line 1790
            }
            else
            {

#line 1790
                _S609 = 1.0;

#line 1790
            }

#line 1790
            lit_3 = lit_3 + (_S608.diffuse_0 + _S608.specular_0) * float3(_S609) ;

            slot_8 = slot_8 + 1U;

#line 1764
            continue;
        }

#line 1794
        if(_S601.stochastic_0)
        {

#line 1794
            thread Light_0 _S611 = kernelContext_66->cyFrameView_0->lights_0[_S604];

#line 1794
            LightSample_0 _S612 = evaluateLight_0(&_S611, relativePosition_21);

#line 1794
            sampled_0 = sampled_0 + specularGgx_0(normal_15, viewDir_2, _S612.direction_1, surface_6->roughness_0, computeF0_0(surface_6->albedo_0, surface_6->metallic_0)) * _S612.illuminance_0 * float3(saturate(dot(normal_15, _S612.direction_1)))  * float3(_S601.weight_3) ;

#line 1801
            slot_8 = slot_8 + 1U;

#line 1764
            continue;
        }

#line 1764
        thread CySpotReceiver_0 _S613 = _S594;

#line 1764
        LightSample_0 _S614 = shadowedLightSample_0(_S604, relativePosition_21, &_S613, baked_3, kernelContext_66);

#line 1764
        thread LightSample_0 _S615 = _S614;

#line 1764
        float3 _S616 = shadeSurfaceWithLight_0(surface_6, normal_15, viewDir_2, &_S615);

#line 1764
        lit_3 = lit_3 + _S616;

#line 1764
        slot_8 = slot_8 + 1U;

#line 1764
    }

#line 1806
    if(_S601.stochastic_0)
    {

#line 1806
        lit_3 = lit_3 + sampled_0;

#line 1806
    }

#line 1806
    return lit_3;
}


#line 2128
float3 lightmapAmbient_0(float2 uv_19, float3 normal_16, KernelContext_0 thread* kernelContext_67)
{

#line 2128
    float4 _S617 = cyMaterialSampleTexture_0(kernelContext_67->cyFrameView_0->frame_0->lightmapControl_0.x, uv_19, kernelContext_67);


    uint _S618 = kernelContext_67->cyFrameView_0->frame_0->lightmapControl_0.w;
    if(_S618 == 2U)
    {

#line 2132
        float4 _S619 = cyMaterialSampleTexture_0(kernelContext_67->cyFrameView_0->frame_0->lightmapControl_0.y, uv_19, kernelContext_67);



        return _S617.xyz * float3((max(0.0, 1.0 + dot(_S619.xyz, normal_16)) / max(_S619.w, 0.00100000004749745))) ;
    }
    if(_S618 == 3U)
    {

#line 2138
        float4 _S620 = cyMaterialSampleTexture_0(kernelContext_67->cyFrameView_0->frame_0->lightmapControl_0.y, uv_19, kernelContext_67);

#line 2138
        float4 _S621 = cyMaterialSampleTexture_0(kernelContext_67->cyFrameView_0->frame_0->lightmapControl_0.z, uv_19, kernelContext_67);



        return float3(max(0.0, _S617.w + dot(_S617.xyz, normal_16)), max(0.0, _S620.w + dot(_S620.xyz, normal_16)), max(0.0, _S621.w + dot(_S621.xyz, normal_16)));
    }


    return _S617.xyz;
}


#line 1890
float4 probeVolumeTexel_0(uint3 probe_0, uint texel_8, KernelContext_0 thread* kernelContext_68)
{
    uint3 _S622 = kernelContext_68->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    uint _S623 = _S622.y;

#line 1894
    float4 _S624 = cyMaterialSampleTextureLevel_0(kernelContext_68->cyFrameView_0->frame_0->probeVolumeControl_0.x, (float2(float(probe_0.x * 5U + texel_8), float(probe_0.y + _S623 * probe_0.z)) + float2(0.5) ) / float2(float(_S622.x * 5U), float(_S623 * _S622.z)), 0.0, kernelContext_68);


    return _S624;
}



float probeVisibility_0(float4 distances0_0, float4 distances1_0, float3 probePosition_0, float3 position_2, float3 normal_17, float3 query_0, KernelContext_0 thread* kernelContext_69)
{

    float3 _S625 = probePosition_0 - position_2;
    float _S626 = dot(_S625, _S625);

#line 1906
    float3 _S627;
    if(_S626 > 9.999999960041972e-13)
    {

#line 1907
        _S627 = _S625 * float3(rsqrt(_S626)) ;

#line 1907
    }
    else
    {

#line 1907
        _S627 = normal_17;

#line 1907
    }
    float _S628 = max(0.00009999999747379, (dot(_S627, normal_17) + 1.0) * 0.5);
    float _S629 = _S628 * _S628 + 0.20000000298023224;



    float3 _S630 = query_0 - probePosition_0;

#line 1913
    float _S631;
    if((_S630.x) >= 0.0)
    {

#line 1914
        _S631 = distances0_0.y;

#line 1914
    }
    else
    {

#line 1914
        _S631 = distances0_0.z;

#line 1914
    }

#line 1914
    float _S632;
    if((_S630.y) >= 0.0)
    {

#line 1915
        _S632 = distances0_0.w;

#line 1915
    }
    else
    {

#line 1915
        _S632 = distances1_0.x;

#line 1915
    }

#line 1915
    float _S633;
    if((_S630.z) >= 0.0)
    {

#line 1916
        _S633 = distances1_0.y;

#line 1916
    }
    else
    {

#line 1916
        _S633 = distances1_0.z;

#line 1916
    }

#line 1916
    float3 _S634 = float3(kernelContext_69->cyFrameView_0->frame_0->probeVolumeParams_0.z) ;

    float3 _S635 = saturate((float3(_S631, _S632, _S633) + _S634 - abs(_S630)) / _S634);
    return _S629 * min(_S635.x, min(_S635.y, _S635.z));
}



float3 probeVolumeAmbient_0(float3 position_3, float3 normal_18, float3 flat_0, KernelContext_0 thread* kernelContext_70)
{
    uint3 _S636 = kernelContext_70->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    float3 _S637 = position_3 + normal_18 * float3(kernelContext_70->cyFrameView_0->frame_0->probeVolumeParams_0.y) ;

#line 1928
    float3 _S638 = float3(kernelContext_70->cyFrameView_0->frame_0->probeVolumeOrigin_0.w) ;
    float3 _S639 = (_S637 - kernelContext_70->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz) / _S638;

#line 1929
    float3 _S640 = float3(1.0) ;
    float3 _S641 = float3(_S636) - _S640;
    float3 _S642 = float3(0.0) ;

#line 1931
    float3 _S643 = max(max(- _S639, _S639 - _S641), _S642);
    float _S644 = saturate(1.0 - max(_S643.x, max(_S643.y, _S643.z)));
    if(_S644 <= 0.0)
    {
        return flat_0;
    }
    float3 _S645 = clamp(_S639, _S642, _S641);
    uint3 _S646 = min(uint3(floor(_S645)), uint3(max(int3(_S636) - int3(int(2)) , int3(int(0)) )));
    float3 _S647 = _S645 - float3(_S646);


    float4 _S648 = float4(0.28209498524665833, 0.32573533058166504 * normal_18.y, 0.32573533058166504 * normal_18.z, 0.32573533058166504 * normal_18.x);

#line 1942
    uint corner_4 = 0U;

#line 1942
    float3 total_0 = _S642;

#line 1942
    float weightSum_0 = 0.0;



    for(;;)
    {

#line 1946
        if(corner_4 < 8U)
        {
        }
        else
        {

#line 1946
            break;
        }
        uint3 _S649 = uint3(corner_4 & 1U, (corner_4 >> 1U) & 1U, (corner_4 >> 2U) & 1U);
        uint3 _S650 = min(_S646 + _S649, _S636 - uint3(1U) );
        float3 _S651 = float3(_S649);
        float3 _S652 = _S651 * _S647 + (_S640 - _S651) * (_S640 - _S647);

#line 1951
        float4 _S653 = probeVolumeTexel_0(_S650, 3U, kernelContext_70);

        float _S654 = _S652.x * _S652.y * _S652.z * _S653.x;
        if(_S654 <= 0.0)
        {
            corner_4 = corner_4 + 1U;

#line 1946
            continue;
        }

#line 1946
        float4 _S655 = probeVolumeTexel_0(_S650, 4U, kernelContext_70);

#line 1946
        float _S656 = probeVisibility_0(_S653, _S655, kernelContext_70->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz + float3(_S650) * _S638, position_3, normal_18, _S637, kernelContext_70);

#line 1961
        float _S657 = _S654 * _S656;

#line 1961
        float4 _S658 = probeVolumeTexel_0(_S650, 0U, kernelContext_70);
        float _S659 = dot(_S658, _S648);

#line 1962
        float4 _S660 = probeVolumeTexel_0(_S650, 1U, kernelContext_70);
        float _S661 = dot(_S660, _S648);

#line 1963
        float4 _S662 = probeVolumeTexel_0(_S650, 2U, kernelContext_70);



        float weightSum_1 = weightSum_0 + _S657;

#line 1967
        total_0 = total_0 + max(float3(_S659, _S661, dot(_S662, _S648)) * float3(kernelContext_70->cyFrameView_0->frame_0->probeVolumeParams_0.x) , _S642) * float3(_S657) ;

#line 1967
        weightSum_0 = weightSum_1;

#line 1946
        corner_4 = corner_4 + 1U;

#line 1946
    }

#line 1969
    if(weightSum_0 > 9.99999997475242708e-07)
    {

#line 1969
        total_0 = total_0 / float3(weightSum_0) ;

#line 1969
    }
    else
    {

#line 1969
        total_0 = flat_0;

#line 1969
    }
    return mix(flat_0, total_0, float3(_S644) );
}


#line 1824
float3 frameGiSample_0(uint slot_9, float2 fragmentCentre_8, KernelContext_0 thread* kernelContext_71)
{

#line 1824
    float4 _S663 = cyMaterialSampleTextureLevel_0(slot_9, fragmentCentre_8 * kernelContext_71->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_71);

    return _S663.xyz;
}


#line 1835
float3 frameGiAmbient_0(bool lightmapped_4, float2 fragmentCentre_9, float3 relativePosition_22, float3 normal_19, float3 ambient_0, KernelContext_0 thread* kernelContext_72)
{

    uint _S664 = kernelContext_72->cyFrameView_0->frame_0->giControl_0.z;

#line 1838
    float3 _S665 = frameGiSample_0(kernelContext_72->cyFrameView_0->frame_0->giControl_0.x, fragmentCentre_9, kernelContext_72);

#line 1838
    float3 _S666;

    if(lightmapped_4)
    {
        if((_S664 & 2U) != 0U)
        {

#line 1842
            _S666 = _S665;

#line 1842
        }
        else
        {

#line 1842
            _S666 = ambient_0;

#line 1842
        }

#line 1842
        return _S666;
    }
    if((kernelContext_72->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
    {
        if((_S664 & 4U) != 0U)
        {
            return _S665;
        }
        if((_S664 & 1U) != 0U)
        {

#line 1850
            float3 _S667 = probeVolumeAmbient_0(relativePosition_22, normal_19, _S665, kernelContext_72);

#line 1850
            _S666 = _S667;

#line 1850
        }
        else
        {

#line 1850
            _S666 = ambient_0;

#line 1850
        }

#line 1850
        return _S666;
    }

    if((_S664 & 1U) != 0U)
    {

#line 1853
        _S666 = _S665;

#line 1853
    }
    else
    {

#line 1853
        _S666 = ambient_0;

#line 1853
    }

#line 1853
    return _S666;
}



bool frameGiAdmits_0(bool lightmapped_5, KernelContext_0 thread* kernelContext_73)
{
    uint _S668 = kernelContext_73->cyFrameView_0->frame_0->giControl_0.z;
    if(lightmapped_5)
    {
        return (_S668 & 2U) != 0U;
    }
    return (_S668 & 5U) != 0U;
}




float3 frameEnvironmentBrdf_0(float3 f0_2, float roughness_7, float normalDotView_1)
{


    float4 _S669 = float4(roughness_7)  * float4(-1.0, -0.02749999985098839, -0.57200002670288086, 0.02199999988079071) + float4(1.0, 0.04250000044703484, 1.03999996185302734, -0.03999999910593033);
    float _S670 = _S669.x;
    float2 _S671 = float2(-1.03999996185302734, 1.03999996185302734) * float2((min(_S670 * _S670, exp2(-9.27999973297119141 * normalDotView_1)) * _S670 + _S669.y))  + _S669.zw;
    return f0_2 * float3(_S671.x)  + float3(_S671.y) ;
}


#line 1811
float occlusionVisibility_0(float2 fragmentCentre_10, KernelContext_0 thread* kernelContext_74)
{

#line 1811
    float4 _S672 = cyMaterialSampleTextureLevel_0(kernelContext_74->cyFrameView_0->frame_0->occlusionControl_0.x, fragmentCentre_10 * kernelContext_74->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_74);


    return _S672.w;
}


#line 151 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyApplyFog_0(const CyFrameFogVolume_0 thread* source_12, float3 radiance_0, float3 relativePosition_23, KernelContext_0 thread* kernelContext_75)
{

#line 151
    CyFogAtPoint_0 _S673 = cyFogAt_0(source_12, relativePosition_23, kernelContext_75);


    return radiance_0 * _S673.transmittance_0 + _S673.inScattering_0;
}


#line 2348 "src/rendering/shaders/cy/frame.slang"
float4 shadeForward_0(const Surface_0 thread* resolved_0, const CyForwardVertex_0 thread* input_0, float3 around_0, KernelContext_0 thread* kernelContext_76)
{
    CyDrawInstance_0 _S674 = kernelContext_76->cyFrameView_0->drawInstances_0[input_0->drawIndex_0];
    thread Surface_0 surface_7 = *resolved_0;

#line 2351
    bool _S675;


    if((_S674.giAddress_0) != 0U)
    {

#line 2354
        _S675 = (kernelContext_76->cyFrameView_0->frame_0->lightmapControl_0.w) != 0U;

#line 2354
    }
    else
    {

#line 2354
        _S675 = false;

#line 2354
    }

#line 2354
    float2 _S676;
    if(_S675)
    {

#line 2355
        float2 _S677 = lightmapCoordinate_0(_S674.giAddress_0, input_0->lightmapUv_0, kernelContext_76);

#line 2355
        _S676 = _S677;

#line 2355
    }
    else
    {

#line 2355
        _S676 = float2(0.0) ;

#line 2355
    }

    if((kernelContext_76->cyFrameView_0->frame_0->lightmapDebug_0.x) == 1U)
    {

#line 2357
        float3 _S678 = lightmapDensityColour_0(_S675, _S676, input_0->relativePosition_1, kernelContext_76);

        return float4(_S678, 1.0);
    }
    if((kernelContext_76->cyFrameView_0->frame_0->lightmapDebug_0.x) == 2U)
    {

#line 2361
        float3 _S679 = lightmapChartColour_0(_S675, _S674.giAddress_0, _S676, kernelContext_76);

        return float4(_S679, 1.0);
    }
    if((kernelContext_76->cyFrameView_0->frame_0->lightmapDebug_0.x) == 3U)
    {

#line 2365
        float4 _S680 = cyMaterialSampleTextureLevel_0(kernelContext_76->cyFrameView_0->frame_0->lightmapDebug_0.z, input_0->position_0.xy * kernelContext_76->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_76);

#line 2371
        if((_S680.w) > 0.0)
        {
            float3 _S681 = _S680.xyz;

#line 2373
            float _S682 = frameExposureStops_1(kernelContext_76);

#line 2373
            return float4(_S681 * float3(exp2(- _S682)) , 1.0);
        }

#line 2365
    }

#line 2377
    thread float3 normal_20 = normalize(input_0->normal_1);



    if((kernelContext_76->cyFrameView_0->frame_0->decalControl_0.x) != 4294967295U)
    {

#line 2381
        applyFrameDecals_0(&surface_7, &normal_20, input_0->relativePosition_1, input_0->position_0.xy, _S674.layerMask_1, kernelContext_76);

#line 2381
    }

#line 2381
    float3 _S683 = input_0->relativePosition_1;

#line 2388
    float3 _S684 = normalize(- input_0->relativePosition_1);

#line 2388
    CyBakedLights_0 _S685 = bakedLightsOf_0(_S675, _S676, kernelContext_76);

#line 2395
    float2 _S686 = input_0->position_0.xy;

#line 2395
    thread Surface_0 _S687 = surface_7;

#line 2395
    thread CyBakedLights_0 _S688 = _S685;

#line 2395
    float3 _S689 = accumulateLights_0(&_S687, _S683, normal_20, _S684, _S686, _S674.flags_0, &_S688, kernelContext_76);

#line 2409
    float3 ambientRadiance_0 = kernelContext_76->cyFrameView_0->frame_0->ambientAndOcclusion_0.xyz;

#line 2409
    float3 ambientRadiance_1;
    if(_S675)
    {

#line 2410
        float3 _S690 = lightmapAmbient_0(_S676, normal_20, kernelContext_76);

#line 2410
        ambientRadiance_1 = _S690;

#line 2410
    }
    else
    {

        if((kernelContext_76->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
        {

#line 2414
            float3 _S691 = probeVolumeAmbient_0(_S683, normal_20, ambientRadiance_0, kernelContext_76);

#line 2414
            ambientRadiance_1 = _S691;

#line 2414
        }
        else
        {

#line 2414
            ambientRadiance_1 = ambientRadiance_0;

#line 2414
        }

#line 2410
    }

#line 2421
    float3 _S692 = float3(0.0) ;
    bool _S693 = (kernelContext_76->cyFrameView_0->frame_0->giControl_0.x) != 4294967295U;

#line 2422
    float3 indirectSpecular_0;

#line 2427
    if(_S693)
    {

#line 2427
        float3 _S694 = frameGiAmbient_0(_S675, _S686, _S683, normal_20, ambientRadiance_1, kernelContext_76);



        if((kernelContext_76->cyFrameView_0->frame_0->giControl_0.y) != 4294967295U)
        {

#line 2431
            bool _S695 = frameGiAdmits_0(_S675, kernelContext_76);

#line 2431
            _S675 = _S695;

#line 2431
        }
        else
        {

#line 2431
            _S675 = false;

)cy_msl",
    R"cy_msl(#line 2431
        }

#line 2431
        if(_S675)
        {
            float3 _S696 = frameEnvironmentBrdf_0(computeF0_0((&surface_7)->albedo_0, (&surface_7)->metallic_0), (&surface_7)->roughness_0, saturate(dot(normal_20, _S684)));

#line 2433
            float3 _S697 = frameGiSample_0(kernelContext_76->cyFrameView_0->frame_0->giControl_0.y, _S686, kernelContext_76);

#line 2433
            indirectSpecular_0 = _S697 * _S696 * float3((&surface_7)->occlusion_0) ;

#line 2431
        }
        else
        {

#line 2431
            indirectSpecular_0 = _S692;

#line 2431
        }

#line 2431
        ambientRadiance_1 = _S694;

#line 2427
    }
    else
    {

#line 2427
        indirectSpecular_0 = _S692;

#line 2427
    }

#line 2440
    float3 ambient_1 = (&surface_7)->albedo_0 * ambientRadiance_1 * float3((&surface_7)->occlusion_0) ;

#line 2440
    float3 color_1;

#line 2440
    float3 ambient_2;
    if((kernelContext_76->cyFrameView_0->frame_0->occlusionControl_0.x) != 4294967295U)
    {

#line 2441
        float _S698 = occlusionVisibility_0(_S686, kernelContext_76);

#line 2441
        float3 _S699 = float3(_S698) ;


        float3 ambient_3 = ambient_1 * _S699;

        float3 indirectSpecular_1 = indirectSpecular_0 * _S699;
        if((kernelContext_76->cyFrameView_0->frame_0->occlusionControl_0.y) != 0U)
        {

#line 2447
            color_1 = _S689 * float3(mix(1.0, _S698, (as_type<float>((kernelContext_76->cyFrameView_0->frame_0->occlusionControl_0.z))))) ;

#line 2447
        }
        else
        {

#line 2447
            color_1 = _S689;

#line 2447
        }

#line 2447
        ambient_2 = ambient_3;

#line 2447
        indirectSpecular_0 = indirectSpecular_1;

#line 2441
    }
    else
    {

#line 2441
        color_1 = _S689;

#line 2441
        ambient_2 = ambient_1;

#line 2441
    }

#line 2453
    float3 color_2 = color_1 + (&surface_7)->emission_0 + ambient_2;
    if(_S693)
    {

#line 2454
        color_1 = color_2 + indirectSpecular_0;

#line 2454
    }
    else
    {

#line 2454
        color_1 = color_2;

#line 2454
    }

#line 2461
    if((kernelContext_76->cyFrameView_0->frame_0->volumetricFogControl_0.x) != 4294967295U)
    {
        thread CyFrameFogVolume_0 fog_0;
        (&fog_0)->slot_0 = kernelContext_76->cyFrameView_0->frame_0->volumetricFogControl_0.x;

#line 2464
        thread CyFrameFogVolume_0 _S700 = fog_0;

#line 2464
        float3 _S701 = cyApplyFog_0(&_S700, color_1, _S683, kernelContext_76);

#line 2464
        color_1 = _S701;

#line 2461
    }

#line 2467
    return float4(color_1, (&surface_7)->opacity_0);
}


#line 555
uint readMaterialUint_0(uint material_1, uint wordOffset_0, KernelContext_0 thread* kernelContext_77)
{
    return kernelContext_77->cyFrameView_0->materialWords_0[material_1 * kernelContext_77->cyFrameView_0->frame_0->counts_0.y + wordOffset_0];
}


#line 565
uint materialTextureSlot_0(uint material_2, uint wordOffset_1, KernelContext_0 thread* kernelContext_78)
{
    if(wordOffset_1 == 4294967295U)
    {
        return 4294967295U;
    }

#line 569
    uint _S702 = readMaterialUint_0(material_2, wordOffset_1, kernelContext_78);

    return _S702;
}


#line 639
float3 surfaceNormalOf_0(uint material_3, const CyForwardVertex_0 thread* input_1, KernelContext_0 thread* kernelContext_79)
{
    float3 _S703 = normalize(input_1->normal_1);

#line 641
    uint _S704 = materialTextureSlot_0(material_3, kernelContext_79->cyFrameView_0->frame_0->materialTextures_0.y, kernelContext_79);

    if(_S704 == 4294967295U)
    {
        return _S703;
    }

#line 645
    float2 _S705 = input_1->uv_5;

#line 645
    float4 _S706 = cyMaterialSampleTexture_0(_S704, input_1->uv_5, kernelContext_79);

    float3 _S707 = _S706.xyz * float3(2.0)  - float3(1.0) ;
    float3 _S708 = dfdx(input_1->relativePosition_1);

    float2 _S709 = dfdx(_S705);
    float2 _S710 = dfdy(_S705);
    float3 _S711 = cross(dfdy(input_1->relativePosition_1), _S703);
    float3 _S712 = cross(_S703, _S708);

#line 653
    float _S713;
    if((dot(_S708, _S711)) < 0.0)
    {

#line 654
        _S713 = -1.0;

#line 654
    }
    else
    {

#line 654
        _S713 = 1.0;

#line 654
    }
    float3 _S714 = (_S711 * float3(_S709.x)  + _S712 * float3(_S710.x) ) * float3(_S713) ;
    float3 _S715 = (_S711 * float3(_S709.y)  + _S712 * float3(_S710.y) ) * float3(_S713) ;
    float _S716 = max(dot(_S714, _S714), dot(_S715, _S715));
    if(_S716 <= 0.0)
    {
        return _S703;
    }
    float _S717 = rsqrt(_S716);
    return normalize(_S714 * float3((_S707.x * _S717))  - _S715 * float3((_S707.y * _S717))  + _S703 * float3(_S707.z) );
}


#line 88 "src/rendering/shaders/cy/material.slang"
Surface_0 defaultSurface_0()
{
    thread Surface_0 surface_8;
    (&surface_8)->albedo_0 = float3(0.5) ;
    (&surface_8)->normal_0 = float3(0.0, 0.0, 1.0);
    (&surface_8)->roughness_0 = 0.5;
    (&surface_8)->metallic_0 = 0.0;
    (&surface_8)->emission_0 = float3(0.0) ;
    (&surface_8)->occlusion_0 = 1.0;
    (&surface_8)->opacity_0 = 1.0;
    return surface_8;
}


#line 545 "src/rendering/shaders/cy/frame.slang"
float3 readMaterialFloat3_0(uint material_4, uint wordOffset_2, KernelContext_0 thread* kernelContext_80)
{
    uint _S718 = material_4 * kernelContext_80->cyFrameView_0->frame_0->counts_0.y + wordOffset_2;
    return float3((as_type<float>((kernelContext_80->cyFrameView_0->materialWords_0[_S718]))), (as_type<float>((kernelContext_80->cyFrameView_0->materialWords_0[_S718 + 1U]))), (as_type<float>((kernelContext_80->cyFrameView_0->materialWords_0[_S718 + 2U]))));
}


#line 540
float readMaterialFloat_0(uint material_5, uint wordOffset_3, KernelContext_0 thread* kernelContext_81)
{
    return (as_type<float>((kernelContext_81->cyFrameView_0->materialWords_0[material_5 * kernelContext_81->cyFrameView_0->frame_0->counts_0.y + wordOffset_3])));
}


#line 601
Surface_0 surfaceOf_0(uint material_6, float3 tint_1, float2 uv_20, KernelContext_0 thread* kernelContext_82)
{
    thread Surface_0 surface_9 = defaultSurface_0();

#line 603
    float3 _S719 = readMaterialFloat3_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialOffsets_0.x, kernelContext_82);
    (&surface_9)->albedo_0 = _S719 * tint_1;

#line 604
    float _S720 = readMaterialFloat_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialOffsets_0.y, kernelContext_82);
    (&surface_9)->roughness_0 = clamp(_S720, 0.01999999955296516, 1.0);

#line 605
    float _S721 = readMaterialFloat_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialOffsets_0.z, kernelContext_82);
    (&surface_9)->metallic_0 = saturate(_S721);

#line 606
    float3 _S722 = readMaterialFloat3_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialOffsets_0.w, kernelContext_82);
    (&surface_9)->emission_0 = _S722;

#line 607
    uint _S723 = materialTextureSlot_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialTextures_0.x, kernelContext_82);


    if(_S723 != 4294967295U)
    {

#line 610
        float4 _S724 = cyMaterialSampleTexture_0(_S723, uv_20, kernelContext_82);

        (&surface_9)->albedo_0 = (&surface_9)->albedo_0 * _S724.xyz;

#line 610
    }

#line 610
    uint _S725 = materialTextureSlot_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialTextures_0.z, kernelContext_82);

#line 615
    if(_S725 != 4294967295U)
    {

#line 615
        float4 _S726 = cyMaterialSampleTexture_0(_S725, uv_20, kernelContext_82);

        float3 _S727 = _S726.xyz;
        (&surface_9)->occlusion_0 = _S727.x;
        (&surface_9)->roughness_0 = clamp((&surface_9)->roughness_0 * _S727.y, 0.01999999955296516, 1.0);
        (&surface_9)->metallic_0 = (&surface_9)->metallic_0 * _S727.z;

#line 615
    }

#line 615
    uint _S728 = materialTextureSlot_0(material_6, kernelContext_82->cyFrameView_0->frame_0->materialTextures_0.w, kernelContext_82);

#line 623
    if(_S728 != 4294967295U)
    {

#line 623
        float4 _S729 = cyMaterialSampleTexture_0(_S728, uv_20, kernelContext_82);

        (&surface_9)->emission_0 = (&surface_9)->emission_0 * _S729.xyz;

#line 623
    }



    return surface_9;
}


#line 2341
float4 cyShadeForward_0(const Surface_0 thread* resolved_1, const CyForwardVertex_0 thread* input_2, KernelContext_0 thread* kernelContext_83)
{

#line 2341
    float4 _S730 = shadeForward_0(resolved_1, input_2, float3(0.0) , kernelContext_83);

    return _S730;
}


#line 2343
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 2343
struct pixelInput_0
{
    float3 relativePosition_24 [[user(TEXCOORD)]];
    float3 normal_21 [[user(TEXCOORD_1)]];
    float2 uv_21 [[user(TEXCOORD_2)]];
    [[flat]] uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_1 [[user(TEXCOORD_4)]];
};


#line 2471
[[fragment]] pixelOutput_0 cyForwardFragment(pixelInput_0 _S731 [[stage_in]], float4 position_4 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyFrameGlobalSet_default_0 constant& cyFrameGlobals_1 [[buffer(0)]])
{

#line 2471
    thread KernelContext_0 kernelContext_84;

#line 2471
    (&kernelContext_84)->cyFrameView_0 = cyFrameView_1;

#line 2471
    (&kernelContext_84)->cyFrameGlobals_0 = &cyFrameGlobals_1;

    CyDrawInstance_0 _S732 = cyFrameView_1->drawInstances_0[_S731.drawIndex_1];
    CyInstanceTransform_0 _S733 = cyFrameView_1->instances_0[_S732.instanceSlot_0];
    thread CyForwardVertex_0 shaded_0;

#line 2475
    (&shaded_0)->position_0 = position_4;

#line 2475
    (&shaded_0)->relativePosition_1 = _S731.relativePosition_24;

#line 2475
    (&shaded_0)->normal_1 = _S731.normal_21;

#line 2475
    (&shaded_0)->uv_5 = _S731.uv_21;

#line 2475
    (&shaded_0)->drawIndex_0 = _S731.drawIndex_1;

#line 2475
    (&shaded_0)->lightmapUv_0 = _S731.lightmapUv_1;

#line 2475
    thread CyForwardVertex_0 _S734;

#line 2475
    (&_S734)->position_0 = position_4;

#line 2475
    (&_S734)->relativePosition_1 = _S731.relativePosition_24;

#line 2475
    (&_S734)->normal_1 = _S731.normal_21;

#line 2475
    (&_S734)->uv_5 = _S731.uv_21;

#line 2475
    (&_S734)->drawIndex_0 = _S731.drawIndex_1;

#line 2475
    (&_S734)->lightmapUv_0 = _S731.lightmapUv_1;

#line 2475
    float3 _S735 = surfaceNormalOf_0(_S732.material_0, &_S734, &kernelContext_84);
    (&shaded_0)->normal_1 = _S735;

#line 2476
    Surface_0 _S736 = surfaceOf_0(_S732.material_0, _S733.tint_0.xyz, _S731.uv_21, &kernelContext_84);

#line 2476
    thread Surface_0 _S737 = _S736;

#line 2476
    thread CyForwardVertex_0 _S738 = shaded_0;

#line 2476
    float4 _S739 = cyShadeForward_0(&_S737, &_S738, &kernelContext_84);

#line 2476
    pixelOutput_0 _S740 = { _S739 };
    return _S740;
}

)cy_msl");
inline constexpr const auto& kFrameForwardFragmentMsl = kFrameForwardFragmentMslText.text;

/// SkinnedDepthVertex.metal, 8667 bytes.
inline constexpr char kFrameSkinnedDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 501 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 711
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 713
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 714
        _S4 = *current_0;

#line 714
    }
    else
    {

#line 714
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 714
    }

#line 714
    thread CyInstanceTransform_0 _S5 = _S4;

#line 714
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2503
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2503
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cySkinnedDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 694
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 694
[[vertex]] cySkinnedDepthVertex_Result_0 cySkinnedDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 694
    thread KernelContext_0 kernelContext_2;

#line 694
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 694
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 2512
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2513
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2513
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2514
    float4 _S19 = transformToClip_0(_S18, &kernelContext_2);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2517
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2517
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_2);
    float4 _S22 = float4(_S21, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S22));



    float3 _S23 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S14.frame_2));

#line 2523
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2523
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2523
    (&output_0)->normal_2 = _S25;

#line 2523
    thread cySkinnedDepthVertex_Result_0 _S26;

#line 2523
    (&_S26)->position_0 = output_0.position_1;

#line 2523
    (&_S26)->normal_1 = output_0.normal_2;

#line 2523
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2523
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2523
    return _S26;
}

)cy_msl";

/// SkinnedForwardVertex.metal, 7791 bytes.
inline constexpr char kFrameSkinnedForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 501 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 2503
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2503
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cySkinnedForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 765
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 765
[[vertex]] cySkinnedForwardVertex_Result_0 cySkinnedForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 765
    thread KernelContext_0 kernelContext_1;

#line 765
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 765
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2532
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2534
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2534
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2535
    float4 _S14 = transformToClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2537
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2537
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2537
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2540
    thread cySkinnedForwardVertex_Result_0 _S18;

#line 2540
    (&_S18)->position_0 = output_0.position_1;

#line 2540
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2540
    (&_S18)->normal_1 = output_0.normal_2;

#line 2540
    (&_S18)->uv_0 = output_0.uv_2;

#line 2540
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2540
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2540
    return _S18;
}

)cy_msl";

/// ViewmodelDepthVertex.metal, 8760 bytes.
inline constexpr char kFrameViewmodelDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 2572 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 711
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 713
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 714
        _S4 = *current_0;

#line 714
    }
    else
    {

#line 714
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 714
    }

#line 714
    thread CyInstanceTransform_0 _S5 = _S4;

#line 714
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2579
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cyViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 694
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 694
[[vertex]] cyViewmodelDepthVertex_Result_0 cyViewmodelDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 694
    thread KernelContext_0 kernelContext_3;

#line 694
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 694
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2593
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2594
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2594
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2595
    float4 _S19 = transformToViewmodelClip_0(_S18, &kernelContext_3);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2598
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2598
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_3);

#line 2598
    float4 _S22 = transformToPreviousViewmodelClip_0(_S21, &kernelContext_3);
    (&output_0)->previousClip_1 = _S22;

    float3 _S23 = decodeOctahedral_0(_S14.packedNormal_0.xy);

#line 2601
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2601
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2601
    (&output_0)->normal_2 = _S25;

#line 2601
    thread cyViewmodelDepthVertex_Result_0 _S26;

#line 2601
    (&_S26)->position_0 = output_0.position_1;

#line 2601
    (&_S26)->normal_1 = output_0.normal_2;

#line 2601
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2601
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2601
    return _S26;
}

)cy_msl";

/// ViewmodelForwardVertex.metal, 7662 bytes.
inline constexpr char kFrameViewmodelForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 2572 "src/rendering/shaders/cy/frame.slang"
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cyViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 765
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 765
[[vertex]] cyViewmodelForwardVertex_Result_0 cyViewmodelForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 765
    thread KernelContext_0 kernelContext_1;

#line 765
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 765
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2612
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2614
    thread CyInstanceTransform_0 _S11 = _S10;

#line 2614
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 2615
    float4 _S13 = transformToViewmodelClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;
    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 2617
    thread CyInstanceTransform_0 _S15 = _S10;

#line 2617
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 2617
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 2620
    thread cyViewmodelForwardVertex_Result_0 _S17;

#line 2620
    (&_S17)->position_0 = output_0.position_1;

#line 2620
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 2620
    (&_S17)->normal_1 = output_0.normal_2;

#line 2620
    (&_S17)->uv_0 = output_0.uv_2;

#line 2620
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 2620
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2620
    return _S17;
}

)cy_msl";

/// SkinnedViewmodelDepthVertex.metal, 8947 bytes.
inline constexpr char kFrameSkinnedViewmodelDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 2572 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 711
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 713
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 714
        _S4 = *current_0;

#line 714
    }
    else
    {

#line 714
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 714
    }

#line 714
    thread CyInstanceTransform_0 _S5 = _S4;

#line 714
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2579
float4 transformToPreviousViewmodelClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_2)
{
    float4 _S7 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow0_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow1_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow2_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow3_0, _S7));
}


#line 2503
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2503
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cySkinnedViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 694
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 694
[[vertex]] cySkinnedViewmodelDepthVertex_Result_0 cySkinnedViewmodelDepthVertex(vertexInput_0 _S15 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 694
    thread KernelContext_0 kernelContext_3;

#line 694
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 694
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2629
    CyDrawInstance_0 _S16 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S17 = cyFrameView_1->instances_0[_S16.instanceSlot_0];

#line 2630
    thread CyInstanceTransform_0 _S18 = _S17;

#line 2630
    float3 _S19 = transformToRelative_0(&_S18, _S15.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2631
    float4 _S20 = transformToViewmodelClip_0(_S19, &kernelContext_3);

    (&output_0)->position_1 = _S20;
    (&output_0)->currentClip_1 = _S20;

#line 2634
    thread CyInstanceTransform_0 _S21 = _S17;

#line 2634
    float3 _S22 = previousRelativeOf_0(_S16.instanceSlot_0, &_S21, _S15.previousModelPosition_1, &kernelContext_3);

#line 2634
    float4 _S23 = transformToPreviousViewmodelClip_0(_S22, &kernelContext_3);
    (&output_0)->previousClip_1 = _S23;

    float3 _S24 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S15.frame_2));

#line 2637
    thread CyInstanceTransform_0 _S25 = _S17;

#line 2637
    float3 _S26 = rotateToRelative_0(&_S25, _S24);

#line 2637
    (&output_0)->normal_2 = _S26;

#line 2637
    thread cySkinnedViewmodelDepthVertex_Result_0 _S27;

#line 2637
    (&_S27)->position_0 = output_0.position_1;

#line 2637
    (&_S27)->normal_1 = output_0.normal_2;

#line 2637
    (&_S27)->currentClip_0 = output_0.currentClip_1;

#line 2637
    (&_S27)->previousClip_0 = output_0.previousClip_1;

#line 2637
    return _S27;
}

)cy_msl";

/// SkinnedViewmodelForwardVertex.metal, 7850 bytes.
inline constexpr char kFrameSkinnedViewmodelForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 417 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 517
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
    array<float4, int(2)> spotShadowSizes_0;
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


#line 426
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


#line 491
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


#line 2572 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 2503
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2503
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


#line 526 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 528
struct cySkinnedViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 528
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 765
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 765
[[vertex]] cySkinnedViewmodelForwardVertex_Result_0 cySkinnedViewmodelForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 765
    thread KernelContext_0 kernelContext_1;

#line 765
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 765
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2648
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2650
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2650
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2651
    float4 _S14 = transformToViewmodelClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2653
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2653
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2653
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2656
    thread cySkinnedViewmodelForwardVertex_Result_0 _S18;

#line 2656
    (&_S18)->position_0 = output_0.position_1;

#line 2656
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2656
    (&_S18)->normal_1 = output_0.normal_2;

#line 2656
    (&_S18)->uv_0 = output_0.uv_2;

#line 2656
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2656
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2656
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

/// TemporalFragment.metal, 3918 bytes.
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

#line 181
    float _S13 = _S4.w;

#line 181
    float _S14 = saturate(_S13 - 1.0);

    if((_S3.x) > 0.5)
    {
    }
    else
    {

#line 183
        _S11 = false;

#line 183
    }

#line 183
    if(_S11)
    {

#line 183
        _S11 = _S9 > 0.0;

#line 183
    }
    else
    {

#line 183
        _S11 = false;

#line 183
    }

#line 183
    float _S15;

#line 183
    if(_S11)
    {

#line 183
        _S15 = _S3.y;

#line 183
    }
    else
    {

#line 183
        _S15 = 0.0;

#line 183
    }

#line 183
    pixelOutput_0 _S16 = { float4(mix(_S5, _S12, float3((_S15 * (1.0 - _S14))) ), _S13) };
    return _S16;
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

/// ShadowBlocks.metal, 2041 bytes.
inline constexpr char kFrameShadowBlocksMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 90 "core"
struct pixelOutput_0
{
    float output_0 [[color(0)]];
};


#line 90
struct ShadowBlocksSet_default_0
{
    texture2d<float, access::sample> atlas_0;
    sampler nearest_0;
};


#line 90
struct KernelContext_0
{
    ShadowBlocksSet_default_0 constant* blocksSet_0;
};


#line 21 "src/rendering/shaders/cy/shadow_blocks.slang"
[[fragment]] pixelOutput_0 shadowBlocks(float4 position_0 [[position]], ShadowBlocksSet_default_0 constant* blocksSet_1 [[buffer(0)]])
{

#line 21
    thread KernelContext_0 kernelContext_0;

#line 21
    (&kernelContext_0)->blocksSet_0 = blocksSet_1;

#line 21
    texture2d<float, access::sample> _S1 = blocksSet_1->atlas_0;

    thread float2 size_0;

#line 23
    thread float _S2 = size_0.x;

#line 23
    thread float _S3 = size_0.y;
    (*((&_S2)) = (_S1).get_width(0)),(*((&_S3)) = (_S1).get_height(0));

#line 24
    size_0.y = _S3;

#line 24
    size_0.x = _S2;
    float2 _S4 = floor(position_0.xy) * float2(16.0)  + float2(1.0) ;

#line 25
    float nearest_1 = 0.0;

#line 25
    int y_0 = int(0);

    for(;;)
    {

#line 27
        if(y_0 < int(16))
        {
        }
        else
        {

#line 27
            break;
        }

#line 27
        int x_0 = int(0);

        for(;;)
        {

#line 29
            if(x_0 < int(16))
            {
            }
            else
            {

#line 29
                break;
            }

            float4 _S5 = ((blocksSet_1->atlas_0).gather(((&kernelContext_0)->blocksSet_0->nearest_0), ((_S4 + float2(float(x_0), float(y_0))) / size_0), int2(0), metal::component((int(0)))));
            float _S6 = max(nearest_1, max(max(_S5.x, _S5.y), max(_S5.z, _S5.w)));

#line 29
            int x_1 = x_0 + int(2);

#line 29
            nearest_1 = _S6;

#line 29
            x_0 = x_1;

#line 29
        }

#line 27
        y_0 = y_0 + int(2);

#line 27
    }

#line 27
    pixelOutput_0 _S7 = { nearest_1 };

#line 36
    return _S7;
}

)cy_msl";

}  // namespace cy::rendering::pipeline
