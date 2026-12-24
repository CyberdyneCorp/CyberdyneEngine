// SPDX-License-Identifier: MIT
// Grass blades from patch descriptions: `cy::foliage::GrassField::expand` on the device.
//
// One workgroup a chunk of a patch. Each lane derives one blade with the patch's own draws, so it
// is the blade the CPU statement derives, and writes it to ITS OWN PLACE in the blade buffer, or an
// empty blade there when the density falloff or the view drops it. The order blades are drawn in is
// then the plan's in every run: appending them through a counter would order them by whichever lane
// came first, and two blades at one depth would trade places from frame to frame.
//
// The indirect draws' instance counts are the last place each kind of blade was put, plus one. The
// plan is nearest first, so the near draw ends early.
//
// src/foliage/shaders/regenerate.py compiles it.
import grass_common;

[[vk::binding(0, 0)]] StructuredBuffer<GrassFrame> grassFrame;
[[vk::binding(1, 0)]] StructuredBuffer<GrassPatchData> grassPatches;
[[vk::binding(2, 0)]] StructuredBuffer<GrassChunk> grassChunks;
[[vk::binding(3, 0)]] StructuredBuffer<GrassPrimitive> grassPrimitives;
/// Four cells a word.
[[vk::binding(4, 0)]] StructuredBuffer<uint> grassTrail;
[[vk::binding(5, 0)]] RWStructuredBuffer<GrassBladeData> grassBlades;
/// Two indexed-indirect commands of five words, near then far, and the blades of each kind.
[[vk::binding(6, 0)]] RWStructuredBuffer<uint> grassArguments;

static const uint kNearInstances = 1;
static const uint kFarInstances = 6;
static const uint kNearBlades = 10;
static const uint kFarBlades = 11;

// --- cy::determinism::RandomStream, in 32-bit words ------------------------------------------------
// A u64 is a uint2, low word first.

static const uint2 kStreamSecret0 = uint2(0x7F4A7C15u, 0x9E3779B9u);
static const uint2 kStreamSecret2 = uint2(0x133111EBu, 0x94D049BBu);
static const uint kDrawsPerBlade = 6;

uint2 multiplyWide(uint a, uint b)
{
    let al = a & 0xFFFFu;
    let ah = a >> 16u;
    let bl = b & 0xFFFFu;
    let bh = b >> 16u;
    let low = al * bl;
    let cross = ah * bl + (low >> 16u);
    let middle = al * bh + (cross & 0xFFFFu);
    return uint2((middle << 16u) | (low & 0xFFFFu), ah * bh + (cross >> 16u) + (middle >> 16u));
}

/// One when `sum`, which is some x + `b`, wrapped.
uint wrapped(uint sum, uint b)
{
    return sum < b ? 1u : 0u;
}

/// `cy::detail::mix`: the 128-bit product folded to 64 bits by exclusive or.
uint2 mix64(uint2 a, uint2 b)
{
    let ll = multiplyWide(a.x, b.x);
    let lh = multiplyWide(a.x, b.y);
    let hl = multiplyWide(a.y, b.x);
    let hh = multiplyWide(a.y, b.y);
    // The product's four words, low first, each with the carries of the one below.
    let second0 = ll.y + lh.x;
    let second = second0 + hl.x;
    let carry = wrapped(second0, lh.x) + wrapped(second, hl.x);
    let third0 = hh.x + lh.y;
    let third1 = third0 + hl.y;
    let third = third1 + carry;
    let top = wrapped(third0, lh.y) + wrapped(third1, hl.y) + wrapped(third, carry);
    return uint2(ll.x ^ third, second ^ (hh.y + top));
}

/// Draw `which` of blade `index`, in [0, 1): `unit_float`'s 24 bits.
float bladeDraw(uint2 key, uint index, uint which)
{
    let subject = mix64(uint2(index, 0u) ^ kStreamSecret2,
                        uint2(index * kDrawsPerBlade + which, 0u) ^ kStreamSecret0);
    let value = mix64(key ^ subject, kStreamSecret2);
    return float(value.y >> 8u) * (1.0 / 16777216.0);
}

// --- cy::foliage::InteractionField::sample ---------------------------------------------------------

static const uint kShapeCapsule = 1;
static const uint kShapeBox = 2;
static const uint kEffectFlatten = 1;
static const uint kEffectDisplace = 2;

