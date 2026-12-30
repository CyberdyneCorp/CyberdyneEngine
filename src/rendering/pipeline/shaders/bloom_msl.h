#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for bloom's five passes. GENERATED — do not edit by hand.
//
// Produced by src/rendering/pipeline/shaders/embed_bloom.py from
// src/rendering/shaders/cy/bloom.slang. The vertex stage is the frame's own `fullscreenVertex`
// (`frame_spirv.h`, `frame_msl.h`) and is not repeated here.

#include <cy/core/base/types.h>

namespace cy::rendering::pipeline {

/// bloomPrefilter.metal, 8205 bytes.
inline constexpr char kBloomPrefilterMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 82 "cy/bloom.slang"
struct BloomFragment_0
{
    float4 position_0;
    float2 uv_0;
};


#line 82
struct BloomPassSet_default_0
{
    texture2d<float, access::sample> source_0;
    texture2d<float, access::sample> detail_0;
    sampler linearClamp_0;
    texture2d<float, access::sample> lensDirt_0;
    texture2d<float, access::sample> depth_0;
};


#line 51
struct BloomPush_0
{
    float4 extents_0;
    float4 detail_1;
    float4 threshold_0;
    float4 blend_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    BloomPassSet_default_0 constant* bloomSet_0;
    BloomPush_0 constant* bloomPush_0;
};


#line 195 "cy/bloom.slang"
float2 targetUv_0(const BloomFragment_0 thread* input_0, KernelContext_0 thread* kernelContext_0)
{
    return input_0->position_0.xy * kernelContext_0->bloomPush_0->extents_0.zw;
}


#line 24 "./cy/color.slang"
float luminance_0(float3 linear_0)
{
    return dot(linear_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229));
}


#line 93 "cy/bloom.slang"
float3 prefilter_0(float3 scene_0, KernelContext_0 thread* kernelContext_1)
{

    float _S1 = scene_0.x;

#line 96
    float contribution_0;

#line 96
    if(_S1 < 65504.0)
    {

#line 96
        contribution_0 = _S1;

#line 96
    }
    else
    {

#line 96
        contribution_0 = 65504.0;

#line 96
    }
    float _S2 = scene_0.y;

#line 97
    float _S3;

#line 97
    if(_S2 < 65504.0)
    {

#line 97
        _S3 = _S2;

#line 97
    }
    else
    {

#line 97
        _S3 = 65504.0;

#line 97
    }
    float _S4 = scene_0.z;

#line 98
    float _S5;

#line 98
    if(_S4 < 65504.0)
    {

#line 98
        _S5 = _S4;

#line 98
    }
    else
    {

#line 98
        _S5 = 65504.0;

#line 98
    }

#line 96
    float3 _S6 = float3(contribution_0, _S3, _S5);


    float _S7 = kernelContext_1->bloomPush_0->threshold_0.x;
    float _S8 = kernelContext_1->bloomPush_0->threshold_0.y;
    float _S9 = luminance_0(_S6);

    if(_S8 > 9.99999997475242708e-07)
    {
        float _S10 = clamp(_S9 - _S7 + _S8, 0.0, 2.0 * _S8);

#line 105
        contribution_0 = _S10 * _S10 / (4.0 * _S8);

#line 103
    }
    else
    {

#line 103
        contribution_0 = 0.0;

#line 103
    }

#line 108
    float _S11 = max(_S9 - _S7, contribution_0);
    if(_S9 > 9.99999997475242708e-07)
    {

#line 109
        contribution_0 = _S11 / _S9;

#line 109
    }
    else
    {

#line 109
        contribution_0 = 0.0;

#line 109
    }
    return _S6 * float3(contribution_0) ;
}

float3 tap_0(texture2d<float, access::sample> texture_0, float2 uv_1, bool thresholded_0, KernelContext_0 thread* kernelContext_2)
{
    float3 _S12 = ((texture_0).sample((kernelContext_2->bloomSet_0->linearClamp_0), (uv_1), level((0.0)))).xyz;

#line 115
    float3 _S13;
    if(thresholded_0)
    {

#line 116
        float3 _S14 = prefilter_0(_S12, kernelContext_2);

#line 116
        _S13 = _S14;

#line 116
    }
    else
    {

#line 116
        _S13 = _S12;

#line 116
    }

#line 116
    return _S13;
}


#line 127
struct BoxWeights_0
{
    float centre_0;
    float topLeft_0;
    float topRight_0;
    float bottomLeft_0;
    float bottomRight_0;
};


#line 127
BoxWeights_0 BoxWeights_x24init_0(float centre_1, float topLeft_1, float topRight_1, float bottomLeft_1, float bottomRight_1)
{

#line 127
    thread BoxWeights_0 _S15;

    (&_S15)->centre_0 = centre_1;
    (&_S15)->topLeft_0 = topLeft_1;
    (&_S15)->topRight_0 = topRight_1;
    (&_S15)->bottomLeft_0 = bottomLeft_1;
    (&_S15)->bottomRight_0 = bottomRight_1;

#line 127
    return _S15;
}


#line 121
float karisWeight_0(float3 group_0, KernelContext_0 thread* kernelContext_3)
{
    return 1.0 / (1.0 + luminance_0(group_0) * kernelContext_3->bloomPush_0->threshold_0.z);
}


