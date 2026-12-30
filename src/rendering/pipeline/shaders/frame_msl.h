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


#line 508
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


#line 482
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


#line 492 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 702
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 704
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 705
        _S4 = *current_0;

#line 705
    }
    else
    {

#line 705
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 705
    }

#line 705
    thread CyInstanceTransform_0 _S5 = _S4;

#line 705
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cyDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 685
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 685
[[vertex]] cyDepthVertex_Result_0 cyDepthVertex(vertexInput_0 _S13 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 685
    thread KernelContext_0 kernelContext_2;

#line 685
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 685
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 713
    CyDrawInstance_0 _S14 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S15 = cyFrameView_1->instances_0[_S14.instanceSlot_0];

#line 714
    thread CyInstanceTransform_0 _S16 = _S15;

#line 714
    float3 _S17 = transformToRelative_0(&_S16, _S13.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 715
    float4 _S18 = transformToClip_0(_S17, &kernelContext_2);

    (&output_0)->position_1 = _S18;
    (&output_0)->currentClip_1 = _S18;

#line 718
    thread CyInstanceTransform_0 _S19 = _S15;

#line 718
    float3 _S20 = previousRelativeOf_0(_S14.instanceSlot_0, &_S19, _S13.previousModelPosition_1, &kernelContext_2);
    float4 _S21 = float4(_S20, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S21));



    float3 _S22 = decodeOctahedral_0(_S13.packedNormal_0.xy);

#line 724
    thread CyInstanceTransform_0 _S23 = _S15;

#line 724
    float3 _S24 = rotateToRelative_0(&_S23, _S22);

#line 724
    (&output_0)->normal_2 = _S24;

#line 724
    thread cyDepthVertex_Result_0 _S25;

#line 724
    (&_S25)->position_0 = output_0.position_1;

#line 724
    (&_S25)->normal_1 = output_0.normal_2;

#line 724
    (&_S25)->currentClip_0 = output_0.currentClip_1;

#line 724
    (&_S25)->previousClip_0 = output_0.previousClip_1;

#line 724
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


#line 728 "src/rendering/shaders/cy/frame.slang"
struct CyDepthOutput_0
{
    float4 normalRoughness_0 [[color(0)]];
    float2 velocity_0 [[color(1)]];
};


#line 728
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


#line 735
[[fragment]] CyDepthOutput_0 cyDepthFragment(pixelInput_0 _S4 [[stage_in]], float4 position_0 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_0 [[buffer(1)]])
{
    thread CyDepthOutput_0 output_0;
    (&output_0)->normalRoughness_0 = float4(encodeOctahedral_0(normalize(_S4.normal_1)), 1.0, 1.0);

#line 746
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


#line 508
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


#line 482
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


#line 499 "src/rendering/shaders/cy/frame.slang"
float4 transformToShadowClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow3_0, _S2));
}


#line 502
struct cyShadowVertex_Result_0
{
    float4 position_0 [[position]];
};


#line 502
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
};


#line 660
struct CyShadowVertex_0
{
    float4 position_1;
};


#line 660
[[vertex]] cyShadowVertex_Result_0 cyShadowVertex(vertexInput_0 _S3 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 660
    thread KernelContext_0 kernelContext_1;

#line 660
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 660
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 670
    thread CyShadowVertex_0 output_0;

#line 670
    thread CyInstanceTransform_0 _S4 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

#line 670
    float3 _S5 = transformToRelative_0(&_S4, _S3.modelPosition_1);

#line 670
    float4 _S6 = transformToShadowClip_0(_S5, &kernelContext_1);
    (&output_0)->position_1 = _S6;

#line 671
    thread cyShadowVertex_Result_0 _S7;

#line 671
    (&_S7)->position_0 = output_0.position_1;

#line 671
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


#line 676 "src/rendering/shaders/cy/frame.slang"
[[fragment]] pixelOutput_0 cyShadowFragment(float4 position_0 [[position]])
{

#line 676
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


#line 508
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


#line 482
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


#line 492 "src/rendering/shaders/cy/frame.slang"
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cyForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 756
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 756
[[vertex]] cyForwardVertex_Result_0 cyForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 756
    thread KernelContext_0 kernelContext_1;

#line 756
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 756
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 777
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 779
    thread CyInstanceTransform_0 _S11 = _S10;

#line 779
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 780
    float4 _S13 = transformToClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;



    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 785
    thread CyInstanceTransform_0 _S15 = _S10;

#line 785
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 785
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 788
    thread cyForwardVertex_Result_0 _S17;

#line 788
    (&_S17)->position_0 = output_0.position_1;

#line 788
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 788
    (&_S17)->normal_1 = output_0.normal_2;

#line 788
    (&_S17)->uv_0 = output_0.uv_2;

#line 788
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 788
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 788
    return _S17;
}

)cy_msl";

/// ForwardFragment.metal, 151142 bytes.
inline constexpr auto kFrameForwardFragmentMslText = detail::join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 2060 "src/rendering/shaders/cy/frame.slang"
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


#line 2063 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_0(const CyFrameFogVolume_0 thread* this_0, int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

    int3 _S1 = int3(coordinate_0, int(0));

#line 2066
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


#line 2063 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_1(const CyFrameFogVolume_0 thread* this_1, int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

    int3 _S16 = int3(coordinate_1, int(0));

#line 2066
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


#line 794 "src/rendering/shaders/cy/frame.slang"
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


#line 797
float CyFrameShadowMap_storedDepth_0(const CyFrameShadowMap_0 thread* this_2, float2 uv_1, KernelContext_0 thread* kernelContext_5)
{

#line 797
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


#line 797 "src/rendering/shaders/cy/frame.slang"
float CyFrameShadowMap_storedDepth_1(const CyFrameShadowMap_0 thread* this_3, float2 uv_3, KernelContext_0 thread* kernelContext_7)
{

#line 797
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


#line 865 "src/rendering/shaders/cy/frame.slang"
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


#line 912
float softMapDepth_0(const CySoftMap_0 thread* map_0, uint slot_3, int block_0, int2 texel_3, KernelContext_0 thread* kernelContext_10)
{
    int _S52 = map_0->side_0 / block_0;

#line 914
    int _S53 = _S52 - int(1);
    int2 _S54 = map_0->corner_0 / int2(block_0) ;

#line 915
    float4 _S55 = cyMaterialLoadTexture_0(slot_3, uint2(_S54 + clamp(texel_3, int2(int(0), int(0)), int2(_S53, _S53))), kernelContext_10);
    return _S55.x;
}


#line 923
)cy_msl",
    R"cy_msl(float softMapEdge_0(const CySoftMap_0 thread* map_1, KernelContext_0 thread* kernelContext_11)
{

#line 923
    float2 _S56 = map_1->at_0;

#line 923
    float2 _S57 = float2(0.5) ;

#line 923
    float _S58 = map_1->widest_0;

#line 923
    float2 _S59 = float2(16.0) ;


    int2 _S60 = int2(floor((map_1->at_0 + _S57 - float2(map_1->widest_0) ) / _S59));

#line 926
    float _S61 = map_1->slope_0;
    float _S62 = 0.5 / map_1->slope_0;

#line 927
    float _S63 = map_1->reference_0;

#line 927
    float2 _S64 = map_1->lean_0;

    float _S65 = map_1->reference_0 + 8.0 * (abs(map_1->lean_0.x) + abs(map_1->lean_0.y));

#line 929
    float nearest_0 = 0.0;

#line 929
    int y_0 = int(0);

#line 929
    float found_0 = 0.0;

#line 929
    float depth_1 = 0.0;



    for(;;)
    {

#line 933
        if(y_0 < int(3))
        {
        }
        else
        {

#line 933
            break;
        }

#line 933
        int x_0 = int(0);

        for(;;)
        {

#line 935
            if(x_0 < int(3))
            {
            }
            else
            {

#line 935
                break;
            }
            int2 _S66 = _S60 + int2(x_0, y_0);
            float2 _S67 = (float2(_S66) + _S57) * _S59 - _S57 - _S56;
            float _S68 = length(max(abs(_S67) - float2(8.0) , float2(0.0) ));

#line 939
            float _S69 = softMapDepth_0(map_1, map_1->blocks_0, int(16), _S66, kernelContext_11);

#line 939
            float _S70;



            if(_S69 > (max(_S65 + dot(_S64, _S67), _S63 + _S62 * (_S68 - 1.83000004291534424))))
            {

#line 943
                _S70 = saturate((_S58 - _S68) / 16.0);

#line 943
            }
            else
            {

#line 943
                _S70 = 0.0;

#line 943
            }
            float _S71 = max(nearest_0, _S69);
            float found_1 = found_0 + _S70;
            float depth_2 = depth_1 + _S70 * _S69;

#line 935
            int x_1 = x_0 + int(1);

#line 935
            nearest_0 = _S71;

#line 935
            x_0 = x_1;

#line 935
            found_0 = found_1;

#line 935
            depth_1 = depth_2;

#line 935
        }

#line 933
        y_0 = y_0 + int(1);

#line 933
    }

#line 949
    float _S72 = _S61 * (depth_1 / max(found_0, 9.99999997475242708e-07) - _S63);
    if(nearest_0 > _S63)
    {

#line 950
        nearest_0 = 1.83000004291534424;

#line 950
    }
    else
    {

#line 950
        nearest_0 = 0.0;

#line 950
    }
    if(found_0 > 0.0)
    {

#line 951
        nearest_0 = clamp(_S72, 1.83000004291534424, _S58);

#line 951
    }

#line 951
    return nearest_0;
}


#line 923
float softMapEdge_1(const CySoftMap_0 thread* map_2, KernelContext_0 thread* kernelContext_12)
{

#line 923
    float2 _S73 = map_2->at_0;

#line 923
    float2 _S74 = float2(0.5) ;

#line 923
    float _S75 = map_2->widest_0;

#line 923
    float2 _S76 = float2(16.0) ;


    int2 _S77 = int2(floor((map_2->at_0 + _S74 - float2(map_2->widest_0) ) / _S76));

#line 926
    float _S78 = map_2->slope_0;
    float _S79 = 0.5 / map_2->slope_0;

#line 927
    float _S80 = map_2->reference_0;

#line 927
    float2 _S81 = map_2->lean_0;

    float _S82 = map_2->reference_0 + 8.0 * (abs(map_2->lean_0.x) + abs(map_2->lean_0.y));

#line 929
    float nearest_1 = 0.0;

#line 929
    int y_1 = int(0);

#line 929
    float found_2 = 0.0;

#line 929
    float depth_3 = 0.0;



    for(;;)
    {

#line 933
        if(y_1 < int(4))
        {
        }
        else
        {

#line 933
            break;
        }

#line 933
        int x_2 = int(0);

        for(;;)
        {

#line 935
            if(x_2 < int(4))
            {
            }
            else
            {

#line 935
                break;
            }
            int2 _S83 = _S77 + int2(x_2, y_1);
            float2 _S84 = (float2(_S83) + _S74) * _S76 - _S74 - _S73;
            float _S85 = length(max(abs(_S84) - float2(8.0) , float2(0.0) ));

#line 939
            float _S86 = softMapDepth_0(map_2, map_2->blocks_0, int(16), _S83, kernelContext_12);

#line 939
            float _S87;



            if(_S86 > (max(_S82 + dot(_S81, _S84), _S80 + _S79 * (_S85 - 1.83000004291534424))))
            {

#line 943
                _S87 = saturate((_S75 - _S85) / 16.0);

#line 943
            }
            else
            {

#line 943
                _S87 = 0.0;

#line 943
            }
            float _S88 = max(nearest_1, _S86);
            float found_3 = found_2 + _S87;
            float depth_4 = depth_3 + _S87 * _S86;

#line 935
            int x_3 = x_2 + int(1);

#line 935
            nearest_1 = _S88;

#line 935
            x_2 = x_3;

#line 935
            found_2 = found_3;

#line 935
            depth_3 = depth_4;

#line 935
        }

#line 933
        y_1 = y_1 + int(1);

#line 933
    }

#line 949
    float _S89 = _S78 * (depth_3 / max(found_2, 9.99999997475242708e-07) - _S80);
    if(nearest_1 > _S80)
    {

#line 950
        nearest_1 = 1.83000004291534424;

#line 950
    }
    else
    {

#line 950
        nearest_1 = 0.0;

#line 950
    }
    if(found_2 > 0.0)
    {

#line 951
        nearest_1 = clamp(_S89, 1.83000004291534424, _S75);

#line 951
    }

#line 951
    return nearest_1;
}


#line 128 "src/rendering/shaders/cy/decal.slang"
float2 cyDecalWordUv_0(uint index_5, uint rows_0)
{

    return (float2(float(index_5 % 1024U), float(index_5 / 1024U)) + float2(0.5) ) / float2(1024.0, float(max(rows_0, 1U)));
}


#line 121
uint cyDecalWordFromTexel_0(float4 texel_4)
{
    uint4 _S90 = uint4(round(saturate(texel_4) * float4(255.0) ));
    return (((_S90.x) | ((_S90.y) << 8U)) | ((_S90.z) << 16U)) | ((_S90.w) << 24U);
}


#line 1974 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_0(uint index_6, KernelContext_0 thread* kernelContext_13)
{

#line 1974
    float4 _S91 = cyMaterialSampleTextureLevel_0(kernelContext_13->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_6, kernelContext_13->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_13);


    return cyDecalWordFromTexel_0(_S91);
}


#line 113 "src/rendering/shaders/cy/decal.slang"
float3 wordFloat3_0(uint index_7, KernelContext_0 thread* kernelContext_14)
{

#line 113
    uint _S92 = CyFrameDecalSource_word_0(index_7, kernelContext_14);

    float _S93 = (as_type<float>((_S92)));

#line 115
    uint _S94 = CyFrameDecalSource_word_0(index_7 + 1U, kernelContext_14);

#line 115
    float _S95 = (as_type<float>((_S94)));

#line 115
    uint _S96 = CyFrameDecalSource_word_0(index_7 + 2U, kernelContext_14);

#line 115
    return float3(_S93, _S95, (as_type<float>((_S96))));
}


#line 108
float wordFloat_0(uint index_8, KernelContext_0 thread* kernelContext_15)
{

#line 108
    uint _S97 = CyFrameDecalSource_word_0(index_8, kernelContext_15);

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


#line 756 "src/rendering/shaders/cy/frame.slang"
struct CyForwardVertex_0
{
    float4 position_0;
    float3 relativePosition_1;
    float3 normal_1;
    float2 uv_5;
    [[flat]] uint drawIndex_0;
    float2 lightmapUv_0;
};


#line 2083
float2 lightmapCoordinate_0(uint address_0, float2 uv2_0, KernelContext_0 thread* kernelContext_16)
{
    float _S98 = float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.x);

    float _S99 = float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.z);

#line 2087
    float2 _S100 = float2(float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.x / 128U)) ;

#line 2093
    return (float2(float(address_0 & 127U), float((address_0 >> 7U) & 127U)) * _S100 + float2(_S99)  + uv2_0 * (float2(float(((address_0 >> 14U) & 127U) + 1U), float(((address_0 >> 21U) & 127U) + 1U)) * _S100 - float2((2.0 * _S99)) ) + float2(0.0, float((address_0 >> 28U) - 1U) * _S98)) / float2(_S98, _S98 * float(kernelContext_16->cyFrameView_0->frame_0->lightmapLayout_0.y));
}


#line 2170
float3 lightmapDensityHue_0(bool lightmapped_0, float2 uv_6, float3 relativePosition_2, KernelContext_0 thread* kernelContext_17)
{
    if(!lightmapped_0)
    {
        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737);
    }


    float2 _S101 = uv_6 * float2(float(kernelContext_17->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_17->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_17->cyFrameView_0->frame_0->lightmapLayout_0.y));
    float2 _S102 = dfdx(_S101);

#line 2179
    float2 _S103 = dfdy(_S101);
    float3 _S104 = dfdx(relativePosition_2);
    float3 _S105 = dfdy(relativePosition_2);

    float _S106 = clamp(log2(max(sqrt(dot(_S102, _S102) + dot(_S103, _S103)) / max(sqrt(dot(_S104, _S104) + dot(_S105, _S105)), 9.99999971718068537e-10), 9.99999971718068537e-10) / max((as_type<float>((kernelContext_17->cyFrameView_0->frame_0->lightmapDebug_0.y))), 9.99999997475242708e-07)), -1.0, 1.0);

#line 2183
    float3 _S107;
    if(_S106 < 0.0)
    {

#line 2184
        _S107 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(0.10000000149011612, 0.25, 1.0), float3(- _S106) );

#line 2184
    }
    else
    {

#line 2184
        _S107 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(1.0, 0.15000000596046448, 0.10000000149011612), float3(_S106) );

#line 2184
    }

    uint2 _S108 = uint2(floor(_S101));
    if(((_S108.x + _S108.y) & 1U) == 0U)
    {
    }
    else
    {

#line 2187
        _S107 = _S107 * float3(0.55000001192092896) ;

#line 2187
    }

#line 2187
    return _S107;
}


#line 2154
float frameExposureStops_0(KernelContext_0 thread* kernelContext_18)
{

    return kernelContext_18->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 2165
float3 lightmapDensityColour_0(bool lightmapped_1, float2 uv_7, float3 relativePosition_3, KernelContext_0 thread* kernelContext_19)
{

#line 2165
    float3 _S109 = lightmapDensityHue_0(lightmapped_1, uv_7, relativePosition_3, kernelContext_19);

#line 2165
    float _S110 = frameExposureStops_0(kernelContext_19);

    return _S109 * float3(exp2(- _S110)) ;
}


#line 2154
float frameExposureStops_1(KernelContext_0 thread* kernelContext_20)
{

    return kernelContext_20->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 2192
float3 lightmapChartColour_0(bool lightmapped_2, uint address_1, float2 uv_8, KernelContext_0 thread* kernelContext_21)
{
    if(!lightmapped_2)
    {

#line 2194
        float _S111 = frameExposureStops_1(kernelContext_21);

        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737) * float3(exp2(- _S111)) ;
    }



    float _S112 = float(((address_1 * 2654435761U) ^ (address_1 >> 15U)) >> 8U) * 3.5762786865234375e-07;
    float _S113 = fract(_S112);
    uint _S114 = uint(_S112) % 6U;
    float _S115 = 0.89999997615814209 * (1.0 - 0.64999997615814209 * (1.0 - _S113));

#line 2204
    float3 _S116 = float3(0.89999997615814209, _S115, 0.31499999761581421);

#line 2204
    float3 colour_0;
    if(_S114 == 1U)
    {

#line 2205
        colour_0 = float3(0.89999997615814209 * (1.0 - 0.64999997615814209 * _S113), 0.89999997615814209, 0.31499999761581421);

#line 2205
    }
    else
    {

#line 2205
        colour_0 = _S116;

#line 2205
    }
    if(_S114 == 2U)
    {

#line 2206
        colour_0 = float3(0.31499999761581421, 0.89999997615814209, _S115);

#line 2206
    }
    if(_S114 == 3U)
    {

#line 2207
        colour_0 = float3(0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S113), 0.89999997615814209);

#line 2207
    }
    if(_S114 == 4U)
    {

#line 2208
        colour_0 = float3(_S115, 0.31499999761581421, 0.89999997615814209);

#line 2208
    }
    if(_S114 == 5U)
    {

#line 2209
        colour_0 = float3(0.89999997615814209, 0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S113));

#line 2209
    }


    uint2 _S117 = uint2(floor(uv_8 * float2(float(kernelContext_21->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_21->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_21->cyFrameView_0->frame_0->lightmapLayout_0.y))));

#line 2212
    float _S118;
    if(((_S117.x + _S117.y) & 1U) == 0U)
    {

#line 2213
        _S118 = 1.0;

#line 2213
    }
    else
    {

#line 2213
        _S118 = 0.69999998807907104;

#line 2213
    }
    float3 _S119 = colour_0 * float3(_S118) ;

#line 2214
    float _S120 = frameExposureStops_1(kernelContext_21);

#line 2214
    return _S119 * float3(exp2(- _S120)) ;
}


