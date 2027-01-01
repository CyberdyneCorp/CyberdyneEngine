// SPDX-License-Identifier: MIT
// Whether the sun is on a point of an inland water: the frame's shadow maps, the cascades near the
// eye and the world's past them, as `fogShadowVisibility` in fog_march.slang reads them.
//
// The words are `sun_words` in runtime/water_body.cpp: the world's map's projection in four, its bias
// and side and whether there is one, how many cascades with their blend, the last one's strength and
// their side, the world's map's corner, and two for each cascade.

static const uint kSunCascadeWords = 7u;
static const uint kMostSunCascades = 4u;

/// Four comparisons, blended. 1 outside of the map.
float sunInMap(uint index, uint count, float3 place)
{
    float2 corner = water.sun[6].xy;
    float side = water.sun[4].y;
    float bias = water.sun[4].x;
    float2 uv = place.xy;
    if (index < count)
    {
        let cascade = water.sun[kSunCascadeWords + 2u * index];
        // As many texels of its own as the world's map has of its.
        bias *= side / (water.sun[5].w * cascade.x);
        side = water.sun[5].w;
        corner = water.sun[kSunCascadeWords + 1u + 2u * index].xy;
        uv = uv * cascade.x + cascade.yz;
    }
    if (any(uv < 0.0) || any(uv > 1.0))
        return 1.0;
    let at = uv * side - 0.5;
    let base = int2(floor(at));
    let within = at - floor(at);
    float lit = 0.0;
    for (uint tap = 0u; tap < 4u; ++tap)
    {
        let offset = int2(int(tap & 1u), int(tap >> 1u));
        let texel = clamp(base + offset, int2(0), int2(int(side) - 1));
        let share = lerp(1.0 - within, within, float2(offset));
        let held = water.sunMap.Load(int3(int2(corner) + texel, 0));
        lit += place.z + bias >= held ? share.x * share.y : 0.0;
    }
    return lit;
}

/// `world` is from the eye.
float sunReaches(float3 world)
{
    if (water.sun[4].z < 0.5)
        return 1.0;
    let point = float4(world, 1.0);
    let w = dot(water.sun[3], point);
    if (w <= 0.0)
        return 1.0;
    let place =
        float3(dot(water.sun[0], point), dot(water.sun[1], point), dot(water.sun[2], point)) / w;
    let count = min(uint(water.sun[5].x), kMostSunCascades);
    let away = length(world);
    uint index = 0u;
    while (index < count && away >= water.sun[kSunCascadeWords + 2u * index].w)
        ++index;
    float own = 1.0;
    if (index < count)
    {
        let reach = water.sun[kSunCascadeWords + 2u * index].w;
        let band = max(reach * water.sun[5].y, 1e-3);
        own = 1.0 - saturate((away - (reach - band)) / band);
        own *= index + 1u == count ? water.sun[5].z : 1.0;
    }
    float lit = 0.0;
    if (own > 0.0)
        lit += own * sunInMap(index, count, place);
    if (own < 1.0)
        lit += (1.0 - own) * sunInMap(index + 1u, count, place);
    return lit;
}