#line 140
float3 downsample13_0(texture2d<float, access::sample> texture_1, float2 uv_2, float2 texel_0, bool first_0, KernelContext_0 thread* kernelContext_4)
{

#line 140
    float3 _S16 = tap_0(texture_1, uv_2 + texel_0 * float2(-2.0, -2.0), first_0, kernelContext_4);

#line 140
    float3 _S17 = tap_0(texture_1, uv_2 + texel_0 * float2(0.0, -2.0), first_0, kernelContext_4);

#line 140
    float3 _S18 = tap_0(texture_1, uv_2 + texel_0 * float2(2.0, -2.0), first_0, kernelContext_4);

#line 140
    float3 _S19 = tap_0(texture_1, uv_2 + texel_0 * float2(-1.0, -1.0), first_0, kernelContext_4);

#line 140
    float3 _S20 = tap_0(texture_1, uv_2 + texel_0 * float2(1.0, -1.0), first_0, kernelContext_4);

#line 140
    float3 _S21 = tap_0(texture_1, uv_2 + texel_0 * float2(-2.0, 0.0), first_0, kernelContext_4);

#line 140
    float3 _S22 = tap_0(texture_1, uv_2, first_0, kernelContext_4);

#line 140
    float3 _S23 = tap_0(texture_1, uv_2 + texel_0 * float2(2.0, 0.0), first_0, kernelContext_4);

#line 140
    float3 _S24 = tap_0(texture_1, uv_2 + texel_0 * float2(-1.0, 1.0), first_0, kernelContext_4);

#line 140
    float3 _S25 = tap_0(texture_1, uv_2 + texel_0, first_0, kernelContext_4);

#line 140
    float3 _S26 = tap_0(texture_1, uv_2 + texel_0 * float2(-2.0, 2.0), first_0, kernelContext_4);

#line 140
    float3 _S27 = tap_0(texture_1, uv_2 + texel_0 * float2(0.0, 2.0), first_0, kernelContext_4);

#line 140
    float3 _S28 = tap_0(texture_1, uv_2 + texel_0 * float2(2.0, 2.0), first_0, kernelContext_4);

#line 140
    float3 _S29 = float3(0.25) ;

#line 156
    float3 _S30 = (_S19 + _S20 + _S24 + _S25) * _S29;
    float3 _S31 = (_S16 + _S17 + _S21 + _S22) * _S29;
    float3 _S32 = (_S17 + _S18 + _S22 + _S23) * _S29;
    float3 _S33 = (_S21 + _S22 + _S26 + _S27) * _S29;
    float3 _S34 = (_S22 + _S23 + _S27 + _S28) * _S29;

    thread BoxWeights_0 weights_0 = BoxWeights_x24init_0(0.5, 0.125, 0.125, 0.125, 0.125);

#line 162
    bool _S35;
    if(first_0)
    {

#line 163
        _S35 = (kernelContext_4->bloomPush_0->threshold_0.w) > 0.5;

#line 163
    }
    else
    {

#line 163
        _S35 = false;

#line 163
    }

#line 163
    if(_S35)
    {

#line 163
        float _S36 = karisWeight_0(_S30, kernelContext_4);

        (&weights_0)->centre_0 = (&weights_0)->centre_0 * _S36;

#line 165
        float _S37 = karisWeight_0(_S31, kernelContext_4);
        (&weights_0)->topLeft_0 = (&weights_0)->topLeft_0 * _S37;

#line 166
        float _S38 = karisWeight_0(_S32, kernelContext_4);
        (&weights_0)->topRight_0 = (&weights_0)->topRight_0 * _S38;

#line 167
        float _S39 = karisWeight_0(_S33, kernelContext_4);
        (&weights_0)->bottomLeft_0 = (&weights_0)->bottomLeft_0 * _S39;

#line 168
        float _S40 = karisWeight_0(_S34, kernelContext_4);
        (&weights_0)->bottomRight_0 = (&weights_0)->bottomRight_0 * _S40;

#line 163
    }

#line 175
    return (_S30 * float3((&weights_0)->centre_0)  + _S31 * float3((&weights_0)->topLeft_0)  + _S32 * float3((&weights_0)->topRight_0)  + _S33 * float3((&weights_0)->bottomLeft_0)  + _S34 * float3((&weights_0)->bottomRight_0) ) / float3(max((&weights_0)->centre_0 + (&weights_0)->topLeft_0 + (&weights_0)->topRight_0 + (&weights_0)->bottomLeft_0 + (&weights_0)->bottomRight_0, 9.99999997475242708e-07)) ;
}


#line 175
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 175
struct pixelInput_0
{
    float2 uv_3 [[user(TEXCOORD)]];
};


#line 201
[[fragment]] pixelOutput_0 bloomPrefilter(pixelInput_0 _S41 [[stage_in]], float4 position_1 [[position]], BloomPassSet_default_0 constant* bloomSet_1 [[buffer(2)]], BloomPush_0 constant* bloomPush_1 [[buffer(3)]])
{

#line 201
    thread KernelContext_0 kernelContext_5;

#line 201
    (&kernelContext_5)->bloomSet_0 = bloomSet_1;

#line 201
    (&kernelContext_5)->bloomPush_0 = bloomPush_1;

#line 201
    texture2d<float, access::sample> _S42 = bloomSet_1->source_0;

#line 201
    thread BloomFragment_0 _S43;

#line 201
    (&_S43)->position_0 = position_1;

#line 201
    (&_S43)->uv_0 = _S41.uv_3;

#line 201
    float2 _S44 = targetUv_0(&_S43, &kernelContext_5);

#line 201
    float3 _S45 = downsample13_0(_S42, _S44, (&kernelContext_5)->bloomPush_0->extents_0.xy, true, &kernelContext_5);

#line 201
    pixelOutput_0 _S46 = { float4(_S45, 1.0) };


    return _S46;
}

)cy_msl";

/// bloomDownsample.metal, 8207 bytes.
inline constexpr char kBloomDownsampleMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 82 "cy/bloom.slang"
struct BloomFragment_0
{
    float4 position_0;
    float2 uv_0;
};