#line 71 "src/rendering/shaders/cy/decal.slang"
struct CyDecalReceiver_0
{
    float3 relativePosition_4;
    float3 geometricNormal_0;
    float eyeDistance_0;
    uint channels_0;
};


#line 85
struct CyDecalSurface_0
{
    float3 albedo_1;
    float roughness_1;
    float metallic_1;
    float3 emission_1;
    float3 normal_2;
};


#line 135
uint cyDecalCount_0(KernelContext_0 thread* kernelContext_22)
{

#line 135
    uint _S121 = CyFrameDecalSource_word_0(0U, kernelContext_22);

#line 135
    uint _S122;

    if(_S121 == 1129923651U)
    {

#line 137
        uint _S123 = CyFrameDecalSource_word_0(2U, kernelContext_22);

#line 137
        _S122 = _S123;

#line 137
    }
    else
    {

#line 137
        _S122 = 0U;

#line 137
    }

#line 137
    return _S122;
}


#line 1974 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_1(uint index_9, KernelContext_0 thread* kernelContext_23)
{

#line 1974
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


#line 306 "src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(float3 relativePosition_5, float2 pixel_1, KernelContext_0 thread* kernelContext_24)
{

#line 306
    uint _S128 = CyFrameDecalSource_word_1(5U, kernelContext_24);

    if(_S128 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

#line 312
    uint _S129 = CyFrameDecalSource_word_1(8U, kernelContext_24);

#line 312
    uint _S130 = CyFrameDecalSource_word_1(9U, kernelContext_24);

#line 312
    uint _S131 = CyFrameDecalSource_word_1(10U, kernelContext_24);
    (&grid_3)->dimensions_0 = uint3(_S129, _S130, _S131);

#line 313
    uint _S132 = CyFrameDecalSource_word_1(11U, kernelContext_24);
    (&grid_3)->maxLightsPerCluster_0 = _S132;

#line 314
    float _S133 = wordFloat_0(12U, kernelContext_24);
    (&grid_3)->sliceScale_0 = _S133;

#line 315
    float _S134 = wordFloat_0(13U, kernelContext_24);
    (&grid_3)->sliceBias_0 = _S134;

#line 316
    float _S135 = wordFloat_0(14U, kernelContext_24);
    (&grid_3)->nearPlane_0 = _S135;

#line 317
    float _S136 = wordFloat_0(15U, kernelContext_24);
    (&grid_3)->farPlane_0 = _S136;
    if(_S131 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 321
)cy_msl",
    R"cy_msl(    uint _S137 = CyFrameDecalSource_word_1(16U, kernelContext_24);

#line 321
    uint _S138 = CyFrameDecalSource_word_1(17U, kernelContext_24);

    uint2 _S139 = uint2(_S137, _S138);

#line 323
    float3 _S140 = wordFloat3_0(18U, kernelContext_24);

#line 323
    float _S141 = wordFloat_0(21U, kernelContext_24);
    float4 _S142 = float4(_S140, _S141);
    float _S143 = dot(_S142.xyz, relativePosition_5) + _S142.w;
    uint2 _S144 = uint2(pixel_1);

#line 326
    thread ClusterGrid_0 _S145 = grid_3;

#line 326
    uint3 _S146 = clusterCoordOf_0(&_S145, _S144, _S139, _S143);

#line 326
    thread ClusterGrid_0 _S147 = grid_3;

#line 326
    uint _S148 = clusterIndexOf_0(&_S147, _S146);

#line 326
    uint _S149 = CyFrameDecalSource_word_1(6U, kernelContext_24);

    uint _S150 = _S149 + _S148 * 2U;

#line 328
    uint _S151 = CyFrameDecalSource_word_1(_S150, kernelContext_24);

#line 328
    uint _S152 = CyFrameDecalSource_word_1(_S150 + 1U, kernelContext_24);
    return uint2(_S151, _S152);
}


#line 523 "src/rendering/shaders/cy/frame.slang"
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


#line 334 "src/rendering/shaders/cy/decal.slang"
uint cyDecalTableListEntry_0(uint index_10, KernelContext_0 thread* kernelContext_26)
{

#line 334
    uint _S156 = CyFrameDecalSource_word_0(index_10, kernelContext_26);

    return _S156;
}


#line 192
float cyDecalAngleFade_0(float cosine_1, float limit_0)
{

#line 192
    bool _S157;

    if(cosine_1 <= 0.0)
    {

#line 194
        _S157 = true;

#line 194
    }
    else
    {

#line 194
        _S157 = cosine_1 <= limit_0;

#line 194
    }

#line 194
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


#line 464 "src/rendering/shaders/cy/frame.slang"
float4 cyMaterialSampleTextureLevel_1(uint bindlessIndex_2, float2 uv_9, float level_1, KernelContext_0 thread* kernelContext_27)
{
    return ((kernelContext_27->cyFrameGlobals_0->textures_0[bindlessIndex_2]).sample((kernelContext_27->cyFrameGlobals_0->sampler_0), (uv_9), level((level_1))));
}


#line 1979
float CyFrameDecalSource_mask_0(uint slot_4, float2 uv_10, KernelContext_0 thread* kernelContext_28)
{

#line 1979
    float4 _S161 = cyMaterialSampleTextureLevel_1(slot_4, uv_10, 0.0, kernelContext_28);

    return _S161.w;
}


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S162 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_0 = _S162;
    v_0.x = v_0.x + _S162.y * _S162.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    uint3 _S163 = v_0 ^ (v_0 >> (uint3(16U) ));

#line 21
    v_0 = _S163;
    v_0.x = v_0.x + _S163.y * _S163.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    return v_0;
}


#line 36
float valueNoise_0(float3 position_1)
{
    float3 _S164 = floor(position_1);
    float3 _S165 = position_1 - _S164;
    float3 _S166 = _S165 * _S165 * (float3(3.0)  - float3(2.0)  * _S165);
    uint3 _S167 = uint3(int3(_S164) + int3(int(1024)) );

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
        uint3 _S168 = uint3(corner_1 & 1U, (corner_1 >> 1U) & 1U, (corner_1 >> 2U) & 1U);

        float3 _S169 = mix(float3(1.0)  - _S166, _S166, float3(_S168));
        float result_3 = result_2 + float((hashPcg3d_0(_S167 + _S168).x) >> 8U) * 5.9604644775390625e-08 * _S169.x * _S169.y * _S169.z;

#line 44
        corner_1 = corner_1 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 147 "src/rendering/shaders/cy/decal.slang"
float decalFbm_0(float2 uv_11, float frequency_0, uint seed_0)
{
    float _S170 = float(seed_0 % 4096U) * 1.61800003051757812;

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
        float sum_1 = sum_0 + valueNoise_0(float3(uv_11 * float2(scale_0) , _S170)) * amplitude_0;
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
float cyDecalShapeCoverage_0(uint shape_2, float2 uv_12, float a_1, float b_1, uint seed_1)
{
    float _S171 = length(uv_12 - float2(0.5) ) * 2.0;
    if(shape_2 == 1U)
    {

        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S171 + (decalFbm_0(uv_12, a_1, seed_1) - 0.5) * b_1);
    }
    if(shape_2 == 2U)
    {

        return 1.0 - smoothstep(b_1 * 0.69999998807907104, b_1, abs(_S171 - a_1));
    }
    if(shape_2 == 3U)
    {

        return smoothstep(b_1, b_1 + 0.11999999731779099, decalFbm_0(uv_12, a_1, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S171));
    }
    return 1.0;
}


#line 220
void cyApplyDecal_0(uint rank_0, const CyDecalReceiver_0 thread* receiver_2, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_29)
{

#line 221
    uint _S172 = CyFrameDecalSource_word_1(4U, kernelContext_29);

    uint _S173 = _S172 + rank_0 * 36U;

#line 223
    uint _S174 = CyFrameDecalSource_word_1(_S173 + 28U, kernelContext_29);
    if((_S174 & (receiver_2->channels_0)) == 0U)
    {
        return;
    }

#line 226
    float3 _S175 = wordFloat3_0(_S173 + 4U, kernelContext_29);

#line 226
    float3 _S176 = wordFloat3_0(_S173 + 8U, kernelContext_29);

#line 226
    float3 _S177 = wordFloat3_0(_S173 + 12U, kernelContext_29);

#line 226
    float3 _S178 = receiver_2->relativePosition_4;

#line 226
    float3 _S179 = wordFloat3_0(_S173, kernelContext_29);

#line 231
    float3 _S180 = _S178 - _S179;
    float _S181 = dot(_S180, _S175);

#line 232
    float _S182 = dot(_S180, _S176);

#line 232
    float _S183 = dot(_S180, _S177);


    if(any((abs(float3(_S181, _S182, _S183))) > (float3(1.0) )))
    {
        return;
    }



    float _S184 = dot(receiver_2->geometricNormal_0, normalize(_S177));

#line 242
    float _S185 = wordFloat_0(_S173 + 3U, kernelContext_29);

#line 242
    float weight_0 = cyDecalAngleFade_0(_S184, _S185);

#line 242
    float _S186 = receiver_2->eyeDistance_0;

#line 242
    float _S187 = wordFloat_0(_S173 + 24U, kernelContext_29);

#line 242
    float _S188 = wordFloat_0(_S173 + 25U, kernelContext_29);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S186, _S187, _S188);

#line 243
    float _S189 = wordFloat_0(_S173 + 34U, kernelContext_29);

#line 243
    float weight_2;


    if(_S189 > 0.0)
    {

#line 246
        weight_2 = weight_1 * (1.0 - smoothstep(1.0 - _S189, 1.0, abs(_S183)));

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
    float2 _S190 = float2(0.5) ;


    float2 _S191 = float2(_S181, _S182) * _S190 + _S190;

#line 255
    uint _S192 = CyFrameDecalSource_word_1(_S173 + 29U, kernelContext_29);

#line 255
    float _S193 = wordFloat_0(_S173 + 30U, kernelContext_29);

#line 255
    float _S194 = wordFloat_0(_S173 + 31U, kernelContext_29);

#line 255
    uint _S195 = CyFrameDecalSource_word_1(_S173 + 35U, kernelContext_29);

#line 255
    uint _S196 = CyFrameDecalSource_word_1(_S173 + 32U, kernelContext_29);

#line 255
    float _S197;

#line 261
    if(_S196 == 4294967295U)
    {

#line 261
        _S197 = 1.0;

#line 261
    }
    else
    {

#line 261
        float _S198 = CyFrameDecalSource_mask_0(_S196, _S191, kernelContext_29);

#line 261
        _S197 = _S198;

#line 261
    }

    float _S199 = weight_2 * (cyDecalShapeCoverage_0(_S192, _S191, _S193, _S194, _S195) * _S197);
    if(_S199 <= 0.0)
    {
        return;
    }

#line 266
    float3 _S200 = wordFloat3_0(_S173 + 16U, kernelContext_29);

#line 266
    float3 _S201 = wordFloat3_0(_S173 + 20U, kernelContext_29);

#line 271
    float3 _S202 = surface_1->albedo_1;

#line 271
    float _S203 = wordFloat_0(_S173 + 7U, kernelContext_29);

#line 271
    surface_1->albedo_1 = mix(_S202, _S200, float3((_S199 * _S203)) );
    float _S204 = surface_1->roughness_1;

#line 272
    float _S205 = wordFloat_0(_S173 + 19U, kernelContext_29);

#line 272
    float _S206 = wordFloat_0(_S173 + 11U, kernelContext_29);

#line 272
    surface_1->roughness_1 = mix(_S204, _S205, _S199 * _S206);

    float _S207 = surface_1->metallic_1;

#line 274
    float _S208 = wordFloat_0(_S173 + 23U, kernelContext_29);

#line 274
    float _S209 = wordFloat_0(_S173 + 26U, kernelContext_29);

#line 274
    surface_1->metallic_1 = mix(_S207, _S208, _S199 * _S209);

    float3 _S210 = surface_1->emission_1;

#line 276
    float _S211 = wordFloat_0(_S173 + 27U, kernelContext_29);

#line 276
    surface_1->emission_1 = mix(_S210, _S201, float3((_S199 * _S211)) );

#line 276
    float _S212 = wordFloat_0(_S173 + 33U, kernelContext_29);

#line 276
    float _S213 = wordFloat_0(_S173 + 15U, kernelContext_29);

#line 284
    float _S214 = _S212 * _S213 * weight_2;
    if(_S214 > 0.0)
    {

        float2 _S215 = float2(0.00390625, 0.0);

        float2 _S216 = float2(0.0, 0.00390625);



        float3 _S217 = float3(_S214)  * (float3(((cyDecalShapeCoverage_0(_S192, _S191 + _S215, _S193, _S194, _S195) - cyDecalShapeCoverage_0(_S192, _S191 - _S215, _S193, _S194, _S195)) / 0.0078125 * (length(_S175) * 0.5)))  * normalize(_S175) + float3(((cyDecalShapeCoverage_0(_S192, _S191 + _S216, _S193, _S194, _S195) - cyDecalShapeCoverage_0(_S192, _S191 - _S216, _S193, _S194, _S195)) / 0.0078125 * (length(_S176) * 0.5)))  * normalize(_S176));


        surface_1->normal_2 = normalize(surface_1->normal_2 - (_S217 - surface_1->normal_2 * float3(dot(surface_1->normal_2, _S217)) ));

#line 285
    }

#line 299
    return;
}


#line 1987 "src/rendering/shaders/cy/frame.slang"
void applyFrameDecals_0(Surface_0 thread* surface_2, float3 thread* normal_3, float3 relativePosition_6, float2 fragmentCentre_0, uint receiverChannels_0, KernelContext_0 thread* kernelContext_30)
{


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

#line 2006
    uint _S218 = kernelContext_30->cyFrameView_0->frame_0->decalControl_0.z;

#line 2006
    uint _S219 = cyDecalCount_0(kernelContext_30);


    uint2 _S220 = uint2(0U, _S219);

#line 2009
    uint2 list_0;

#line 2009
    uint mode_0;
    if((_S218 & 2U) != 0U)
    {

#line 2010
        list_0 = _S220;

#line 2010
        mode_0 = 0U;

#line 2010
    }
    else
    {

        if((_S218 & 1U) != 0U)
        {

            if(_S219 != 0U)
            {

#line 2017
                uint2 _S221 = cyDecalTableList_0(relativePosition_6, fragmentCentre_0, kernelContext_30);

#line 2017
                list_0 = _S221;

#line 2017
            }
            else
            {

#line 2017
                list_0 = uint2(0U) ;

#line 2017
            }

#line 2017
            mode_0 = 1U;

#line 2014
        }
        else
        {

#line 2014
            bool _S222;

#line 2019
            if((kernelContext_30->cyFrameView_0->frame_0->counts_0.w) != 0U)
            {

#line 2019
                _S222 = ((&kernelContext_30->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) != 0U;

#line 2019
            }
            else
            {

#line 2019
                _S222 = false;

#line 2019
            }

#line 2019
            if(_S222)
            {
                uint2 _S223 = uint2(kernelContext_30->cyFrameView_0->frame_0->extentAndInverse_0.xy);
                uint2 _S224 = uint2(fragmentCentre_0);

#line 2022
                float _S225 = viewDepthOf_0(relativePosition_6, kernelContext_30);

#line 2022
                uint3 _S226 = clusterCoordOf_1(&kernelContext_30->cyFrameView_0->frame_0->clusterGrid_0, _S224, _S223, _S225);

#line 2022
                uint _S227 = clusterIndexOf_1(&kernelContext_30->cyFrameView_0->frame_0->clusterGrid_0, _S226);

#line 2022
                list_0 = kernelContext_30->cyFrameView_0->clusterHeaders_0[_S227 * kernelContext_30->cyFrameView_0->frame_0->counts_0.z + 1U];

#line 2022
                mode_0 = 2U;

#line 2019
            }
            else
            {

#line 2019
                list_0 = _S220;

#line 2019
                mode_0 = 0U;

#line 2019
            }

#line 2014
        }

#line 2010
    }

#line 2010
    uint slot_5 = 0U;

#line 2030
    for(;;)
    {

#line 2030
        if(slot_5 < (list_0.y))
        {
        }
        else
        {

#line 2030
            break;
        }

#line 2030
        uint rank_1;


        if(mode_0 == 1U)
        {

#line 2033
            uint _S228 = cyDecalTableListEntry_0(list_0.x + slot_5, kernelContext_30);

#line 2033
            rank_1 = _S228;

#line 2033
        }
        else
        {

            if(mode_0 == 2U)
            {

#line 2037
                rank_1 = kernelContext_30->cyFrameView_0->clusterIndices_0[list_0.x + slot_5];

#line 2037
            }
            else
            {

#line 2037
                rank_1 = slot_5;

#line 2037
            }

#line 2033
        }

#line 2041
        if(rank_1 < _S219)
        {

#line 2041
            thread CyDecalReceiver_0 _S229 = receiver_3;

#line 2041
            cyApplyDecal_0(rank_1, &_S229, &decalled_0, kernelContext_30);

#line 2041
        }

#line 2030
        slot_5 = slot_5 + 1U;

#line 2030
    }

#line 2047
    surface_2->albedo_0 = (&decalled_0)->albedo_1;
    surface_2->roughness_0 = clamp((&decalled_0)->roughness_1, 0.01999999955296516, 1.0);
    surface_2->metallic_0 = saturate((&decalled_0)->metallic_1);
    surface_2->emission_0 = (&decalled_0)->emission_1;
    *normal_3 = (&decalled_0)->normal_2;
    return;
}


#line 1445
struct CyBakedLights_0
{
)cy_msl",
    R"cy_msl(    bool active_0;
    float4 mask_0;
};


#line 459
float4 cyMaterialSampleTexture_0(uint bindlessIndex_3, float2 uv_13, KernelContext_0 thread* kernelContext_31)
{
    return ((kernelContext_31->cyFrameGlobals_0->textures_0[bindlessIndex_3]).sample((kernelContext_31->cyFrameGlobals_0->sampler_0), (uv_13)));
}


#line 2126
CyBakedLights_0 bakedLightsOf_0(bool lightmapped_3, float2 uv_14, KernelContext_0 thread* kernelContext_32)
{
    thread CyBakedLights_0 baked_0;
    (&baked_0)->active_0 = lightmapped_3;
    (&baked_0)->mask_0 = float4(1.0) ;

#line 2130
    bool _S230;
    if(lightmapped_3)
    {

#line 2131
        _S230 = (kernelContext_32->cyFrameView_0->frame_0->lightmapLayout_0.w) != 4294967295U;

#line 2131
    }
    else
    {

#line 2131
        _S230 = false;

#line 2131
    }

#line 2131
    if(_S230)
    {

#line 2131
        float4 _S231 = cyMaterialSampleTexture_0(kernelContext_32->cyFrameView_0->frame_0->lightmapLayout_0.w, uv_14, kernelContext_32);

        (&baked_0)->mask_0 = _S231;

#line 2131
    }



    return baked_0;
}


#line 492
float4 transformToClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_33)
{
    float4 _S232 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_33->cyFrameView_0->frame_0->relativeToClipRow0_0, _S232), dot(kernelContext_33->cyFrameView_0->frame_0->relativeToClipRow1_0, _S232), dot(kernelContext_33->cyFrameView_0->frame_0->relativeToClipRow2_0, _S232), dot(kernelContext_33->cyFrameView_0->frame_0->relativeToClipRow3_0, _S232));
}


#line 1642
float2 frameClusterPixel_0(uint instanceFlags_0, float3 relativePosition_7, float2 fragmentCentre_1, KernelContext_0 thread* kernelContext_34)
{
    if((instanceFlags_0 & 256U) == 0U)
    {
        return fragmentCentre_1;
    }

#line 1646
    float4 _S233 = transformToClip_0(relativePosition_7, kernelContext_34);


    float _S234 = _S233.w;

#line 1649
    bool _S235;

#line 1649
    if(_S234 <= 0.0)
    {

#line 1649
        _S235 = true;

#line 1649
    }
    else
    {

#line 1649
        float _S236 = viewDepthOf_0(relativePosition_7, kernelContext_34);

#line 1649
        _S235 = _S236 < ((&kernelContext_34->cyFrameView_0->frame_0->clusterGrid_0)->nearPlane_0);

#line 1649
    }

#line 1649
    if(_S235)
    {
        return float2(-1.0, -1.0);
    }
    float2 _S237 = _S233.xy / float2(_S234) ;
    float _S238 = _S237.x;

#line 1654
    if((abs(_S238)) > 1.0)
    {

#line 1654
        _S235 = true;

#line 1654
    }
    else
    {

#line 1654
        _S235 = (abs(_S237.y)) > 1.0;

#line 1654
    }

#line 1654
    if(_S235)
    {
        return float2(-1.0, -1.0);
    }
    return float2(_S238 * 0.5 + 0.5, 0.5 - _S237.y * 0.5) * kernelContext_34->cyFrameView_0->frame_0->extentAndInverse_0.xy;
}


