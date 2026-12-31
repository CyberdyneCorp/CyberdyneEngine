// SPDX-License-Identifier: MIT
// What a water surface is drawn with: the push block and the parameters, for water.slang and
// water_body.slang. `sample::world::WorldPush` and `WaterParams` in water_surface.h, field for field.

/// `WorldPush` in world.slang, the same 128 bytes: the stage hands the water run the push block
/// every other run of the frame is drawn with.
struct WorldPush
{
    float4 row0;
    float4 row1;
    float4 row2;
    float4 row3;
    float4 light;
    float4 eye;
    float4 sun;
    float4 ambient;
};

/// The most wave trains the caustics sum. The stage keeps the ones that bend light the most.
static const uint kCausticTrains = 16;
static const uint kVisualRippleTrains = 48;

/// One element. Everything the surface needs that is not per vertex, as float4s so its layout is
/// the same on every target.
struct WaterParams
{
    /// Rows of the inverse of the frame's world-to-clip matrix: clip space back to world-relative.
    float4 inverse0;
    float4 inverse1;
    float4 inverse2;
    float4 inverse3;
    /// x, y: the target's size in pixels. z: how far, in pixels, a wave normal of slope one moves
    /// the refracted read. w: the same for the reflected read.
    float4 viewport;
    /// rgb: extinction per metre, absorption plus scattering. w: the depth, in metres, below which
    /// the shoreline foams; zero draws no shoreline foam.
    float4 extinction;
    /// rgb: the in-scattered colour a column returns as it becomes opaque, the single-scattering
    /// albedo times the body's scatter colour. w: the Fresnel reflectance at normal incidence.
    float4 inScatter;
    /// x: the water's mean level, world-relative metres. y: seconds, for the foam's breakup.
    /// z: caustic strength, zero for none. w: 1 - 1/n, how much a refracted ray bends per unit slope.
    float4 surface;
    /// x: wave trains. y: max caustic focus. z: opt-in detail. w: planar reflection roughness.
    float4 caustic;
    /// x: shallow transmission strength. yz: foam origin for camera-relative views.
    float4 opticalDetail;
    /// Scene-linear directional sky radiance in the frame exposure. Horizon.w enables the probe.
    float4 probeHorizon;
    float4 probeZenith;
    float4 probeGround;
    /// Per train: xy its direction of travel, z its wavenumber, w its amplitude.
    float4 trains[kCausticTrains];
    /// Per train, four to an element: its phase at this frame's time and at the world-relative
    /// origin, reduced on the processor so that no large number reaches the device.
    float4 phases[kCausticTrains / 4];
    /// The sea's visual detail spectrum: wavevector x/z, wrapped phase and amplitude in metres.
    float4 ripples[kVisualRippleTrains];
    float4 dive;
    /// The water mesh's resolution: x its innermost cell, y four over its quads per ring side,
    /// z the horizon grid's half-extent (zero: its waves never fade), w the detail strength.
    float4 mesh;
    /// x: the sea's significant height. y: its choppiness.
    float4 sea;
};
