// SPDX-License-Identifier: MIT
// Snapshot a single-sample HDR scene and seed the reflection with its atmosphere.
// A second draw clips rigid geometry against the mean water plane.
struct SceneInputs
{
    Texture2D<float4> colour;
    Texture2D<float> depth;
};
[[vk::binding(0, 0)]]
ParameterBlock<SceneInputs> scene;

struct ScenePush
{
    float4 rows[4];
    float4 horizon;
    float4 zenith;
};
[[vk::push_constant]]
ConstantBuffer<ScenePush> sky;

struct Screen
{
    float4 clip : SV_Position;
    float2 ndc : TEXCOORD0;
};

[shader("vertex")]
Screen snapshotVertex(uint id : SV_VertexID)
{
    Screen output;
    output.ndc = float2(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0);
    output.clip = float4(output.ndc, 0.0, 1.0);
    return output;
}

struct Pictures
{
    float4 refraction : SV_Target0;
    float4 reflection : SV_Target1;
    float depth : SV_Depth;
};

float4 atmosphere(float2 ndc, float signY)
{
    let point = float4(ndc, 1.0, 1.0);
    let ray = normalize(float3(dot(sky.rows[0], point), dot(sky.rows[1], point),
                               dot(sky.rows[2], point)));
    return float4(lerp(sky.horizon.rgb, sky.zenith.rgb, sqrt(saturate(signY * ray.y))), 1.0);
}

[shader("fragment")]
float4 oceanSkyFragment(Screen input) : SV_Target
{
    return atmosphere(input.ndc, 1.0);
}

[shader("fragment")]
Pictures snapshotFragment(Screen input)
{
    let at = int3(int2(input.clip.xy), 0);
    Pictures output;
    output.refraction = scene.colour.Load(at);
    output.depth = scene.depth.Load(at);
    output.reflection = atmosphere(input.ndc, -1.0);
    return output;
}

/// Marks the water drawn since the pictures were taken as having no history: a motion from outside
/// the picture, which the temporal resolve takes nothing from. `scene` holds the depth before the
/// water and after it.
[shader("fragment")]
float2 oceanMotionFragment(Screen input) : SV_Target
{
    let at = int3(int2(input.clip.xy), 0);
    if (scene.depth.Load(at) <= scene.colour.Load(at).r)
        discard;
    return float2(2.0, 2.0);
}

struct Reflected
{
    float4 clip : SV_Position;
    float3 colour : TEXCOORD0;
};

[shader("vertex")]
Reflected mirrorVertex([[vk::location(0)]] float3 position : POSITION)
{
    let p = float4(position, 1.0);
    Reflected output;
    output.clip = float4(dot(sky.rows[0], p), dot(sky.rows[1], p),
                         dot(sky.rows[2], p), dot(sky.rows[3], p));
    output.colour = sky.horizon.rgb;
    return output;
}

[shader("fragment")]
float4 mirrorFragment(Reflected input) : SV_Target
{
    return float4(input.colour, 1.0);
}
