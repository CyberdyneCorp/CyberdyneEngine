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

/// DepthVertex.metal, 8348 bytes.
inline constexpr char kFrameDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 480 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 690
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 692
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 693
        _S4 = *current_0;

#line 693
    }
    else
    {

#line 693
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 693
    }

#line 693
    thread CyInstanceTransform_0 _S5 = _S4;

#line 693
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cyDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 673
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 673
[[vertex]] cyDepthVertex_Result_0 cyDepthVertex(vertexInput_0 _S13 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 673
    thread KernelContext_0 kernelContext_2;

#line 673
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 673
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 701
    CyDrawInstance_0 _S14 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S15 = cyFrameView_1->instances_0[_S14.instanceSlot_0];

#line 702
    thread CyInstanceTransform_0 _S16 = _S15;

#line 702
    float3 _S17 = transformToRelative_0(&_S16, _S13.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 703
    float4 _S18 = transformToClip_0(_S17, &kernelContext_2);

    (&output_0)->position_1 = _S18;
    (&output_0)->currentClip_1 = _S18;

#line 706
    thread CyInstanceTransform_0 _S19 = _S15;

#line 706
    float3 _S20 = previousRelativeOf_0(_S14.instanceSlot_0, &_S19, _S13.previousModelPosition_1, &kernelContext_2);
    float4 _S21 = float4(_S20, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S21), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S21));



    float3 _S22 = decodeOctahedral_0(_S13.packedNormal_0.xy);

#line 712
    thread CyInstanceTransform_0 _S23 = _S15;

#line 712
    float3 _S24 = rotateToRelative_0(&_S23, _S22);

#line 712
    (&output_0)->normal_2 = _S24;

#line 712
    thread cyDepthVertex_Result_0 _S25;

#line 712
    (&_S25)->position_0 = output_0.position_1;

#line 712
    (&_S25)->normal_1 = output_0.normal_2;

#line 712
    (&_S25)->currentClip_0 = output_0.currentClip_1;

#line 712
    (&_S25)->previousClip_0 = output_0.previousClip_1;

#line 712
    return _S25;
}

)cy_msl";

/// DepthFragment.metal, 4835 bytes.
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


#line 716 "src/rendering/shaders/cy/frame.slang"
struct CyDepthOutput_0
{
    float4 normalRoughness_0 [[color(0)]];
    float2 velocity_0 [[color(1)]];
};


#line 716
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 723
[[fragment]] CyDepthOutput_0 cyDepthFragment(pixelInput_0 _S4 [[stage_in]], float4 position_0 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_0 [[buffer(1)]])
{
    thread CyDepthOutput_0 output_0;
    (&output_0)->normalRoughness_0 = float4(encodeOctahedral_0(normalize(_S4.normal_1)), 1.0, 1.0);

#line 734
    float2 _S5 = _S4.currentClip_0.xy / float2(_S4.currentClip_0.w)  - cyFrameView_0->frame_0->temporalJitter_0.xy * float2(2.0)  * cyFrameView_0->frame_0->extentAndInverse_0.zw;

    float2 _S6 = _S4.previousClip_0.xy / float2(_S4.previousClip_0.w) ;
    (&output_0)->velocity_0 = float2((_S6.x - _S5.x) * 0.5, (_S5.y - _S6.y) * 0.5);

    return output_0;
}

)cy_msl";

/// ShadowVertex.metal, 5424 bytes.
inline constexpr char kFrameShadowVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 487 "src/rendering/shaders/cy/frame.slang"
float4 transformToShadowClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->shadowToClipRow3_0, _S2));
}


#line 490
struct cyShadowVertex_Result_0
{
    float4 position_0 [[position]];
};


#line 490
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
};


#line 648
struct CyShadowVertex_0
{
    float4 position_1;
};


#line 648
[[vertex]] cyShadowVertex_Result_0 cyShadowVertex(vertexInput_0 _S3 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 648
    thread KernelContext_0 kernelContext_1;

#line 648
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 648
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 658
    thread CyShadowVertex_0 output_0;

#line 658
    thread CyInstanceTransform_0 _S4 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

#line 658
    float3 _S5 = transformToRelative_0(&_S4, _S3.modelPosition_1);

#line 658
    float4 _S6 = transformToShadowClip_0(_S5, &kernelContext_1);
    (&output_0)->position_1 = _S6;

#line 659
    thread cyShadowVertex_Result_0 _S7;

#line 659
    (&_S7)->position_0 = output_0.position_1;

#line 659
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


#line 664 "src/rendering/shaders/cy/frame.slang"
[[fragment]] pixelOutput_0 cyShadowFragment(float4 position_0 [[position]])
{

#line 664
    pixelOutput_0 _S1 = { position_0.z };

    return _S1;
}

)cy_msl";

/// ForwardVertex.metal, 7474 bytes.
inline constexpr char kFrameForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 480 "src/rendering/shaders/cy/frame.slang"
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cyForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 744
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 744
[[vertex]] cyForwardVertex_Result_0 cyForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 744
    thread KernelContext_0 kernelContext_1;

#line 744
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 744
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 765
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 767
    thread CyInstanceTransform_0 _S11 = _S10;

#line 767
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 768
    float4 _S13 = transformToClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;



    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 773
    thread CyInstanceTransform_0 _S15 = _S10;

#line 773
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 773
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 776
    thread cyForwardVertex_Result_0 _S17;

#line 776
    (&_S17)->position_0 = output_0.position_1;

#line 776
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 776
    (&_S17)->normal_1 = output_0.normal_2;

#line 776
    (&_S17)->uv_0 = output_0.uv_2;

#line 776
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 776
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 776
    return _S17;
}

)cy_msl";