#line 82
struct BloomPassSet_default_0
{
    texture2d<float, access::sample> source_0;
    texture2d<float, access::sample> detail_0;
    sampler linearClamp_0;
    texture2d<float, access::sample> lensDirt_0;
    texture2d<float, access::sample> depth_0;
};


#line 51
struct BloomPush_0
{
    float4 extents_0;
    float4 detail_1;
    float4 threshold_0;
    float4 blend_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    BloomPassSet_default_0 constant* bloomSet_0;
    BloomPush_0 constant* bloomPush_0;
};


#line 195 "cy/bloom.slang"
float2 targetUv_0(const BloomFragment_0 thread* input_0, KernelContext_0 thread* kernelContext_0)
{
    return input_0->position_0.xy * kernelContext_0->bloomPush_0->extents_0.zw;
}


#line 24 "./cy/color.slang"
float luminance_0(float3 linear_0)
{
    return dot(linear_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229));
}


#line 93 "cy/bloom.slang"
float3 prefilter_0(float3 scene_0, KernelContext_0 thread* kernelContext_1)
{

    float _S1 = scene_0.x;

#line 96
    float contribution_0;

#line 96
    if(_S1 < 65504.0)
    {

#line 96
        contribution_0 = _S1;

#line 96
    }
    else
    {

#line 96
        contribution_0 = 65504.0;

#line 96
    }
    float _S2 = scene_0.y;

#line 97
    float _S3;

#line 97
    if(_S2 < 65504.0)
    {

#line 97
        _S3 = _S2;

#line 97
    }
    else
    {

#line 97
        _S3 = 65504.0;

#line 97
    }
    float _S4 = scene_0.z;

#line 98
    float _S5;

#line 98
    if(_S4 < 65504.0)
    {

#line 98
        _S5 = _S4;

#line 98
    }
    else
    {

#line 98
        _S5 = 65504.0;

#line 98
    }

#line 96
    float3 _S6 = float3(contribution_0, _S3, _S5);


    float _S7 = kernelContext_1->bloomPush_0->threshold_0.x;
    float _S8 = kernelContext_1->bloomPush_0->threshold_0.y;
    float _S9 = luminance_0(_S6);

    if(_S8 > 9.99999997475242708e-07)
    {
        float _S10 = clamp(_S9 - _S7 + _S8, 0.0, 2.0 * _S8);

#line 105
        contribution_0 = _S10 * _S10 / (4.0 * _S8);

#line 103
    }
    else
    {

#line 103
        contribution_0 = 0.0;

#line 103
    }

#line 108
    float _S11 = max(_S9 - _S7, contribution_0);
    if(_S9 > 9.99999997475242708e-07)
    {

#line 109
        contribution_0 = _S11 / _S9;

#line 109
    }
    else
    {

#line 109
        contribution_0 = 0.0;

#line 109
    }
    return _S6 * float3(contribution_0) ;
}

float3 tap_0(texture2d<float, access::sample> texture_0, float2 uv_1, bool thresholded_0, KernelContext_0 thread* kernelContext_2)
{
    float3 _S12 = ((texture_0).sample((kernelContext_2->bloomSet_0->linearClamp_0), (uv_1), level((0.0)))).xyz;

#line 115
    float3 _S13;
    if(thresholded_0)
    {

#line 116
        float3 _S14 = prefilter_0(_S12, kernelContext_2);

#line 116
        _S13 = _S14;

#line 116
    }
    else
    {

#line 116
        _S13 = _S12;

#line 116
    }

#line 116
    return _S13;
}


#line 127
struct BoxWeights_0
{
    float centre_0;
    float topLeft_0;
    float topRight_0;
    float bottomLeft_0;
    float bottomRight_0;
};


#line 127
BoxWeights_0 BoxWeights_x24init_0(float centre_1, float topLeft_1, float topRight_1, float bottomLeft_1, float bottomRight_1)
{

#line 127
    thread BoxWeights_0 _S15;

    (&_S15)->centre_0 = centre_1;
    (&_S15)->topLeft_0 = topLeft_1;
    (&_S15)->topRight_0 = topRight_1;
    (&_S15)->bottomLeft_0 = bottomLeft_1;
    (&_S15)->bottomRight_0 = bottomRight_1;

#line 127
    return _S15;
}


#line 121
float karisWeight_0(float3 group_0, KernelContext_0 thread* kernelContext_3)
{
    return 1.0 / (1.0 + luminance_0(group_0) * kernelContext_3->bloomPush_0->threshold_0.z);
}


