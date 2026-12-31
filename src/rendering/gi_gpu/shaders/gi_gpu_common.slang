// SPDX-License-Identifier: MIT
// CyberGI on the device: the one descriptor set, the constant words, and the host functions this
// module transcribes. Issue #35, stages 1 and 2. Include-only; the entry points are gi_trace.slang
// and gi_cards.slang.
//
// ================================================================================================
// EVERY FUNCTION BELOW IS A TRANSCRIPTION, AND NAMES WHAT IT TRANSCRIBES
// ================================================================================================
//
// `cy::rendering-gi` is the oracle. The field read is `DistanceField::distance`, the march is
// `DistanceField::sphere_trace`, the shadow test is `ShadowMap::shadowed` behind
// `ShadowMapOccluder`, the lookup is `CardSnapshot::find`, the gather is `CardGather::gather`, and
// the card update is `SurfaceCache::shade` over `shaded_card_direct`. Each is written in the order
// the C++ writes it — a reordering that is equal in exact arithmetic is a test failure in float —
// and `render.gi_gpu` runs both over one scene and compares.
//
// ================================================================================================
// EVERY BUFFER IS A FLAT ARRAY OF WORDS OR VEC4S
// ================================================================================================
//
// A structured buffer of a struct has a stride that is a property of each target's layout rules.
// So every record here is a whole number of `float4`s (or single words), and its layout is stated
// once, below, in the same terms `gpu_scene.cpp` writes it in.

// --- The constant words: `GpuGiConstants` in gpu_scene.cpp, one uint4 each ------------------------

static const uint kGiCounts = 0u;         // level count, window bricks, light count, gather rays
static const uint kGiGrid = 1u;           // bucket count, cell, lookup radius, max ray distance
static const uint kGiSkyZenith = 2u;      // xyz zenith, w intensity
static const uint kGiSkyHorizon = 3u;     // xyz horizon
static const uint kGiSkyGround = 4u;      // xyz ground
static const uint kGiShadowCentre = 5u;   // xyz centre, w half extent
static const uint kGiShadowDir = 6u;      // xyz direction the light travels, w depth range
static const uint kGiShadowRight = 7u;    // xyz right, w resolution (a uint)
static const uint kGiShadowUp = 8u;       // xyz up, w bias
static const uint kGiShadowEnabled = 9u;  // x enabled, y finest voxel size, z grazing scale
static const uint kGiLevels = 16u;        // two words per level: [voxel, brick, far], [origin]

static const uint kGiEmptyBrick = 0xFFFFFFFFu;
static const uint kGiBrickEdge = 4u;
/// `kBrickSampleEdge` and `kBrickSamples`: the corners of a brick's voxels, both faces included.
static const uint kGiBrickSampleEdge = 5u;
static const uint kGiBrickSamples = 125u;
static const uint kGiGroupSize = 64u;

/// `kCardLookupAlignment` and `kShadowMapAlignment`.
static const float kGiCardAlignment = 0.25f;
static const float kGiShadowAlignment = 0.9999f;

struct GiSceneSet {
    /// `GpuGiConstants`: 32 uint4 words, the layout above.
    StructuredBuffer<uint4> constants;
    /// One word per brick of every level's window, toroidally addressed: a pool slot, or empty.
    StructuredBuffer<uint> pageTable;
    /// `DistanceField::brick_pool()`, 125 floats per slot.
    StructuredBuffer<float> bricks;
    /// Four float4 per card: [position, area], [normal, roughness], [albedo, live], [emission, 0].
    StructuredBuffer<float4> cards;
    /// Two float4 per card: [outgoing, valid], [accumulated, last update frame as bits]. Last
    /// frame's radiance while a shading dispatch reads it; this frame's once the commit has run.
    RWStructuredBuffer<float4> cardState;
    /// `CardNeighbourGrid::ranges()`, and per entry the card's position, its handle and its shell.
    StructuredBuffer<uint> gridRanges;
    StructuredBuffer<float4> gridItems;
    /// Four float4 per light: [position, intensity], [direction, range], [colour, directional],
    /// [emitter normal, emitter area] — the last zero for every light that is not a promoted
    /// emissive card (`GiLight::emitter_area`).
    StructuredBuffer<float4> lights;
    /// `ShadowMap::depths()`.
    StructuredBuffer<float> shadowDepths;
    /// The page handles one update shades, in the order `SurfaceCache::select` chose them.
    StructuredBuffer<uint> selection;
    /// Three float4 per selected page: [direct, error], [accumulated, handle], [outgoing, 1].
    RWStructuredBuffer<float4> results;
    /// Two float4 per ray: [origin, max distance], [direction, t_min].
    StructuredBuffer<float4> rays;
    /// Three float4 per ray: [hit, t, closest approach, exhausted], [position, 0], [normal, 0].
    RWStructuredBuffer<float4> hits;
};

