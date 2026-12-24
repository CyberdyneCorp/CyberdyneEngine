// SPDX-License-Identifier: MIT
// The hillside's sky: a clear day's gradient and the sun's disc, with the engine's volumetric clouds
// marched over them (cy.volumetric_cloud, through the volume CloudDensityPass filled this frame).
// Drawn where the depth is still the reverse-Z clear, so everything else in the level hides it.
//
//   slangc hillside_sky.slang -entry hillsideSkyVertex   -stage vertex
//   slangc hillside_sky.slang -entry hillsideSkyFragment -stage fragment
//
// tools/shaders/embedded_headers.toml, group `sample_third_person_sky`, writes both embedded headers.
import cy.volumetric_cloud;

struct SkyBinding
{
    StructuredBuffer<uint> volume;
};

[[vk::binding(0, 0)]]
ParameterBlock<SkyBinding> skyData;

struct SkyPush
{
    float4 forward;   // w: maximum view steps
    float4 right;     // xyz over the frame's half width at one metre
    float4 up;        // xyz over its half height
    float4 toSun;     // w: the cosine of the disc's half angle
    float4 eye;       // xz, metres
};

[[vk::push_constant]]
ConstantBuffer<SkyPush> skyView;

struct CloudWords : ICyCloudBrickSource
{
    uint word(uint index) { return skyData.volume[index]; }
};

struct SkyVertex
{
    float4 clip : SV_Position;
    float2 corner : TEXCOORD0;
};

[shader("vertex")]
SkyVertex hillsideSkyVertex(uint vertex : SV_VertexID)
{
    let p = float2(vertex == 1u ? 3.0 : -1.0, vertex == 2u ? 3.0 : -1.0);
    SkyVertex output;
    output.clip = float4(p, 0.0, 1.0);
    output.corner = p;
    return output;
}

/// Nits, the scene's unit. The haze of the horizon thins as the ray climbs, and is warm and bright
/// round the sun.
float3 clearSky(float3 ray, float3 toSun)
{
    let climb = saturate(ray.y);
    let haze = exp(-climb * 5.0);
    let sky = lerp(float3(430.0, 1250.0, 3500.0), float3(2700.0, 3300.0, 4000.0), haze);
    let towards = saturate(dot(ray, toSun));
    let glow = pow(towards, 8.0) * 900.0 + pow(towards, 180.0) * 5000.0;
    return sky + float3(1.0, 0.88, 0.70) * glow;
}

[shader("fragment")]
float4 hillsideSkyFragment(SkyVertex input) : SV_Target
{
    let ray = normalize(skyView.forward.xyz + skyView.right.xyz * input.corner.x +
                        skyView.up.xyz * input.corner.y);
    let toSun = skyView.toSun.xyz;
    let disc = smoothstep(skyView.toSun.w, lerp(skyView.toSun.w, 1.0, 0.4), dot(ray, toSun));
    let clear = clearSky(ray, toSun) + float3(1.6e5, 1.5e5, 1.3e5) * disc;
    CloudWords clouds;
    let lit = cyMarchCloudBrickWithBudget(clouds, ray, clear, toSun, float3(9200.0, 8600.0, 7700.0),
                                          float3(2500.0, 2950.0, 3700.0),
                                          uint(skyView.forward.w), skyView.eye.xz,
                                          cyCloudRayOffset(input.clip.xy), kCyCloudShadowSoft);
    return float4(lit, 1.0);
}
