// SPDX-License-Identifier: MIT
#pragma once
// Compiled MSL for the selection mask and outline composite. GENERATED — do not edit by hand.
//
// Produced by src/rendering/selection/shaders/regenerate.py from selection_mask.slang and
// selection_outline.slang. Checked in rather than compiled by the build because the pass must exist
// in a build with no shader compiler at all.

#include <cy/core/base/types.h>

namespace cy::rendering::selection {

/// cyOutlineMaskVertex.metal, 5624 bytes.
inline constexpr char kOutlineMaskVertexMsl[] = R"cy_msl(#include <metal_stdlib>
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


#line 504
struct cyOutlineMaskVertex_Result_0
{
    float4 position_0 [[position]];
};


#line 504
struct vertexInput_0
{
    float3 modelPosition_1 [[attribute(0)]];
};


#line 37 "src/rendering/selection/shaders/selection_mask.slang"
struct CyOutlineMaskVertex_0
{
    float4 position_1;
};


#line 37
[[vertex]] cyOutlineMaskVertex_Result_0 cyOutlineMaskVertex(vertexInput_0 _S3 [[stage_in]], CyFrameViewSet_default_0 constant* cyFrameView_1 [[buffer(1)]], CyDrawPush_0 constant* cyDraw_1 [[buffer(2)]])
{

#line 37
    thread KernelContext_0 kernelContext_1;

#line 37
    (&kernelContext_1)->cyFrameView_0 = cyFrameView_1;

#line 37
    (&kernelContext_1)->cyDraw_0 = cyDraw_1;

#line 47
    thread CyOutlineMaskVertex_0 output_0;

#line 47
    thread CyInstanceTransform_0 _S4 = cyFrameView_1->instances_0[cyFrameView_1->drawInstances_0[(cyDraw_1->drawIndex_0) & 16777215U].instanceSlot_0];

#line 47
    float3 _S5 = transformToRelative_0(&_S4, _S3.modelPosition_1);

#line 47
    float4 _S6 = transformToClip_0(_S5, &kernelContext_1);
    (&output_0)->position_1 = _S6;

#line 48
    thread cyOutlineMaskVertex_Result_0 _S7;

#line 48
    (&_S7)->position_0 = output_0.position_1;

#line 48
    return _S7;
}

)cy_msl";

/// cyOutlineMaskFragment.metal, 553 bytes.
inline constexpr char kOutlineMaskFragmentMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 90 "core"
struct pixelOutput_0
{
    uint output_0 [[color(0)]];
};


#line 491 "src/rendering/shaders/cy/frame.slang"
struct CyDrawPush_0
{
    uint drawIndex_0;
};


#line 56 "src/rendering/selection/shaders/selection_mask.slang"
[[fragment]] pixelOutput_0 cyOutlineMaskFragment(float4 position_0 [[position]], CyDrawPush_0 constant* cyDraw_0 [[buffer(2)]])
{

#line 56
    pixelOutput_0 _S1 = { (cyDraw_0->drawIndex_0) >> 24U };

    return _S1;
}

)cy_msl";

/// cyOutlineVertex.metal, 798 bytes.
inline constexpr char kOutlineVertexMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 81 "src/rendering/selection/shaders/selection_outline.slang"
struct cyOutlineVertex_Result_0
{
    float4 position_0 [[position]];
};


#line 81
struct CyOutlineVertex_0
{
    float4 position_1;
};


#line 453 "core"
[[vertex]] cyOutlineVertex_Result_0 cyOutlineVertex(uint vertexId_0 [[vertex_id]])
{

#line 92 "src/rendering/selection/shaders/selection_outline.slang"
    thread CyOutlineVertex_0 output_0;
    (&output_0)->position_1 = float4(float2(float((vertexId_0 << 1U) & 2U), float(vertexId_0 & 2U)) * float2(2.0, -2.0) + float2(-1.0, 1.0), 1.0, 1.0);

#line 93
    thread cyOutlineVertex_Result_0 _S1;

#line 93
    (&_S1)->position_0 = output_0.position_1;

#line 93
    return _S1;
}

)cy_msl";

/// cyOutlineComposite.metal, 9415 bytes.
inline constexpr char kOutlineCompositeMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 55 "src/rendering/selection/shaders/selection_outline.slang"
struct CyOutlineConstants_0
{
    uint2 extent_0;
    uint radius_0;
    uint dash_0;
    float occludedAlpha_0;
    float occludedFill_0;
    float depthTolerance_0;
    uint flags_0;
};


#line 42
struct CyOutlineStyle_0
{
    uint colour_0;
    uint kind_0;
    float width_0;
    float strength_0;
};


#line 67
struct CyOutlineSet_default_0
{
    texture2d<uint, access::sample> mask_0;
    texture2d<float, access::sample> maskDepth_0;
    texture2d<float, access::sample> sceneDepth_0;
    CyOutlineStyle_0 device* styles_0;
};


#line 67
struct KernelContext_0
{
    CyOutlineConstants_0 constant* cyOutlineConstants_0;
    CyOutlineSet_default_0 constant* cyOutline_0;
};


