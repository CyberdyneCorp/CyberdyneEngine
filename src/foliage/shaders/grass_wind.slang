// SPDX-License-Identifier: MIT
// How the wind moves a blade: `cy/foliage_wind.slang`'s response, the one the trees take, asked for
// a plant whose phase is its place, so that gusts are seen to cross the meadow.
module grass_wind;

import cy.foliage_wind;

static const float kGrassAmplitude = 0.055;
/// Turns of the sway a metre downwind: a gust every twenty metres.
static const float kGrassGustsPerMetre = 0.05;

/// The push at a blade's tip, as a share of its height, on the plane. `anchor` is the root in world
/// metres (wrapped far from the origin), `wind` the air's velocity there in metres a second.
public float2 cyGrassWind(float2 anchor, float phase, float time, float2 wind)
{
    let speed = length(wind);
    if (speed <= 1.0e-3)
    {
        return float2(0.0);
    }
    let direction = wind / speed;
    let along = dot(anchor, direction);
    let aside = dot(anchor, float2(-direction.y, direction.x));
    // Bowed, so that no gust's front is a straight line.
    let bow = 0.22 * sin(aside * 0.21 + 1.7 * sin(along * 0.07));

    CyWindState air;
    air.wind = float3(wind.x, 0.0, wind.y);
    air.phase = bow - along * kGrassGustsPerMetre;
    air.seconds = time;
    CyWindResponse response;
    response.amplitude = kGrassAmplitude;
    response.stiffness = 0.0;
    response.terms = kCyWindLeaf;
    CyWindVertex tip;
    tip.height = 1.0;
    tip.radial = 1.0;
    // Neighbours sway nearly together and shiver apart.
    tip.phase = phase * 0.3;
    tip.instancePhase = 0.0;
    // Grass leans downwind and sways about the lean.
    return direction * min(speed * 0.045, 0.6) +
           cyWindDisplacement(air, response, tip).xz;
}
