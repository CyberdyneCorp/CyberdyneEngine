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

/// ForwardFragment.metal, 150244 bytes.
inline constexpr auto kFrameForwardFragmentMslText = detail::join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 2045 "src/rendering/shaders/cy/frame.slang"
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


#line 2048 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_0(const CyFrameFogVolume_0 thread* this_0, int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

    int3 _S1 = int3(coordinate_0, int(0));

#line 2051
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


#line 2048 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_1(const CyFrameFogVolume_0 thread* this_1, int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

    int3 _S16 = int3(coordinate_1, int(0));

#line 2051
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


#line 852 "src/rendering/shaders/cy/frame.slang"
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


#line 899
float softMapDepth_0(const CySoftMap_0 thread* map_0, uint slot_3, int block_0, int2 texel_3, KernelContext_0 thread* kernelContext_10)
{
    int _S52 = map_0->side_0 / block_0;

#line 901
    int _S53 = _S52 - int(1);
    int2 _S54 = map_0->corner_0 / int2(block_0) ;

#line 902
    float4 _S55 = cyMaterialLoadTexture_0(slot_3, uint2(_S54 + clamp(texel_3, int2(int(0), int(0)), int2(_S53, _S53))), kernelContext_10);
    return _S55.x;
}


#line 910
)cy_msl",
    R"cy_msl(float softMapEdge_0(const CySoftMap_0 thread* map_1, KernelContext_0 thread* kernelContext_11)
{

#line 910
    float2 _S56 = map_1->at_0;

#line 910
    float2 _S57 = float2(0.5) ;

#line 910
    float _S58 = map_1->widest_0;

#line 910
    float2 _S59 = float2(16.0) ;


    int2 _S60 = int2(floor((map_1->at_0 + _S57 - float2(map_1->widest_0) ) / _S59));

#line 913
    float _S61 = map_1->slope_0;
    float _S62 = 0.5 / map_1->slope_0;

#line 914
    float _S63 = map_1->reference_0;

#line 914
    float2 _S64 = map_1->lean_0;

    float _S65 = map_1->reference_0 + 8.0 * (abs(map_1->lean_0.x) + abs(map_1->lean_0.y));

#line 916
    float nearest_0 = 0.0;

#line 916
    int y_0 = int(0);

#line 916
    float found_0 = 0.0;

#line 916
    float depth_1 = 0.0;



    for(;;)
    {

#line 920
        if(y_0 < int(3))
        {
        }
        else
        {

#line 920
            break;
        }

#line 920
        int x_0 = int(0);

        for(;;)
        {

#line 922
            if(x_0 < int(3))
            {
            }
            else
            {

#line 922
                break;
            }
            int2 _S66 = _S60 + int2(x_0, y_0);
            float2 _S67 = (float2(_S66) + _S57) * _S59 - _S57 - _S56;
            float _S68 = length(max(abs(_S67) - float2(8.0) , float2(0.0) ));

#line 926
            float _S69 = softMapDepth_0(map_1, map_1->blocks_0, int(16), _S66, kernelContext_11);

#line 926
            float _S70;



            if(_S69 > (max(_S65 + dot(_S64, _S67), _S63 + _S62 * (_S68 - 1.83000004291534424))))
            {

#line 930
                _S70 = saturate((_S58 - _S68) / 16.0);

#line 930
            }
            else
            {

#line 930
                _S70 = 0.0;

#line 930
            }
            float _S71 = max(nearest_0, _S69);
            float found_1 = found_0 + _S70;
            float depth_2 = depth_1 + _S70 * _S69;

#line 922
            int x_1 = x_0 + int(1);

#line 922
            nearest_0 = _S71;

#line 922
            x_0 = x_1;

#line 922
            found_0 = found_1;

#line 922
            depth_1 = depth_2;

#line 922
        }

#line 920
        y_0 = y_0 + int(1);

#line 920
    }

#line 936
    float _S72 = _S61 * (depth_1 / max(found_0, 9.99999997475242708e-07) - _S63);
    if(nearest_0 > _S63)
    {

#line 937
        nearest_0 = 1.83000004291534424;

#line 937
    }
    else
    {

#line 937
        nearest_0 = 0.0;

#line 937
    }
    if(found_0 > 0.0)
    {

#line 938
        nearest_0 = clamp(_S72, 1.83000004291534424, _S58);

#line 938
    }

#line 938
    return nearest_0;
}