#line 140
float3 downsample13_0(texture2d<float, access::sample> texture_1, float2 uv_2, float2 texel_0, bool first_0, KernelContext_0 thread* kernelContext_4)
{

#line 140
    float3 _S16 = tap_0(texture_1, uv_2 + texel_0 * float2(-2.0, -2.0), first_0, kernelContext_4);

#line 140
    float3 _S17 = tap_0(texture_1, uv_2 + texel_0 * float2(0.0, -2.0), first_0, kernelContext_4);

#line 140
    float3 _S18 = tap_0(texture_1, uv_2 + texel_0 * float2(2.0, -2.0), first_0, kernelContext_4);

#line 140
    float3 _S19 = tap_0(texture_1, uv_2 + texel_0 * float2(-1.0, -1.0), first_0, kernelContext_4);

#line 140
    float3 _S20 = tap_0(texture_1, uv_2 + texel_0 * float2(1.0, -1.0), first_0, kernelContext_4);

#line 140
    float3 _S21 = tap_0(texture_1, uv_2 + texel_0 * float2(-2.0, 0.0), first_0, kernelContext_4);

#line 140
    float3 _S22 = tap_0(texture_1, uv_2, first_0, kernelContext_4);

#line 140
    float3 _S23 = tap_0(texture_1, uv_2 + texel_0 * float2(2.0, 0.0), first_0, kernelContext_4);

#line 140
    float3 _S24 = tap_0(texture_1, uv_2 + texel_0 * float2(-1.0, 1.0), first_0, kernelContext_4);

#line 140
    float3 _S25 = tap_0(texture_1, uv_2 + texel_0, first_0, kernelContext_4);

#line 140
    float3 _S26 = tap_0(texture_1, uv_2 + texel_0 * float2(-2.0, 2.0), first_0, kernelContext_4);

#line 140
    float3 _S27 = tap_0(texture_1, uv_2 + texel_0 * float2(0.0, 2.0), first_0, kernelContext_4);

#line 140
    float3 _S28 = tap_0(texture_1, uv_2 + texel_0 * float2(2.0, 2.0), first_0, kernelContext_4);

#line 140
    float3 _S29 = float3(0.25) ;

#line 156
    float3 _S30 = (_S19 + _S20 + _S24 + _S25) * _S29;
    float3 _S31 = (_S16 + _S17 + _S21 + _S22) * _S29;
    float3 _S32 = (_S17 + _S18 + _S22 + _S23) * _S29;
    float3 _S33 = (_S21 + _S22 + _S26 + _S27) * _S29;
    float3 _S34 = (_S22 + _S23 + _S27 + _S28) * _S29;

    thread BoxWeights_0 weights_0 = BoxWeights_x24init_0(0.5, 0.125, 0.125, 0.125, 0.125);

#line 162
    bool _S35;
    if(first_0)
    {

#line 163
        _S35 = (kernelContext_4->bloomPush_0->threshold_0.w) > 0.5;

#line 163
    }
    else
    {

#line 163
        _S35 = false;

#line 163
    }

#line 163
    if(_S35)
    {

#line 163
        float _S36 = karisWeight_0(_S30, kernelContext_4);

        (&weights_0)->centre_0 = (&weights_0)->centre_0 * _S36;

#line 165
        float _S37 = karisWeight_0(_S31, kernelContext_4);
        (&weights_0)->topLeft_0 = (&weights_0)->topLeft_0 * _S37;

#line 166
        float _S38 = karisWeight_0(_S32, kernelContext_4);
        (&weights_0)->topRight_0 = (&weights_0)->topRight_0 * _S38;

#line 167
        float _S39 = karisWeight_0(_S33, kernelContext_4);
        (&weights_0)->bottomLeft_0 = (&weights_0)->bottomLeft_0 * _S39;

#line 168
        float _S40 = karisWeight_0(_S34, kernelContext_4);
        (&weights_0)->bottomRight_0 = (&weights_0)->bottomRight_0 * _S40;

#line 163
    }

#line 175
    return (_S30 * float3((&weights_0)->centre_0)  + _S31 * float3((&weights_0)->topLeft_0)  + _S32 * float3((&weights_0)->topRight_0)  + _S33 * float3((&weights_0)->bottomLeft_0)  + _S34 * float3((&weights_0)->bottomRight_0) ) / float3(max((&weights_0)->centre_0 + (&weights_0)->topLeft_0 + (&weights_0)->topRight_0 + (&weights_0)->bottomLeft_0 + (&weights_0)->bottomRight_0, 9.99999997475242708e-07)) ;
}


#line 175
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 175
struct pixelInput_0
{
    float2 uv_3 [[user(TEXCOORD)]];
};


#line 208
[[fragment]] pixelOutput_0 bloomDownsample(pixelInput_0 _S41 [[stage_in]], float4 position_1 [[position]], BloomPassSet_default_0 constant* bloomSet_1 [[buffer(2)]], BloomPush_0 constant* bloomPush_1 [[buffer(3)]])
{

#line 208
    thread KernelContext_0 kernelContext_5;

#line 208
    (&kernelContext_5)->bloomSet_0 = bloomSet_1;

#line 208
    (&kernelContext_5)->bloomPush_0 = bloomPush_1;

#line 208
    texture2d<float, access::sample> _S42 = bloomSet_1->source_0;

#line 208
    thread BloomFragment_0 _S43;

#line 208
    (&_S43)->position_0 = position_1;

#line 208
    (&_S43)->uv_0 = _S41.uv_3;

#line 208
    float2 _S44 = targetUv_0(&_S43, &kernelContext_5);

#line 208
    float3 _S45 = downsample13_0(_S42, _S44, (&kernelContext_5)->bloomPush_0->extents_0.xy, false, &kernelContext_5);

#line 208
    pixelOutput_0 _S46 = { float4(_S45, 1.0) };


    return _S46;
}

)cy_msl";

/// bloomUpsample.metal, 5890 bytes.
inline constexpr char kBloomUpsampleMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 82 "cy/bloom.slang"
struct BloomFragment_0
{
    float4 position_0;
    float2 uv_0;
};


#line 51
struct BloomPush_0
{
    float4 extents_0;
    float4 detail_0;
    float4 threshold_0;
    float4 blend_0;
};


#line 5319 "core.meta.slang"
struct BloomPassSet_default_0
{
    texture2d<float, access::sample> source_0;
    texture2d<float, access::sample> detail_1;
    sampler linearClamp_0;
    texture2d<float, access::sample> lensDirt_0;
    texture2d<float, access::sample> depth_0;
};


#line 5319
struct KernelContext_0
{
    BloomPush_0 constant* bloomPush_0;
    BloomPassSet_default_0 constant* bloomSet_0;
};