#line 106
float sceneAt_0(int2 pixel_0, KernelContext_0 thread* kernelContext_0)
{
    int3 _S1 = int3(pixel_0, int(0));

#line 108
    float scene_0 = ((kernelContext_0->cyOutline_0->sceneDepth_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)).x);
    int _S2 = int((kernelContext_0->cyOutlineConstants_0->flags_0) >> 8U);
    if(_S2 == int(0))
    {
        return scene_0;
    }
    int2 _S3 = int2(kernelContext_0->cyOutlineConstants_0->extent_0) - int2(int(1)) ;
    int _S4 = - _S2;

#line 115
    float scene_1 = scene_0;

#line 115
    int dy_0 = _S4;

#line 115
    for(;;)
    {

#line 115
        if(dy_0 <= _S2)
        {
        }
        else
        {

#line 115
            break;
        }

#line 115
        int dx_0 = _S4;

        for(;;)
        {

#line 117
            if(dx_0 <= _S2)
            {
            }
            else
            {

#line 117
                break;
            }

            int3 _S5 = int3(clamp(pixel_0 + int2(dx_0, dy_0), int2(int(0), int(0)), _S3), int(0));

#line 120
            float _S6 = min(scene_1, ((kernelContext_0->cyOutline_0->sceneDepth_0).read(vec<uint,2>(((_S5)).xy), uint(((_S5)).z)).x));

#line 117
            int dx_1 = dx_0 + _S2;

#line 117
            scene_1 = _S6;

#line 117
            dx_0 = dx_1;

#line 117
        }

#line 115
        dy_0 = dy_0 + _S2;

#line 115
    }

#line 123
    return scene_1;
}

bool hidden_0(int2 pixel_1, KernelContext_0 thread* kernelContext_1)
{
    int3 _S7 = int3(pixel_1, int(0));

#line 128
    float _S8 = ((kernelContext_1->cyOutline_0->maskDepth_0).read(vec<uint,2>(((_S7)).xy), uint(((_S7)).z)).x);

#line 128
    float _S9 = sceneAt_0(pixel_1, kernelContext_1);

    return _S9 > (_S8 + _S8 * kernelContext_1->cyOutlineConstants_0->depthTolerance_0);
}


#line 97
float4 unpackColour_0(uint colour_1)
{
    return float4(float(colour_1 & 255U), float((colour_1 >> 8U) & 255U), float((colour_1 >> 16U) & 255U), float(colour_1 >> 24U)) / float4(255.0) ;
}


#line 133
float4 premultiplied_0(uint colour_2, float alpha_0)
{
    return float4(unpackColour_0(colour_2).xyz * float3(alpha_0) , alpha_0);
}