#line 1284
struct CySpotReceiver_0
{
    bool active_1;
    float3 plane_0;
    float3 normal_4;
};


#line 851
bool cySizedLights_0()
{



    return true;
}


#line 1263
float3 receiverPlane_0(float3 relativePosition_8, float3 fallback_0)
{
    float3 _S239 = cross(dfdx(relativePosition_8), dfdy(relativePosition_8));
    float _S240 = dot(_S239, _S239);

#line 1266
    float3 _S241;
    if(_S240 > 0.0)
    {

#line 1267
        _S241 = _S239 * float3(rsqrt(_S240)) ;

#line 1267
    }
    else
    {

#line 1267
        _S241 = fallback_0;

#line 1267
    }

#line 1267
    return _S241;
}


#line 1469
CySpotReceiver_0 spotReceiverOf_0(uint instanceFlags_1, float3 relativePosition_9, float3 normal_5, KernelContext_0 thread* kernelContext_35)
{
    thread CySpotReceiver_0 receiver_4;

#line 1471
    bool _S242;
    if((kernelContext_35->cyFrameView_0->frame_0->spotShadowControl_0.y) != 0U)
    {

#line 1472
        _S242 = true;

#line 1472
    }
    else
    {

#line 1473
        if(cySizedLights_0())
        {

#line 1473
            _S242 = (kernelContext_35->cyFrameView_0->frame_0->lampShadowControl_0.y) != 0U;

#line 1473
        }
        else
        {

#line 1473
            _S242 = false;

#line 1473
        }

#line 1472
    }
    if(_S242)
    {

#line 1473
        _S242 = (instanceFlags_1 & 8U) != 0U;

#line 1473
    }
    else
    {

#line 1473
        _S242 = false;

#line 1473
    }

#line 1472
    (&receiver_4)->active_1 = _S242;


    (&receiver_4)->plane_0 = normal_5;
    (&receiver_4)->normal_4 = normal_5;
    if(_S242)
    {
        (&receiver_4)->plane_0 = receiverPlane_0(relativePosition_9, normal_5);

#line 1477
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
    float _S243 = distanceSquared_0 / max(range_1 * range_1, 9.99999997475242708e-07);
    float _S244 = saturate(1.0 - _S243 * _S243);
    return _S244 * _S244 / max(distanceSquared_0, 0.00009999999747379);
}

LightSample_0 evaluateLight_0(const Light_0 thread* light_0, float3 surfaceRelativeToCamera_0)
{
    thread LightSample_0 result_4;

#line 70
    uint _S245 = light_0->kind_0;
    if((light_0->kind_0) == 0U)
    {
        (&result_4)->direction_1 = - light_0->direction_0;
        (&result_4)->attenuation_0 = 1.0;
        (&result_4)->illuminance_0 = light_0->color_0 * float3(light_0->intensity_0) ;
        return result_4;
    }

    float3 _S246 = light_0->positionRelativeToCamera_0 - surfaceRelativeToCamera_0;
    float _S247 = dot(_S246, _S246);
    (&result_4)->direction_1 = _S246 * float3(rsqrt(max(_S247, 9.99999993922529029e-09))) ;
    (&result_4)->attenuation_0 = distanceAttenuation_0(_S247, light_0->range_0);

    if(_S245 == 2U)
    {

        float _S248 = saturate(dot(- (&result_4)->direction_1, light_0->direction_0) * light_0->spotScaleBias_0.x + light_0->spotScaleBias_0.y);
        (&result_4)->attenuation_0 = (&result_4)->attenuation_0 * (_S248 * _S248);

#line 84
    }
    else
    {



        if(_S245 == 3U)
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


#line 1035 "src/rendering/shaders/cy/frame.slang"
struct CySunMaps_0
{
    uint count_3;
    uint index_11;
    float next_0;
};


CySunMaps_0 cySunShadowMaps_0(float3 relativePosition_10, KernelContext_0 thread* kernelContext_36)
{
    thread CySunMaps_0 maps_0;
    uint _S249 = min((kernelContext_36->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U);

#line 1046
    (&maps_0)->count_3 = _S249;
    (&maps_0)->index_11 = _S249;
    (&maps_0)->next_0 = 0.0;
    float _S250 = length(relativePosition_10);

#line 1049
    uint candidate_0 = 0U;
    for(;;)
    {

#line 1050
        if(candidate_0 < ((&maps_0)->count_3))
        {
        }
        else
        {

#line 1050
            break;
        }
        float _S251 = kernelContext_36->cyFrameView_0->frame_0->sunCascades_0[candidate_0].w;
        if(_S250 < _S251)
        {
            float _S252 = max(_S251 * kernelContext_36->cyFrameView_0->frame_0->sunCascadeBlend_0.x, 0.00100000004749745);
            (&maps_0)->next_0 = saturate((_S250 - (_S251 - _S252)) / _S252);
            if((candidate_0 + 1U) == ((&maps_0)->count_3))
            {
                (&maps_0)->next_0 = 1.0 - (1.0 - (&maps_0)->next_0) * kernelContext_36->cyFrameView_0->frame_0->sunCascadeBlend_0.y;

#line 1057
            }



            (&maps_0)->index_11 = candidate_0;
            break;
        }

#line 1050
        candidate_0 = candidate_0 + 1U;

#line 1050
    }

#line 1065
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




CySunPlace_0 cySunPlace_0(uint map_3, float3 relativePosition_11, KernelContext_0 thread* kernelContext_37)
{
    float4 _S253 = float4(relativePosition_11, 1.0);
    float2 at_1 = float2(dot(kernelContext_37->cyFrameView_0->frame_0->shadowToClipRow0_0, _S253), dot(kernelContext_37->cyFrameView_0->frame_0->shadowToClipRow1_0, _S253));
    thread CySunPlace_0 place_0;
    uint _S254 = kernelContext_37->cyFrameView_0->frame_0->sunCascadeControl_0.y;
    uint side_2 = kernelContext_37->cyFrameView_0->frame_0->shadowControl_0.z;

    float _S255 = 0.5 / float(max(side_2, 1U));

#line 1090
    uint corner_3;

#line 1090
    uint side_3;

#line 1090
    float texelDepth_1;

#line 1090
    float2 at_2;
    if(map_3 < (min((kernelContext_37->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U)))
    {

        float _S256 = kernelContext_37->cyFrameView_0->frame_0->sunCascades_0[map_3].x;

#line 1094
        float2 _S257 = at_1 * float2(_S256)  + kernelContext_37->cyFrameView_0->frame_0->sunCascades_0[map_3].yz;

        uint side_4 = kernelContext_37->cyFrameView_0->frame_0->sunCascadeControl_0.z;
        float _S258 = 0.5 / (_S256 * float(max(side_4, 1U)));

#line 1097
        corner_3 = kernelContext_37->cyFrameView_0->frame_0->sunCascadeCorners_0[map_3];

#line 1097
        side_3 = side_4;

#line 1097
        texelDepth_1 = _S258;

#line 1097
        at_2 = _S257;

#line 1091
    }
    else
    {

#line 1091
        corner_3 = _S254;

#line 1091
        side_3 = side_2;

#line 1091
        texelDepth_1 = _S255;

#line 1091
        at_2 = at_1;

#line 1091
    }

#line 1099
    (&place_0)->corner_2 = int2(int(corner_3 & 65535U), int(corner_3 >> 16U));
    (&place_0)->side_1 = int(side_3);
    (&place_0)->texelDepth_0 = texelDepth_1;
    (&place_0)->inside_0 = all((abs(at_2)) <= (float2(1.0) ));

#line 1102
    float2 _S259 = float2(0.5) ;
    (&place_0)->texel_5 = (float2(at_2.x, - at_2.y) * _S259 + _S259) * float2(float(side_3))  - _S259;
    (&place_0)->reference_1 = dot(kernelContext_37->cyFrameView_0->frame_0->shadowToClipRow2_0, _S253) + 2.0 * texelDepth_1;
    return place_0;
}


#line 957
float softMapTent_0(const CySoftMap_0 thread* map_4, KernelContext_0 thread* kernelContext_38)
{
    float2 _S260 = floor(map_4->at_0);
    float2 _S261 = map_4->at_0 - _S260;
    float _S262 = _S261.x;

#line 961
    float4 _S263 = float4(3.0) ;

#line 961
    float4 _S264 = float4(1.0 - _S262, 1.0, 1.0, _S262) / _S263;
    float _S265 = _S261.y;

#line 962
    float4 _S266 = float4(1.0 - _S265, 1.0, 1.0, _S265) / _S263;

#line 962
    int y_2 = int(0);

#line 962
    float visible_0 = 0.0;

    for(;;)
    {

#line 964
        if(y_2 < int(4))
        {
        }
        else
        {

#line 964
            break;
        }

#line 964
        int x_4 = int(0);

        for(;;)
        {

#line 966
            if(x_4 < int(4))
            {
            }
            else
            {

#line 966
                break;
            }
            int _S267 = x_4 - int(1);

#line 968
            int _S268 = y_2 - int(1);

#line 968
            float _S269 = softMapDepth_0(map_4, map_4->slot_2, int(1), int2(_S260) + int2(_S267, _S268), kernelContext_38);
            float2 _S270 = abs(float2(float(_S267), float(_S268)) - _S261);

#line 969
            float _S271;

            if((map_4->reference_0 + map_4->step_0 * max(_S270.x, _S270.y)) >= _S269)
            {

#line 971
                _S271 = _S264[x_4] * _S266[y_2];

#line 971
            }
            else
            {

#line 971
                _S271 = 0.0;

#line 971
            }

#line 971
            float visible_1 = visible_0 + _S271;

#line 966
            x_4 = x_4 + int(1);

#line 966
            visible_0 = visible_1;

#line 966
        }

#line 964
        y_2 = y_2 + int(1);

#line 964
    }

#line 974
    return visible_0;
}


#line 983
float softMapDisc_0(const CySoftMap_0 thread* map_5, float radius_1, KernelContext_0 thread* kernelContext_39)
{
    float _S272 = 1.25 * radius_1;

#line 985
    int _S273;
    if(_S272 <= 7.5)
    {

#line 986
        _S273 = int(1);

#line 986
    }
    else
    {

#line 986
        if(_S272 <= 15.0)
        {

#line 986
            _S273 = int(2);

#line 986
        }
        else
        {

#line 986
            _S273 = int(4);

#line 986
        }

#line 986
    }

#line 986
    float2 _S274 = map_5->at_0;
    int2 _S275 = int2(ceil(map_5->at_0 / float2(float(_S273))  - float2(3.5) ));
    float _S276 = 0.5 / map_5->slope_0;

#line 988
    int y_3 = int(0);

#line 988
    float all_0 = 0.0;

#line 988
    float hidden_0 = 0.0;


    for(;;)
    {

#line 991
        if(y_3 < int(8))
        {
        }
        else
        {

#line 991
            break;
        }

#line 991
        int x_5 = int(0);

        for(;;)
        {

#line 993
            if(x_5 < int(8))
            {
            }
            else
            {

#line 993
                break;
            }
            int2 _S277 = (_S275 + int2(x_5, y_3)) * int2(_S273) ;
            float _S278 = length(float2(_S277) - _S274);
            float _S279 = saturate(1.0 - _S278 * _S278 / (_S272 * _S272));
            float _S280 = map_5->step_0 * _S278;

#line 998
            float _S281 = max(_S280, _S276 * (_S278 - 1.83000004291534424));

#line 998
            float _S282 = softMapDepth_0(map_5, map_5->slot_2, int(1), _S277, kernelContext_39);

#line 1003
            bool _S283 = _S282 > (map_5->reference_0 + _S281);

#line 1003
            bool _S284;
            if(_S282 > (map_5->reference_0 + _S280))
            {

#line 1004
                _S284 = !_S283;

#line 1004
            }
            else
            {

#line 1004
                _S284 = false;

#line 1004
            }

#line 1004
            float _S285;

#line 1004
            if(_S284)
            {

#line 1004
                _S285 = 0.0;

#line 1004
            }
            else
            {

#line 1004
                _S285 = _S279;

#line 1004
            }

#line 1004
            float all_1 = all_0 + _S285;

#line 1004
            float _S286;
            if(_S283)
            {

#line 1005
                _S286 = _S279;

#line 1005
            }
            else
            {

#line 1005
                _S286 = 0.0;

#line 1005
            }

#line 1005
            float hidden_1 = hidden_0 + _S286;

#line 993
            x_5 = x_5 + int(1);

#line 993
            all_0 = all_1;

#line 993
            hidden_0 = hidden_1;

#line 993
        }

#line 991
        y_3 = y_3 + int(1);

#line 991
    }

#line 1008
    return 1.0 - hidden_0 / max(all_0, 9.99999997475242708e-07);
}


#line 983
float softMapDisc_1(const CySoftMap_0 thread* map_6, float radius_2, KernelContext_0 thread* kernelContext_40)
{
    float _S287 = 1.25 * radius_2;

#line 985
    int _S288;
    if(_S287 <= 7.5)
    {

#line 986
        _S288 = int(1);

#line 986
    }
    else
    {

#line 986
        if(_S287 <= 15.0)
        {

#line 986
            _S288 = int(2);

#line 986
        }
        else
        {

#line 986
            _S288 = int(4);

#line 986
        }

#line 986
    }

#line 986
    float2 _S289 = map_6->at_0;
    int2 _S290 = int2(ceil(map_6->at_0 / float2(float(_S288))  - float2(7.5) ));
    float _S291 = 0.5 / map_6->slope_0;

#line 988
    int y_4 = int(0);

#line 988
    float all_2 = 0.0;

#line 988
    float hidden_2 = 0.0;


    for(;;)
    {

#line 991
        if(y_4 < int(16))
        {
        }
        else
        {

#line 991
            break;
        }

#line 991
        int x_6 = int(0);

        for(;;)
        {

#line 993
            if(x_6 < int(16))
            {
            }
            else
            {

#line 993
                break;
            }
            int2 _S292 = (_S290 + int2(x_6, y_4)) * int2(_S288) ;
            float _S293 = length(float2(_S292) - _S289);
            float _S294 = saturate(1.0 - _S293 * _S293 / (_S287 * _S287));
            float _S295 = map_6->step_0 * _S293;

#line 998
)cy_msl",
    R"cy_msl(            float _S296 = max(_S295, _S291 * (_S293 - 1.83000004291534424));

#line 998
            float _S297 = softMapDepth_0(map_6, map_6->slot_2, int(1), _S292, kernelContext_40);

#line 1003
            bool _S298 = _S297 > (map_6->reference_0 + _S296);

#line 1003
            bool _S299;
            if(_S297 > (map_6->reference_0 + _S295))
            {

#line 1004
                _S299 = !_S298;

#line 1004
            }
            else
            {

#line 1004
                _S299 = false;

#line 1004
            }

#line 1004
            float _S300;

#line 1004
            if(_S299)
            {

#line 1004
                _S300 = 0.0;

#line 1004
            }
            else
            {

#line 1004
                _S300 = _S294;

#line 1004
            }

#line 1004
            float all_3 = all_2 + _S300;

#line 1004
            float _S301;
            if(_S298)
            {

#line 1005
                _S301 = _S294;

#line 1005
            }
            else
            {

#line 1005
                _S301 = 0.0;

#line 1005
            }

#line 1005
            float hidden_3 = hidden_2 + _S301;

#line 993
            x_6 = x_6 + int(1);

#line 993
            all_2 = all_3;

#line 993
            hidden_2 = hidden_3;

#line 993
        }

#line 991
        y_4 = y_4 + int(1);

#line 991
    }

#line 1008
    return 1.0 - hidden_2 / max(all_2, 9.99999997475242708e-07);
}

float softMapVisibility_0(const CySoftMap_0 thread* map_7, KernelContext_0 thread* kernelContext_41)
{

#line 1011
    float _S302 = softMapEdge_1(map_7, kernelContext_41);


    if(_S302 <= 0.0)
    {
        return 1.0;
    }
    if(_S302 <= 1.83000004291534424)
    {

#line 1018
        float _S303 = softMapTent_0(map_7, kernelContext_41);

        return _S303;
    }

#line 1020
    float _S304;

    if((1.25 * _S302) <= 3.5)
    {

#line 1022
        float _S305 = softMapDisc_0(map_7, _S302, kernelContext_41);

#line 1022
        _S304 = _S305;

#line 1022
    }
    else
    {

#line 1022
        float _S306 = softMapDisc_1(map_7, _S302, kernelContext_41);

#line 1022
        _S304 = _S306;

#line 1022
    }

#line 1022
    return _S304;
}


#line 1109
float cySunDepth_0(const CySunPlace_0 thread* place_1, int2 texel_6, KernelContext_0 thread* kernelContext_42)
{
    int _S307 = place_1->side_1 - int(1);

#line 1111
    float4 _S308 = cyMaterialLoadTexture_0(kernelContext_42->cyFrameView_0->frame_0->shadowControl_0.x, uint2(place_1->corner_2 + clamp(texel_6, int2(int(0), int(0)), int2(_S307, _S307))), kernelContext_42);
    return _S308.x;
}


float sunMapVisibility_0(uint map_8, float3 relativePosition_12, KernelContext_0 thread* kernelContext_43)
{

#line 1116
    CySunPlace_0 _S309 = cySunPlace_0(map_8, relativePosition_12, kernelContext_43);


    if(!_S309.inside_0)
    {
        return 1.0;
    }

#line 1121
    bool _S310;

    if(cySizedLights_0())
    {

#line 1123
        _S310 = (kernelContext_43->cyFrameView_0->frame_0->sunCascadeBlend_0.z) > 0.0;

#line 1123
    }
    else
    {

#line 1123
        _S310 = false;

#line 1123
    }

#line 1123
    if(_S310)
    {
        thread CySoftMap_0 soft_0;
        (&soft_0)->slot_2 = kernelContext_43->cyFrameView_0->frame_0->shadowControl_0.x;
        (&soft_0)->blocks_0 = kernelContext_43->cyFrameView_0->frame_0->sunCascadeControl_0.w;
        (&soft_0)->corner_0 = _S309.corner_2;
        (&soft_0)->side_0 = _S309.side_1;
        (&soft_0)->at_0 = _S309.texel_5;
        (&soft_0)->reference_0 = _S309.reference_1;
        (&soft_0)->step_0 = _S309.texelDepth_0;
        float _S311 = kernelContext_43->cyFrameView_0->frame_0->sunCascadeBlend_0.z / _S309.texelDepth_0;

#line 1133
        (&soft_0)->slope_0 = _S311;
        (&soft_0)->widest_0 = max(min(min(kernelContext_43->cyFrameView_0->frame_0->sunCascadeBlend_0.w / _S309.texelDepth_0, 22.39999961853027344), _S311 * (1.0 - _S309.reference_1)), 1.83000004291534424);



        (&soft_0)->lean_0 = float2(0.0, 0.0);

#line 1138
        thread CySoftMap_0 _S312 = soft_0;

#line 1138
        float _S313 = softMapVisibility_0(&_S312, kernelContext_43);
        return _S313;
    }
    float2 _S314 = floor(_S309.texel_5);
    float2 _S315 = _S309.texel_5 - _S314;
    float _S316 = _S315.x;

#line 1143
    float4 _S317 = float4(3.0) ;

#line 1143
    float4 _S318 = float4(1.0 - _S316, 1.0, 1.0, _S316) / _S317;
    float _S319 = _S315.y;

#line 1144
    float4 _S320 = float4(1.0 - _S319, 1.0, 1.0, _S319) / _S317;

#line 1144
    int y_5 = int(0);

#line 1144
    float visible_2 = 0.0;

    for(;;)
    {

#line 1146
        if(y_5 < int(4))
        {
        }
        else
        {

#line 1146
            break;
        }

#line 1146
        int x_7 = int(0);

        for(;;)
        {

#line 1148
            if(x_7 < int(4))
            {
            }
            else
            {

#line 1148
                break;
            }
            int2 _S321 = int2(_S314) + int2(x_7 - int(1), y_5 - int(1));

#line 1150
            thread CySunPlace_0 _S322 = _S309;

#line 1150
            float _S323 = cySunDepth_0(&_S322, _S321, kernelContext_43);

#line 1150
            float _S324;
            if((_S309.reference_1) >= _S323)
            {

#line 1151
                _S324 = _S318[x_7] * _S320[y_5];

#line 1151
            }
            else
            {

#line 1151
                _S324 = 0.0;

#line 1151
            }

#line 1151
            float visible_3 = visible_2 + _S324;

#line 1148
            x_7 = x_7 + int(1);

#line 1148
            visible_2 = visible_3;

#line 1148
        }

#line 1146
        y_5 = y_5 + int(1);

#line 1146
    }

#line 1154
    return visible_2;
}

float sunCascadeVisibility_0(float3 relativePosition_13, float3 normal_6, KernelContext_0 thread* kernelContext_44)
{

#line 1157
    CySunMaps_0 _S325 = cySunShadowMaps_0(relativePosition_13, kernelContext_44);


    float3 _S326 = relativePosition_13 + normal_6 * float3(0.00499999988824129) ;

#line 1160
    uint step_1 = 0U;

#line 1160
    float visible_4 = 0.0;



    for(;;)
    {

#line 1164
        if(step_1 < 2U)
        {
        }
        else
        {

#line 1164
            break;
        }

#line 1164
        float _S327;

        if(step_1 == 0U)
        {

#line 1166
            _S327 = 1.0 - _S325.next_0;

#line 1166
        }
        else
        {

#line 1166
            _S327 = _S325.next_0;

#line 1166
        }
        if(_S327 > 0.0)
        {

#line 1167
            float _S328 = sunMapVisibility_0(_S325.index_11 + step_1, _S326, kernelContext_44);

#line 1167
            visible_4 = visible_4 + _S327 * _S328;

#line 1167
        }

#line 1164
        step_1 = step_1 + 1U;

#line 1164
    }

#line 1172
    return visible_4;
}


#line 499
float4 transformToShadowClip_0(float3 relative_2, KernelContext_0 thread* kernelContext_45)
{
    float4 _S329 = float4(relative_2, 1.0);
    return float4(dot(kernelContext_45->cyFrameView_0->frame_0->shadowToClipRow0_0, _S329), dot(kernelContext_45->cyFrameView_0->frame_0->shadowToClipRow1_0, _S329), dot(kernelContext_45->cyFrameView_0->frame_0->shadowToClipRow2_0, _S329), dot(kernelContext_45->cyFrameView_0->frame_0->shadowToClipRow3_0, _S329));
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
float pcssVisibility_0(const CyFrameShadowMap_0 thread* source_4, float2 uv_15, float receiver_6, const PcssShape_0 thread* shape_3, float rotation_2, KernelContext_0 thread* kernelContext_46)
{

#line 182
    float _S330 = shape_3->penumbraPerDepth_0;

#line 182
    float _S331 = shape_3->minRadius_0;

#line 182
    float _S332 = shape_3->maxRadius_0;

#line 182
    PcssBlockers_0 _S333 = pcssBlockerSearch_0(source_4, uv_15, receiver_6, clamp((1.0 - receiver_6) * shape_3->penumbraPerDepth_0, shape_3->minRadius_0, shape_3->maxRadius_0), rotation_2, shape_3->blockerTaps_0, kernelContext_46);

#line 189
    if((_S333.count_2) == 0.0)
    {
        return 1.0;
    }

#line 191
    float _S334 = pcssFilter_0(source_4, uv_15, receiver_6, clamp(pcssPenumbraRadius_0(receiver_6, _S333.averageDepth_0, _S330), _S331, _S332), rotation_2, shape_3->filterTaps_0, kernelContext_46);



    return _S334;
}


#line 805 "src/rendering/shaders/cy/frame.slang"
float softShadowVisibility_0(float2 uv_16, float reference_2, float2 pixel_4, KernelContext_0 thread* kernelContext_47)
{
    thread CyFrameShadowMap_0 map_9;
    (&map_9)->slot_1 = kernelContext_47->cyFrameView_0->frame_0->shadowControl_0.x;
    thread PcssShape_0 shape_4;
    (&shape_4)->penumbraPerDepth_0 = kernelContext_47->cyFrameView_0->frame_0->softShadowShape_0.x;
    (&shape_4)->minRadius_0 = kernelContext_47->cyFrameView_0->frame_0->softShadowShape_0.y;
    (&shape_4)->maxRadius_0 = kernelContext_47->cyFrameView_0->frame_0->softShadowShape_0.z;
    (&shape_4)->blockerTaps_0 = int(max(kernelContext_47->cyFrameView_0->frame_0->softShadowControl_0.z, 1U));
    (&shape_4)->filterTaps_0 = int(max(kernelContext_47->cyFrameView_0->frame_0->softShadowControl_0.w, 1U));
    float _S335 = shadowDiscRotation_0(pixel_4);

#line 815
    thread CyFrameShadowMap_0 _S336 = map_9;

#line 815
    thread PcssShape_0 _S337 = shape_4;

#line 815
    float _S338 = pcssVisibility_0(&_S336, uv_16, reference_2, &_S337, _S335, kernelContext_47);

#line 815
    return _S338;
}


#line 1203
float directionalShadowVisibility_0(float3 relativePosition_14, float3 normal_7, float2 fragmentCentre_2, KernelContext_0 thread* kernelContext_48)
{

#line 1203
    bool _S339;

    if((kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.w) == 0U)
    {

#line 1205
        _S339 = true;

#line 1205
    }
    else
    {

#line 1205
        _S339 = (kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.x) == 4294967295U;

#line 1205
    }

#line 1205
    if(_S339)
    {
        return 1.0;
    }
    if(((kernelContext_48->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 2147483648U) != 0U)
    {

#line 1209
        float _S340 = sunCascadeVisibility_0(relativePosition_14, normal_7, kernelContext_48);

        return _S340;
    }

#line 1211
    float4 _S341 = transformToShadowClip_0(relativePosition_14 + normal_7 * float3(0.00499999988824129) , kernelContext_48);


    float _S342 = _S341.w;

#line 1214
    if(_S342 <= 0.0)
    {
        return 1.0;
    }
    float3 _S343 = _S341.xyz / float3(_S342) ;
    float _S344 = _S343.x * 0.5 + 0.5;

#line 1219
    float _S345 = 0.5 - _S343.y * 0.5;

#line 1219
    float2 _S346 = float2(_S344, _S345);
    if(_S344 < 0.0)
    {

#line 1220
        _S339 = true;

#line 1220
    }
    else
    {

#line 1220
        _S339 = _S344 > 1.0;

#line 1220
    }

#line 1220
    if(_S339)
    {

#line 1220
        _S339 = true;

#line 1220
    }
    else
    {

#line 1220
        _S339 = _S345 < 0.0;

#line 1220
    }

#line 1220
    if(_S339)
    {

#line 1220
        _S339 = true;

#line 1220
    }
    else
    {

#line 1220
        _S339 = _S345 > 1.0;

#line 1220
    }

#line 1220
    if(_S339)
    {
        return 1.0;
    }
    float _S347 = 1.0 / float(max(kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.z, 1U));
    float _S348 = _S343.z + 0.00050000002374873;
    if(((kernelContext_48->cyFrameView_0->frame_0->softShadowControl_0.x) & 1U) != 0U)
    {

#line 1226
        float _S349 = softShadowVisibility_0(_S346, _S348, fragmentCentre_2, kernelContext_48);

        return _S349;
    }

#line 1228
    int y_6 = int(-1);

#line 1228
    float visible_5 = 0.0;


    for(;;)
    {

#line 1231
        if(y_6 <= int(1))
        {
        }
        else
        {

#line 1231
            break;
        }

#line 1231
        int x_8 = int(-1);

        for(;;)
        {

#line 1233
            if(x_8 <= int(1))
            {
            }
            else
            {

#line 1233
                break;
            }

#line 1233
            float4 _S350 = cyMaterialSampleTextureLevel_0(kernelContext_48->cyFrameView_0->frame_0->shadowControl_0.x, _S346 + float2(float(x_8), float(y_6)) * float2(_S347) , 0.0, kernelContext_48);

#line 1233
            float _S351;



            if(_S348 >= (_S350.x))
            {

#line 1237
                _S351 = 1.0;

#line 1237
            }
            else
            {

#line 1237
                _S351 = 0.0;

#line 1237
            }

#line 1237
            float visible_6 = visible_5 + _S351;

#line 1233
            x_8 = x_8 + int(1);

#line 1233
            visible_5 = visible_6;

#line 1233
        }

#line 1231
        y_6 = y_6 + int(1);

#line 1231
    }

#line 1240
    return visible_5 / 9.0;
}


#line 821
float contactShadowVisibility_0(float2 fragmentCentre_3, KernelContext_0 thread* kernelContext_49)
{

#line 821
    bool _S352;

    if(((kernelContext_49->cyFrameView_0->frame_0->softShadowControl_0.x) & 2U) == 0U)
    {

#line 823
        _S352 = true;

#line 823
    }
    else
    {

#line 823
        _S352 = (kernelContext_49->cyFrameView_0->frame_0->softShadowControl_0.y) == 4294967295U;

#line 823
    }

#line 823
    if(_S352)
    {

        return 1.0;
    }

#line 826
    float4 _S353 = cyMaterialSampleTextureLevel_0(kernelContext_49->cyFrameView_0->frame_0->softShadowControl_0.y, fragmentCentre_3 * kernelContext_49->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_49);


    return _S353.x;
}


#line 1587
float frameContactVisibility_0(uint instanceFlags_2, float2 fragmentCentre_4, KernelContext_0 thread* kernelContext_50)
{

#line 1587
    bool _S354;

    if((instanceFlags_2 & 256U) != 0U)
    {

#line 1589
        _S354 = ((kernelContext_50->cyFrameView_0->frame_0->viewmodelControl_0.x) & 1U) == 0U;

#line 1589
    }
    else
    {

#line 1589
        _S354 = false;

#line 1589
    }

#line 1589
    if(_S354)
    {

        return 1.0;
    }

#line 1592
    float _S355 = contactShadowVisibility_0(fragmentCentre_4, kernelContext_50);

    return _S355;
}


#line 1453
float bakedLightFactor_0(uint index_12, float4 mask_1, KernelContext_0 thread* kernelContext_51)
{

#line 1453
    bool _S356;

    if(index_12 < 128U)
    {

#line 1455
        _S356 = (((kernelContext_51->cyFrameView_0->frame_0->lightmapDirectLights_0[index_12 >> 5U]) >> (index_12 & 31U)) & 1U) != 0U;

#line 1455
    }
    else
    {

#line 1455
        _S356 = false;

#line 1455
    }

#line 1455
    if(_S356)
    {
        return 0.0;
    }

#line 1457
    uint channel_0 = 0U;

    for(;;)
    {

#line 1459
        if(channel_0 < 4U)
        {
        }
        else
        {

#line 1459
            break;
        }
        if((kernelContext_51->cyFrameView_0->frame_0->lightmapShadowLights_0[channel_0]) == index_12)
        {
            return mask_1[channel_0];
        }

#line 1459
        channel_0 = channel_0 + 1U;

#line 1459
    }

#line 1466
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
    float _S357 = roughness_2 * roughness_2;
    float _S358 = _S357 * _S357;
    float _S359 = normalDotHalf_0 * normalDotHalf_0 * (_S358 - 1.0) + 1.0;
    return _S358 / max(3.14159274101257324 * _S359 * _S359, 1.00000001168609742e-07);
}


)cy_msl",
    R"cy_msl(float visibilitySmithGgxCorrelated_0(float normalDotView_0, float normalDotLight_0, float roughness_3)
{

    float _S360 = roughness_3 * roughness_3;
    float _S361 = _S360 * _S360;
    float _S362 = 1.0 - _S361;



    return 0.5 / max(normalDotLight_0 * sqrt(normalDotView_0 * normalDotView_0 * _S362 + _S361) + normalDotView_0 * sqrt(normalDotLight_0 * normalDotLight_0 * _S362 + _S361), 1.00000001168609742e-07);
}

float3 fresnelSchlick_0(float3 f0_0, float viewDotHalf_0)
{

    return f0_0 + (float3(1.0)  - f0_0) * float3(pow(saturate(1.0 - viewDotHalf_0), 5.0)) ;
}


#line 45
float3 specularGgx_0(float3 normal_8, float3 view_0, float3 light_1, float roughness_4, float3 f0_1)
{
    float3 _S363 = normalize(view_0 + light_1);

#line 56
    return float3((distributionGgx_0(saturate(dot(normal_8, _S363)), roughness_4) * visibilitySmithGgxCorrelated_0(saturate(dot(normal_8, view_0)) + 0.00000999999974738, saturate(dot(normal_8, light_1)), roughness_4)))  * fresnelSchlick_0(f0_1, saturate(dot(view_0, _S363)));
}


#line 108 "src/rendering/shaders/cy/material.slang"
float3 shadeSurfaceWithLight_0(const Surface_0 thread* surface_3, float3 worldNormal_0, float3 viewDirection_0, const LightSample_0 thread* sample_0)
{

#line 109
    float3 _S364 = sample_0->direction_1;

    float _S365 = saturate(dot(worldNormal_0, sample_0->direction_1));
    if(_S365 <= 0.0)
    {
        return float3(0.0) ;
    }

#line 120
    return (diffuseLambert_0(surface_3->albedo_0 * float3((1.0 - surface_3->metallic_0)) ) + specularGgx_0(worldNormal_0, viewDirection_0, _S364, surface_3->roughness_0, computeF0_0(surface_3->albedo_0, surface_3->metallic_0))) * sample_0->illuminance_0 * float3(_S365) ;
}


#line 1598 "src/rendering/shaders/cy/frame.slang"
float3 directionalContribution_0(uint global_0, const Surface_0 thread* surface_4, float3 relativePosition_15, float3 normal_9, float3 viewDir_0, float2 fragmentCentre_5, uint instanceFlags_3, const CyBakedLights_0 thread* baked_1, KernelContext_0 thread* kernelContext_52)
{
    thread Light_0 _S366 = kernelContext_52->cyFrameView_0->lights_0[global_0];

#line 1600
    LightSample_0 _S367 = evaluateLight_0(&_S366, relativePosition_15);

#line 1600
    bool _S368;

#line 1606
    if(global_0 == (kernelContext_52->cyFrameView_0->frame_0->shadowControl_0.y))
    {

#line 1606
        _S368 = (instanceFlags_3 & 8U) != 0U;

#line 1606
    }
    else
    {

#line 1606
        _S368 = false;

#line 1606
    }

#line 1606
    float visibility_0;
    if(_S368)
    {

#line 1607
        float _S369 = directionalShadowVisibility_0(relativePosition_15, normal_9, fragmentCentre_5, kernelContext_52);

#line 1607
        float _S370 = frameContactVisibility_0(instanceFlags_3, fragmentCentre_5, kernelContext_52);

#line 1607
        visibility_0 = min(_S369, _S370);

#line 1607
    }
    else
    {

#line 1607
        visibility_0 = 1.0;

#line 1607
    }

#line 1614
    if(baked_1->active_0)
    {

#line 1614
        float _S371 = bakedLightFactor_0(global_0, baked_1->mask_0, kernelContext_52);

#line 1614
        visibility_0 = min(visibility_0, _S371);

#line 1614
    }

#line 1614
    thread LightSample_0 _S372 = _S367;

#line 1614
    float3 _S373 = shadeSurfaceWithLight_0(surface_4, normal_9, viewDir_0, &_S372);



    return _S373 * float3(visibility_0) ;
}


#line 1626
struct LocalLightWalk_0
{
    uint count_4;
    uint offset_1;
    bool clustered_0;
    bool stochastic_0;
    uint selected_0;
    float weight_3;
};


#line 1661
LocalLightWalk_0 localLightWalk_0(float3 relativePosition_16, float2 clusterPixel_0, float2 fragmentCentre_6, KernelContext_0 thread* kernelContext_53)
{
    thread LocalLightWalk_0 walk_0;
    (&walk_0)->count_4 = kernelContext_53->cyFrameView_0->frame_0->counts_0.x;
    (&walk_0)->offset_1 = 0U;
    (&walk_0)->clustered_0 = false;
    (&walk_0)->stochastic_0 = false;
    (&walk_0)->selected_0 = 0U;
    (&walk_0)->weight_3 = 0.0;

#line 1669
    bool _S374;


    if(((kernelContext_53->cyFrameView_0->frame_0->lightingControl_0.w) & 1U) != 0U)
    {

#line 1672
        float4 _S375 = cyMaterialSampleTextureLevel_0(kernelContext_53->cyFrameView_0->frame_0->lightingControl_0.z, fragmentCentre_6 * kernelContext_53->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_53);



        (&walk_0)->stochastic_0 = true;
        (&walk_0)->weight_3 = _S375.y;
        float _S376 = _S375.x;

#line 1678
        if(_S376 >= 0.0)
        {

#line 1678
            _S374 = ((&walk_0)->weight_3) > 0.0;

#line 1678
        }
        else
        {

#line 1678
            _S374 = false;

#line 1678
        }

#line 1678
        if(_S374)
        {

#line 1678
            _S374 = _S376 < float((&walk_0)->count_4);

#line 1678
        }
        else
        {

#line 1678
            _S374 = false;

#line 1678
        }

#line 1678
        uint _S377;
        if(_S374)
        {

#line 1679
            _S377 = uint(_S376);

#line 1679
        }
        else
        {

#line 1679
            _S377 = 0U;

#line 1679
        }

#line 1679
        (&walk_0)->selected_0 = _S377;
        if(_S374)
        {

#line 1680
            _S377 = 1U;

#line 1680
        }
        else
        {

#line 1680
            _S377 = 0U;

#line 1680
        }

#line 1680
        (&walk_0)->count_4 = _S377;
        return walk_0;
    }
    if((kernelContext_53->cyFrameView_0->frame_0->counts_0.w) == 0U)
    {

#line 1683
        _S374 = true;

#line 1683
    }
    else
    {

#line 1683
        _S374 = ((&kernelContext_53->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) == 0U;

#line 1683
    }

#line 1683
    if(_S374)
    {

#line 1683
        _S374 = true;

#line 1683
    }
    else
    {

#line 1683
        _S374 = (clusterPixel_0.x) < 0.0;

#line 1683
    }

#line 1683
    if(_S374)
    {
        return walk_0;
    }
    uint2 _S378 = uint2(kernelContext_53->cyFrameView_0->frame_0->extentAndInverse_0.xy);
    uint2 _S379 = uint2(clusterPixel_0);

#line 1688
    float _S380 = viewDepthOf_0(relativePosition_16, kernelContext_53);

#line 1688
    uint3 _S381 = clusterCoordOf_1(&kernelContext_53->cyFrameView_0->frame_0->clusterGrid_0, _S379, _S378, _S380);

#line 1688
    uint _S382 = clusterIndexOf_1(&kernelContext_53->cyFrameView_0->frame_0->clusterGrid_0, _S381);

#line 1693
    uint2 _S383 = kernelContext_53->cyFrameView_0->clusterHeaders_0[_S382 * kernelContext_53->cyFrameView_0->frame_0->counts_0.z];
    (&walk_0)->clustered_0 = true;
    (&walk_0)->offset_1 = _S383.x;
    (&walk_0)->count_4 = _S383.y;
    return walk_0;
}

uint localLightIndex_0(const LocalLightWalk_0 thread* walk_1, uint slot_6, KernelContext_0 thread* kernelContext_54)
{
    if(walk_1->stochastic_0)
    {
        return walk_1->selected_0;
    }

#line 1704
    uint _S384;

    if(walk_1->clustered_0)
    {

#line 1706
        _S384 = kernelContext_54->cyFrameView_0->clusterIndices_0[walk_1->offset_1 + slot_6];

#line 1706
    }
    else
    {

#line 1706
        _S384 = slot_6;

#line 1706
    }

#line 1706
    return _S384;
}


#line 114 "src/rendering/shaders/cy/light.slang"
bool isAreaLight_0(uint kind_1)
{
    uint _S385 = kind_1 & 255U;

#line 116
    bool _S386;
    if(_S385 >= 4U)
    {

#line 117
        _S386 = _S385 <= 7U;

#line 117
    }
    else
    {

#line 117
        _S386 = false;

#line 117
    }

#line 117
    return _S386;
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


#line 1495 "src/rendering/shaders/cy/frame.slang"
float4 frameLtcTexel_0(uint x_9, uint y_7, KernelContext_0 thread* kernelContext_55)
{

#line 1495
    float4 _S387 = cyMaterialSampleTextureLevel_0(kernelContext_55->cyFrameView_0->frame_0->lightingControl_0.x, float2((float(x_9) + 0.5) / 24.0, (float(y_7) + 0.5) / 48.0), 0.0, kernelContext_55);



    return _S387;
}


AreaLtc_0 frameAreaLtc_0(float roughness_5, float cosTheta_0, KernelContext_0 thread* kernelContext_56)
{



    float _S388 = clamp(sqrt(saturate(roughness_5)) * 24.0 - 0.5, 0.0, 23.0);
    float _S389 = clamp(sqrt(saturate(1.0 - cosTheta_0)) * 24.0 - 0.5, 0.0, 23.0);
    uint _S390 = uint(_S388);
    uint _S391 = uint(_S389);
    uint _S392 = min(_S390 + 1U, 23U);
    uint _S393 = min(_S391 + 1U, 23U);
    float _S394 = _S388 - float(_S390);
    float _S395 = _S389 - float(_S391);

#line 1515
    float4 _S396 = frameLtcTexel_0(_S390, _S391, kernelContext_56);

#line 1515
    float4 _S397 = frameLtcTexel_0(_S392, _S391, kernelContext_56);
    float4 _S398 = float4(_S394) ;

#line 1516
    float4 _S399 = mix(_S396, _S397, _S398);

#line 1516
    float4 _S400 = frameLtcTexel_0(_S390, _S393, kernelContext_56);

#line 1516
    float4 _S401 = frameLtcTexel_0(_S392, _S393, kernelContext_56);
    float4 _S402 = mix(_S400, _S401, _S398);
    uint _S403 = _S391 + 24U;

#line 1518
    float4 _S404 = frameLtcTexel_0(_S390, _S403, kernelContext_56);

#line 1518
    float4 _S405 = frameLtcTexel_0(_S392, _S403, kernelContext_56);

#line 1518
    float4 _S406 = mix(_S404, _S405, _S398);

    uint _S407 = _S393 + 24U;

#line 1520
    float4 _S408 = frameLtcTexel_0(_S390, _S407, kernelContext_56);

#line 1520
    float4 _S409 = frameLtcTexel_0(_S392, _S407, kernelContext_56);
    float4 _S410 = float4(_S395) ;

#line 1521
    float4 _S411 = mix(_S406, mix(_S408, _S409, _S398), _S410);
    thread AreaLtc_0 entry_0;
    (&entry_0)->transform_0 = mix(_S399, _S402, _S410);
    (&entry_0)->magnitude_0 = _S411.x;
    return entry_0;
}


#line 362 "src/rendering/shaders/cy/light.slang"
float areaLightWindow_0(const Light_0 thread* light_2, float3 surfaceRelativeToCamera_1)
{
    float3 _S412 = light_2->positionRelativeToCamera_0 - surfaceRelativeToCamera_1;
    float _S413 = dot(_S412, _S412) / max(light_2->range_0 * light_2->range_0, 9.99999997475242708e-07);
    float _S414 = saturate(1.0 - _S413 * _S413);
    return _S414 * _S414;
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
    float _S415 = dot(value_1, value_1);

#line 163
    float3 _S416;
    if(_S415 > 9.99999968265522539e-21)
    {

#line 164
        _S416 = value_1 * float3(rsqrt(_S415)) ;

#line 164
    }
    else
    {

#line 164
        _S416 = fallback_1;

#line 164
    }

#line 164
    return _S416;
}


#line 120
float signNotZero_0(float value_2)
{

#line 120
    float _S417;

    if(value_2 >= 0.0)
    {

#line 122
        _S417 = 1.0;

#line 122
    }
    else
    {

#line 122
        _S417 = -1.0;

#line 122
    }

#line 122
    return _S417;
}


float3 decodeAreaTangent_0(uint word_0)
{
    float _S418 = max(float(int(word_0 << 16U) >> 16U) / 32767.0, -1.0);
    float _S419 = max(float(int(word_0) >> 16U) / 32767.0, -1.0);
    float _S420 = 1.0 - abs(_S418) - abs(_S419);

#line 130
    thread float3 unit_0 = float3(_S418, _S419, _S420);
    if(_S420 < 0.0)
    {

        float _S421 = (1.0 - abs(unit_0.x)) * signNotZero_0(unit_0.y);
        unit_0.x = (1.0 - abs(unit_0.y)) * signNotZero_0(unit_0.x);
        unit_0.y = _S421;

#line 131
    }

#line 138
    float _S422 = dot(unit_0, unit_0);

#line 138
    float3 _S423;
    if(_S422 > 0.0)
    {

#line 139
        _S423 = unit_0 * float3(rsqrt(_S422)) ;

#line 139
    }
    else
    {

#line 139
        _S423 = float3(1.0, 0.0, 0.0);

#line 139
    }

#line 139
    return _S423;
}


#line 168
float3 facingPerpendicular_0(float3 axis_0, float3 towards_0)
{

#line 168
    float3 _S424;

    if((abs(axis_0.y)) < 0.99000000953674316)
    {

#line 170
        _S424 = float3(0.0, 1.0, 0.0);

#line 170
    }
    else
    {

#line 170
        _S424 = float3(1.0, 0.0, 0.0);

#line 170
    }
    return unitOr_0(cross(axis_0, towards_0), normalize(cross(axis_0, _S424)));
}


AreaQuad_0 areaLightQuad_0(const Light_0 thread* light_3, float3 surfaceRelativeToCamera_2)
{

    uint _S425 = (light_3->kind_0) & 255U;
    float3 _S426 = light_3->positionRelativeToCamera_0 - surfaceRelativeToCamera_2;
    float3 _S427 = unitOr_0(light_3->direction_0, float3(0.0, -1.0, 0.0));


    float extentX_0 = light_3->spotScaleBias_0.x;
    float extentY_0 = light_3->spotScaleBias_0.y;
    bool _S428 = ((light_3->kind_0) & 256U) == 0U;

#line 185
    bool singleSided_0;
    if(_S425 == 4U)
    {

#line 186
        singleSided_0 = true;

#line 186
    }
    else
    {

#line 186
        singleSided_0 = _S425 == 5U;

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
        float3 _S429 = decodeAreaTangent_0(light_3->shapeWord_0);
        float3 axisX_1 = unitOr_0(_S429 - _S427 * float3(dot(_S429, _S427)) , facingPerpendicular_0(_S427, _S426));
        float3 _S430 = cross(_S427, axisX_1);
        if(_S425 == 5U)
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
        axisY_0 = _S430;

#line 191
        singleSided_0 = _S428;

#line 186
    }
    else
    {

#line 197
        if(_S425 == 7U)
        {

#line 197
            axisX_0 = facingPerpendicular_0(_S427, _S426);

#line 197
            axisY_0 = _S427;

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

            float3 _S431 = float3(0.0, 0.0, 1.0);

#line 212
            float3 _S432 = unitOr_0(_S426, _S431);
            float3 axisX_2 = unitOr_0(cross(_S431, _S432), float3(1.0, 0.0, 0.0));
            float3 _S433 = cross(_S432, axisX_2);

#line 214
            axisX_0 = axisX_2;

#line 214
            axisY_0 = _S433;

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
    float3 _S434 = axisX_0 * float3(extentX_1) ;

#line 218
    float3 _S435 = _S426 - _S434;

#line 218
    float3 _S436 = axisY_0 * float3(extentY_1) ;

#line 218
    (&quad_0)->corner0_0 = _S435 - _S436;
    float3 _S437 = _S426 + _S434;

#line 219
    (&quad_0)->corner1_0 = _S437 - _S436;
    (&quad_0)->corner2_0 = _S437 + _S436;
    (&quad_0)->corner3_0 = _S435 + _S436;


    if(!singleSided_0)
    {

#line 224
        singleSided_0 = true;

#line 224
    }
    else
    {

#line 224
        singleSided_0 = (dot(cross(axisX_0, axisY_0), _S426)) <= 0.0;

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

    float _S438 = acos(clamp(dot(a_2, b_2), -1.0, 1.0));
    float3 _S439 = cross(a_2, b_2);
    float _S440 = length(_S439);

#line 234
    float _S441;
    if(_S440 > 9.99999997475242708e-07)
    {

#line 235
        _S441 = _S438 / _S440;

#line 235
    }
    else
    {

#line 235
        _S441 = 1.0;

#line 235
    }
    return _S439 * float3(_S441) ;
}


#line 249
PolygonIntegral_0 cosinePolygonVector_0(float3 c0_0, float3 c1_0, float3 c2_0, float3 c3_0)
{
    thread PolygonIntegral_0 result_5;
    (&result_5)->integral_0 = 0.0;
    float3 _S442 = float3(0.0, 0.0, 1.0);

#line 253
    (&result_5)->direction_2 = _S442;
    array<float3, int(4)> _S443 = { unitOr_0(c0_0, _S442), unitOr_0(c1_0, _S442), unitOr_0(c2_0, _S442), unitOr_0(c3_0, _S442) };

    thread array<float3, int(5)> clipped_0;

#line 256
)cy_msl",
    R"cy_msl(    uint index_13 = 0U;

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
        uint _S444 = index_13;


        uint _S445 = index_13 + 1U;

#line 261
        uint _S446 = _S445 % 4U;
        float _S447 = _S443[index_13].z;

#line 262
        bool _S448 = _S447 > 0.0;
        float _S449 = _S443[_S446].z;

#line 263
        bool _S450 = _S449 > 0.0;

#line 263
        uint written_1;
        if(_S448)
        {
            clipped_0[written_0] = _S443[_S444];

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
        if(_S448 != _S450)
        {

            clipped_0[written_1] = _S443[_S444] + (_S443[_S446] - _S443[_S444]) * float3((_S447 / (_S447 - _S449))) ;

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
        index_13 = _S445;

#line 258
    }

#line 276
    if(written_0 < 3U)
    {
        return result_5;
    }
    float3 _S451 = float3(0.0) ;

#line 280
    index_13 = 0U;

#line 280
    float3 sum_2 = _S451;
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
        float3 _S452 = unitOr_0(clipped_0[index_13], _S442);
        uint _S453 = index_13 + 1U;

#line 284
        uint _S454 = _S453 % written_0;
        float3 sum_3 = sum_2 + edgeVector_0(_S452, unitOr_0(clipped_0[_S454], _S442));

#line 281
        index_13 = _S453;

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
    (&result_5)->direction_2 = unitOr_0(sum_2, _S442);
    return result_5;
}


float cosinePolygonIntegral_0(float3 c0_1, float3 c1_1, float3 c2_1, float3 c3_1)
{
    PolygonIntegral_0 _S455 = cosinePolygonVector_0(c0_1, c1_1, c2_1, c3_1);

#line 299
    return _S455.integral_0;
}


float areaFormFactor_0(const AreaQuad_0 thread* quad_1, float3 normal_10)
{
    if(!quad_1->lit_2)
    {
        return 0.0;
    }

#line 307
    float3 _S456;

    if((abs(normal_10.z)) < 0.99900001287460327)
    {

#line 309
        _S456 = float3(0.0, 0.0, 1.0);

#line 309
    }
    else
    {

#line 309
        _S456 = float3(1.0, 0.0, 0.0);

#line 309
    }
    float3 _S457 = unitOr_0(cross(_S456, normal_10), float3(1.0, 0.0, 0.0));
    float3 _S458 = cross(normal_10, _S457);
    float _S459 = cosinePolygonIntegral_0(float3(dot(quad_1->corner0_0, _S457), dot(quad_1->corner0_0, _S458), dot(quad_1->corner0_0, normal_10)), float3(dot(quad_1->corner1_0, _S457), dot(quad_1->corner1_0, _S458), dot(quad_1->corner1_0, normal_10)), float3(dot(quad_1->corner2_0, _S457), dot(quad_1->corner2_0, _S458), dot(quad_1->corner2_0, normal_10)), float3(dot(quad_1->corner3_0, _S457), dot(quad_1->corner3_0, _S458), dot(quad_1->corner3_0, normal_10)));

#line 312
    return _S459;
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

    float3 _S460 = unitOr_0(view_1 - normal_11 * float3(clamp(dot(normal_11, view_1), 0.00100000004749745, 1.0)) , float3(1.0, 0.0, 0.0));
    float3 _S461 = cross(normal_11, _S460);

#line 333
    float4 _S462 = ltc_0->transform_0;

    thread array<float3, int(4)> local_0;
    array<float3, int(4)> _S463 = { quad_2->corner0_0, quad_2->corner1_0, quad_2->corner2_0, quad_2->corner3_0 };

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

        float _S464 = dot(_S463[index_14], _S460);

#line 340
        float _S465 = dot(_S463[index_14], normal_11);

        local_0[index_14] = float3(_S462.x * _S464 + _S462.y * _S465, _S462.z * dot(_S463[index_14], _S461), _S462.w * _S464 + _S465);

#line 337
        index_14 = index_14 + 1U;

#line 337
    }

#line 345
    PolygonIntegral_0 _S466 = cosinePolygonVector_0(local_0[int(0)], local_0[int(1)], local_0[int(2)], local_0[int(3)]);


    float _S467 = _S462.x;

#line 348
    float _S468 = _S462.y;

#line 348
    float _S469 = _S462.w;

#line 348
    float _S470 = _S467 - _S468 * _S469;

#line 348
    bool _S471;
    if((abs(_S470)) >= 9.99999993922529029e-09)
    {

#line 349
        _S471 = (abs(_S462.z)) >= 9.99999993922529029e-09;

#line 349
    }
    else
    {

#line 349
        _S471 = false;

#line 349
    }

#line 349
    float3 gathered_0;

#line 349
    if(_S471)
    {
        float _S472 = _S466.direction_2.x;

#line 351
        float _S473 = _S466.direction_2.z;

#line 351
        gathered_0 = unitOr_0(float3((_S472 - _S468 * _S473) / _S470, _S466.direction_2.y / _S462.z, (_S467 * _S473 - _S469 * _S472) / _S470), _S466.direction_2);

#line 349
    }
    else
    {

#line 349
        gathered_0 = _S466.direction_2;

#line 349
    }

#line 355
    (&result_6)->integral_0 = _S466.integral_0;
    (&result_6)->direction_2 = unitOr_0(_S460 * float3(gathered_0.x)  + _S461 * float3(gathered_0.y)  + normal_11 * float3(gathered_0.z) , normal_11);

    return result_6;
}


#line 378
AreaShading_0 shadeAreaLight_0(const Light_0 thread* light_4, float3 surfaceRelativeToCamera_3, float3 normal_12, float3 view_2, float3 albedo_4, float roughness_6, float metallic_3, bool hasLtc_0, const AreaLtc_0 thread* ltc_1)
{


    thread AreaShading_0 result_7;
    float3 _S474 = float3(0.0) ;

#line 383
    (&result_7)->diffuse_0 = _S474;
    (&result_7)->specular_0 = _S474;

#line 384
    float _S475 = areaLightWindow_0(light_4, surfaceRelativeToCamera_3);

    if(_S475 <= 0.0)
    {
        return result_7;
    }

#line 388
    AreaQuad_0 _S476 = areaLightQuad_0(light_4, surfaceRelativeToCamera_3);


    float3 _S477 = light_4->color_0 * float3((light_4->intensity_0 * _S475)) ;
    float3 _S478 = albedo_4 * float3((1.0 - metallic_3))  * _S477;

#line 392
    thread AreaQuad_0 _S479 = _S476;

#line 392
    float _S480 = areaFormFactor_0(&_S479, normal_12);

#line 392
    (&result_7)->diffuse_0 = _S478 * float3(_S480) ;
    if(!hasLtc_0)
    {
        return result_7;
    }

#line 395
    thread AreaQuad_0 _S481 = _S476;

#line 395
    PolygonIntegral_0 _S482 = areaSpecularIntegral_0(&_S481, normal_12, view_2, ltc_1);

#line 402
    float3 _S483 = mix(float3(0.03999999910593033) , albedo_4, float3(metallic_3) );

    (&result_7)->specular_0 = (_S483 + (float3(1.0)  - _S483) * float3(pow(1.0 - saturate(dot(view_2, unitOr_0(view_2 + _S482.direction_2, normal_12))), 5.0)) ) * _S477 * float3((_S482.integral_0 * ltc_1->magnitude_0)) ;
    return result_7;
}


#line 1529 "src/rendering/shaders/cy/frame.slang"
AreaShading_0 frameAreaShading_0(uint index_15, const Surface_0 thread* surface_5, float3 relativePosition_17, float3 normal_13, float3 viewDir_1, KernelContext_0 thread* kernelContext_57)
{

    bool _S484 = (kernelContext_57->cyFrameView_0->frame_0->lightingControl_0.x) != 4294967295U;
    thread AreaLtc_0 ltc_2;
    (&ltc_2)->transform_0 = float4(1.0, 0.0, 1.0, 0.0);
    (&ltc_2)->magnitude_0 = 1.0;
    if(_S484)
    {

#line 1536
        AreaLtc_0 _S485 = frameAreaLtc_0(surface_5->roughness_0, clamp(dot(normal_13, viewDir_1), 0.00100000004749745, 1.0), kernelContext_57);

        ltc_2 = _S485;

#line 1536
    }

#line 1536
    thread Light_0 _S486 = kernelContext_57->cyFrameView_0->lights_0[index_15];

#line 1536
    thread AreaLtc_0 _S487 = ltc_2;

#line 1536
    AreaShading_0 _S488 = shadeAreaLight_0(&_S486, relativePosition_17, normal_13, viewDir_1, surface_5->albedo_0, surface_5->roughness_0, surface_5->metallic_0, _S484, &_S487);



    return _S488;
}


#line 21 "src/rendering/shaders/cy/spot_shadow_bias.slang"
float slopeSine_0(float3 plane_1, float3 towards_1)
{
    float _S489 = dot(plane_1, towards_1);
    return sqrt(saturate(1.0 - _S489 * _S489));
}



float3 cySpotShadowOffset_0(float3 plane_2, float3 normal_14, float3 towards_2, float reach_0)
{
    float _S490 = dot(plane_2, normal_14);

#line 31
    float _S491;
    if((abs(_S490)) > 0.5)
    {

#line 32
        _S491 = _S490;

#line 32
    }
    else
    {

#line 32
        _S491 = dot(plane_2, towards_2);

#line 32
    }
    bool _S492 = _S491 < 0.0;

#line 33
    float3 _S493;

#line 33
    if(_S492)
    {

#line 33
        _S493 = - plane_2;

#line 33
    }
    else
    {

#line 33
        _S493 = plane_2;

#line 33
    }
    if(_S492)
    {

#line 34
        _S491 = - _S490;

#line 34
    }
    else
    {

#line 34
        _S491 = _S490;

#line 34
    }
    float _S494 = reach_0 * slopeSine_0(plane_2, towards_2);
    float _S495 = reach_0 * slopeSine_0(normal_14, towards_2);
    float _S496 = 1.0 - _S491 * _S491;
    if(_S496 < 0.00100000004749745)
    {
        return _S493 * float3(max(_S494, _S495)) ;
    }

    float _S497 = _S494 - _S491 * _S495;
    float _S498 = _S495 - _S491 * _S494;
    if(_S498 <= 0.0)
    {
        return _S493 * float3(_S494) ;
    }
    if(_S497 <= 0.0)
    {
        return normal_14 * float3(_S495) ;
    }
    return (_S493 * float3(_S497)  + normal_14 * float3(_S498) ) / float3(_S496) ;
}


#line 889 "src/rendering/shaders/cy/frame.slang"
float2 softMapLean_0(float3 plane_3, float3 from_0, float depth_5, float3 across_0, float3 down_0, float side_5)
{

    float _S499 = dot(plane_3, from_0);
    float _S500 = 2.0 * depth_5;

#line 893
    float _S501;

#line 893
    if((abs(_S499)) < 0.00009999999747379)
    {

#line 893
        _S501 = 0.00009999999747379;

#line 893
    }
    else
    {

#line 893
        _S501 = _S499;

#line 893
    }
    return float2(dot(plane_3, across_0), dot(plane_3, down_0)) * float2((_S500 / (side_5 * _S501))) ;
}


#line 1011
float softMapVisibility_1(const CySoftMap_0 thread* map_10, KernelContext_0 thread* kernelContext_58)
{

#line 1011
    float _S502 = softMapEdge_0(map_10, kernelContext_58);


    if(_S502 <= 0.0)
    {
        return 1.0;
    }
    if(_S502 <= 1.83000004291534424)
    {

#line 1018
        float _S503 = softMapTent_0(map_10, kernelContext_58);

        return _S503;
    }

#line 1020
    float _S504;

    if((1.25 * _S502) <= 3.5)
    {

#line 1022
        float _S505 = softMapDisc_0(map_10, _S502, kernelContext_58);

#line 1022
        _S504 = _S505;

#line 1022
    }
    else
    {

#line 1022
        float _S506 = softMapDisc_1(map_10, _S502, kernelContext_58);

#line 1022
        _S504 = _S506;

#line 1022
    }

#line 1022
    return _S504;
}


#line 1273
float spotShadowDepth_0(uint map_11, int2 texel_7, KernelContext_0 thread* kernelContext_59)
{

#line 1273
    float4 _S507 = cyMaterialLoadTexture_0(kernelContext_59->cyFrameView_0->frame_0->spotShadowControl_0.x, uint2(int2(int(map_11 % 4U), int(map_11 / 4U)) * int2(int(512))  + clamp(texel_7, int2(int(0), int(0)), int2(int(511), int(511)))), kernelContext_59);

#line 1279
    return _S507.x;
}


#line 1293
float spotShadowVisibility_0(uint map_12, float3 relativePosition_18, const CySpotReceiver_0 thread* receiver_7, float3 towards_3, float3 lamp_0, KernelContext_0 thread* kernelContext_60)
{

#line 1294
    bool _S508;

    if(map_12 >= (min(kernelContext_60->cyFrameView_0->frame_0->spotShadowControl_0.y, 8U)))
    {

#line 1296
        _S508 = true;

#line 1296
    }
    else
    {

#line 1296
        _S508 = (kernelContext_60->cyFrameView_0->frame_0->spotShadowControl_0.x) == 4294967295U;

#line 1296
    }

#line 1296
    if(_S508)
    {

        return 1.0;
    }
    uint _S509 = map_12 * 4U;
    float4 _S510 = kernelContext_60->cyFrameView_0->frame_0->spotShadowToClip_0[_S509];
    float4 _S511 = kernelContext_60->cyFrameView_0->frame_0->spotShadowToClip_0[_S509 + 1U];
    float4 _S512 = kernelContext_60->cyFrameView_0->frame_0->spotShadowToClip_0[_S509 + 2U];
    float4 _S513 = kernelContext_60->cyFrameView_0->frame_0->spotShadowToClip_0[_S509 + 3U];
    float _S514 = dot(kernelContext_60->cyFrameView_0->frame_0->spotShadowToClip_0[_S509 + 3U], float4(relativePosition_18, 1.0));
    if(_S514 <= 0.0)
    {
        return 1.0;
    }


    float3 _S515 = _S510.xyz;

#line 1313
    float _S516 = max(dot(_S515, _S515), 9.999999960041972e-13);

#line 1313
    float _S517 = 2.0 * _S514 * rsqrt(_S516) / 512.0;

#line 1313
    float3 _S518 = receiver_7->plane_0;

    float4 _S519 = float4(relativePosition_18 + (cySpotShadowOffset_0(receiver_7->plane_0, receiver_7->normal_4, towards_3, 2.0) + towards_3 * float3(0.5) ) * float3(_S517) , 1.0);
    float _S520 = dot(_S510, _S519);

#line 1316
    float _S521 = dot(_S511, _S519);

#line 1316
    float _S522 = dot(_S512, _S519);

#line 1316
    float _S523 = dot(_S513, _S519);
    if(_S523 <= 0.0)
    {
        return 1.0;
    }
    float3 _S524 = float3(_S520, _S521, _S522) / float3(_S523) ;
    float _S525 = _S524.x;

#line 1322
    if((abs(_S525)) > 1.0)
    {

#line 1322
        _S508 = true;

#line 1322
    }
    else
    {

#line 1322
        _S508 = (abs(_S524.y)) > 1.0;

#line 1322
    }

#line 1322
    if(_S508)
    {
        return 1.0;
    }
    float2 _S526 = float2(_S525 * 0.5 + 0.5, 0.5 - _S524.y * 0.5) * float2(512.0)  - float2(0.5) ;
    uint _S527 = map_12 % 4U;

#line 1327
    float _S528 = kernelContext_60->cyFrameView_0->frame_0->spotShadowSizes_0[map_12 / 4U][_S527];
    if(cySizedLights_0())
    {

#line 1328
        _S508 = _S528 > 0.0;

#line 1328
    }
    else
    {

#line 1328
        _S508 = false;

#line 1328
    }

#line 1328
    if(_S508)
    {

        float3 _S529 = _S513.xyz;
        float _S530 = _S524.z;

#line 1332
        float _S531 = max(_S530 - dot(_S512.xyz, _S529) / max(dot(_S529, _S529), 9.999999960041972e-13), 9.99999971718068537e-10);
        thread CySoftMap_0 soft_1;
        (&soft_1)->slot_2 = kernelContext_60->cyFrameView_0->frame_0->spotShadowControl_0.x;
        (&soft_1)->blocks_0 = kernelContext_60->cyFrameView_0->frame_0->spotShadowControl_0.z;
        (&soft_1)->corner_0 = int2(int(_S527), int(map_12 / 4U)) * int2(int(512)) ;

        (&soft_1)->side_0 = int(512);
        (&soft_1)->at_0 = _S526;
        (&soft_1)->reference_0 = _S530;
        (&soft_1)->step_0 = _S531 * _S517 / _S514;
        (&soft_1)->slope_0 = 0.5 * _S528 / (_S517 * _S531);
        (&soft_1)->widest_0 = 16.0;

#line 1343
        float3 _S532 = float3(_S516) ;


        (&soft_1)->lean_0 = softMapLean_0(_S518, relativePosition_18 - lamp_0, _S531 * _S514, _S515 / _S532, - _S511.xyz / _S532, 512.0);

#line 1346
        thread CySoftMap_0 _S533 = soft_1;

#line 1346
        float _S534 = softMapVisibility_1(&_S533, kernelContext_60);

        return _S534;
    }
    float2 _S535 = floor(_S526);
    float2 _S536 = _S526 - _S535;

    float _S537 = _S536.x;

#line 1353
    float4 _S538 = float4(3.0) ;

#line 1353
    float4 _S539 = float4(1.0 - _S537, 1.0, 1.0, _S537) / _S538;
    float _S540 = _S536.y;

#line 1354
    float4 _S541 = float4(1.0 - _S540, 1.0, 1.0, _S540) / _S538;

#line 1354
    int y_8 = int(0);

#line 1354
    float visible_7 = 0.0;

    for(;;)
    {

#line 1356
        if(y_8 < int(4))
        {
        }
        else
        {

#line 1356
            break;
        }

#line 1356
        int x_10 = int(0);

        for(;;)
        {

#line 1358
            if(x_10 < int(4))
            {
            }
            else
            {

#line 1358
                break;
            }

#line 1358
            float _S542 = spotShadowDepth_0(map_12, int2(_S535) + int2(x_10 - int(1), y_8 - int(1)), kernelContext_60);

#line 1358
            float _S543;


)cy_msl",
    R"cy_msl(            if((_S524.z) >= _S542)
            {

#line 1361
                _S543 = _S539[x_10] * _S541[y_8];

#line 1361
            }
            else
            {

#line 1361
                _S543 = 0.0;

#line 1361
            }

#line 1361
            float visible_8 = visible_7 + _S543;

#line 1358
            x_10 = x_10 + int(1);

#line 1358
            visible_7 = visible_8;

#line 1358
        }

#line 1356
        y_8 = y_8 + int(1);

#line 1356
    }

#line 1364
    return visible_7;
}


#line 1375
float4 cyLampFace_0(float3 from_1)
{
    float3 _S544 = abs(from_1);
    float _S545 = _S544.x;

#line 1378
    float _S546 = _S544.y;

#line 1378
    bool _S547;

#line 1378
    if(_S545 >= _S546)
    {

#line 1378
        _S547 = _S545 >= (_S544.z);

#line 1378
    }
    else
    {

#line 1378
        _S547 = false;

#line 1378
    }

#line 1378
    float4 _S548;

#line 1378
    if(_S547)
    {
        if((from_1.x) >= 0.0)
        {

#line 1380
            _S548 = float4(- from_1.z, from_1.y, _S545, 0.0);

#line 1380
        }
        else
        {

#line 1380
            _S548 = float4(from_1.z, from_1.y, _S545, 1.0);

#line 1380
        }

#line 1380
        return _S548;
    }

    float _S549 = _S544.z;

#line 1383
    if(_S546 >= _S549)
    {
        if((from_1.y) >= 0.0)
        {

#line 1385
            _S548 = float4(- from_1.x, from_1.z, _S546, 2.0);

#line 1385
        }
        else
        {

#line 1385
            _S548 = float4(from_1.x, from_1.z, _S546, 3.0);

#line 1385
        }

#line 1385
        return _S548;
    }

    if((from_1.z) >= 0.0)
    {

#line 1388
        _S548 = float4(from_1.x, from_1.y, _S549, 4.0);

#line 1388
    }
    else
    {

#line 1388
        _S548 = float4(- from_1.x, from_1.y, _S549, 5.0);

#line 1388
    }

#line 1388
    return _S548;
}


#line 898
float3 cyLampFacePlace_0(int face_0, float2 at_3, float along_0)
{
    switch(face_0)
    {
    case int(0):
        {

#line 902
            return float3(along_0, at_3.y, - at_3.x);
        }
    case int(1):
        {

#line 903
            return float3(- along_0, at_3.y, at_3.x);
        }
    case int(2):
        {

#line 904
            return float3(- at_3.x, along_0, at_3.y);
        }
    case int(3):
        {

#line 905
            return float3(at_3.x, - along_0, at_3.y);
        }
    case int(4):
        {

#line 906
            return float3(at_3.x, at_3.y, along_0);
        }
    default:
        {

#line 907
            return float3(- at_3.x, at_3.y, - along_0);
        }
    }

#line 907
}


#line 1393
float lampShadowVisibility_0(const Light_0 thread* lamp_1, float3 relativePosition_19, const CySpotReceiver_0 thread* receiver_8, float3 towards_4, KernelContext_0 thread* kernelContext_61)
{

#line 1394
    bool _S550;

    if(!cySizedLights_0())
    {

#line 1396
        _S550 = true;

#line 1396
    }
    else
    {

#line 1396
        _S550 = (lamp_1->shapeWord_0) >= (min(kernelContext_61->cyFrameView_0->frame_0->lampShadowControl_0.y, 32U));

#line 1396
    }
    if(_S550)
    {

#line 1397
        _S550 = true;

#line 1397
    }
    else
    {

#line 1397
        _S550 = (kernelContext_61->cyFrameView_0->frame_0->lampShadowControl_0.x) == 4294967295U;

#line 1397
    }

#line 1396
    if(_S550)
    {


        return 1.0;
    }
    uint4 _S551 = kernelContext_61->cyFrameView_0->frame_0->lampShadows_0[lamp_1->shapeWord_0];
    uint _S552 = kernelContext_61->cyFrameView_0->frame_0->lampShadows_0[lamp_1->shapeWord_0].y;

#line 1403
    if(_S552 == 0U)
    {
        return 1.0;
    }
    float _S553 = float(_S552);

    float3 _S554 = relativePosition_19 - lamp_1->positionRelativeToCamera_0;

    float _S555 = 2.0 * max(max(abs(_S554.x), abs(_S554.y)), abs(_S554.z)) / (0.921875 * _S553);

#line 1411
    float3 _S556 = receiver_8->plane_0;

    float4 _S557 = cyLampFace_0(_S554 + (cySpotShadowOffset_0(receiver_8->plane_0, receiver_8->normal_4, towards_4, 2.0) + towards_4 * float3(0.5) ) * float3(_S555) );
    float _S558 = _S557.z;

#line 1414
    if(_S558 <= 0.10000000149011612)
    {
        return 1.0;
    }
    float2 _S559 = _S557.xy * float2((0.921875 / _S558)) ;
    float _S560 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612);
    float _S561 = _S560 * (lamp_1->range_0 / _S558 - 1.0);

    float _S562 = _S560 * lamp_1->range_0 * _S555 / (_S558 * _S558);
    uint _S563 = uint(_S557.w);
    uint _S564 = _S551.x;

#line 1424
    uint2 _S565 = uint2(_S564 & 65535U, _S564 >> 16U) + uint2(_S563 % 3U, _S563 / 3U) * uint2(_S552) ;

    thread CySoftMap_0 soft_2;
    (&soft_2)->slot_2 = kernelContext_61->cyFrameView_0->frame_0->lampShadowControl_0.x;
    (&soft_2)->blocks_0 = kernelContext_61->cyFrameView_0->frame_0->spotShadowControl_0.z;
    (&soft_2)->corner_0 = int2(_S565);
    (&soft_2)->side_0 = int(_S552);
    (&soft_2)->at_0 = float2(_S559.x * 0.5 + 0.5, 0.5 - _S559.y * 0.5) * float2(_S553)  - float2(0.5) ;
    (&soft_2)->reference_0 = _S561;
    (&soft_2)->step_0 = _S562;
    float _S566 = _S561 + _S560;

#line 1434
    (&soft_2)->slope_0 = 0.5 * (as_type<float>((_S551.z))) / (_S555 * _S566);
    (&soft_2)->widest_0 = _S553 * 0.03125;

    int _S567 = int(_S563);

#line 1437
    float3 _S568 = float3(0.921875) ;

#line 1436
    (&soft_2)->lean_0 = softMapLean_0(_S556, _S554, _S566 * _S558, cyLampFacePlace_0(_S567, float2(1.0, 0.0), 0.0) / _S568, cyLampFacePlace_0(_S567, float2(0.0, -1.0), 0.0) / _S568, _S553);

#line 1436
    thread CySoftMap_0 _S569 = soft_2;

#line 1436
    float _S570 = softMapVisibility_1(&_S569, kernelContext_61);



    return mix(1.0, _S570, (as_type<float>((_S551.w))));
}


#line 1555
LightSample_0 shadowedLightSample_0(uint index_16, float3 relativePosition_20, const CySpotReceiver_0 thread* receiver_9, const CyBakedLights_0 thread* baked_2, KernelContext_0 thread* kernelContext_62)
{

#line 1556
    thread Light_0 _S571 = kernelContext_62->cyFrameView_0->lights_0[index_16];

#line 1556
    LightSample_0 _S572 = evaluateLight_0(&_S571, relativePosition_20);

    thread LightSample_0 sample_1 = _S572;

#line 1558
    float visibility_1;
    if(baked_2->active_0)
    {

#line 1559
        float _S573 = bakedLightFactor_0(index_16, baked_2->mask_0, kernelContext_62);

#line 1559
        visibility_1 = _S573;

#line 1559
    }
    else
    {

#line 1559
        visibility_1 = 1.0;

#line 1559
    }

#line 1559
    bool _S574;

    if(receiver_9->active_1)
    {

#line 1561
        _S574 = ((&sample_1)->attenuation_0) > 0.0;

#line 1561
    }
    else
    {

#line 1561
        _S574 = false;

#line 1561
    }

#line 1561
    if(_S574)
    {

#line 1561
        _S574 = (dot(receiver_9->normal_4, (&sample_1)->direction_1)) > 0.0;

#line 1561
    }
    else
    {

#line 1561
        _S574 = false;

#line 1561
    }

#line 1561
    if(_S574)
    {
        if((kernelContext_62->cyFrameView_0->lights_0[index_16].kind_0) == 2U)
        {

#line 1563
            float _S575 = spotShadowVisibility_0(kernelContext_62->cyFrameView_0->lights_0[index_16].shapeWord_0, relativePosition_20, receiver_9, (&sample_1)->direction_1, kernelContext_62->cyFrameView_0->lights_0[index_16].positionRelativeToCamera_0, kernelContext_62);

#line 1563
            visibility_1 = min(visibility_1, _S575);

#line 1563
        }
        else
        {

#line 1570
            if((kernelContext_62->cyFrameView_0->lights_0[index_16].kind_0) == 1U)
            {

#line 1570
                thread Light_0 _S576 = kernelContext_62->cyFrameView_0->lights_0[index_16];

#line 1570
                float _S577 = lampShadowVisibility_0(&_S576, relativePosition_20, receiver_9, (&sample_1)->direction_1, kernelContext_62);

#line 1570
                visibility_1 = min(visibility_1, _S577);

#line 1570
            }

#line 1563
        }

#line 1561
    }

#line 1576
    if(visibility_1 != 1.0)
    {
        (&sample_1)->illuminance_0 = (&sample_1)->illuminance_0 * float3(visibility_1) ;

#line 1576
    }



    return sample_1;
}


#line 1709
float3 accumulateLights_0(const Surface_0 thread* surface_6, float3 relativePosition_21, float3 normal_15, float3 viewDir_2, float2 fragmentCentre_7, uint instanceFlags_4, const CyBakedLights_0 thread* baked_3, KernelContext_0 thread* kernelContext_63)
{

#line 1710
    bool _S578;

#line 1710
    float2 _S579 = frameClusterPixel_0(instanceFlags_4, relativePosition_21, fragmentCentre_7, kernelContext_63);

#line 1710
    CySpotReceiver_0 _S580 = spotReceiverOf_0(instanceFlags_4, relativePosition_21, normal_15, kernelContext_63);



    float3 _S581 = float3(0.0) ;
    uint _S582 = kernelContext_63->cyFrameView_0->frame_0->counts_0.x;

#line 1730
    bool _S583 = ((kernelContext_63->cyFrameView_0->frame_0->directionalLights_0.w) & 2147483648U) != 0U;

#line 1730
    uint _S584;
    if(_S583)
    {

#line 1731
        _S584 = min((kernelContext_63->cyFrameView_0->frame_0->directionalLights_0.w) & 255U, 3U);

#line 1731
    }
    else
    {

#line 1731
        _S584 = _S582;

#line 1731
    }

#line 1731
    uint slot_7 = 0U;

#line 1731
    float3 lit_3 = _S581;
    for(;;)
    {

#line 1732
        if(slot_7 < _S584)
        {
        }
        else
        {

#line 1732
            break;
        }

#line 1732
        uint _S585;

        if(_S583)
        {

#line 1734
            _S585 = kernelContext_63->cyFrameView_0->frame_0->directionalLights_0[slot_7];

#line 1734
        }
        else
        {

#line 1734
            _S585 = slot_7;

#line 1734
        }
        if(!_S583)
        {

#line 1735
            _S578 = (kernelContext_63->cyFrameView_0->lights_0[_S585].kind_0) != 0U;

#line 1735
        }
        else
        {

#line 1735
            _S578 = false;

#line 1735
        }

#line 1735
        if(_S578)
        {
            slot_7 = slot_7 + 1U;

#line 1732
            continue;
        }

#line 1732
        float3 _S586 = directionalContribution_0(_S585, surface_6, relativePosition_21, normal_15, viewDir_2, fragmentCentre_7, instanceFlags_4, baked_3, kernelContext_63);

#line 1732
        lit_3 = lit_3 + _S586;

#line 1732
        slot_7 = slot_7 + 1U;

#line 1732
    }

#line 1732
    LocalLightWalk_0 _S587 = localLightWalk_0(relativePosition_21, _S579, fragmentCentre_7, kernelContext_63);

#line 1732
    float3 sampled_0;

#line 1749
    if(_S587.stochastic_0)
    {

#line 1749
        float4 _S588 = cyMaterialSampleTextureLevel_0(kernelContext_63->cyFrameView_0->frame_0->lightingControl_0.y, fragmentCentre_7 * kernelContext_63->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_63);

#line 1749
        sampled_0 = surface_6->albedo_0 * float3((1.0 - surface_6->metallic_0))  * float3(0.31830987334251404)  * _S588.xyz;

#line 1749
    }
    else
    {

#line 1749
        sampled_0 = _S581;

#line 1749
    }

#line 1749
    slot_7 = 0U;

#line 1755
    for(;;)
    {

#line 1755
        if(slot_7 < (_S587.count_4))
        {
        }
        else
        {

#line 1755
            break;
        }

#line 1755
        thread LocalLightWalk_0 _S589 = _S587;

#line 1755
        uint _S590 = localLightIndex_0(&_S589, slot_7, kernelContext_63);


        if(_S590 >= _S582)
        {

#line 1758
            _S578 = true;

#line 1758
        }
        else
        {

#line 1758
            _S578 = (kernelContext_63->cyFrameView_0->lights_0[_S590].kind_0) == 0U;

#line 1758
        }

#line 1758
        bool _S591;

#line 1758
        if(_S578)
        {

#line 1758
            _S591 = true;

#line 1758
        }
        else
        {

#line 1758
            _S591 = (kernelContext_63->cyFrameView_0->lights_0[_S590].kind_0) == 8U;

#line 1758
        }

#line 1758
        if(_S591)
        {

            slot_7 = slot_7 + 1U;

#line 1755
            continue;
        }

#line 1767
        float3 _S592 = kernelContext_63->cyFrameView_0->lights_0[_S590].positionRelativeToCamera_0 - relativePosition_21;

#line 1767
        bool _S593;
        if(_S587.clustered_0)
        {

#line 1768
            _S593 = (dot(_S592, _S592)) >= (kernelContext_63->cyFrameView_0->lights_0[_S590].range_0 * kernelContext_63->cyFrameView_0->lights_0[_S590].range_0);

#line 1768
        }
        else
        {

#line 1768
            _S593 = false;

#line 1768
        }

#line 1768
        if(_S593)
        {
            slot_7 = slot_7 + 1U;

#line 1755
            continue;
        }

#line 1772
        if(isAreaLight_0(kernelContext_63->cyFrameView_0->lights_0[_S590].kind_0))
        {

#line 1772
            AreaShading_0 _S594 = frameAreaShading_0(_S590, surface_6, relativePosition_21, normal_15, viewDir_2, kernelContext_63);


            if(_S587.stochastic_0)
            {

#line 1775
                sampled_0 = sampled_0 + _S594.specular_0 * float3(_S587.weight_3) ;


                slot_7 = slot_7 + 1U;

#line 1755
                continue;
            }

#line 1755
            float _S595;

#line 1781
            if(baked_3->active_0)
            {

#line 1781
                float _S596 = bakedLightFactor_0(_S590, baked_3->mask_0, kernelContext_63);

#line 1781
                _S595 = _S596;

#line 1781
            }
            else
            {

#line 1781
                _S595 = 1.0;

#line 1781
            }

#line 1781
            lit_3 = lit_3 + (_S594.diffuse_0 + _S594.specular_0) * float3(_S595) ;

            slot_7 = slot_7 + 1U;

#line 1755
            continue;
        }

#line 1785
        if(_S587.stochastic_0)
        {

#line 1785
            thread Light_0 _S597 = kernelContext_63->cyFrameView_0->lights_0[_S590];

#line 1785
            LightSample_0 _S598 = evaluateLight_0(&_S597, relativePosition_21);

#line 1785
            sampled_0 = sampled_0 + specularGgx_0(normal_15, viewDir_2, _S598.direction_1, surface_6->roughness_0, computeF0_0(surface_6->albedo_0, surface_6->metallic_0)) * _S598.illuminance_0 * float3(saturate(dot(normal_15, _S598.direction_1)))  * float3(_S587.weight_3) ;

#line 1792
            slot_7 = slot_7 + 1U;

#line 1755
            continue;
        }

#line 1755
        thread CySpotReceiver_0 _S599 = _S580;

#line 1755
        LightSample_0 _S600 = shadowedLightSample_0(_S590, relativePosition_21, &_S599, baked_3, kernelContext_63);

#line 1755
        thread LightSample_0 _S601 = _S600;

#line 1755
        float3 _S602 = shadeSurfaceWithLight_0(surface_6, normal_15, viewDir_2, &_S601);

#line 1755
        lit_3 = lit_3 + _S602;

#line 1755
        slot_7 = slot_7 + 1U;

#line 1755
    }

#line 1797
    if(_S587.stochastic_0)
    {

#line 1797
        lit_3 = lit_3 + sampled_0;

#line 1797
    }

#line 1797
    return lit_3;
}


#line 2103
float3 lightmapAmbient_0(float2 uv_17, float3 normal_16, KernelContext_0 thread* kernelContext_64)
{

#line 2103
    float4 _S603 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.x, uv_17, kernelContext_64);


    uint _S604 = kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.w;
    if(_S604 == 2U)
    {

#line 2107
        float4 _S605 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.y, uv_17, kernelContext_64);



        return _S603.xyz * float3((max(0.0, 1.0 + dot(_S605.xyz, normal_16)) / max(_S605.w, 0.00100000004749745))) ;
    }
    if(_S604 == 3U)
    {

#line 2113
        float4 _S606 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.y, uv_17, kernelContext_64);

#line 2113
        float4 _S607 = cyMaterialSampleTexture_0(kernelContext_64->cyFrameView_0->frame_0->lightmapControl_0.z, uv_17, kernelContext_64);



        return float3(max(0.0, _S603.w + dot(_S603.xyz, normal_16)), max(0.0, _S606.w + dot(_S606.xyz, normal_16)), max(0.0, _S607.w + dot(_S607.xyz, normal_16)));
    }


    return _S603.xyz;
}


#line 1881
float4 probeVolumeTexel_0(uint3 probe_0, uint texel_8, KernelContext_0 thread* kernelContext_65)
{
    uint3 _S608 = kernelContext_65->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

)cy_msl",
    R"cy_msl(    uint _S609 = _S608.y;

#line 1885
    float4 _S610 = cyMaterialSampleTextureLevel_0(kernelContext_65->cyFrameView_0->frame_0->probeVolumeControl_0.x, (float2(float(probe_0.x * 5U + texel_8), float(probe_0.y + _S609 * probe_0.z)) + float2(0.5) ) / float2(float(_S608.x * 5U), float(_S609 * _S608.z)), 0.0, kernelContext_65);


    return _S610;
}



float probeVisibility_0(float4 distances0_0, float4 distances1_0, float3 probePosition_0, float3 position_2, float3 normal_17, float3 query_0, KernelContext_0 thread* kernelContext_66)
{

    float3 _S611 = probePosition_0 - position_2;
    float _S612 = dot(_S611, _S611);

#line 1897
    float3 _S613;
    if(_S612 > 9.999999960041972e-13)
    {

#line 1898
        _S613 = _S611 * float3(rsqrt(_S612)) ;

#line 1898
    }
    else
    {

#line 1898
        _S613 = normal_17;

#line 1898
    }
    float _S614 = max(0.00009999999747379, (dot(_S613, normal_17) + 1.0) * 0.5);
    float _S615 = _S614 * _S614 + 0.20000000298023224;



    float3 _S616 = query_0 - probePosition_0;

#line 1904
    float _S617;
    if((_S616.x) >= 0.0)
    {

#line 1905
        _S617 = distances0_0.y;

#line 1905
    }
    else
    {

#line 1905
        _S617 = distances0_0.z;

#line 1905
    }

#line 1905
    float _S618;
    if((_S616.y) >= 0.0)
    {

#line 1906
        _S618 = distances0_0.w;

#line 1906
    }
    else
    {

#line 1906
        _S618 = distances1_0.x;

#line 1906
    }

#line 1906
    float _S619;
    if((_S616.z) >= 0.0)
    {

#line 1907
        _S619 = distances1_0.y;

#line 1907
    }
    else
    {

#line 1907
        _S619 = distances1_0.z;

#line 1907
    }

#line 1907
    float3 _S620 = float3(kernelContext_66->cyFrameView_0->frame_0->probeVolumeParams_0.z) ;

    float3 _S621 = saturate((float3(_S617, _S618, _S619) + _S620 - abs(_S616)) / _S620);
    return _S615 * min(_S621.x, min(_S621.y, _S621.z));
}



float3 probeVolumeAmbient_0(float3 position_3, float3 normal_18, float3 flat_0, KernelContext_0 thread* kernelContext_67)
{
    uint3 _S622 = kernelContext_67->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    float3 _S623 = position_3 + normal_18 * float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeParams_0.y) ;

#line 1919
    float3 _S624 = float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeOrigin_0.w) ;
    float3 _S625 = (_S623 - kernelContext_67->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz) / _S624;

#line 1920
    float3 _S626 = float3(1.0) ;
    float3 _S627 = float3(_S622) - _S626;
    float3 _S628 = float3(0.0) ;

#line 1922
    float3 _S629 = max(max(- _S625, _S625 - _S627), _S628);
    float _S630 = saturate(1.0 - max(_S629.x, max(_S629.y, _S629.z)));
    if(_S630 <= 0.0)
    {
        return flat_0;
    }
    float3 _S631 = clamp(_S625, _S628, _S627);
    uint3 _S632 = min(uint3(floor(_S631)), uint3(max(int3(_S622) - int3(int(2)) , int3(int(0)) )));
    float3 _S633 = _S631 - float3(_S632);


    float4 _S634 = float4(0.28209498524665833, 0.32573533058166504 * normal_18.y, 0.32573533058166504 * normal_18.z, 0.32573533058166504 * normal_18.x);

#line 1933
    uint corner_4 = 0U;

#line 1933
    float3 total_0 = _S628;

#line 1933
    float weightSum_0 = 0.0;



    for(;;)
    {

#line 1937
        if(corner_4 < 8U)
        {
        }
        else
        {

#line 1937
            break;
        }
        uint3 _S635 = uint3(corner_4 & 1U, (corner_4 >> 1U) & 1U, (corner_4 >> 2U) & 1U);
        uint3 _S636 = min(_S632 + _S635, _S622 - uint3(1U) );
        float3 _S637 = float3(_S635);
        float3 _S638 = _S637 * _S633 + (_S626 - _S637) * (_S626 - _S633);

#line 1942
        float4 _S639 = probeVolumeTexel_0(_S636, 3U, kernelContext_67);

        float _S640 = _S638.x * _S638.y * _S638.z * _S639.x;
        if(_S640 <= 0.0)
        {
            corner_4 = corner_4 + 1U;

#line 1937
            continue;
        }

#line 1937
        float4 _S641 = probeVolumeTexel_0(_S636, 4U, kernelContext_67);

#line 1937
        float _S642 = probeVisibility_0(_S639, _S641, kernelContext_67->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz + float3(_S636) * _S624, position_3, normal_18, _S623, kernelContext_67);

#line 1952
        float _S643 = _S640 * _S642;

#line 1952
        float4 _S644 = probeVolumeTexel_0(_S636, 0U, kernelContext_67);
        float _S645 = dot(_S644, _S634);

#line 1953
        float4 _S646 = probeVolumeTexel_0(_S636, 1U, kernelContext_67);
        float _S647 = dot(_S646, _S634);

#line 1954
        float4 _S648 = probeVolumeTexel_0(_S636, 2U, kernelContext_67);



        float weightSum_1 = weightSum_0 + _S643;

#line 1958
        total_0 = total_0 + max(float3(_S645, _S647, dot(_S648, _S634)) * float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeParams_0.x) , _S628) * float3(_S643) ;

#line 1958
        weightSum_0 = weightSum_1;

#line 1937
        corner_4 = corner_4 + 1U;

#line 1937
    }

#line 1960
    if(weightSum_0 > 9.99999997475242708e-07)
    {

#line 1960
        total_0 = total_0 / float3(weightSum_0) ;

#line 1960
    }
    else
    {

#line 1960
        total_0 = flat_0;

#line 1960
    }
    return mix(flat_0, total_0, float3(_S630) );
}


#line 1815
float3 frameGiSample_0(uint slot_8, float2 fragmentCentre_8, KernelContext_0 thread* kernelContext_68)
{

#line 1815
    float4 _S649 = cyMaterialSampleTextureLevel_0(slot_8, fragmentCentre_8 * kernelContext_68->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_68);

    return _S649.xyz;
}


#line 1826
float3 frameGiAmbient_0(bool lightmapped_4, float2 fragmentCentre_9, float3 relativePosition_22, float3 normal_19, float3 ambient_0, KernelContext_0 thread* kernelContext_69)
{

    uint _S650 = kernelContext_69->cyFrameView_0->frame_0->giControl_0.z;

#line 1829
    float3 _S651 = frameGiSample_0(kernelContext_69->cyFrameView_0->frame_0->giControl_0.x, fragmentCentre_9, kernelContext_69);

#line 1829
    float3 _S652;

    if(lightmapped_4)
    {
        if((_S650 & 2U) != 0U)
        {

#line 1833
            _S652 = _S651;

#line 1833
        }
        else
        {

#line 1833
            _S652 = ambient_0;

#line 1833
        }

#line 1833
        return _S652;
    }
    if((kernelContext_69->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
    {
        if((_S650 & 4U) != 0U)
        {
            return _S651;
        }
        if((_S650 & 1U) != 0U)
        {

#line 1841
            float3 _S653 = probeVolumeAmbient_0(relativePosition_22, normal_19, _S651, kernelContext_69);

#line 1841
            _S652 = _S653;

#line 1841
        }
        else
        {

#line 1841
            _S652 = ambient_0;

#line 1841
        }

#line 1841
        return _S652;
    }

    if((_S650 & 1U) != 0U)
    {

#line 1844
        _S652 = _S651;

#line 1844
    }
    else
    {

#line 1844
        _S652 = ambient_0;

#line 1844
    }

#line 1844
    return _S652;
}



bool frameGiAdmits_0(bool lightmapped_5, KernelContext_0 thread* kernelContext_70)
{
    uint _S654 = kernelContext_70->cyFrameView_0->frame_0->giControl_0.z;
    if(lightmapped_5)
    {
        return (_S654 & 2U) != 0U;
    }
    return (_S654 & 5U) != 0U;
}




float3 frameEnvironmentBrdf_0(float3 f0_2, float roughness_7, float normalDotView_1)
{


    float4 _S655 = float4(roughness_7)  * float4(-1.0, -0.02749999985098839, -0.57200002670288086, 0.02199999988079071) + float4(1.0, 0.04250000044703484, 1.03999996185302734, -0.03999999910593033);
    float _S656 = _S655.x;
    float2 _S657 = float2(-1.03999996185302734, 1.03999996185302734) * float2((min(_S656 * _S656, exp2(-9.27999973297119141 * normalDotView_1)) * _S656 + _S655.y))  + _S655.zw;
    return f0_2 * float3(_S657.x)  + float3(_S657.y) ;
}


#line 1802
float occlusionVisibility_0(float2 fragmentCentre_10, KernelContext_0 thread* kernelContext_71)
{

#line 1802
    float4 _S658 = cyMaterialSampleTextureLevel_0(kernelContext_71->cyFrameView_0->frame_0->occlusionControl_0.x, fragmentCentre_10 * kernelContext_71->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_71);


    return _S658.w;
}


#line 151 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyApplyFog_0(const CyFrameFogVolume_0 thread* source_5, float3 radiance_0, float3 relativePosition_23, KernelContext_0 thread* kernelContext_72)
{

#line 151
    CyFogAtPoint_0 _S659 = cyFogAt_0(source_5, relativePosition_23, kernelContext_72);


    return radiance_0 * _S659.transmittance_0 + _S659.inScattering_0;
}


#line 2323 "src/rendering/shaders/cy/frame.slang"
float4 shadeForward_0(const Surface_0 thread* resolved_0, const CyForwardVertex_0 thread* input_0, float3 around_0, KernelContext_0 thread* kernelContext_73)
{
    CyDrawInstance_0 _S660 = kernelContext_73->cyFrameView_0->drawInstances_0[input_0->drawIndex_0];
    thread Surface_0 surface_7 = *resolved_0;

#line 2326
    bool _S661;


    if((_S660.giAddress_0) != 0U)
    {

#line 2329
        _S661 = (kernelContext_73->cyFrameView_0->frame_0->lightmapControl_0.w) != 0U;

#line 2329
    }
    else
    {

#line 2329
        _S661 = false;

#line 2329
    }

#line 2329
    float2 _S662;
    if(_S661)
    {

#line 2330
        float2 _S663 = lightmapCoordinate_0(_S660.giAddress_0, input_0->lightmapUv_0, kernelContext_73);

#line 2330
        _S662 = _S663;

#line 2330
    }
    else
    {

#line 2330
        _S662 = float2(0.0) ;

#line 2330
    }

    if((kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.x) == 1U)
    {

#line 2332
        float3 _S664 = lightmapDensityColour_0(_S661, _S662, input_0->relativePosition_1, kernelContext_73);

        return float4(_S664, 1.0);
    }
    if((kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.x) == 2U)
    {

#line 2336
        float3 _S665 = lightmapChartColour_0(_S661, _S660.giAddress_0, _S662, kernelContext_73);

        return float4(_S665, 1.0);
    }
    if((kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.x) == 3U)
    {

#line 2340
        float4 _S666 = cyMaterialSampleTextureLevel_0(kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.z, input_0->position_0.xy * kernelContext_73->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_73);

#line 2346
        if((_S666.w) > 0.0)
        {
            float3 _S667 = _S666.xyz;

#line 2348
            float _S668 = frameExposureStops_1(kernelContext_73);

#line 2348
            return float4(_S667 * float3(exp2(- _S668)) , 1.0);
        }

#line 2340
    }

#line 2352
    thread float3 normal_20 = normalize(input_0->normal_1);



    if((kernelContext_73->cyFrameView_0->frame_0->decalControl_0.x) != 4294967295U)
    {

#line 2356
        applyFrameDecals_0(&surface_7, &normal_20, input_0->relativePosition_1, input_0->position_0.xy, _S660.layerMask_1, kernelContext_73);

#line 2356
    }

#line 2356
    float3 _S669 = input_0->relativePosition_1;

#line 2363
    float3 _S670 = normalize(- input_0->relativePosition_1);

#line 2363
    CyBakedLights_0 _S671 = bakedLightsOf_0(_S661, _S662, kernelContext_73);

#line 2370
    float2 _S672 = input_0->position_0.xy;

#line 2370
    thread Surface_0 _S673 = surface_7;

#line 2370
    thread CyBakedLights_0 _S674 = _S671;

#line 2370
    float3 _S675 = accumulateLights_0(&_S673, _S669, normal_20, _S670, _S672, _S660.flags_0, &_S674, kernelContext_73);

#line 2384
    float3 ambientRadiance_0 = kernelContext_73->cyFrameView_0->frame_0->ambientAndOcclusion_0.xyz;

#line 2384
    float3 ambientRadiance_1;
    if(_S661)
    {

#line 2385
        float3 _S676 = lightmapAmbient_0(_S662, normal_20, kernelContext_73);

#line 2385
        ambientRadiance_1 = _S676;

#line 2385
    }
    else
    {

        if((kernelContext_73->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
        {

#line 2389
            float3 _S677 = probeVolumeAmbient_0(_S669, normal_20, ambientRadiance_0, kernelContext_73);

#line 2389
            ambientRadiance_1 = _S677;

#line 2389
        }
        else
        {

#line 2389
            ambientRadiance_1 = ambientRadiance_0;

#line 2389
        }

#line 2385
    }

#line 2396
    float3 _S678 = float3(0.0) ;
    bool _S679 = (kernelContext_73->cyFrameView_0->frame_0->giControl_0.x) != 4294967295U;

#line 2397
    float3 indirectSpecular_0;

#line 2402
    if(_S679)
    {

#line 2402
        float3 _S680 = frameGiAmbient_0(_S661, _S672, _S669, normal_20, ambientRadiance_1, kernelContext_73);



        if((kernelContext_73->cyFrameView_0->frame_0->giControl_0.y) != 4294967295U)
        {

#line 2406
            bool _S681 = frameGiAdmits_0(_S661, kernelContext_73);

#line 2406
            _S661 = _S681;

#line 2406
        }
        else
        {

#line 2406
            _S661 = false;

#line 2406
        }

#line 2406
        if(_S661)
        {
            float3 _S682 = frameEnvironmentBrdf_0(computeF0_0((&surface_7)->albedo_0, (&surface_7)->metallic_0), (&surface_7)->roughness_0, saturate(dot(normal_20, _S670)));

#line 2408
            float3 _S683 = frameGiSample_0(kernelContext_73->cyFrameView_0->frame_0->giControl_0.y, _S672, kernelContext_73);

#line 2408
            indirectSpecular_0 = _S683 * _S682 * float3((&surface_7)->occlusion_0) ;

#line 2406
        }
        else
        {

#line 2406
            indirectSpecular_0 = _S678;

#line 2406
        }

#line 2406
        ambientRadiance_1 = _S680;

#line 2402
    }
    else
    {

#line 2402
        indirectSpecular_0 = _S678;

#line 2402
    }

#line 2415
    float3 ambient_1 = (&surface_7)->albedo_0 * ambientRadiance_1 * float3((&surface_7)->occlusion_0) ;

#line 2415
    float3 color_1;

#line 2415
    float3 ambient_2;
    if((kernelContext_73->cyFrameView_0->frame_0->occlusionControl_0.x) != 4294967295U)
    {

#line 2416
        float _S684 = occlusionVisibility_0(_S672, kernelContext_73);

#line 2416
        float3 _S685 = float3(_S684) ;


        float3 ambient_3 = ambient_1 * _S685;

        float3 indirectSpecular_1 = indirectSpecular_0 * _S685;
        if((kernelContext_73->cyFrameView_0->frame_0->occlusionControl_0.y) != 0U)
        {

#line 2422
            color_1 = _S675 * float3(mix(1.0, _S684, (as_type<float>((kernelContext_73->cyFrameView_0->frame_0->occlusionControl_0.z))))) ;

#line 2422
        }
        else
        {

#line 2422
            color_1 = _S675;

#line 2422
        }

#line 2422
        ambient_2 = ambient_3;

#line 2422
        indirectSpecular_0 = indirectSpecular_1;

#line 2416
    }
    else
    {

#line 2416
        color_1 = _S675;

#line 2416
        ambient_2 = ambient_1;

#line 2416
    }

#line 2428
    float3 color_2 = color_1 + (&surface_7)->emission_0 + ambient_2;
    if(_S679)
    {

#line 2429
        color_1 = color_2 + indirectSpecular_0;

#line 2429
    }
    else
    {

#line 2429
        color_1 = color_2;

#line 2429
    }

#line 2436
    if((kernelContext_73->cyFrameView_0->frame_0->volumetricFogControl_0.x) != 4294967295U)
    {
        thread CyFrameFogVolume_0 fog_0;
        (&fog_0)->slot_0 = kernelContext_73->cyFrameView_0->frame_0->volumetricFogControl_0.x;

#line 2439
        thread CyFrameFogVolume_0 _S686 = fog_0;

#line 2439
        float3 _S687 = cyApplyFog_0(&_S686, color_1, _S669, kernelContext_73);

#line 2439
        color_1 = _S687;

#line 2436
    }

#line 2442
    return float4(color_1, (&surface_7)->opacity_0);
}


#line 546
uint readMaterialUint_0(uint material_1, uint wordOffset_0, KernelContext_0 thread* kernelContext_74)
{
    return kernelContext_74->cyFrameView_0->materialWords_0[material_1 * kernelContext_74->cyFrameView_0->frame_0->counts_0.y + wordOffset_0];
}


#line 556
uint materialTextureSlot_0(uint material_2, uint wordOffset_1, KernelContext_0 thread* kernelContext_75)
{
    if(wordOffset_1 == 4294967295U)
    {
        return 4294967295U;
    }

#line 560
    uint _S688 = readMaterialUint_0(material_2, wordOffset_1, kernelContext_75);

    return _S688;
}


#line 630
)cy_msl",
    R"cy_msl(float3 surfaceNormalOf_0(uint material_3, const CyForwardVertex_0 thread* input_1, KernelContext_0 thread* kernelContext_76)
{
    float3 _S689 = normalize(input_1->normal_1);

#line 632
    uint _S690 = materialTextureSlot_0(material_3, kernelContext_76->cyFrameView_0->frame_0->materialTextures_0.y, kernelContext_76);

    if(_S690 == 4294967295U)
    {
        return _S689;
    }

#line 636
    float2 _S691 = input_1->uv_5;

#line 636
    float4 _S692 = cyMaterialSampleTexture_0(_S690, input_1->uv_5, kernelContext_76);

    float3 _S693 = _S692.xyz * float3(2.0)  - float3(1.0) ;
    float3 _S694 = dfdx(input_1->relativePosition_1);

    float2 _S695 = dfdx(_S691);
    float2 _S696 = dfdy(_S691);
    float3 _S697 = cross(dfdy(input_1->relativePosition_1), _S689);
    float3 _S698 = cross(_S689, _S694);

#line 644
    float _S699;
    if((dot(_S694, _S697)) < 0.0)
    {

#line 645
        _S699 = -1.0;

#line 645
    }
    else
    {

#line 645
        _S699 = 1.0;

#line 645
    }
    float3 _S700 = (_S697 * float3(_S695.x)  + _S698 * float3(_S696.x) ) * float3(_S699) ;
    float3 _S701 = (_S697 * float3(_S695.y)  + _S698 * float3(_S696.y) ) * float3(_S699) ;
    float _S702 = max(dot(_S700, _S700), dot(_S701, _S701));
    if(_S702 <= 0.0)
    {
        return _S689;
    }
    float _S703 = rsqrt(_S702);
    return normalize(_S700 * float3((_S693.x * _S703))  - _S701 * float3((_S693.y * _S703))  + _S689 * float3(_S693.z) );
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


#line 536 "src/rendering/shaders/cy/frame.slang"
float3 readMaterialFloat3_0(uint material_4, uint wordOffset_2, KernelContext_0 thread* kernelContext_77)
{
    uint _S704 = material_4 * kernelContext_77->cyFrameView_0->frame_0->counts_0.y + wordOffset_2;
    return float3((as_type<float>((kernelContext_77->cyFrameView_0->materialWords_0[_S704]))), (as_type<float>((kernelContext_77->cyFrameView_0->materialWords_0[_S704 + 1U]))), (as_type<float>((kernelContext_77->cyFrameView_0->materialWords_0[_S704 + 2U]))));
}


#line 531
float readMaterialFloat_0(uint material_5, uint wordOffset_3, KernelContext_0 thread* kernelContext_78)
{
    return (as_type<float>((kernelContext_78->cyFrameView_0->materialWords_0[material_5 * kernelContext_78->cyFrameView_0->frame_0->counts_0.y + wordOffset_3])));
}


#line 592
Surface_0 surfaceOf_0(uint material_6, float3 tint_1, float2 uv_18, KernelContext_0 thread* kernelContext_79)
{
    thread Surface_0 surface_9 = defaultSurface_0();

#line 594
    float3 _S705 = readMaterialFloat3_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialOffsets_0.x, kernelContext_79);
    (&surface_9)->albedo_0 = _S705 * tint_1;

#line 595
    float _S706 = readMaterialFloat_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialOffsets_0.y, kernelContext_79);
    (&surface_9)->roughness_0 = clamp(_S706, 0.01999999955296516, 1.0);

#line 596
    float _S707 = readMaterialFloat_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialOffsets_0.z, kernelContext_79);
    (&surface_9)->metallic_0 = saturate(_S707);

#line 597
    float3 _S708 = readMaterialFloat3_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialOffsets_0.w, kernelContext_79);
    (&surface_9)->emission_0 = _S708;

#line 598
    uint _S709 = materialTextureSlot_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialTextures_0.x, kernelContext_79);


    if(_S709 != 4294967295U)
    {

#line 601
        float4 _S710 = cyMaterialSampleTexture_0(_S709, uv_18, kernelContext_79);

        (&surface_9)->albedo_0 = (&surface_9)->albedo_0 * _S710.xyz;

#line 601
    }

#line 601
    uint _S711 = materialTextureSlot_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialTextures_0.z, kernelContext_79);