#line 910
float softMapEdge_1(const CySoftMap_0 thread* map_2, KernelContext_0 thread* kernelContext_12)
{

#line 910
    float2 _S73 = map_2->at_0;

#line 910
    float2 _S74 = float2(0.5) ;

#line 910
    float _S75 = map_2->widest_0;

#line 910
    float2 _S76 = float2(16.0) ;


    int2 _S77 = int2(floor((map_2->at_0 + _S74 - float2(map_2->widest_0) ) / _S76));

#line 913
    float _S78 = map_2->slope_0;
    float _S79 = 0.5 / map_2->slope_0;

#line 914
    float _S80 = map_2->reference_0;

#line 914
    float2 _S81 = map_2->lean_0;

    float _S82 = map_2->reference_0 + 8.0 * (abs(map_2->lean_0.x) + abs(map_2->lean_0.y));

#line 916
    float nearest_1 = 0.0;

#line 916
    int y_1 = int(0);

#line 916
    float found_2 = 0.0;

#line 916
    float depth_3 = 0.0;



    for(;;)
    {

#line 920
        if(y_1 < int(4))
        {
        }
        else
        {

#line 920
            break;
        }

#line 920
        int x_2 = int(0);

        for(;;)
        {

#line 922
            if(x_2 < int(4))
            {
            }
            else
            {

#line 922
                break;
            }
            int2 _S83 = _S77 + int2(x_2, y_1);
            float2 _S84 = (float2(_S83) + _S74) * _S76 - _S74 - _S73;
            float _S85 = length(max(abs(_S84) - float2(8.0) , float2(0.0) ));

#line 926
            float _S86 = softMapDepth_0(map_2, map_2->blocks_0, int(16), _S83, kernelContext_12);

#line 926
            float _S87;



            if(_S86 > (max(_S82 + dot(_S81, _S84), _S80 + _S79 * (_S85 - 1.83000004291534424))))
            {

#line 930
                _S87 = saturate((_S75 - _S85) / 16.0);

#line 930
            }
            else
            {

#line 930
                _S87 = 0.0;

#line 930
            }
            float _S88 = max(nearest_1, _S86);
            float found_3 = found_2 + _S87;
            float depth_4 = depth_3 + _S87 * _S86;

#line 922
            int x_3 = x_2 + int(1);

#line 922
            nearest_1 = _S88;

#line 922
            x_2 = x_3;

#line 922
            found_2 = found_3;

#line 922
            depth_3 = depth_4;

#line 922
        }

#line 920
        y_1 = y_1 + int(1);

#line 920
    }

#line 936
    float _S89 = _S78 * (depth_3 / max(found_2, 9.99999997475242708e-07) - _S80);
    if(nearest_1 > _S80)
    {

#line 937
        nearest_1 = 1.83000004291534424;

#line 937
    }
    else
    {

#line 937
        nearest_1 = 0.0;

#line 937
    }
    if(found_2 > 0.0)
    {

#line 938
        nearest_1 = clamp(_S89, 1.83000004291534424, _S75);

#line 938
    }

#line 938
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


#line 1959 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_0(uint index_6, KernelContext_0 thread* kernelContext_13)
{

#line 1959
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


#line 151 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyApplyFog_0(const CyFrameFogVolume_0 thread* source_4, float3 radiance_0, float3 relativePosition_1, KernelContext_0 thread* kernelContext_16)
{

#line 151
    CyFogAtPoint_0 _S98 = cyFogAt_0(source_4, relativePosition_1, kernelContext_16);


    return radiance_0 * _S98.transmittance_0 + _S98.inScattering_0;
}


#line 944 "src/rendering/shaders/cy/frame.slang"
float softMapTent_0(const CySoftMap_0 thread* map_3, KernelContext_0 thread* kernelContext_17)
{
    float2 _S99 = floor(map_3->at_0);
    float2 _S100 = map_3->at_0 - _S99;
    float _S101 = _S100.x;

#line 948
    float4 _S102 = float4(3.0) ;

#line 948
    float4 _S103 = float4(1.0 - _S101, 1.0, 1.0, _S101) / _S102;
    float _S104 = _S100.y;

#line 949
    float4 _S105 = float4(1.0 - _S104, 1.0, 1.0, _S104) / _S102;

#line 949
    int y_2 = int(0);

#line 949
    float visible_0 = 0.0;

    for(;;)
    {

#line 951
        if(y_2 < int(4))
        {
        }
        else
        {

#line 951
            break;
        }

#line 951
        int x_4 = int(0);

        for(;;)
        {

#line 953
            if(x_4 < int(4))
            {
            }
            else
            {

#line 953
                break;
            }
            int _S106 = x_4 - int(1);

#line 955
            int _S107 = y_2 - int(1);

#line 955
            float _S108 = softMapDepth_0(map_3, map_3->slot_2, int(1), int2(_S99) + int2(_S106, _S107), kernelContext_17);
            float2 _S109 = abs(float2(float(_S106), float(_S107)) - _S100);

#line 956
            float _S110;

            if((map_3->reference_0 + map_3->step_0 * max(_S109.x, _S109.y)) >= _S108)
            {

#line 958
                _S110 = _S103[x_4] * _S105[y_2];

#line 958
            }
            else
            {

#line 958
                _S110 = 0.0;

#line 958
            }

#line 958
            float visible_1 = visible_0 + _S110;

#line 953
            x_4 = x_4 + int(1);

#line 953
            visible_0 = visible_1;

#line 953
        }

#line 951
        y_2 = y_2 + int(1);

#line 951
    }

#line 961
    return visible_0;
}


#line 970
float softMapDisc_0(const CySoftMap_0 thread* map_4, float radius_1, KernelContext_0 thread* kernelContext_18)
{
    float _S111 = 1.25 * radius_1;

#line 972
    int _S112;
    if(_S111 <= 7.5)
    {

#line 973
        _S112 = int(1);

#line 973
    }
    else
    {

#line 973
        if(_S111 <= 15.0)
        {

#line 973
            _S112 = int(2);

#line 973
        }
        else
        {

#line 973
            _S112 = int(4);

#line 973
        }

#line 973
    }

#line 973
    float2 _S113 = map_4->at_0;
    int2 _S114 = int2(ceil(map_4->at_0 / float2(float(_S112))  - float2(3.5) ));
    float _S115 = 0.5 / map_4->slope_0;

#line 975
    int y_3 = int(0);

#line 975
    float all_0 = 0.0;

#line 975
    float hidden_0 = 0.0;


    for(;;)
    {

#line 978
        if(y_3 < int(8))
        {
        }
        else
        {

#line 978
            break;
        }

#line 978
        int x_5 = int(0);

        for(;;)
        {

#line 980
            if(x_5 < int(8))
            {
            }
            else
            {

#line 980
                break;
            }
            int2 _S116 = (_S114 + int2(x_5, y_3)) * int2(_S112) ;
            float _S117 = length(float2(_S116) - _S113);
            float _S118 = saturate(1.0 - _S117 * _S117 / (_S111 * _S111));
            float _S119 = map_4->step_0 * _S117;

#line 985
            float _S120 = max(_S119, _S115 * (_S117 - 1.83000004291534424));

#line 985
            float _S121 = softMapDepth_0(map_4, map_4->slot_2, int(1), _S116, kernelContext_18);

#line 990
            bool _S122 = _S121 > (map_4->reference_0 + _S120);

#line 990
            bool _S123;
            if(_S121 > (map_4->reference_0 + _S119))
            {

#line 991
                _S123 = !_S122;

#line 991
            }
            else
            {

#line 991
                _S123 = false;

#line 991
            }

#line 991
            float _S124;

#line 991
            if(_S123)
            {

#line 991
                _S124 = 0.0;

#line 991
            }
            else
            {

#line 991
                _S124 = _S118;

#line 991
            }

#line 991
            float all_1 = all_0 + _S124;

#line 991
            float _S125;
            if(_S122)
            {

#line 992
                _S125 = _S118;

#line 992
            }
            else
            {

#line 992
                _S125 = 0.0;

#line 992
            }

#line 992
            float hidden_1 = hidden_0 + _S125;

#line 980
            x_5 = x_5 + int(1);

#line 980
            all_0 = all_1;

#line 980
            hidden_0 = hidden_1;

#line 980
        }

#line 978
        y_3 = y_3 + int(1);

#line 978
    }

#line 995
    return 1.0 - hidden_0 / max(all_0, 9.99999997475242708e-07);
}


#line 970
float softMapDisc_1(const CySoftMap_0 thread* map_5, float radius_2, KernelContext_0 thread* kernelContext_19)
{
    float _S126 = 1.25 * radius_2;

#line 972
    int _S127;
    if(_S126 <= 7.5)
    {

#line 973
        _S127 = int(1);

#line 973
    }
    else
    {

#line 973
        if(_S126 <= 15.0)
        {

#line 973
            _S127 = int(2);

#line 973
        }
        else
        {

#line 973
            _S127 = int(4);

#line 973
        }

#line 973
    }

#line 973
    float2 _S128 = map_5->at_0;
    int2 _S129 = int2(ceil(map_5->at_0 / float2(float(_S127))  - float2(7.5) ));
    float _S130 = 0.5 / map_5->slope_0;

#line 975
    int y_4 = int(0);

#line 975
    float all_2 = 0.0;

#line 975
    float hidden_2 = 0.0;


    for(;;)
    {

#line 978
        if(y_4 < int(16))
        {
        }
        else
        {

#line 978
            break;
        }

#line 978
        int x_6 = int(0);

        for(;;)
        {

#line 980
            if(x_6 < int(16))
            {
            }
            else
            {

#line 980
                break;
            }
            int2 _S131 = (_S129 + int2(x_6, y_4)) * int2(_S127) ;
            float _S132 = length(float2(_S131) - _S128);
            float _S133 = saturate(1.0 - _S132 * _S132 / (_S126 * _S126));
            float _S134 = map_5->step_0 * _S132;

#line 985
            float _S135 = max(_S134, _S130 * (_S132 - 1.83000004291534424));

#line 985
            float _S136 = softMapDepth_0(map_5, map_5->slot_2, int(1), _S131, kernelContext_19);

#line 990
            bool _S137 = _S136 > (map_5->reference_0 + _S135);

#line 990
            bool _S138;
            if(_S136 > (map_5->reference_0 + _S134))
            {

#line 991
                _S138 = !_S137;

#line 991
            }
            else
            {

#line 991
                _S138 = false;

#line 991
            }

#line 991
            float _S139;

#line 991
            if(_S138)
            {

#line 991
                _S139 = 0.0;

#line 991
            }
            else
            {

#line 991
                _S139 = _S133;

#line 991
            }

#line 991
            float all_3 = all_2 + _S139;

#line 991
            float _S140;
            if(_S137)
            {

#line 992
                _S140 = _S133;

#line 992
            }
            else
            {

#line 992
                _S140 = 0.0;

#line 992
            }

#line 992
            float hidden_3 = hidden_2 + _S140;

#line 980
            x_6 = x_6 + int(1);

#line 980
            all_2 = all_3;

#line 980
            hidden_2 = hidden_3;

#line 980
        }

#line 978
        y_4 = y_4 + int(1);

#line 978
    }

#line 995
    return 1.0 - hidden_2 / max(all_2, 9.99999997475242708e-07);
}

float softMapVisibility_0(const CySoftMap_0 thread* map_6, KernelContext_0 thread* kernelContext_20)
{

#line 998
    float _S141 = softMapEdge_0(map_6, kernelContext_20);


    if(_S141 <= 0.0)
    {
        return 1.0;
    }
    if(_S141 <= 1.83000004291534424)
    {

#line 1005
        float _S142 = softMapTent_0(map_6, kernelContext_20);

        return _S142;
    }

#line 1007
    float _S143;

    if((1.25 * _S141) <= 3.5)
    {

#line 1009
        float _S144 = softMapDisc_0(map_6, _S141, kernelContext_20);

#line 1009
        _S143 = _S144;

#line 1009
    }
    else
    {

#line 1009
        float _S145 = softMapDisc_1(map_6, _S141, kernelContext_20);

#line 1009
        _S143 = _S145;

#line 1009
    }

#line 1009
    return _S143;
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
float pcssVisibility_0(const CyFrameShadowMap_0 thread* source_5, float2 uv_5, float receiver_3, const PcssShape_0 thread* shape_2, float rotation_2, KernelContext_0 thread* kernelContext_21)
{

#line 182
    float _S146 = shape_2->penumbraPerDepth_0;

#line 182
    float _S147 = shape_2->minRadius_0;

#line 182
    float _S148 = shape_2->maxRadius_0;

)cy_msl",
    R"cy_msl(#line 182
    PcssBlockers_0 _S149 = pcssBlockerSearch_0(source_5, uv_5, receiver_3, clamp((1.0 - receiver_3) * shape_2->penumbraPerDepth_0, shape_2->minRadius_0, shape_2->maxRadius_0), rotation_2, shape_2->blockerTaps_0, kernelContext_21);

#line 189
    if((_S149.count_2) == 0.0)
    {
        return 1.0;
    }

#line 191
    float _S150 = pcssFilter_0(source_5, uv_5, receiver_3, clamp(pcssPenumbraRadius_0(receiver_3, _S149.averageDepth_0, _S146), _S147, _S148), rotation_2, shape_2->filterTaps_0, kernelContext_21);



    return _S150;
}


#line 998 "src/rendering/shaders/cy/frame.slang"
float softMapVisibility_1(const CySoftMap_0 thread* map_7, KernelContext_0 thread* kernelContext_22)
{

#line 998
    float _S151 = softMapEdge_1(map_7, kernelContext_22);


    if(_S151 <= 0.0)
    {
        return 1.0;
    }
    if(_S151 <= 1.83000004291534424)
    {

#line 1005
        float _S152 = softMapTent_0(map_7, kernelContext_22);

        return _S152;
    }

#line 1007
    float _S153;

    if((1.25 * _S151) <= 3.5)
    {

#line 1009
        float _S154 = softMapDisc_0(map_7, _S151, kernelContext_22);

#line 1009
        _S153 = _S154;

#line 1009
    }
    else
    {

#line 1009
        float _S155 = softMapDisc_1(map_7, _S151, kernelContext_22);

#line 1009
        _S153 = _S155;

#line 1009
    }

#line 1009
    return _S153;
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


#line 1959 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_1(uint index_9, KernelContext_0 thread* kernelContext_23)
{

#line 1959
    float4 _S156 = cyMaterialSampleTextureLevel_0(kernelContext_23->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_9, kernelContext_23->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_23);


    return cyDecalWordFromTexel_0(_S156);
}


#line 192 "src/rendering/shaders/cy/decal.slang"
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
float4 cyMaterialSampleTextureLevel_1(uint bindlessIndex_2, float2 uv_6, float level_1, KernelContext_0 thread* kernelContext_24)
{
    return ((kernelContext_24->cyFrameGlobals_0->textures_0[bindlessIndex_2]).sample((kernelContext_24->cyFrameGlobals_0->sampler_0), (uv_6), level((level_1))));
}


#line 1964
float CyFrameDecalSource_mask_0(uint slot_4, float2 uv_7, KernelContext_0 thread* kernelContext_25)
{

#line 1964
    float4 _S161 = cyMaterialSampleTextureLevel_1(slot_4, uv_7, 0.0, kernelContext_25);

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
float valueNoise_0(float3 position_0)
{
    float3 _S164 = floor(position_0);
    float3 _S165 = position_0 - _S164;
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
float decalFbm_0(float2 uv_8, float frequency_0, uint seed_0)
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
        float sum_1 = sum_0 + valueNoise_0(float3(uv_8 * float2(scale_0) , _S170)) * amplitude_0;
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
    float _S171 = length(uv_9 - float2(0.5) ) * 2.0;
    if(shape_3 == 1U)
    {

        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S171 + (decalFbm_0(uv_9, a_1, seed_1) - 0.5) * b_1);
    }
    if(shape_3 == 2U)
    {

        return 1.0 - smoothstep(b_1 * 0.69999998807907104, b_1, abs(_S171 - a_1));
    }
    if(shape_3 == 3U)
    {

        return smoothstep(b_1, b_1 + 0.11999999731779099, decalFbm_0(uv_9, a_1, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S171));
    }
    return 1.0;
}


#line 220
void cyApplyDecal_0(uint rank_0, const CyDecalReceiver_0 thread* receiver_4, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_26)
{

#line 221
    uint _S172 = CyFrameDecalSource_word_1(4U, kernelContext_26);

    uint _S173 = _S172 + rank_0 * 36U;

#line 223
    uint _S174 = CyFrameDecalSource_word_1(_S173 + 28U, kernelContext_26);
    if((_S174 & (receiver_4->channels_0)) == 0U)
    {
        return;
    }

#line 226
    float3 _S175 = wordFloat3_0(_S173 + 4U, kernelContext_26);

#line 226
    float3 _S176 = wordFloat3_0(_S173 + 8U, kernelContext_26);

#line 226
    float3 _S177 = wordFloat3_0(_S173 + 12U, kernelContext_26);

#line 226
    float3 _S178 = receiver_4->relativePosition_2;

#line 226
    float3 _S179 = wordFloat3_0(_S173, kernelContext_26);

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



    float _S184 = dot(receiver_4->geometricNormal_0, normalize(_S177));

#line 242
    float _S185 = wordFloat_0(_S173 + 3U, kernelContext_26);

#line 242
    float weight_0 = cyDecalAngleFade_0(_S184, _S185);

#line 242
    float _S186 = receiver_4->eyeDistance_0;

#line 242
    float _S187 = wordFloat_0(_S173 + 24U, kernelContext_26);

#line 242
    float _S188 = wordFloat_0(_S173 + 25U, kernelContext_26);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S186, _S187, _S188);

#line 243
    float _S189 = wordFloat_0(_S173 + 34U, kernelContext_26);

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
    uint _S192 = CyFrameDecalSource_word_1(_S173 + 29U, kernelContext_26);

#line 255
    float _S193 = wordFloat_0(_S173 + 30U, kernelContext_26);

#line 255
    float _S194 = wordFloat_0(_S173 + 31U, kernelContext_26);

#line 255
    uint _S195 = CyFrameDecalSource_word_1(_S173 + 35U, kernelContext_26);

#line 255
    uint _S196 = CyFrameDecalSource_word_1(_S173 + 32U, kernelContext_26);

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
        float _S198 = CyFrameDecalSource_mask_0(_S196, _S191, kernelContext_26);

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
    float3 _S200 = wordFloat3_0(_S173 + 16U, kernelContext_26);

#line 266
    float3 _S201 = wordFloat3_0(_S173 + 20U, kernelContext_26);

#line 271
    float3 _S202 = surface_1->albedo_0;

#line 271
    float _S203 = wordFloat_0(_S173 + 7U, kernelContext_26);

#line 271
    surface_1->albedo_0 = mix(_S202, _S200, float3((_S199 * _S203)) );
    float _S204 = surface_1->roughness_0;

#line 272
    float _S205 = wordFloat_0(_S173 + 19U, kernelContext_26);

#line 272
    float _S206 = wordFloat_0(_S173 + 11U, kernelContext_26);

#line 272
    surface_1->roughness_0 = mix(_S204, _S205, _S199 * _S206);

    float _S207 = surface_1->metallic_0;

#line 274
    float _S208 = wordFloat_0(_S173 + 23U, kernelContext_26);

#line 274
    float _S209 = wordFloat_0(_S173 + 26U, kernelContext_26);

#line 274
    surface_1->metallic_0 = mix(_S207, _S208, _S199 * _S209);

    float3 _S210 = surface_1->emission_0;

#line 276
    float _S211 = wordFloat_0(_S173 + 27U, kernelContext_26);

#line 276
    surface_1->emission_0 = mix(_S210, _S201, float3((_S199 * _S211)) );

#line 276
    float _S212 = wordFloat_0(_S173 + 33U, kernelContext_26);

#line 276
    float _S213 = wordFloat_0(_S173 + 15U, kernelContext_26);

#line 284
    float _S214 = _S212 * _S213 * weight_2;
    if(_S214 > 0.0)
    {

        float2 _S215 = float2(0.00390625, 0.0);

        float2 _S216 = float2(0.0, 0.00390625);



        float3 _S217 = float3(_S214)  * (float3(((cyDecalShapeCoverage_0(_S192, _S191 + _S215, _S193, _S194, _S195) - cyDecalShapeCoverage_0(_S192, _S191 - _S215, _S193, _S194, _S195)) / 0.0078125 * (length(_S175) * 0.5)))  * normalize(_S175) + float3(((cyDecalShapeCoverage_0(_S192, _S191 + _S216, _S193, _S194, _S195) - cyDecalShapeCoverage_0(_S192, _S191 - _S216, _S193, _S194, _S195)) / 0.0078125 * (length(_S176) * 0.5)))  * normalize(_S176));


        surface_1->normal_0 = normalize(surface_1->normal_0 - (_S217 - surface_1->normal_0 * float3(dot(surface_1->normal_0, _S217)) ));

#line 285
    }

#line 299
    return;
}


#line 334
uint cyDecalTableListEntry_0(uint index_10, KernelContext_0 thread* kernelContext_27)
{

#line 334
    uint _S218 = CyFrameDecalSource_word_0(index_10, kernelContext_27);

    return _S218;
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{

    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_0(const ClusterGrid_0 thread* grid_1, uint2 pixel_0, uint2 renderExtent_0, float viewDepth_1)
{
    uint2 _S219 = grid_1->dimensions_0.xy;
    uint2 _S220 = min(uint2(float2(pixel_0) / float2(renderExtent_0) * float2(_S219)), _S219 - uint2(1U) );

#line 31
    uint _S221 = clusterSliceOf_0(grid_1, viewDepth_1);

#line 31
    return uint3(_S220, _S221);
}



uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_2, uint3 coord_0)
{
    return coord_0.x + grid_2->dimensions_0.x * (coord_0.y + grid_2->dimensions_0.y * coord_0.z);
}


#line 306 "src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(float3 relativePosition_3, float2 pixel_1, KernelContext_0 thread* kernelContext_28)
{

#line 306
    uint _S222 = CyFrameDecalSource_word_1(5U, kernelContext_28);

    if(_S222 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

#line 312
    uint _S223 = CyFrameDecalSource_word_1(8U, kernelContext_28);

#line 312
    uint _S224 = CyFrameDecalSource_word_1(9U, kernelContext_28);

#line 312
    uint _S225 = CyFrameDecalSource_word_1(10U, kernelContext_28);
    (&grid_3)->dimensions_0 = uint3(_S223, _S224, _S225);

#line 313
    uint _S226 = CyFrameDecalSource_word_1(11U, kernelContext_28);
    (&grid_3)->maxLightsPerCluster_0 = _S226;

#line 314
    float _S227 = wordFloat_0(12U, kernelContext_28);
    (&grid_3)->sliceScale_0 = _S227;

#line 315
    float _S228 = wordFloat_0(13U, kernelContext_28);
    (&grid_3)->sliceBias_0 = _S228;

#line 316
    float _S229 = wordFloat_0(14U, kernelContext_28);
    (&grid_3)->nearPlane_0 = _S229;

#line 317
    float _S230 = wordFloat_0(15U, kernelContext_28);
    (&grid_3)->farPlane_0 = _S230;
    if(_S225 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 321
    uint _S231 = CyFrameDecalSource_word_1(16U, kernelContext_28);

#line 321
    uint _S232 = CyFrameDecalSource_word_1(17U, kernelContext_28);

    uint2 _S233 = uint2(_S231, _S232);

#line 323
    float3 _S234 = wordFloat3_0(18U, kernelContext_28);

#line 323
    float _S235 = wordFloat_0(21U, kernelContext_28);
    float4 _S236 = float4(_S234, _S235);
    float _S237 = dot(_S236.xyz, relativePosition_3) + _S236.w;
    uint2 _S238 = uint2(pixel_1);

#line 326
    thread ClusterGrid_0 _S239 = grid_3;

#line 326
    uint3 _S240 = clusterCoordOf_0(&_S239, _S238, _S233, _S237);

#line 326
    thread ClusterGrid_0 _S241 = grid_3;

#line 326
    uint _S242 = clusterIndexOf_0(&_S241, _S240);

#line 326
    uint _S243 = CyFrameDecalSource_word_1(6U, kernelContext_28);

    uint _S244 = _S243 + _S242 * 2U;

#line 328
    uint _S245 = CyFrameDecalSource_word_1(_S244, kernelContext_28);

#line 328
    uint _S246 = CyFrameDecalSource_word_1(_S244 + 1U, kernelContext_28);
    return uint2(_S245, _S246);
}


#line 135
uint cyDecalCount_0(KernelContext_0 thread* kernelContext_29)
{

#line 135
    uint _S247 = CyFrameDecalSource_word_0(0U, kernelContext_29);

#line 135
    uint _S248;

    if(_S247 == 1129923651U)
    {

#line 137
        uint _S249 = CyFrameDecalSource_word_0(2U, kernelContext_29);

#line 137
        _S248 = _S249;

#line 137
    }
    else
    {

#line 137
        _S248 = 0U;

#line 137
    }

#line 137
    return _S248;
}


#line 546 "src/rendering/shaders/cy/frame.slang"
uint readMaterialUint_0(uint material_1, uint wordOffset_0, KernelContext_0 thread* kernelContext_30)
{
    return kernelContext_30->cyFrameView_0->materialWords_0[material_1 * kernelContext_30->cyFrameView_0->frame_0->counts_0.y + wordOffset_0];
}


#line 556
uint materialTextureSlot_0(uint material_2, uint wordOffset_1, KernelContext_0 thread* kernelContext_31)
{
    if(wordOffset_1 == 4294967295U)
    {
        return 4294967295U;
    }

#line 560
    uint _S250 = readMaterialUint_0(material_2, wordOffset_1, kernelContext_31);

    return _S250;
}


#line 459
float4 cyMaterialSampleTexture_0(uint bindlessIndex_3, float2 uv_10, KernelContext_0 thread* kernelContext_32)
{
    return ((kernelContext_32->cyFrameGlobals_0->textures_0[bindlessIndex_3]).sample((kernelContext_32->cyFrameGlobals_0->sampler_0), (uv_10)));
}


#line 756
)cy_msl",
    R"cy_msl(struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_4;
    float3 normal_1;
    float2 uv_11;
    [[flat]] uint drawIndex_0;
    float2 lightmapUv_0;
};


#line 630
float3 surfaceNormalOf_0(uint material_3, const CyForwardVertex_0 thread* input_0, KernelContext_0 thread* kernelContext_33)
{
    float3 _S251 = normalize(input_0->normal_1);

#line 632
    uint _S252 = materialTextureSlot_0(material_3, kernelContext_33->cyFrameView_0->frame_0->materialTextures_0.y, kernelContext_33);

    if(_S252 == 4294967295U)
    {
        return _S251;
    }

#line 636
    float2 _S253 = input_0->uv_11;

#line 636
    float4 _S254 = cyMaterialSampleTexture_0(_S252, input_0->uv_11, kernelContext_33);

    float3 _S255 = _S254.xyz * float3(2.0)  - float3(1.0) ;
    float3 _S256 = dfdx(input_0->relativePosition_4);

    float2 _S257 = dfdx(_S253);
    float2 _S258 = dfdy(_S253);
    float3 _S259 = cross(dfdy(input_0->relativePosition_4), _S251);
    float3 _S260 = cross(_S251, _S256);

#line 644
    float _S261;
    if((dot(_S256, _S259)) < 0.0)
    {

#line 645
        _S261 = -1.0;

#line 645
    }
    else
    {

#line 645
        _S261 = 1.0;

#line 645
    }
    float3 _S262 = (_S259 * float3(_S257.x)  + _S260 * float3(_S258.x) ) * float3(_S261) ;
    float3 _S263 = (_S259 * float3(_S257.y)  + _S260 * float3(_S258.y) ) * float3(_S261) ;
    float _S264 = max(dot(_S262, _S262), dot(_S263, _S263));
    if(_S264 <= 0.0)
    {
        return _S251;
    }
    float _S265 = rsqrt(_S264);
    return normalize(_S262 * float3((_S255.x * _S265))  - _S263 * float3((_S255.y * _S265))  + _S251 * float3(_S255.z) );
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


#line 536 "src/rendering/shaders/cy/frame.slang"
float3 readMaterialFloat3_0(uint material_4, uint wordOffset_2, KernelContext_0 thread* kernelContext_34)
{
    uint _S266 = material_4 * kernelContext_34->cyFrameView_0->frame_0->counts_0.y + wordOffset_2;
    return float3((as_type<float>((kernelContext_34->cyFrameView_0->materialWords_0[_S266]))), (as_type<float>((kernelContext_34->cyFrameView_0->materialWords_0[_S266 + 1U]))), (as_type<float>((kernelContext_34->cyFrameView_0->materialWords_0[_S266 + 2U]))));
}


#line 531
float readMaterialFloat_0(uint material_5, uint wordOffset_3, KernelContext_0 thread* kernelContext_35)
{
    return (as_type<float>((kernelContext_35->cyFrameView_0->materialWords_0[material_5 * kernelContext_35->cyFrameView_0->frame_0->counts_0.y + wordOffset_3])));
}


#line 592
Surface_0 surfaceOf_0(uint material_6, float3 tint_1, float2 uv_12, KernelContext_0 thread* kernelContext_36)
{
    thread Surface_0 surface_3 = defaultSurface_0();

#line 594
    float3 _S267 = readMaterialFloat3_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialOffsets_0.x, kernelContext_36);
    (&surface_3)->albedo_1 = _S267 * tint_1;

#line 595
    float _S268 = readMaterialFloat_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialOffsets_0.y, kernelContext_36);
    (&surface_3)->roughness_1 = clamp(_S268, 0.01999999955296516, 1.0);

#line 596
    float _S269 = readMaterialFloat_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialOffsets_0.z, kernelContext_36);
    (&surface_3)->metallic_1 = saturate(_S269);

#line 597
    float3 _S270 = readMaterialFloat3_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialOffsets_0.w, kernelContext_36);
    (&surface_3)->emission_1 = _S270;

#line 598
    uint _S271 = materialTextureSlot_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialTextures_0.x, kernelContext_36);


    if(_S271 != 4294967295U)
    {

#line 601
        float4 _S272 = cyMaterialSampleTexture_0(_S271, uv_12, kernelContext_36);

        (&surface_3)->albedo_1 = (&surface_3)->albedo_1 * _S272.xyz;

#line 601
    }

#line 601
    uint _S273 = materialTextureSlot_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialTextures_0.z, kernelContext_36);

#line 606
    if(_S273 != 4294967295U)
    {

#line 606
        float4 _S274 = cyMaterialSampleTexture_0(_S273, uv_12, kernelContext_36);

        float3 _S275 = _S274.xyz;
        (&surface_3)->occlusion_0 = _S275.x;
        (&surface_3)->roughness_1 = clamp((&surface_3)->roughness_1 * _S275.y, 0.01999999955296516, 1.0);
        (&surface_3)->metallic_1 = (&surface_3)->metallic_1 * _S275.z;

#line 606
    }

#line 606
    uint _S276 = materialTextureSlot_0(material_6, kernelContext_36->cyFrameView_0->frame_0->materialTextures_0.w, kernelContext_36);

#line 614
    if(_S276 != 4294967295U)
    {

#line 614
        float4 _S277 = cyMaterialSampleTexture_0(_S276, uv_12, kernelContext_36);

        (&surface_3)->emission_1 = (&surface_3)->emission_1 * _S277.xyz;

#line 614
    }



    return surface_3;
}


#line 2068
float2 lightmapCoordinate_0(uint address_0, float2 uv2_0, KernelContext_0 thread* kernelContext_37)
{
    float _S278 = float(kernelContext_37->cyFrameView_0->frame_0->lightmapLayout_0.x);

    float _S279 = float(kernelContext_37->cyFrameView_0->frame_0->lightmapLayout_0.z);

#line 2072
    float2 _S280 = float2(float(kernelContext_37->cyFrameView_0->frame_0->lightmapLayout_0.x / 128U)) ;

#line 2078
    return (float2(float(address_0 & 127U), float((address_0 >> 7U) & 127U)) * _S280 + float2(_S279)  + uv2_0 * (float2(float(((address_0 >> 14U) & 127U) + 1U), float(((address_0 >> 21U) & 127U) + 1U)) * _S280 - float2((2.0 * _S279)) ) + float2(0.0, float((address_0 >> 28U) - 1U) * _S278)) / float2(_S278, _S278 * float(kernelContext_37->cyFrameView_0->frame_0->lightmapLayout_0.y));
}


#line 2155
float3 lightmapDensityHue_0(bool lightmapped_0, float2 uv_13, float3 relativePosition_5, KernelContext_0 thread* kernelContext_38)
{
    if(!lightmapped_0)
    {
        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737);
    }


    float2 _S281 = uv_13 * float2(float(kernelContext_38->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_38->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_38->cyFrameView_0->frame_0->lightmapLayout_0.y));
    float2 _S282 = dfdx(_S281);

#line 2164
    float2 _S283 = dfdy(_S281);
    float3 _S284 = dfdx(relativePosition_5);
    float3 _S285 = dfdy(relativePosition_5);

    float _S286 = clamp(log2(max(sqrt(dot(_S282, _S282) + dot(_S283, _S283)) / max(sqrt(dot(_S284, _S284) + dot(_S285, _S285)), 9.99999971718068537e-10), 9.99999971718068537e-10) / max((as_type<float>((kernelContext_38->cyFrameView_0->frame_0->lightmapDebug_0.y))), 9.99999997475242708e-07)), -1.0, 1.0);

