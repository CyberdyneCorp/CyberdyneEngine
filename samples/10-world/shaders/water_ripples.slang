// SPDX-License-Identifier: MIT
// The wind's ripples on an inland water, for water_body.slang and water_under.slang.

/// The ripples of so little water are nearly all of one length, and a few plane waves of one length
/// are a lattice. No wind blows as evenly as that: bend their crests over a few metres, and let them
/// be higher where it touches down and lower between.
SurfaceDetail windRipples(WaterParams params, float3 flat, float2 xz)
{
    let place = xz + params.opticalDetail.yz;
    let seconds = params.surface.y;
    let near = float3(place * 0.31, seconds * 0.05);
    let wide = float3(place * 0.083, seconds * 0.02);
    let bent = 0.9 * (float2(valueNoise(near), valueNoise(near + 19.0)) - 0.5) +
               4.0 * (float2(valueNoise(wide), valueNoise(wide + 43.0)) - 0.5);
    var detail = detailSurface(params, flat, xz + bent);
    let gust = 0.5 * valueNoise(float3(place * 0.035, seconds * 0.06)) +
               0.5 * valueNoise(float3(place * 0.11 + 7.0, seconds * 0.11));
    let height = lerp(0.35, 1.25, smoothstep(0.25, 0.75, gust));
    detail.normal = normalize(float3(detail.normal.x * height, detail.normal.y,
                                     detail.normal.z * height));
    detail.unresolvedSlope *= height * height;
    return detail;
}