struct GiDispatch {
    /// How many items this dispatch covers: selected pages, or rays.
    uint count;
    uint frame;
    uint reserved0;
    uint reserved1;
};

/// One descriptor set in SPIR-V and one argument buffer in MSL, for the reason skin.slang gives.
[[vk::binding(0, 0)]] ParameterBlock<GiSceneSet> giScene;
[[vk::push_constant]] GiDispatch giDispatch;

// --- Small things -------------------------------------------------------------------------------

float giLerp(float a, float b, float t) {
    return a + ((b - a) * t);
}

float3 giNormalisedOr(float3 v, float3 fallback) {
    const float squared = dot(v, v);
    return squared > 1e-8f ? v * (1.0f / sqrt(squared)) : fallback;
}

/// `relative_change` in surface_cache.cpp.
float giRelativeChange(float3 before, float3 after) {
    const float magnitude = length(before) + length(after);
    if (magnitude <= 1.0e-5f) {
        return 0.0f;
    }
    return length(after - before) / magnitude;
}

// --- The field: `DistanceField::distance` ----------------------------------------------------------

uint giLevelCount() {
    return giScene.constants[kGiCounts].x;
}

uint giWindowBricks() {
    return giScene.constants[kGiCounts].y;
}

float giFinestVoxel() {
    return asfloat(giScene.constants[kGiShadowEnabled].y);
}

/// The anonymous `trilinear` in distance_field.cpp, over one pool slot's corner samples.
float giTrilinear(uint slot, float fx, float fy, float fz) {
    const int edge = int(kGiBrickEdge) - 1;
    const int x0 = clamp(int(floor(fx)), 0, edge);
    const int y0 = clamp(int(floor(fy)), 0, edge);
    const int z0 = clamp(int(floor(fz)), 0, edge);
    const int x1 = x0 + 1;
    const int y1 = y0 + 1;
    const int z1 = z0 + 1;
    const float tx = clamp(fx - float(x0), 0.0f, 1.0f);
    const float ty = clamp(fy - float(y0), 0.0f, 1.0f);
    const float tz = clamp(fz - float(z0), 0.0f, 1.0f);
    const uint base = slot * kGiBrickSamples;
    const uint e = kGiBrickSampleEdge;
    const float c000 = giScene.bricks[base + ((uint(z0) * e + uint(y0)) * e) + uint(x0)];
    const float c100 = giScene.bricks[base + ((uint(z0) * e + uint(y0)) * e) + uint(x1)];
    const float c010 = giScene.bricks[base + ((uint(z0) * e + uint(y1)) * e) + uint(x0)];
    const float c110 = giScene.bricks[base + ((uint(z0) * e + uint(y1)) * e) + uint(x1)];
    const float c001 = giScene.bricks[base + ((uint(z1) * e + uint(y0)) * e) + uint(x0)];
    const float c101 = giScene.bricks[base + ((uint(z1) * e + uint(y0)) * e) + uint(x1)];
    const float c011 = giScene.bricks[base + ((uint(z1) * e + uint(y1)) * e) + uint(x0)];
    const float c111 = giScene.bricks[base + ((uint(z1) * e + uint(y1)) * e) + uint(x1)];
    const float c00 = giLerp(c000, c100, tx);
    const float c10 = giLerp(c010, c110, tx);
    const float c01 = giLerp(c001, c101, tx);
    const float c11 = giLerp(c011, c111, tx);
    return giLerp(giLerp(c00, c10, ty), giLerp(c01, c11, ty), tz);
}

