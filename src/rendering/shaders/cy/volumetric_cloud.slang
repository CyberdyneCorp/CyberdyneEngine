// SPDX-License-Identifier: MIT
// Per-pixel integration of CyberSky's packed cloud-density brick. This module owns neither the
// density producer, descriptor bindings, camera projection nor the destination's color space.

module volumetric_cloud;

import cy.noise;

/// Indexed 32-bit words from the cloud-density provider. A descriptor, bindless lookup, or a
/// synthetic fixture can implement this without the marcher knowing where the brick lives.
///
/// Header: 0 width (zero means empty); 1 height; 2 first density word; 3 lower and 4 upper cloud
/// altitude; 5 horizontal extent; 6 eye altitude; 7 planet radius; 8 fine horizontal extent;
/// 9 fine cells per side; 10/11 eye-to-lattice horizontal offset. Extents and altitudes are float bit patterns in metres. Density words
/// are float bit patterns in inverse metres, x-fastest, then vertical y, then world z.
public interface ICyCloudBrickSource
{
    uint word(uint index);
};

float densityWord<S : ICyCloudBrickSource>(S source, uint3 p, uint width, uint height, uint base)
{
    return asfloat(source.word(base + (p.z * height + p.y) * width + p.x));
}

/// Convert world metres to the two-rate density lattice.
float brickAxis(float position, float nearRadius, float farRadius, float nearCells, float halfWidth)
{
    let metres = abs(position);
    let cells = metres <= nearRadius
                    ? metres * (nearCells / nearRadius)
                    : nearCells + (metres - nearRadius) *
                                      ((halfWidth - nearCells) / (farRadius - nearRadius));
    return halfWidth + (position < 0.0 ? -cells : cells);
}

struct CloudBrick
{
    uint width;
    uint height;
    uint base;
    float bottom;
    float top;
    float radius;
    float eyeAltitude;
    float planetRadius;
    float nearRadius;
    float nearCells;
    float2 latticeOrigin;
};

float brickDensity<S : ICyCloudBrickSource>(S source, float3 point, CloudBrick brick)
{
    point.xz -= brick.latticeOrigin;
    if (abs(point.x) > brick.radius || abs(point.z) > brick.radius ||
        point.y < brick.bottom || point.y > brick.top)
        return 0.0;
    let width = brick.width;
    let height = brick.height;
    let base = brick.base;
    let halfWidth = float(width - 1u) * 0.5;
    let limit = uint3(width - 1u, height - 1u, width - 1u);
    let q = clamp(float3(brickAxis(point.x, brick.nearRadius, brick.radius, brick.nearCells, halfWidth),
                         (point.y - brick.bottom) * (float(height - 1u) / (brick.top - brick.bottom)),
                         brickAxis(point.z, brick.nearRadius, brick.radius, brick.nearCells, halfWidth)),
                  0.0, float3(limit));
    let lo = uint3(floor(q));
    let hi = min(lo + 1u, limit);
    let f = frac(q);
    let a = lerp(densityWord(source, lo, width, height, base),
                 densityWord(source, uint3(hi.x, lo.y, lo.z), width, height, base), f.x);
    let b = lerp(densityWord(source, uint3(lo.x, hi.y, lo.z), width, height, base),
                 densityWord(source, uint3(hi.xy, lo.z), width, height, base), f.x);
    let c = lerp(densityWord(source, uint3(lo.xy, hi.z), width, height, base),
                 densityWord(source, uint3(hi.x, lo.y, hi.z), width, height, base), f.x);
    let d = lerp(densityWord(source, uint3(lo.x, hi.yz), width, height, base),
                 densityWord(source, hi, width, height, base), f.x);
    return lerp(lerp(a, b, f.y), lerp(c, d, f.y), f.z);
}

/// Stable roots in metres for an altitude shell. Factor the difference of squared radii
/// and divide for the small root, so a reference height near the planet is not rounded away.
float2 cloudShell(float altitude, float eyeAltitude, float planetRadius, float vertical)
{
    let b = (planetRadius + eyeAltitude) * vertical;
    let c = (eyeAltitude - altitude) * (2.0 * planetRadius + eyeAltitude + altitude);
    let discriminant = b * b - c;
    if (discriminant < 0.0)
        return float2(1.0, -1.0);
    let radical = sqrt(discriminant);
    let q = -b - (b < 0.0 ? -radical : radical);
    let second = abs(q) > 1e-6 ? c / q : -b;
    return float2(min(q, second), max(q, second));
}

