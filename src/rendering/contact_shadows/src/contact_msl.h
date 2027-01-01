#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for the contact shadow dispatch. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::rendering::contact_shadows {

/// contact_shadows.metal, 10630 bytes.
inline constexpr char kContactShadowsMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 45 "src/rendering/contact_shadows/shaders/contact_shadows.slang"
struct CyContactConstants_0
{
    float4 viewRow0_0;
    float4 viewRow1_0;
    float4 viewRow2_0;
    float4 projection_0;
    float4 extent_0;
    float4 light_0;
    float4 control_0;
    float4 jitter_0;
};


#line 5163 "hlsl.meta.slang"
struct CyContactSet_default_0
{
    depth2d<float, access::sample> depth_0;
    texture2d<float, access::sample> normals_0;
    texture2d<float, access::read_write> output_0;
};


#line 5163
struct KernelContext_0
{
    CyContactConstants_0 constant* cyContactConstants_0;
    CyContactSet_default_0 constant* cyContactSet_0;
};


#line 79 "src/rendering/contact_shadows/shaders/contact_shadows.slang"
float viewDepthOf_0(float depth_1, KernelContext_0 thread* kernelContext_0)
{
    return kernelContext_0->cyContactConstants_0->projection_0.w / (depth_1 + kernelContext_0->cyContactConstants_0->projection_0.z);
}


#line 23 "src/rendering/shaders/cy/packing.slang"
float3 decodeOctahedral_0(float2 encoded_0)
{
    float2 _S1 = encoded_0 * float2(2.0)  - float2(1.0) ;
    float _S2 = _S1.x;

#line 26
    float _S3 = _S1.y;

#line 26
    float _S4 = 1.0 - abs(_S2) - abs(_S3);

#line 26
    thread float3 normal_0 = float3(_S2, _S3, _S4);
    float _S5 = saturate(- _S4);
    float2 _S6 = float2(_S2, _S3);

#line 28
    normal_0.xy = _S6 + select(float2(_S5) , float2(- _S5) , _S6 >= (float2(0.0) ));
    return normalize(normal_0);
}


#line 84 "src/rendering/contact_shadows/shaders/contact_shadows.slang"
float3 toView_0(float3 relative_0, KernelContext_0 thread* kernelContext_1)
{
    return float3(dot(kernelContext_1->cyContactConstants_0->viewRow0_0.xyz, relative_0), dot(kernelContext_1->cyContactConstants_0->viewRow1_0.xyz, relative_0), dot(kernelContext_1->cyContactConstants_0->viewRow2_0.xyz, relative_0));
}


#line 108
float3 viewPositionAt_0(uint2 pixel_0, float viewDistance_0, KernelContext_0 thread* kernelContext_2)
{

    float2 _S7 = (float2(pixel_0) + float2(0.5)  + kernelContext_2->cyContactConstants_0->jitter_0.xy) * kernelContext_2->cyContactConstants_0->extent_0.zw;
    return float3((_S7.x * 2.0 - 1.0) * viewDistance_0 / kernelContext_2->cyContactConstants_0->projection_0.x, (1.0 - _S7.y * 2.0) * viewDistance_0 / kernelContext_2->cyContactConstants_0->projection_0.y, - viewDistance_0);
}




float3 surfaceStep_0(uint2 pixel_1, float3 position_0, int2 along_0, KernelContext_0 thread* kernelContext_3)
{

    int2 _S8 = int2(pixel_1);

#line 121
    uint2 _S9 = uint2(min(_S8 + along_0, int2(kernelContext_3->cyContactConstants_0->extent_0.xy) - int2(int(1)) ));
    uint2 _S10 = uint2(max(_S8 - along_0, int2(int(0), int(0))));

    int3 _S11 = int3(int2(_S9), int(0));

#line 124
    float _S12 = viewDepthOf_0(((kernelContext_3->cyContactSet_0->depth_0).read(vec<uint,2>(((_S11)).xy), uint(((_S11)).z))), kernelContext_3);

#line 124
    float3 _S13 = viewPositionAt_0(_S9, _S12, kernelContext_3);

#line 124
    float3 _S14 = _S13 - position_0;


    int3 _S15 = int3(int2(_S10), int(0));

#line 127
    float _S16 = viewDepthOf_0(((kernelContext_3->cyContactSet_0->depth_0).read(vec<uint,2>(((_S15)).xy), uint(((_S15)).z))), kernelContext_3);

#line 127
    float3 _S17 = viewPositionAt_0(_S10, _S16, kernelContext_3);

#line 127
    float3 _S18 = position_0 - _S17;

#line 127
    bool _S19;
    if(any(_S9 != pixel_1))
    {

#line 129
        if(all(_S10 == pixel_1))
        {

#line 129
            _S19 = true;

#line 129
        }
        else
        {

#line 129
            _S19 = (abs(_S14.z)) <= (abs(_S18.z));

#line 129
        }

#line 128
    }
    else
    {

#line 128
        _S19 = false;

#line 128
    }

#line 128
    float3 _S20;

    if(_S19)
    {

#line 130
        _S20 = _S14;

#line 130
    }
    else
    {

#line 130
        _S20 = _S18;

#line 130
    }

#line 130
    return _S20;
}