#line 195 "cy/bloom.slang"
float2 targetUv_0(const BloomFragment_0 thread* input_0, KernelContext_0 thread* kernelContext_0)
{
    return input_0->position_0.xy * kernelContext_0->bloomPush_0->extents_0.zw;
}


#line 24 "./cy/color.slang"
float luminance_0(float3 linear_0)
{
    return dot(linear_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229));
}


#line 93 "cy/bloom.slang"
float3 prefilter_0(float3 scene_0, KernelContext_0 thread* kernelContext_1)
{

    float _S1 = scene_0.x;

#line 96
    float contribution_0;

#line 96
    if(_S1 < 65504.0)
    {

#line 96
        contribution_0 = _S1;

#line 96
    }
    else
    {

#line 96
        contribution_0 = 65504.0;

#line 96
    }
    float _S2 = scene_0.y;

#line 97
    float _S3;

#line 97
    if(_S2 < 65504.0)
    {

#line 97
        _S3 = _S2;

#line 97
    }
    else
    {

#line 97
        _S3 = 65504.0;

#line 97
    }
    float _S4 = scene_0.z;

#line 98
    float _S5;

#line 98
    if(_S4 < 65504.0)
    {

#line 98
        _S5 = _S4;

#line 98
    }
    else
    {

#line 98
        _S5 = 65504.0;

#line 98
    }

#line 96
    float3 _S6 = float3(contribution_0, _S3, _S5);


    float _S7 = kernelContext_1->bloomPush_0->threshold_0.x;
    float _S8 = kernelContext_1->bloomPush_0->threshold_0.y;
    float _S9 = luminance_0(_S6);

    if(_S8 > 9.99999997475242708e-07)
    {
        float _S10 = clamp(_S9 - _S7 + _S8, 0.0, 2.0 * _S8);

#line 105
        contribution_0 = _S10 * _S10 / (4.0 * _S8);

#line 103
    }
    else
    {

#line 103
        contribution_0 = 0.0;

#line 103
    }

#line 108
    float _S11 = max(_S9 - _S7, contribution_0);
    if(_S9 > 9.99999997475242708e-07)
    {

#line 109
        contribution_0 = _S11 / _S9;

#line 109
    }
    else
    {

#line 109
        contribution_0 = 0.0;

#line 109
    }
    return _S6 * float3(contribution_0) ;
}

float3 tap_0(texture2d<float, access::sample> texture_0, float2 uv_1, bool thresholded_0, KernelContext_0 thread* kernelContext_2)
{
    float3 _S12 = ((texture_0).sample((kernelContext_2->bloomSet_0->linearClamp_0), (uv_1), level((0.0)))).xyz;

#line 115
    float3 _S13;
    if(thresholded_0)
    {

#line 116
        float3 _S14 = prefilter_0(_S12, kernelContext_2);

#line 116
        _S13 = _S14;

#line 116
    }
    else
    {

#line 116
        _S13 = _S12;

#line 116
    }

#line 116
    return _S13;
}


#line 180
float3 tent_0(texture2d<float, access::sample> texture_1, float2 uv_2, float2 texel_0, KernelContext_0 thread* kernelContext_3)
{
    float2 _S15 = texel_0 * float2(kernelContext_3->bloomPush_0->blend_0.z, 1.0);

#line 182
    float3 _S16 = tap_0(texture_1, uv_2, false, kernelContext_3);
    float3 sum_0 = _S16 * float3(4.0) ;
    float _S17 = _S15.x;

#line 184
    float _S18 = - _S17;

#line 184
    float3 _S19 = tap_0(texture_1, uv_2 + float2(_S18, 0.0), false, kernelContext_3);

#line 184
    float3 _S20 = float3(2.0) ;

#line 184
    float3 sum_1 = sum_0 + _S19 * _S20;

#line 184
    float3 _S21 = tap_0(texture_1, uv_2 + float2(_S17, 0.0), false, kernelContext_3);
    float3 sum_2 = sum_1 + _S21 * _S20;
    float _S22 = _S15.y;

#line 186
    float _S23 = - _S22;

#line 186
    float3 _S24 = tap_0(texture_1, uv_2 + float2(0.0, _S23), false, kernelContext_3);

#line 186
    float3 sum_3 = sum_2 + _S24 * _S20;

#line 186
    float3 _S25 = tap_0(texture_1, uv_2 + float2(0.0, _S22), false, kernelContext_3);
    float3 sum_4 = sum_3 + _S25 * _S20;

#line 187
    float3 _S26 = tap_0(texture_1, uv_2 + float2(_S18, _S23), false, kernelContext_3);
    float3 sum_5 = sum_4 + _S26;

#line 188
    float3 _S27 = tap_0(texture_1, uv_2 + float2(_S17, _S23), false, kernelContext_3);
    float3 sum_6 = sum_5 + _S27;

#line 189
    float3 _S28 = tap_0(texture_1, uv_2 + float2(_S18, _S22), false, kernelContext_3);
    float3 sum_7 = sum_6 + _S28;

#line 190
    float3 _S29 = tap_0(texture_1, uv_2 + float2(_S17, _S22), false, kernelContext_3);

    return (sum_7 + _S29) * float3(0.0625) ;
}


#line 192
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 192
struct pixelInput_0
{
    float2 uv_3 [[user(TEXCOORD)]];
};


