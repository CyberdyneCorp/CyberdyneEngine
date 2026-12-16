#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::sample::world {

/// cloud_density.metal, 11332 bytes.
inline constexpr char kWorldCloudDensityMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 160 "samples/10-world/shaders/cloud_density.slang"
struct CloudDensityBuffers_default_0
{
    uint device* parameters_0;
    uint device* volume_0;
};


#line 160
struct KernelContext_0
{
    CloudDensityBuffers_default_0 constant* density_0;
};


#line 17
float param_0(uint i_0, KernelContext_0 thread* kernelContext_0)
{

#line 17
    return (as_type<float>((kernelContext_0->density_0->parameters_0[i_0])));
}


#line 137
float latticeAxis_0(uint i_1, uint width_0, KernelContext_0 thread* kernelContext_1)
{
    uint _S1 = (width_0 - 1U) / 2U;
    int _S2 = int(i_1) - int(_S1);
    uint _S3 = uint(abs(_S2));
    uint _S4 = kernelContext_1->density_0->parameters_0[9U];

#line 142
    float _S5 = param_0(8U, kernelContext_1);

#line 142
    float _S6 = param_0(5U, kernelContext_1);

#line 142
    float _S7;



    if(_S3 <= _S4)
    {

#line 146
        _S7 = float(_S3) * (_S5 / float(_S4));

#line 146
    }
    else
    {

#line 146
        _S7 = _S5 + float(_S3 - _S4) * ((_S6 - _S5) / float(_S1 - _S4));

#line 146
    }


    if(_S2 < int(0))
    {

#line 149
        _S7 = - _S7;

#line 149
    }

#line 149
    return _S7;
}


#line 78
uint wrapCell_0(int cell_0, int extent_0)
{
    int _S8 = cell_0 % extent_0;

#line 80
    int _S9;
    if(_S8 < int(0))
    {

#line 81
        _S9 = _S8 + extent_0;

#line 81
    }
    else
    {

#line 81
        _S9 = _S8;

#line 81
    }

#line 81
    return uint(_S9);
}

float3 weatherCell_0(int2 cell_1, int extent_1, KernelContext_0 thread* kernelContext_2)
{
    uint _S10 = wrapCell_0(cell_1.y, extent_1);

#line 86
    uint _S11 = _S10 * uint(extent_1);

#line 86
    uint _S12 = wrapCell_0(cell_1.x, extent_1);
    uint _S13 = kernelContext_2->density_0->parameters_0[116U + (_S11 + _S12)];
    return float3(float(_S13 & 255U), float((_S13 >> 8U) & 255U), float((_S13 >> 16U) & 255U)) * float3(0.00392156885936856) ;
}

float3 sampleWeather_0(float2 p_0, KernelContext_0 thread* kernelContext_3)
{

#line 91
    float _S14 = param_0(17U, kernelContext_3);

    float2 _S15 = p_0 / float2(_S14)  - float2(0.5) ;
    int2 _S16 = int2(floor(_S15));
    float2 _S17 = fract(_S15);
    int _S18 = int(kernelContext_3->density_0->parameters_0[16U]);

#line 96
    float3 _S19 = weatherCell_0(_S16, _S18, kernelContext_3);

#line 96
    float3 _S20 = weatherCell_0(_S16 + int2(int(1), int(0)), _S18, kernelContext_3);
    float3 _S21 = float3(_S17.x) ;

#line 97
    float3 _S22 = mix(_S19, _S20, _S21);

#line 97
    float3 _S23 = weatherCell_0(_S16 + int2(int(0), int(1)), _S18, kernelContext_3);

#line 97
    float3 _S24 = weatherCell_0(_S16 + int2(int(1), int(1)), _S18, kernelContext_3);

    return mix(_S22, mix(_S23, _S24, _S21), float3(_S17.y) );
}


#line 71
float remap01_0(float value_0, float low_0, float high_0)
{
    float _S25 = high_0 - low_0;

#line 73
    float _S26;
    if((abs(_S25)) >= 0.00000999999974738)
    {

#line 74
        _S26 = _S25;

#line 74
    }
    else
    {

#line 74
        if(_S25 < 0.0)
        {

#line 74
            _S26 = -0.00000999999974738;

#line 74
        }
        else
        {

#line 74
            _S26 = 0.00000999999974738;

#line 74
        }

#line 74
    }
    return saturate((value_0 - low_0) / _S26);
}


#line 19
uint hashPcg_0(uint value_1)
{
    uint _S27 = value_1 * 747796405U + 2891336453U;
    uint _S28 = ((_S27 >> ((_S27 >> 28U) + 4U)) ^ _S27) * 277803737U;
    return (_S28 >> 22U) ^ _S28;
}