/// `value` modulo `modulus`, in [0, modulus): the toroidal address of a brick or a probe cell.
///
/// NOT `((value % modulus) + modulus) % modulus`, which is what this was. On the RTX 5060 (driver
/// 580.95.05) a signed remainder whose dividend is negative and whose divisor is read at run time
/// came back as the UNSIGNED remainder of the dividend's bits — `-4 % 9` answered 0 — and for a
/// power-of-two window that happens to be the right answer, which is why the 16-brick fields never
/// showed it. So the arithmetic is unsigned throughout: the value is lifted by a multiple of the
/// modulus large enough for any brick or cell coordinate this engine addresses (2^20 windows), and
/// an unsigned remainder of a non-negative number means one thing on every target.
/// `render.gi_gpu`'s "a window whose brick count is not a power of two addresses the same bricks"
/// is the regression.
int giWrap(int value, int modulus) {
    const uint lifted = uint(value) + (uint(modulus) << 20u);
    return int(lifted % uint(modulus));
}

/// `DistanceField::sample_level`. The host finds a brick in a hash and treats a missing key as far;
/// here the window test is that miss — the host retires every brick outside the window at each
/// scroll, so a key outside it is exactly a key the hash does not hold.
float giSampleLevel(uint level, float3 p, out float farDistance) {
    const float4 shape = asfloat(giScene.constants[kGiLevels + (level * 2u)]);
    const int4 origin = asint(giScene.constants[kGiLevels + (level * 2u) + 1u]);
    const float voxel = shape.x;
    const float brick = shape.y;
    farDistance = shape.z;
    const int bx = int(floor(p.x / brick));
    const int by = int(floor(p.y / brick));
    const int bz = int(floor(p.z / brick));
    const int dim = int(giWindowBricks());
    if (bx < origin.x || by < origin.y || bz < origin.z || bx >= origin.x + dim ||
        by >= origin.y + dim || bz >= origin.z + dim) {
        return farDistance;
    }
    const uint cell = ((uint(giWrap(bz, dim)) * uint(dim) + uint(giWrap(by, dim))) * uint(dim)) +
                      uint(giWrap(bx, dim));
    const uint slot = giScene.pageTable[(level * uint(dim * dim * dim)) + cell];
    if (slot == kGiEmptyBrick) {
        return farDistance;
    }
    const float3 corner = float3(float(bx) * brick, float(by) * brick, float(bz) * brick);
    const float3 local = (p - corner) / voxel;
    return giTrilinear(slot, local.x, local.y, local.z);
}

/// `DistanceField::distance`.
float giDistance(float3 p) {
    float answer = 1.0e6f;
    const uint levels = giLevelCount();
    for (uint level = 0u; level < levels; ++level) {
        float farDistance = 0.0f;
        const float sampled = giSampleLevel(level, p, farDistance);
        answer = min(answer, sampled);
        if (sampled < farDistance) {
            return sampled;
        }
    }
    return answer;
}

struct GiTraceHit {
    bool hit;
    bool exhausted;
    float t;
    float closest;
    float3 position;
    float3 normal;
};

/// `DistanceField::sphere_trace`, including the delayed closest-approach window.
GiTraceHit giSphereTrace(float3 origin, float3 direction, float maxDistance, float tMin) {
    GiTraceHit result;
    result.hit = false;
    result.exhausted = false;
    result.t = 0.0f;
    result.closest = 0.0f;
    result.position = float3(0.0f, 0.0f, 0.0f);
    result.normal = float3(0.0f, 1.0f, 0.0f);
    if (giLevelCount() == 0u) {
        return result;
    }
    const float voxel = giFinestVoxel();
    const float surface = voxel * 0.5f;
    float t = max(tMin, surface);
    float recent[3] = { 1.0e6f, 1.0e6f, 1.0e6f };
    uint recentSlot = 0u;
    float closest = 1.0e6f;
    for (uint step = 0u; step < 192u; ++step) {
        if (t > maxDistance) {
            closest = min(closest, min(recent[0], min(recent[1], recent[2])));
            result.closest = closest;
            return result;
        }
        const float3 position = origin + (direction * t);
        const float d = giDistance(position);
        if (d < surface) {
            result.hit = true;
            result.t = t;
            result.position = position;
            const float h = voxel;
            const float3 gradient = float3(
                giDistance(position + float3(h, 0.0f, 0.0f)) -
                    giDistance(position - float3(h, 0.0f, 0.0f)),
                giDistance(position + float3(0.0f, h, 0.0f)) -
                    giDistance(position - float3(0.0f, h, 0.0f)),
                giDistance(position + float3(0.0f, 0.0f, h)) -
                    giDistance(position - float3(0.0f, 0.0f, h)));
            result.normal = giNormalisedOr(gradient, -direction);
            result.closest = closest;
            return result;
        }
        closest = min(closest, recent[recentSlot]);
        recent[recentSlot] = d;
        recentSlot = (recentSlot + 1u) % 3u;
        t += max(d, surface);
    }
    result.exhausted = true;
    closest = min(closest, min(recent[0], min(recent[1], recent[2])));
    result.closest = closest;
    return result;
}