#line 606
    if(_S711 != 4294967295U)
    {

#line 606
        float4 _S712 = cyMaterialSampleTexture_0(_S711, uv_18, kernelContext_79);

        float3 _S713 = _S712.xyz;
        (&surface_9)->occlusion_0 = _S713.x;
        (&surface_9)->roughness_0 = clamp((&surface_9)->roughness_0 * _S713.y, 0.01999999955296516, 1.0);
        (&surface_9)->metallic_0 = (&surface_9)->metallic_0 * _S713.z;

#line 606
    }

#line 606
    uint _S714 = materialTextureSlot_0(material_6, kernelContext_79->cyFrameView_0->frame_0->materialTextures_0.w, kernelContext_79);

#line 614
    if(_S714 != 4294967295U)
    {

#line 614
        float4 _S715 = cyMaterialSampleTexture_0(_S714, uv_18, kernelContext_79);

        (&surface_9)->emission_0 = (&surface_9)->emission_0 * _S715.xyz;

#line 614
    }



    return surface_9;
}


#line 2316
float4 cyShadeForward_0(const Surface_0 thread* resolved_1, const CyForwardVertex_0 thread* input_2, KernelContext_0 thread* kernelContext_80)
{

#line 2316
    float4 _S716 = shadeForward_0(resolved_1, input_2, float3(0.0) , kernelContext_80);

    return _S716;
}