float distanceTo(GrassPrimitive primitive, float2 at)
{
    let from = at - primitive.place.xy;
    if (primitive.shape == kShapeBox)
    {
        let past = abs(from) - primitive.extent;
        return length(max(past, 0.0)) + min(max(past.x, past.y), 0.0);
    }
    var nearest = float2(0.0);
    if (primitive.shape == kShapeCapsule)
    {
        let squared = dot(primitive.extent, primitive.extent);
        nearest = squared > 0.0
                      ? primitive.extent * saturate(dot(from, primitive.extent) / squared)
                      : float2(0.0);
    }
    return length(from - nearest) - primitive.place.z;
}

float trailAt(float2 at)
{
    let side = grassFrame[0].counts.w;
    if (side == 0u)
    {
        return 0.0;
    }
    let cell = int2(floor((at - grassFrame[0].trail.xy) / grassFrame[0].trail.z));
    if (any(cell < int2(0)) || any(cell >= int2(int(side))))
    {
        return 0.0;
    }
    let index = uint(cell.y) * side + uint(cell.x);
    let word = grassTrail[index >> 2u];
    return float((word >> ((index & 3u) * 8u)) & 0xFFu) / 255.0;
}

/// xy: the push; z: the flattening.
float3 interactionAt(float2 at)
{
    var push = float2(0.0);
    var flatten = trailAt(at);
    for (uint index = 0u; index < grassFrame[0].counts.z; ++index)
    {
        let primitive = grassPrimitives[index];
        let distance = distanceTo(primitive, at);
        if (distance > 0.0)
        {
            continue;
        }
        let reach = primitive.place.z;
        let strength = primitive.place.w * (reach > 0.0 ? min(-distance / reach, 1.0) : 1.0);
        if (primitive.effect == kEffectFlatten)
        {
            flatten = max(flatten, strength);
            continue;
        }
        let away = at - primitive.place.xy;
        let span = length(away);
        let direction = span > 1.0e-6 ? away / span : float2(1.0, 0.0);
        push += direction * strength * reach * (primitive.effect == kEffectDisplace ? 1.0 : 0.6);
    }
    return float3(push, flatten);
}

// --- The expansion ---------------------------------------------------------------------------------

/// Whether any of a blade can be in view. It stands in a sphere of its own height about its root,
/// however far it is bent.
bool bladeInView(float3 root, float height)
{
    for (uint plane = 0u; plane < grassFrame[0].counts.x; ++plane)
    {
        let edge = grassFrame[0].planes[plane];
        if (dot(edge.xyz, root) + edge.w < -height)
        {
            return false;
        }
    }
    return true;
}

void placeBlade(GrassBladeData blade, uint place)
{
    let near = grassIsNear(grassFrame[0].falloff, blade.root);
    InterlockedMax(grassArguments[near ? kNearInstances : kFarInstances], place + 1u);
    InterlockedAdd(grassArguments[near ? kNearBlades : kFarBlades], 1u);
    grassBlades[place] = blade;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cyGrassExpand(uint3 group : SV_GroupID, uint lane : SV_GroupIndex)
{
    let chunk = grassChunks[group.x];
    if (lane >= chunk.count)
    {
        return;
    }
    let patch = grassPatches[chunk.patch];
    let index = chunk.first + lane;

    let along = float2(bladeDraw(patch.key, index, 0u), bladeDraw(patch.key, index, 1u)) *
                patch.originEdge.w;
    let root = patch.originEdge.xyz +
               float3(along.x, dot(patch.shape.xy, along), along.y);
    // The eye is the origin, so a root's own plane coordinates are its distance.
    let distance = length(root.xz);
    let presence = grassPresence(grassFrame[0].falloff,
                                 (float(index) + 0.5) / float(patch.ranked), distance);
    let grown = (patch.shape.z + (bladeDraw(patch.key, index, 2u) * 2.0 - 1.0) * patch.shape.w) *
                presence.x;
    let height = grassHeightByEye(grown, -root.y, distance);
    if (presence.x <= 0.0 || !bladeInView(root, height))
    {
        grassBlades[chunk.place + lane] = (GrassBladeData)0;
        return;
    }

    let interaction = interactionAt(root.xz);
    GrassBladeData blade;
    blade.root = root;
    blade.heightWidth = packHalves(float2(height, presence.y));
    blade.yawLean = packHalves(
        float2(patch.yaw + (bladeDraw(patch.key, index, 3u) - 0.5) * patch.spread,
               bladeDraw(patch.key, index, 4u) * 0.2));
    blade.phaseFlatten = packHalves(float2(bladeDraw(patch.key, index, 5u), interaction.z));
    blade.push = packHalves(interaction.xy);
    blade.slope = packHalves(patch.shape.xy);
    placeBlade(blade, chunk.place + lane);
}
