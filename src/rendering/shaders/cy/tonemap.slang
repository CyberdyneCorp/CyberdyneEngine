// Tonemapping. Part of the engine's Slang standard library (`shader-system`).

module tonemap;

import cy.color;

/// Reinhard, extended with a white point. Cheap, and the reference the others are compared against.
public float3 tonemapReinhard(float3 linear, float whitePoint)
{
    let numerator = linear * (1.0 + (linear / (whitePoint * whitePoint)));
    return numerator / (1.0 + linear);
}

/// The ACES filmic approximation (Narkowicz). One polynomial, no matrices: it is the curve, not the
/// full ACES pipeline, and it is named as such so nobody mistakes it for a colour-managed path.
public float3 tonemapAcesApproximate(float3 linear)
{
    let a = 2.51;
    let b = 0.03;
    let c = 2.43;
    let d = 0.59;
    let e = 0.14;
    return saturate((linear * (a * linear + b)) / (linear * (c * linear + d) + e));
}

/// Exposure in stops, applied before any curve. Separated so the curve is a choice and the exposure
/// is not.
public float3 applyExposure(float3 linear, float exposureStops)
{
    return linear * exp2(exposureStops);
}

/// A pixel's own threshold in [0, 1), the same in every frame: neighbours are far apart, so that any
/// few of them together hold every shade between two (interleaved gradient noise).
public float ditherThreshold(float2 pixel)
{
    return frac(52.9829189 * frac(dot(floor(pixel), float2(0.06711056, 0.00583715))));
}

/// Moved by up to half a step of an eight-bit sRGB target either way, before the target rounds it.
/// A picture as smooth as fog in a dark sky takes tens of rows to go from one step to the next, and
/// undithered each step is a line across it.
public float3 ditherForSrgb8(float3 colour, float2 pixel, float amount)
{
    const float3 encoded = linearToSrgb(saturate(colour));
    return srgbToLinear(saturate(encoded + ((ditherThreshold(pixel) - 0.5) * (amount / 255.0))));
}