#line 2318
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 2318
struct pixelInput_0
{
    float3 relativePosition_24 [[user(TEXCOORD)]];
    float3 normal_21 [[user(TEXCOORD_1)]];
    float2 uv_19 [[user(TEXCOORD_2)]];
    [[flat]] uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_1 [[user(TEXCOORD_4)]];
};


#line 2446
[[fragment]] pixelOutput_0 cyForwardFragment(pixelInput_0 _S717 [[stage_in]], float4 position_4 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyFrameGlobalSet_default_0 constant& cyFrameGlobals_1 [[buffer(0)]])
{

#line 2446
    thread KernelContext_0 kernelContext_81;

#line 2446
    (&kernelContext_81)->cyFrameView_0 = cyFrameView_1;

#line 2446
    (&kernelContext_81)->cyFrameGlobals_0 = &cyFrameGlobals_1;

    CyDrawInstance_0 _S718 = cyFrameView_1->drawInstances_0[_S717.drawIndex_1];
    CyInstanceTransform_0 _S719 = cyFrameView_1->instances_0[_S718.instanceSlot_0];
    thread CyForwardVertex_0 shaded_0;

#line 2450
    (&shaded_0)->position_0 = position_4;

#line 2450
    (&shaded_0)->relativePosition_1 = _S717.relativePosition_24;

#line 2450
    (&shaded_0)->normal_1 = _S717.normal_21;

#line 2450
    (&shaded_0)->uv_5 = _S717.uv_19;

#line 2450
    (&shaded_0)->drawIndex_0 = _S717.drawIndex_1;

#line 2450
    (&shaded_0)->lightmapUv_0 = _S717.lightmapUv_1;

#line 2450
    thread CyForwardVertex_0 _S720;

#line 2450
    (&_S720)->position_0 = position_4;

#line 2450
    (&_S720)->relativePosition_1 = _S717.relativePosition_24;

#line 2450
    (&_S720)->normal_1 = _S717.normal_21;

#line 2450
    (&_S720)->uv_5 = _S717.uv_19;

#line 2450
    (&_S720)->drawIndex_0 = _S717.drawIndex_1;

#line 2450
    (&_S720)->lightmapUv_0 = _S717.lightmapUv_1;

#line 2450
    float3 _S721 = surfaceNormalOf_0(_S718.material_0, &_S720, &kernelContext_81);
    (&shaded_0)->normal_1 = _S721;

#line 2451
    Surface_0 _S722 = surfaceOf_0(_S718.material_0, _S719.tint_0.xyz, _S717.uv_19, &kernelContext_81);

#line 2451
    thread Surface_0 _S723 = _S722;

#line 2451
    thread CyForwardVertex_0 _S724 = shaded_0;

#line 2451
    float4 _S725 = cyShadeForward_0(&_S723, &_S724, &kernelContext_81);

#line 2451
    pixelOutput_0 _S726 = { _S725 };
    return _S726;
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


#line 508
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


#line 482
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


#line 492 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 702
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 704
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 705
        _S4 = *current_0;

#line 705
    }
    else
    {

#line 705
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 705
    }