/// `hemisphere_direction` in distance_field.cpp.
float3 giHemisphereDirection(float3 normal, uint index, uint count) {
    const float golden = 2.39996323f;
    const float offset = (float(index) + 0.5f) / float(count);
    const float radius = sqrt(offset);
    const float angle = golden * float(index);
    const float x = radius * cos(angle);
    const float y = radius * sin(angle);
    const float z = sqrt(max(0.0f, 1.0f - (x * x) - (y * y)));
    float3 tangent = abs(normal.y) < 0.99f ? cross(float3(0.0f, 1.0f, 0.0f), normal)
                                            : cross(float3(1.0f, 0.0f, 0.0f), normal);
    tangent = giNormalisedOr(tangent, float3(1.0f, 0.0f, 0.0f));
    const float3 bitangent = cross(normal, tangent);
    return giNormalisedOr((tangent * x) + (bitangent * y) + (normal * z), normal);
}

// --- Occlusion: `ShadowMapOccluder` over `ShadowMap` and `SoftwareTracer::occluded` -------------

bool giShadowMapShadowed(float3 p) {
    const float4 centre = asfloat(giScene.constants[kGiShadowCentre]);
    const float4 dir = asfloat(giScene.constants[kGiShadowDir]);
    const float4 right = asfloat(giScene.constants[kGiShadowRight]);
    const float4 up = asfloat(giScene.constants[kGiShadowUp]);
    const uint resolution = giScene.constants[kGiShadowRight].w;
    const float extent = centre.w;
    const float3 relative = p - centre.xyz;
    const float u = dot(relative, right.xyz);
    const float v = dot(relative, up.xyz);
    const float depth = dot(relative, dir.xyz) + (dir.w * 0.5f);
    if (abs(u) >= extent || abs(v) >= extent || depth < 0.0f || depth > dir.w) {
        return false;
    }
    const int last = int(resolution) - 1;
    const int column = clamp(int(floor((((u / extent) * 0.5f) + 0.5f) * float(resolution))), 0, last);
    const int row = clamp(int(floor((((v / extent) * 0.5f) + 0.5f) * float(resolution))), 0, last);
    const float stored = giScene.shadowDepths[(uint(row) * resolution) + uint(column)];
    return stored < depth - up.w;
}

/// `SoftwareTracer::occluded`.
bool giFieldOccluded(float3 from, float3 to) {
    const float3 offset = to - from;
    const float span = length(offset);
    if (span <= 1.0e-4f) {
        return false;
    }
    const float bias = giFinestVoxel() * 2.0f;
    if (span <= bias) {
        return false;
    }
    return giSphereTrace(from, offset / span, span * 0.999f, bias).hit;
}

/// `ShadowMapOccluder::occluded`, with the field as its fallback.
bool giOccluded(float3 from, float3 to) {
    const float3 offset = to - from;
    const float span = length(offset);
    if (span <= 1.0e-4f) {
        return false;
    }
    const float3 dir = asfloat(giScene.constants[kGiShadowDir].xyz);
    if (giScene.constants[kGiShadowEnabled].x != 0u && dot(offset / span, -dir) > kGiShadowAlignment) {
        return giShadowMapShadowed(from);
    }
    return giFieldOccluded(from, to);
}