/// ForwardFragment.metal, 129646 bytes.
inline constexpr auto kFrameForwardFragmentMslText = detail::join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 1742 "src/rendering/shaders/cy/frame.slang"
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 1745 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_0(const CyFrameFogVolume_0 thread* this_0, int2 coordinate_0, KernelContext_0 thread* kernelContext_0)
{

    int3 _S1 = int3(coordinate_0, int(0));

#line 1748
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


#line 1745 "src/rendering/shaders/cy/frame.slang"
float4 CyFrameFogVolume_texel_1(const CyFrameFogVolume_0 thread* this_1, int2 coordinate_1, KernelContext_0 thread* kernelContext_2)
{

    int3 _S16 = int3(coordinate_1, int(0));

#line 1748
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


#line 782 "src/rendering/shaders/cy/frame.slang"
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


#line 443 "src/rendering/shaders/cy/frame.slang"
float4 cyMaterialSampleTextureLevel_0(uint bindlessIndex_0, float2 uv_0, float level_0, KernelContext_0 thread* kernelContext_4)
{
    return ((kernelContext_4->cyFrameGlobals_0->textures_0[bindlessIndex_0]).sample((kernelContext_4->cyFrameGlobals_0->sampler_0), (uv_0), level((level_0))));
}


#line 785
float CyFrameShadowMap_storedDepth_0(const CyFrameShadowMap_0 thread* this_2, float2 uv_1, KernelContext_0 thread* kernelContext_5)
{

#line 785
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


#line 785 "src/rendering/shaders/cy/frame.slang"
float CyFrameShadowMap_storedDepth_1(const CyFrameShadowMap_0 thread* this_3, float2 uv_3, KernelContext_0 thread* kernelContext_7)
{

#line 785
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


#line 1638 "src/rendering/shaders/cy/frame.slang"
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
uint cyDecalWordFromTexel_0(float4 texel_2)
{
    uint4 _S51 = uint4(round(saturate(texel_2) * float4(255.0) ));
    return (((_S51.x) | ((_S51.y) << 8U)) | ((_S51.z) << 16U)) | ((_S51.w) << 24U);
}


#line 1644 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_0(const CyFrameDecalSource_0 thread* this_4, uint index_6, KernelContext_0 thread* kernelContext_9)
{

#line 1644
    float4 _S52 = cyMaterialSampleTextureLevel_0(kernelContext_9->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_6, kernelContext_9->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_9);


    return cyDecalWordFromTexel_0(_S52);
}


#line 119 "src/rendering/shaders/cy/decal.slang"
)cy_msl",
    R"cy_msl(float3 wordFloat3_0(const CyFrameDecalSource_0 thread* source_4, uint index_7, KernelContext_0 thread* kernelContext_10)
{

#line 119
    uint _S53 = CyFrameDecalSource_word_0(source_4, index_7, kernelContext_10);

    float _S54 = (as_type<float>((_S53)));

#line 121
    uint _S55 = CyFrameDecalSource_word_0(source_4, index_7 + 1U, kernelContext_10);

#line 121
    float _S56 = (as_type<float>((_S55)));

#line 121
    uint _S57 = CyFrameDecalSource_word_0(source_4, index_7 + 2U, kernelContext_10);

#line 121
    return float3(_S54, _S56, (as_type<float>((_S57))));
}


#line 114
float wordFloat_0(const CyFrameDecalSource_0 thread* source_5, uint index_8, KernelContext_0 thread* kernelContext_11)
{

#line 114
    uint _S58 = CyFrameDecalSource_word_0(source_5, index_8, kernelContext_11);

    return (as_type<float>((_S58)));
}


#line 151 "src/rendering/shaders/cy/volumetric_fog.slang"
float3 cyApplyFog_0(const CyFrameFogVolume_0 thread* source_6, float3 radiance_0, float3 relativePosition_1, KernelContext_0 thread* kernelContext_12)
{

#line 151
    CyFogAtPoint_0 _S59 = cyFogAt_0(source_6, relativePosition_1, kernelContext_12);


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
float pcssVisibility_0(const CyFrameShadowMap_0 thread* source_7, float2 uv_5, float receiver_3, const PcssShape_0 thread* shape_2, float rotation_2, KernelContext_0 thread* kernelContext_13)
{

#line 182
    float _S60 = shape_2->penumbraPerDepth_0;

#line 182
    float _S61 = shape_2->minRadius_0;

#line 182
    float _S62 = shape_2->maxRadius_0;

#line 182
    PcssBlockers_0 _S63 = pcssBlockerSearch_0(source_7, uv_5, receiver_3, clamp((1.0 - receiver_3) * shape_2->penumbraPerDepth_0, shape_2->minRadius_0, shape_2->maxRadius_0), rotation_2, shape_2->blockerTaps_0, kernelContext_13);

#line 189
    if((_S63.count_2) == 0.0)
    {
        return 1.0;
    }

#line 191
    float _S64 = pcssFilter_0(source_7, uv_5, receiver_3, clamp(pcssPenumbraRadius_0(receiver_3, _S63.averageDepth_0, _S60), _S61, _S62), rotation_2, shape_2->filterTaps_0, kernelContext_13);



    return _S64;
}


#line 75 "src/rendering/shaders/cy/decal.slang"
struct CyDecalReceiver_0
{
    float3 relativePosition_2;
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


#line 1644 "src/rendering/shaders/cy/frame.slang"
uint CyFrameDecalSource_word_1(const CyFrameDecalSource_0 thread* this_5, uint index_9, KernelContext_0 thread* kernelContext_14)
{

#line 1644
    float4 _S65 = cyMaterialSampleTextureLevel_0(kernelContext_14->cyFrameView_0->frame_0->decalControl_0.x, cyDecalWordUv_0(index_9, kernelContext_14->cyFrameView_0->frame_0->decalControl_0.y), 0.0, kernelContext_14);


    return cyDecalWordFromTexel_0(_S65);
}


#line 198 "src/rendering/shaders/cy/decal.slang"
float cyDecalAngleFade_0(float cosine_1, float limit_0)
{

#line 198
    bool _S66;

    if(cosine_1 <= 0.0)
    {

#line 200
        _S66 = true;

#line 200
    }
    else
    {

#line 200
        _S66 = cosine_1 <= limit_0;

#line 200
    }

#line 200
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


#line 460 "src/rendering/shaders/cy/frame.slang"
float2 cyMaterialTextureSize_0(uint bindlessIndex_1, KernelContext_0 thread* kernelContext_15)
{

#line 460
    texture2d<float, access::sample> _S70 = kernelContext_15->cyFrameGlobals_0->textures_0[bindlessIndex_1];

    thread uint width_1;
    thread uint height_1;
    (*((&width_1)) = (_S70).get_width(0)),(*((&height_1)) = (_S70).get_height(0));
    return float2(float(width_1), float(height_1));
}


#line 448
float4 cyMaterialSampleTextureGrad_0(uint bindlessIndex_2, float2 uv_6, float2 uvDdx_0, float2 uvDdy_0, KernelContext_0 thread* kernelContext_16)
{
    return ((kernelContext_16->cyFrameGlobals_0->textures_0[bindlessIndex_2]).sample((kernelContext_16->cyFrameGlobals_0->sampler_0), (uv_6), gradient2d((uvDdx_0), (uvDdy_0))));
}


#line 1653
float4 CyFrameDecalSource_image_0(const CyFrameDecalSource_0 thread* this_6, uint slot_2, float2 uv_7, float3 axisX_0, float3 axisY_0, KernelContext_0 thread* kernelContext_17)
{

#line 1653
    float2 _S71 = float2(0.5) ;

    float2 _S72 = float2(dot(this_6->acrossX_0, axisX_0), dot(this_6->acrossX_0, axisY_0)) * _S71;
    float2 _S73 = float2(dot(this_6->acrossY_0, axisX_0), dot(this_6->acrossY_0, axisY_0)) * _S71;

    float2 _S74 = max(abs(_S72), abs(_S73));

#line 1658
    float2 _S75 = cyMaterialTextureSize_0(slot_2, kernelContext_17);
    float2 _S76 = min(max(_S74, _S71 / _S75), float2(0.5) );

#line 1659
    float4 _S77 = cyMaterialSampleTextureGrad_0(slot_2, clamp(uv_7, _S76, float2(1.0)  - _S76), _S72, _S73, kernelContext_17);

    return _S77;
}


#line 443
float4 cyMaterialSampleTextureLevel_1(uint bindlessIndex_3, float2 uv_8, float level_1, KernelContext_0 thread* kernelContext_18)
{
    return ((kernelContext_18->cyFrameGlobals_0->textures_0[bindlessIndex_3]).sample((kernelContext_18->cyFrameGlobals_0->sampler_0), (uv_8), level((level_1))));
}


#line 1649
float CyFrameDecalSource_mask_0(const CyFrameDecalSource_0 thread* this_7, uint slot_3, float2 uv_9, KernelContext_0 thread* kernelContext_19)
{

#line 1649
    float4 _S78 = cyMaterialSampleTextureLevel_1(slot_3, uv_9, 0.0, kernelContext_19);

    return _S78.w;
}


#line 15 "src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_0)
{
    uint3 _S79 = value_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_0 = _S79;
    v_0.x = v_0.x + _S79.y * _S79.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    uint3 _S80 = v_0 ^ (v_0 >> (uint3(16U) ));

#line 21
    v_0 = _S80;
    v_0.x = v_0.x + _S80.y * _S80.z;
    v_0.y = v_0.y + v_0.z * v_0.x;
    v_0.z = v_0.z + v_0.x * v_0.y;
    return v_0;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S81 = floor(position_0);
    float3 _S82 = position_0 - _S81;
    float3 _S83 = _S82 * _S82 * (float3(3.0)  - float3(2.0)  * _S82);
    uint3 _S84 = uint3(int3(_S81) + int3(int(1024)) );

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
        uint3 _S85 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S86 = mix(float3(1.0)  - _S83, _S83, float3(_S85));
        float result_3 = result_2 + float((hashPcg3d_0(_S84 + _S85).x) >> 8U) * 5.9604644775390625e-08 * _S86.x * _S86.y * _S86.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 153 "src/rendering/shaders/cy/decal.slang"
float decalFbm_0(float2 uv_10, float frequency_0, uint seed_0)
{
    float _S87 = float(seed_0 % 4096U) * 1.61800003051757812;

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
        float sum_1 = sum_0 + valueNoise_0(float3(uv_10 * float2(scale_0) , _S87)) * amplitude_0;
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
float cyDecalShapeCoverage_0(uint shape_3, float2 uv_11, float a_1, float b_1, uint seed_1)
{
    float _S88 = length(uv_11 - float2(0.5) ) * 2.0;
    if(shape_3 == 1U)
    {

        return 1.0 - smoothstep(0.44999998807907104, 0.94999998807907104, _S88 + (decalFbm_0(uv_11, a_1, seed_1) - 0.5) * b_1);
    }
    if(shape_3 == 2U)
    {

        return 1.0 - smoothstep(b_1 * 0.69999998807907104, b_1, abs(_S88 - a_1));
    }
    if(shape_3 == 3U)
    {

        return smoothstep(b_1, b_1 + 0.11999999731779099, decalFbm_0(uv_11, a_1, seed_1)) * (1.0 - smoothstep(0.75, 1.0, _S88));
    }
    return 1.0;
}


#line 226
void cyApplyDecal_0(const CyFrameDecalSource_0 thread* source_8, uint rank_0, const CyDecalReceiver_0 thread* receiver_4, CyDecalSurface_0 thread* surface_1, KernelContext_0 thread* kernelContext_20)
{

#line 227
    uint _S89 = CyFrameDecalSource_word_1(source_8, 4U, kernelContext_20);

    uint _S90 = _S89 + rank_0 * 36U;

#line 229
    uint _S91 = CyFrameDecalSource_word_1(source_8, _S90 + 28U, kernelContext_20);
    if((_S91 & (receiver_4->channels_0)) == 0U)
    {
        return;
    }

#line 232
    float3 _S92 = wordFloat3_0(source_8, _S90 + 4U, kernelContext_20);

#line 232
    float3 _S93 = wordFloat3_0(source_8, _S90 + 8U, kernelContext_20);

#line 232
    float3 _S94 = wordFloat3_0(source_8, _S90 + 12U, kernelContext_20);

#line 232
    float3 _S95 = receiver_4->relativePosition_2;

#line 232
    float3 _S96 = wordFloat3_0(source_8, _S90, kernelContext_20);

#line 237
    float3 _S97 = _S95 - _S96;
    float _S98 = dot(_S97, _S92);

#line 238
    float _S99 = dot(_S97, _S93);

#line 238
    float _S100 = dot(_S97, _S94);


    if(any((abs(float3(_S98, _S99, _S100))) > (float3(1.0) )))
    {
        return;
    }



    float _S101 = dot(receiver_4->geometricNormal_0, normalize(_S94));

#line 248
    float _S102 = wordFloat_0(source_8, _S90 + 3U, kernelContext_20);

#line 248
    float weight_0 = cyDecalAngleFade_0(_S101, _S102);

#line 248
    float _S103 = receiver_4->eyeDistance_0;

#line 248
    float _S104 = wordFloat_0(source_8, _S90 + 24U, kernelContext_20);

#line 248
    float _S105 = wordFloat_0(source_8, _S90 + 25U, kernelContext_20);
    float weight_1 = weight_0 * cyDecalDistanceFade_0(_S103, _S104, _S105);

#line 249
    float _S106 = wordFloat_0(source_8, _S90 + 34U, kernelContext_20);

#line 249
    float weight_2;


    if(_S106 > 0.0)
    {

#line 252
        weight_2 = weight_1 * (1.0 - smoothstep(1.0 - _S106, 1.0, abs(_S100)));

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
    float2 _S107 = float2(0.5) ;


    float2 _S108 = float2(_S98, _S99) * _S107 + _S107;

#line 261
    uint _S109 = CyFrameDecalSource_word_1(source_8, _S90 + 29U, kernelContext_20);

#line 261
    float _S110 = wordFloat_0(source_8, _S90 + 30U, kernelContext_20);

#line 261
    float _S111 = wordFloat_0(source_8, _S90 + 31U, kernelContext_20);

#line 261
    uint _S112 = CyFrameDecalSource_word_1(source_8, _S90 + 35U, kernelContext_20);

#line 261
    uint _S113 = CyFrameDecalSource_word_1(source_8, _S90 + 32U, kernelContext_20);

#line 267
    thread float4 painted_0 = float4(1.0) ;
    if(_S113 != 4294967295U)
    {
        if((_S113 & 2147483648U) != 0U)
        {

#line 270
            float4 _S114 = CyFrameDecalSource_image_0(source_8, _S113 & 2147483647U, _S108, _S92, _S93, kernelContext_20);

            painted_0 = _S114;

#line 270
        }
        else
        {

#line 270
            float _S115 = CyFrameDecalSource_mask_0(source_8, _S113, _S108, kernelContext_20);

#line 276
            painted_0.w = _S115;

#line 270
        }

#line 268
    }

#line 280
    float _S116 = weight_2 * (cyDecalShapeCoverage_0(_S109, _S108, _S110, _S111, _S112) * painted_0.w);
    if(_S116 <= 0.0)
    {
        return;
    }

#line 283
    float3 _S117 = wordFloat3_0(source_8, _S90 + 16U, kernelContext_20);


    float3 _S118 = _S117 * painted_0.xyz;

#line 286
    float3 _S119 = wordFloat3_0(source_8, _S90 + 20U, kernelContext_20);

    float3 _S120 = surface_1->albedo_0;

#line 288
    float _S121 = wordFloat_0(source_8, _S90 + 7U, kernelContext_20);

#line 288
    surface_1->albedo_0 = mix(_S120, _S118, float3((_S116 * _S121)) );
    float _S122 = surface_1->roughness_0;

#line 289
    float _S123 = wordFloat_0(source_8, _S90 + 19U, kernelContext_20);

#line 289
    float _S124 = wordFloat_0(source_8, _S90 + 11U, kernelContext_20);

#line 289
    surface_1->roughness_0 = mix(_S122, _S123, _S116 * _S124);

    float _S125 = surface_1->metallic_0;

#line 291
    float _S126 = wordFloat_0(source_8, _S90 + 23U, kernelContext_20);

#line 291
    float _S127 = wordFloat_0(source_8, _S90 + 26U, kernelContext_20);

#line 291
    surface_1->metallic_0 = mix(_S125, _S126, _S116 * _S127);

    float3 _S128 = surface_1->emission_0;

#line 293
    float _S129 = wordFloat_0(source_8, _S90 + 27U, kernelContext_20);

#line 293
    surface_1->emission_0 = mix(_S128, _S119, float3((_S116 * _S129)) );

#line 293
    float _S130 = wordFloat_0(source_8, _S90 + 33U, kernelContext_20);

#line 293
    float _S131 = wordFloat_0(source_8, _S90 + 15U, kernelContext_20);

#line 301
    float _S132 = _S130 * _S131 * weight_2;
    if(_S132 > 0.0)
    {

        float2 _S133 = float2(0.00390625, 0.0);

        float2 _S134 = float2(0.0, 0.00390625);



        float3 _S135 = float3(_S132)  * (float3(((cyDecalShapeCoverage_0(_S109, _S108 + _S133, _S110, _S111, _S112) - cyDecalShapeCoverage_0(_S109, _S108 - _S133, _S110, _S111, _S112)) / 0.0078125 * (length(_S92) * 0.5)))  * normalize(_S92) + float3(((cyDecalShapeCoverage_0(_S109, _S108 + _S134, _S110, _S111, _S112) - cyDecalShapeCoverage_0(_S109, _S108 - _S134, _S110, _S111, _S112)) / 0.0078125 * (length(_S93) * 0.5)))  * normalize(_S93));


        surface_1->normal_0 = normalize(surface_1->normal_0 - (_S135 - surface_1->normal_0 * float3(dot(surface_1->normal_0, _S135)) ));

#line 302
    }

#line 316
    return;
}


#line 351
uint cyDecalTableListEntry_0(const CyFrameDecalSource_0 thread* source_9, uint index_10, KernelContext_0 thread* kernelContext_21)
{

#line 351
    uint _S136 = CyFrameDecalSource_word_0(source_9, index_10, kernelContext_21);

    return _S136;
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_0(const ClusterGrid_0 thread* grid_0, float viewDepth_0)
{

    return uint(clamp(log2(max(viewDepth_0, grid_0->nearPlane_0)) * grid_0->sliceScale_0 + grid_0->sliceBias_0, 0.0, float(grid_0->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_0(const ClusterGrid_0 thread* grid_1, uint2 pixel_0, uint2 renderExtent_0, float viewDepth_1)
{
    uint2 _S137 = grid_1->dimensions_0.xy;
    uint2 _S138 = min(uint2(float2(pixel_0) / float2(renderExtent_0) * float2(_S137)), _S137 - uint2(1U) );

#line 31
    uint _S139 = clusterSliceOf_0(grid_1, viewDepth_1);

#line 31
    return uint3(_S138, _S139);
}



uint clusterIndexOf_0(const ClusterGrid_0 thread* grid_2, uint3 coord_0)
{
    return coord_0.x + grid_2->dimensions_0.x * (coord_0.y + grid_2->dimensions_0.y * coord_0.z);
}


#line 323 "src/rendering/shaders/cy/decal.slang"
uint2 cyDecalTableList_0(const CyFrameDecalSource_0 thread* source_10, float3 relativePosition_3, float2 pixel_1, KernelContext_0 thread* kernelContext_22)
{

#line 323
)cy_msl",
    R"cy_msl(    uint _S140 = CyFrameDecalSource_word_1(source_10, 5U, kernelContext_22);

    if(_S140 == 0U)
    {
        return uint2(0U, 0U);
    }
    thread ClusterGrid_0 grid_3;

#line 329
    uint _S141 = CyFrameDecalSource_word_1(source_10, 8U, kernelContext_22);

#line 329
    uint _S142 = CyFrameDecalSource_word_1(source_10, 9U, kernelContext_22);

#line 329
    uint _S143 = CyFrameDecalSource_word_1(source_10, 10U, kernelContext_22);
    (&grid_3)->dimensions_0 = uint3(_S141, _S142, _S143);

#line 330
    uint _S144 = CyFrameDecalSource_word_1(source_10, 11U, kernelContext_22);
    (&grid_3)->maxLightsPerCluster_0 = _S144;

#line 331
    float _S145 = wordFloat_0(source_10, 12U, kernelContext_22);
    (&grid_3)->sliceScale_0 = _S145;

#line 332
    float _S146 = wordFloat_0(source_10, 13U, kernelContext_22);
    (&grid_3)->sliceBias_0 = _S146;

#line 333
    float _S147 = wordFloat_0(source_10, 14U, kernelContext_22);
    (&grid_3)->nearPlane_0 = _S147;

#line 334
    float _S148 = wordFloat_0(source_10, 15U, kernelContext_22);
    (&grid_3)->farPlane_0 = _S148;
    if(_S143 == 0U)
    {
        return uint2(0U, 0U);
    }

#line 338
    uint _S149 = CyFrameDecalSource_word_1(source_10, 16U, kernelContext_22);

#line 338
    uint _S150 = CyFrameDecalSource_word_1(source_10, 17U, kernelContext_22);

    uint2 _S151 = uint2(_S149, _S150);

#line 340
    float3 _S152 = wordFloat3_0(source_10, 18U, kernelContext_22);

#line 340
    float _S153 = wordFloat_0(source_10, 21U, kernelContext_22);
    float4 _S154 = float4(_S152, _S153);
    float _S155 = dot(_S154.xyz, relativePosition_3) + _S154.w;
    uint2 _S156 = uint2(pixel_1);

#line 343
    thread ClusterGrid_0 _S157 = grid_3;

#line 343
    uint3 _S158 = clusterCoordOf_0(&_S157, _S156, _S151, _S155);

#line 343
    thread ClusterGrid_0 _S159 = grid_3;

#line 343
    uint _S160 = clusterIndexOf_0(&_S159, _S158);

#line 343
    uint _S161 = CyFrameDecalSource_word_1(source_10, 6U, kernelContext_22);

    uint _S162 = _S161 + _S160 * 2U;

#line 345
    uint _S163 = CyFrameDecalSource_word_1(source_10, _S162, kernelContext_22);

#line 345
    uint _S164 = CyFrameDecalSource_word_1(source_10, _S162 + 1U, kernelContext_22);
    return uint2(_S163, _S164);
}


#line 141
uint cyDecalCount_0(const CyFrameDecalSource_0 thread* source_11, KernelContext_0 thread* kernelContext_23)
{

#line 141
    uint _S165 = CyFrameDecalSource_word_0(source_11, 0U, kernelContext_23);

#line 141
    uint _S166;

    if(_S165 == 1129923651U)
    {

#line 143
        uint _S167 = CyFrameDecalSource_word_0(source_11, 2U, kernelContext_23);

#line 143
        _S166 = _S167;

#line 143
    }
    else
    {

#line 143
        _S166 = 0U;

#line 143
    }

#line 143
    return _S166;
}


#line 534 "src/rendering/shaders/cy/frame.slang"
uint readMaterialUint_0(uint material_1, uint wordOffset_0, KernelContext_0 thread* kernelContext_24)
{
    return kernelContext_24->cyFrameView_0->materialWords_0[material_1 * kernelContext_24->cyFrameView_0->frame_0->counts_0.y + wordOffset_0];
}


#line 544
uint materialTextureSlot_0(uint material_2, uint wordOffset_1, KernelContext_0 thread* kernelContext_25)
{
    if(wordOffset_1 == 4294967295U)
    {
        return 4294967295U;
    }

#line 548
    uint _S168 = readMaterialUint_0(material_2, wordOffset_1, kernelContext_25);

    return _S168;
}


#line 438
float4 cyMaterialSampleTexture_0(uint bindlessIndex_4, float2 uv_12, KernelContext_0 thread* kernelContext_26)
{
    return ((kernelContext_26->cyFrameGlobals_0->textures_0[bindlessIndex_4]).sample((kernelContext_26->cyFrameGlobals_0->sampler_0), (uv_12)));
}


#line 744
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_4;
    float3 normal_1;
    float2 uv_13;
    [[flat]] uint drawIndex_0;
    float2 lightmapUv_0;
};


#line 618
float3 surfaceNormalOf_0(uint material_3, const CyForwardVertex_0 thread* input_0, KernelContext_0 thread* kernelContext_27)
{
    float3 _S169 = normalize(input_0->normal_1);

#line 620
    uint _S170 = materialTextureSlot_0(material_3, kernelContext_27->cyFrameView_0->frame_0->materialTextures_0.y, kernelContext_27);

    if(_S170 == 4294967295U)
    {
        return _S169;
    }

#line 624
    float2 _S171 = input_0->uv_13;

#line 624
    float4 _S172 = cyMaterialSampleTexture_0(_S170, input_0->uv_13, kernelContext_27);

    float3 _S173 = _S172.xyz * float3(2.0)  - float3(1.0) ;
    float3 _S174 = dfdx(input_0->relativePosition_4);

    float2 _S175 = dfdx(_S171);
    float2 _S176 = dfdy(_S171);
    float3 _S177 = cross(dfdy(input_0->relativePosition_4), _S169);
    float3 _S178 = cross(_S169, _S174);

#line 632
    float _S179;
    if((dot(_S174, _S177)) < 0.0)
    {

#line 633
        _S179 = -1.0;

#line 633
    }
    else
    {

#line 633
        _S179 = 1.0;

#line 633
    }
    float3 _S180 = (_S177 * float3(_S175.x)  + _S178 * float3(_S176.x) ) * float3(_S179) ;
    float3 _S181 = (_S177 * float3(_S175.y)  + _S178 * float3(_S176.y) ) * float3(_S179) ;
    float _S182 = max(dot(_S180, _S180), dot(_S181, _S181));
    if(_S182 <= 0.0)
    {
        return _S169;
    }
    float _S183 = rsqrt(_S182);
    return normalize(_S180 * float3((_S173.x * _S183))  - _S181 * float3((_S173.y * _S183))  + _S169 * float3(_S173.z) );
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


#line 524 "src/rendering/shaders/cy/frame.slang"
float3 readMaterialFloat3_0(uint material_4, uint wordOffset_2, KernelContext_0 thread* kernelContext_28)
{
    uint _S184 = material_4 * kernelContext_28->cyFrameView_0->frame_0->counts_0.y + wordOffset_2;
    return float3((as_type<float>((kernelContext_28->cyFrameView_0->materialWords_0[_S184]))), (as_type<float>((kernelContext_28->cyFrameView_0->materialWords_0[_S184 + 1U]))), (as_type<float>((kernelContext_28->cyFrameView_0->materialWords_0[_S184 + 2U]))));
}


#line 519
float readMaterialFloat_0(uint material_5, uint wordOffset_3, KernelContext_0 thread* kernelContext_29)
{
    return (as_type<float>((kernelContext_29->cyFrameView_0->materialWords_0[material_5 * kernelContext_29->cyFrameView_0->frame_0->counts_0.y + wordOffset_3])));
}


#line 580
Surface_0 surfaceOf_0(uint material_6, float3 tint_1, float2 uv_14, KernelContext_0 thread* kernelContext_30)
{
    thread Surface_0 surface_3 = defaultSurface_0();

#line 582
    float3 _S185 = readMaterialFloat3_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialOffsets_0.x, kernelContext_30);
    (&surface_3)->albedo_1 = _S185 * tint_1;

#line 583
    float _S186 = readMaterialFloat_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialOffsets_0.y, kernelContext_30);
    (&surface_3)->roughness_1 = clamp(_S186, 0.01999999955296516, 1.0);

#line 584
    float _S187 = readMaterialFloat_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialOffsets_0.z, kernelContext_30);
    (&surface_3)->metallic_1 = saturate(_S187);

#line 585
    float3 _S188 = readMaterialFloat3_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialOffsets_0.w, kernelContext_30);
    (&surface_3)->emission_1 = _S188;

#line 586
    uint _S189 = materialTextureSlot_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialTextures_0.x, kernelContext_30);


    if(_S189 != 4294967295U)
    {

#line 589
        float4 _S190 = cyMaterialSampleTexture_0(_S189, uv_14, kernelContext_30);

        (&surface_3)->albedo_1 = (&surface_3)->albedo_1 * _S190.xyz;

#line 589
    }

#line 589
    uint _S191 = materialTextureSlot_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialTextures_0.z, kernelContext_30);

#line 594
    if(_S191 != 4294967295U)
    {

#line 594
        float4 _S192 = cyMaterialSampleTexture_0(_S191, uv_14, kernelContext_30);

        float3 _S193 = _S192.xyz;
        (&surface_3)->occlusion_0 = _S193.x;
        (&surface_3)->roughness_1 = clamp((&surface_3)->roughness_1 * _S193.y, 0.01999999955296516, 1.0);
        (&surface_3)->metallic_1 = (&surface_3)->metallic_1 * _S193.z;

#line 594
    }

#line 594
    uint _S194 = materialTextureSlot_0(material_6, kernelContext_30->cyFrameView_0->frame_0->materialTextures_0.w, kernelContext_30);

#line 602
    if(_S194 != 4294967295U)
    {

#line 602
        float4 _S195 = cyMaterialSampleTexture_0(_S194, uv_14, kernelContext_30);

        (&surface_3)->emission_1 = (&surface_3)->emission_1 * _S195.xyz;

#line 602
    }



    return surface_3;
}


#line 1765
float2 lightmapCoordinate_0(uint address_0, float2 uv2_0, KernelContext_0 thread* kernelContext_31)
{
    float _S196 = float(kernelContext_31->cyFrameView_0->frame_0->lightmapLayout_0.x);

    float _S197 = float(kernelContext_31->cyFrameView_0->frame_0->lightmapLayout_0.z);

#line 1769
    float2 _S198 = float2(float(kernelContext_31->cyFrameView_0->frame_0->lightmapLayout_0.x / 128U)) ;

#line 1775
    return (float2(float(address_0 & 127U), float((address_0 >> 7U) & 127U)) * _S198 + float2(_S197)  + uv2_0 * (float2(float(((address_0 >> 14U) & 127U) + 1U), float(((address_0 >> 21U) & 127U) + 1U)) * _S198 - float2((2.0 * _S197)) ) + float2(0.0, float((address_0 >> 28U) - 1U) * _S196)) / float2(_S196, _S196 * float(kernelContext_31->cyFrameView_0->frame_0->lightmapLayout_0.y));
}


#line 1852
float3 lightmapDensityHue_0(bool lightmapped_0, float2 uv_15, float3 relativePosition_5, KernelContext_0 thread* kernelContext_32)
{
    if(!lightmapped_0)
    {
        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737);
    }


    float2 _S199 = uv_15 * float2(float(kernelContext_32->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_32->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_32->cyFrameView_0->frame_0->lightmapLayout_0.y));
    float2 _S200 = dfdx(_S199);

#line 1861
    float2 _S201 = dfdy(_S199);
    float3 _S202 = dfdx(relativePosition_5);
    float3 _S203 = dfdy(relativePosition_5);

    float _S204 = clamp(log2(max(sqrt(dot(_S200, _S200) + dot(_S201, _S201)) / max(sqrt(dot(_S202, _S202) + dot(_S203, _S203)), 9.99999971718068537e-10), 9.99999971718068537e-10) / max((as_type<float>((kernelContext_32->cyFrameView_0->frame_0->lightmapDebug_0.y))), 9.99999997475242708e-07)), -1.0, 1.0);

#line 1865
    float3 _S205;
    if(_S204 < 0.0)
    {

#line 1866
        _S205 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(0.10000000149011612, 0.25, 1.0), float3(- _S204) );

#line 1866
    }
    else
    {

#line 1866
        _S205 = mix(float3(0.10000000149011612, 0.89999997615814209, 0.20000000298023224), float3(1.0, 0.15000000596046448, 0.10000000149011612), float3(_S204) );

#line 1866
    }

    uint2 _S206 = uint2(floor(_S199));
    if(((_S206.x + _S206.y) & 1U) == 0U)
    {
    }
    else
    {

#line 1869
        _S205 = _S205 * float3(0.55000001192092896) ;

#line 1869
    }

#line 1869
    return _S205;
}


#line 1836
float frameExposureStops_0(KernelContext_0 thread* kernelContext_33)
{

    return kernelContext_33->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 1836
float frameExposureStops_1(KernelContext_0 thread* kernelContext_34)
{

    return kernelContext_34->cyFrameGlobals_0->globals_0->exposureStops_0;
}


#line 1847
float3 lightmapDensityColour_0(bool lightmapped_1, float2 uv_16, float3 relativePosition_6, KernelContext_0 thread* kernelContext_35)
{

#line 1847
    float3 _S207 = lightmapDensityHue_0(lightmapped_1, uv_16, relativePosition_6, kernelContext_35);

#line 1847
    float _S208 = frameExposureStops_1(kernelContext_35);

    return _S207 * float3(exp2(- _S208)) ;
}


#line 1874
float3 lightmapChartColour_0(bool lightmapped_2, uint address_1, float2 uv_17, KernelContext_0 thread* kernelContext_36)
{
    if(!lightmapped_2)
    {

#line 1876
        float _S209 = frameExposureStops_0(kernelContext_36);

        return float3(0.18000000715255737, 0.18000000715255737, 0.18000000715255737) * float3(exp2(- _S209)) ;
    }



    float _S210 = float(((address_1 * 2654435761U) ^ (address_1 >> 15U)) >> 8U) * 3.5762786865234375e-07;
    float _S211 = fract(_S210);
    uint _S212 = uint(_S210) % 6U;
    float _S213 = 0.89999997615814209 * (1.0 - 0.64999997615814209 * (1.0 - _S211));

#line 1886
    float3 _S214 = float3(0.89999997615814209, _S213, 0.31499999761581421);

#line 1886
    float3 colour_0;
    if(_S212 == 1U)
    {

#line 1887
        colour_0 = float3(0.89999997615814209 * (1.0 - 0.64999997615814209 * _S211), 0.89999997615814209, 0.31499999761581421);

#line 1887
    }
    else
    {

#line 1887
        colour_0 = _S214;

#line 1887
    }
    if(_S212 == 2U)
    {

#line 1888
        colour_0 = float3(0.31499999761581421, 0.89999997615814209, _S213);

#line 1888
    }
    if(_S212 == 3U)
    {

#line 1889
        colour_0 = float3(0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S211), 0.89999997615814209);

#line 1889
    }
    if(_S212 == 4U)
    {

#line 1890
        colour_0 = float3(_S213, 0.31499999761581421, 0.89999997615814209);

#line 1890
    }
    if(_S212 == 5U)
    {

#line 1891
        colour_0 = float3(0.89999997615814209, 0.31499999761581421, 0.89999997615814209 * (1.0 - 0.64999997615814209 * _S211));

#line 1891
    }


    uint2 _S215 = uint2(floor(uv_17 * float2(float(kernelContext_36->cyFrameView_0->frame_0->lightmapLayout_0.x), float(kernelContext_36->cyFrameView_0->frame_0->lightmapLayout_0.x * kernelContext_36->cyFrameView_0->frame_0->lightmapLayout_0.y))));

#line 1894
    float _S216;
    if(((_S215.x + _S215.y) & 1U) == 0U)
    {

#line 1895
        _S216 = 1.0;

#line 1895
    }
    else
    {

#line 1895
        _S216 = 0.69999998807907104;

#line 1895
    }
    float3 _S217 = colour_0 * float3(_S216) ;

#line 1896
    float _S218 = frameExposureStops_0(kernelContext_36);

#line 1896
    return _S217 * float3(exp2(- _S218)) ;
}


#line 21 "src/rendering/shaders/cy/cluster.slang"
uint clusterSliceOf_1(const ClusterGrid_0 constant* grid_4, float viewDepth_2)
{

    return uint(clamp(log2(max(viewDepth_2, grid_4->nearPlane_0)) * grid_4->sliceScale_0 + grid_4->sliceBias_0, 0.0, float(grid_4->dimensions_0.z - 1U)));
}


uint3 clusterCoordOf_1(const ClusterGrid_0 constant* grid_5, uint2 pixel_2, uint2 renderExtent_1, float viewDepth_3)
{
    uint2 _S219 = grid_5->dimensions_0.xy;
    uint2 _S220 = min(uint2(float2(pixel_2) / float2(renderExtent_1) * float2(_S219)), _S219 - uint2(1U) );

#line 31
    uint _S221 = clusterSliceOf_1(grid_5, viewDepth_3);

#line 31
    return uint3(_S220, _S221);
}



uint clusterIndexOf_1(const ClusterGrid_0 constant* grid_6, uint3 coord_1)
{
    return coord_1.x + grid_6->dimensions_0.x * (coord_1.y + grid_6->dimensions_0.y * coord_1.z);
}


#line 511 "src/rendering/shaders/cy/frame.slang"
float viewDepthOf_0(float3 relative_0, KernelContext_0 thread* kernelContext_37)
{



    return - dot(kernelContext_37->cyFrameView_0->frame_0->relativeToViewRow2_0, float4(relative_0, 1.0));
}


#line 1667
void applyFrameDecals_0(Surface_0 thread* surface_4, float3 thread* normal_3, float3 relativePosition_7, float2 fragmentCentre_0, uint receiverChannels_0, KernelContext_0 thread* kernelContext_38)
{

    thread CyFrameDecalSource_0 source_12;
    (&source_12)->acrossX_0 = dfdx(relativePosition_7);
    (&source_12)->acrossY_0 = dfdy(relativePosition_7);
    thread CyDecalReceiver_0 receiver_5;
    (&receiver_5)->relativePosition_2 = relativePosition_7;
)cy_msl",
    R"cy_msl(    (&receiver_5)->geometricNormal_0 = *normal_3;
    (&receiver_5)->eyeDistance_0 = length(relativePosition_7);
    (&receiver_5)->channels_0 = receiverChannels_0;
    thread CyDecalSurface_0 decalled_0;
    (&decalled_0)->albedo_0 = surface_4->albedo_1;
    (&decalled_0)->roughness_0 = surface_4->roughness_1;
    (&decalled_0)->metallic_0 = surface_4->metallic_1;
    (&decalled_0)->emission_0 = surface_4->emission_1;
    (&decalled_0)->normal_0 = *normal_3;

#line 1688
    uint _S222 = kernelContext_38->cyFrameView_0->frame_0->decalControl_0.z;

#line 1688
    thread CyFrameDecalSource_0 _S223 = source_12;

#line 1688
    uint _S224 = cyDecalCount_0(&_S223, kernelContext_38);


    uint2 _S225 = uint2(0U, _S224);

#line 1691
    uint2 list_0;

#line 1691
    uint mode_0;
    if((_S222 & 2U) != 0U)
    {

#line 1692
        list_0 = _S225;

#line 1692
        mode_0 = 0U;

#line 1692
    }
    else
    {

        if((_S222 & 1U) != 0U)
        {

            if(_S224 != 0U)
            {

#line 1699
                thread CyFrameDecalSource_0 _S226 = source_12;

#line 1699
                uint2 _S227 = cyDecalTableList_0(&_S226, relativePosition_7, fragmentCentre_0, kernelContext_38);

#line 1699
                list_0 = _S227;

#line 1699
            }
            else
            {

#line 1699
                list_0 = uint2(0U) ;

#line 1699
            }

#line 1699
            mode_0 = 1U;

#line 1696
        }
        else
        {

#line 1696
            bool _S228;

#line 1701
            if((kernelContext_38->cyFrameView_0->frame_0->counts_0.w) != 0U)
            {

#line 1701
                _S228 = ((&kernelContext_38->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) != 0U;

#line 1701
            }
            else
            {

#line 1701
                _S228 = false;

#line 1701
            }

#line 1701
            if(_S228)
            {
                uint2 _S229 = uint2(kernelContext_38->cyFrameView_0->frame_0->extentAndInverse_0.xy);
                uint2 _S230 = uint2(fragmentCentre_0);

#line 1704
                float _S231 = viewDepthOf_0(relativePosition_7, kernelContext_38);

#line 1704
                uint3 _S232 = clusterCoordOf_1(&kernelContext_38->cyFrameView_0->frame_0->clusterGrid_0, _S230, _S229, _S231);

#line 1704
                uint _S233 = clusterIndexOf_1(&kernelContext_38->cyFrameView_0->frame_0->clusterGrid_0, _S232);

#line 1704
                list_0 = kernelContext_38->cyFrameView_0->clusterHeaders_0[_S233 * kernelContext_38->cyFrameView_0->frame_0->counts_0.z + 1U];

#line 1704
                mode_0 = 2U;

#line 1701
            }
            else
            {

#line 1701
                list_0 = _S225;

#line 1701
                mode_0 = 0U;

#line 1701
            }

#line 1696
        }

#line 1692
    }

#line 1692
    uint slot_4 = 0U;

#line 1712
    for(;;)
    {

#line 1712
        if(slot_4 < (list_0.y))
        {
        }
        else
        {

#line 1712
            break;
        }

#line 1712
        uint rank_1;


        if(mode_0 == 1U)
        {
            uint _S234 = list_0.x + slot_4;

#line 1717
            thread CyFrameDecalSource_0 _S235 = source_12;

#line 1717
            uint _S236 = cyDecalTableListEntry_0(&_S235, _S234, kernelContext_38);

#line 1717
            rank_1 = _S236;

#line 1715
        }
        else
        {

            if(mode_0 == 2U)
            {

#line 1719
                rank_1 = kernelContext_38->cyFrameView_0->clusterIndices_0[list_0.x + slot_4];

#line 1719
            }
            else
            {

#line 1719
                rank_1 = slot_4;

#line 1719
            }

#line 1715
        }

#line 1723
        if(rank_1 < _S224)
        {

#line 1723
            thread CyFrameDecalSource_0 _S237 = source_12;

#line 1723
            thread CyDecalReceiver_0 _S238 = receiver_5;

#line 1723
            cyApplyDecal_0(&_S237, rank_1, &_S238, &decalled_0, kernelContext_38);

#line 1723
        }

#line 1712
        slot_4 = slot_4 + 1U;

#line 1712
    }

#line 1729
    surface_4->albedo_1 = (&decalled_0)->albedo_0;
    surface_4->roughness_1 = clamp((&decalled_0)->roughness_0, 0.01999999955296516, 1.0);
    surface_4->metallic_1 = saturate((&decalled_0)->metallic_0);
    surface_4->emission_1 = (&decalled_0)->emission_0;
    *normal_3 = (&decalled_0)->normal_0;
    return;
}


#line 1120
struct CyBakedLights_0
{
    bool active_0;
    float4 mask_0;
};


#line 1808
CyBakedLights_0 bakedLightsOf_0(bool lightmapped_3, float2 uv_18, KernelContext_0 thread* kernelContext_39)
{
    thread CyBakedLights_0 baked_0;
    (&baked_0)->active_0 = lightmapped_3;
    (&baked_0)->mask_0 = float4(1.0) ;

#line 1812
    bool _S239;
    if(lightmapped_3)
    {

#line 1813
        _S239 = (kernelContext_39->cyFrameView_0->frame_0->lightmapLayout_0.w) != 4294967295U;

#line 1813
    }
    else
    {

#line 1813
        _S239 = false;

#line 1813
    }

#line 1813
    if(_S239)
    {

#line 1813
        float4 _S240 = cyMaterialSampleTexture_0(kernelContext_39->cyFrameView_0->frame_0->lightmapLayout_0.w, uv_18, kernelContext_39);

        (&baked_0)->mask_0 = _S240;

#line 1813
    }



    return baked_0;
}


#line 480
float4 transformToClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_40)
{
    float4 _S241 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_40->cyFrameView_0->frame_0->relativeToClipRow0_0, _S241), dot(kernelContext_40->cyFrameView_0->frame_0->relativeToClipRow1_0, _S241), dot(kernelContext_40->cyFrameView_0->frame_0->relativeToClipRow2_0, _S241), dot(kernelContext_40->cyFrameView_0->frame_0->relativeToClipRow3_0, _S241));
}


#line 1308
float2 frameClusterPixel_0(uint instanceFlags_0, float3 relativePosition_8, float2 fragmentCentre_1, KernelContext_0 thread* kernelContext_41)
{
    if((instanceFlags_0 & 256U) == 0U)
    {
        return fragmentCentre_1;
    }

#line 1312
    float4 _S242 = transformToClip_0(relativePosition_8, kernelContext_41);


    float _S243 = _S242.w;

#line 1315
    bool _S244;

#line 1315
    if(_S243 <= 0.0)
    {

#line 1315
        _S244 = true;

#line 1315
    }
    else
    {

#line 1315
        float _S245 = viewDepthOf_0(relativePosition_8, kernelContext_41);

#line 1315
        _S244 = _S245 < ((&kernelContext_41->cyFrameView_0->frame_0->clusterGrid_0)->nearPlane_0);

#line 1315
    }

#line 1315
    if(_S244)
    {
        return float2(-1.0, -1.0);
    }
    float2 _S246 = _S242.xy / float2(_S243) ;
    float _S247 = _S246.x;

#line 1320
    if((abs(_S247)) > 1.0)
    {

#line 1320
        _S244 = true;

#line 1320
    }
    else
    {

#line 1320
        _S244 = (abs(_S246.y)) > 1.0;

#line 1320
    }

#line 1320
    if(_S244)
    {
        return float2(-1.0, -1.0);
    }
    return float2(_S247 * 0.5 + 0.5, 0.5 - _S246.y * 0.5) * kernelContext_41->cyFrameView_0->frame_0->extentAndInverse_0.xy;
}


#line 1040
float3 receiverPlane_0(float3 relativePosition_9, float3 fallback_0)
{
    float3 _S248 = cross(dfdx(relativePosition_9), dfdy(relativePosition_9));
    float _S249 = dot(_S248, _S248);

#line 1043
    float3 _S250;
    if(_S249 > 0.0)
    {

#line 1044
        _S250 = _S248 * float3(rsqrt(_S249)) ;

#line 1044
    }
    else
    {

#line 1044
        _S250 = fallback_0;

#line 1044
    }

#line 1044
    return _S250;
}


#line 1058
struct CySpotReceiver_0
{
    bool active_1;
    float3 plane_0;
    float3 normal_4;
};


#line 1144
CySpotReceiver_0 spotReceiverOf_0(uint instanceFlags_1, float3 relativePosition_10, float3 normal_5, KernelContext_0 thread* kernelContext_42)
{
    thread CySpotReceiver_0 receiver_6;

#line 1146
    bool _S251;
    if((kernelContext_42->cyFrameView_0->frame_0->spotShadowControl_0.y) != 0U)
    {

#line 1147
        _S251 = (instanceFlags_1 & 8U) != 0U;

#line 1147
    }
    else
    {

#line 1147
        _S251 = false;

#line 1147
    }

#line 1147
    (&receiver_6)->active_1 = _S251;

    (&receiver_6)->plane_0 = normal_5;
    (&receiver_6)->normal_4 = normal_5;
    if(_S251)
    {
        (&receiver_6)->plane_0 = receiverPlane_0(relativePosition_10, normal_5);

#line 1151
    }



    return receiver_6;
}


#line 61 "src/rendering/shaders/cy/light.slang"
float distanceAttenuation_0(float distanceSquared_0, float range_1)
{
    float _S252 = distanceSquared_0 / max(range_1 * range_1, 9.99999997475242708e-07);
    float _S253 = saturate(1.0 - _S252 * _S252);
    return _S253 * _S253 / max(distanceSquared_0, 0.00009999999747379);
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
    uint _S254 = light_0->kind_0;
    if((light_0->kind_0) == 0U)
    {
        (&result_4)->direction_1 = - light_0->direction_0;
        (&result_4)->attenuation_0 = 1.0;
        (&result_4)->illuminance_0 = light_0->color_0 * float3(light_0->intensity_0) ;
        return result_4;
    }

    float3 _S255 = light_0->positionRelativeToCamera_0 - surfaceRelativeToCamera_0;
    float _S256 = dot(_S255, _S255);
    (&result_4)->direction_1 = _S255 * float3(rsqrt(max(_S256, 9.99999993922529029e-09))) ;
    (&result_4)->attenuation_0 = distanceAttenuation_0(_S256, light_0->range_0);

    if(_S254 == 2U)
    {

        float _S257 = saturate(dot(- (&result_4)->direction_1, light_0->direction_0) * light_0->spotScaleBias_0.x + light_0->spotScaleBias_0.y);
        (&result_4)->attenuation_0 = (&result_4)->attenuation_0 * (_S257 * _S257);

#line 84
    }
    else
    {



        if(_S254 == 3U)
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


#line 830 "src/rendering/shaders/cy/frame.slang"
struct CySunMaps_0
{
    uint count_3;
    uint index_11;
    float next_0;
};


CySunMaps_0 cySunShadowMaps_0(float3 relativePosition_11, KernelContext_0 thread* kernelContext_43)
{
    thread CySunMaps_0 maps_0;
    uint _S258 = min((kernelContext_43->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U);

#line 841
    (&maps_0)->count_3 = _S258;
    (&maps_0)->index_11 = _S258;
    (&maps_0)->next_0 = 0.0;
    float _S259 = length(relativePosition_11);

#line 844
    uint candidate_0 = 0U;
    for(;;)
    {

#line 845
        if(candidate_0 < ((&maps_0)->count_3))
        {
        }
        else
        {

#line 845
            break;
        }
        float _S260 = kernelContext_43->cyFrameView_0->frame_0->sunCascades_0[candidate_0].w;
        if(_S259 < _S260)
        {
            float _S261 = max(_S260 * kernelContext_43->cyFrameView_0->frame_0->sunCascadeBlend_0.x, 0.00100000004749745);
            (&maps_0)->next_0 = saturate((_S259 - (_S260 - _S261)) / _S261);
            if((candidate_0 + 1U) == ((&maps_0)->count_3))
            {
                (&maps_0)->next_0 = 1.0 - (1.0 - (&maps_0)->next_0) * kernelContext_43->cyFrameView_0->frame_0->sunCascadeBlend_0.y;

#line 852
            }



            (&maps_0)->index_11 = candidate_0;
            break;
        }

#line 845
        candidate_0 = candidate_0 + 1U;

#line 845
    }

#line 860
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




CySunPlace_0 cySunPlace_0(uint map_0, float3 relativePosition_12, KernelContext_0 thread* kernelContext_44)
{
    float4 _S262 = float4(relativePosition_12, 1.0);
    float2 at_0 = float2(dot(kernelContext_44->cyFrameView_0->frame_0->shadowToClipRow0_0, _S262), dot(kernelContext_44->cyFrameView_0->frame_0->shadowToClipRow1_0, _S262));
    thread CySunPlace_0 place_0;
    uint _S263 = kernelContext_44->cyFrameView_0->frame_0->sunCascadeControl_0.y;
    uint side_1 = kernelContext_44->cyFrameView_0->frame_0->shadowControl_0.z;

    float _S264 = 0.5 / float(max(side_1, 1U));

#line 885
    uint corner_2;

#line 885
    uint side_2;

#line 885
    float texelDepth_1;

#line 885
    float2 at_1;
    if(map_0 < (min((kernelContext_44->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 255U, 4U)))
    {

        float _S265 = kernelContext_44->cyFrameView_0->frame_0->sunCascades_0[map_0].x;

#line 889
        float2 _S266 = at_0 * float2(_S265)  + kernelContext_44->cyFrameView_0->frame_0->sunCascades_0[map_0].yz;

        uint side_3 = kernelContext_44->cyFrameView_0->frame_0->sunCascadeControl_0.z;
        float _S267 = 0.5 / (_S265 * float(max(side_3, 1U)));

#line 892
        corner_2 = kernelContext_44->cyFrameView_0->frame_0->sunCascadeCorners_0[map_0];

#line 892
        side_2 = side_3;

#line 892
        texelDepth_1 = _S267;

#line 892
        at_1 = _S266;

#line 886
    }
    else
    {

#line 886
        corner_2 = _S263;

#line 886
        side_2 = side_1;

#line 886
        texelDepth_1 = _S264;

#line 886
        at_1 = at_0;

#line 886
    }

#line 894
    (&place_0)->corner_1 = int2(int(corner_2 & 65535U), int(corner_2 >> 16U));
    (&place_0)->side_0 = int(side_2);
    (&place_0)->texelDepth_0 = texelDepth_1;
    (&place_0)->inside_0 = all((abs(at_1)) <= (float2(1.0) ));

#line 897
    float2 _S268 = float2(0.5) ;
    (&place_0)->texel_3 = (float2(at_1.x, - at_1.y) * _S268 + _S268) * float2(float(side_2))  - _S268;
    (&place_0)->reference_0 = dot(kernelContext_44->cyFrameView_0->frame_0->shadowToClipRow2_0, _S262) + 2.0 * texelDepth_1;
    return place_0;
}


#line 454
float4 cyMaterialLoadTexture_0(uint bindlessIndex_5, uint2 texel_4, KernelContext_0 thread* kernelContext_45)
{
    int3 _S269 = int3(int2(texel_4), int(0));

#line 456
    return ((kernelContext_45->cyFrameGlobals_0->textures_0[bindlessIndex_5]).read(vec<uint,2>(((_S269)).xy), uint(((_S269)).z)));
}


#line 904
float cySunDepth_0(const CySunPlace_0 thread* place_1, int2 texel_5, KernelContext_0 thread* kernelContext_46)
{
    int _S270 = place_1->side_0 - int(1);

#line 906
    float4 _S271 = cyMaterialLoadTexture_0(kernelContext_46->cyFrameView_0->frame_0->shadowControl_0.x, uint2(place_1->corner_1 + clamp(texel_5, int2(int(0), int(0)), int2(_S270, _S270))), kernelContext_46);
    return _S271.x;
}


float sunMapVisibility_0(uint map_1, float3 relativePosition_13, KernelContext_0 thread* kernelContext_47)
{

#line 911
    CySunPlace_0 _S272 = cySunPlace_0(map_1, relativePosition_13, kernelContext_47);


    if(!_S272.inside_0)
    {
        return 1.0;
    }
    float2 _S273 = floor(_S272.texel_3);
    float2 _S274 = _S272.texel_3 - _S273;
    float _S275 = _S274.x;

#line 920
    float4 _S276 = float4(3.0) ;

#line 920
    float4 _S277 = float4(1.0 - _S275, 1.0, 1.0, _S275) / _S276;
    float _S278 = _S274.y;

#line 921
    float4 _S279 = float4(1.0 - _S278, 1.0, 1.0, _S278) / _S276;

#line 921
    int y_0 = int(0);

#line 921
    float visible_0 = 0.0;

    for(;;)
    {

#line 923
        if(y_0 < int(4))
        {
        }
        else
        {

#line 923
            break;
        }

#line 923
        int x_0 = int(0);

        for(;;)
        {

#line 925
            if(x_0 < int(4))
            {
            }
            else
            {

#line 925
                break;
            }
            int2 _S280 = int2(_S273) + int2(x_0 - int(1), y_0 - int(1));

#line 927
            thread CySunPlace_0 _S281 = _S272;

#line 927
            float _S282 = cySunDepth_0(&_S281, _S280, kernelContext_47);

#line 927
            float _S283;
            if((_S272.reference_0) >= _S282)
            {

#line 928
                _S283 = _S277[x_0] * _S279[y_0];

#line 928
            }
            else
            {

#line 928
                _S283 = 0.0;

#line 928
            }

)cy_msl",
    R"cy_msl(#line 928
            float visible_1 = visible_0 + _S283;

#line 925
            x_0 = x_0 + int(1);

#line 925
            visible_0 = visible_1;

#line 925
        }

#line 923
        y_0 = y_0 + int(1);

#line 923
    }

#line 931
    return visible_0;
}

float sunCascadeVisibility_0(float3 relativePosition_14, float3 normal_6, KernelContext_0 thread* kernelContext_48)
{

#line 934
    CySunMaps_0 _S284 = cySunShadowMaps_0(relativePosition_14, kernelContext_48);


    float3 _S285 = relativePosition_14 + normal_6 * float3(0.00499999988824129) ;

#line 937
    uint step_0 = 0U;

#line 937
    float visible_2 = 0.0;



    for(;;)
    {

#line 941
        if(step_0 < 2U)
        {
        }
        else
        {

#line 941
            break;
        }

#line 941
        float _S286;

        if(step_0 == 0U)
        {

#line 943
            _S286 = 1.0 - _S284.next_0;

#line 943
        }
        else
        {

#line 943
            _S286 = _S284.next_0;

#line 943
        }
        if(_S286 > 0.0)
        {

#line 944
            float _S287 = sunMapVisibility_0(_S284.index_11 + step_0, _S285, kernelContext_48);

#line 944
            visible_2 = visible_2 + _S286 * _S287;

#line 944
        }

#line 941
        step_0 = step_0 + 1U;

#line 941
    }

#line 949
    return visible_2;
}


#line 487
float4 transformToShadowClip_0(float3 relative_2, KernelContext_0 thread* kernelContext_49)
{
    float4 _S288 = float4(relative_2, 1.0);
    return float4(dot(kernelContext_49->cyFrameView_0->frame_0->shadowToClipRow0_0, _S288), dot(kernelContext_49->cyFrameView_0->frame_0->shadowToClipRow1_0, _S288), dot(kernelContext_49->cyFrameView_0->frame_0->shadowToClipRow2_0, _S288), dot(kernelContext_49->cyFrameView_0->frame_0->shadowToClipRow3_0, _S288));
}


#line 98 "src/rendering/shaders/cy/shadow.slang"
float shadowDiscRotation_0(float2 pixel_3)
{

    return fract(52.98291778564453125 * fract(dot(pixel_3, float2(0.06711056083440781, 0.00583714991807938)))) * 6.28318548202514648;
}


#line 793 "src/rendering/shaders/cy/frame.slang"
float softShadowVisibility_0(float2 uv_19, float reference_1, float2 pixel_4, KernelContext_0 thread* kernelContext_50)
{
    thread CyFrameShadowMap_0 map_2;
    (&map_2)->slot_1 = kernelContext_50->cyFrameView_0->frame_0->shadowControl_0.x;
    thread PcssShape_0 shape_4;
    (&shape_4)->penumbraPerDepth_0 = kernelContext_50->cyFrameView_0->frame_0->softShadowShape_0.x;
    (&shape_4)->minRadius_0 = kernelContext_50->cyFrameView_0->frame_0->softShadowShape_0.y;
    (&shape_4)->maxRadius_0 = kernelContext_50->cyFrameView_0->frame_0->softShadowShape_0.z;
    (&shape_4)->blockerTaps_0 = int(max(kernelContext_50->cyFrameView_0->frame_0->softShadowControl_0.z, 1U));
    (&shape_4)->filterTaps_0 = int(max(kernelContext_50->cyFrameView_0->frame_0->softShadowControl_0.w, 1U));
    float _S289 = shadowDiscRotation_0(pixel_4);

#line 803
    thread CyFrameShadowMap_0 _S290 = map_2;

#line 803
    thread PcssShape_0 _S291 = shape_4;

#line 803
    float _S292 = pcssVisibility_0(&_S290, uv_19, reference_1, &_S291, _S289, kernelContext_50);

#line 803
    return _S292;
}


#line 980
float directionalShadowVisibility_0(float3 relativePosition_15, float3 normal_7, float2 fragmentCentre_2, KernelContext_0 thread* kernelContext_51)
{

#line 980
    bool _S293;

    if((kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.w) == 0U)
    {

#line 982
        _S293 = true;

#line 982
    }
    else
    {

#line 982
        _S293 = (kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.x) == 4294967295U;

#line 982
    }

#line 982
    if(_S293)
    {
        return 1.0;
    }
    if(((kernelContext_51->cyFrameView_0->frame_0->sunCascadeControl_0.x) & 2147483648U) != 0U)
    {

#line 986
        float _S294 = sunCascadeVisibility_0(relativePosition_15, normal_7, kernelContext_51);

        return _S294;
    }

#line 988
    float4 _S295 = transformToShadowClip_0(relativePosition_15 + normal_7 * float3(0.00499999988824129) , kernelContext_51);


    float _S296 = _S295.w;

#line 991
    if(_S296 <= 0.0)
    {
        return 1.0;
    }
    float3 _S297 = _S295.xyz / float3(_S296) ;
    float _S298 = _S297.x * 0.5 + 0.5;

#line 996
    float _S299 = 0.5 - _S297.y * 0.5;

#line 996
    float2 _S300 = float2(_S298, _S299);
    if(_S298 < 0.0)
    {

#line 997
        _S293 = true;

#line 997
    }
    else
    {

#line 997
        _S293 = _S298 > 1.0;

#line 997
    }

#line 997
    if(_S293)
    {

#line 997
        _S293 = true;

#line 997
    }
    else
    {

#line 997
        _S293 = _S299 < 0.0;

#line 997
    }

#line 997
    if(_S293)
    {

#line 997
        _S293 = true;

#line 997
    }
    else
    {

#line 997
        _S293 = _S299 > 1.0;

#line 997
    }

#line 997
    if(_S293)
    {
        return 1.0;
    }
    float _S301 = 1.0 / float(max(kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.z, 1U));
    float _S302 = _S297.z + 0.00050000002374873;
    if(((kernelContext_51->cyFrameView_0->frame_0->softShadowControl_0.x) & 1U) != 0U)
    {

#line 1003
        float _S303 = softShadowVisibility_0(_S300, _S302, fragmentCentre_2, kernelContext_51);

        return _S303;
    }

#line 1005
    int y_1 = int(-1);

#line 1005
    float visible_3 = 0.0;


    for(;;)
    {

#line 1008
        if(y_1 <= int(1))
        {
        }
        else
        {

#line 1008
            break;
        }

#line 1008
        int x_1 = int(-1);

        for(;;)
        {

#line 1010
            if(x_1 <= int(1))
            {
            }
            else
            {

#line 1010
                break;
            }

#line 1010
            float4 _S304 = cyMaterialSampleTextureLevel_0(kernelContext_51->cyFrameView_0->frame_0->shadowControl_0.x, _S300 + float2(float(x_1), float(y_1)) * float2(_S301) , 0.0, kernelContext_51);

#line 1010
            float _S305;



            if(_S302 >= (_S304.x))
            {

#line 1014
                _S305 = 1.0;

#line 1014
            }
            else
            {

#line 1014
                _S305 = 0.0;

#line 1014
            }

#line 1014
            float visible_4 = visible_3 + _S305;

#line 1010
            x_1 = x_1 + int(1);

#line 1010
            visible_3 = visible_4;

#line 1010
        }

#line 1008
        y_1 = y_1 + int(1);

#line 1008
    }

#line 1017
    return visible_3 / 9.0;
}


#line 809
float contactShadowVisibility_0(float2 fragmentCentre_3, KernelContext_0 thread* kernelContext_52)
{

#line 809
    bool _S306;

    if(((kernelContext_52->cyFrameView_0->frame_0->softShadowControl_0.x) & 2U) == 0U)
    {

#line 811
        _S306 = true;

#line 811
    }
    else
    {

#line 811
        _S306 = (kernelContext_52->cyFrameView_0->frame_0->softShadowControl_0.y) == 4294967295U;

#line 811
    }

#line 811
    if(_S306)
    {

        return 1.0;
    }

#line 814
    float4 _S307 = cyMaterialSampleTextureLevel_0(kernelContext_52->cyFrameView_0->frame_0->softShadowControl_0.y, fragmentCentre_3 * kernelContext_52->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_52);


    return _S307.x;
}


#line 1253
float frameContactVisibility_0(uint instanceFlags_2, float2 fragmentCentre_4, KernelContext_0 thread* kernelContext_53)
{

#line 1253
    bool _S308;

    if((instanceFlags_2 & 256U) != 0U)
    {

#line 1255
        _S308 = ((kernelContext_53->cyFrameView_0->frame_0->viewmodelControl_0.x) & 1U) == 0U;

#line 1255
    }
    else
    {

#line 1255
        _S308 = false;

#line 1255
    }

#line 1255
    if(_S308)
    {

        return 1.0;
    }

#line 1258
    float _S309 = contactShadowVisibility_0(fragmentCentre_4, kernelContext_53);

    return _S309;
}


#line 1128
float bakedLightFactor_0(uint index_12, float4 mask_1, KernelContext_0 thread* kernelContext_54)
{

#line 1128
    bool _S310;

    if(index_12 < 128U)
    {

#line 1130
        _S310 = (((kernelContext_54->cyFrameView_0->frame_0->lightmapDirectLights_0[index_12 >> 5U]) >> (index_12 & 31U)) & 1U) != 0U;

#line 1130
    }
    else
    {

#line 1130
        _S310 = false;

#line 1130
    }

#line 1130
    if(_S310)
    {
        return 0.0;
    }

#line 1132
    uint channel_0 = 0U;

    for(;;)
    {

#line 1134
        if(channel_0 < 4U)
        {
        }
        else
        {

#line 1134
            break;
        }
        if((kernelContext_54->cyFrameView_0->frame_0->lightmapShadowLights_0[channel_0]) == index_12)
        {
            return mask_1[channel_0];
        }

#line 1134
        channel_0 = channel_0 + 1U;

#line 1134
    }

#line 1141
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
    float _S311 = roughness_2 * roughness_2;
    float _S312 = _S311 * _S311;
    float _S313 = normalDotHalf_0 * normalDotHalf_0 * (_S312 - 1.0) + 1.0;
    return _S312 / max(3.14159274101257324 * _S313 * _S313, 1.00000001168609742e-07);
}


float visibilitySmithGgxCorrelated_0(float normalDotView_0, float normalDotLight_0, float roughness_3)
{

    float _S314 = roughness_3 * roughness_3;
    float _S315 = _S314 * _S314;
    float _S316 = 1.0 - _S315;



    return 0.5 / max(normalDotLight_0 * sqrt(normalDotView_0 * normalDotView_0 * _S316 + _S315) + normalDotView_0 * sqrt(normalDotLight_0 * normalDotLight_0 * _S316 + _S315), 1.00000001168609742e-07);
}

float3 fresnelSchlick_0(float3 f0_0, float viewDotHalf_0)
{

    return f0_0 + (float3(1.0)  - f0_0) * float3(pow(saturate(1.0 - viewDotHalf_0), 5.0)) ;
}


#line 45
float3 specularGgx_0(float3 normal_8, float3 view_0, float3 light_1, float roughness_4, float3 f0_1)
{
    float3 _S317 = normalize(view_0 + light_1);

#line 56
    return float3((distributionGgx_0(saturate(dot(normal_8, _S317)), roughness_4) * visibilitySmithGgxCorrelated_0(saturate(dot(normal_8, view_0)) + 0.00000999999974738, saturate(dot(normal_8, light_1)), roughness_4)))  * fresnelSchlick_0(f0_1, saturate(dot(view_0, _S317)));
}


#line 108 "src/rendering/shaders/cy/material.slang"
float3 shadeSurfaceWithLight_0(const Surface_0 thread* surface_5, float3 worldNormal_0, float3 viewDirection_0, const LightSample_0 thread* sample_0)
{

#line 109
    float3 _S318 = sample_0->direction_1;

    float _S319 = saturate(dot(worldNormal_0, sample_0->direction_1));
    if(_S319 <= 0.0)
    {
        return float3(0.0) ;
    }

#line 120
    return (diffuseLambert_0(surface_5->albedo_1 * float3((1.0 - surface_5->metallic_1)) ) + specularGgx_0(worldNormal_0, viewDirection_0, _S318, surface_5->roughness_1, computeF0_0(surface_5->albedo_1, surface_5->metallic_1))) * sample_0->illuminance_0 * float3(_S319) ;
}


#line 1264 "src/rendering/shaders/cy/frame.slang"
float3 directionalContribution_0(uint global_0, const Surface_0 thread* surface_6, float3 relativePosition_16, float3 normal_9, float3 viewDir_0, float2 fragmentCentre_5, uint instanceFlags_3, const CyBakedLights_0 thread* baked_1, KernelContext_0 thread* kernelContext_55)
{
    thread Light_0 _S320 = kernelContext_55->cyFrameView_0->lights_0[global_0];

#line 1266
    LightSample_0 _S321 = evaluateLight_0(&_S320, relativePosition_16);

#line 1266
    bool _S322;

#line 1272
    if(global_0 == (kernelContext_55->cyFrameView_0->frame_0->shadowControl_0.y))
    {

#line 1272
        _S322 = (instanceFlags_3 & 8U) != 0U;

#line 1272
    }
    else
    {

#line 1272
        _S322 = false;

#line 1272
    }

#line 1272
    float visibility_0;
    if(_S322)
    {

#line 1273
        float _S323 = directionalShadowVisibility_0(relativePosition_16, normal_9, fragmentCentre_5, kernelContext_55);

#line 1273
        float _S324 = frameContactVisibility_0(instanceFlags_3, fragmentCentre_5, kernelContext_55);

#line 1273
        visibility_0 = min(_S323, _S324);

#line 1273
    }
    else
    {

#line 1273
        visibility_0 = 1.0;

#line 1273
    }

#line 1280
    if(baked_1->active_0)
    {

#line 1280
        float _S325 = bakedLightFactor_0(global_0, baked_1->mask_0, kernelContext_55);

#line 1280
        visibility_0 = min(visibility_0, _S325);

#line 1280
    }

#line 1280
    thread LightSample_0 _S326 = _S321;

#line 1280
    float3 _S327 = shadeSurfaceWithLight_0(surface_6, normal_9, viewDir_0, &_S326);



    return _S327 * float3(visibility_0) ;
}


#line 1292
struct LocalLightWalk_0
{
    uint count_4;
    uint offset_1;
    bool clustered_0;
    bool stochastic_0;
    uint selected_0;
    float weight_3;
};


#line 1327
LocalLightWalk_0 localLightWalk_0(float3 relativePosition_17, float2 clusterPixel_0, float2 fragmentCentre_6, KernelContext_0 thread* kernelContext_56)
{
    thread LocalLightWalk_0 walk_0;
    (&walk_0)->count_4 = kernelContext_56->cyFrameView_0->frame_0->counts_0.x;
    (&walk_0)->offset_1 = 0U;
    (&walk_0)->clustered_0 = false;
    (&walk_0)->stochastic_0 = false;
    (&walk_0)->selected_0 = 0U;
    (&walk_0)->weight_3 = 0.0;

#line 1335
    bool _S328;


    if(((kernelContext_56->cyFrameView_0->frame_0->lightingControl_0.w) & 1U) != 0U)
    {

#line 1338
        float4 _S329 = cyMaterialSampleTextureLevel_0(kernelContext_56->cyFrameView_0->frame_0->lightingControl_0.z, fragmentCentre_6 * kernelContext_56->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_56);



        (&walk_0)->stochastic_0 = true;
        (&walk_0)->weight_3 = _S329.y;
        float _S330 = _S329.x;

#line 1344
        if(_S330 >= 0.0)
        {

#line 1344
            _S328 = ((&walk_0)->weight_3) > 0.0;

#line 1344
        }
        else
        {

#line 1344
            _S328 = false;

#line 1344
        }

#line 1344
        if(_S328)
        {

#line 1344
            _S328 = _S330 < float((&walk_0)->count_4);

#line 1344
        }
        else
        {

#line 1344
            _S328 = false;

#line 1344
        }

#line 1344
        uint _S331;
        if(_S328)
        {

#line 1345
            _S331 = uint(_S330);

#line 1345
        }
        else
        {

#line 1345
            _S331 = 0U;

#line 1345
        }

#line 1345
        (&walk_0)->selected_0 = _S331;
        if(_S328)
        {

#line 1346
            _S331 = 1U;

#line 1346
        }
        else
        {

#line 1346
            _S331 = 0U;

#line 1346
        }

#line 1346
        (&walk_0)->count_4 = _S331;
        return walk_0;
    }
    if((kernelContext_56->cyFrameView_0->frame_0->counts_0.w) == 0U)
    {

#line 1349
        _S328 = true;

#line 1349
    }
    else
    {

#line 1349
        _S328 = ((&kernelContext_56->cyFrameView_0->frame_0->clusterGrid_0)->dimensions_0.z) == 0U;

#line 1349
    }

#line 1349
    if(_S328)
    {

#line 1349
        _S328 = true;

#line 1349
    }
    else
    {

#line 1349
        _S328 = (clusterPixel_0.x) < 0.0;

#line 1349
    }

#line 1349
    if(_S328)
    {
        return walk_0;
    }
    uint2 _S332 = uint2(kernelContext_56->cyFrameView_0->frame_0->extentAndInverse_0.xy);
    uint2 _S333 = uint2(clusterPixel_0);

#line 1354
    float _S334 = viewDepthOf_0(relativePosition_17, kernelContext_56);

#line 1354
    uint3 _S335 = clusterCoordOf_1(&kernelContext_56->cyFrameView_0->frame_0->clusterGrid_0, _S333, _S332, _S334);

#line 1354
    uint _S336 = clusterIndexOf_1(&kernelContext_56->cyFrameView_0->frame_0->clusterGrid_0, _S335);

#line 1359
    uint2 _S337 = kernelContext_56->cyFrameView_0->clusterHeaders_0[_S336 * kernelContext_56->cyFrameView_0->frame_0->counts_0.z];
    (&walk_0)->clustered_0 = true;
    (&walk_0)->offset_1 = _S337.x;
    (&walk_0)->count_4 = _S337.y;
    return walk_0;
}

uint localLightIndex_0(const LocalLightWalk_0 thread* walk_1, uint slot_5, KernelContext_0 thread* kernelContext_57)
{
    if(walk_1->stochastic_0)
    {
        return walk_1->selected_0;
    }

#line 1370
    uint _S338;

)cy_msl",
    R"cy_msl(    if(walk_1->clustered_0)
    {

#line 1372
        _S338 = kernelContext_57->cyFrameView_0->clusterIndices_0[walk_1->offset_1 + slot_5];

#line 1372
    }
    else
    {

#line 1372
        _S338 = slot_5;

#line 1372
    }

#line 1372
    return _S338;
}


#line 114 "src/rendering/shaders/cy/light.slang"
bool isAreaLight_0(uint kind_1)
{
    uint _S339 = kind_1 & 255U;

#line 116
    bool _S340;
    if(_S339 >= 4U)
    {

#line 117
        _S340 = _S339 <= 7U;

#line 117
    }
    else
    {

#line 117
        _S340 = false;

#line 117
    }

#line 117
    return _S340;
}


#line 1169 "src/rendering/shaders/cy/frame.slang"
float4 frameLtcTexel_0(uint x_2, uint y_2, KernelContext_0 thread* kernelContext_58)
{

#line 1169
    float4 _S341 = cyMaterialSampleTextureLevel_0(kernelContext_58->cyFrameView_0->frame_0->lightingControl_0.x, float2((float(x_2) + 0.5) / 24.0, (float(y_2) + 0.5) / 48.0), 0.0, kernelContext_58);



    return _S341;
}


#line 144 "src/rendering/shaders/cy/light.slang"
struct AreaLtc_0
{
    float4 transform_0;
    float magnitude_0;
};


#line 1177 "src/rendering/shaders/cy/frame.slang"
AreaLtc_0 frameAreaLtc_0(float roughness_5, float cosTheta_0, KernelContext_0 thread* kernelContext_59)
{



    float _S342 = clamp(sqrt(saturate(roughness_5)) * 24.0 - 0.5, 0.0, 23.0);
    float _S343 = clamp(sqrt(saturate(1.0 - cosTheta_0)) * 24.0 - 0.5, 0.0, 23.0);
    uint _S344 = uint(_S342);
    uint _S345 = uint(_S343);
    uint _S346 = min(_S344 + 1U, 23U);
    uint _S347 = min(_S345 + 1U, 23U);
    float _S348 = _S342 - float(_S344);
    float _S349 = _S343 - float(_S345);

#line 1189
    float4 _S350 = frameLtcTexel_0(_S344, _S345, kernelContext_59);

#line 1189
    float4 _S351 = frameLtcTexel_0(_S346, _S345, kernelContext_59);
    float4 _S352 = float4(_S348) ;

#line 1190
    float4 _S353 = mix(_S350, _S351, _S352);

#line 1190
    float4 _S354 = frameLtcTexel_0(_S344, _S347, kernelContext_59);

#line 1190
    float4 _S355 = frameLtcTexel_0(_S346, _S347, kernelContext_59);
    float4 _S356 = mix(_S354, _S355, _S352);
    uint _S357 = _S345 + 24U;

#line 1192
    float4 _S358 = frameLtcTexel_0(_S344, _S357, kernelContext_59);

#line 1192
    float4 _S359 = frameLtcTexel_0(_S346, _S357, kernelContext_59);

#line 1192
    float4 _S360 = mix(_S358, _S359, _S352);

    uint _S361 = _S347 + 24U;

#line 1194
    float4 _S362 = frameLtcTexel_0(_S344, _S361, kernelContext_59);

#line 1194
    float4 _S363 = frameLtcTexel_0(_S346, _S361, kernelContext_59);
    float4 _S364 = float4(_S349) ;

#line 1195
    float4 _S365 = mix(_S360, mix(_S362, _S363, _S352), _S364);
    thread AreaLtc_0 entry_0;
    (&entry_0)->transform_0 = mix(_S353, _S356, _S364);
    (&entry_0)->magnitude_0 = _S365.x;
    return entry_0;
}


#line 362 "src/rendering/shaders/cy/light.slang"
float areaLightWindow_0(const Light_0 thread* light_2, float3 surfaceRelativeToCamera_1)
{
    float3 _S366 = light_2->positionRelativeToCamera_0 - surfaceRelativeToCamera_1;
    float _S367 = dot(_S366, _S366) / max(light_2->range_0 * light_2->range_0, 9.99999997475242708e-07);
    float _S368 = saturate(1.0 - _S367 * _S367);
    return _S368 * _S368;
}


#line 161
float3 unitOr_0(float3 value_1, float3 fallback_1)
{
    float _S369 = dot(value_1, value_1);

#line 163
    float3 _S370;
    if(_S369 > 9.99999968265522539e-21)
    {

#line 164
        _S370 = value_1 * float3(rsqrt(_S369)) ;

#line 164
    }
    else
    {

#line 164
        _S370 = fallback_1;

#line 164
    }

#line 164
    return _S370;
}


#line 120
float signNotZero_0(float value_2)
{

#line 120
    float _S371;

    if(value_2 >= 0.0)
    {

#line 122
        _S371 = 1.0;

#line 122
    }
    else
    {

#line 122
        _S371 = -1.0;

#line 122
    }

#line 122
    return _S371;
}


float3 decodeAreaTangent_0(uint word_0)
{
    float _S372 = max(float(int(word_0 << 16U) >> 16U) / 32767.0, -1.0);
    float _S373 = max(float(int(word_0) >> 16U) / 32767.0, -1.0);
    float _S374 = 1.0 - abs(_S372) - abs(_S373);

#line 130
    thread float3 unit_0 = float3(_S372, _S373, _S374);
    if(_S374 < 0.0)
    {

        float _S375 = (1.0 - abs(unit_0.x)) * signNotZero_0(unit_0.y);
        unit_0.x = (1.0 - abs(unit_0.y)) * signNotZero_0(unit_0.x);
        unit_0.y = _S375;

#line 131
    }

#line 138
    float _S376 = dot(unit_0, unit_0);

#line 138
    float3 _S377;
    if(_S376 > 0.0)
    {

#line 139
        _S377 = unit_0 * float3(rsqrt(_S376)) ;

#line 139
    }
    else
    {

#line 139
        _S377 = float3(1.0, 0.0, 0.0);

#line 139
    }

#line 139
    return _S377;
}


#line 168
float3 facingPerpendicular_0(float3 axis_0, float3 towards_0)
{

#line 168
    float3 _S378;

    if((abs(axis_0.y)) < 0.99000000953674316)
    {

#line 170
        _S378 = float3(0.0, 1.0, 0.0);

#line 170
    }
    else
    {

#line 170
        _S378 = float3(1.0, 0.0, 0.0);

#line 170
    }
    return unitOr_0(cross(axis_0, towards_0), normalize(cross(axis_0, _S378)));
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

    uint _S379 = (light_3->kind_0) & 255U;
    float3 _S380 = light_3->positionRelativeToCamera_0 - surfaceRelativeToCamera_2;
    float3 _S381 = unitOr_0(light_3->direction_0, float3(0.0, -1.0, 0.0));


    float extentX_0 = light_3->spotScaleBias_0.x;
    float extentY_0 = light_3->spotScaleBias_0.y;
    bool _S382 = ((light_3->kind_0) & 256U) == 0U;

#line 185
    bool singleSided_0;
    if(_S379 == 4U)
    {

#line 186
        singleSided_0 = true;

#line 186
    }
    else
    {

#line 186
        singleSided_0 = _S379 == 5U;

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

#line 186
    if(singleSided_0)
    {
        float3 _S383 = decodeAreaTangent_0(light_3->shapeWord_0);
        float3 axisX_2 = unitOr_0(_S383 - _S381 * float3(dot(_S383, _S381)) , facingPerpendicular_0(_S381, _S380));
        float3 _S384 = cross(_S381, axisX_2);
        if(_S379 == 5U)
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
        axisY_1 = _S384;

#line 191
        singleSided_0 = _S382;

#line 186
    }
    else
    {

#line 197
        if(_S379 == 7U)
        {

#line 197
            axisX_1 = facingPerpendicular_0(_S381, _S380);

#line 197
            axisY_1 = _S381;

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

            float3 _S385 = float3(0.0, 0.0, 1.0);

#line 212
            float3 _S386 = unitOr_0(_S380, _S385);
            float3 axisX_3 = unitOr_0(cross(_S385, _S386), float3(1.0, 0.0, 0.0));
            float3 _S387 = cross(_S386, axisX_3);

#line 214
            axisX_1 = axisX_3;

#line 214
            axisY_1 = _S387;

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
    float3 _S388 = axisX_1 * float3(extentX_1) ;

#line 218
    float3 _S389 = _S380 - _S388;

#line 218
    float3 _S390 = axisY_1 * float3(extentY_1) ;

#line 218
    (&quad_0)->corner0_0 = _S389 - _S390;
    float3 _S391 = _S380 + _S388;

#line 219
    (&quad_0)->corner1_0 = _S391 - _S390;
    (&quad_0)->corner2_0 = _S391 + _S390;
    (&quad_0)->corner3_0 = _S389 + _S390;


    if(!singleSided_0)
    {

#line 224
        singleSided_0 = true;

#line 224
    }
    else
    {

#line 224
        singleSided_0 = (dot(cross(axisX_1, axisY_1), _S380)) <= 0.0;

#line 224
    }

#line 224
    (&quad_0)->lit_2 = singleSided_0;
    return quad_0;
}


float3 edgeVector_0(float3 a_2, float3 b_2)
{

    float _S392 = acos(clamp(dot(a_2, b_2), -1.0, 1.0));
    float3 _S393 = cross(a_2, b_2);
    float _S394 = length(_S393);

#line 234
    float _S395;
    if(_S394 > 9.99999997475242708e-07)
    {

#line 235
        _S395 = _S392 / _S394;

#line 235
    }
    else
    {

#line 235
        _S395 = 1.0;

#line 235
    }
    return _S393 * float3(_S395) ;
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
    float3 _S396 = float3(0.0, 0.0, 1.0);

#line 253
    (&result_5)->direction_2 = _S396;
    array<float3, int(4)> _S397 = { unitOr_0(c0_0, _S396), unitOr_0(c1_0, _S396), unitOr_0(c2_0, _S396), unitOr_0(c3_0, _S396) };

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
        uint _S398 = index_13;


        uint _S399 = index_13 + 1U;

#line 261
        uint _S400 = _S399 % 4U;
        float _S401 = _S397[index_13].z;

#line 262
        bool _S402 = _S401 > 0.0;
        float _S403 = _S397[_S400].z;

#line 263
        bool _S404 = _S403 > 0.0;

#line 263
        uint written_1;
        if(_S402)
        {
            clipped_0[written_0] = _S397[_S398];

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
        if(_S402 != _S404)
        {

            clipped_0[written_1] = _S397[_S398] + (_S397[_S400] - _S397[_S398]) * float3((_S401 / (_S401 - _S403))) ;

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
        index_13 = _S399;

#line 258
    }

#line 276
    if(written_0 < 3U)
    {
        return result_5;
    }
    float3 _S405 = float3(0.0) ;

#line 280
    index_13 = 0U;

#line 280
    float3 sum_2 = _S405;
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
        float3 _S406 = unitOr_0(clipped_0[index_13], _S396);
        uint _S407 = index_13 + 1U;

#line 284
        uint _S408 = _S407 % written_0;
        float3 sum_3 = sum_2 + edgeVector_0(_S406, unitOr_0(clipped_0[_S408], _S396));

#line 281
        index_13 = _S407;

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
    (&result_5)->direction_2 = unitOr_0(sum_2, _S396);
    return result_5;
}


float cosinePolygonIntegral_0(float3 c0_1, float3 c1_1, float3 c2_1, float3 c3_1)
{
    PolygonIntegral_0 _S409 = cosinePolygonVector_0(c0_1, c1_1, c2_1, c3_1);

#line 299
    return _S409.integral_0;
}


float areaFormFactor_0(const AreaQuad_0 thread* quad_1, float3 normal_10)
{
    if(!quad_1->lit_2)
    {
        return 0.0;
    }

#line 307
    float3 _S410;

    if((abs(normal_10.z)) < 0.99900001287460327)
    {

#line 309
        _S410 = float3(0.0, 0.0, 1.0);

#line 309
    }
    else
    {

#line 309
        _S410 = float3(1.0, 0.0, 0.0);

#line 309
    }
    float3 _S411 = unitOr_0(cross(_S410, normal_10), float3(1.0, 0.0, 0.0));
    float3 _S412 = cross(normal_10, _S411);
    float _S413 = cosinePolygonIntegral_0(float3(dot(quad_1->corner0_0, _S411), dot(quad_1->corner0_0, _S412), dot(quad_1->corner0_0, normal_10)), float3(dot(quad_1->corner1_0, _S411), dot(quad_1->corner1_0, _S412), dot(quad_1->corner1_0, normal_10)), float3(dot(quad_1->corner2_0, _S411), dot(quad_1->corner2_0, _S412), dot(quad_1->corner2_0, normal_10)), float3(dot(quad_1->corner3_0, _S411), dot(quad_1->corner3_0, _S412), dot(quad_1->corner3_0, normal_10)));

#line 312
    return _S413;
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

    float3 _S414 = unitOr_0(view_1 - normal_11 * float3(clamp(dot(normal_11, view_1), 0.00100000004749745, 1.0)) , float3(1.0, 0.0, 0.0));
    float3 _S415 = cross(normal_11, _S414);

#line 333
    float4 _S416 = ltc_0->transform_0;

    thread array<float3, int(4)> local_0;
    array<float3, int(4)> _S417 = { quad_2->corner0_0, quad_2->corner1_0, quad_2->corner2_0, quad_2->corner3_0 };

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

        float _S418 = dot(_S417[index_14], _S414);

#line 340
        float _S419 = dot(_S417[index_14], normal_11);

        local_0[index_14] = float3(_S416.x * _S418 + _S416.y * _S419, _S416.z * dot(_S417[index_14], _S415), _S416.w * _S418 + _S419);

#line 337
        index_14 = index_14 + 1U;

#line 337
    }

#line 345
    PolygonIntegral_0 _S420 = cosinePolygonVector_0(local_0[int(0)], local_0[int(1)], local_0[int(2)], local_0[int(3)]);


    float _S421 = _S416.x;

#line 348
    float _S422 = _S416.y;

#line 348
    float _S423 = _S416.w;

#line 348
    float _S424 = _S421 - _S422 * _S423;

#line 348
    bool _S425;
    if((abs(_S424)) >= 9.99999993922529029e-09)
    {

#line 349
        _S425 = (abs(_S416.z)) >= 9.99999993922529029e-09;

#line 349
    }
    else
    {

#line 349
        _S425 = false;

#line 349
    }

#line 349
    float3 gathered_0;

#line 349
    if(_S425)
    {
        float _S426 = _S420.direction_2.x;

#line 351
        float _S427 = _S420.direction_2.z;

#line 351
        gathered_0 = unitOr_0(float3((_S426 - _S422 * _S427) / _S424, _S420.direction_2.y / _S416.z, (_S421 * _S427 - _S423 * _S426) / _S424), _S420.direction_2);

#line 349
    }
    else
    {

#line 349
        gathered_0 = _S420.direction_2;

#line 349
    }

#line 355
    (&result_6)->integral_0 = _S420.integral_0;
    (&result_6)->direction_2 = unitOr_0(_S414 * float3(gathered_0.x)  + _S415 * float3(gathered_0.y)  + normal_11 * float3(gathered_0.z) , normal_11);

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
    float3 _S428 = float3(0.0) ;

#line 383
    (&result_7)->diffuse_0 = _S428;
    (&result_7)->specular_0 = _S428;

#line 384
    float _S429 = areaLightWindow_0(light_4, surfaceRelativeToCamera_3);

    if(_S429 <= 0.0)
    {
        return result_7;
    }

#line 388
    AreaQuad_0 _S430 = areaLightQuad_0(light_4, surfaceRelativeToCamera_3);


    float3 _S431 = light_4->color_0 * float3((light_4->intensity_0 * _S429)) ;
    float3 _S432 = albedo_4 * float3((1.0 - metallic_3))  * _S431;

#line 392
    thread AreaQuad_0 _S433 = _S430;

#line 392
    float _S434 = areaFormFactor_0(&_S433, normal_12);

#line 392
    (&result_7)->diffuse_0 = _S432 * float3(_S434) ;
    if(!hasLtc_0)
    {
        return result_7;
    }

#line 395
    thread AreaQuad_0 _S435 = _S430;

#line 395
)cy_msl",
    R"cy_msl(    PolygonIntegral_0 _S436 = areaSpecularIntegral_0(&_S435, normal_12, view_2, ltc_1);

#line 402
    float3 _S437 = mix(float3(0.03999999910593033) , albedo_4, float3(metallic_3) );

    (&result_7)->specular_0 = (_S437 + (float3(1.0)  - _S437) * float3(pow(1.0 - saturate(dot(view_2, unitOr_0(view_2 + _S436.direction_2, normal_12))), 5.0)) ) * _S431 * float3((_S436.integral_0 * ltc_1->magnitude_0)) ;
    return result_7;
}


#line 1203 "src/rendering/shaders/cy/frame.slang"
AreaShading_0 frameAreaShading_0(uint index_15, const Surface_0 thread* surface_7, float3 relativePosition_18, float3 normal_13, float3 viewDir_1, KernelContext_0 thread* kernelContext_60)
{

    bool _S438 = (kernelContext_60->cyFrameView_0->frame_0->lightingControl_0.x) != 4294967295U;
    thread AreaLtc_0 ltc_2;
    (&ltc_2)->transform_0 = float4(1.0, 0.0, 1.0, 0.0);
    (&ltc_2)->magnitude_0 = 1.0;
    if(_S438)
    {

#line 1210
        AreaLtc_0 _S439 = frameAreaLtc_0(surface_7->roughness_1, clamp(dot(normal_13, viewDir_1), 0.00100000004749745, 1.0), kernelContext_60);

        ltc_2 = _S439;

#line 1210
    }

#line 1210
    thread Light_0 _S440 = kernelContext_60->cyFrameView_0->lights_0[index_15];

#line 1210
    thread AreaLtc_0 _S441 = ltc_2;

#line 1210
    AreaShading_0 _S442 = shadeAreaLight_0(&_S440, relativePosition_18, normal_13, viewDir_1, surface_7->albedo_1, surface_7->roughness_1, surface_7->metallic_1, _S438, &_S441);



    return _S442;
}


#line 21 "src/rendering/shaders/cy/spot_shadow_bias.slang"
float slopeSine_0(float3 plane_1, float3 towards_1)
{
    float _S443 = dot(plane_1, towards_1);
    return sqrt(saturate(1.0 - _S443 * _S443));
}



float3 cySpotShadowOffset_0(float3 plane_2, float3 normal_14, float3 towards_2, float reach_0)
{
    float _S444 = dot(plane_2, normal_14);

#line 31
    float _S445;
    if((abs(_S444)) > 0.5)
    {

#line 32
        _S445 = _S444;

#line 32
    }
    else
    {

#line 32
        _S445 = dot(plane_2, towards_2);

#line 32
    }
    bool _S446 = _S445 < 0.0;

#line 33
    float3 _S447;

#line 33
    if(_S446)
    {

#line 33
        _S447 = - plane_2;

#line 33
    }
    else
    {

#line 33
        _S447 = plane_2;

#line 33
    }
    if(_S446)
    {

#line 34
        _S445 = - _S444;

#line 34
    }
    else
    {

#line 34
        _S445 = _S444;

#line 34
    }
    float _S448 = reach_0 * slopeSine_0(plane_2, towards_2);
    float _S449 = reach_0 * slopeSine_0(normal_14, towards_2);
    float _S450 = 1.0 - _S445 * _S445;
    if(_S450 < 0.00100000004749745)
    {
        return _S447 * float3(max(_S448, _S449)) ;
    }

    float _S451 = _S448 - _S445 * _S449;
    float _S452 = _S449 - _S445 * _S448;
    if(_S452 <= 0.0)
    {
        return _S447 * float3(_S448) ;
    }
    if(_S451 <= 0.0)
    {
        return normal_14 * float3(_S449) ;
    }
    return (_S447 * float3(_S451)  + normal_14 * float3(_S452) ) / float3(_S450) ;
}


#line 1047 "src/rendering/shaders/cy/frame.slang"
float spotShadowDepth_0(uint map_3, int2 texel_6, KernelContext_0 thread* kernelContext_61)
{

#line 1047
    float4 _S453 = cyMaterialLoadTexture_0(kernelContext_61->cyFrameView_0->frame_0->spotShadowControl_0.x, uint2(int2(int(map_3 % 4U), int(map_3 / 4U)) * int2(int(512))  + clamp(texel_6, int2(int(0), int(0)), int2(int(511), int(511)))), kernelContext_61);

#line 1053
    return _S453.x;
}


#line 1067
float spotShadowVisibility_0(uint map_4, float3 relativePosition_19, const CySpotReceiver_0 thread* receiver_7, float3 towards_3, KernelContext_0 thread* kernelContext_62)
{

#line 1068
    bool _S454;

    if(map_4 >= (min(kernelContext_62->cyFrameView_0->frame_0->spotShadowControl_0.y, 8U)))
    {

#line 1070
        _S454 = true;

#line 1070
    }
    else
    {

#line 1070
        _S454 = (kernelContext_62->cyFrameView_0->frame_0->spotShadowControl_0.x) == 4294967295U;

#line 1070
    }

#line 1070
    if(_S454)
    {

        return 1.0;
    }
    uint _S455 = map_4 * 4U;
    float4 _S456 = kernelContext_62->cyFrameView_0->frame_0->spotShadowToClip_0[_S455];
    float4 _S457 = kernelContext_62->cyFrameView_0->frame_0->spotShadowToClip_0[_S455 + 1U];
    float4 _S458 = kernelContext_62->cyFrameView_0->frame_0->spotShadowToClip_0[_S455 + 2U];
    float4 _S459 = kernelContext_62->cyFrameView_0->frame_0->spotShadowToClip_0[_S455 + 3U];
    float _S460 = dot(kernelContext_62->cyFrameView_0->frame_0->spotShadowToClip_0[_S455 + 3U], float4(relativePosition_19, 1.0));
    if(_S460 <= 0.0)
    {
        return 1.0;
    }


    float3 _S461 = _S456.xyz;

    float4 _S462 = float4(relativePosition_19 + (cySpotShadowOffset_0(receiver_7->plane_0, receiver_7->normal_4, towards_3, 2.0) + towards_3 * float3(0.5) ) * float3((2.0 * _S460 * rsqrt(max(dot(_S461, _S461), 9.999999960041972e-13)) / 512.0)) , 1.0);
    float _S463 = dot(_S456, _S462);

#line 1090
    float _S464 = dot(_S457, _S462);

#line 1090
    float _S465 = dot(_S458, _S462);

#line 1090
    float _S466 = dot(_S459, _S462);
    if(_S466 <= 0.0)
    {
        return 1.0;
    }
    float3 _S467 = float3(_S463, _S464, _S465) / float3(_S466) ;
    float _S468 = _S467.x;

#line 1096
    if((abs(_S468)) > 1.0)
    {

#line 1096
        _S454 = true;

#line 1096
    }
    else
    {

#line 1096
        _S454 = (abs(_S467.y)) > 1.0;

#line 1096
    }

#line 1096
    if(_S454)
    {
        return 1.0;
    }
    float2 _S469 = float2(_S468 * 0.5 + 0.5, 0.5 - _S467.y * 0.5) * float2(512.0)  - float2(0.5) ;
    float2 _S470 = floor(_S469);
    float2 _S471 = _S469 - _S470;

    float _S472 = _S471.x;

#line 1104
    float4 _S473 = float4(3.0) ;

#line 1104
    float4 _S474 = float4(1.0 - _S472, 1.0, 1.0, _S472) / _S473;
    float _S475 = _S471.y;

#line 1105
    float4 _S476 = float4(1.0 - _S475, 1.0, 1.0, _S475) / _S473;

#line 1105
    int y_3 = int(0);

#line 1105
    float visible_5 = 0.0;

    for(;;)
    {

#line 1107
        if(y_3 < int(4))
        {
        }
        else
        {

#line 1107
            break;
        }

#line 1107
        int x_3 = int(0);

        for(;;)
        {

#line 1109
            if(x_3 < int(4))
            {
            }
            else
            {

#line 1109
                break;
            }

#line 1109
            float _S477 = spotShadowDepth_0(map_4, int2(_S470) + int2(x_3 - int(1), y_3 - int(1)), kernelContext_62);

#line 1109
            float _S478;


            if((_S467.z) >= _S477)
            {

#line 1112
                _S478 = _S474[x_3] * _S476[y_3];

#line 1112
            }
            else
            {

#line 1112
                _S478 = 0.0;

#line 1112
            }

#line 1112
            float visible_6 = visible_5 + _S478;

#line 1109
            x_3 = x_3 + int(1);

#line 1109
            visible_5 = visible_6;

#line 1109
        }

#line 1107
        y_3 = y_3 + int(1);

#line 1107
    }

#line 1115
    return visible_5;
}


#line 1229
LightSample_0 shadowedLightSample_0(uint index_16, float3 relativePosition_20, const CySpotReceiver_0 thread* receiver_8, const CyBakedLights_0 thread* baked_2, KernelContext_0 thread* kernelContext_63)
{

#line 1230
    thread Light_0 _S479 = kernelContext_63->cyFrameView_0->lights_0[index_16];

#line 1230
    LightSample_0 _S480 = evaluateLight_0(&_S479, relativePosition_20);

    thread LightSample_0 sample_1 = _S480;

#line 1232
    float visibility_1;
    if(baked_2->active_0)
    {

#line 1233
        float _S481 = bakedLightFactor_0(index_16, baked_2->mask_0, kernelContext_63);

#line 1233
        visibility_1 = _S481;

#line 1233
    }
    else
    {

#line 1233
        visibility_1 = 1.0;

#line 1233
    }

#line 1233
    bool _S482;

    if(receiver_8->active_1)
    {

#line 1235
        _S482 = (kernelContext_63->cyFrameView_0->lights_0[index_16].kind_0) == 2U;

#line 1235
    }
    else
    {

#line 1235
        _S482 = false;

#line 1235
    }

#line 1235
    if(_S482)
    {

#line 1235
        _S482 = ((&sample_1)->attenuation_0) > 0.0;

#line 1235
    }
    else
    {

#line 1235
        _S482 = false;

#line 1235
    }

#line 1235
    if(_S482)
    {

#line 1235
        _S482 = (dot(receiver_8->normal_4, (&sample_1)->direction_1)) > 0.0;

#line 1235
    }
    else
    {

#line 1235
        _S482 = false;

#line 1235
    }

#line 1235
    if(_S482)
    {

#line 1235
        float _S483 = spotShadowVisibility_0(kernelContext_63->cyFrameView_0->lights_0[index_16].shapeWord_0, relativePosition_20, receiver_8, (&sample_1)->direction_1, kernelContext_63);

#line 1235
        visibility_1 = min(visibility_1, _S483);

#line 1235
    }

#line 1242
    if(visibility_1 != 1.0)
    {
        (&sample_1)->illuminance_0 = (&sample_1)->illuminance_0 * float3(visibility_1) ;

#line 1242
    }



    return sample_1;
}


#line 1375
float3 accumulateLights_0(const Surface_0 thread* surface_8, float3 relativePosition_21, float3 normal_15, float3 viewDir_2, float2 fragmentCentre_7, uint instanceFlags_4, const CyBakedLights_0 thread* baked_3, KernelContext_0 thread* kernelContext_64)
{

#line 1376
    bool _S484;

#line 1376
    float2 _S485 = frameClusterPixel_0(instanceFlags_4, relativePosition_21, fragmentCentre_7, kernelContext_64);

#line 1376
    CySpotReceiver_0 _S486 = spotReceiverOf_0(instanceFlags_4, relativePosition_21, normal_15, kernelContext_64);



    float3 _S487 = float3(0.0) ;
    uint _S488 = kernelContext_64->cyFrameView_0->frame_0->counts_0.x;

#line 1396
    bool _S489 = ((kernelContext_64->cyFrameView_0->frame_0->directionalLights_0.w) & 2147483648U) != 0U;

#line 1396
    uint _S490;
    if(_S489)
    {

#line 1397
        _S490 = min((kernelContext_64->cyFrameView_0->frame_0->directionalLights_0.w) & 255U, 3U);

#line 1397
    }
    else
    {

#line 1397
        _S490 = _S488;

#line 1397
    }

#line 1397
    uint slot_6 = 0U;

#line 1397
    float3 lit_3 = _S487;
    for(;;)
    {

#line 1398
        if(slot_6 < _S490)
        {
        }
        else
        {

#line 1398
            break;
        }

#line 1398
        uint _S491;

        if(_S489)
        {

#line 1400
            _S491 = kernelContext_64->cyFrameView_0->frame_0->directionalLights_0[slot_6];

#line 1400
        }
        else
        {

#line 1400
            _S491 = slot_6;

#line 1400
        }
        if(!_S489)
        {

#line 1401
            _S484 = (kernelContext_64->cyFrameView_0->lights_0[_S491].kind_0) != 0U;

#line 1401
        }
        else
        {

#line 1401
            _S484 = false;

#line 1401
        }

#line 1401
        if(_S484)
        {
            slot_6 = slot_6 + 1U;

#line 1398
            continue;
        }

#line 1398
        float3 _S492 = directionalContribution_0(_S491, surface_8, relativePosition_21, normal_15, viewDir_2, fragmentCentre_7, instanceFlags_4, baked_3, kernelContext_64);

#line 1398
        lit_3 = lit_3 + _S492;

#line 1398
        slot_6 = slot_6 + 1U;

#line 1398
    }

#line 1398
    LocalLightWalk_0 _S493 = localLightWalk_0(relativePosition_21, _S485, fragmentCentre_7, kernelContext_64);

#line 1398
    float3 sampled_0;

#line 1415
    if(_S493.stochastic_0)
    {

#line 1415
        float4 _S494 = cyMaterialSampleTextureLevel_0(kernelContext_64->cyFrameView_0->frame_0->lightingControl_0.y, fragmentCentre_7 * kernelContext_64->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_64);

#line 1415
        sampled_0 = surface_8->albedo_1 * float3((1.0 - surface_8->metallic_1))  * float3(0.31830987334251404)  * _S494.xyz;

#line 1415
    }
    else
    {

#line 1415
        sampled_0 = _S487;

#line 1415
    }

#line 1415
    slot_6 = 0U;

#line 1421
    for(;;)
    {

#line 1421
        if(slot_6 < (_S493.count_4))
        {
        }
        else
        {

#line 1421
            break;
        }

#line 1421
        thread LocalLightWalk_0 _S495 = _S493;

#line 1421
        uint _S496 = localLightIndex_0(&_S495, slot_6, kernelContext_64);


        if(_S496 >= _S488)
        {

#line 1424
            _S484 = true;

#line 1424
        }
        else
        {

#line 1424
            _S484 = (kernelContext_64->cyFrameView_0->lights_0[_S496].kind_0) == 0U;

#line 1424
        }

#line 1424
        bool _S497;

#line 1424
        if(_S484)
        {

#line 1424
            _S497 = true;

#line 1424
        }
        else
        {

#line 1424
            _S497 = (kernelContext_64->cyFrameView_0->lights_0[_S496].kind_0) == 8U;

#line 1424
        }

#line 1424
        if(_S497)
        {

            slot_6 = slot_6 + 1U;

#line 1421
            continue;
        }

#line 1433
        float3 _S498 = kernelContext_64->cyFrameView_0->lights_0[_S496].positionRelativeToCamera_0 - relativePosition_21;

#line 1433
        bool _S499;
        if(_S493.clustered_0)
        {

#line 1434
            _S499 = (dot(_S498, _S498)) >= (kernelContext_64->cyFrameView_0->lights_0[_S496].range_0 * kernelContext_64->cyFrameView_0->lights_0[_S496].range_0);

#line 1434
        }
        else
        {

#line 1434
            _S499 = false;

#line 1434
        }

#line 1434
        if(_S499)
        {
            slot_6 = slot_6 + 1U;

#line 1421
            continue;
        }

#line 1438
        if(isAreaLight_0(kernelContext_64->cyFrameView_0->lights_0[_S496].kind_0))
        {

#line 1438
            AreaShading_0 _S500 = frameAreaShading_0(_S496, surface_8, relativePosition_21, normal_15, viewDir_2, kernelContext_64);


            if(_S493.stochastic_0)
            {

#line 1441
                sampled_0 = sampled_0 + _S500.specular_0 * float3(_S493.weight_3) ;


                slot_6 = slot_6 + 1U;

#line 1421
                continue;
            }

#line 1421
            float _S501;

#line 1447
            if(baked_3->active_0)
            {

#line 1447
                float _S502 = bakedLightFactor_0(_S496, baked_3->mask_0, kernelContext_64);

#line 1447
                _S501 = _S502;

#line 1447
            }
            else
            {

#line 1447
                _S501 = 1.0;

#line 1447
            }

#line 1447
            lit_3 = lit_3 + (_S500.diffuse_0 + _S500.specular_0) * float3(_S501) ;

            slot_6 = slot_6 + 1U;

#line 1421
            continue;
        }

#line 1451
        if(_S493.stochastic_0)
        {

#line 1451
            thread Light_0 _S503 = kernelContext_64->cyFrameView_0->lights_0[_S496];

#line 1451
            LightSample_0 _S504 = evaluateLight_0(&_S503, relativePosition_21);

#line 1451
            sampled_0 = sampled_0 + specularGgx_0(normal_15, viewDir_2, _S504.direction_1, surface_8->roughness_1, computeF0_0(surface_8->albedo_1, surface_8->metallic_1)) * _S504.illuminance_0 * float3(saturate(dot(normal_15, _S504.direction_1)))  * float3(_S493.weight_3) ;

#line 1458
            slot_6 = slot_6 + 1U;

#line 1421
            continue;
        }

#line 1421
        thread CySpotReceiver_0 _S505 = _S486;

#line 1421
        LightSample_0 _S506 = shadowedLightSample_0(_S496, relativePosition_21, &_S505, baked_3, kernelContext_64);

#line 1421
        thread LightSample_0 _S507 = _S506;

#line 1421
        float3 _S508 = shadeSurfaceWithLight_0(surface_8, normal_15, viewDir_2, &_S507);

#line 1421
        lit_3 = lit_3 + _S508;

#line 1421
        slot_6 = slot_6 + 1U;

#line 1421
    }

#line 1463
    if(_S493.stochastic_0)
    {

#line 1463
        lit_3 = lit_3 + sampled_0;

#line 1463
    }

#line 1463
    return lit_3;
}


#line 1785
float3 lightmapAmbient_0(float2 uv_20, float3 normal_16, KernelContext_0 thread* kernelContext_65)
{

#line 1785
    float4 _S509 = cyMaterialSampleTexture_0(kernelContext_65->cyFrameView_0->frame_0->lightmapControl_0.x, uv_20, kernelContext_65);


    uint _S510 = kernelContext_65->cyFrameView_0->frame_0->lightmapControl_0.w;
    if(_S510 == 2U)
    {

#line 1789
        float4 _S511 = cyMaterialSampleTexture_0(kernelContext_65->cyFrameView_0->frame_0->lightmapControl_0.y, uv_20, kernelContext_65);



)cy_msl",
    R"cy_msl(        return _S509.xyz * float3((max(0.0, 1.0 + dot(_S511.xyz, normal_16)) / max(_S511.w, 0.00100000004749745))) ;
    }
    if(_S510 == 3U)
    {

#line 1795
        float4 _S512 = cyMaterialSampleTexture_0(kernelContext_65->cyFrameView_0->frame_0->lightmapControl_0.y, uv_20, kernelContext_65);

#line 1795
        float4 _S513 = cyMaterialSampleTexture_0(kernelContext_65->cyFrameView_0->frame_0->lightmapControl_0.z, uv_20, kernelContext_65);



        return float3(max(0.0, _S509.w + dot(_S509.xyz, normal_16)), max(0.0, _S512.w + dot(_S512.xyz, normal_16)), max(0.0, _S513.w + dot(_S513.xyz, normal_16)));
    }


    return _S509.xyz;
}


#line 1547
float4 probeVolumeTexel_0(uint3 probe_0, uint texel_7, KernelContext_0 thread* kernelContext_66)
{
    uint3 _S514 = kernelContext_66->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    uint _S515 = _S514.y;

#line 1551
    float4 _S516 = cyMaterialSampleTextureLevel_0(kernelContext_66->cyFrameView_0->frame_0->probeVolumeControl_0.x, (float2(float(probe_0.x * 5U + texel_7), float(probe_0.y + _S515 * probe_0.z)) + float2(0.5) ) / float2(float(_S514.x * 5U), float(_S515 * _S514.z)), 0.0, kernelContext_66);


    return _S516;
}



float probeVisibility_0(float4 distances0_0, float4 distances1_0, float3 probePosition_0, float3 position_2, float3 normal_17, float3 query_0, KernelContext_0 thread* kernelContext_67)
{

    float3 _S517 = probePosition_0 - position_2;
    float _S518 = dot(_S517, _S517);

#line 1563
    float3 _S519;
    if(_S518 > 9.999999960041972e-13)
    {

#line 1564
        _S519 = _S517 * float3(rsqrt(_S518)) ;

#line 1564
    }
    else
    {

#line 1564
        _S519 = normal_17;

#line 1564
    }
    float _S520 = max(0.00009999999747379, (dot(_S519, normal_17) + 1.0) * 0.5);
    float _S521 = _S520 * _S520 + 0.20000000298023224;



    float3 _S522 = query_0 - probePosition_0;

#line 1570
    float _S523;
    if((_S522.x) >= 0.0)
    {

#line 1571
        _S523 = distances0_0.y;

#line 1571
    }
    else
    {

#line 1571
        _S523 = distances0_0.z;

#line 1571
    }

#line 1571
    float _S524;
    if((_S522.y) >= 0.0)
    {

#line 1572
        _S524 = distances0_0.w;

#line 1572
    }
    else
    {

#line 1572
        _S524 = distances1_0.x;

#line 1572
    }

#line 1572
    float _S525;
    if((_S522.z) >= 0.0)
    {

#line 1573
        _S525 = distances1_0.y;

#line 1573
    }
    else
    {

#line 1573
        _S525 = distances1_0.z;

#line 1573
    }

#line 1573
    float3 _S526 = float3(kernelContext_67->cyFrameView_0->frame_0->probeVolumeParams_0.z) ;

    float3 _S527 = saturate((float3(_S523, _S524, _S525) + _S526 - abs(_S522)) / _S526);
    return _S521 * min(_S527.x, min(_S527.y, _S527.z));
}



float3 probeVolumeAmbient_0(float3 position_3, float3 normal_18, float3 flat_0, KernelContext_0 thread* kernelContext_68)
{
    uint3 _S528 = kernelContext_68->cyFrameView_0->frame_0->probeVolumeControl_0.yzw;

    float3 _S529 = position_3 + normal_18 * float3(kernelContext_68->cyFrameView_0->frame_0->probeVolumeParams_0.y) ;

#line 1585
    float3 _S530 = float3(kernelContext_68->cyFrameView_0->frame_0->probeVolumeOrigin_0.w) ;
    float3 _S531 = (_S529 - kernelContext_68->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz) / _S530;

#line 1586
    float3 _S532 = float3(1.0) ;
    float3 _S533 = float3(_S528) - _S532;
    float3 _S534 = float3(0.0) ;

#line 1588
    float3 _S535 = max(max(- _S531, _S531 - _S533), _S534);
    float _S536 = saturate(1.0 - max(_S535.x, max(_S535.y, _S535.z)));
    if(_S536 <= 0.0)
    {
        return flat_0;
    }
    float3 _S537 = clamp(_S531, _S534, _S533);
    uint3 _S538 = min(uint3(floor(_S537)), uint3(max(int3(_S528) - int3(int(2)) , int3(int(0)) )));
    float3 _S539 = _S537 - float3(_S538);


    float4 _S540 = float4(0.28209498524665833, 0.32573533058166504 * normal_18.y, 0.32573533058166504 * normal_18.z, 0.32573533058166504 * normal_18.x);

#line 1599
    uint corner_3 = 0U;

#line 1599
    float3 total_0 = _S534;

#line 1599
    float weightSum_0 = 0.0;



    for(;;)
    {

#line 1603
        if(corner_3 < 8U)
        {
        }
        else
        {

#line 1603
            break;
        }
        uint3 _S541 = uint3(corner_3 & 1U, (corner_3 >> 1U) & 1U, (corner_3 >> 2U) & 1U);
        uint3 _S542 = min(_S538 + _S541, _S528 - uint3(1U) );
        float3 _S543 = float3(_S541);
        float3 _S544 = _S543 * _S539 + (_S532 - _S543) * (_S532 - _S539);

#line 1608
        float4 _S545 = probeVolumeTexel_0(_S542, 3U, kernelContext_68);

        float _S546 = _S544.x * _S544.y * _S544.z * _S545.x;
        if(_S546 <= 0.0)
        {
            corner_3 = corner_3 + 1U;

#line 1603
            continue;
        }

#line 1603
        float4 _S547 = probeVolumeTexel_0(_S542, 4U, kernelContext_68);

#line 1603
        float _S548 = probeVisibility_0(_S545, _S547, kernelContext_68->cyFrameView_0->frame_0->probeVolumeOrigin_0.xyz + float3(_S542) * _S530, position_3, normal_18, _S529, kernelContext_68);

#line 1618
        float _S549 = _S546 * _S548;

#line 1618
        float4 _S550 = probeVolumeTexel_0(_S542, 0U, kernelContext_68);
        float _S551 = dot(_S550, _S540);

#line 1619
        float4 _S552 = probeVolumeTexel_0(_S542, 1U, kernelContext_68);
        float _S553 = dot(_S552, _S540);

#line 1620
        float4 _S554 = probeVolumeTexel_0(_S542, 2U, kernelContext_68);



        float weightSum_1 = weightSum_0 + _S549;

#line 1624
        total_0 = total_0 + max(float3(_S551, _S553, dot(_S554, _S540)) * float3(kernelContext_68->cyFrameView_0->frame_0->probeVolumeParams_0.x) , _S534) * float3(_S549) ;

#line 1624
        weightSum_0 = weightSum_1;

#line 1603
        corner_3 = corner_3 + 1U;

#line 1603
    }

#line 1626
    if(weightSum_0 > 9.99999997475242708e-07)
    {

#line 1626
        total_0 = total_0 / float3(weightSum_0) ;

#line 1626
    }
    else
    {

#line 1626
        total_0 = flat_0;

#line 1626
    }
    return mix(flat_0, total_0, float3(_S536) );
}


#line 1481
float3 frameGiSample_0(uint slot_7, float2 fragmentCentre_8, KernelContext_0 thread* kernelContext_69)
{

#line 1481
    float4 _S555 = cyMaterialSampleTextureLevel_0(slot_7, fragmentCentre_8 * kernelContext_69->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_69);

    return _S555.xyz;
}


#line 1492
float3 frameGiAmbient_0(bool lightmapped_4, float2 fragmentCentre_9, float3 relativePosition_22, float3 normal_19, float3 ambient_0, KernelContext_0 thread* kernelContext_70)
{

    uint _S556 = kernelContext_70->cyFrameView_0->frame_0->giControl_0.z;

#line 1495
    float3 _S557 = frameGiSample_0(kernelContext_70->cyFrameView_0->frame_0->giControl_0.x, fragmentCentre_9, kernelContext_70);

#line 1495
    float3 _S558;

    if(lightmapped_4)
    {
        if((_S556 & 2U) != 0U)
        {

#line 1499
            _S558 = _S557;

#line 1499
        }
        else
        {

#line 1499
            _S558 = ambient_0;

#line 1499
        }

#line 1499
        return _S558;
    }
    if((kernelContext_70->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
    {
        if((_S556 & 4U) != 0U)
        {
            return _S557;
        }
        if((_S556 & 1U) != 0U)
        {

#line 1507
            float3 _S559 = probeVolumeAmbient_0(relativePosition_22, normal_19, _S557, kernelContext_70);

#line 1507
            _S558 = _S559;

#line 1507
        }
        else
        {

#line 1507
            _S558 = ambient_0;

#line 1507
        }

#line 1507
        return _S558;
    }

    if((_S556 & 1U) != 0U)
    {

#line 1510
        _S558 = _S557;

#line 1510
    }
    else
    {

#line 1510
        _S558 = ambient_0;

#line 1510
    }

#line 1510
    return _S558;
}



bool frameGiAdmits_0(bool lightmapped_5, KernelContext_0 thread* kernelContext_71)
{
    uint _S560 = kernelContext_71->cyFrameView_0->frame_0->giControl_0.z;
    if(lightmapped_5)
    {
        return (_S560 & 2U) != 0U;
    }
    return (_S560 & 5U) != 0U;
}




float3 frameEnvironmentBrdf_0(float3 f0_2, float roughness_7, float normalDotView_1)
{


    float4 _S561 = float4(roughness_7)  * float4(-1.0, -0.02749999985098839, -0.57200002670288086, 0.02199999988079071) + float4(1.0, 0.04250000044703484, 1.03999996185302734, -0.03999999910593033);
    float _S562 = _S561.x;
    float2 _S563 = float2(-1.03999996185302734, 1.03999996185302734) * float2((min(_S562 * _S562, exp2(-9.27999973297119141 * normalDotView_1)) * _S562 + _S561.y))  + _S561.zw;
    return f0_2 * float3(_S563.x)  + float3(_S563.y) ;
}


#line 1468
float occlusionVisibility_0(float2 fragmentCentre_10, KernelContext_0 thread* kernelContext_72)
{

#line 1468
    float4 _S564 = cyMaterialSampleTextureLevel_0(kernelContext_72->cyFrameView_0->frame_0->occlusionControl_0.x, fragmentCentre_10 * kernelContext_72->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_72);


    return _S564.w;
}


#line 1902
float4 cyShadeForward_0(const Surface_0 thread* resolved_0, const CyForwardVertex_0 thread* input_1, KernelContext_0 thread* kernelContext_73)
{
    CyDrawInstance_0 _S565 = kernelContext_73->cyFrameView_0->drawInstances_0[input_1->drawIndex_0];
    thread Surface_0 surface_9 = *resolved_0;

#line 1905
    bool _S566;


    if((_S565.giAddress_0) != 0U)
    {

#line 1908
        _S566 = (kernelContext_73->cyFrameView_0->frame_0->lightmapControl_0.w) != 0U;

#line 1908
    }
    else
    {

#line 1908
        _S566 = false;

#line 1908
    }

#line 1908
    float2 _S567;
    if(_S566)
    {

#line 1909
        float2 _S568 = lightmapCoordinate_0(_S565.giAddress_0, input_1->lightmapUv_0, kernelContext_73);

#line 1909
        _S567 = _S568;

#line 1909
    }
    else
    {

#line 1909
        _S567 = float2(0.0) ;

#line 1909
    }

    if((kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.x) == 1U)
    {

#line 1911
        float3 _S569 = lightmapDensityColour_0(_S566, _S567, input_1->relativePosition_4, kernelContext_73);

        return float4(_S569, 1.0);
    }
    if((kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.x) == 2U)
    {

#line 1915
        float3 _S570 = lightmapChartColour_0(_S566, _S565.giAddress_0, _S567, kernelContext_73);

        return float4(_S570, 1.0);
    }
    if((kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.x) == 3U)
    {

#line 1919
        float4 _S571 = cyMaterialSampleTextureLevel_0(kernelContext_73->cyFrameView_0->frame_0->lightmapDebug_0.z, input_1->position_1.xy * kernelContext_73->cyFrameView_0->frame_0->extentAndInverse_0.zw, 0.0, kernelContext_73);

#line 1925
        if((_S571.w) > 0.0)
        {
            float3 _S572 = _S571.xyz;

#line 1927
            float _S573 = frameExposureStops_0(kernelContext_73);

#line 1927
            return float4(_S572 * float3(exp2(- _S573)) , 1.0);
        }

#line 1919
    }

#line 1931
    thread float3 normal_20 = normalize(input_1->normal_1);



    if((kernelContext_73->cyFrameView_0->frame_0->decalControl_0.x) != 4294967295U)
    {

#line 1935
        applyFrameDecals_0(&surface_9, &normal_20, input_1->relativePosition_4, input_1->position_1.xy, _S565.layerMask_1, kernelContext_73);

#line 1935
    }

#line 1935
    float3 _S574 = input_1->relativePosition_4;

#line 1942
    float3 _S575 = normalize(- input_1->relativePosition_4);

#line 1942
    CyBakedLights_0 _S576 = bakedLightsOf_0(_S566, _S567, kernelContext_73);

#line 1949
    float2 _S577 = input_1->position_1.xy;

#line 1949
    thread Surface_0 _S578 = surface_9;

#line 1949
    thread CyBakedLights_0 _S579 = _S576;

#line 1949
    float3 _S580 = accumulateLights_0(&_S578, _S574, normal_20, _S575, _S577, _S565.flags_0, &_S579, kernelContext_73);

#line 1963
    float3 ambientRadiance_0 = kernelContext_73->cyFrameView_0->frame_0->ambientAndOcclusion_0.xyz;

#line 1963
    float3 ambientRadiance_1;
    if(_S566)
    {

#line 1964
        float3 _S581 = lightmapAmbient_0(_S567, normal_20, kernelContext_73);

#line 1964
        ambientRadiance_1 = _S581;

#line 1964
    }
    else
    {

        if((kernelContext_73->cyFrameView_0->frame_0->probeVolumeControl_0.x) != 4294967295U)
        {

#line 1968
            float3 _S582 = probeVolumeAmbient_0(_S574, normal_20, ambientRadiance_0, kernelContext_73);

#line 1968
            ambientRadiance_1 = _S582;

#line 1968
        }
        else
        {

#line 1968
            ambientRadiance_1 = ambientRadiance_0;

#line 1968
        }

#line 1964
    }

#line 1975
    float3 _S583 = float3(0.0) ;
    bool _S584 = (kernelContext_73->cyFrameView_0->frame_0->giControl_0.x) != 4294967295U;

#line 1976
    float3 indirectSpecular_0;
    if(_S584)
    {

#line 1977
        float3 _S585 = frameGiAmbient_0(_S566, _S577, _S574, normal_20, ambientRadiance_1, kernelContext_73);



        if((kernelContext_73->cyFrameView_0->frame_0->giControl_0.y) != 4294967295U)
        {

#line 1981
            bool _S586 = frameGiAdmits_0(_S566, kernelContext_73);

#line 1981
            _S566 = _S586;

#line 1981
        }
        else
        {

#line 1981
            _S566 = false;

#line 1981
        }

#line 1981
        if(_S566)
        {
            float3 _S587 = frameEnvironmentBrdf_0(computeF0_0((&surface_9)->albedo_1, (&surface_9)->metallic_1), (&surface_9)->roughness_1, saturate(dot(normal_20, _S575)));

#line 1983
            float3 _S588 = frameGiSample_0(kernelContext_73->cyFrameView_0->frame_0->giControl_0.y, _S577, kernelContext_73);

#line 1983
            indirectSpecular_0 = _S588 * _S587 * float3((&surface_9)->occlusion_0) ;

#line 1981
        }
        else
        {

#line 1981
            indirectSpecular_0 = _S583;

#line 1981
        }

#line 1981
        ambientRadiance_1 = _S585;

#line 1977
    }
    else
    {

#line 1977
        indirectSpecular_0 = _S583;

#line 1977
    }

#line 1990
    float3 ambient_1 = (&surface_9)->albedo_1 * ambientRadiance_1 * float3((&surface_9)->occlusion_0) ;

#line 1990
    float3 color_1;

#line 1990
    float3 ambient_2;
    if((kernelContext_73->cyFrameView_0->frame_0->occlusionControl_0.x) != 4294967295U)
    {

#line 1991
        float _S589 = occlusionVisibility_0(_S577, kernelContext_73);

#line 1991
        float3 _S590 = float3(_S589) ;


        float3 ambient_3 = ambient_1 * _S590;

        float3 indirectSpecular_1 = indirectSpecular_0 * _S590;
        if((kernelContext_73->cyFrameView_0->frame_0->occlusionControl_0.y) != 0U)
        {

#line 1997
            color_1 = _S580 * float3(mix(1.0, _S589, (as_type<float>((kernelContext_73->cyFrameView_0->frame_0->occlusionControl_0.z))))) ;

#line 1997
        }
        else
        {

#line 1997
            color_1 = _S580;

#line 1997
        }

#line 1997
        ambient_2 = ambient_3;

#line 1997
        indirectSpecular_0 = indirectSpecular_1;

#line 1991
    }
    else
    {

#line 1991
        color_1 = _S580;

#line 1991
        ambient_2 = ambient_1;

#line 1991
    }

#line 2003
    float3 color_2 = color_1 + (&surface_9)->emission_1 + ambient_2;
    if(_S584)
    {

#line 2004
        color_1 = color_2 + indirectSpecular_0;

#line 2004
    }
    else
    {

#line 2004
        color_1 = color_2;

#line 2004
    }

#line 2011
    if((kernelContext_73->cyFrameView_0->frame_0->volumetricFogControl_0.x) != 4294967295U)
    {
        thread CyFrameFogVolume_0 fog_0;
        (&fog_0)->slot_0 = kernelContext_73->cyFrameView_0->frame_0->volumetricFogControl_0.x;

#line 2014
        thread CyFrameFogVolume_0 _S591 = fog_0;

#line 2014
        float3 _S592 = cyApplyFog_0(&_S591, color_1, _S574, kernelContext_73);

#line 2014
        color_1 = _S592;

#line 2011
    }

#line 2017
    return float4(color_1, (&surface_9)->opacity_0);
}


#line 2017
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 2017
struct pixelInput_0
{
    float3 relativePosition_23 [[user(TEXCOORD)]];
    float3 normal_21 [[user(TEXCOORD_1)]];
    float2 uv_21 [[user(TEXCOORD_2)]];
    [[flat]] uint drawIndex_1 [[user(TEXCOORD_3)]];
)cy_msl",
    R"cy_msl(    float2 lightmapUv_1 [[user(TEXCOORD_4)]];
};


#line 2021
[[fragment]] pixelOutput_0 cyForwardFragment(pixelInput_0 _S593 [[stage_in]], float4 position_4 [[position]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyFrameGlobalSet_default_0 constant& cyFrameGlobals_1 [[buffer(0)]])
{

#line 2021
    thread KernelContext_0 kernelContext_74;

#line 2021
    (&kernelContext_74)->cyFrameView_0 = cyFrameView_1;

#line 2021
    (&kernelContext_74)->cyFrameGlobals_0 = &cyFrameGlobals_1;

    CyDrawInstance_0 _S594 = cyFrameView_1->drawInstances_0[_S593.drawIndex_1];
    CyInstanceTransform_0 _S595 = cyFrameView_1->instances_0[_S594.instanceSlot_0];
    thread CyForwardVertex_0 shaded_0;

#line 2025
    (&shaded_0)->position_1 = position_4;

#line 2025
    (&shaded_0)->relativePosition_4 = _S593.relativePosition_23;

#line 2025
    (&shaded_0)->normal_1 = _S593.normal_21;

#line 2025
    (&shaded_0)->uv_13 = _S593.uv_21;

#line 2025
    (&shaded_0)->drawIndex_0 = _S593.drawIndex_1;

#line 2025
    (&shaded_0)->lightmapUv_0 = _S593.lightmapUv_1;

#line 2025
    thread CyForwardVertex_0 _S596;

#line 2025
    (&_S596)->position_1 = position_4;

#line 2025
    (&_S596)->relativePosition_4 = _S593.relativePosition_23;

#line 2025
    (&_S596)->normal_1 = _S593.normal_21;

#line 2025
    (&_S596)->uv_13 = _S593.uv_21;

#line 2025
    (&_S596)->drawIndex_0 = _S593.drawIndex_1;

#line 2025
    (&_S596)->lightmapUv_0 = _S593.lightmapUv_1;

#line 2025
    float3 _S597 = surfaceNormalOf_0(_S594.material_0, &_S596, &kernelContext_74);
    (&shaded_0)->normal_1 = _S597;

#line 2026
    Surface_0 _S598 = surfaceOf_0(_S594.material_0, _S595.tint_0.xyz, _S593.uv_21, &kernelContext_74);

#line 2026
    thread Surface_0 _S599 = _S598;

#line 2026
    thread CyForwardVertex_0 _S600 = shaded_0;

#line 2026
    float4 _S601 = cyShadeForward_0(&_S599, &_S600, &kernelContext_74);

#line 2026
    pixelOutput_0 _S602 = { _S601 };
    return _S602;
}

)cy_msl");
inline constexpr const auto& kFrameForwardFragmentMsl = kFrameForwardFragmentMslText.text;

/// SkinnedDepthVertex.metal, 8550 bytes.
inline constexpr char kFrameSkinnedDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 480 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 690
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 692
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 693
        _S4 = *current_0;

#line 693
    }
    else
    {

#line 693
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 693
    }

#line 693
    thread CyInstanceTransform_0 _S5 = _S4;

#line 693
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2053
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2053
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cySkinnedDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 673
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 673
[[vertex]] cySkinnedDepthVertex_Result_0 cySkinnedDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 673
    thread KernelContext_0 kernelContext_2;

#line 673
    (&kernelContext_2)->cyFrameView_0 = cyFrameView_1;

#line 673
    (&kernelContext_2)->cyDraw_0 = cyDraw_1;

#line 2062
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2063
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2063
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2064
    float4 _S19 = transformToClip_0(_S18, &kernelContext_2);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2067
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2067
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_2);
    float4 _S22 = float4(_S21, 1.0);
    (&output_0)->previousClip_1 = float4(dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow0_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow1_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow2_0, _S22), dot((&kernelContext_2)->cyFrameView_0->frame_0->previousRelativeToClipRow3_0, _S22));



    float3 _S23 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S14.frame_2));

#line 2073
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2073
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2073
    (&output_0)->normal_2 = _S25;

#line 2073
    thread cySkinnedDepthVertex_Result_0 _S26;

#line 2073
    (&_S26)->position_0 = output_0.position_1;

#line 2073
    (&_S26)->normal_1 = output_0.normal_2;

#line 2073
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2073
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2073
    return _S26;
}

)cy_msl";