#line 705
    thread CyInstanceTransform_0 _S5 = _S4;

#line 705
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2478
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2478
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cySkinnedDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 685
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 685
[[vertex]] cySkinnedDepthVertex_Result_0 cySkinnedDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 685
    thread KernelContext_0 kernelContext_2;

#line 685
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 685
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 2487
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2488
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2488
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2489
    float4 _S19 = transformToClip_0(_S18, &kernelContext_2);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2492
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2492
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_2);
    float4 _S22 = float4(_S21, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S22));



    float3 _S23 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S14.frame_2));

#line 2498
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2498
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2498
    (&output_0)->normal_2 = _S25;

#line 2498
    thread cySkinnedDepthVertex_Result_0 _S26;

#line 2498
    (&_S26)->position_0 = output_0.position_1;

#line 2498
    (&_S26)->normal_1 = output_0.normal_2;

#line 2498
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2498
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2498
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


#line 508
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


#line 482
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


#line 492 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 2478
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2478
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cySkinnedForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 756
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 756
[[vertex]] cySkinnedForwardVertex_Result_0 cySkinnedForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 756
    thread KernelContext_0 kernelContext_1;

#line 756
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 756
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2507
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2509
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2509
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2510
    float4 _S14 = transformToClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2512
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2512
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2512
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2515
    thread cySkinnedForwardVertex_Result_0 _S18;