/// Henyey-Greenstein without the common 1/(4*pi) factor: these lobes use a fitted irradiance
/// scale. Forward scattering lights the rim; a weaker back lobe keeps
/// sunlit faces readable when the sun is behind the camera.
float cloudPhase(float cosine, float anisotropy)
{
    let g2 = anisotropy * anisotropy;
    let denominator = max(1.0 + g2 - 2.0 * anisotropy * cosine, 0.025);
    return (1.0 - g2) / (denominator * sqrt(denominator));
}

/// The two fitted lobes with both eccentricities scaled by `eccentricity`: 1 is single scattering.
float cloudOctavePhase(float cosine, float eccentricity)
{
    return 0.69 * cloudPhase(cosine, 0.48 * eccentricity) +
           0.21 * cloudPhase(cosine, -0.18 * eccentricity);
}

/// Multiple scattering in octaves (Wrenninge et al. 2013, as used by Hillaire 2016): octave n
/// carries decay^n of the energy, sees decay^n of the optical depth toward the sun and a phase
/// whose eccentricity is scaled by decay^n. Light that has already scattered inside the cloud
/// thus reaches deep cores that single scattering leaves dark, and is less forward-peaked.
static const float kCloudOctaveDecay = 0.5;
static const float kCloudDirectScale = 0.68;
/// Beer-powder (Schneider 2015): a sample in thin cloud has gathered less in-scattered light
/// than one deep inside, so edges and creases facing away from the sun read darker.
static const float kCloudPowderDepth = 520.0;
static const float kCloudPowderStrength = 0.5;

float cloudOctaves(float lightDepth, float phase0, float phase1, float phase2)
{
    let decay2 = kCloudOctaveDecay * kCloudOctaveDecay;
    return phase0 * exp(-lightDepth) +
           kCloudOctaveDecay * phase1 * exp(-kCloudOctaveDecay * lightDepth) +
           decay2 * phase2 * exp(-decay2 * lightDepth);
}

/// Opt-in looks for in-cloud self-shadowing. These do not read or change the shadow on terrain.
public static const uint kCyCloudShadowNeutral = 0u;
public static const uint kCyCloudShadowSoft = 1u;
public static const uint kCyCloudShadowDefined = 2u;

/// Per-pixel position of the first view sample inside its step, in [0, 1). Interleaved gradient
/// noise (Jimenez 2014): neighbouring pixels take well-spread offsets, so the step pattern that a
/// shared offset prints as wood-grain bands inside distant clouds becomes fine, even dither.
/// Pass the fragment's pixel coordinates. It is fixed per pixel and never seeded by frame number,
/// so a still camera renders a still image.
public float cyCloudRayOffset(float2 pixel)
{
    return frac(52.9829189 * frac(dot(floor(pixel), float2(0.06711056, 0.00583715))));
}