uint3 hashPcg3d_0(uint3 v_0)
{
    uint3 _S29 = v_0 * uint3(1664525U)  + uint3(1013904223U) ;

#line 26
    thread uint3 _S30 = _S29;


    _S30.x = _S30.x + _S29.y * _S29.z;
    _S30.y = _S30.y + _S30.z * _S30.x;
    _S30.z = _S30.z + _S30.x * _S30.y;
    uint3 _S31 = _S30 ^ (_S30 >> (uint3(16U) ));

#line 32
    _S30 = _S31;
    _S30.x = _S30.x + _S31.y * _S31.z;
    _S30.y = _S30.y + _S30.z * _S30.x;
    _S30.z = _S30.z + _S30.x * _S30.y;
    return _S30;
}

float valueNoise_0(float3 position_0, uint seed_0)
{
    float3 _S32 = floor(position_0);
    float3 _S33 = position_0 - _S32;
    float3 _S34 = _S33 * _S33 * (float3(3.0)  - float3(2.0)  * _S33);
    uint3 _S35 = uint3(int3(_S32) + int3(int(1024)) ) + uint3(seed_0, hashPcg_0(seed_0), hashPcg_0(seed_0 + 1U));

#line 44
    uint corner_0 = 0U;

#line 44
    float result_0 = 0.0;

    for(;;)
    {

#line 46
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 46
            break;
        }
        uint3 _S36 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S37 = mix(float3(1.0)  - _S34, _S34, float3(_S36));
        float result_1 = result_0 + float((hashPcg3d_0(_S35 + _S36).x) >> 8U) * 5.9604644775390625e-08 * _S37.x * _S37.y * _S37.z;

#line 46
        corner_0 = corner_0 + 1U;

#line 46
        result_0 = result_1;

#line 46
    }

#line 53
    return result_0;
}

float cloudFbm_0(float3 point_0, uint octaves_0, uint seed_1)
{

#line 56
    uint i_2 = 0U;

#line 56
    float3 _S38 = point_0;

#line 56
    float amplitude_0 = 1.0;

#line 56
    float sum_0 = 0.0;

#line 56
    float total_0 = 0.0;

#line 61
    for(;;)
    {

#line 61
        if(i_2 < (max(octaves_0, 1U)))
        {
        }
        else
        {

#line 61
            break;
        }
        float sum_1 = sum_0 + valueNoise_0(_S38, seed_1 + i_2 * 7919U) * amplitude_0;
        float total_1 = total_0 + amplitude_0;
        float amplitude_1 = amplitude_0 * 0.5;
        float3 _S39 = _S38 * float3(2.01999998092651367) ;

)cy_msl"
    R"cy_msl(#line 61
        i_2 = i_2 + 1U;

#line 61
        _S38 = _S39;

#line 61
        amplitude_0 = amplitude_1;

#line 61
        sum_0 = sum_1;

#line 61
        total_0 = total_1;

#line 61
    }

#line 68
    return sum_0 / total_0;
}