#line 2515
    (&_S18)->position_0 = output_0.position_1;

#line 2515
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2515
    (&_S18)->normal_1 = output_0.normal_2;

#line 2515
    (&_S18)->uv_0 = output_0.uv_2;

#line 2515
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2515
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2515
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


#line 508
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


#line 482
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


#line 2547 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 702
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 704
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 705
        _S4 = *current_0;

#line 705
    }
    else
    {

#line 705
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 705
    }

#line 705
    thread CyInstanceTransform_0 _S5 = _S4;

#line 705
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2554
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cyViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 685
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 685
[[vertex]] cyViewmodelDepthVertex_Result_0 cyViewmodelDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 685
    thread KernelContext_0 kernelContext_3;

#line 685
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 685
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2568
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2569
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2569
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2570
    float4 _S19 = transformToViewmodelClip_0(_S18, &kernelContext_3);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2573
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2573
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_3);

#line 2573
    float4 _S22 = transformToPreviousViewmodelClip_0(_S21, &kernelContext_3);
    (&output_0)->previousClip_1 = _S22;

    float3 _S23 = decodeOctahedral_0(_S14.packedNormal_0.xy);

#line 2576
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2576
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2576
    (&output_0)->normal_2 = _S25;

#line 2576
    thread cyViewmodelDepthVertex_Result_0 _S26;