bool seenFromBehind_0(uint2 pixel_2, float3 position_1, KernelContext_0 thread* kernelContext_4)
{

#line 135
    float3 _S21 = surfaceStep_0(pixel_2, position_1, int2(int(1), int(0)), kernelContext_4);

#line 135
    float3 _S22 = surfaceStep_0(pixel_2, position_1, int2(int(0), int(1)), kernelContext_4);



    float3 _S23 = cross(_S22, _S21);

#line 139
    float3 _S24;
    if((dot(_S23, position_1)) > 0.0)
    {

#line 140
        _S24 = - _S23;

#line 140
    }
    else
    {

#line 140
        _S24 = _S23;

#line 140
    }
    return (dot(_S24, kernelContext_4->cyContactConstants_0->light_0.xyz)) <= 0.0;
}


#line 92
float cyContactNoise_0(uint2 pixel_3)
{

    return fract(52.98291778564453125 * fract(dot(float2(pixel_3) + float2(0.5) , float2(0.06711056083440781, 0.00583714991807938))));
}


float weakened_0(float visibility_0, float viewDistance_1, KernelContext_0 thread* kernelContext_5)
{
    float2 _S25 = kernelContext_5->cyContactConstants_0->jitter_0.zw;
    float _S26 = _S25.y;

#line 102
    float _S27 = (kernelContext_5->cyContactConstants_0->control_0.z - viewDistance_1) * _S26;
    float _S28 = _S25.x;

#line 103
    float _S29;

#line 103
    if(_S26 > 0.0)
    {

#line 103
        _S29 = saturate(_S27);

#line 103
    }
    else
    {

#line 103
        _S29 = 1.0;

#line 103
    }

#line 103
    float _S30 = _S28 * _S29;
    if(_S30 >= 1.0)
    {

#line 104
        _S29 = visibility_0;

#line 104
    }
    else
    {

#line 104
        _S29 = 1.0 - (1.0 - visibility_0) * _S30;

#line 104
    }

#line 104
    return _S29;
}


#line 144
float traceVisibility_0(uint2 pixel_4, KernelContext_0 thread* kernelContext_6)
{
    int3 _S31 = int3(int2(pixel_4), int(0));

#line 146
    float _S32 = ((kernelContext_6->cyContactSet_0->depth_0).read(vec<uint,2>(((_S31)).xy), uint(((_S31)).z)));
    if(_S32 <= 0.0)
    {
        return 1.0;
    }
    float4 _S33 = kernelContext_6->cyContactConstants_0->projection_0;

#line 151
    float _S34 = viewDepthOf_0(_S32, kernelContext_6);

    if(_S34 > (kernelContext_6->cyContactConstants_0->control_0.z))
    {
        return 1.0;
    }
    float3 _S35 = kernelContext_6->cyContactConstants_0->light_0.xyz;

#line 157
    float3 _S36 = toView_0(decodeOctahedral_0(((kernelContext_6->cyContactSet_0->normals_0).read(vec<uint,2>(((_S31)).xy), uint(((_S31)).z))).xy), kernelContext_6);
    float3 _S37 = normalize(_S36);
    if((dot(_S37, _S35)) <= 0.0)
    {
        return 1.0;
    }

)cy_msl"
    R"cy_msl(#line 161
    float3 _S38 = viewPositionAt_0(pixel_4, _S34, kernelContext_6);

#line 161
    bool _S39;


    if((kernelContext_6->cyContactConstants_0->viewRow0_0.w) > 0.0)
    {

#line 164
        bool _S40 = seenFromBehind_0(pixel_4, _S38, kernelContext_6);

#line 164
        _S39 = _S40;

#line 164
    }
    else
    {

#line 164
        _S39 = false;

#line 164
    }