#line 2168
    float3 _S287;
    if(_S286 < 0.0)
    {

#line 2169
        _S287 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(0.10000000149011612, 0.25, 1.0), float3(- _S286) );

#line 2169
    }
    else
    {

#line 2169
        _S287 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(1.0, 0.15000000596046448, 0.10000000149011612), float3(_S286) );

#line 2169
    }

    uint2 _S288 = uint2(floor(_S281));
    if(((_S288.x + _S288.y) & 1U) == 0U)
    {
    }
    else
    {

#line 2172
        _S287 = _S287 * float3(0.55000001192092896) ;

#line 2172
    }

#line 2172
    return _S287;
}


#line 2139
float frameExposureStops_0(KernelContext_0 thread* kernelContext_39)
{

    return kernelContext_39->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 2139
float frameExposureStops_1(KernelContext_0 thread* kernelContext_40)
{

    return kernelContext_40->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 2150
float3 lightmapDensityColour_0(bool lightmapped_1, float2 uv_14, float3 relativePosition_6, KernelContext_0 thread* kernelContext_41)
{

#line 2150
    float3 _S289 = lightmapDensityHue_0(lightmapped_1, uv_14, relativePosition_6, kernelContext_41);

#line 2150
    float _S290 = frameExposureStops_1(kernelContext_41);

    return _S289 * float3(exp2(- _S290)) ;
}


#line 2177
float3 lightmapChartColour_0(bool lightmapped_2, uint address_1, float2 uv_15, KernelContext_0 thread* kernelContext_42)
{
    if(!lightmapped_2)
    {

#line 2179
        float _S291 = frameExposureStops_0(kernelContext_42);

        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737) * float3(exp2(- _S291)) ;
    }



    float _S292 = float(((address_1 * 2654435761U) ^ (address_1 >> 15U)) >> 8U) * 3.5762786865234375e-07;
    float _S293 = fract(_S292);
    uint _S294 = uint(_S292) % 6U;
    float _S295 = 0.89999997615814209 * (1.0 - 0.64999997615814209 * (1.0 - _S293));

#line 2189
    float3 _S296 = float3(0.89999997615814209, _S295, 0.31499999761581421);

#line 2189
    float3 colour_0;
    if(_S294 == 1U)
    {

#line 2190
        colour_0 = float3(0.89999997615814209 * (1.0 - 0.64999997615814209 * _S293), 0.89999997615814209, 0.31499999761581421);

#line 2190
    }
    else
    {

#line 2190
        colour_0 = _S296;

#line 2190
    }
    if(_S294 == 2U)
    {

#line 2191
        colour_0 = float3(0.31499999761581421, 0.89999997615814209, _S295);

#line 2191
    }
    if(_S294 == 3U)
    {

#line 2192
        colour_0 = float3(0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S293), 0.89999997615814209);

#line 2192
    }
    if(_S294 == 4U)
    {

#line 2193
        colour_0 = float3(_S295, 0.31499999761581421, 0.89999997615814209);

#line 2193
    }
    if(_S294 == 5U)
    {

#line 2194
        colour_0 = float3(0.89999997615814209, 0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S293));

#line 2194
    }


    uint2 _S297 = uint2(floor(uv_15 * float2(float(kernelContext_42->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_42->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_42->cyFrameView_0->frame_0->lightmapLayout_0.y))));

#line 2197
    float _S298;
    if(((_S297.x + _S297.y) & 1U) == 0U)
    {

#line 2198
        _S298 = 1.0;

#line 2198
    }
    else
    {

#line 2198
        _S298 = 0.69999998807907104;

#line 2198
    }
    float3 _S299 = colour_0 * float3(_S298) ;

#line 2199
    float _S300 = frameExposureStops_0(kernelContext_42);

#line 2199
    return _S299 * float3(exp2(- _S300)) ;
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_1(const ClusterGrid_0 constant* grid_4, float viewDepth_2)
{

    return uint(clamp(log2(max(viewDepth_2, grid_4->nearPlane_0)) * grid_4->sliceScale_0 + grid_4->sliceBias_0, 0.0, float(grid_4->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_1(const ClusterGrid_0 constant* grid_5, uint2 pixel_2, uint2 renderExtent_1, float viewDepth_3)
{
    uint2 _S301 = grid_5->dimensions_0.xy;
    uint2 _S302 = min(uint2(float2(pixel_2) / float2(renderExtent_1) * float2(_S301)), _S301 - uint2(1U) );

#line 31
    uint _S303 = clusterSliceOf_1(grid_5, viewDepth_3);

#line 31
    return uint3(_S302, _S303);
}



uint clusterIndexOf_1(const ClusterGrid_0 constant* grid_6, uint3 coord_1)
{
    return coord_1.x + grid_6->dimensions_0.x * (coord_1.y + grid_6->dimensions_0.y * coord_1.z);
}


#line 523 "src/rendering/shaders/cy/frame.slang"
float viewDepthOf_0(float3 relative_0, KernelContext_0 thread* kernelContext_43)
{



    return - dot(kernelContext_43->cyFrameView_0->frame_0->relativeToViewRow2_0, float4(relative_0, 1.0));
}


#line 1972
void applyFrameDecals_0(Surface_0 thread* surface_4, float3 thread* normal_3, float3 relativePosition_7, float2 fragmentCentre_0, uint receiverChannels_0, KernelContext_0 thread* kernelContext_44)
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

#line 1991
    uint _S304 = kernelContext_44->cyFrameView_0->frame_0->decalControl_0.z;

#line 1991
    uint _S305 = cyDecalCount_0(kernelContext_44);


    uint2 _S306 = uint2(0U, _S305);

#line 1994
    uint2 list_0;

#line 1994
    uint mode_0;
    if((_S304 & 2U) != 0U)
    {

#line 1995
        list_0 = _S306;

#line 1995
        mode_0 = 0U;

#line 1995
    }
    else
    {

        if((_S304 & 1U) != 0U)
        {

            if(_S305 != 0U)
            {

#line 2002
                uint2 _S307 = cyDecalTableList_0(relativePosition_7, fragmentCentre_0, kernelContext_44);

#line 2002
                list_0 = _S307;

#line 2002
            }
            else
            {

#line 2002
                list_0 = uint2(0U) ;

#line 2002
            }

#line 2002
            mode_0 = 1U;

#line 1999
        }
        else
        {

#line 1999
            bool _S308;

#line 2004
            if((kernelContext_44->cyFrameView_0->frame_0->counts_0.w) != 0U)
            {

#line 2004
                _S308 = ((&kernelContext_44->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) != 0U;

#line 2004
            }
            else
            {

#line 2004
                _S308 = false;

#line 2004
            }

#line 2004
            if(_S308)
            {
                uint2 _S309 = uint2(kernelContext_44->cyFrameView_0->frame_0->extentAndInverse_0.xy);
                uint2 _S310 = uint2(fragmentCentre_0);

#line 2007
                float _S311 = viewDepthOf_0(relativePosition_7, kernelContext_44);

#line 2007
                uint3 _S312 = clusterCoordOf_1(&kernelContext_44->cyFrameView_0->frame_0->clusterGrid_0, _S310, _S309, _S311);

#line 2007
                uint _S313 = clusterIndexOf_1(&kernelContext_44->cyFrameView_0->frame_0->clusterGrid_0, _S312);

#line 2007
                list_0 = kernelContext_44->cyFrameView_0->clusterHeaders_0[_S313 * kernelContext_44->cyFrameView_0->frame_0->counts_0.z + 1U];

#line 2007
                mode_0 = 2U;

#line 2004
            }
            else
            {

#line 2004
                list_0 = _S306;

#line 2004
                mode_0 = 0U;

#line 2004
            }

#line 1999
        }

#line 1995
    }

#line 1995
    uint slot_5 = 0U;

#line 2015
    for(;;)
    {

#line 2015
        if(slot_5 < (list_0.y))
        {
        }
        else
        {

#line 2015
            break;
        }

#line 2015
        uint rank_1;


        if(mode_0 == 1U)
        {

#line 2018
            uint _S314 = cyDecalTableListEntry_0(list_0.x + slot_5, kernelContext_44);

#line 2018
            rank_1 = _S314;

#line 2018
        }
        else
        {

            if(mode_0 == 2U)
            {

#line 2022
                rank_1 = kernelContext_44->cyFrameView_0->clusterIndices_0[list_0.x + slot_5];

#line 2022
            }
            else
            {

#line 2022
                rank_1 = slot_5;

#line 2022
            }

#line 2018
        }

#line 2026
        if(rank_1 < _S305)
        {

#line 2026
            thread CyDecalReceiver_0 _S315 = receiver_5;

#line 2026
            cyApplyDecal_0(rank_1, &_S315, &decalled_0, kernelContext_44);

#line 2026
        }

#line 2015
        slot_5 = slot_5 + 1U;

#line 2015
    }

#line 2032
    surface_4->albedo_1 = (&decalled_0)->albedo_0;
)cy_msl",
    R"cy_msl(    surface_4->roughness_1 = clamp((&decalled_0)->roughness_0, 0.01999999955296516, 1.0);
    surface_4->metallic_1 = saturate((&decalled_0)->metallic_0);
    surface_4->emission_1 = (&decalled_0)->emission_0;
    *normal_3 = (&decalled_0)->normal_0;
    return;
}


#line 1431
struct CyBakedLights_0
{
    bool active_0;
    float4 mask_0;
};


#line 2111
CyBakedLights_0 bakedLightsOf_0(bool lightmapped_3, float2 uv_16, KernelContext_0 thread* kernelContext_45)
{
    thread CyBakedLights_0 baked_0;
    (&baked_0)->active_0 = lightmapped_3;
    (&baked_0)->mask_0 = float4(1.0) ;

#line 2115
    bool _S316;
    if(lightmapped_3)
    {

#line 2116
        _S316 = (kernelContext_45->cyFrameView_0->frame_0->lightmapLayout_0.w) != 4294967295U;

#line 2116
    }
    else
    {

#line 2116
        _S316 = false;

#line 2116
    }

#line 2116
    if(_S316)
    {

#line 2116
        float4 _S317 = cyMaterialSampleTexture_0(kernelContext_45->cyFrameView_0->frame_0->lightmapLayout_0.w, uv_16, kernelContext_45);

        (&baked_0)->mask_0 = _S317;

#line 2116
    }



    return baked_0;
}


#line 492
float4 transformToClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_46)
{
    float4 _S318 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_46->cyFrameView_0->frame_0->relativeToClipRow0_0, _S318), dot(kernelContext_46->cyFrameView_0->frame_0->relativeToClipRow1_0, _S318), dot(kernelContext_46->cyFrameView_0->frame_0->relativeToClipRow2_0, _S318), dot(kernelContext_46->cyFrameView_0->frame_0->relativeToClipRow3_0, _S318));
}


#line 1627
float2 frameClusterPixel_0(uint instanceFlags_0, float3 relativePosition_8, float2 fragmentCentre_1, KernelContext_0 thread* kernelContext_47)
{
    if((instanceFlags_0 & 256U) == 0U)
    {
        return fragmentCentre_1;
    }

#line 1631
    float4 _S319 = transformToClip_0(relativePosition_8, kernelContext_47);


    float _S320 = _S319.w;

#line 1634
    bool _S321;

#line 1634
    if(_S320 <= 0.0)
    {

#line 1634
        _S321 = true;

#line 1634
    }
    else
    {

#line 1634
        float _S322 = viewDepthOf_0(relativePosition_8, kernelContext_47);

#line 1634
        _S321 = _S322 < ((&kernelContext_47->cyFrameView_0->frame_0->clusterGrid_0)->nearPlane_0);

#line 1634
    }

#line 1634
    if(_S321)
    {
        return float2(-1.0, -1.0);
    }
    float2 _S323 = _S319.xy / float2(_S320) ;
    float _S324 = _S323.x;

#line 1639
    if((abs(_S324)) > 1.0)
    {

#line 1639
        _S321 = true;

#line 1639
    }
    else
    {

#line 1639
        _S321 = (abs(_S323.y)) > 1.0;

#line 1639
    }

#line 1639
    if(_S321)
    {
        return float2(-1.0, -1.0);
    }
    return float2(_S324 * 0.5 + 0.5, 0.5 - _S323.y * 0.5) * kernelContext_47->cyFrameView_0->frame_0->extentAndInverse_0.xy;
}


#line 1250
float3 receiverPlane_0(float3 relativePosition_9, float3 fallback_0)
{
    float3 _S325 = cross(dfdx(relativePosition_9), dfdy(relativePosition_9));
    float _S326 = dot(_S325, _S325);

#line 1253
    float3 _S327;
    if(_S326 > 0.0)
    {

#line 1254
        _S327 = _S325 * float3(rsqrt(_S326)) ;

#line 1254
    }
    else
    {

#line 1254
        _S327 = fallback_0;

#line 1254
    }

#line 1254
    return _S327;
}


#line 1271
struct CySpotReceiver_0
{
    bool active_1;
    float3 plane_0;
    float3 normal_4;
};


#line 1455
CySpotReceiver_0 spotReceiverOf_0(uint instanceFlags_1, float3 relativePosition_10, float3 normal_5, KernelContext_0 thread* kernelContext_48)
{
    thread CySpotReceiver_0 receiver_6;

#line 1457
    bool _S328;
    if((kernelContext_48->cyFrameView_0->frame_0->spotShadowControl_0.y) != 0U)
    {

#line 1458
        _S328 = true;

#line 1458
    }
    else
    {

#line 1458
        _S328 = (kernelContext_48->cyFrameView_0->frame_0->lampShadowControl_0.y) != 0U;

#line 1458
    }

#line 1458
    if(_S328)
    {

#line 1458
        _S328 = (instanceFlags_1 & 8U) != 0U;

#line 1458
    }
    else
    {

#line 1458
        _S328 = false;

#line 1458
    }

#line 1458
    (&receiver_6)->active_1 = _S328;

    (&receiver_6)->plane_0 = normal_5;
    (&receiver_6)->normal_4 = normal_5;
    if(_S328)
    {
        (&receiver_6)->plane_0 = receiverPlane_0(relativePosition_10, normal_5);

#line 1462
    }



    return receiver_6;
}