/// SkinnedForwardVertex.metal, 7674 bytes.
inline constexpr char kFrameSkinnedForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 480 "src/rendering/shaders/cy/frame.slang"
float4 transformToClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->relativeToClipRow3_0, _S2));
}


#line 2053
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2053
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cySkinnedForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 744
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 744
[[vertex]] cySkinnedForwardVertex_Result_0 cySkinnedForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 744
    thread KernelContext_0 kernelContext_1;

#line 744
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 744
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2082
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2084
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2084
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2085
    float4 _S14 = transformToClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2087
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2087
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2087
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2090
    thread cySkinnedForwardVertex_Result_0 _S18;

#line 2090
    (&_S18)->position_0 = output_0.position_1;

#line 2090
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2090
    (&_S18)->normal_1 = output_0.normal_2;

#line 2090
    (&_S18)->uv_0 = output_0.uv_2;

#line 2090
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2090
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2090
    return _S18;
}

)cy_msl";

/// ViewmodelDepthVertex.metal, 8643 bytes.
inline constexpr char kFrameViewmodelDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 2122 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 690
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 692
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 693
        _S4 = *current_0;

#line 693
    }
    else
    {

#line 693
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 693
    }

#line 693
    thread CyInstanceTransform_0 _S5 = _S4;

