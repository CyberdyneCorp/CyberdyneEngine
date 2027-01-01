// SPDX-License-Identifier: MIT
// The passes around the waters of water_body.slang that cover the whole picture.

struct SceneInputs
{
    Texture2D<float4> colour;
    Texture2D<float> depth;
};
[[vk::binding(0, 0)]]
ParameterBlock<SceneInputs> scene;

struct Screen
{
    float4 clip : SV_Position;
};

[shader("vertex")]
Screen screenVertex(uint id : SV_VertexID)
{
    Screen output;
    output.clip = float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0);
    return output;
}

struct Copied
{
    float4 colour : SV_Target0;
    float depth : SV_Depth;
};

/// The frame as it is before them.
[shader("fragment")]
Copied copyFragment(Screen input)
{
    let at = int3(int2(input.clip.xy), 0);
    Copied output;
    output.colour = scene.colour.Load(at);
    output.depth = scene.depth.Load(at);
    return output;
}

/// `oceanMotionFragment` of water_scene.slang: what is drawn over has no history. `scene` holds the
/// depth before the water and after it.
[shader("fragment")]
float2 unmovedFragment(Screen input) : SV_Target
{
    let at = int3(int2(input.clip.xy), 0);
    if (scene.depth.Load(at) <= scene.colour.Load(at).r)
        discard;
    return float2(2.0, 2.0);
}
