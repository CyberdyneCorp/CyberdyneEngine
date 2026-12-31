// SPDX-License-Identifier: MIT
// The editor sky consumes the same engine volume and march as game renderers.
import cy.volumetric_cloud;

struct CloudBinding
{
    StructuredBuffer<uint> volume;
};

[[vk::binding(0, 0)]]
ParameterBlock<CloudBinding> cloudData;

struct CloudViewportPush
{
    float4 forward;     // w: maximum view steps, and its fraction what turns the noise
    float4 right;       // w: self-shadow style code
    float4 up;          // w: overcast diffuse blend
    float4 toSun;       // w: the radiance of a drawn one
    float4 viewport;    // xy: camera XZ origin; zw: horizontal/vertical tangent (see caller)
};

[[vk::push_constant]]
ConstantBuffer<CloudViewportPush> cloudView;

struct CloudWordSource : ICyCloudBrickSource
{
    uint word(uint i) { return cloudData.volume[i]; }
};

struct CloudVertex
{
    float4 clip : SV_Position;
    float2 corner : TEXCOORD0;
};

[shader("vertex")]
CloudVertex cloudViewportVertex(uint vertex : SV_VertexID)
{
    float2 p = vertex == 0u ? float2(-1.0, -1.0)
                            : (vertex == 1u ? float2(3.0, -1.0) : float2(-1.0, 3.0));
    CloudVertex output;
    output.clip = float4(p, 0.0, 1.0); // Equal to reverse-Z clear; opaque scene geometry wins.
    output.corner = p;
    return output;
}

[shader("fragment")]
float4 cloudViewportFragment(CloudVertex input) : SV_Target
{
    let ray = normalize(cloudView.forward.xyz +
                        cloudView.right.xyz * input.corner.x * cloudView.viewport.z +
                        cloudView.up.xyz * input.corner.y * cloudView.viewport.w);
    // `CloudPreview::mean_radiance` in authored_frame.cpp averages these colours: change them there too.
    let altitude = saturate(ray.y);
    let clear = lerp(float3(0.58, 0.69, 0.80), float3(0.09, 0.26, 0.61), sqrt(altitude));
    let diffuse = cloudView.up.w;
    let sky = lerp(clear, float3(dot(clear, float3(0.2126, 0.7152, 0.0722))), diffuse);
    let ambient = lerp(float3(0.20, 0.24, 0.32), float3(0.23, 0.23, 0.23), diffuse);
    let sun = float3(1.25, 1.14, 1.00);
    CloudWordSource source;
    // Turned from frame to frame, the noise is gone from a picture that is rebuilt from several.
    let offset = frac(cyCloudRayOffset(input.clip.xy) + frac(cloudView.forward.w));
    let clouded = cyMarchCloudBrickWithBudget(source, ray, sky, cloudView.toSun.xyz, sun,
                                              ambient, uint(cloudView.forward.w),
                                              cloudView.viewport.xy,
                                              offset,
                                              uint(cloudView.right.w));
    return float4(clamp(clouded, 0.0, 0.99) * cloudView.toSun.w, 1.0);
}