// --- Promoted emitters: `emitter_basis`, `emitter_form_factor` ----------------------------------

/// `kEmitterShadowLiftMetres`.
static const float kGiEmitterShadowLift = 0.3f;

void giEmitterBasis(float3 normal, out float3 tangent, out float3 bitangent) {
    tangent = abs(normal.y) < 0.99f ? cross(float3(0.0f, 1.0f, 0.0f), normal)
                                    : cross(float3(1.0f, 0.0f, 0.0f), normal);
    tangent = giNormalisedOr(tangent, float3(1.0f, 0.0f, 0.0f));
    bitangent = cross(normal, tangent);
}

/// Lambert's closed form over the card clipped to the receiver's horizon.
float giEmitterFormFactor(float3 centre, float3 emitterNormal, float area, float3 position,
                          float3 normal) {
    if (area <= 0.0f || dot(position - centre, emitterNormal) <= 0.0f) {
        return 0.0f;
    }
    float3 tangent;
    float3 bitangent;
    giEmitterBasis(emitterNormal, tangent, bitangent);
    const float halfSide = sqrt(area) * 0.5f;
    const float3 u = tangent * halfSide;
    const float3 v = bitangent * halfSide;
    const float3 base = centre - position;
    float3 corners[4] = { base - u - v, base + u - v, base + u + v, base - u + v };

    float3 polygon[5];
    uint count = 0u;
    for (uint index = 0u; index < 4u; ++index) {
        const float3 a = corners[index];
        const float3 b = corners[(index + 1u) % 4u];
        const float heightA = dot(a, normal);
        const float heightB = dot(b, normal);
        if (heightA > 0.0f) {
            polygon[count] = a;
            count += 1u;
        }
        if ((heightA > 0.0f) != (heightB > 0.0f)) {
            polygon[count] = a + ((b - a) * (heightA / (heightA - heightB)));
            count += 1u;
        }
    }
    if (count < 3u) {
        return 0.0f;
    }

    float sum = 0.0f;
    for (uint index = 0u; index < count; ++index) {
        const float3 from = giNormalisedOr(polygon[index], normal);
        const float3 to = giNormalisedOr(polygon[(index + 1u) % count], normal);
        const float3 edge = cross(from, to);
        const float sine = length(edge);
        if (sine <= 1.0e-12f) {
            continue;
        }
        sum += atan2(sine, dot(from, to)) * (dot(edge, normal) / sine);
    }
    return abs(sum) * (0.5f * 0.318309886f);
}

// --- Direct light: `direct_radiance` ------------------------------------------------------------

float3 giDirectRadiance(uint light, float3 position, float3 normal) {
    const float4 a = giScene.lights[(light * 4u) + 0u];
    const float4 b = giScene.lights[(light * 4u) + 1u];
    const float4 c = giScene.lights[(light * 4u) + 2u];
    if (c.w != 0.0f) {
        const float3 toLight = -giNormalisedOr(b.xyz, float3(0.0f, 1.0f, 0.0f));
        const float cosine = max(0.0f, dot(normal, toLight));
        return c.xyz * (a.w * cosine);
    }
    const float3 offset = a.xyz - position;
    const float distanceSquared = max(dot(offset, offset), 1.0e-6f);
    if (b.w > 0.0f && distanceSquared > b.w * b.w) {
        return float3(0.0f, 0.0f, 0.0f);
    }
    const float4 d = giScene.lights[(light * 4u) + 3u];
    if (d.w > 0.0f) {
        return c.xyz * (a.w * giEmitterFormFactor(a.xyz, d.xyz, d.w, position, normal));
    }
    const float3 toLight = offset / sqrt(distanceSquared);
    const float cosine = max(0.0f, dot(normal, toLight));
    return c.xyz * (a.w * cosine / distanceSquared);
}

// --- A card's direct light: `card_light_visibility` and `shaded_card_direct` --------------------

/// `kCardShadowCoarse`, `kCardShadowFine`.
static const uint kGiCardShadowCoarse = 2u;
static const uint kGiCardShadowFine = 4u;