#line 693
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2129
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cyViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 673
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 673
[[vertex]] cyViewmodelDepthVertex_Result_0 cyViewmodelDepthVertex(vertexInput_0 _S14 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 673
    thread KernelContext_0 kernelContext_3;

#line 673
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 673
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2143
    CyDrawInstance_0 _S15 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S16 = cyFrameView_1->instances_0[_S15.instanceSlot_0];

#line 2144
    thread CyInstanceTransform_0 _S17 = _S16;

#line 2144
    float3 _S18 = transformToRelative_0(&_S17, _S14.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2145
    float4 _S19 = transformToViewmodelClip_0(_S18, &kernelContext_3);

    (&output_0)->position_1 = _S19;
    (&output_0)->currentClip_1 = _S19;

#line 2148
    thread CyInstanceTransform_0 _S20 = _S16;

#line 2148
    float3 _S21 = previousRelativeOf_0(_S15.instanceSlot_0, &_S20, _S14.previousModelPosition_1, &kernelContext_3);

#line 2148
    float4 _S22 = transformToPreviousViewmodelClip_0(_S21, &kernelContext_3);
    (&output_0)->previousClip_1 = _S22;

    float3 _S23 = decodeOctahedral_0(_S14.packedNormal_0.xy);

#line 2151
    thread CyInstanceTransform_0 _S24 = _S16;

#line 2151
    float3 _S25 = rotateToRelative_0(&_S24, _S23);

#line 2151
    (&output_0)->normal_2 = _S25;

#line 2151
    thread cyViewmodelDepthVertex_Result_0 _S26;

#line 2151
    (&_S26)->position_0 = output_0.position_1;

#line 2151
    (&_S26)->normal_1 = output_0.normal_2;

#line 2151
    (&_S26)->currentClip_0 = output_0.currentClip_1;

#line 2151
    (&_S26)->previousClip_0 = output_0.previousClip_1;

#line 2151
    return _S26;
}

)cy_msl";

