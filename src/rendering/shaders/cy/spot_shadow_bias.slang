// SPDX-License-Identifier: MIT
// How far a lookup in a spot's shadow map is moved off the surface that asks.
//
// THE SURFACE IS NOT KNOWN FOR CERTAIN. Its plane comes from the position's derivatives, and beside
// a triangle's edge a device may give a pixel one that is not its own triangle's: some degrees off
// near a fold, any angle at an outline. The shading normal is no plane at all under a normal map, a smoothed corner or a
// blade of grass that takes the ground's. So the offset clears BOTH: it stands `reach` times the
// sine of each one's slope off each, and whichever of the two is the surface is not in its own
// shadow. Where they agree it is the offset of the one plane.
//
// It reads no binding and declares none, so a compute pass can ask it: `render.spot_shadow_bias`.
module spot_shadow_bias;

/// Closer together than this, the cosine of 60 degrees, the normal says which side of the plane is
/// outside. A plane that is a little wrong can seem to face from a light that grazes the surface,
/// and the light's own side would then be the inside.
static const float kCySpotShadowAgree = 0.5;
/// The squared sine under which the two are one: two degrees.
static const float kCySpotShadowSame = 1.0e-3;

float slopeSine(float3 plane, float3 towards)
{
    let cosine = dot(plane, towards);
    return sqrt(saturate(1.0 - cosine * cosine));
}

/// In units of `reach`, and never more than twice it. `plane` may point either way; `normal` is the
/// shading normal, on the side the light is on; `towards` the light's direction. All unit length.
public float3 cySpotShadowOffset(float3 plane, float3 normal, float3 towards, float reach)
{
    let agreement = dot(plane, normal);
    let side = abs(agreement) > kCySpotShadowAgree ? agreement : dot(plane, towards);
    let outward = side < 0.0 ? -plane : plane;
    let along = side < 0.0 ? -agreement : agreement;
    let offPlane = reach * slopeSine(plane, towards);
    let offNormal = reach * slopeSine(normal, towards);
    let apart = 1.0 - along * along;
    if (apart < kCySpotShadowSame)
    {
        return outward * max(offPlane, offNormal);
    }
    // The shortest vector that is `offPlane` off the one and `offNormal` off the other.
    let share = offPlane - along * offNormal;
    let rest = offNormal - along * offPlane;
    if (rest <= 0.0)
    {
        return outward * offPlane;
    }
    if (share <= 0.0)
    {
        return normal * offNormal;
    }
    return (outward * share + normal * rest) / apart;
}
