#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

namespace cy::sample::world {

/// screen_vertex.metal, 905 bytes.
inline constexpr char kScreenVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 12 "water_body_scene.slang"
struct screenVertex_Result_0
{
    float4 clip_0 [[position]];
};


#line 12
struct Screen_0
{
    float4 clip_1;
};


#line 12
[[vertex]] screenVertex_Result_0 screenVertex(uint id_0 [[vertex_id]])
{

#line 20
    thread Screen_0 output_0;

#line 20
    float _S1;
    if(id_0 == 1U)
    {

#line 21
        _S1 = 3.0;

#line 21
    }
    else
    {

#line 21
        _S1 = -1.0;

#line 21
    }

#line 21
    float _S2;

#line 21
    if(id_0 == 2U)
    {

#line 21
        _S2 = 3.0;

#line 21
    }
    else
    {

#line 21
        _S2 = -1.0;

#line 21
    }

#line 21
    (&output_0)->clip_1 = float4(_S1, _S2, 0.0, 1.0);
    Screen_0 _S3 = output_0;

#line 22
    thread screenVertex_Result_0 _S4;

#line 22
    (&_S4)->clip_0 = _S3.clip_1;

#line 22
    return _S4;
}

)cy_msl";

/// copy_fragment.metal, 775 bytes.
inline constexpr char kCopyFragmentMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 25 "water_body_scene.slang"
struct Copied_0
{
    float4 colour_0 [[color(0)]];
    float depth_0 [[depth(any)]];
};


#line 25
struct SceneInputs_default_0
{
    texture2d<float, access::sample> colour_1;
    texture2d<float, access::sample> depth_1;
};



[[fragment]] Copied_0 copyFragment(float4 clip_0 [[position]], SceneInputs_default_0 constant* scene_0 [[buffer(0)]])
{
    int3 _S1 = int3(int2(clip_0.xy), int(0));
    thread Copied_0 output_0;
    (&output_0)->colour_0 = ((scene_0->colour_1).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)));
    (&output_0)->depth_0 = ((scene_0->depth_1).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)).x);
    return output_0;
}

)cy_msl";

/// unmoved_fragment.metal, 824 bytes.
inline constexpr char kUnmovedFragmentMsl[] =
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
struct SceneInputs_default_0
{
    texture2d<float, access::sample> colour_0;
    texture2d<float, access::sample> depth_0;
};


#line 45 "water_body_scene.slang"
[[fragment]] pixelOutput_0 unmovedFragment(float4 clip_0 [[position]], SceneInputs_default_0 constant* scene_0 [[buffer(0)]])
{
    int3 _S1 = int3(int2(clip_0.xy), int(0));
    if(((scene_0->depth_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z)).x) <= (((scene_0->colour_0).read(vec<uint,2>(((_S1)).xy), uint(((_S1)).z))).x))
    {

#line 49
        discard_fragment();

#line 48
    }

#line 48
    pixelOutput_0 _S2 = { float2(2.0, 2.0) };

    return _S2;
}

)cy_msl";

}  // namespace cy::sample::world