/// ViewmodelForwardVertex.metal, 7545 bytes.
inline constexpr char kFrameViewmodelForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 2122 "src/rendering/shaders/cy/frame.slang"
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cyViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 packedNormal_0 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 744
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 744
[[vertex]] cyViewmodelForwardVertex_Result_0 cyViewmodelForwardVertex(vertexInput_0 _S9 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 744
    thread KernelContext_0 kernelContext_1;

#line 744
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 744
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2162
    CyInstanceTransform_0 _S10 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2164
    thread CyInstanceTransform_0 _S11 = _S10;

#line 2164
    float3 _S12 = transformToRelative_0(&_S11, _S9.modelPosition_1);
    (&output_0)->relativePosition_1 = _S12;

#line 2165
    float4 _S13 = transformToViewmodelClip_0(_S12, &kernelContext_1);
    (&output_0)->position_1 = _S13;
    float3 _S14 = decodeOctahedral_0(_S9.packedNormal_0.xy);

#line 2167
    thread CyInstanceTransform_0 _S15 = _S10;

#line 2167
    float3 _S16 = rotateToRelative_0(&_S15, _S14);

#line 2167
    (&output_0)->normal_2 = _S16;
    (&output_0)->uv_2 = _S9.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S9.lightmapUv_1;

#line 2170
    thread cyViewmodelForwardVertex_Result_0 _S17;

#line 2170
    (&_S17)->position_0 = output_0.position_1;

#line 2170
    (&_S17)->relativePosition_0 = output_0.relativePosition_1;

#line 2170
    (&_S17)->normal_1 = output_0.normal_2;

#line 2170
    (&_S17)->uv_0 = output_0.uv_2;

#line 2170
    (&_S17)->drawIndex_1 = output_0.drawIndex_2;

#line 2170
    (&_S17)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2170
    return _S17;
}

)cy_msl";