#line 164
    if(_S39)
    {
        return 1.0;
    }
    float _S41 = _S33.y;
    float3 _S42 = _S38 + _S37 * float3((kernelContext_6->cyContactConstants_0->control_0.w * (2.0 * _S34 / (_S41 * kernelContext_6->cyContactConstants_0->extent_0.y)))) ;

    uint _S43 = uint(kernelContext_6->cyContactConstants_0->control_0.x);
    float _S44 = cyContactNoise_0(pixel_4);

#line 172
    uint index_0 = 0U;
    for(;;)
    {

#line 173
        if(index_0 < _S43)
        {
        }
        else
        {

#line 173
            break;
        }
        float _S45 = (float(index_0) + _S44) / float(_S43);
        float3 _S46 = _S42 + _S35 * float3((_S45 * kernelContext_6->cyContactConstants_0->light_0.w)) ;
        float _S47 = - _S46.z;
        if(_S47 <= 0.0)
        {
            break;
        }


        float _S48 = (_S33.x * _S46.x / _S47 * 0.5 + 0.5) * kernelContext_6->cyContactConstants_0->extent_0.x - kernelContext_6->cyContactConstants_0->jitter_0.x;
        float _S49 = (0.5 - _S41 * _S46.y / _S47 * 0.5) * kernelContext_6->cyContactConstants_0->extent_0.y - kernelContext_6->cyContactConstants_0->jitter_0.y;
        if(_S48 < 0.0)
        {

#line 186
            _S39 = true;

#line 186
        }
        else
        {

#line 186
            _S39 = _S49 < 0.0;

#line 186
        }

#line 186
        bool _S50;

#line 186
        if(_S39)
        {

#line 186
            _S50 = true;

#line 186
        }
        else
        {

#line 186
            _S50 = _S48 >= (kernelContext_6->cyContactConstants_0->extent_0.x);

#line 186
        }

#line 186
        bool _S51;

#line 186
        if(_S50)
        {

#line 186
            _S51 = true;

#line 186
        }
        else
        {

#line 186
            _S51 = _S49 >= (kernelContext_6->cyContactConstants_0->extent_0.y);

#line 186
        }

#line 186
        if(_S51)
        {

            break;
        }
        int3 _S52 = int3(int(_S48), int(_S49), int(0));

#line 191
        float _S53 = ((kernelContext_6->cyContactSet_0->depth_0).read(vec<uint,2>(((_S52)).xy), uint(((_S52)).z)));
        if(_S53 <= 0.0)
        {
            index_0 = index_0 + 1U;

#line 173
            continue;
        }

#line 173
        float _S54 = viewDepthOf_0(_S53, kernelContext_6);

#line 196
        float _S55 = _S47 - _S54;

#line 196
        bool _S56;
        if(_S55 > 0.0)
        {

#line 197
            _S56 = _S55 < (kernelContext_6->cyContactConstants_0->control_0.y);

#line 197
        }
        else
        {

#line 197
            _S56 = false;

#line 197
        }

#line 197
        if(_S56)
        {

#line 197
            float _S57 = weakened_0(saturate((_S45 - 0.5) * 2.0), _S34, kernelContext_6);

            return _S57;
        }

#line 173
        index_0 = index_0 + 1U;

#line 173
    }

#line 202
    return 1.0;
}



[[kernel]] void cyContactShadows(uint3 thread_0 [[thread_position_in_grid]], CyContactConstants_0 constant* cyContactConstants_1 [[buffer(1)]], CyContactSet_default_0 constant* cyContactSet_1 [[buffer(0)]])
{

#line 207
    thread KernelContext_0 kernelContext_7;

#line 207
    (&kernelContext_7)->cyContactConstants_0 = cyContactConstants_1;

#line 207
    (&kernelContext_7)->cyContactSet_0 = cyContactSet_1;

    uint2 _S58 = uint2(cyContactConstants_1->extent_0.xy);

#line 209
    bool _S59;
    if((thread_0.x) >= (_S58.x))
    {

#line 210
        _S59 = true;

#line 210
    }
    else
    {

#line 210
        _S59 = (thread_0.y) >= (_S58.y);

#line 210
    }

#line 210
    if(_S59)
    {
        return;
    }
    uint2 _S60 = thread_0.xy;

#line 214
    uint2 _S61 = uint2(int2(_S60));

#line 214
    float _S62 = traceVisibility_0(_S60, &kernelContext_7);

#line 214
    (&kernelContext_7)->cyContactSet_0->output_0.write(float4(_S62, 1.0, 1.0, 1.0),_S61);
    return;
}

)cy_msl";

}  // namespace cy::rendering::contact_shadows