#line 216
[[fragment]] pixelOutput_0 bloomUpsample(pixelInput_0 _S30 [[stage_in]], float4 position_1 [[position]], BloomPush_0 constant* bloomPush_1 [[buffer(3)]], BloomPassSet_default_0 constant* bloomSet_1 [[buffer(2)]])
{

#line 216
    thread KernelContext_0 kernelContext_4;

#line 216
    (&kernelContext_4)->bloomPush_0 = bloomPush_1;

#line 216
    (&kernelContext_4)->bloomSet_0 = bloomSet_1;

#line 216
    thread BloomFragment_0 _S31;

#line 216
    (&_S31)->position_0 = position_1;

#line 216
    (&_S31)->uv_0 = _S30.uv_3;

#line 216
    float2 _S32 = targetUv_0(&_S31, &kernelContext_4);

#line 216
    float3 _S33 = tap_0((&kernelContext_4)->bloomSet_0->source_0, _S32, false, &kernelContext_4);

#line 216
    float3 _S34 = tent_0((&kernelContext_4)->bloomSet_0->detail_1, _S32, (&kernelContext_4)->bloomPush_0->detail_0.xy, &kernelContext_4);

#line 216
    pixelOutput_0 _S35 = { float4(mix(_S33, _S34, float3((&kernelContext_4)->bloomPush_0->blend_0.y) ), 1.0) };

#line 221
    return _S35;
}

)cy_msl";

/// bloomComposite.metal, 6495 bytes.
inline constexpr char kBloomCompositeMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 82 "cy/bloom.slang"
struct BloomFragment_0
{
    float4 position_0;
    float2 uv_0;
};


#line 82
struct BloomPassSet_default_0
{
    texture2d<float, access::sample> source_0;
    texture2d<float, access::sample> detail_0;
    sampler linearClamp_0;
    texture2d<float, access::sample> lensDirt_0;
    texture2d<float, access::sample> depth_0;
};


#line 51
struct BloomPush_0
{
    float4 extents_0;
    float4 detail_1;
    float4 threshold_0;
    float4 blend_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    BloomPassSet_default_0 constant* bloomSet_0;
    BloomPush_0 constant* bloomPush_0;
};


#line 195 "cy/bloom.slang"
float2 targetUv_0(const BloomFragment_0 thread* input_0, KernelContext_0 thread* kernelContext_0)
{
    return input_0->position_0.xy * kernelContext_0->bloomPush_0->extents_0.zw;
}


#line 24 "./cy/color.slang"
float luminance_0(float3 linear_0)
{
    return dot(linear_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229));
}


#line 93 "cy/bloom.slang"
float3 prefilter_0(float3 scene_0, KernelContext_0 thread* kernelContext_1)
{

    float _S1 = scene_0.x;

#line 96
    float contribution_0;

#line 96
    if(_S1 < 65504.0)
    {

#line 96
        contribution_0 = _S1;

#line 96
    }
    else
    {

#line 96
        contribution_0 = 65504.0;

#line 96
    }
    float _S2 = scene_0.y;

#line 97
    float _S3;

#line 97
    if(_S2 < 65504.0)
    {

#line 97
        _S3 = _S2;

#line 97
    }
    else
    {

#line 97
        _S3 = 65504.0;

#line 97
    }
    float _S4 = scene_0.z;

#line 98
    float _S5;

#line 98
    if(_S4 < 65504.0)
    {

#line 98
        _S5 = _S4;

#line 98
    }
    else
    {

#line 98
        _S5 = 65504.0;

#line 98
    }

#line 96
    float3 _S6 = float3(contribution_0, _S3, _S5);


    float _S7 = kernelContext_1->bloomPush_0->threshold_0.x;
    float _S8 = kernelContext_1->bloomPush_0->threshold_0.y;
    float _S9 = luminance_0(_S6);

    if(_S8 > 9.99999997475242708e-07)
    {
        float _S10 = clamp(_S9 - _S7 + _S8, 0.0, 2.0 * _S8);

#line 105
        contribution_0 = _S10 * _S10 / (4.0 * _S8);

#line 103
    }
    else
    {

#line 103
        contribution_0 = 0.0;

#line 103
    }

#line 108
    float _S11 = max(_S9 - _S7, contribution_0);
    if(_S9 > 9.99999997475242708e-07)
    {

#line 109
        contribution_0 = _S11 / _S9;

#line 109
    }
    else
    {

#line 109
        contribution_0 = 0.0;

#line 109
    }
    return _S6 * float3(contribution_0) ;
}

float3 tap_0(texture2d<float, access::sample> texture_0, float2 uv_1, bool thresholded_0, KernelContext_0 thread* kernelContext_2)
{
    float3 _S12 = ((texture_0).sample((kernelContext_2->bloomSet_0->linearClamp_0), (uv_1), level((0.0)))).xyz;

#line 115
    float3 _S13;
    if(thresholded_0)
    {

#line 116
        float3 _S14 = prefilter_0(_S12, kernelContext_2);

#line 116
        _S13 = _S14;

#line 116
    }
    else
    {

#line 116
        _S13 = _S12;

#line 116
    }

#line 116
    return _S13;
}