/// SkinnedViewmodelDepthVertex.metal, 8830 bytes.
inline constexpr char kFrameSkinnedViewmodelDepthVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 2122 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 690
float3 previousRelativeOf_0(uint slot_0, const CyInstanceTransform_0 thread* current_0, float3 previousModelPosition_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S3 = kernelContext_1->cyFrameView_0->frame_0->motionControl_0.x;

#line 692
    CyInstanceTransform_0 _S4;
    if(_S3 == 4294967295U)
    {

#line 693
        _S4 = *current_0;

#line 693
    }
    else
    {

#line 693
        _S4 = kernelContext_1->cyFrameView_0->instances_0[_S3 + slot_0];

#line 693
    }

#line 693
    thread CyInstanceTransform_0 _S5 = _S4;

#line 693
    float3 _S6 = transformToRelative_0(&_S5, previousModelPosition_0);
    return _S6;
}


#line 2129
float4 transformToPreviousViewmodelClip_0(float3 relative_1, KernelContext_0 thread* kernelContext_2)
{
    float4 _S7 = float4(relative_1, 1.0);
    return float4(dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow0_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow1_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow2_0, _S7), dot(kernelContext_2->cyFrameView_0->frame_0->previousViewmodelToClipRow3_0, _S7));
}


#line 2053
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2053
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cySkinnedViewmodelDepthVertex_Result_0
{
    float4 position_0 [[position]];
    float3 normal_1 [[user(TEXCOORD)]];
    float4 currentClip_0 [[user(TEXCOORD_1)]];
    float4 previousClip_0 [[user(TEXCOORD_2)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float3 previousModelPosition_1 [[attribute(2)]];
};


#line 673
struct CyDepthVertex_0
{
    float4 position_1;
    float3 normal_2;
    float4 currentClip_1;
    float4 previousClip_1;
};


#line 673
[[vertex]] cySkinnedViewmodelDepthVertex_Result_0 cySkinnedViewmodelDepthVertex(vertexInput_0 _S15 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 673
    thread KernelContext_0 kernelContext_3;

#line 673
    (&kernelContext_3)->cyFrameView_0 = cyFrameView_1;

#line 673
    (&kernelContext_3)->cyDraw_0 = cyDraw_1;

#line 2179
    CyDrawInstance_0 _S16 = cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0];
    CyInstanceTransform_0 _S17 = cyFrameView_1->instances_0[_S16.instanceSlot_0];

#line 2180
    thread CyInstanceTransform_0 _S18 = _S17;

#line 2180
    float3 _S19 = transformToRelative_0(&_S18, _S15.modelPosition_1);
    thread CyDepthVertex_0 output_0;

#line 2181
    float4 _S20 = transformToViewmodelClip_0(_S19, &kernelContext_3);

    (&output_0)->position_1 = _S20;
    (&output_0)->currentClip_1 = _S20;

#line 2184
    thread CyInstanceTransform_0 _S21 = _S17;

#line 2184
    float3 _S22 = previousRelativeOf_0(_S16.instanceSlot_0, &_S21, _S15.previousModelPosition_1, &kernelContext_3);

#line 2184
    float4 _S23 = transformToPreviousViewmodelClip_0(_S22, &kernelContext_3);
    (&output_0)->previousClip_1 = _S23;

    float3 _S24 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S15.frame_2));

