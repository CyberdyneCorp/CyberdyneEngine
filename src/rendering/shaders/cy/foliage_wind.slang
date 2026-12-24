// SPDX-License-Identifier: MIT
// How a plant moves in the wind: `cy::foliage::evaluate_response` for a vertex stage.
//
// THE SAME ARITHMETIC AS src/foliage/src/wind.cpp, term for term, and `render.foliage_wind` holds
// the two together over a sweep of plants, winds and times. A change to either is a change to both.
//
// It reads no binding and declares none, so trees, grass and a compute pass import it alike. The
// vertex's displacement at the PREVIOUS time, which a motion vector needs, is the same call with the
// previous wind and time.
module foliage_wind;

/// `cy::foliage::WindDetail`, as the number of terms it evaluates.
public static const uint kCyWindNone = 0u;
public static const uint kCyWindSway = 1u;
public static const uint kCyWindBranch = 2u;
public static const uint kCyWindLeaf = 4u;

static const float kCyWindTwoPi = 6.283185307179586;
/// Of the plant and not of the wind's speed: see src/foliage/src/wind.cpp.
static const float4 kCyWindFrequency = float4(0.27, 0.81, 2.3, 5.1);
static const float4 kCyWindAmplitude = float4(1.0, 0.42, 0.16, 0.07);

/// The air at a plant, and when.
public struct CyWindState
{
    /// Metres a second, in world axes. Only x and z move a plant.
    public float3 wind;
    /// The cluster's phase, in turns.
    public float phase;
    /// May be wrapped at `cy::foliage::kWindPeriodSeconds`.
    public float seconds;
};

/// What a species answers the wind with: `SpeciesDeclaration`'s fields of these names.
public struct CyWindResponse
{
    public float amplitude;
    public float stiffness;
    /// One of the constants above.
    public uint terms;
};

/// Where on its plant a vertex is: `cy::foliage::VertexParameters`, and the plant's own phase.
public struct CyWindVertex
{
    /// 0 at the ground, 1 at the top.
    public float height;
    /// 0 on the trunk's axis, 1 at the crown's edge.
    public float radial;
    /// Turns, baked a leaf cluster at a time.
    public float phase;
    /// Turns, from the instance's yaw.
    public float instancePhase;
};

/// The displacement in metres, in world axes. EXACTLY ZERO in still air, so a plant with no wind is
/// drawn where a rigid mesh would be, to the bit.
public float3 cyWindDisplacement(CyWindState state, CyWindResponse response, CyWindVertex at)
{
    let speed = sqrt(state.wind.x * state.wind.x + state.wind.z * state.wind.z);
    if (response.terms == 0u || !(speed > 0.0))
    {
        return float3(0.0);
    }
    let compliance = 1.0 - clamp(response.stiffness, 0.0, 0.95);
    let amplitude = response.amplitude * speed * compliance;
    float magnitude = 0.0;
    for (uint term = 0u; term < min(response.terms, 4u); ++term)
    {
        // Each term reaches further up the plant than the last. `pow` of zero is written out: the
        // ground does not move, and a driver may answer pow(0, y) with a NaN.
        let reach = term == 0u ? at.height
                               : (at.height > 0.0 ? pow(at.height, 1.0 + float(term) * 0.75) : 0.0);
        let radial = term == 0u ? 1.0 : 0.35 + 0.65 * at.radial;
        let phase = (state.phase + at.instancePhase + at.phase * float(term + 1u)) * kCyWindTwoPi;
        let wave = sin(state.seconds * kCyWindFrequency[term] * kCyWindTwoPi + phase);
        magnitude += amplitude * kCyWindAmplitude[term] * reach * radial * wave;
    }
    // A bending plant shortens.
    return float3(state.wind.x / speed * magnitude, -abs(magnitude) * 0.25 * at.height,
                  state.wind.z / speed * magnitude);
}