/// Integrate a camera ray over the cloud shells, compositing over clear scene-linear radiance.
/// direction and toSun are unit world directions. sunRadiance and ambientRadiance must already
/// use the same exposure/radiance scale as clear. rayOffset places every view sample within its
/// step (see cyCloudRayOffset); the 40-step interactive budget always uses the midpoint. No graphics
/// bindings or tone mapping are owned here: a game can supply its frame resources from any
/// descriptor layout.
public float3 cyMarchCloudBrickWithBudget<S : ICyCloudBrickSource>(S source, float3 direction, float3 clear,
                                                         float3 toSun, float3 sunRadiance,
                                                         float3 ambientRadiance, uint requestedSteps,
                                                         float2 eyeHorizontal, float rayOffset,
                                                         uint shadowStyle = kCyCloudShadowNeutral)
{
    CloudBrick brick;
    brick.width = source.word(0u);
    if (brick.width == 0u)
        return clear;
    brick.height = source.word(1u);
    brick.base = source.word(2u);
    brick.bottom = asfloat(source.word(3u));
    brick.top = asfloat(source.word(4u));
    brick.radius = asfloat(source.word(5u));
    brick.eyeAltitude = asfloat(source.word(6u));
    brick.planetRadius = asfloat(source.word(7u));
    brick.nearRadius = asfloat(source.word(8u));
    brick.nearCells = float(source.word(9u));
    brick.latticeOrigin = float2(asfloat(source.word(10u)), asfloat(source.word(11u)));

    let ground = cloudShell(0.0, brick.eyeAltitude, brick.planetRadius, direction.y);
    // Ground can occlude the back of the shell, not the cloud between an aircraft and the planet.
    let groundLimit = ground.x >= 0.0 && ground.x <= ground.y ? ground.x : brick.radius;
    let inner = cloudShell(brick.bottom, brick.eyeAltitude, brick.planetRadius, direction.y);
    let outer = cloudShell(brick.top, brick.eyeAltitude, brick.planetRadius, direction.y);
    if (outer.y <= 0.0)
        return clear;
    float nearDistance = 0.0;
    float farDistance = outer.y;
    if (brick.eyeAltitude < brick.bottom)
        nearDistance = max(inner.y, 0.0);
    else if (brick.eyeAltitude > brick.top)
    {
        if (outer.x < 0.0)
            return clear;
        nearDistance = outer.x;
        if (inner.x >= 0.0 && inner.x <= inner.y)
            farDistance = inner.x;
    }
    farDistance = min(farDistance, min(groundLimit, brick.radius));
    if (farDistance <= nearDistance)
        return clear;

    let sunCosine = clamp(dot(direction, toSun), -1.0, 1.0);
    // A grazing sun crosses a longer column of the layer. Extend the second midpoint segment
    // smoothly as it approaches the horizon, retaining two density fetches per view step.
    let grazingSun = 1.0 - smoothstep(0.06, 0.50, toSun.y);
    let longShadowWidth = lerp(560.0, 1080.0, grazingSun);
    let longShadowMidpoint = 220.0 + 0.5 * longShadowWidth;
    let phase = cloudOctavePhase(sunCosine, 1.0);
    let phase1 = cloudOctavePhase(sunCosine, kCloudOctaveDecay);
    let phase2 = cloudOctavePhase(sunCosine, kCloudOctaveDecay * kCloudOctaveDecay);
    // Powder darkens thin samples only when the view looks away from the sun; toward it, the
    // forward lobe lights those same edges.
    let powderWeight = kCloudPowderStrength * saturate(0.5 - 0.5 * sunCosine);
    // The fine region is a square in x/z, so a diagonal ray spends longer in it.
    let horizontal = max(abs(direction.x), abs(direction.z));
    let fineExit = brick.nearRadius / max(horizontal, 1e-5);
    let split = clamp(fineExit, nearDistance, farDistance);
    // Only modulate direct sunlight in the forward lobe. The existing light
    // and view paths below bound the contribution to exposed cloud edges.
    let forward = smoothstep(0.65, 0.98, sunCosine);
    let inverseDepth = 1.0 / (brick.top - brick.bottom);
    let skyBlendScale = 1.0 / brick.radius;
    let budget = clamp(requestedSteps, 40u, 112u);
    let capture = budget == 112u;
    // Every sample of a ray shares one offset within its step. Adjacent pixels must not share it:
    // a row of rays at one elevation would otherwise cross the density lattice in lockstep.
    let sampleOffset = budget > 40u ? saturate(rayOffset) : 0.5;
    let nearCount = split >= farDistance ? budget
                    : (split <= nearDistance ? 0u : (budget * 13u) / 20u);
    let nearStep = (split - nearDistance) / float(max(nearCount, 1u));
    let farStep = (farDistance - split) / float(max(budget - nearCount, 1u));
    let eyeRadius = brick.planetRadius + brick.eyeAltitude;
    // Change the contrast of existing light-ray samples, not their count or footprint.
    // Neutral and unknown codes keep the legacy optical depth (multiplication by 1 is exact).
    let shadowContrast = shadowStyle == kCyCloudShadowSoft ? 0.55
                         : (shadowStyle == kCyCloudShadowDefined ? 1.60 : 1.0);
    float transmittance = 1.0;
    float3 scatter = 0.0;
    for (uint i = 0u; i < budget; ++i)
    {
        let near = i < nearCount;
        float step = near ? nearStep : farStep;
        float distance = near ? nearDistance + (float(i) + sampleOffset) * step
                            : split + (float(i - nearCount) + sampleOffset) * step;
        if (budget > 40u && !capture && near)
        {
            // Spend the same game budget more densely toward the camera. Integrate with the
            // actual unequal step width, so moving samples does not change optical thickness.
            let inverse = 1.0 / float(nearCount);
            let a = float(i) * inverse;
            let b = float(i + 1u) * inverse;
            let u = a * (0.62 + 0.38 * a);
            let v = b * (0.62 + 0.38 * b);
            step = (v - u) * (split - nearDistance);
            distance = nearDistance + lerp(u, v, sampleOffset) * (split - nearDistance);
        }
        float3 point = direction * distance;
        let squaredDelta = (2.0 * eyeRadius * direction.y + distance) * distance;
        point.y = brick.eyeAltitude +
                  squaredDelta / (sqrt(eyeRadius * eyeRadius + squaredDelta) + eyeRadius);
        float density = brickDensity(source, point, brick)
                      * (1.0 - smoothstep(0.74, 1.0, distance / brick.radius));
        if (density < 1e-6)
            continue;
        // Render-only erosion for the high budget. The optical fringe uses world-space noise
        // (not screen pixels or current lattice origin), so it travels with the visible volume
        // rather than sliding with the camera. Leave the dense core and distant voxels alone.
        if (budget >= 64u && density < 0.012 && distance < 22000.0)
        {
            let detail = float3(point.x + eyeHorizontal.x, point.y, point.z + eyeHorizontal.y);
            let coarse = valueNoise(detail / 165.0);
            // Sub-step fringe detail aliases as bright speckle in the deep, oblique marches.
            // Band-limit that octave toward its mean, keeping the larger billows unchanged.
            let fineWeight = capture ? 1.0 - smoothstep(71.0, 214.0, step) : 0.0;
            let fine = fineWeight > 0.0 ? valueNoise(detail / 71.0 + 13.0) : 0.5;
            let roughness = 0.72 * coarse + 0.28 * lerp(0.5, fine, fineWeight);
            let fringe = (1.0 - smoothstep(0.002, 0.012, density))
                         * (1.0 - smoothstep(12000.0, 22000.0, distance));
            density *= 1.0 - 0.76 * fringe * (1.0 - smoothstep(0.15, 0.78, roughness));
        }
        // Midpoint samples approximate the optical depth toward the sun over a short and a
        // broad segment.
        float tau;
        if (capture)
        {
            let shortDensity = brickDensity(source, point + toSun * 55.0, brick)
                             + brickDensity(source, point + toSun * 165.0, brick);
            let farDensity = brickDensity(source, point + toSun * (220.0 + 0.25 * longShadowWidth), brick)
                           + brickDensity(source, point + toSun * (220.0 + 0.75 * longShadowWidth), brick);
            tau = shortDensity * 110.0 + farDensity * (0.5 * longShadowWidth);
        }
        else
        {
            tau = brickDensity(source, point + toSun * 110.0, brick) * 220.0
                + brickDensity(source, point + toSun * longShadowMidpoint, brick) * longShadowWidth;
        }
        let lightDepth = tau * shadowContrast;
        let sunVisibility = exp(-lightDepth);
        // Thin, sunlit columns get a modest forward boost. Apply it inside
        // the opacity integral so empty sky and occluded cores get no rim.
        let rim = forward * sunVisibility * transmittance;
        let octaves = cloudOctaves(lightDepth, phase, phase1, phase2);
        let powder = 1.0 - powderWeight * exp(-kCloudPowderDepth * density);
        let direct = (kCloudDirectScale + 0.12 * rim) * octaves * powder;
        // Sky light arrives from above: the base sees less of the dome than the crown. The
        // optical depth toward the sun stands in for the cloud overhead and shades it further.
        let height = (point.y - brick.bottom) * inverseDepth;
        let skyView = lerp(0.55, 1.0, smoothstep(0.0, 0.85, height));
        let diffuse = ambientRadiance * (1.30 * skyView * (0.55 + 0.45 * exp(-0.12 * lightDepth)));
        let lighting = diffuse + sunRadiance * direct;
        let stepTransmission = exp(-density * step);
        let aerialBlend = smoothstep(0.26, 1.0, distance * skyBlendScale) * 0.86;
        scatter += lerp(lighting, clear, aerialBlend) * (transmittance * (1.0 - stepTransmission));
        transmittance *= stepTransmission;
        if (transmittance < 0.005)
            break;
    }
    return clear * transmittance + scatter;
}

/// The interactive profile retains the original 40 view steps and two light taps.
public float3 cyMarchCloudBrick<S : ICyCloudBrickSource>(S source, float3 direction, float3 clear,
                                                        float3 toSun, float3 sunRadiance,
                                                        float3 ambientRadiance,
                                                        uint shadowStyle = kCyCloudShadowNeutral)
{
    return cyMarchCloudBrickWithBudget(source, direction, clear, toSun,
                                     sunRadiance, ambientRadiance, 40u, float2(0.0), 0.5,
                                     shadowStyle);
}