#line 135
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 139
[[fragment]] pixelOutput_0 cyOutlineComposite(float4 position_0 [[position]], CyOutlineConstants_0 constant* cyOutlineConstants_1 [[buffer(1)]], CyOutlineSet_default_0 constant* cyOutline_1 [[buffer(0)]])
{

#line 139
    thread KernelContext_0 kernelContext_2;

#line 139
    (&kernelContext_2)->cyOutlineConstants_0 = cyOutlineConstants_1;

#line 139
    (&kernelContext_2)->cyOutline_0 = cyOutline_1;

    int2 _S10 = int2(position_0.xy);
    bool _S11 = ((cyOutlineConstants_1->flags_0) & 1U) != 0U;
    int3 _S12 = int3(_S10, int(0));

#line 143
    uint _S13 = ((cyOutline_1->mask_0).read(vec<uint,2>(((_S12)).xy), uint(((_S12)).z)).x);

#line 143
    bool _S14;
    if(_S13 != 0U)
    {
        if(!_S11)
        {

#line 146
            _S14 = true;

#line 146
        }
        else
        {

#line 146
            _S14 = ((&kernelContext_2)->cyOutlineConstants_0->occludedFill_0) <= 0.0;

#line 146
        }

#line 146
        if(_S14)
        {

#line 146
            _S14 = true;

#line 146
        }
        else
        {

#line 146
            bool _S15 = hidden_0(_S10, &kernelContext_2);

#line 146
            _S14 = !_S15;

#line 146
        }

#line 146
        if(_S14)
        {
            discard_fragment();

#line 146
        }



        CyOutlineStyle_0 _S16 = (&kernelContext_2)->cyOutline_0->styles_0[_S13 - 1U];
        float _S17 = (&kernelContext_2)->cyOutlineConstants_0->occludedFill_0 * unpackColour_0(_S16.colour_0).w;
        if(_S17 <= 0.0)
        {
            discard_fragment();

#line 152
        }

#line 152
        pixelOutput_0 _S18 = { premultiplied_0(_S16.colour_0, _S17) };



        return _S18;
    }

    int _S19 = int((&kernelContext_2)->cyOutlineConstants_0->radius_0);
    int2 _S20 = int2((&kernelContext_2)->cyOutlineConstants_0->extent_0);



    int _S21 = - _S19;

#line 164
    int bestDistance_0 = _S19 * _S19 + int(1);

#line 164
    uint bestSlot_0 = 0U;

#line 164
    int2 bestPixel_0 = _S10;

#line 164
    int dy_1 = _S21;

#line 164
    for(;;)
    {

#line 164
        if(dy_1 <= _S19)
        {
        }
        else
        {

#line 164
            break;
        }

#line 164
        int bestDistance_1 = bestDistance_0;

#line 164
        uint bestSlot_1 = bestSlot_0;

#line 164
        int2 bestPixel_1 = bestPixel_0;

#line 164
        int dx_2 = _S21;

        for(;;)
        {

#line 166
            if(dx_2 <= _S19)
            {
            }
            else
            {

#line 166
                break;
            }
            int _S22 = dx_2 * dx_2 + dy_1 * dy_1;
            int2 _S23 = _S10 + int2(dx_2, dy_1);
            if(_S22 >= bestDistance_1)
            {

#line 170
                _S14 = true;

#line 170
            }
            else
            {

#line 170
                _S14 = (_S23.x) < int(0);

#line 170
            }

#line 170
            bool _S24;

#line 170
            if(_S14)
            {

#line 170
                _S24 = true;

#line 170
            }
            else
            {

#line 170
                _S24 = (_S23.y) < int(0);

#line 170
            }

#line 170
            bool _S25;

#line 170
            if(_S24)
            {

#line 170
                _S25 = true;

#line 170
            }
            else
            {

#line 170
                _S25 = (_S23.x) >= (_S20.x);

#line 170
            }

#line 170
            bool _S26;

#line 170
            if(_S25)
            {

#line 170
                _S26 = true;

#line 170
            }
            else
            {

#line 170
                _S26 = (_S23.y) >= (_S20.y);

#line 170
            }

#line 170
            if(_S26)
            {

                dx_2 = dx_2 + int(1);

#line 166
                continue;
            }

#line 175
            int3 _S27 = int3(_S23, int(0));

#line 175
            uint _S28 = ((cyOutline_1->mask_0).read(vec<uint,2>(((_S27)).xy), uint(((_S27)).z)).x);
            if(_S28 == 0U)
            {
                dx_2 = dx_2 + int(1);

#line 166
                continue;
            }

#line 180
            CyOutlineStyle_0 _S29 = (&kernelContext_2)->cyOutline_0->styles_0[_S28 - 1U];
            if(float(_S22) > (_S29.width_0 * _S29.width_0))
            {
                dx_2 = dx_2 + int(1);

#line 166
                continue;
            }

#line 166
            bestDistance_1 = _S22;

#line 166
            bestSlot_1 = _S28;

#line 166
            bestPixel_1 = _S23;

#line 166
            dx_2 = dx_2 + int(1);

#line 166
        }

#line 164
        int dy_2 = dy_1 + int(1);

#line 164
        bestDistance_0 = bestDistance_1;

#line 164
        bestSlot_0 = bestSlot_1;

#line 164
        bestPixel_0 = bestPixel_1;

#line 164
        dy_1 = dy_2;

#line 164
    }

#line 190
    if(bestSlot_0 == 0U)
    {
        discard_fragment();

#line 190
    }

#line 195
    CyOutlineStyle_0 _S30 = (&kernelContext_2)->cyOutline_0->styles_0[bestSlot_0 - 1U];

#line 195
    float alpha_1;

    if((_S30.kind_0) == 2U)
    {
        float _S31 = saturate((_S30.width_0 + 1.0 - sqrt(float(bestDistance_0))) / _S30.width_0);

#line 199
        alpha_1 = _S30.strength_0 * (_S31 * _S31);

#line 197
    }
    else
    {

#line 197
        alpha_1 = _S30.strength_0;

#line 197
    }

#line 202
    float alpha_2 = alpha_1 * unpackColour_0(_S30.colour_0).w;

#line 202
    bool _S32 = hidden_0(bestPixel_0, &kernelContext_2);
    if(_S32)
    {
        uint _S33 = (&kernelContext_2)->cyOutlineConstants_0->dash_0;
        if(!_S11)
        {

#line 206
            _S14 = true;

#line 206
        }
        else
        {

#line 206
            if(_S33 != 0U)
            {

#line 206
                uint _S34 = uint(_S10.x + _S10.y) / _S33;

#line 206
                _S14 = (_S34 & 1U) != 0U;

#line 206
            }
            else
            {

#line 206
                _S14 = false;

#line 206
            }

#line 206
        }

#line 206
        if(_S14)
        {
            discard_fragment();

#line 206
        }

#line 206
        alpha_1 = alpha_2 * (&kernelContext_2)->cyOutlineConstants_0->occludedAlpha_0;

#line 203
    }
    else
    {

#line 203
        alpha_1 = alpha_2;

#line 203
    }

#line 212
    if(alpha_1 <= 0.0)
    {
        discard_fragment();

#line 212
    }

#line 212
    pixelOutput_0 _S35 = { premultiplied_0(_S30.colour_0, alpha_1) };



    return _S35;
}

)cy_msl";

}  // namespace cy::rendering::selection
