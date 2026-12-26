#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::sample::world {

/// snapshot_vertex.metal, 1074 bytes.
inline constexpr char kSnapshotVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 21 "water_scene.slang"
struct snapshotVertex_Result_0
{
    float4 clip_0 [[position]];
    float2 ndc_0 [[user(TEXCOORD)]];
};


#line 21
struct Screen_0
{
    float4 clip_1;
    float2 ndc_1;
};


#line 21
[[vertex]] snapshotVertex_Result_0 snapshotVertex(uint id_0 [[vertex_id]])
{

#line 30
    thread Screen_0 output_0;

#line 30
    float _S1;
    if(id_0 == 1U)
    {

#line 31
        _S1 = 3.0;

#line 31
    }
    else
    {

#line 31
        _S1 = -1.0;

#line 31
    }

#line 31
    float _S2;

#line 31
    if(id_0 == 2U)
    {

#line 31
        _S2 = 3.0;

#line 31
    }
    else
    {

#line 31
        _S2 = -1.0;

#line 31
    }

#line 31
    float2 _S3 = float2(_S1, _S2);

#line 31
    (&output_0)->ndc_1 = _S3;
    (&output_0)->clip_1 = float4(_S3, 0.0, 1.0);
    Screen_0 _S4 = output_0;

#line 33
    thread snapshotVertex_Result_0 _S5;

#line 33
    (&_S5)->clip_0 = _S4.clip_1;

#line 33
    (&_S5)->ndc_0 = _S4.ndc_1;

#line 33
    return _S5;
}

)cy_msl";

/// mirror_vertex.metal, 1111 bytes.
inline constexpr char kMirrorVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 87 "water_scene.slang"
struct mirrorVertex_Result_0
{
    float4 clip_0 [[position]];
    float3 colour_0 [[user(TEXCOORD)]];
};


#line 87
struct vertexInput_0
{
    float3 position_0 [[attribute(0)]];
};


#line 12
struct ScenePush_0
{
    array<float4, int(4)> rows_0;
    float4 horizon_0;
    float4 zenith_0;
};


#line 80
struct Reflected_0
{
    float4 clip_1;
    float3 colour_1;
};


#line 80
[[vertex]] mirrorVertex_Result_0 mirrorVertex(vertexInput_0 _S1 [[stage_in]], ScenePush_0 constant* sky_0 [[buffer(1)]])
{

#line 89
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread Reflected_0 output_0;
    (&output_0)->clip_1 = float4(dot(sky_0->rows_0[int(0)], _S2), dot(sky_0->rows_0[int(1)], _S2), dot(sky_0->rows_0[int(2)], _S2), dot(sky_0->rows_0[int(3)], _S2));

    (&output_0)->colour_1 = sky_0->horizon_0.xyz;

#line 93
    thread mirrorVertex_Result_0 _S3;

#line 93
    (&_S3)->clip_0 = output_0.clip_1;

#line 93
    (&_S3)->colour_0 = output_0.colour_1;

#line 93
    return _S3;
}

)cy_msl";

/// ocean_sky_fragment.metal, 1342 bytes.
inline constexpr char kOceanSkyFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 12 "water_scene.slang"
struct ScenePush_0
{
    array<float4, int(4)> rows_0;
    float4 horizon_0;
    float4 zenith_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    ScenePush_0 constant* sky_0;
};


#line 43 "water_scene.slang"
float4 atmosphere_0(float2 ndc_0, float signY_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S1 = float4(ndc_0, 1.0, 1.0);


    return float4(mix(kernelContext_0->sky_0->horizon_0.xyz, kernelContext_0->sky_0->zenith_0.xyz, float3(sqrt(saturate(signY_0 * normalize(float3(dot(kernelContext_0->sky_0->rows_0[int(0)], _S1), dot(kernelContext_0->sky_0->rows_0[int(1)], _S1), dot(kernelContext_0->sky_0->rows_0[int(2)], _S1))).y))) ), 1.0);
}


#line 48
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 48
struct pixelInput_0
{
    float2 ndc_1 [[user(TEXCOORD)]];
};


#line 52
[[fragment]] pixelOutput_0 oceanSkyFragment(pixelInput_0 _S2 [[stage_in]], float4 clip_0 [[position]], ScenePush_0 constant* sky_1 [[buffer(1)]])
{

#line 52
    thread KernelContext_0 kernelContext_1;

#line 52
    (&kernelContext_1)->sky_0 = sky_1;

#line 52
    float4 _S3 = atmosphere_0(_S2.ndc_1, 1.0, &kernelContext_1);

#line 52
    pixelOutput_0 _S4 = { _S3 };

    return _S4;
}

)cy_msl";