#line 2187
    thread CyInstanceTransform_0 _S25 = _S17;

#line 2187
    float3 _S26 = rotateToRelative_0(&_S25, _S24);

#line 2187
    (&output_0)->normal_2 = _S26;

#line 2187
    thread cySkinnedViewmodelDepthVertex_Result_0 _S27;

#line 2187
    (&_S27)->position_0 = output_0.position_1;

#line 2187
    (&_S27)->normal_1 = output_0.normal_2;

#line 2187
    (&_S27)->currentClip_0 = output_0.currentClip_1;

#line 2187
    (&_S27)->previousClip_0 = output_0.previousClip_1;

#line 2187
    return _S27;
}

)cy_msl";

/// SkinnedViewmodelForwardVertex.metal, 7733 bytes.
inline constexpr char kFrameSkinnedViewmodelForwardVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 396 "src/rendering/shaders/cy/frame.slang"
struct CyInstanceTransform_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 tint_0;
};


#line 496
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


#line 125 "src/rendering/shaders/cy/frame.slang"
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


#line 383 "src/rendering/shaders/cy/frame.slang"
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


#line 405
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


#line 470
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


#line 2122 "src/rendering/shaders/cy/frame.slang"
float4 transformToViewmodelClip_0(float3 relative_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S2 = float4(relative_0, 1.0);
    return float4(dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow0_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow1_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow2_0, _S2), dot(kernelContext_0->cyFrameView_0->frame_0->viewmodelToClipRow3_0, _S2));
}