#line 180
float3 tent_0(texture2d<float, access::sample> texture_1, float2 uv_2, float2 texel_0, KernelContext_0 thread* kernelContext_3)
{
    float2 _S15 = texel_0 * float2(kernelContext_3->bloomPush_0->blend_0.z, 1.0);

#line 182
    float3 _S16 = tap_0(texture_1, uv_2, false, kernelContext_3);
    float3 sum_0 = _S16 * float3(4.0) ;
    float _S17 = _S15.x;

#line 184
    float _S18 = - _S17;

#line 184
    float3 _S19 = tap_0(texture_1, uv_2 + float2(_S18, 0.0), false, kernelContext_3);

#line 184
    float3 _S20 = float3(2.0) ;

#line 184
    float3 sum_1 = sum_0 + _S19 * _S20;

#line 184
    float3 _S21 = tap_0(texture_1, uv_2 + float2(_S17, 0.0), false, kernelContext_3);
    float3 sum_2 = sum_1 + _S21 * _S20;
    float _S22 = _S15.y;

#line 186
    float _S23 = - _S22;

#line 186
    float3 _S24 = tap_0(texture_1, uv_2 + float2(0.0, _S23), false, kernelContext_3);

#line 186
    float3 sum_3 = sum_2 + _S24 * _S20;

#line 186
    float3 _S25 = tap_0(texture_1, uv_2 + float2(0.0, _S22), false, kernelContext_3);
    float3 sum_4 = sum_3 + _S25 * _S20;

#line 187
    float3 _S26 = tap_0(texture_1, uv_2 + float2(_S18, _S23), false, kernelContext_3);
    float3 sum_5 = sum_4 + _S26;

#line 188
    float3 _S27 = tap_0(texture_1, uv_2 + float2(_S17, _S23), false, kernelContext_3);
    float3 sum_6 = sum_5 + _S27;

#line 189
    float3 _S28 = tap_0(texture_1, uv_2 + float2(_S18, _S22), false, kernelContext_3);
    float3 sum_7 = sum_6 + _S28;

#line 190
    float3 _S29 = tap_0(texture_1, uv_2 + float2(_S17, _S22), false, kernelContext_3);

    return (sum_7 + _S29) * float3(0.0625) ;
}


#line 192
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 192
struct pixelInput_0
{
    float2 uv_3 [[user(TEXCOORD)]];
};


#line 226
[[fragment]] pixelOutput_0 bloomComposite(pixelInput_0 _S30 [[stage_in]], float4 position_1 [[position]], BloomPassSet_default_0 constant* bloomSet_1 [[buffer(2)]], BloomPush_0 constant* bloomPush_1 [[buffer(3)]])
{

#line 226
    thread KernelContext_0 kernelContext_4;

#line 226
    (&kernelContext_4)->bloomSet_0 = bloomSet_1;

#line 226
    (&kernelContext_4)->bloomPush_0 = bloomPush_1;

    int3 _S31 = int3(int2(position_1.xy), int(0));

#line 228
    float4 _S32 = ((bloomSet_1->source_0).read(vec<uint,2>(((_S31)).xy), uint(((_S31)).z)));

#line 228
    thread BloomFragment_0 _S33;

#line 228
    (&_S33)->position_0 = position_1;

#line 228
    (&_S33)->uv_0 = _S30.uv_3;

#line 228
    float2 _S34 = targetUv_0(&_S33, &kernelContext_4);

#line 228
    float3 _S35 = tent_0((&kernelContext_4)->bloomSet_0->detail_0, _S34, (&kernelContext_4)->bloomPush_0->detail_1.xy, &kernelContext_4);

#line 228
    float3 bloom_0;


    if(((&kernelContext_4)->bloomPush_0->blend_0.w) > 0.0)
    {

#line 231
        bloom_0 = _S35 * (float3(1.0)  + (((&kernelContext_4)->bloomSet_0->lensDirt_0).sample(((&kernelContext_4)->bloomSet_0->linearClamp_0), (_S34), level((0.0)))).xyz * float3((&kernelContext_4)->bloomPush_0->blend_0.w) );

#line 231
    }
    else
    {

#line 231
        bloom_0 = _S35;

#line 231
    }

#line 236
    float _S36 = (&kernelContext_4)->bloomPush_0->blend_0.x;

#line 236
    float3 _S37 = _S32.xyz;

#line 236
    float3 _S38 = prefilter_0(_S37, &kernelContext_4);

#line 236
    pixelOutput_0 _S39 = { float4(_S37 + float3(_S36)  * (bloom_0 - _S38), _S32.w) };
    return _S39;
}

)cy_msl";

/// bloomSteady.metal, 6477 bytes.
inline constexpr char kBloomSteadyMsl[] = R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 82 "cy/bloom.slang"
struct BloomFragment_0
{
    float4 position_0;
    float2 uv_0;
};


#line 51
struct BloomPush_0
{
    float4 extents_0;
    float4 detail_0;
    float4 threshold_0;
    float4 blend_0;
};


#line 5319 "core.meta.slang"
struct BloomPassSet_default_0
{
    texture2d<float, access::sample> source_0;
    texture2d<float, access::sample> detail_1;
    sampler linearClamp_0;
    texture2d<float, access::sample> lensDirt_0;
    texture2d<float, access::sample> depth_0;
};


#line 5319
struct KernelContext_0
{
    BloomPush_0 constant* bloomPush_0;
    BloomPassSet_default_0 constant* bloomSet_0;
};


#line 195 "cy/bloom.slang"
float2 targetUv_0(const BloomFragment_0 thread* input_0, KernelContext_0 thread* kernelContext_0)
{
    return input_0->position_0.xy * kernelContext_0->bloomPush_0->extents_0.zw;
}


#line 246
float2 longest_0(float2 motion_0, float2 uv_1, KernelContext_0 thread* kernelContext_1)
{
    float4 _S1 = ((kernelContext_1->bloomSet_0->depth_0).gather((kernelContext_1->bloomSet_0->linearClamp_0), (uv_1), int2(0), metal::component((int(0)))));
    float4 _S2 = ((kernelContext_1->bloomSet_0->lensDirt_0).gather((kernelContext_1->bloomSet_0->linearClamp_0), (uv_1), int2(0), metal::component((int(0)))));
    float4 _S3 = ((kernelContext_1->bloomSet_0->lensDirt_0).gather((kernelContext_1->bloomSet_0->linearClamp_0), (uv_1), int2(0), metal::component((int(1)))));

#line 250
    float2 result_0 = motion_0;

#line 250
    int texel_0 = int(0);

    for(;;)
    {

#line 252
        if(texel_0 < int(4))
        {
        }
        else
        {

#line 252
            break;
        }
        float2 _S4 = float2(_S2[texel_0], _S3[texel_0]);

#line 254
        bool _S5;
        if((_S1[texel_0]) > 0.0)
        {

#line 255
            _S5 = (dot(_S4, _S4)) > (dot(result_0, result_0));

#line 255
        }
        else
        {

#line 255
            _S5 = false;

#line 255
        }

#line 255
        if(_S5)
        {

#line 255
            result_0 = _S4;

#line 255
        }

#line 252
        texel_0 = texel_0 + int(1);

#line 252
    }

#line 260
    return result_0;
}