#line 61 "src/rendering/shaders/cy/light.slang"
float distanceAttenuation_0(float distanceSquared_0, float range_1)
{
    float _S329 = distanceSquared_0 / max(range_1 * range_1, 9.99999997475242708e-07);
    float _S330 = saturate(1.0 - _S329 * _S329);
    return _S330 * _S330 / max(distanceSquared_0, 0.00009999999747379);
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
    uint _S331 = light_0->kind_0;
    if((light_0->kind_0) == 0U)
    {
        (&result_4)->direction_1 = - light_0->direction_0;
        (&result_4)->attenuation_0 = 1.0;
        (&result_4)->illuminance_0 = light_0->color_0 * float3(light_0->intensity_0) ;
        return result_4;
    }

    float3 _S332 = light_0->positionRelativeToCamera_0 - surfaceRelativeToCamera_0;
    float _S333 = dot(_S332, _S332);
    (&result_4)->direction_1 = _S332 * float3(rsqrt(max(_S333, 9.99999993922529029e-09))) ;
    (&result_4)->attenuation_0 = distanceAttenuation_0(_S333, light_0->range_0);

    if(_S331 == 2U)
    {

        float _S334 = saturate(dot(- (&result_4)->direction_1, light_0->direction_0) * light_0->spotScaleBias_0.x + light_0->spotScaleBias_0.y);
        (&result_4)->attenuation_0 = (&result_4)->attenuation_0 * (_S334 * _S334);

#line 84
    }
    else
    {



        if(_S331 == 3U)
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


#line 1022 "src/rendering/shaders/cy/frame.slang"
struct CySunMaps_0
{
    uint count_3;
    uint index_11;
    float next_0;
};


CySunMaps_0 cySunShadowMaps_0(float3 relativePosition_11, KernelContext_0 thread* kernelContext_49)
{
    thread CySunMaps_0 maps_0;
    uint _S335 = min((kernelContext_49->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U);

#line 1033
    (&maps_0)->count_3 = _S335;
    (&maps_0)->index_11 = _S335;
    (&maps_0)->next_0 = 0.0;
    float _S336 = length(relativePosition_11);

#line 1036
    uint candidate_0 = 0U;
    for(;;)
    {

#line 1037
        if(candidate_0 < ((&maps_0)->count_3))
        {
        }
        else
        {

#line 1037
            break;
        }
        float _S337 = kernelContext_49->cyFrameView_0->frame_0->sunCascades_0[candidate_0].w;
        if(_S336 < _S337)
        {
            float _S338 = max(_S337 * kernelContext_49->cyFrameView_0->frame_0->sunCascadeBlend_0.x, 0.00100000004749745);
            (&maps_0)->next_0 = saturate((_S336 - (_S337 - _S338)) / _S338);
            if((candidate_0 + 1U) == ((&maps_0)->count_3))
            {
                (&maps_0)->next_0 = 1.0 - (1.0 - (&maps_0)->next_0) * kernelContext_49->cyFrameView_0->frame_0->sunCascadeBlend_0.y;

#line 1044
            }



            (&maps_0)->index_11 = candidate_0;
            break;
        }

#line 1037
        candidate_0 = candidate_0 + 1U;

#line 1037
    }

#line 1052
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




CySunPlace_0 cySunPlace_0(uint map_8, float3 relativePosition_12, KernelContext_0 thread* kernelContext_50)
{
    float4 _S339 = float4(relativePosition_12, 1.0);
    float2 at_1 = float2(dot(kernelContext_50->cyFrameView_0->frame_0->shadowToClipRow0_0, _S339), dot(kernelContext_50->cyFrameView_0->frame_0->shadowToClipRow1_0, _S339));
    thread CySunPlace_0 place_0;
    uint _S340 = kernelContext_50->cyFrameView_0->frame_0->sunCascadeControl_0.y;
    uint side_2 = kernelContext_50->cyFrameView_0->frame_0->shadowControl_0.z;

    float _S341 = 0.5 / float(max(side_2, 1U));

#line 1077
    uint corner_3;

#line 1077
    uint side_3;

#line 1077
    float texelDepth_1;

#line 1077
    float2 at_2;
    if(map_8 < (min((kernelContext_50->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U)))
    {

        float _S342 = kernelContext_50->cyFrameView_0->frame_0->sunCascades_0[map_8].x;

#line 1081
        float2 _S343 = at_1 * float2(_S342)  + kernelContext_50->cyFrameView_0->frame_0->sunCascades_0[map_8].yz;

        uint side_4 = kernelContext_50->cyFrameView_0->frame_0->sunCascadeControl_0.z;
        float _S344 = 0.5 / (_S342 * float(max(side_4, 1U)));

#line 1084
        corner_3 = kernelContext_50->cyFrameView_0->frame_0->sunCascadeCorners_0[map_8];

#line 1084
        side_3 = side_4;

#line 1084
        texelDepth_1 = _S344;

#line 1084
        at_2 = _S343;

#line 1078
    }
    else
    {

#line 1078
        corner_3 = _S340;

#line 1078
        side_3 = side_2;

#line 1078
        texelDepth_1 = _S341;

#line 1078
        at_2 = at_1;

#line 1078
    }

#line 1086
    (&place_0)->corner_2 = int2(int(corner_3 & 65535U), int(corner_3 >> 16U));
    (&place_0)->side_1 = int(side_3);
    (&place_0)->texelDepth_0 = texelDepth_1;
    (&place_0)->inside_0 = all((abs(at_2)) <= (float2(1.0) ));

#line 1089
    float2 _S345 = float2(0.5) ;
    (&place_0)->texel_5 = (float2(at_2.x, - at_2.y) * _S345 + _S345) * float2(float(side_3))  - _S345;
    (&place_0)->reference_1 = dot(kernelContext_50->cyFrameView_0->frame_0->shadowToClipRow2_0, _S339) + 2.0 * texelDepth_1;
    return place_0;
}


float cySunDepth_0(const CySunPlace_0 thread* place_1, int2 texel_6, KernelContext_0 thread* kernelContext_51)
{
    int _S346 = place_1->side_1 - int(1);

#line 1098
    float4 _S347 = cyMaterialLoadTexture_0(kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.x, uint2(place_1->corner_2 + clamp(texel_6, int2(int(0), int(0)), int2(_S346, _S346))), kernelContext_51);
    return _S347.x;
}


float sunMapVisibility_0(uint map_9, float3 relativePosition_13, KernelContext_0 thread* kernelContext_52)
{

#line 1103
    CySunPlace_0 _S348 = cySunPlace_0(map_9, relativePosition_13, kernelContext_52);


    if(!_S348.inside_0)
    {
        return 1.0;
    }
    if((kernelContext_52->cyFrameView_0->frame_0->sunCascadeBlend_0.z) > 0.0)
    {
        thread CySoftMap_0 soft_0;
        (&soft_0)->slot_2 = kernelContext_52->cyFrameView_0->frame_0->shadowControl_0.x;
        (&soft_0)->blocks_0 = kernelContext_52->cyFrameView_0->frame_0->sunCascadeControl_0.w;
        (&soft_0)->corner_0 = _S348.corner_2;
        (&soft_0)->side_0 = _S348.side_1;
        (&soft_0)->at_0 = _S348.texel_5;
        (&soft_0)->reference_0 = _S348.reference_1;
        (&soft_0)->step_0 = _S348.texelDepth_0;
        float _S349 = kernelContext_52->cyFrameView_0->frame_0->sunCascadeBlend_0.z / _S348.texelDepth_0;

#line 1120
        (&soft_0)->slope_0 = _S349;
        (&soft_0)->widest_0 = max(min(min(kernelContext_52->cyFrameView_0->frame_0->sunCascadeBlend_0.w / _S348.texelDepth_0, 22.39999961853027344), _S349 * (1.0 - _S348.reference_1)), 1.83000004291534424);



        (&soft_0)->lean_0 = float2(0.0, 0.0);

#line 1125
        thread CySoftMap_0 _S350 = soft_0;

#line 1125
        float _S351 = softMapVisibility_1(&_S350, kernelContext_52);
        return _S351;
    }
    float2 _S352 = floor(_S348.texel_5);
    float2 _S353 = _S348.texel_5 - _S352;
    float _S354 = _S353.x;

#line 1130
    float4 _S355 = float4(3.0) ;

#line 1130
    float4 _S356 = float4(1.0 - _S354, 1.0, 1.0, _S354) / _S355;
    float _S357 = _S353.y;

#line 1131
    float4 _S358 = float4(1.0 - _S357, 1.0, 1.0, _S357) / _S355;

#line 1131
    int y_5 = int(0);

#line 1131
    float visible_2 = 0.0;

    for(;;)
    {

#line 1133
        if(y_5 < int(4))
        {
        }
        else
        {

#line 1133
            break;
        }

#line 1133
        int x_7 = int(0);

        for(;;)
        {

#line 1135
            if(x_7 < int(4))
            {
            }
            else
            {

#line 1135
                break;
            }
            int2 _S359 = int2(_S352) + int2(x_7 - int(1), y_5 - int(1));

#line 1137
            thread CySunPlace_0 _S360 = _S348;

#line 1137
            float _S361 = cySunDepth_0(&_S360, _S359, kernelContext_52);

#line 1137
            float _S362;
            if((_S348.reference_1) >= _S361)
            {

#line 1138
                _S362 = _S356[x_7] * _S358[y_5];

#line 1138
            }
            else
            {

#line 1138
                _S362 = 0.0;

#line 1138
            }

#line 1138
            float visible_3 = visible_2 + _S362;

#line 1135
            x_7 = x_7 + int(1);

#line 1135
            visible_2 = visible_3;

#line 1135
        }

#line 1133
        y_5 = y_5 + int(1);

#line 1133
    }

#line 1141
    return visible_2;
}

float sunCascadeVisibility_0(float3 relativePosition_14, float3 normal_6, KernelContext_0 thread* kernelContext_53)
{

#line 1144
    CySunMaps_0 _S363 = cySunShadowMaps_0(relativePosition_14, kernelContext_53);


    float3 _S364 = relativePosition_14 + normal_6 * float3(0.00499999988824129) ;

#line 1147
    uint step_1 = 0U;

#line 1147
    float visible_4 = 0.0;



    for(;;)
    {

#line 1151
        if(step_1 < 2U)
        {
        }
        else
        {

#line 1151
            break;
        }

#line 1151
        float _S365;

        if(step_1 == 0U)
        {

#line 1153
            _S365 = 1.0 - _S363.next_0;

#line 1153
        }
        else
        {

#line 1153
            _S365 = _S363.next_0;

#line 1153
        }
        if(_S365 > 0.0)
        {

#line 1154
            float _S366 = sunMapVisibility_0(_S363.index_11 + step_1, _S364, kernelContext_53);

#line 1154
            visible_4 = visible_4 + _S365 * _S366;

#line 1154
        }

#line 1151
        step_1 = step_1 + 1U;

#line 1151
    }

#line 1159
    return visible_4;
}


#line 499
float4 transformToShadowClip_0(float3 relative_2, KernelContext_0 thread* kernelContext_54)
{
    float4 _S367 = float4(relative_2, 1.0);
    return float4(dot(kernelContext_54->cyFrameView_0->frame_0->shadowToClipRow0_0, _S367), dot(kernelContext_54->cyFrameView_0->frame_0->shadowToClipRow1_0, _S367), dot(kernelContext_54->cyFrameView_0->frame_0->shadowToClipRow2_0, _S367), dot(kernelContext_54->cyFrameView_0->frame_0->shadowToClipRow3_0, _S367));
}


#line 98 "src/rendering/shaders/cy/shadow.slang"
float shadowDiscRotation_0(float2 pixel_3)
{

    return fract(52.98291778564453125 * fract(dot(pixel_3, float2(0.06711056083440781, 0.00583714991807938)))) * 6.28318548202514648;
}


#line 805 "src/rendering/shaders/cy/frame.slang"
float softShadowVisibility_0(float2 uv_17, float reference_2, float2 pixel_4, KernelContext_0 thread* kernelContext_55)
{
    thread CyFrameShadowMap_0 map_10;
    (&map_10)->slot_1 = kernelContext_55->cyFrameView_0->frame_0->shadowControl_0.x;
    thread PcssShape_0 shape_4;
    (&shape_4)->penumbraPerDepth_0 = kernelContext_55->cyFrameView_0->frame_0->softShadowShape_0.x;
    (&shape_4)->minRadius_0 = kernelContext_55->cyFrameView_0->frame_0->softShadowShape_0.y;
    (&shape_4)->maxRadius_0 = kernelContext_55->cyFrameView_0->frame_0->softShadowShape_0.z;
    (&shape_4)->blockerTaps_0 = int(max(kernelContext_55->cyFrameView_0->frame_0->softShadowControl_0.z, 1U));
    (&shape_4)->filterTaps_0 = int(max(kernelContext_55->cyFrameView_0->frame_0->softShadowControl_0.w, 1U));
    float _S368 = shadowDiscRotation_0(pixel_4);

#line 815
    thread CyFrameShadowMap_0 _S369 = map_10;

#line 815
    thread PcssShape_0 _S370 = shape_4;

#line 815
)cy_msl",
    R"cy_msl(    float _S371 = pcssVisibility_0(&_S369, uv_17, reference_2, &_S370, _S368, kernelContext_55);

#line 815
    return _S371;
}


#line 1190
float directionalShadowVisibility_0(float3 relativePosition_15, float3 normal_7, float2 fragmentCentre_2, KernelContext_0 thread* kernelContext_56)
{

#line 1190
    bool _S372;

    if((kernelContext_56->cyFrameView_0->frame_0->shadowControl_0.w) == 0U)
    {

#line 1192
        _S372 = true;

#line 1192
    }
    else
    {

#line 1192
        _S372 = (kernelContext_56->cyFrameView_0->frame_0->shadowControl_0.x) == 4294967295U;

#line 1192
    }

#line 1192
    if(_S372)
    {
        return 1.0;
    }
    if(((kernelContext_56->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 2147483648U) != 0U)
    {

#line 1196
        float _S373 = sunCascadeVisibility_0(relativePosition_15, normal_7, kernelContext_56);

        return _S373;
    }

#line 1198
    float4 _S374 = transformToShadowClip_0(relativePosition_15 + normal_7 * float3(0.00499999988824129) , kernelContext_56);


    float _S375 = _S374.w;

#line 1201
    if(_S375 <= 0.0)
    {
        return 1.0;
    }
    float3 _S376 = _S374.xyz / float3(_S375) ;
    float _S377 = _S376.x * 0.5 + 0.5;

#line 1206
    float _S378 = 0.5 - _S376.y * 0.5;

#line 1206
    float2 _S379 = float2(_S377, _S378);
    if(_S377 < 0.0)
    {

#line 1207
        _S372 = true;

#line 1207
    }
    else
    {

#line 1207
        _S372 = _S377 > 1.0;

#line 1207
    }

#line 1207
    if(_S372)
    {

#line 1207
        _S372 = true;

#line 1207
    }
    else
    {

#line 1207
        _S372 = _S378 < 0.0;

#line 1207
    }

#line 1207
    if(_S372)
    {

#line 1207
        _S372 = true;

#line 1207
    }
    else
    {

#line 1207
        _S372 = _S378 > 1.0;

#line 1207
    }

#line 1207
    if(_S372)
    {
        return 1.0;
    }
    float _S380 = 1.0 / float(max(kernelContext_56->cyFrameView_0->frame_0->shadowControl_0.z, 1U));
    float _S381 = _S376.z + 0.00050000002374873;
    if(((kernelContext_56->cyFrameView_0->frame_0->softShadowControl_0.x) & 1U) != 0U)
    {

#line 1213
        float _S382 = softShadowVisibility_0(_S379, _S381, fragmentCentre_2, kernelContext_56);

        return _S382;
    }

#line 1215
    int y_6 = int(-1);

#line 1215
    float visible_5 = 0.0;


    for(;;)
    {

#line 1218
        if(y_6 <= int(1))
        {
        }
        else
        {

#line 1218
            break;
        }

#line 1218
        int x_8 = int(-1);

        for(;;)
        {

#line 1220
            if(x_8 <= int(1))
            {
            }
            else
            {

#line 1220
                break;
            }

#line 1220
            float4 _S383 = cyMaterialSampleTextureLevel_0(kernelContext_56->cyFrameView_0->frame_0->shadowControl_0.x, _S379 + float2(float(x_8), float(y_6)) * float2(_S380) , 0.0, kernelContext_56);

#line 1220
            float _S384;



            if(_S381 >= (_S383.x))
            {

#line 1224
                _S384 = 1.0;

#line 1224
            }
            else
            {

#line 1224
                _S384 = 0.0;

#line 1224
            }

#line 1224
            float visible_6 = visible_5 + _S384;

#line 1220
            x_8 = x_8 + int(1);

#line 1220
            visible_5 = visible_6;

#line 1220
        }

#line 1218
        y_6 = y_6 + int(1);

#line 1218
    }

#line 1227
    return visible_5 / 9.0;
}


#line 821
float contactShadowVisibility_0(float2 fragmentCentre_3, KernelContext_0 thread* kernelContext_57)
{

#line 821
    bool _S385;

    if(((kernelContext_57->cyFrameView_0->frame_0->softShadowControl_0.x) & 2U) == 0U)
    {

#line 823
        _S385 = true;

#line 823
    }
    else
    {

#line 823
        _S385 = (kernelContext_57->cyFrameView_0->frame_0->softShadowControl_0.y) == 4294967295U;

#line 823
    }

#line 823
    if(_S385)
    {

        return 1.0;
    }

#line 826
    float4 _S386 = cyMaterialSampleTextureLevel_0(kernelContext_57->cyFrameView_0->frame_0->softShadowControl_0.y, fragmentCentre_3 * kernelContext_57->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_57);


    return _S386.x;
}


#line 1572
float frameContactVisibility_0(uint instanceFlags_2, float2 fragmentCentre_4, KernelContext_0 thread* kernelContext_58)
{

#line 1572
    bool _S387;

    if((instanceFlags_2 & 256U) != 0U)
    {

#line 1574
        _S387 = ((kernelContext_58->cyFrameView_0->frame_0->viewmodelControl_0.x) & 1U) == 0U;

#line 1574
    }
    else
    {

#line 1574
        _S387 = false;

#line 1574
    }

#line 1574
    if(_S387)
    {

        return 1.0;
    }

#line 1577
    float _S388 = contactShadowVisibility_0(fragmentCentre_4, kernelContext_58);

    return _S388;
}


#line 1439
float bakedLightFactor_0(uint index_12, float4 mask_1, KernelContext_0 thread* kernelContext_59)
{

#line 1439
    bool _S389;

    if(index_12 < 128U)
    {

#line 1441
        _S389 = (((kernelContext_59->cyFrameView_0->frame_0->lightmapDirectLights_0[index_12 >> 5U]) >> (index_12 & 31U)) & 1U) != 0U;

#line 1441
    }
    else
    {

#line 1441
        _S389 = false;

#line 1441
    }

#line 1441
    if(_S389)
    {
        return 0.0;
    }

#line 1443
    uint channel_0 = 0U;

    for(;;)
    {

#line 1445
        if(channel_0 < 4U)
        {
        }
        else
        {

#line 1445
            break;
        }
        if((kernelContext_59->cyFrameView_0->frame_0->lightmapShadowLights_0[channel_0]) == index_12)
        {
            return mask_1[channel_0];
        }

#line 1445
        channel_0 = channel_0 + 1U;

#line 1445
    }

#line 1452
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
    float _S390 = roughness_2 * roughness_2;
    float _S391 = _S390 * _S390;
    float _S392 = normalDotHalf_0 * normalDotHalf_0 * (_S391 - 1.0) + 1.0;
    return _S391 / max(3.14159274101257324 * _S392 * _S392, 1.00000001168609742e-07);
}


float visibilitySmithGgxCorrelated_0(float normalDotView_0, float normalDotLight_0, float roughness_3)
{

    float _S393 = roughness_3 * roughness_3;
    float _S394 = _S393 * _S393;
    float _S395 = 1.0 - _S394;



    return 0.5 / max(normalDotLight_0 * sqrt(normalDotView_0 * normalDotView_0 * _S395 + _S394) + normalDotView_0 * sqrt(normalDotLight_0 * normalDotLight_0 * _S395 + _S394), 1.00000001168609742e-07);
}

float3 fresnelSchlick_0(float3 f0_0, float viewDotHalf_0)
{

    return f0_0 + (float3(1.0)  - f0_0) * float3(pow(saturate(1.0 - viewDotHalf_0), 5.0)) ;
}


#line 45
float3 specularGgx_0(float3 normal_8, float3 view_0, float3 light_1, float roughness_4, float3 f0_1)
{
    float3 _S396 = normalize(view_0 + light_1);

#line 56
    return float3((distributionGgx_0(saturate(dot(normal_8, _S396)), roughness_4) * visibilitySmithGgxCorrelated_0(saturate(dot(normal_8, view_0)) + 0.00000999999974738, saturate(dot(normal_8, light_1)), roughness_4)))  * fresnelSchlick_0(f0_1, saturate(dot(view_0, _S396)));
}


#line 108 "src/rendering/shaders/cy/material.slang"
float3 shadeSurfaceWithLight_0(const Surface_0 thread* surface_5, float3 worldNormal_0, float3 viewDirection_0, const LightSample_0 thread* sample_0)
{

#line 109
    float3 _S397 = sample_0->direction_1;

    float _S398 = saturate(dot(worldNormal_0, sample_0->direction_1));
    if(_S398 <= 0.0)
    {
        return float3(0.0) ;
    }

#line 120
    return (diffuseLambert_0(surface_5->albedo_1 * float3((1.0 - surface_5->metallic_1)) ) + specularGgx_0(worldNormal_0, viewDirection_0, _S397, surface_5->roughness_1, computeF0_0(surface_5->albedo_1, surface_5->metallic_1))) * sample_0->illuminance_0 * float3(_S398) ;
}


#line 1583 "src/rendering/shaders/cy/frame.slang"
float3 directionalContribution_0(uint global_0, const Surface_0 thread* surface_6, float3 relativePosition_16, float3 normal_9, float3 viewDir_0, float2 fragmentCentre_5, uint instanceFlags_3, const CyBakedLights_0 thread* baked_1, KernelContext_0 thread* kernelContext_60)
{
    thread Light_0 _S399 = kernelContext_60->cyFrameView_0->lights_0[global_0];

#line 1585
    LightSample_0 _S400 = evaluateLight_0(&_S399, relativePosition_16);

#line 1585
    bool _S401;

#line 1591
    if(global_0 == (kernelContext_60->cyFrameView_0->frame_0->shadowControl_0.y))
    {

#line 1591
        _S401 = (instanceFlags_3 & 8U) != 0U;

#line 1591
    }
    else
    {

#line 1591
        _S401 = false;

#line 1591
    }

#line 1591
    float visibility_0;
    if(_S401)
    {

#line 1592
        float _S402 = directionalShadowVisibility_0(relativePosition_16, normal_9, fragmentCentre_5, kernelContext_60);

#line 1592
        float _S403 = frameContactVisibility_0(instanceFlags_3, fragmentCentre_5, kernelContext_60);

#line 1592
        visibility_0 = min(_S402, _S403);

#line 1592
    }
    else
    {

#line 1592
        visibility_0 = 1.0;

#line 1592
    }

#line 1599
    if(baked_1->active_0)
    {

#line 1599
        float _S404 = bakedLightFactor_0(global_0, baked_1->mask_0, kernelContext_60);

#line 1599
        visibility_0 = min(visibility_0, _S404);

#line 1599
    }

#line 1599
    thread LightSample_0 _S405 = _S400;

#line 1599
    float3 _S406 = shadeSurfaceWithLight_0(surface_6, normal_9, viewDir_0, &_S405);



    return _S406 * float3(visibility_0) ;
}


#line 1611
struct LocalLightWalk_0
{
    uint count_4;
    uint offset_1;
    bool clustered_0;
    bool stochastic_0;
    uint selected_0;
    float weight_3;
};


#line 1646
LocalLightWalk_0 localLightWalk_0(float3 relativePosition_17, float2 clusterPixel_0, float2 fragmentCentre_6, KernelContext_0 thread* kernelContext_61)
{
    thread LocalLightWalk_0 walk_0;
    (&walk_0)->count_4 = kernelContext_61->cyFrameView_0->frame_0->counts_0.x;
    (&walk_0)->offset_1 = 0U;
    (&walk_0)->clustered_0 = false;
    (&walk_0)->stochastic_0 = false;
    (&walk_0)->selected_0 = 0U;
    (&walk_0)->weight_3 = 0.0;

#line 1654
    bool _S407;


    if(((kernelContext_61->cyFrameView_0->frame_0->lightingControl_0.w) & 1U) != 0U)
    {

#line 1657
        float4 _S408 = cyMaterialSampleTextureLevel_0(kernelContext_61->cyFrameView_0->frame_0->lightingControl_0.z, fragmentCentre_6 * kernelContext_61->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_61);



        (&walk_0)->stochastic_0 = true;
        (&walk_0)->weight_3 = _S408.y;
        float _S409 = _S408.x;

#line 1663
        if(_S409 >= 0.0)
        {

#line 1663
            _S407 = ((&walk_0)->weight_3) > 0.0;

#line 1663
        }
        else
        {

#line 1663
            _S407 = false;

#line 1663
        }

#line 1663
        if(_S407)
        {

#line 1663
            _S407 = _S409 < float((&walk_0)->count_4);

#line 1663
        }
        else
        {

#line 1663
            _S407 = false;

#line 1663
        }

#line 1663
        uint _S410;
        if(_S407)
        {

#line 1664
            _S410 = uint(_S409);

#line 1664
        }
        else
        {

#line 1664
            _S410 = 0U;

#line 1664
        }

#line 1664
        (&walk_0)->selected_0 = _S410;
        if(_S407)
        {

#line 1665
            _S410 = 1U;

#line 1665
        }
        else
        {

#line 1665
            _S410 = 0U;

#line 1665
        }

#line 1665
        (&walk_0)->count_4 = _S410;
        return walk_0;
    }
    if((kernelContext_61->cyFrameView_0->frame_0->counts_0.w) == 0U)
    {

#line 1668
        _S407 = true;

#line 1668
    }
    else
    {

#line 1668
        _S407 = ((&kernelContext_61->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) == 0U;

#line 1668
    }

#line 1668
    if(_S407)
    {

#line 1668
        _S407 = true;

#line 1668
    }
    else
    {

#line 1668
        _S407 = (clusterPixel_0.x) < 0.0;

#line 1668
    }

#line 1668
    if(_S407)
    {
        return walk_0;
    }
    uint2 _S411 = uint2(kernelContext_61->cyFrameView_0->frame_0->extentAndInverse_0.xy);
    uint2 _S412 = uint2(clusterPixel_0);

#line 1673
    float _S413 = viewDepthOf_0(relativePosition_17, kernelContext_61);

#line 1673
    uint3 _S414 = clusterCoordOf_1(&kernelContext_61->cyFrameView_0->frame_0->clusterGrid_0, _S412, _S411, _S413);

#line 1673
    uint _S415 = clusterIndexOf_1(&kernelContext_61->cyFrameView_0->frame_0->clusterGrid_0, _S414);

#line 1678
    uint2 _S416 = kernelContext_61->cyFrameView_0->clusterHeaders_0[_S415 * kernelContext_61->cyFrameView_0->frame_0->counts_0.z];
    (&walk_0)->clustered_0 = true;
    (&walk_0)->offset_1 = _S416.x;
    (&walk_0)->count_4 = _S416.y;
    return walk_0;
}

uint localLightIndex_0(const LocalLightWalk_0 thread* walk_1, uint slot_6, KernelContext_0 thread* kernelContext_62)
{
    if(walk_1->stochastic_0)
    {
        return walk_1->selected_0;
    }

#line 1689
    uint _S417;

    if(walk_1->clustered_0)
    {

#line 1691
        _S417 = kernelContext_62->cyFrameView_0->clusterIndices_0[walk_1->offset_1 + slot_6];

#line 1691
    }
    else
    {

#line 1691
        _S417 = slot_6;

#line 1691
    }

#line 1691
    return _S417;
}


#line 114 "src/rendering/shaders/cy/light.slang"
bool isAreaLight_0(uint kind_1)
{
    uint _S418 = kind_1 & 255U;

#line 116
    bool _S419;
    if(_S418 >= 4U)
    {

#line 117
        _S419 = _S418 <= 7U;

#line 117
    }
    else
    {

#line 117
        _S419 = false;

#line 117
    }

#line 117
    return _S419;
}


#line 1480 "src/rendering/shaders/cy/frame.slang"
float4 frameLtcTexel_0(uint x_9, uint y_7, KernelContext_0 thread* kernelContext_63)
{

#line 1480
    float4 _S420 = cyMaterialSampleTextureLevel_0(kernelContext_63->cyFrameView_0->frame_0->lightingControl_0.x, float2((float(x_9) + 0.5) / 24.0, (float(y_7) + 0.5) / 48.0), 0.0, kernelContext_63);



    return _S420;
}


#line 144 "src/rendering/shaders/cy/light.slang"
struct AreaLtc_0
{
    float4 transform_0;
    float magnitude_0;
};


#line 1488 "src/rendering/shaders/cy/frame.slang"
AreaLtc_0 frameAreaLtc_0(float roughness_5, float cosTheta_0, KernelContext_0 thread* kernelContext_64)
{



    float _S421 = clamp(sqrt(saturate(roughness_5)) * 24.0 - 0.5, 0.0, 23.0);
    float _S422 = clamp(sqrt(saturate(1.0 - cosTheta_0)) * 24.0 - 0.5, 0.0, 23.0);
    uint _S423 = uint(_S421);
    uint _S424 = uint(_S422);
    uint _S425 = min(_S423 + 1U, 23U);
    uint _S426 = min(_S424 + 1U, 23U);
    float _S427 = _S421 - float(_S423);
    float _S428 = _S422 - float(_S424);

#line 1500
    float4 _S429 = frameLtcTexel_0(_S423, _S424, kernelContext_64);

#line 1500
    float4 _S430 = frameLtcTexel_0(_S425, _S424, kernelContext_64);
    float4 _S431 = float4(_S427) ;

#line 1501
    float4 _S432 = mix(_S429, _S430, _S431);

#line 1501
    float4 _S433 = frameLtcTexel_0(_S423, _S426, kernelContext_64);

#line 1501
    float4 _S434 = frameLtcTexel_0(_S425, _S426, kernelContext_64);
    float4 _S435 = mix(_S433, _S434, _S431);
    uint _S436 = _S424 + 24U;

#line 1503
    float4 _S437 = frameLtcTexel_0(_S423, _S436, kernelContext_64);

#line 1503
    float4 _S438 = frameLtcTexel_0(_S425, _S436, kernelContext_64);

#line 1503
    float4 _S439 = mix(_S437, _S438, _S431);

    uint _S440 = _S426 + 24U;

#line 1505
    float4 _S441 = frameLtcTexel_0(_S423, _S440, kernelContext_64);

#line 1505
    float4 _S442 = frameLtcTexel_0(_S425, _S440, kernelContext_64);
    float4 _S443 = float4(_S428) ;

#line 1506
    float4 _S444 = mix(_S439, mix(_S441, _S442, _S431), _S443);
    thread AreaLtc_0 entry_0;
    (&entry_0)->transform_0 = mix(_S432, _S435, _S443);
    (&entry_0)->magnitude_0 = _S444.x;
    return entry_0;
}


#line 362 "src/rendering/shaders/cy/light.slang"
float areaLightWindow_0(const Light_0 thread* light_2, float3 surfaceRelativeToCamera_1)
{
)cy_msl",
    R"cy_msl(    float3 _S445 = light_2->positionRelativeToCamera_0 - surfaceRelativeToCamera_1;
    float _S446 = dot(_S445, _S445) / max(light_2->range_0 * light_2->range_0, 9.99999997475242708e-07);
    float _S447 = saturate(1.0 - _S446 * _S446);
    return _S447 * _S447;
}


#line 161
float3 unitOr_0(float3 value_1, float3 fallback_1)
{
    float _S448 = dot(value_1, value_1);

#line 163
    float3 _S449;
    if(_S448 > 9.99999968265522539e-21)
    {

#line 164
        _S449 = value_1 * float3(rsqrt(_S448)) ;

#line 164
    }
    else
    {

#line 164
        _S449 = fallback_1;

#line 164
    }

#line 164
    return _S449;
}


#line 120
float signNotZero_0(float value_2)
{

#line 120
    float _S450;

    if(value_2 >= 0.0)
    {

#line 122
        _S450 = 1.0;

#line 122
    }
    else
    {

#line 122
        _S450 = -1.0;

#line 122
    }

#line 122
    return _S450;
}


float3 decodeAreaTangent_0(uint word_0)
{
    float _S451 = max(float(int(word_0 << 16U) >> 16U) / 32767.0, -1.0);
    float _S452 = max(float(int(word_0) >> 16U) / 32767.0, -1.0);
    float _S453 = 1.0 - abs(_S451) - abs(_S452);

#line 130
    thread float3 unit_0 = float3(_S451, _S452, _S453);
    if(_S453 < 0.0)
    {

        float _S454 = (1.0 - abs(unit_0.x)) * signNotZero_0(unit_0.y);
        unit_0.x = (1.0 - abs(unit_0.y)) * signNotZero_0(unit_0.x);
        unit_0.y = _S454;

#line 131
    }

#line 138
    float _S455 = dot(unit_0, unit_0);

#line 138
    float3 _S456;
    if(_S455 > 0.0)
    {

#line 139
        _S456 = unit_0 * float3(rsqrt(_S455)) ;

#line 139
    }
    else
    {

#line 139
        _S456 = float3(1.0, 0.0, 0.0);

#line 139
    }

#line 139
    return _S456;
}


#line 168
float3 facingPerpendicular_0(float3 axis_0, float3 towards_0)
{

#line 168
    float3 _S457;

    if((abs(axis_0.y)) < 0.99000000953674316)
    {

#line 170
        _S457 = float3(0.0, 1.0, 0.0);

#line 170
    }
    else
    {

#line 170
        _S457 = float3(1.0, 0.0, 0.0);

#line 170
    }
    return unitOr_0(cross(axis_0, towards_0), normalize(cross(axis_0, _S457)));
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

    uint _S458 = (light_3->kind_0) & 255U;
    float3 _S459 = light_3->positionRelativeToCamera_0 - surfaceRelativeToCamera_2;
    float3 _S460 = unitOr_0(light_3->direction_0, float3(0.0, -1.0, 0.0));


    float extentX_0 = light_3->spotScaleBias_0.x;
    float extentY_0 = light_3->spotScaleBias_0.y;
    bool _S461 = ((light_3->kind_0) & 256U) == 0U;

#line 185
    bool singleSided_0;
    if(_S458 == 4U)
    {

#line 186
        singleSided_0 = true;

#line 186
    }
    else
    {

#line 186
        singleSided_0 = _S458 == 5U;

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
        float3 _S462 = decodeAreaTangent_0(light_3->shapeWord_0);
        float3 axisX_1 = unitOr_0(_S462 - _S460 * float3(dot(_S462, _S460)) , facingPerpendicular_0(_S460, _S459));
        float3 _S463 = cross(_S460, axisX_1);
        if(_S458 == 5U)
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
        axisY_0 = _S463;

#line 191
        singleSided_0 = _S461;

#line 186
    }
    else
    {

#line 197
        if(_S458 == 7U)
        {

#line 197
            axisX_0 = facingPerpendicular_0(_S460, _S459);

#line 197
            axisY_0 = _S460;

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

            float3 _S464 = float3(0.0, 0.0, 1.0);

#line 212
            float3 _S465 = unitOr_0(_S459, _S464);
            float3 axisX_2 = unitOr_0(cross(_S464, _S465), float3(1.0, 0.0, 0.0));
            float3 _S466 = cross(_S465, axisX_2);

#line 214
            axisX_0 = axisX_2;

#line 214
            axisY_0 = _S466;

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
    float3 _S467 = axisX_0 * float3(extentX_1) ;

#line 218
    float3 _S468 = _S459 - _S467;

#line 218
    float3 _S469 = axisY_0 * float3(extentY_1) ;

#line 218
    (&quad_0)->corner0_0 = _S468 - _S469;
    float3 _S470 = _S459 + _S467;

#line 219
    (&quad_0)->corner1_0 = _S470 - _S469;
    (&quad_0)->corner2_0 = _S470 + _S469;
    (&quad_0)->corner3_0 = _S468 + _S469;


    if(!singleSided_0)
    {

#line 224
        singleSided_0 = true;

#line 224
    }
    else
    {

#line 224
        singleSided_0 = (dot(cross(axisX_0, axisY_0), _S459)) <= 0.0;

#line 224
    }

#line 224
    (&quad_0)->lit_2 = singleSided_0;
    return quad_0;
}


float3 edgeVector_0(float3 a_2, float3 b_2)
{

    float _S471 = acos(clamp(dot(a_2, b_2), -1.0, 1.0));
    float3 _S472 = cross(a_2, b_2);
    float _S473 = length(_S472);

#line 234
    float _S474;
    if(_S473 > 9.99999997475242708e-07)
    {

#line 235
        _S474 = _S471 / _S473;

#line 235
    }
    else
    {

#line 235
        _S474 = 1.0;

#line 235
    }
    return _S472 * float3(_S474) ;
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
    float3 _S475 = float3(0.0, 0.0, 1.0);

#line 253
    (&result_5)->direction_2 = _S475;
    array<float3, int(4)> _S476 = { unitOr_0(c0_0, _S475), unitOr_0(c1_0, _S475), unitOr_0(c2_0, _S475), unitOr_0(c3_0, _S475) };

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
        uint _S477 = index_13;


        uint _S478 = index_13 + 1U;

#line 261
        uint _S479 = _S478 % 4U;
        float _S480 = _S476[index_13].z;

#line 262
        bool _S481 = _S480 > 0.0;
        float _S482 = _S476[_S479].z;

#line 263
        bool _S483 = _S482 > 0.0;

#line 263
        uint written_1;
        if(_S481)
        {
            clipped_0[written_0] = _S476[_S477];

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
        if(_S481 != _S483)
        {

            clipped_0[written_1] = _S476[_S477] + (_S476[_S479] - _S476[_S477]) * float3((_S480 / (_S480 - _S482))) ;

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
        index_13 = _S478;

#line 258
    }

#line 276
    if(written_0 < 3U)
    {
        return result_5;
    }
    float3 _S484 = float3(0.0) ;

#line 280
    index_13 = 0U;

#line 280
    float3 sum_2 = _S484;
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
        float3 _S485 = unitOr_0(clipped_0[index_13], _S475);
        uint _S486 = index_13 + 1U;

#line 284
        uint _S487 = _S486 % written_0;
        float3 sum_3 = sum_2 + edgeVector_0(_S485, unitOr_0(clipped_0[_S487], _S475));

#line 281
        index_13 = _S486;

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
    (&result_5)->direction_2 = unitOr_0(sum_2, _S475);
    return result_5;
}


float cosinePolygonIntegral_0(float3 c0_1, float3 c1_1, float3 c2_1, float3 c3_1)
{
    PolygonIntegral_0 _S488 = cosinePolygonVector_0(c0_1, c1_1, c2_1, c3_1);

#line 299
    return _S488.integral_0;
}


float areaFormFactor_0(const AreaQuad_0 thread* quad_1, float3 normal_10)
{
    if(!quad_1->lit_2)
    {
        return 0.0;
    }

#line 307
    float3 _S489;

    if((abs(normal_10.z)) < 0.99900001287460327)
    {

#line 309
        _S489 = float3(0.0, 0.0, 1.0);

#line 309
    }
    else
    {

#line 309
        _S489 = float3(1.0, 0.0, 0.0);

#line 309
    }
    float3 _S490 = unitOr_0(cross(_S489, normal_10), float3(1.0, 0.0, 0.0));
    float3 _S491 = cross(normal_10, _S490);
    float _S492 = cosinePolygonIntegral_0(float3(dot(quad_1->corner0_0, _S490), dot(quad_1->corner0_0, _S491), dot(quad_1->corner0_0, normal_10)), float3(dot(quad_1->corner1_0, _S490), dot(quad_1->corner1_0, _S491), dot(quad_1->corner1_0, normal_10)), float3(dot(quad_1->corner2_0, _S490), dot(quad_1->corner2_0, _S491), dot(quad_1->corner2_0, normal_10)), float3(dot(quad_1->corner3_0, _S490), dot(quad_1->corner3_0, _S491), dot(quad_1->corner3_0, normal_10)));

#line 312
    return _S492;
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

    float3 _S493 = unitOr_0(view_1 - normal_11 * float3(clamp(dot(normal_11, view_1), 0.00100000004749745, 1.0)) , float3(1.0, 0.0, 0.0));
    float3 _S494 = cross(normal_11, _S493);

#line 333
    float4 _S495 = ltc_0->transform_0;

    thread array<float3, int(4)> local_0;
    array<float3, int(4)> _S496 = { quad_2->corner0_0, quad_2->corner1_0, quad_2->corner2_0, quad_2->corner3_0 };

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

        float _S497 = dot(_S496[index_14], _S493);

#line 340
        float _S498 = dot(_S496[index_14], normal_11);

        local_0[index_14] = float3(_S495.x * _S497 + _S495.y * _S498, _S495.z * dot(_S496[index_14], _S494), _S495.w * _S497 + _S498);

#line 337
        index_14 = index_14 + 1U;

#line 337
    }

#line 345
    PolygonIntegral_0 _S499 = cosinePolygonVector_0(local_0[int(0)], local_0[int(1)], local_0[int(2)], local_0[int(3)]);


    float _S500 = _S495.x;

#line 348
    float _S501 = _S495.y;

#line 348
    float _S502 = _S495.w;

#line 348
    float _S503 = _S500 - _S501 * _S502;

#line 348
    bool _S504;
    if((abs(_S503)) >= 9.99999993922529029e-09)
    {

#line 349
        _S504 = (abs(_S495.z)) >= 9.99999993922529029e-09;

#line 349
    }
    else
    {

#line 349
        _S504 = false;

#line 349
    }

#line 349
    float3 gathered_0;

#line 349
    if(_S504)
    {
        float _S505 = _S499.direction_2.x;

#line 351
        float _S506 = _S499.direction_2.z;

#line 351
        gathered_0 = unitOr_0(float3((_S505 - _S501 * _S506) / _S503, _S499.direction_2.y / _S495.z, (_S500 * _S506 - _S502 * _S505) / _S503), _S499.direction_2);

#line 349
    }
    else
    {

#line 349
        gathered_0 = _S499.direction_2;

#line 349
    }

#line 355
    (&result_6)->integral_0 = _S499.integral_0;
    (&result_6)->direction_2 = unitOr_0(_S493 * float3(gathered_0.x)  + _S494 * float3(gathered_0.y)  + normal_11 * float3(gathered_0.z) , normal_11);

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
    float3 _S507 = float3(0.0) ;

#line 383
    (&result_7)->diffuse_0 = _S507;
    (&result_7)->specular_0 = _S507;

#line 384
    float _S508 = areaLightWindow_0(light_4, surfaceRelativeToCamera_3);

    if(_S508 <= 0.0)
    {
        return result_7;
    }

#line 388
    AreaQuad_0 _S509 = areaLightQuad_0(light_4, surfaceRelativeToCamera_3);


    float3 _S510 = light_4->color_0 * float3((light_4->intensity_0 * _S508)) ;
    float3 _S511 = albedo_4 * float3((1.0 - metallic_3))  * _S510;

#line 392
    thread AreaQuad_0 _S512 = _S509;

#line 392
    float _S513 = areaFormFactor_0(&_S512, normal_12);

#line 392
    (&result_7)->diffuse_0 = _S511 * float3(_S513) ;
    if(!hasLtc_0)
    {
        return result_7;
    }

#line 395
    thread AreaQuad_0 _S514 = _S509;

#line 395
    PolygonIntegral_0 _S515 = areaSpecularIntegral_0(&_S514, normal_12, view_2, ltc_1);

#line 402
    float3 _S516 = mix(float3(0.03999999910593033) , albedo_4, float3(metallic_3) );

    (&result_7)->specular_0 = (_S516 + (float3(1.0)  - _S516) * float3(pow(1.0 - saturate(dot(view_2, unitOr_0(view_2 + _S515.direction_2, normal_12))), 5.0)) ) * _S510 * float3((_S515.integral_0 * ltc_1->magnitude_0)) ;
    return result_7;
}


#line 1514 "src/rendering/shaders/cy/frame.slang"
AreaShading_0 frameAreaShading_0(uint index_15, const Surface_0 thread* surface_7, float3 relativePosition_18, float3 normal_13, float3 viewDir_1, KernelContext_0 thread* kernelContext_65)
{

    bool _S517 = (kernelContext_65->cyFrameView_0->frame_0->lightingControl_0.x) != 4294967295U;
    thread AreaLtc_0 ltc_2;
    (&ltc_2)->transform_0 = float4(1.0, 0.0, 1.0, 0.0);
    (&ltc_2)->magnitude_0 = 1.0;
    if(_S517)
    {

#line 1521
        AreaLtc_0 _S518 = frameAreaLtc_0(surface_7->roughness_1, clamp(dot(normal_13, viewDir_1), 0.00100000004749745, 1.0), kernelContext_65);

        ltc_2 = _S518;

#line 1521
    }

#line 1521
    thread Light_0 _S519 = kernelContext_65->cyFrameView_0->lights_0[index_15];

#line 1521
    thread AreaLtc_0 _S520 = ltc_2;

#line 1521
    AreaShading_0 _S521 = shadeAreaLight_0(&_S519, relativePosition_18, normal_13, viewDir_1, surface_7->albedo_1, surface_7->roughness_1, surface_7->metallic_1, _S517, &_S520);



    return _S521;
}


#line 21 "src/rendering/shaders/cy/spot_shadow_bias.slang"
float slopeSine_0(float3 plane_1, float3 towards_1)
{
    float _S522 = dot(plane_1, towards_1);
    return sqrt(saturate(1.0 - _S522 * _S522));
}



float3 cySpotShadowOffset_0(float3 plane_2, float3 normal_14, float3 towards_2, float reach_0)
{
    float _S523 = dot(plane_2, normal_14);

#line 31
    float _S524;
    if((abs(_S523)) > 0.5)
    {

#line 32
        _S524 = _S523;

#line 32
    }
    else
    {

#line 32
        _S524 = dot(plane_2, towards_2);

#line 32
    }
    bool _S525 = _S524 < 0.0;

#line 33
    float3 _S526;

#line 33
    if(_S525)
    {

#line 33
        _S526 = - plane_2;

#line 33
    }
    else
    {

#line 33
        _S526 = plane_2;

#line 33
    }
    if(_S525)
    {

#line 34
        _S524 = - _S523;

#line 34
    }
    else
    {

#line 34
        _S524 = _S523;

#line 34
    }
    float _S527 = reach_0 * slopeSine_0(plane_2, towards_2);
    float _S528 = reach_0 * slopeSine_0(normal_14, towards_2);
    float _S529 = 1.0 - _S524 * _S524;
    if(_S529 < 0.00100000004749745)
    {
        return _S526 * float3(max(_S527, _S528)) ;
    }

    float _S530 = _S527 - _S524 * _S528;
    float _S531 = _S528 - _S524 * _S527;
    if(_S531 <= 0.0)
    {
        return _S526 * float3(_S527) ;
    }
    if(_S530 <= 0.0)
    {
        return normal_14 * float3(_S528) ;
    }
    return (_S526 * float3(_S530)  + normal_14 * float3(_S531) ) / float3(_S529) ;
}


)cy_msl",
    R"cy_msl(#line 876 "src/rendering/shaders/cy/frame.slang"
float2 softMapLean_0(float3 plane_3, float3 from_0, float depth_5, float3 across_0, float3 down_0, float side_5)
{

    float _S532 = dot(plane_3, from_0);
    float _S533 = 2.0 * depth_5;

#line 880
    float _S534;

#line 880
    if((abs(_S532)) < 0.00009999999747379)
    {

#line 880
        _S534 = 0.00009999999747379;

#line 880
    }
    else
    {

#line 880
        _S534 = _S532;

#line 880
    }
    return float2(dot(plane_3, across_0), dot(plane_3, down_0)) * float2((_S533 / (side_5 * _S534))) ;
}


#line 1260
float spotShadowDepth_0(uint map_11, int2 texel_7, KernelContext_0 thread* kernelContext_66)
{

#line 1260
    float4 _S535 = cyMaterialLoadTexture_0(kernelContext_66->cyFrameView_0->frame_0->spotShadowControl_0.x, uint2(int2(int(map_11 % 4U), int(map_11 / 4U)) * int2(int(512))  + clamp(texel_7, int2(int(0), int(0)), int2(int(511), int(511)))), kernelContext_66);

#line 1266
    return _S535.x;
}


#line 1280
float spotShadowVisibility_0(uint map_12, float3 relativePosition_19, const CySpotReceiver_0 thread* receiver_7, float3 towards_3, float3 lamp_0, KernelContext_0 thread* kernelContext_67)
{

#line 1281
    bool _S536;

    if(map_12 >= (min(kernelContext_67->cyFrameView_0->frame_0->spotShadowControl_0.y, 8U)))
    {

#line 1283
        _S536 = true;

#line 1283
    }
    else
    {

#line 1283
        _S536 = (kernelContext_67->cyFrameView_0->frame_0->spotShadowControl_0.x) == 4294967295U;

#line 1283
    }

#line 1283
    if(_S536)
    {

        return 1.0;
    }
    uint _S537 = map_12 * 4U;
    float4 _S538 = kernelContext_67->cyFrameView_0->frame_0->spotShadowToClip_0[_S537];
    float4 _S539 = kernelContext_67->cyFrameView_0->frame_0->spotShadowToClip_0[_S537 + 1U];
    float4 _S540 = kernelContext_67->cyFrameView_0->frame_0->spotShadowToClip_0[_S537 + 2U];
    float4 _S541 = kernelContext_67->cyFrameView_0->frame_0->spotShadowToClip_0[_S537 + 3U];
    float _S542 = dot(kernelContext_67->cyFrameView_0->frame_0->spotShadowToClip_0[_S537 + 3U], float4(relativePosition_19, 1.0));
    if(_S542 <= 0.0)
    {
        return 1.0;
    }


    float3 _S543 = _S538.xyz;

#line 1300
    float _S544 = max(dot(_S543, _S543), 9.999999960041972e-13);

#line 1300
    float _S545 = 2.0 * _S542 * rsqrt(_S544) / 512.0;

#line 1300
    float3 _S546 = receiver_7->plane_0;

    float4 _S547 = float4(relativePosition_19 + (cySpotShadowOffset_0(receiver_7->plane_0, receiver_7->normal_4, towards_3, 2.0) + towards_3 * float3(0.5) ) * float3(_S545) , 1.0);
    float _S548 = dot(_S538, _S547);

#line 1303
    float _S549 = dot(_S539, _S547);

#line 1303
    float _S550 = dot(_S540, _S547);

#line 1303
    float _S551 = dot(_S541, _S547);
    if(_S551 <= 0.0)
    {
        return 1.0;
    }
    float3 _S552 = float3(_S548, _S549, _S550) / float3(_S551) ;
    float _S553 = _S552.x;

#line 1309
    if((abs(_S553)) > 1.0)
    {

#line 1309
        _S536 = true;

#line 1309
    }
    else
    {

#line 1309
        _S536 = (abs(_S552.y)) > 1.0;

#line 1309
    }

#line 1309
    if(_S536)
    {
        return 1.0;
    }
    float2 _S554 = float2(_S553 * 0.5 + 0.5, 0.5 - _S552.y * 0.5) * float2(512.0)  - float2(0.5) ;
    uint _S555 = map_12 % 4U;

#line 1314
    float _S556 = kernelContext_67->cyFrameView_0->frame_0->spotShadowSizes_0[map_12 / 4U][_S555];
    if((kernelContext_67->cyFrameView_0->frame_0->spotShadowSizes_0[map_12 / 4U][_S555]) > 0.0)
    {

        float3 _S557 = _S541.xyz;
        float _S558 = _S552.z;

#line 1319
        float _S559 = max(_S558 - dot(_S540.xyz, _S557) / max(dot(_S557, _S557), 9.999999960041972e-13), 9.99999971718068537e-10);
        thread CySoftMap_0 soft_1;
        (&soft_1)->slot_2 = kernelContext_67->cyFrameView_0->frame_0->spotShadowControl_0.x;
        (&soft_1)->blocks_0 = kernelContext_67->cyFrameView_0->frame_0->spotShadowControl_0.z;
        (&soft_1)->corner_0 = int2(int(_S555), int(map_12 / 4U)) * int2(int(512)) ;

        (&soft_1)->side_0 = int(512);
        (&soft_1)->at_0 = _S554;
        (&soft_1)->reference_0 = _S558;
        (&soft_1)->step_0 = _S559 * _S545 / _S542;
        (&soft_1)->slope_0 = 0.5 * _S556 / (_S545 * _S559);
        (&soft_1)->widest_0 = 16.0;

#line 1330
        float3 _S560 = float3(_S544) ;


        (&soft_1)->lean_0 = softMapLean_0(_S546, relativePosition_19 - lamp_0, _S559 * _S542, _S543 / _S560, - _S539.xyz / _S560, 512.0);

#line 1333
        thread CySoftMap_0 _S561 = soft_1;

#line 1333
        float _S562 = softMapVisibility_0(&_S561, kernelContext_67);

        return _S562;
    }
    float2 _S563 = floor(_S554);
    float2 _S564 = _S554 - _S563;

    float _S565 = _S564.x;

#line 1340
    float4 _S566 = float4(3.0) ;

#line 1340
    float4 _S567 = float4(1.0 - _S565, 1.0, 1.0, _S565) / _S566;
    float _S568 = _S564.y;

#line 1341
    float4 _S569 = float4(1.0 - _S568, 1.0, 1.0, _S568) / _S566;

#line 1341
    int y_8 = int(0);

#line 1341
    float visible_7 = 0.0;

    for(;;)
    {

#line 1343
        if(y_8 < int(4))
        {
        }
        else
        {

#line 1343
            break;
        }

#line 1343
        int x_10 = int(0);

        for(;;)
        {

#line 1345
            if(x_10 < int(4))
            {
            }
            else
            {

#line 1345
                break;
            }

#line 1345
            float _S570 = spotShadowDepth_0(map_12, int2(_S563) + int2(x_10 - int(1), y_8 - int(1)), kernelContext_67);

#line 1345
            float _S571;


            if((_S552.z) >= _S570)
            {

#line 1348
                _S571 = _S567[x_10] * _S569[y_8];

#line 1348
            }
            else
            {

#line 1348
                _S571 = 0.0;

#line 1348
            }

#line 1348
            float visible_8 = visible_7 + _S571;

#line 1345
            x_10 = x_10 + int(1);

#line 1345
            visible_7 = visible_8;

#line 1345
        }

#line 1343
        y_8 = y_8 + int(1);

#line 1343
    }

#line 1351
    return visible_7;
}


#line 1362
float4 cyLampFace_0(float3 from_1)
{
    float3 _S572 = abs(from_1);
    float _S573 = _S572.x;

#line 1365
    float _S574 = _S572.y;

#line 1365
    bool _S575;

#line 1365
    if(_S573 >= _S574)
    {

#line 1365
        _S575 = _S573 >= (_S572.z);

#line 1365
    }
    else
    {

#line 1365
        _S575 = false;

#line 1365
    }

#line 1365
    float4 _S576;

#line 1365
    if(_S575)
    {
        if((from_1.x) >= 0.0)
        {

#line 1367
            _S576 = float4(- from_1.z, from_1.y, _S573, 0.0);

#line 1367
        }
        else
        {

#line 1367
            _S576 = float4(from_1.z, from_1.y, _S573, 1.0);

#line 1367
        }

#line 1367
        return _S576;
    }

    float _S577 = _S572.z;

#line 1370
    if(_S574 >= _S577)
    {
        if((from_1.y) >= 0.0)
        {

#line 1372
            _S576 = float4(- from_1.x, from_1.z, _S574, 2.0);

#line 1372
        }
        else
        {

#line 1372
            _S576 = float4(from_1.x, from_1.z, _S574, 3.0);

#line 1372
        }

#line 1372
        return _S576;
    }

    if((from_1.z) >= 0.0)
    {

#line 1375
        _S576 = float4(from_1.x, from_1.y, _S577, 4.0);

#line 1375
    }
    else
    {

#line 1375
        _S576 = float4(- from_1.x, from_1.y, _S577, 5.0);

#line 1375
    }

#line 1375
    return _S576;
}


#line 885
float3 cyLampFacePlace_0(int face_0, float2 at_3, float along_0)
{
    switch(face_0)
    {
    case int(0):
        {

#line 889
            return float3(along_0, at_3.y, - at_3.x);
        }
    case int(1):
        {

#line 890
            return float3(- along_0, at_3.y, at_3.x);
        }
    case int(2):
        {

#line 891
            return float3(- at_3.x, along_0, at_3.y);
        }
    case int(3):
        {

#line 892
            return float3(at_3.x, - along_0, at_3.y);
        }
    case int(4):
        {

#line 893
            return float3(at_3.x, at_3.y, along_0);
        }
    default:
        {

#line 894
            return float3(- at_3.x, at_3.y, - along_0);
        }
    }

#line 894
}


#line 1380
float lampShadowVisibility_0(const Light_0 thread* lamp_1, float3 relativePosition_20, const CySpotReceiver_0 thread* receiver_8, float3 towards_4, KernelContext_0 thread* kernelContext_68)
{

#line 1381
    uint _S578 = lamp_1->shapeWord_0;

#line 1381
    bool _S579;

    if((lamp_1->shapeWord_0) >= (min(kernelContext_68->cyFrameView_0->frame_0->lampShadowControl_0.y, 32U)))
    {

#line 1383
        _S579 = true;

#line 1383
    }
    else
    {

#line 1383
        _S579 = (kernelContext_68->cyFrameView_0->frame_0->lampShadowControl_0.x) == 4294967295U;

#line 1383
    }

#line 1383
    if(_S579)
    {

        return 1.0;
    }
    uint4 _S580 = kernelContext_68->cyFrameView_0->frame_0->lampShadows_0[_S578];
    uint _S581 = kernelContext_68->cyFrameView_0->frame_0->lampShadows_0[_S578].y;

#line 1389
    if(_S581 == 0U)
    {
        return 1.0;
    }
    float _S582 = float(_S581);

    float3 _S583 = relativePosition_20 - lamp_1->positionRelativeToCamera_0;

    float _S584 = 2.0 * max(max(abs(_S583.x), abs(_S583.y)), abs(_S583.z)) / (0.921875 * _S582);

#line 1397
    float3 _S585 = receiver_8->plane_0;

    float4 _S586 = cyLampFace_0(_S583 + (cySpotShadowOffset_0(receiver_8->plane_0, receiver_8->normal_4, towards_4, 2.0) + towards_4 * float3(0.5) ) * float3(_S584) );
    float _S587 = _S586.z;

#line 1400
    if(_S587 <= 0.10000000149011612)
    {
        return 1.0;
    }
    float2 _S588 = _S586.xy * float2((0.921875 / _S587)) ;
    float _S589 = 0.10000000149011612 / (lamp_1->range_0 - 0.10000000149011612);
    float _S590 = _S589 * (lamp_1->range_0 / _S587 - 1.0);

    float _S591 = _S589 * lamp_1->range_0 * _S584 / (_S587 * _S587);
    uint _S592 = uint(_S586.w);
    uint _S593 = _S580.x;

#line 1410
    uint2 _S594 = uint2(_S593 & 65535U, _S593 >> 16U) + uint2(_S592 % 3U, _S592 / 3U) * uint2(_S581) ;

    thread CySoftMap_0 soft_2;
    (&soft_2)->slot_2 = kernelContext_68->cyFrameView_0->frame_0->lampShadowControl_0.x;
    (&soft_2)->blocks_0 = kernelContext_68->cyFrameView_0->frame_0->spotShadowControl_0.z;
    (&soft_2)->corner_0 = int2(_S594);
    (&soft_2)->side_0 = int(_S581);
    (&soft_2)->at_0 = float2(_S588.x * 0.5 + 0.5, 0.5 - _S588.y * 0.5) * float2(_S582)  - float2(0.5) ;
    (&soft_2)->reference_0 = _S590;
    (&soft_2)->step_0 = _S591;
    float _S595 = _S590 + _S589;

#line 1420
    (&soft_2)->slope_0 = 0.5 * (as_type<float>((_S580.z))) / (_S584 * _S595);
    (&soft_2)->widest_0 = _S582 * 0.03125;

    int _S596 = int(_S592);

#line 1423
    float3 _S597 = float3(0.921875) ;

#line 1422
    (&soft_2)->lean_0 = softMapLean_0(_S585, _S583, _S595 * _S587, cyLampFacePlace_0(_S596, float2(1.0, 0.0), 0.0) / _S597, cyLampFacePlace_0(_S596, float2(0.0, -1.0), 0.0) / _S597, _S582);

#line 1422
    thread CySoftMap_0 _S598 = soft_2;

#line 1422
    float _S599 = softMapVisibility_0(&_S598, kernelContext_68);



    return mix(1.0, _S599, (as_type<float>((_S580.w))));
}


#line 1540
LightSample_0 shadowedLightSample_0(uint index_16, float3 relativePosition_21, const CySpotReceiver_0 thread* receiver_9, const CyBakedLights_0 thread* baked_2, KernelContext_0 thread* kernelContext_69)
{

#line 1541
    thread Light_0 _S600 = kernelContext_69->cyFrameView_0->lights_0[index_16];

#line 1541
    LightSample_0 _S601 = evaluateLight_0(&_S600, relativePosition_21);

    thread LightSample_0 sample_1 = _S601;

#line 1543
    float visibility_1;
    if(baked_2->active_0)
    {

#line 1544
        float _S602 = bakedLightFactor_0(index_16, baked_2->mask_0, kernelContext_69);

#line 1544
        visibility_1 = _S602;

#line 1544
    }
    else
    {

#line 1544
        visibility_1 = 1.0;

#line 1544
    }

#line 1544
    bool _S603;

    if(receiver_9->active_1)
    {

#line 1546
        _S603 = ((&sample_1)->attenuation_0) > 0.0;

#line 1546
    }
    else
    {

#line 1546
        _S603 = false;

#line 1546
    }

#line 1546
    if(_S603)
    {

#line 1546
        _S603 = (dot(receiver_9->normal_4, (&sample_1)->direction_1)) > 0.0;

#line 1546
    }
    else
    {

#line 1546
        _S603 = false;

#line 1546
    }

#line 1546
    if(_S603)
    {
        if((kernelContext_69->cyFrameView_0->lights_0[index_16].kind_0) == 2U)
        {

#line 1548
            float _S604 = spotShadowVisibility_0(kernelContext_69->cyFrameView_0->lights_0[index_16].shapeWord_0, relativePosition_21, receiver_9, (&sample_1)->direction_1, kernelContext_69->cyFrameView_0->lights_0[index_16].positionRelativeToCamera_0, kernelContext_69);

#line 1548
            visibility_1 = min(visibility_1, _S604);

#line 1548
        }
        else
        {

#line 1555
            if((kernelContext_69->cyFrameView_0->lights_0[index_16].kind_0) == 1U)
            {

#line 1555
                thread Light_0 _S605 = kernelContext_69->cyFrameView_0->lights_0[index_16];

#line 1555
                float _S606 = lampShadowVisibility_0(&_S605, relativePosition_21, receiver_9, (&sample_1)->direction_1, kernelContext_69);

#line 1555
                visibility_1 = min(visibility_1, _S606);

#line 1555
            }

#line 1548
        }

#line 1546
    }

#line 1561
    if(visibility_1 != 1.0)
    {
        (&sample_1)->illuminance_0 = (&sample_1)->illuminance_0 * float3(visibility_1) ;

#line 1561
    }



    return sample_1;
}


#line 1694
float3 accumulateLights_0(const Surface_0 thread* surface_8, float3 relativePosition_22, float3 normal_15, float3 viewDir_2, float2 fragmentCentre_7, uint instanceFlags_4, const CyBakedLights_0 thread* baked_3, KernelContext_0 thread* kernelContext_70)
{

#line 1695
    bool _S607;

#line 1695
    float2 _S608 = frameClusterPixel_0(instanceFlags_4, relativePosition_22, fragmentCentre_7, kernelContext_70);

#line 1695
    CySpotReceiver_0 _S609 = spotReceiverOf_0(instanceFlags_4, relativePosition_22, normal_15, kernelContext_70);



    float3 _S610 = float3(0.0) ;
    uint _S611 = kernelContext_70->cyFrameView_0->frame_0->counts_0.x;

#line 1715
    bool _S612 = ((kernelContext_70->cyFrameView_0->frame_0->directionalLights_0.w) & 2147483648U) != 0U;

#line 1715
    uint _S613;
    if(_S612)
    {

#line 1716
        _S613 = min((kernelContext_70->cyFrameView_0->frame_0->directionalLights_0.w) & 255U, 3U);

#line 1716
    }
    else
    {

#line 1716
        _S613 = _S611;

#line 1716
    }

#line 1716
    uint slot_7 = 0U;

#line 1716
    float3 lit_3 = _S610;
    for(;;)
    {

#line 1717
        if(slot_7 < _S613)
        {
        }
        else
        {

#line 1717
            break;
        }

#line 1717
        uint _S614;

        if(_S612)
        {

#line 1719
            _S614 = kernelContext_70->cyFrameView_0->frame_0->directionalLights_0[slot_7];

#line 1719
        }
        else
        {

#line 1719
            _S614 = slot_7;

#line 1719
        }
        if(!_S612)
        {

#line 1720
            _S607 = (kernelContext_70->cyFrameView_0->lights_0[_S614].kind_0) != 0U;

#line 1720
        }
        else
        {

#line 1720
            _S607 = false;

#line 1720
        }

#line 1720
        if(_S607)
        {
            slot_7 = slot_7 + 1U;

#line 1717
            continue;
        }

#line 1717
        float3 _S615 = directionalContribution_0(_S614, surface_8, relativePosition_22, normal_15, viewDir_2, fragmentCentre_7, instanceFlags_4, baked_3, kernelContext_70);

#line 1717
        lit_3 = lit_3 + _S615;

#line 1717
        slot_7 = slot_7 + 1U;

#line 1717
    }

#line 1717
    LocalLightWalk_0 _S616 = localLightWalk_0(relativePosition_22, _S608, fragmentCentre_7, kernelContext_70);

#line 1717
    float3 sampled_0;

#line 1734
    if(_S616.stochastic_0)
    {

#line 1734
        float4 _S617 = cyMaterialSampleTextureLevel_0(kernelContext_70->cyFrameView_0->frame_0->lightingControl_0.y, fragmentCentre_7 * kernelContext_70->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_70);

#line 1734
)cy_msl",
    R"cy_msl(        sampled_0 = surface_8->albedo_1 * float3((1.0 - surface_8->metallic_1))  * float3(0.31830987334251404)  * _S617.xyz;

#line 1734
    }
    else
    {

#line 1734
        sampled_0 = _S610;

#line 1734
    }

#line 1734
    slot_7 = 0U;

#line 1740
    for(;;)
    {

#line 1740
        if(slot_7 < (_S616.count_4))
        {
        }
        else
        {

#line 1740
            break;
        }

#line 1740
        thread LocalLightWalk_0 _S618 = _S616;

#line 1740
        uint _S619 = localLightIndex_0(&_S618, slot_7, kernelContext_70);


        if(_S619 >= _S611)
        {

#line 1743
            _S607 = true;

#line 1743
        }
        else
        {

#line 1743
            _S607 = (kernelContext_70->cyFrameView_0->lights_0[_S619].kind_0) == 0U;

#line 1743
        }

#line 1743
        bool _S620;

#line 1743
        if(_S607)
        {

#line 1743
            _S620 = true;

#line 1743
        }
        else
        {

#line 1743
            _S620 = (kernelContext_70->cyFrameView_0->lights_0[_S619].kind_0) == 8U;

#line 1743
        }

#line 1743
        if(_S620)
        {

            slot_7 = slot_7 + 1U;

#line 1740
            continue;
        }

#line 1752
        float3 _S621 = kernelContext_70->cyFrameView_0->lights_0[_S619].positionRelativeToCamera_0 - relativePosition_22;

#line 1752
        bool _S622;
        if(_S616.clustered_0)
        {

#line 1753
            _S622 = (dot(_S621, _S621)) >= (kernelContext_70->cyFrameView_0->lights_0[_S619].range_0 * kernelContext_70->cyFrameView_0->lights_0[_S619].range_0);

#line 1753
        }
        else
        {

#line 1753
            _S622 = false;

#line 1753
        }

#line 1753
        if(_S622)
        {
            slot_7 = slot_7 + 1U;

#line 1740
            continue;
        }

#line 1757
        if(isAreaLight_0(kernelContext_70->cyFrameView_0->lights_0[_S619].kind_0))
        {

#line 1757
            AreaShading_0 _S623 = frameAreaShading_0(_S619, surface_8, relativePosition_22, normal_15, viewDir_2, kernelContext_70);


            if(_S616.stochastic_0)
            {

#line 1760
                sampled_0 = sampled_0 + _S623.specular_0 * float3(_S616.weight_3) ;


                slot_7 = slot_7 + 1U;

#line 1740
                continue;
            }

#line 1740
            float _S624;

#line 1766
            if(baked_3->active_0)
            {

#line 1766
                float _S625 = bakedLightFactor_0(_S619, baked_3->mask_0, kernelContext_70);

#line 1766
                _S624 = _S625;

#line 1766
            }
            else
            {

#line 1766
                _S624 = 1.0;

#line 1766
            }

#line 1766
            lit_3 = lit_3 + (_S623.diffuse_0 + _S623.specular_0) * float3(_S624) ;

            slot_7 = slot_7 + 1U;

#line 1740
            continue;
        }

#line 1770
        if(_S616.stochastic_0)
        {

#line 1770
            thread Light_0 _S626 = kernelContext_70->cyFrameView_0->lights_0[_S619];

#line 1770
            LightSample_0 _S627 = evaluateLight_0(&_S626, relativePosition_22);

#line 1770
            sampled_0 = sampled_0 + specularGgx_0(normal_15, viewDir_2, _S627.direction_1, surface_8->roughness_1, computeF0_0(surface_8->albedo_1, surface_8->metallic_1)) * _S627.illuminance_0 * float3(saturate(dot(normal_15, _S627.direction_1)))  * float3(_S616.weight_3) ;

#line 1777
            slot_7 = slot_7 + 1U;

#line 1740
            continue;
        }

#line 1740
        thread CySpotReceiver_0 _S628 = _S609;

#line 1740
        LightSample_0 _S629 = shadowedLightSample_0(_S619, relativePosition_22, &_S628, baked_3, kernelContext_70);

#line 1740
        thread LightSample_0 _S630 = _S629;

#line 1740
        float3 _S631 = shadeSurfaceWithLight_0(surface_8, normal_15, viewDir_2, &_S630);

#line 1740
        lit_3 = lit_3 + _S631;

#line 1740
        slot_7 = slot_7 + 1U;

#line 1740
    }

#line 1782
    if(_S616.stochastic_0)
    {

#line 1782
        lit_3 = lit_3 + sampled_0;

#line 1782
    }

#line 1782
    return lit_3;
}


#line 2088
float3 lightmapAmbient_0(float2 uv_18, float3 normal_16, KernelContext_0 thread* kernelContext_71)
{

#line 2088
    float4 _S632 = cyMaterialSampleTexture_0(kernelContext_71->cyFrameView_0->frame_0->lightmapControl_0.x, uv_18, kernelContext_71);


    uint _S633 = kernelContext_71->cyFrameView_0->frame_0->lightmapControl_0.w;
    if(_S633 == 2U)
    {

#line 2092
        float4 _S634 = cyMaterialSampleTexture_0(kernelContext_71->cyFrameView_0->frame_0->lightmapControl_0.y, uv_18, kernelContext_71);



        return _S632.xyz * float3((max(0.0, 1.0 + dot(_S634.xyz, normal_16)) / max(_S634.w, 0.00100000004749745))) ;
    }
    if(_S633 == 3U)
    {

#line 2098
        float4 _S635 = cyMaterialSampleTexture_0(kernelContext_71->cyFrameView_0->frame_0->lightmapControl_0.y, uv_18, kernelContext_71);

#line 2098
        float4 _S636 = cyMaterialSampleTexture_0(kernelContext_71->cyFrameView_0->frame_0->lightmapControl_0.z, uv_18, kernelContext_71);



        return float3(max(0.0, _S632.w + dot(_S632.xyz, normal_16)), max(0.0, _S635.w + dot(_S635.xyz, normal_16)), max(0.0, _S636.w + dot(_S636.xyz, normal_16)));
    }


    return _S632.xyz;
}


#line 1866
float4 probeVolumeTexel_0(uint3 probe_0, uint texel_8, KernelContext_0 thread* kernelContext_72)
{
    uint3 _S637 = kernelContext_72->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    uint _S638 = _S637.y;

#line 1870
    float4 _S639 = cyMaterialSampleTextureLevel_0(kernelContext_72->cyFrameView_0->frame_0->probeVolumeControl_0.x, (float2(float(probe_0.x * 5U + texel_8), float(probe_0.y + _S638 * probe_0.z)) + float2(0.5) ) / float2(float(_S637.x * 5U), float(_S638 * _S637.z)), 0.0, kernelContext_72);


    return _S639;
}



float probeVisibility_0(float4 distances0_0, float4 distances1_0, float3 probePosition_0, float3 position_2, float3 normal_17, float3 query_0, KernelContext_0 thread* kernelContext_73)
{

    float3 _S640 = probePosition_0 - position_2;
    float _S641 = dot(_S640, _S640);

#line 1882
    float3 _S642;
    if(_S641 > 9.999999960041972e-13)
    {

#line 1883
        _S642 = _S640 * float3(rsqrt(_S641)) ;

#line 1883
    }
    else
    {

#line 1883
        _S642 = normal_17;

#line 1883
    }
    float _S643 = max(0.00009999999747379, (dot(_S642, normal_17) + 1.0) * 0.5);
    float _S644 = _S643 * _S643 + 0.20000000298023224;



    float3 _S645 = query_0 - probePosition_0;

#line 1889
    float _S646;
    if((_S645.x) >= 0.0)
    {

#line 1890
        _S646 = distances0_0.y;

#line 1890
    }
    else
    {

#line 1890
        _S646 = distances0_0.z;

#line 1890
    }

#line 1890
    float _S647;
    if((_S645.y) >= 0.0)
    {

#line 1891
        _S647 = distances0_0.w;

#line 1891
    }
    else
    {

#line 1891
        _S647 = distances1_0.x;

#line 1891
    }

#line 1891
    float _S648;
    if((_S645.z) >= 0.0)
    {

#line 1892
        _S648 = distances1_0.y;

#line 1892
    }
    else
    {

#line 1892
        _S648 = distances1_0.z;

#line 1892
    }

#line 1892
    float3 _S649 = float3(kernelContext_73->cyFrameView_0->frame_0->probeVolumeParams_0.z) ;

    float3 _S650 = saturate((float3(_S646, _S647, _S648) + _S649 - abs(_S645)) / _S649);
    return _S644 * min(_S650.x, min(_S650.y, _S650.z));
}



float3 probeVolumeAmbient_0(float3 position_3, float3 normal_18, float3 flat_0, KernelContext_0 thread* kernelContext_74)
{
    uint3 _S651 = kernelContext_74->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    float3 _S652 = position_3 + normal_18 * float3(kernelContext_74->cyFrameView_0->frame_0->probeVolumeParams_0.y) ;

#line 1904
    float3 _S653 = float3(kernelContext_74->cyFrameView_0->frame_0->probeVolumeOrigin_0.w) ;
    float3 _S654 = (_S652 - kernelContext_74->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz) / _S653;

#line 1905
    float3 _S655 = float3(1.0) ;
    float3 _S656 = float3(_S651) - _S655;
    float3 _S657 = float3(0.0) ;

#line 1907
    float3 _S658 = max(max(- _S654, _S654 - _S656), _S657);
    float _S659 = saturate(1.0 - max(_S658.x, max(_S658.y, _S658.z)));
    if(_S659 <= 0.0)
    {
        return flat_0;
    }
    float3 _S660 = clamp(_S654, _S657, _S656);
    uint3 _S661 = min(uint3(floor(_S660)), uint3(max(int3(_S651) - int3(int(2)) , int3(int(0)) )));
    float3 _S662 = _S660 - float3(_S661);


    float4 _S663 = float4(0.28209498524665833, 0.32573533058166504 * normal_18.y, 0.32573533058166504 * normal_18.z, 0.32573533058166504 * normal_18.x);

#line 1918
    uint corner_4 = 0U;

#line 1918
    float3 total_0 = _S657;

#line 1918
    float weightSum_0 = 0.0;



    for(;;)
    {

#line 1922
        if(corner_4 < 8U)
        {
        }
        else
        {

#line 1922
            break;
        }
        uint3 _S664 = uint3(corner_4 & 1U, (corner_4 >> 1U) & 1U, (corner_4 >> 2U) & 1U);
        uint3 _S665 = min(_S661 + _S664, _S651 - uint3(1U) );
        float3 _S666 = float3(_S664);
        float3 _S667 = _S666 * _S662 + (_S655 - _S666) * (_S655 - _S662);

#line 1927
        float4 _S668 = probeVolumeTexel_0(_S665, 3U, kernelContext_74);

        float _S669 = _S667.x * _S667.y * _S667.z * _S668.x;
        if(_S669 <= 0.0)
        {
            corner_4 = corner_4 + 1U;

#line 1922
            continue;
        }

#line 1922
        float4 _S670 = probeVolumeTexel_0(_S665, 4U, kernelContext_74);

#line 1922
        float _S671 = probeVisibility_0(_S668, _S670, kernelContext_74->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz + float3(_S665) * _S653, position_3, normal_18, _S652, kernelContext_74);

#line 1937
        float _S672 = _S669 * _S671;

#line 1937
        float4 _S673 = probeVolumeTexel_0(_S665, 0U, kernelContext_74);
        float _S674 = dot(_S673, _S663);

#line 1938
        float4 _S675 = probeVolumeTexel_0(_S665, 1U, kernelContext_74);
        float _S676 = dot(_S675, _S663);

#line 1939
        float4 _S677 = probeVolumeTexel_0(_S665, 2U, kernelContext_74);



        float weightSum_1 = weightSum_0 + _S672;

#line 1943
        total_0 = total_0 + max(float3(_S674, _S676, dot(_S677, _S663)) * float3(kernelContext_74->cyFrameView_0->frame_0->probeVolumeParams_0.x) , _S657) * float3(_S672) ;

#line 1943
        weightSum_0 = weightSum_1;

#line 1922
        corner_4 = corner_4 + 1U;

#line 1922
    }

#line 1945
    if(weightSum_0 > 9.99999997475242708e-07)
    {

#line 1945
        total_0 = total_0 / float3(weightSum_0) ;

#line 1945
    }
    else
    {

#line 1945
        total_0 = flat_0;

#line 1945
    }
    return mix(flat_0, total_0, float3(_S659) );
}


#line 1800
float3 frameGiSample_0(uint slot_8, float2 fragmentCentre_8, KernelContext_0 thread* kernelContext_75)
{

#line 1800
    float4 _S678 = cyMaterialSampleTextureLevel_0(slot_8, fragmentCentre_8 * kernelContext_75->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_75);

    return _S678.xyz;
}


#line 1811
float3 frameGiAmbient_0(bool lightmapped_4, float2 fragmentCentre_9, float3 relativePosition_23, float3 normal_19, float3 ambient_0, KernelContext_0 thread* kernelContext_76)
{

    uint _S679 = kernelContext_76->cyFrameView_0->frame_0->giControl_0.z;

#line 1814
    float3 _S680 = frameGiSample_0(kernelContext_76->cyFrameView_0->frame_0->giControl_0.x, fragmentCentre_9, kernelContext_76);

#line 1814
    float3 _S681;

    if(lightmapped_4)
    {
        if((_S679 & 2U) != 0U)
        {

#line 1818
            _S681 = _S680;

#line 1818
        }
        else
        {

#line 1818
            _S681 = ambient_0;

#line 1818
        }

#line 1818
        return _S681;
    }
    if((kernelContext_76->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
    {
        if((_S679 & 4U) != 0U)
        {
            return _S680;
        }
        if((_S679 & 1U) != 0U)
        {

#line 1826
            float3 _S682 = probeVolumeAmbient_0(relativePosition_23, normal_19, _S680, kernelContext_76);

#line 1826
            _S681 = _S682;

#line 1826
        }
        else
        {

#line 1826
            _S681 = ambient_0;

#line 1826
        }

#line 1826
        return _S681;
    }

    if((_S679 & 1U) != 0U)
    {

#line 1829
        _S681 = _S680;

#line 1829
    }
    else
    {

#line 1829
        _S681 = ambient_0;

#line 1829
    }

#line 1829
    return _S681;
}



bool frameGiAdmits_0(bool lightmapped_5, KernelContext_0 thread* kernelContext_77)
{
    uint _S683 = kernelContext_77->cyFrameView_0->frame_0->giControl_0.z;
    if(lightmapped_5)
    {
        return (_S683 & 2U) != 0U;
    }
    return (_S683 & 5U) != 0U;
}




float3 frameEnvironmentBrdf_0(float3 f0_2, float roughness_7, float normalDotView_1)
{


    float4 _S684 = float4(roughness_7)  * float4(-1.0, -0.02749999985098839, -0.57200002670288086, 0.02199999988079071) + float4(1.0, 0.04250000044703484, 1.03999996185302734, -0.03999999910593033);
    float _S685 = _S684.x;
    float2 _S686 = float2(-1.03999996185302734, 1.03999996185302734) * float2((min(_S685 * _S685, exp2(-9.27999973297119141 * normalDotView_1)) * _S685 + _S684.y))  + _S684.zw;
    return f0_2 * float3(_S686.x)  + float3(_S686.y) ;
}


#line 1787
float occlusionVisibility_0(float2 fragmentCentre_10, KernelContext_0 thread* kernelContext_78)
{

#line 1787
    float4 _S687 = cyMaterialSampleTextureLevel_0(kernelContext_78->cyFrameView_0->frame_0->occlusionControl_0.x, fragmentCentre_10 * kernelContext_78->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_78);


    return _S687.w;
}


#line 2205
float4 cyShadeForward_0(const Surface_0 thread* resolved_0, const CyForwardVertex_0 thread* input_1, KernelContext_0 thread* kernelContext_79)
{
    CyDrawInstance_0 _S688 = kernelContext_79->cyFrameView_0->drawInstances_0[input_1->drawIndex_0];
    thread Surface_0 surface_9 = *resolved_0;

#line 2208
    bool _S689;


    if((_S688.giAddress_0) != 0U)
    {

#line 2211
        _S689 = (kernelContext_79->cyFrameView_0->frame_0->lightmapControl_0.w) != 0U;

#line 2211
    }
    else
    {

#line 2211
        _S689 = false;

#line 2211
    }

#line 2211
    float2 _S690;
    if(_S689)
    {

#line 2212
        float2 _S691 = lightmapCoordinate_0(_S688.giAddress_0, input_1->lightmapUv_0, kernelContext_79);

#line 2212
        _S690 = _S691;

#line 2212
    }
    else
    {

#line 2212
        _S690 = float2(0.0) ;

#line 2212
    }

    if((kernelContext_79->cyFrameView_0->frame_0->lightmapDebug_0.x) == 1U)
    {

#line 2214
        float3 _S692 = lightmapDensityColour_0(_S689, _S690, input_1->relativePosition_4, kernelContext_79);

        return float4(_S692, 1.0);
    }
    if((kernelContext_79->cyFrameView_0->frame_0->lightmapDebug_0.x) == 2U)
    {

#line 2218
        float3 _S693 = lightmapChartColour_0(_S689, _S688.giAddress_0, _S690, kernelContext_79);

        return float4(_S693, 1.0);
    }
    if((kernelContext_79->cyFrameView_0->frame_0->lightmapDebug_0.x) == 3U)
    {

#line 2222
        float4 _S694 = cyMaterialSampleTextureLevel_0(kernelContext_79->cyFrameView_0->frame_0->lightmapDebug_0.z, input_1->position_1.xy * kernelContext_79->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_79);

#line 2228
        if((_S694.w) > 0.0)
        {
            float3 _S695 = _S694.xyz;

#line 2230
            float _S696 = frameExposureStops_0(kernelContext_79);

#line 2230
            return float4(_S695 * float3(exp2(- _S696)) , 1.0);
        }

#line 2222
    }

#line 2234
    thread float3 normal_20 = normalize(input_1->normal_1);



    if((kernelContext_79->cyFrameView_0->frame_0->decalControl_0.x) != 4294967295U)
    {

#line 2238
        applyFrameDecals_0(&surface_9, &normal_20, input_1->relativePosition_4, input_1->position_1.xy, _S688.layerMask_1, kernelContext_79);

#line 2238
    }

#line 2238
    float3 _S697 = input_1->relativePosition_4;

#line 2245
    float3 _S698 = normalize(- input_1->relativePosition_4);

#line 2245
    CyBakedLights_0 _S699 = bakedLightsOf_0(_S689, _S690, kernelContext_79);

#line 2252
)cy_msl",
    R"cy_msl(    float2 _S700 = input_1->position_1.xy;

#line 2252
    thread Surface_0 _S701 = surface_9;

#line 2252
    thread CyBakedLights_0 _S702 = _S699;

#line 2252
    float3 _S703 = accumulateLights_0(&_S701, _S697, normal_20, _S698, _S700, _S688.flags_0, &_S702, kernelContext_79);

#line 2266
    float3 ambientRadiance_0 = kernelContext_79->cyFrameView_0->frame_0->ambientAndOcclusion_0.xyz;

#line 2266
    float3 ambientRadiance_1;
    if(_S689)
    {

#line 2267
        float3 _S704 = lightmapAmbient_0(_S690, normal_20, kernelContext_79);

#line 2267
        ambientRadiance_1 = _S704;

#line 2267
    }
    else
    {

        if((kernelContext_79->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
        {

#line 2271
            float3 _S705 = probeVolumeAmbient_0(_S697, normal_20, ambientRadiance_0, kernelContext_79);

#line 2271
            ambientRadiance_1 = _S705;

#line 2271
        }
        else
        {

#line 2271
            ambientRadiance_1 = ambientRadiance_0;

#line 2271
        }

#line 2267
    }

#line 2278
    float3 _S706 = float3(0.0) ;
    bool _S707 = (kernelContext_79->cyFrameView_0->frame_0->giControl_0.x) != 4294967295U;

#line 2279
    float3 indirectSpecular_0;
    if(_S707)
    {

#line 2280
        float3 _S708 = frameGiAmbient_0(_S689, _S700, _S697, normal_20, ambientRadiance_1, kernelContext_79);



        if((kernelContext_79->cyFrameView_0->frame_0->giControl_0.y) != 4294967295U)
        {

#line 2284
            bool _S709 = frameGiAdmits_0(_S689, kernelContext_79);

#line 2284
            _S689 = _S709;

#line 2284
        }
        else
        {

#line 2284
            _S689 = false;

#line 2284
        }

#line 2284
        if(_S689)
        {
            float3 _S710 = frameEnvironmentBrdf_0(computeF0_0((&surface_9)->albedo_1, (&surface_9)->metallic_1), (&surface_9)->roughness_1, saturate(dot(normal_20, _S698)));

#line 2286
            float3 _S711 = frameGiSample_0(kernelContext_79->cyFrameView_0->frame_0->giControl_0.y, _S700, kernelContext_79);

#line 2286
            indirectSpecular_0 = _S711 * _S710 * float3((&surface_9)->occlusion_0) ;

#line 2284
        }
        else
        {

#line 2284
            indirectSpecular_0 = _S706;

#line 2284
        }

#line 2284
        ambientRadiance_1 = _S708;

#line 2280
    }
    else
    {

#line 2280
        indirectSpecular_0 = _S706;

#line 2280
    }

#line 2293
    float3 ambient_1 = (&surface_9)->albedo_1 * ambientRadiance_1 * float3((&surface_9)->occlusion_0) ;

#line 2293
    float3 color_1;

#line 2293
    float3 ambient_2;
    if((kernelContext_79->cyFrameView_0->frame_0->occlusionControl_0.x) != 4294967295U)
    {

#line 2294
        float _S712 = occlusionVisibility_0(_S700, kernelContext_79);

#line 2294
        float3 _S713 = float3(_S712) ;


        float3 ambient_3 = ambient_1 * _S713;

        float3 indirectSpecular_1 = indirectSpecular_0 * _S713;
        if((kernelContext_79->cyFrameView_0->frame_0->occlusionControl_0.y) != 0U)
        {

#line 2300
            color_1 = _S703 * float3(mix(1.0, _S712, (as_type<float>((kernelContext_79->cyFrameView_0->frame_0->occlusionControl_0.z))))) ;

#line 2300
        }
        else
        {

#line 2300
            color_1 = _S703;

#line 2300
        }

#line 2300
        ambient_2 = ambient_3;

#line 2300
        indirectSpecular_0 = indirectSpecular_1;

#line 2294
    }
    else
    {

#line 2294
        color_1 = _S703;

#line 2294
        ambient_2 = ambient_1;

#line 2294
    }

#line 2306
    float3 color_2 = color_1 + (&surface_9)->emission_1 + ambient_2;
    if(_S707)
    {

#line 2307
        color_1 = color_2 + indirectSpecular_0;

#line 2307
    }
    else
    {

#line 2307
        color_1 = color_2;

#line 2307
    }

#line 2314
    if((kernelContext_79->cyFrameView_0->frame_0->volumetricFogControl_0.x) != 4294967295U)
    {
        thread CyFrameFogVolume_0 fog_0;
        (&fog_0)->slot_0 = kernelContext_79->cyFrameView_0->frame_0->volumetricFogControl_0.x;

#line 2317
        thread CyFrameFogVolume_0 _S714 = fog_0;

#line 2317
        float3 _S715 = cyApplyFog_0(&_S714, color_1, _S697, kernelContext_79);

#line 2317
        color_1 = _S715;

#line 2314
    }

#line 2320
    return float4(color_1, (&surface_9)->opacity_0);
}


#line 2320
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 2320
struct pixelInput_0
{
    float3 relativePosition_24 [[user(TEXCOORD)]];
    float3 normal_21 [[user(TEXCOORD_1)]];
    float2 uv_19 [[user(TEXCOORD_2)]];
    [[flat]] uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_1 [[user(TEXCOORD_4)]];
};


#line 2324
[[fragment]] pixelOutput_0 cyForwardFragment(pixelInput_0 _S716 [[stage_in]], float4 position_4 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyFrameGlobalSet_default_0 constant& cyFrameGlobals_1 [[buffer(0)]])
{

#line 2324
    thread KernelContext_0 kernelContext_80;

#line 2324
    (&kernelContext_80)->cyFrameView_0 = cyFrameView_1;

#line 2324
    (&kernelContext_80)->cyFrameGlobals_0 = &cyFrameGlobals_1;

    CyDrawInstance_0 _S717 = cyFrameView_1->drawInstances_0[_S716.drawIndex_1];
    CyInstanceTransform_0 _S718 = cyFrameView_1->instances_0[_S717.instanceSlot_0];
    thread CyForwardVertex_0 shaded_0;

#line 2328
    (&shaded_0)->position_1 = position_4;

#line 2328
    (&shaded_0)->relativePosition_4 = _S716.relativePosition_24;

#line 2328
    (&shaded_0)->normal_1 = _S716.normal_21;

#line 2328
    (&shaded_0)->uv_11 = _S716.uv_19;

#line 2328
    (&shaded_0)->drawIndex_0 = _S716.drawIndex_1;

#line 2328
    (&shaded_0)->lightmapUv_0 = _S716.lightmapUv_1;

#line 2328
    thread CyForwardVertex_0 _S719;

#line 2328
    (&_S719)->position_1 = position_4;

#line 2328
    (&_S719)->relativePosition_4 = _S716.relativePosition_24;

#line 2328
    (&_S719)->normal_1 = _S716.normal_21;

#line 2328
    (&_S719)->uv_11 = _S716.uv_19;

#line 2328
    (&_S719)->drawIndex_0 = _S716.drawIndex_1;

#line 2328
    (&_S719)->lightmapUv_0 = _S716.lightmapUv_1;

#line 2328
    float3 _S720 = surfaceNormalOf_0(_S717.material_0, &_S719, &kernelContext_80);
    (&shaded_0)->normal_1 = _S720;

#line 2329
    Surface_0 _S721 = surfaceOf_0(_S717.material_0, _S718.tint_0.xyz, _S716.uv_19, &kernelContext_80);

#line 2329
    thread Surface_0 _S722 = _S721;

#line 2329
    thread CyForwardVertex_0 _S723 = shaded_0;

#line 2329
    float4 _S724 = cyShadeForward_0(&_S722, &_S723, &kernelContext_80);

#line 2329
    pixelOutput_0 _S725 = { _S724 };
    return _S725;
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


#line 2356
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2356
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

#line 2365
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2366
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2366
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2367
    float4 _S19 = transformToClip_0(_S18, &kernelContext_2);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2370
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2370
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_2);
    float4 _S22 = float4(_S21, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S22));



    float3 _S23 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S14.frame_2));

#line 2376
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2376
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2376
    (&output_0)->normal_2 = _S25;

#line 2376
    thread cySkinnedDepthVertex_Result_0 _S26;

#line 2376
    (&_S26)->position_0 = output_0.position_1;

#line 2376
    (&_S26)->normal_1 = output_0.normal_2;

#line 2376
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2376
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2376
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


#line 2356
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2356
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

#line 2385
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2387
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2387
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2388
    float4 _S14 = transformToClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2390
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2390
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2390
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2393
    thread cySkinnedForwardVertex_Result_0 _S18;

#line 2393
    (&_S18)->position_0 = output_0.position_1;

#line 2393
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2393
    (&_S18)->normal_1 = output_0.normal_2;

#line 2393
    (&_S18)->uv_0 = output_0.uv_2;

#line 2393
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2393
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2393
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


#line 2425 "src/rendering/shaders/cy/frame.slang"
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


#line 2432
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

#line 2446
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2447
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2447
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2448
    float4 _S19 = transformToViewmodelClip_0(_S18, &kernelContext_3);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2451
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2451
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_3);

#line 2451
    float4 _S22 = transformToPreviousViewmodelClip_0(_S21, &kernelContext_3);
    (&output_0)->previousClip_1 = _S22;

    float3 _S23 = decodeOctahedral_0(_S14.packedNormal_0.xy);

#line 2454
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2454
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2454
    (&output_0)->normal_2 = _S25;

#line 2454
    thread cyViewmodelDepthVertex_Result_0 _S26;

#line 2454
    (&_S26)->position_0 = output_0.position_1;

#line 2454
    (&_S26)->normal_1 = output_0.normal_2;

#line 2454
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2454
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2454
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


#line 2425 "src/rendering/shaders/cy/frame.slang"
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

#line 2465
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2467
    thread CyInstanceTransform_0 _S11 = _S10;

#line 2467
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 2468
    float4 _S13 = transformToViewmodelClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;
    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 2470
    thread CyInstanceTransform_0 _S15 = _S10;

#line 2470
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 2470
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 2473
    thread cyViewmodelForwardVertex_Result_0 _S17;

#line 2473
    (&_S17)->position_0 = output_0.position_1;

#line 2473
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 2473
    (&_S17)->normal_1 = output_0.normal_2;

#line 2473
    (&_S17)->uv_0 = output_0.uv_2;

#line 2473
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 2473
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2473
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


#line 2425 "src/rendering/shaders/cy/frame.slang"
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


#line 2432
float4 transformToPreviousViewmodelClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_2)
{
    float4 _S7 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow0_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow1_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow2_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow3_0, _S7));
}


#line 2356
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2356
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

#line 2482
    CyDrawInstance_0 _S16 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S17 = cyFrameView_1->instances_0[_S16.instanceSlot_0];

#line 2483
    thread CyInstanceTransform_0 _S18 = _S17;

#line 2483
    float3 _S19 = transformToRelative_0(&_S18, _S15.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2484
    float4 _S20 = transformToViewmodelClip_0(_S19, &kernelContext_3);

    (&output_0)->position_1 = _S20;
    (&output_0)->currentClip_1 = _S20;

#line 2487
    thread CyInstanceTransform_0 _S21 = _S17;

#line 2487
    float3 _S22 = previousRelativeOf_0(_S16.instanceSlot_0, &_S21, _S15.previousModelPosition_1, &kernelContext_3);

#line 2487
    float4 _S23 = transformToPreviousViewmodelClip_0(_S22, &kernelContext_3);
    (&output_0)->previousClip_1 = _S23;

    float3 _S24 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S15.frame_2));

#line 2490
    thread CyInstanceTransform_0 _S25 = _S17;

#line 2490
    float3 _S26 = rotateToRelative_0(&_S25, _S24);

#line 2490
    (&output_0)->normal_2 = _S26;

#line 2490
    thread cySkinnedViewmodelDepthVertex_Result_0 _S27;

#line 2490
    (&_S27)->position_0 = output_0.position_1;

#line 2490
    (&_S27)->normal_1 = output_0.normal_2;

#line 2490
    (&_S27)->currentClip_0 = output_0.currentClip_1;

#line 2490
    (&_S27)->previousClip_0 = output_0.previousClip_1;

#line 2490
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


#line 2425 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 2356
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2356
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

#line 2501
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2503
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2503
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2504
    float4 _S14 = transformToViewmodelClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2506
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2506
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2506
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2509
    thread cySkinnedViewmodelForwardVertex_Result_0 _S18;

#line 2509
    (&_S18)->position_0 = output_0.position_1;

#line 2509
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2509
    (&_S18)->normal_1 = output_0.normal_2;

#line 2509
    (&_S18)->uv_0 = output_0.uv_2;

#line 2509
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2509
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2509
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