#line 2053
float2 cySkinnedNormalToStream_0(float4 frame_1)
{

#line 2053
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


#line 505 "src/rendering/shaders/cy/frame.slang"
float3 rotateToRelative_0(const CyInstanceTransform_0 thread* instance_1, float3 direction_1)
{
    return normalize(float3(dot(instance_1->row0_0.xyz, direction_1), dot(instance_1->row1_0.xyz, direction_1), dot(instance_1->row2_0.xyz, direction_1)));
}


#line 507
struct cySkinnedViewmodelForwardVertex_Result_0
{
    float4 position_0 [[position]];
    float3 relativePosition_0 [[user(TEXCOORD)]];
    float3 normal_1 [[user(TEXCOORD_1)]];
    float2 uv_0 [[user(TEXCOORD_2)]];
    uint drawIndex_1 [[user(TEXCOORD_3)]];
    float2 lightmapUv_0 [[user(TEXCOORD_4)]];
};


#line 507
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
    float4 frame_2 [[attribute(1)]];
    float2 uv_1 [[attribute(2)]];
    float2 lightmapUv_1 [[attribute(3)]];
};


#line 744
struct CyForwardVertex_0
{
    float4 position_1;
    float3 relativePosition_1;
    float3 normal_2;
    float2 uv_2;
    [[flat]] uint drawIndex_2;
    float2 lightmapUv_2;
};


#line 744
[[vertex]] cySkinnedViewmodelForwardVertex_Result_0 cySkinnedViewmodelForwardVertex(vertexInput_0 _S10 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(3)]])
{

#line 744
    thread KernelContext_0 kernelContext_1;

#line 744
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 744
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 2198
    CyInstanceTransform_0 _S11 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[cyDraw_1->drawIndex_0].instanceSlot_0];

    thread CyForwardVertex_0 output_0;

#line 2200
    thread CyInstanceTransform_0 _S12 = _S11;

#line 2200
    float3 _S13 = transformToRelative_0(&_S12, _S10.modelPosition_1);
    (&output_0)->relativePosition_1 = _S13;

#line 2201
    float4 _S14 = transformToViewmodelClip_0(_S13, &kernelContext_1);
    (&output_0)->position_1 = _S14;
    float3 _S15 = decodeOctahedral_0(cySkinnedNormalToStream_0(_S10.frame_2));

#line 2203
    thread CyInstanceTransform_0 _S16 = _S11;

#line 2203
    float3 _S17 = rotateToRelative_0(&_S16, _S15);

#line 2203
    (&output_0)->normal_2 = _S17;
    (&output_0)->uv_2 = _S10.uv_1;
    (&output_0)->drawIndex_2 = cyDraw_1->drawIndex_0;
    (&output_0)->lightmapUv_2 = _S10.lightmapUv_1;

#line 2206
    thread cySkinnedViewmodelForwardVertex_Result_0 _S18;

#line 2206
    (&_S18)->position_0 = output_0.position_1;

#line 2206
    (&_S18)->relativePosition_0 = output_0.relativePosition_1;

#line 2206
    (&_S18)->normal_1 = output_0.normal_2;

#line 2206
    (&_S18)->uv_0 = output_0.uv_2;

#line 2206
    (&_S18)->drawIndex_1 = output_0.drawIndex_2;

#line 2206
    (&_S18)->lightmapUv_0 = output_0.lightmapUv_2;

#line 2206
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


#line 134 "src/rendering/shaders/cy/fullscreen.slang"
[[fragment]] pixelOutput_0 temporalResolve(pixelInput_0 _S1 [[stage_in]], float4 position_0 [[position]], FullscreenViewSet_default_0 constant* viewSet_1 [[buffer(1)]], FullscreenPassSet_default_0 constant* passSet_1 [[buffer(2)]])
{

#line 134
    thread KernelContext_0 kernelContext_0;

#line 134
    (&kernelContext_0)->viewSet_0 = viewSet_1;

#line 134
    (&kernelContext_0)->passSet_0 = passSet_1;

    float2 _S2 = viewSet_1->frame_0->rows_0[int(13)].zw;
    float4 _S3 = viewSet_1->frame_0->temporalFeedback_0;
    float4 _S4 = ((passSet_1->sceneColor_0).sample((passSet_1->linearClamp_0), (_S1.uv_0), level((0.0))));

    float3 _S5 = _S4.xyz;

#line 140
    float3 minimum_0 = _S5;

#line 140
    float3 maximum_0 = _S5;

#line 140
    int y_0 = int(-1);

    for(;;)
    {

#line 142
        if(y_0 <= int(1))
        {
        }
        else
        {

#line 142
            break;
        }

#line 142
        int x_0 = int(-1);

        for(;;)
        {

#line 144
            if(x_0 <= int(1))
            {
            }
            else
            {

#line 144
                break;
            }

            float3 _S6 = ((passSet_1->sceneColor_0).sample((passSet_1->linearClamp_0), (_S1.uv_0 + float2(float(x_0), float(y_0)) * _S2), level((0.0)))).xyz;
            float3 _S7 = min(minimum_0, _S6);
            float3 _S8 = max(maximum_0, _S6);

#line 144
            int x_1 = x_0 + int(1);

#line 144
            minimum_0 = _S7;

#line 144
            maximum_0 = _S8;

#line 144
            x_0 = x_1;

#line 144
        }

#line 142
        y_0 = y_0 + int(1);

#line 142
    }

#line 163
    float _S9 = (((&kernelContext_0)->passSet_0->depth_0).sample((passSet_1->linearClamp_0), (_S1.uv_0), level((0.0))).x);
    float2 _S10 = _S1.uv_0 + (((&kernelContext_0)->passSet_0->velocity_0).sample((passSet_1->linearClamp_0), (_S1.uv_0), level((0.0))).xy);

#line 164
    bool _S11;
    if(all(_S10 >= (float2(0.0) )))
    {

#line 165
        _S11 = all(_S10 <= (float2(1.0) ));

#line 165
    }
    else
    {

#line 165
        _S11 = false;

#line 165
    }

    float3 _S12 = clamp((((&kernelContext_0)->passSet_0->historyColor_0).sample((passSet_1->linearClamp_0), (_S10), level((0.0)))).xyz, minimum_0, maximum_0);
    if((_S3.x) > 0.5)
    {
    }
    else
    {

#line 168
        _S11 = false;

#line 168
    }

#line 168
    if(_S11)
    {

#line 168
        _S11 = _S9 > 0.0;

#line 168
    }
    else
    {

#line 168
        _S11 = false;

#line 168
    }

#line 168
    float _S13;

#line 168
    if(_S11)
    {

#line 168
        _S13 = _S3.y;

#line 168
    }
    else
    {

#line 168
        _S13 = 0.0;

#line 168
    }

#line 168
    pixelOutput_0 _S14 = { float4(mix(_S5, _S12, float3(_S13) ), _S4.w) };
    return _S14;
}

)cy_msl";

}  // namespace cy::rendering::pipeline