#line 102
float reconstruct_0(float3 p_1, KernelContext_0 thread* kernelContext_4)
{
    uint _S40 = kernelContext_4->density_0->parameters_0[15U];
    uint _S41 = kernelContext_4->density_0->parameters_0[14U];

#line 105
    uint i_3 = 0U;

#line 105
    float extinction_0 = 0.0;

    for(;;)
    {

#line 107
        if(i_3 < (kernelContext_4->density_0->parameters_0)[19U])
        {
        }
        else
        {

#line 107
            break;
        }
        uint _S42 = 20U + i_3 * 12U;
        if(kernelContext_4->density_0->parameters_0[_S42] == 0U)
        {

#line 111
            i_3 = i_3 + 1U;

#line 107
            continue;
        }



        float _S43 = p_1.y;

#line 112
        float _S44 = param_0(_S42 + 1U, kernelContext_4);

#line 112
        float _S45 = _S43 - _S44;

#line 112
        float _S46 = param_0(_S42 + 2U, kernelContext_4);

#line 112
        float _S47 = _S45 / _S46;

#line 112
        bool _S48;
        if(_S47 < 0.0)
        {

#line 113
            _S48 = true;

#line 113
        }
        else
        {

#line 113
            _S48 = _S47 > 1.0;

#line 113
        }

#line 113
        if(_S48)
        {

#line 114
            i_3 = i_3 + 1U;

#line 107
            continue;
        }

#line 115
        float _S49 = p_1.x;

#line 115
        float _S50 = param_0(_S42 + 6U, kernelContext_4);

#line 115
        float _S51 = _S49 - _S50;

#line 115
        float _S52 = p_1.z;

#line 115
        float _S53 = param_0(_S42 + 7U, kernelContext_4);

#line 115
        float _S54 = _S52 - _S53;

#line 115
        float3 _S55 = float3(_S51, _S43, _S54);

#line 115
        float3 _S56 = sampleWeather_0(float2(_S51, _S54), kernelContext_4);

        float _S57 = _S56.x;

#line 117
        float _S58 = param_0(_S42 + 3U, kernelContext_4);

#line 117
        float _S59 = _S57 * _S58;

#line 117
        float _S60 = param_0(18U, kernelContext_4);

#line 117
        float _S61 = saturate(_S59 + _S60);
        if(_S61 <= 0.0)
        {

#line 119
            i_3 = i_3 + 1U;

#line 107
            continue;
        }

#line 107
        float _S62 = param_0(_S42 + 5U, kernelContext_4);

#line 120
        float _S63 = saturate((_S62 + _S56.y) * 0.5);
        float _S64 = remap01_0(_S47, 0.0, 0.07999999821186066) * remap01_0(_S47, 1.0, 0.87999999523162842);
        float _S65 = remap01_0(_S47, 0.0, 0.2800000011920929) * remap01_0(_S47, 1.0, 0.62000000476837158);

#line 122
        float _S66 = param_0(_S42 + 8U, kernelContext_4);
        uint _S67 = _S41 + i_3;
        float shape_0 = remap01_0(cloudFbm_0(_S55 / float3(_S66) , min(_S40, 2U), _S67) * mix(_S64, _S65, _S63), 1.0 - _S61, 1.0);

#line 124
        bool _S68;
        if(_S40 > 1U)
        {

#line 125
            _S68 = shape_0 > 0.0;

#line 125
        }
        else
        {

#line 125
            _S68 = false;

#line 125
        }

#line 125
        float shape_1;

#line 125
        if(_S68)
        {

#line 125
            float _S69 = param_0(_S42 + 9U, kernelContext_4);

            float _S70 = cloudFbm_0(_S55 / float3(_S69) , _S40 - 1U, _S67 + 977U);

#line 127
            float _S71 = param_0(_S42 + 10U, kernelContext_4);

#line 127
            shape_1 = remap01_0(shape_0, _S70 * (_S71 * (1.0 - 0.60000002384185791 * _S47)), 1.0);

#line 125
        }
        else
        {

#line 125
            shape_1 = shape_0;

#line 125
        }

#line 125
        float _S72 = param_0(_S42 + 4U, kernelContext_4);

#line 125
        extinction_0 = extinction_0 + shape_1 * _S72 * mix(1.0, 0.25 + 1.35000002384185791 * _S47, _S63) * (0.44999998807907104 + 0.55000001192092896 * _S56.z);

#line 107
        i_3 = i_3 + 1U;

#line 107
    }

#line 134
    return extinction_0;
}


#line 154
[[kernel]] void buildCloudDensity(uint3 id_0 [[thread_position_in_grid]], CloudDensityBuffers_default_0 constant* density_1 [[buffer(0)]])
{

#line 154
    thread KernelContext_0 kernelContext_5;

#line 154
    (&kernelContext_5)->density_0 = density_1;

    uint _S73 = id_0.x;


    if(_S73 < 12U)
    {

#line 160
        *((&kernelContext_5)->density_0->volume_0+_S73) = (&kernelContext_5)->density_0->parameters_0[_S73];

#line 159
    }

    uint _S74 = (&kernelContext_5)->density_0->parameters_0[int(0)];
    uint _S75 = (&kernelContext_5)->density_0->parameters_0[int(1)];

#line 162
    bool _S76;
    if(_S74 == 0U)
    {

#line 163
        _S76 = true;

#line 163
    }
    else
    {

#line 163
        _S76 = _S73 >= (_S74 * _S75 * _S74);

#line 163
    }

#line 163
    if(_S76)
    {

#line 164
        return;
    }

#line 165
    uint _S77 = _S73 % _S74;
    uint _S78 = _S73 / _S74;

#line 166
    uint _S79 = _S78 % _S75;
    uint _S80 = _S73 / (_S74 * _S75);

#line 167
    float _S81 = param_0(12U, &kernelContext_5);

#line 167
    float _S82 = latticeAxis_0(_S77, _S74, &kernelContext_5);
    float _S83 = _S81 + _S82;

#line 168
    float _S84 = param_0(3U, &kernelContext_5);
    float _S85 = float(_S79);

)cy_msl"
    R"cy_msl(#line 169
    float _S86 = param_0(4U, &kernelContext_5);

#line 169
    float _S87 = param_0(3U, &kernelContext_5);

#line 169
    float _S88 = _S84 + _S85 * ((_S86 - _S87) / float(_S75 - 1U));

#line 169
    float _S89 = param_0(13U, &kernelContext_5);

#line 169
    float _S90 = latticeAxis_0(_S80, _S74, &kernelContext_5);

    uint device* _S91 = (&kernelContext_5)->density_0->volume_0+(12U + _S73);

#line 171
    float _S92 = reconstruct_0(float3(_S83, _S88, _S89 + _S90), &kernelContext_5);

#line 171
    *_S91 = (as_type<uint>((_S92)));
    return;
}

)cy_msl";

}  // namespace cy::sample::world