/// `shadow_target`.
float3 giShadowTarget(uint light, float3 position) {
    const float4 a = giScene.lights[(light * 4u) + 0u];
    const float4 b = giScene.lights[(light * 4u) + 1u];
    const float4 c = giScene.lights[(light * 4u) + 2u];
    const float4 d = giScene.lights[(light * 4u) + 3u];
    return c.w != 0.0f ? position - (giNormalisedOr(b.xyz, float3(0.0f, 1.0f, 0.0f)) * 1000.0f)
           : d.w > 0.0f ? a.xyz + (d.xyz * kGiEmitterShadowLift)
                        : a.xyz;
}

/// `lit_share` in `card_light_visibility`: how many of an `edge` x `edge` lattice of sample centres
/// over the card's square see the light.
uint giCardLitShare(uint light, float3 position, float3 lift, float3 tangent, float3 bitangent,
                    float side, uint edge) {
    uint lit = 0u;
    for (uint row = 0u; row < edge; ++row) {
        for (uint column = 0u; column < edge; ++column) {
            const float u = ((float(column) + 0.5f) / float(edge)) - 0.5f;
            const float v = ((float(row) + 0.5f) / float(edge)) - 0.5f;
            const float3 at = position + (tangent * (u * side)) + (bitangent * (v * side));
            lit += giOccluded(at + lift, giShadowTarget(light, at)) ? 0u : 1u;
        }
    }
    return lit;
}

/// `card_light_visibility`.
float giCardLightVisibility(uint light, float3 position, float3 normal, float area) {
    const float3 lift = normal * 1.0e-2f;
    if (!(area > 0.0f)) {
        return giOccluded(position + lift, giShadowTarget(light, position)) ? 0.0f : 1.0f;
    }
    float3 tangent;
    float3 bitangent;
    giEmitterBasis(normal, tangent, bitangent);
    const float side = sqrt(area);
    const uint coarse =
        giCardLitShare(light, position, lift, tangent, bitangent, side, kGiCardShadowCoarse);
    if (coarse == 0u || coarse == kGiCardShadowCoarse * kGiCardShadowCoarse) {
        return coarse == 0u ? 0.0f : 1.0f;
    }
    return float(giCardLitShare(light, position, lift, tangent, bitangent, side,
                                kGiCardShadowFine)) /
           float(kGiCardShadowFine * kGiCardShadowFine);
}

/// `shaded_card_direct`, with the occluder `giOccluded` is.
float3 giShadedCardDirect(float3 position, float3 normal, float area) {
    float3 total = float3(0.0f, 0.0f, 0.0f);
    const uint count = giScene.constants[kGiCounts].z;
    for (uint light = 0u; light < count; ++light) {
        const float3 contribution = giDirectRadiance(light, position, normal);
        if (contribution.x <= 0.0f && contribution.y <= 0.0f && contribution.z <= 0.0f) {
            continue;
        }
        const float visibility = giCardLightVisibility(light, position, normal, area);
        if (visibility <= 0.0f) {
            continue;
        }
        total = total + (contribution * visibility);
    }
    return total;
}

// --- The sky: `SkyTerm::radiance` ----------------------------------------------------------------

float3 giSky(float3 direction) {
    const float4 zenith = asfloat(giScene.constants[kGiSkyZenith]);
    const float3 horizon = asfloat(giScene.constants[kGiSkyHorizon].xyz);
    const float3 ground = asfloat(giScene.constants[kGiSkyGround].xyz);
    const float3 unit = giNormalisedOr(direction, float3(0.0f, 1.0f, 0.0f));
    if (unit.y < 0.0f) {
        return ground * zenith.w;
    }
    const float t = clamp(pow(unit.y, 0.45f), 0.0f, 1.0f);
    return (horizon + ((zenith.xyz - horizon) * t)) * zenith.w;
}

// --- The lookup: `CardSnapshot::find` ------------------------------------------------------------

int giCell(float value, float cell) {
    return int(floor(value / cell));
}

uint giBucket(int x, int y, int z, uint buckets) {
    const uint hash = (uint(x) * 73856093u) ^ (uint(y) * 19349663u) ^ (uint(z) * 83492791u);
    return hash & (buckets - 1u);
}

/// `kCardHandleBits` and `CardNeighbourGrid::kShellsPerCell`: a grid entry's fourth word.
static const uint kGiCardHandleBits = 21u;
static const float kGiShellsPerCell = 96.0f;