#line 2576
    (&_S26)->position_0 = output_0.position_1;

#line 2576
    (&_S26)->normal_1 = output_0.normal_2;

#line 2576
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2576
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2576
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


#line 508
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


#line 482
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


#line 2547 "src/rendering/shaders/cy/frame.slang"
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cyViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 756
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 756
[[vertex]] cyViewmodelForwardVertex_Result_0 cyViewmodelForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 756
    thread KernelContext_0 kernelContext_1;

#line 756
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 756
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2587
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2589
    thread CyInstanceTransform_0 _S11 = _S10;

#line 2589
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 2590
    float4 _S13 = transformToViewmodelClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;
    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 2592
    thread CyInstanceTransform_0 _S15 = _S10;

#line 2592
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 2592
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 2595
    thread cyViewmodelForwardVertex_Result_0 _S17;

#line 2595
    (&_S17)->position_0 = output_0.position_1;

#line 2595
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 2595
    (&_S17)->normal_1 = output_0.normal_2;

#line 2595
    (&_S17)->uv_0 = output_0.uv_2;

#line 2595
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 2595
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2595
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


#line 508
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


#line 482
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


#line 2547 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 702
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 704
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 705
        _S4 = *current_0;

#line 705
    }
    else
    {

#line 705
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 705
    }

#line 705
    thread CyInstanceTransform_0 _S5 = _S4;

#line 705
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2554
float4 transformToPreviousViewmodelClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_2)
{
    float4 _S7 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow0_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow1_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow2_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow3_0, _S7));
}


#line 2478
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2478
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cySkinnedViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 685
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 685
[[vertex]] cySkinnedViewmodelDepthVertex_Result_0 cySkinnedViewmodelDepthVertex(vertexInput_0 _S15 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 685
    thread KernelContext_0 kernelContext_3;

#line 685
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 685
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2604
    CyDrawInstance_0 _S16 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S17 = cyFrameView_1->instances_0[_S16.instanceSlot_0];

#line 2605
    thread CyInstanceTransform_0 _S18 = _S17;

#line 2605
    float3 _S19 = transformToRelative_0(&_S18, _S15.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2606
    float4 _S20 = transformToViewmodelClip_0(_S19, &kernelContext_3);

    (&output_0)->position_1 = _S20;
    (&output_0)->currentClip_1 = _S20;

#line 2609
    thread CyInstanceTransform_0 _S21 = _S17;

#line 2609
    float3 _S22 = previousRelativeOf_0(_S16.instanceSlot_0, &_S21, _S15.previousModelPosition_1, &kernelContext_3);

#line 2609
    float4 _S23 = transformToPreviousViewmodelClip_0(_S22, &kernelContext_3);
    (&output_0)->previousClip_1 = _S23;

    float3 _S24 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S15.frame_2));

#line 2612
    thread CyInstanceTransform_0 _S25 = _S17;

#line 2612
    float3 _S26 = rotateToRelative_0(&_S25, _S24);

#line 2612
    (&output_0)->normal_2 = _S26;

#line 2612
    thread cySkinnedViewmodelDepthVertex_Result_0 _S27;

#line 2612
    (&_S27)->position_0 = output_0.position_1;

#line 2612
    (&_S27)->normal_1 = output_0.normal_2;

#line 2612
    (&_S27)->currentClip_0 = output_0.currentClip_1;

#line 2612
    (&_S27)->previousClip_0 = output_0.previousClip_1;

#line 2612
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


#line 508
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


#line 482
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


#line 2547 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 2478
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2478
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


#line 517 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 519
struct cySkinnedViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 519
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 756
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 756
[[vertex]] cySkinnedViewmodelForwardVertex_Result_0 cySkinnedViewmodelForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 756
    thread KernelContext_0 kernelContext_1;

#line 756
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 756
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2623
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2625
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2625
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2626
    float4 _S14 = transformToViewmodelClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2628
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2628
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2628
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2631
    thread cySkinnedViewmodelForwardVertex_Result_0 _S18;

#line 2631
    (&_S18)->position_0 = output_0.position_1;

#line 2631
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2631
    (&_S18)->normal_1 = output_0.normal_2;

#line 2631
    (&_S18)->uv_0 = output_0.uv_2;

#line 2631
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2631
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2631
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
