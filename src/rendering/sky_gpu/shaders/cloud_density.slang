// SPDX-License-Identifier: MIT
// Reconstruct the sample's finite brick from the same weather, layer and integer noise
// inputs as sky::cloud_density. Read-only packed parameters and a separate writable brick.
struct CloudDensityBuffers
{
    StructuredBuffer<uint> parameters;
    RWStructuredBuffer<uint> volume;
};
[[vk::binding(0, 0)]]
ParameterBlock<CloudDensityBuffers> density;

static const uint kHeader = 12u;
static const uint kLayerStart = 20u;
static const uint kLayerWords = 12u;
static const uint kWeatherStart = kLayerStart + 8u * kLayerWords;

float param(uint i) { return asfloat(density.parameters[i]); }

uint hashPcg(uint value)
{
    let state = value * 747796405u + 2891336453u;
    let word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

uint3 hashPcg3d(uint3 v)
{
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    return v;
}

float valueNoise(float3 position, uint seed)
{
    let cell = floor(position);
    let f = position - cell;
    let weight = f * f * (3.0 - 2.0 * f);
    let base = uint3(int3(cell) + 1024) + uint3(seed, hashPcg(seed), hashPcg(seed + 1u));
    float result = 0.0;
    for (uint corner = 0u; corner < 8u; ++corner)
    {
        let offset = uint3(corner & 1u, (corner >> 1u) & 1u, (corner >> 2u) & 1u);
        let sample = float(hashPcg3d(base + offset).x >> 8u) * (1.0 / 16777216.0);
        let w = lerp(1.0 - weight, weight, float3(offset));
        result += sample * w.x * w.y * w.z;
    }
    return result;
}

float cloudFbm(float3 point, uint octaves, uint seed)
{
    float sum = 0.0;
    float total = 0.0;
    float amplitude = 1.0;
    for (uint i = 0; i < max(octaves, 1u); ++i)
    {
        sum += valueNoise(point, seed + i * 7919u) * amplitude;
        total += amplitude;
        amplitude *= 0.5;
        point *= 2.02;
    }
    return sum / total;
}

float remap01(float value, float low, float high)
{
    let span = high - low;
    let safe = abs(span) >= 1e-5 ? span : (span < 0.0 ? -1e-5 : 1e-5);
    return saturate((value - low) / safe);
}

/// Euclidean wrap without a signed remainder. NVIDIA's Vulkan driver evaluated a correct OpSRem
/// as an unsigned remainder for negative cells (-61 wrapped to 35, not 19), so the weather map
/// tiled differently from the CPU field west and south of its origin. Bias the cell to a
/// non-negative value first: prepare() bounds |cell| below 40,000 (10,000 km over at least
/// 250 m cells) and the map edge to at most 512, so 65,536 edges is larger and still fits an int.
uint wrapCell(int cell, int extent)
{
    let edge = uint(extent);
    return uint(cell + int(edge * 65536u)) % edge;
}

float3 weatherCell(int2 cell, int extent)
{
    let i = wrapCell(cell.y, extent) * uint(extent) + wrapCell(cell.x, extent);
    let packed = density.parameters[kWeatherStart + i];
    return float3(packed & 255u, (packed >> 8u) & 255u, (packed >> 16u) & 255u) * (1.0 / 255.0);
}

float3 sampleWeather(float2 p)
{
    let coords = p / param(17u) - 0.5;
    let lo = int2(floor(coords));
    let f = frac(coords);
    let n = int(density.parameters[16u]);
    let a = lerp(weatherCell(lo, n), weatherCell(lo + int2(1, 0), n), f.x);
    let b = lerp(weatherCell(lo + int2(0, 1), n), weatherCell(lo + int2(1, 1), n), f.x);
    return lerp(a, b, f.y);
}

float reconstruct(float3 p)
{
    let octaves = density.parameters[15u];
    let seed = density.parameters[14u];
    float extinction = 0.0;
    for (uint i = 0; i < density.parameters[19u]; ++i)
    {
        let layer = kLayerStart + i * kLayerWords;
        if (density.parameters[layer] == 0u)
            continue;
        let h = (p.y - param(layer + 1u)) / param(layer + 2u);
        if (h < 0.0 || h > 1.0)
            continue;
        let sample = float3(p.x - param(layer + 6u), p.y, p.z - param(layer + 7u));
        let map = sampleWeather(sample.xz);
        let coverage = saturate(map.x * param(layer + 3u) + param(18u));
        if (coverage <= 0.0)
            continue;
        let type = saturate((param(layer + 5u) + map.y) * 0.5);
        let stratus = remap01(h, 0.0, 0.08) * remap01(h, 1.0, 0.88);
        let cumulus = remap01(h, 0.0, 0.28) * remap01(h, 1.0, 0.62);
        let coarse = cloudFbm(sample / param(layer + 8u), min(octaves, 2u), seed + i);
        float shape = remap01(coarse * lerp(stratus, cumulus, type), 1.0 - coverage, 1.0);
        if (octaves > 1u && shape > 0.0)
        {
            let detail = cloudFbm(sample / param(layer + 9u), octaves - 1u, seed + i + 977u);
            let bite = param(layer + 10u) * (1.0 - 0.6 * h);
            shape = remap01(shape, detail * bite, 1.0);
        }
        extinction += shape * param(layer + 4u) * lerp(1.0, 0.25 + 1.35 * h, type)
                      * (0.45 + 0.55 * map.z);
    }
    return extinction;
}

float latticeAxis(uint i, uint width)
{
    let halfWidth = (width - 1u) / 2u;
    let lattice = int(i) - int(halfWidth);
    let cells = uint(abs(lattice));
    let nearCells = density.parameters[9u];
    let nearRadius = param(8u);
    let farRadius = param(5u);
    let metres = cells <= nearCells
                    ? float(cells) * (nearRadius / float(nearCells))
                    : nearRadius + float(cells - nearCells) *
                                   ((farRadius - nearRadius) / float(halfWidth - nearCells));
    return lattice < 0 ? -metres : metres;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void buildCloudDensity(uint3 id : SV_DispatchThreadID)
{
    let index = id.x;
    // Output and input headers have identical first twelve words. No workgroup depends on
    // another having copied them: compute reads parameters, the fragment sees the graph barrier.
    if (index < kHeader)
        density.volume[index] = density.parameters[index];
    let width = density.parameters[0];
    let height = density.parameters[1];
    if (width == 0u || index >= width * height * width)
        return;
    let x = index % width;
    let y = (index / width) % height;
    let z = index / (width * height);
    let p = float3(param(12u) + latticeAxis(x, width),
                    param(3u) + float(y) * ((param(4u) - param(3u)) / float(height - 1u)),
                    param(13u) + latticeAxis(z, width));
    density.volume[kHeader + index] = asuint(reconstruct(p));
}