#line 24 "./cy/color.slang"
float luminance_0(float3 linear_0)
{
    return dot(linear_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229));
}


#line 26
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 26
struct pixelInput_0
{
    float2 uv_2 [[user(TEXCOORD)]];
};


#line 269 "cy/bloom.slang"
[[fragment]] pixelOutput_0 bloomSteady(pixelInput_0 _S6 [[stage_in]], float4 position_1 [[position]], BloomPush_0 constant* bloomPush_1 [[buffer(3)]], BloomPassSet_default_0 constant* bloomSet_1 [[buffer(2)]])
{

#line 269
    int x_0;

#line 269
    thread KernelContext_0 kernelContext_2;

#line 269
    (&kernelContext_2)->bloomPush_0 = bloomPush_1;

#line 269
    (&kernelContext_2)->bloomSet_0 = bloomSet_1;

#line 269
    thread BloomFragment_0 _S7;

#line 269
    (&_S7)->position_0 = position_1;

#line 269
    (&_S7)->uv_0 = _S6.uv_2;

#line 269
    float2 _S8 = targetUv_0(&_S7, &kernelContext_2);


    float2 _S9 = (&kernelContext_2)->bloomPush_0->extents_0.zw;
    int3 _S10 = int3(int2(position_1.xy), int(0));

#line 273
    float3 _S11 = (((&kernelContext_2)->bloomSet_0->source_0).read(vec<uint,2>(((_S10)).xy), uint(((_S10)).z))).xyz;



    float2 _S12 = float2(0.0, 0.0);

#line 277
    float2 motion_1 = _S12;

#line 277
    float3 most_0 = _S11;

#line 277
    int y_0 = int(-2);

#line 277
    float now_0 = 0.0;


    for(;;)
    {

#line 280
        if(y_0 <= int(2))
        {
        }
        else
        {

#line 280
            break;
        }

#line 280
        x_0 = int(-2);

        for(;;)
        {

#line 282
            if(x_0 <= int(2))
            {
            }
            else
            {

#line 282
                break;
            }
            float2 _S13 = _S8 + float2(float(x_0), float(y_0)) * _S9;

#line 284
            float2 _S14 = longest_0(motion_1, _S13, &kernelContext_2);

            float3 _S15 = (((&kernelContext_2)->bloomSet_0->source_0).sample(((&kernelContext_2)->bloomSet_0->linearClamp_0), (_S13), level((0.0)))).xyz;
            float3 _S16 = max(most_0, _S15);
            float now_1 = now_0 + luminance_0(_S15) * float((int(3) - abs(x_0)) * (int(3) - abs(y_0)));

#line 282
            int x_1 = x_0 + int(1);

#line 282
            motion_1 = _S14;

#line 282
            most_0 = _S16;

#line 282
            x_0 = x_1;

#line 282
            now_0 = now_1;

#line 282
        }

#line 280
        y_0 = y_0 + int(1);

#line 280
    }

#line 291
    float2 _S17 = _S8 + motion_1;

#line 291
    bool _S18;
    if(all(_S17 >= _S12))
    {

#line 292
        _S18 = all(_S17 <= float2(1.0, 1.0));

#line 292
    }
    else
    {

#line 292
        _S18 = false;

#line 292
    }

#line 292
    float share_0;
    if(_S18)
    {

#line 293
        share_0 = (&kernelContext_2)->bloomPush_0->blend_0.x;

#line 293
    }
    else
    {

#line 293
        share_0 = 0.0;

#line 293
    }
    if(share_0 <= 0.0)
    {

#line 294
        pixelOutput_0 _S19 = { float4(_S11, 1.0) };

        return _S19;
    }

#line 296
    x_0 = int(-2);

#line 296
    float then_0 = 0.0;


    for(;;)
    {

#line 299
        if(x_0 <= int(2))
        {
        }
        else
        {

#line 299
            break;
        }

#line 299
        int column_0 = int(-2);

        for(;;)
        {

#line 301
            if(column_0 <= int(2))
            {
            }
            else
            {

#line 301
                break;
            }


            float then_1 = then_0 + luminance_0((((&kernelContext_2)->bloomSet_0->detail_1).sample(((&kernelContext_2)->bloomSet_0->linearClamp_0), (_S17 + float2(float(column_0), float(x_0)) * _S9), level((0.0)))).xyz) * float((int(3) - abs(column_0)) * (int(3) - abs(x_0)));

#line 301
            column_0 = column_0 + int(1);

#line 301
            then_0 = then_1;

#line 301
        }

#line 299
        x_0 = x_0 + int(1);

#line 299
    }

#line 299
    pixelOutput_0 _S20 = { float4(mix(_S11, min((((&kernelContext_2)->bloomSet_0->detail_1).sample(((&kernelContext_2)->bloomSet_0->linearClamp_0), (_S17), level((0.0)))).xyz, most_0 * float3(4.0) ), float3((share_0 * (1.0 - smoothstep(2.0, 4.0, now_0 / max(then_0, 9.99999997475242708e-07))))) ), 1.0) };

#line 311
    return _S20;
}

)cy_msl";

}  // namespace cy::rendering::pipeline