/// The card a hit at `position` facing `normal` resolves through, or 0xFFFFFFFF:
/// `CardSnapshot::find` over `CardNeighbourGrid` — the one cell holding the hit lists every card
/// within the radius of it, so the cards scored are the cards `find` scores, and the comparison
/// (`card_lookup_prefers`) does not depend on their order. The list is by shell, and ends for this
/// hit at the first whose cards are all further than one that could be better: a score is never
/// under the squared distance.
uint giFindCard(float3 position, float3 normal) {
    const uint4 grid = giScene.constants[kGiGrid];
    const uint buckets = grid.x;
    if (buckets == 0u) {
        return 0xFFFFFFFFu;
    }
    const float cell = asfloat(grid.y);
    const float radius = asfloat(grid.z);
    const float radiusSquared = radius * radius;
    const uint bucket = giBucket(giCell(position.x, cell), giCell(position.y, cell),
                                 giCell(position.z, cell), buckets);
    const uint first = giScene.gridRanges[bucket * 2u];
    const uint count = giScene.gridRanges[(bucket * 2u) + 1u];
    uint best = 0xFFFFFFFFu;
    float bestScore = 1.0e9f;
    float bestAlignment = 0.0f;
    const float3 middle = float3(float(giCell(position.x, cell)) + 0.5f,
                                 float(giCell(position.y, cell)) + 0.5f,
                                 float(giCell(position.z, cell)) + 0.5f) *
                          cell;
    // A thousandth of a cell for the rounding of the two distances from the middle.
    const float own = length(position - middle) + (cell * 1.0e-3f);
    for (uint item = first; item < first + count; ++item) {
        const float4 entry = giScene.gridItems[item];
        const uint word = asuint(entry.w);
        const float shell = float((word >> kGiCardHandleBits) & 0xFFu) * (cell / kGiShellsPerCell);
        const float nearest = max(shell - own, 0.0f);
        if (nearest * nearest > min(bestScore, radiusSquared)) {
            break;
        }
        // The three tests in the order that rejects most for least: they are one conjunction,
        // so their order changes nothing but the loads.
        const float3 offset = entry.xyz - position;
        const float squared = dot(offset, offset);
        if (squared > radiusSquared) {
            continue;
        }
        const uint handle = word & ((1u << kGiCardHandleBits) - 1u);
        const float3 candidateNormal = giScene.cards[(handle * 4u) + 1u].xyz;
        const float alignment = dot(candidateNormal, normal);
        if (alignment <= kGiCardAlignment) {
            continue;
        }
        if (giScene.cardState[handle * 2u].w == 0.0f) {
            continue;
        }
        // `card_lookup_prefers`: the score, then the alignment, then the handle.
        const float score = squared / alignment;
        const bool better = score != bestScore ? score < bestScore
                            : alignment != bestAlignment ? alignment > bestAlignment
                                                         : handle < best;
        if (better) {
            bestScore = score;
            bestAlignment = alignment;
            best = handle;
        }
    }
    return best;
}

// --- The gather: `CardGather::gather` ------------------------------------------------------------

float3 giGather(float3 position, float3 normal) {
    const uint rays = giScene.constants[kGiCounts].w;
    if (rays == 0u || giLevelCount() == 0u) {
        return float3(0.0f, 0.0f, 0.0f);
    }
    const float maxDistance = asfloat(giScene.constants[kGiGrid].w);
    const float voxel = giFinestVoxel();
    const float bias = voxel * 2.0f;
    const float3 origin = position + (normal * voxel);
    float3 total = float3(0.0f, 0.0f, 0.0f);
    for (uint index = 0u; index < rays; ++index) {
        const float3 direction = giHemisphereDirection(normal, index, rays);
        const GiTraceHit hit = giSphereTrace(origin, direction, maxDistance, bias);
        if (!hit.hit) {
            total = total + giSky(direction);
            continue;
        }
        const uint card = giFindCard(hit.position, hit.normal);
        if (card != 0xFFFFFFFFu) {
            total = total + giScene.cardState[card * 2u].xyz;
        }
    }
    return total / float(rays);
}