/// snapshot_fragment.metal, 1988 bytes.
inline constexpr char kSnapshotFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 90 "core"
struct SceneInputs_default_0
{
    texture2d<float, access::sample> colour_0;
    texture2d<float, access::sample> depth_0;
};


#line 12 "water_scene.slang"
struct ScenePush_0
{
    array<float4, int(4)> rows_0;
    float4 horizon_0;
    float4 zenith_0;
};


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    SceneInputs_default_0 constant* scene_0;
    ScenePush_0 constant* sky_0;
};


#line 43 "water_scene.slang"
float4 atmosphere_0(float2 ndc_0, float signY_0, KernelContext_0 thread* kernelContext_0)
{
    float4 _S1 = float4(ndc_0, 1.0, 1.0);


    return float4(mix(kernelContext_0->sky_0->horizon_0.xyz, kernelContext_0->sky_0->zenith_0.xyz, float3(sqrt(saturate(signY_0 * normalize(float3(dot(kernelContext_0->sky_0->rows_0[int(0)], _S1), dot(kernelContext_0->sky_0->rows_0[int(1)], _S1), dot(kernelContext_0->sky_0->rows_0[int(2)], _S1))).y))) ), 1.0);
}


#line 36
struct Pictures_0
{
    float4 refraction_0 [[color(0)]];
    float4 reflection_0 [[color(1)]];
    float depth_1 [[depth(any)]];
};


#line 36
struct pixelInput_0
{
    float2 ndc_1 [[user(TEXCOORD)]];
};


#line 58
[[fragment]] Pictures_0 snapshotFragment(pixelInput_0 _S2 [[stage_in]], float4 clip_0 [[position]], SceneInputs_default_0 constant* scene_1 [[buffer(0)]], ScenePush_0 constant* sky_1 [[buffer(1)]])
{

#line 58
    thread KernelContext_0 kernelContext_1;

#line 58
    (&kernelContext_1)->scene_0 = scene_1;

#line 58
    (&kernelContext_1)->sky_0 = sky_1;

    int3 _S3 = int3(int2(clip_0.xy), int(0));
    thread Pictures_0 output_0;
    (&output_0)->refraction_0 = ((scene_1->colour_0).read(vec<uint,2>(((_S3)).xy), uint(((_S3)).z)));
    (&output_0)->depth_1 = ((scene_1->depth_0).read(vec<uint,2>(((_S3)).xy), uint(((_S3)).z)).x);

#line 63
    float4 _S4 = atmosphere_0(_S2.ndc_1, -1.0, &kernelContext_1);
    (&output_0)->reflection_0 = _S4;
    return output_0;
}

)cy_msl";

/// mirror_fragment.metal, 459 bytes.
inline constexpr char kMirrorFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 80 "water_scene.slang"
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 80
struct pixelInput_0
{
    float3 colour_0 [[user(TEXCOORD)]];
};


#line 98
[[fragment]] pixelOutput_0 mirrorFragment(pixelInput_0 _S1 [[stage_in]], float4 clip_0 [[position]])
{

#line 98
    pixelOutput_0 _S2 = { float4(_S1.colour_0, 1.0) };

    return _S2;
}

)cy_msl";

/// ocean_motion_fragment.metal, 929 bytes.
inline constexpr char kOceanMotionFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 2536 "core.meta.slang"
struct pixelOutput_0
{
    float2 output_0 [[color(0)]];
};


#line 2536
struct pixelInput_0
{
    float2 ndc_0 [[user(TEXCOORD)]];
};


#line 2536
struct SceneInputs_default_0
{
    texture2d<float, access::sample> colour_0;
    texture2d<float, access::sample> depth_0;
};


#line 72 "water_scene.slang"
[[fragment]] pixelOutput_0 oceanMotionFragment(pixelInput_0 _S1 [[stage_in]], float4 clip_0 [[position]], SceneInputs_default_0 constant* scene_0 [[buffer(0)]])
{
    int3 _S2 = int3(int2(clip_0.xy), int(0));
    if(((scene_0->depth_0).read(vec<uint,2>(((_S2)).xy), uint(((_S2)).z)).x) <= (((scene_0->colour_0).read(vec<uint,2>(((_S2)).xy), uint(((_S2)).z))).x))
    {

#line 76
        discard_fragment();

#line 75
    }

#line 75
    pixelOutput_0 _S3 = { float2(2.0, 2.0) };

    return _S3;
}

)cy_msl";

}  // namespace cy::sample::world
