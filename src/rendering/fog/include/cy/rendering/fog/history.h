// SPDX-License-Identifier: MIT
#pragma once
// What a froxel keeps from the frames before it. `rendering-post-processing` — "Volumetric fog":
// "Temporal reprojection SHALL use the framework in `temporal-rendering` rather than a fog-specific
// history, so the low-resolution volume converges without visible noise."
//
// ================================================================================================
// WHAT IS KEPT, AND WHY IT CONVERGES
// ================================================================================================
//
// A froxel's own source and extinction, before the integral: the integral is of one eye's rays, the
// medium and its light are of the world. Each frame samples the froxel at another of
// `volume_jitter`'s places and averages it in, so what is kept tends to the froxel's MEAN, where
// one sample at its middle finds a narrow cone or misses it.
//
// ================================================================================================
// WHAT TELLS THAT IT NO LONGER HOLDS
// ================================================================================================
//
// The framework says when the picture was cut, resized or taken with another projection, and then
// nothing is kept. It cannot say that a lamp moved or that a gate swung through its light, and a
// froxel volume has no motion vectors to say it either. So each froxel takes a second sample,
// always at its middle: between two frames of one world that one is the same number, and where it
// is not, what is kept is wrong by about as much. `fog_history_step` is how much of it goes.
//
// With a camera that moves, the middles are in other places than they were, and a cone narrower
// than a froxel is in one of them and not in the other without anything having changed. So where
// the probe is not what lies between last frame's, the light is looked at once more, in the place
// where the nearest of those was taken. The march for a moving camera is compiled apart from the
// one for a still camera, which has none of that to do (`fog_march.slang`).
//
// That is enough for what stands in a light's way. For the lamps themselves it is not: beside one,
// a froxel's mean is made of the few samples that came near it, which its middle knows little of.
// But the frame does know its lamps, so one that is not as it was takes the history of everything
// it reaches with it (`FogLampMemory`), and so does a volume that is not as it was, whose edge may
// pass through a froxel and miss its middle (`FogVolumeMemory`).
//
// Nor is it enough for a change of the light that all of the fog is in. The sun that goes out takes
// its light from the middle of every froxel that saw it, and leaves it in those whose middle was in
// the shade and a corner was not. So such a change says itself how long any froxel may be averaged
// over, and a sudden one ends the whole history (`fog_surroundings_change`).
//
// Every froxel of the volume is filled, those behind a wall too, so nothing is ever DISOCCLUDED:
// what comes out from behind an object was being kept there. A froxel that was out of last frame's
// volume has nothing kept.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/fog/volume.h>
#include <cy/rendering/lighting/lights.h>

namespace cy::rendering::fog {

/// How many frames the mean is taken over at most, where nothing changes and the camera stands
/// still: `volume_jitter`'s sixteen places many times over, so that which of them came last is not
/// seen.
inline constexpr f32 kFogHistoryFrames = 256.0F;
/// And with a camera that moves, whose mean is read from between froxels and softened a little by
/// it every frame, or a froxel that changes. Longer is softer and further behind; shorter, and the
/// samples are seen to come and go when the camera stops.
inline constexpr f32 kFogHistoryMovingFrames = 10.0F;
/// The change of the probe between two frames, as a share of the larger of the two, that is taken
/// for the rounding of what is stored.
inline constexpr f32 kFogHistoryTolerance = 0.0015F;
/// How far behind a froxel that keeps changing may be, as a share of itself: one that changes by a
/// hundredth a frame is averaged over six frames. A change of half of this is where the probe
/// begins to stand in for the mean, and of two and a half times it, where nothing is left of the
/// mean.
inline constexpr f32 kFogHistoryLag = 0.06F;
/// The fewest frames a mean is worth taking over when all of the fog changes.
inline constexpr f32 kFogHistoryFewest = 6.0F;
/// How many times brighter than any probe about it the mean read by a moving camera may be, but for
/// beside a lamp, where the light is narrower than what the probes are of.
inline constexpr f32 kFogHistoryCeiling = 2.0F;

/// A sample as it is compared: two mixtures of the source's channels, so that a lamp that changes
/// its colour and not its strength is seen, and the extinction.
[[nodiscard]] Vec3 fog_probe_of(Vec3 source, f32 extinction) noexcept;

/// How far the light at a place is from what it was there, two probes of ONE place: a share of the
/// larger, 0 to 1. Of the source alone; `fog_history_thicker` is asked first.
[[nodiscard]] f32 fog_history_change(Vec3 now, Vec3 before) noexcept;

/// How many times as dense as it was the medium is at the probe. Mist that drifts by changes a
/// froxel all over alike, so what is kept of it is multiplied by this and goes on being of use: one
/// where the change is within the rounding, and zero, the end of the history, where it is more than
/// fourfold and another medium altogether.
[[nodiscard]] f32 fog_history_thicker(f32 now, f32 before) noexcept;

/// How many frames a froxel that changed by that much is averaged over.
[[nodiscard]] f32 fog_history_frames(f32 change, bool still) noexcept;

/// A froxel's mean, of its source or of its extinction, with this frame's sample in it.
struct FogHistoryStep {
    f32 value = 0.0F;
    /// Frames the mean now holds.
    f32 count = 0.0F;
};
[[nodiscard]] FogHistoryStep fog_history_step(FogHistoryStep kept, f32 sample, f32 probe,
                                              f32 change, bool still,
                                              f32 most = kFogHistoryFrames) noexcept;

/// What all of the fog is in alike.
struct FogSurroundings {
    Vec3 to_sun{0.0F, 1.0F, 0.0F};
    Vec3 sun_illuminance{0.0F, 0.0F, 0.0F};
    Vec3 ambient_radiance{0.0F, 0.0F, 0.0F};
    /// Whether the sun has a shadow map.
    bool shadowed = false;
    /// Whether a grid of the radiance cache's light is there in the ambient's place. How that light
    /// changes is seen froxel by froxel, and is none of this.
    bool indirect = false;
    HeightFog height{};
};

/// How much of itself what the fog scatters may have changed by between two frames: 0 to 1. A sun
/// that turned counts twice its angle, for what its shafts are then off by. Of the height
/// fog's density only a change past what `fog_history_thicker` follows counts, for a froxel that
/// has thickened all over is known by its middle. Banks of another size or depth are another fog.
[[nodiscard]] f32 fog_surroundings_change(const FogSurroundings& before,
                                          const FogSurroundings& now) noexcept;

/// How many frames any froxel may be averaged over after such a change, so that it is no further
/// behind than a quarter of `kFogHistoryLag`: the mean of a steady change is half its length late,
/// and this one is seen all over the picture. Zero, the end of the whole history, where that is
/// under `kFogHistoryFewest`: so few single samples are a coarser picture than a frame alone is.
[[nodiscard]] f32 fog_surroundings_frames(f32 change) noexcept;

/// A lamp that is not as it was: where it stands or stood, and what it lit from there. Or a volume
/// of fog, as the ball it fits in.
struct FogLampChange {
    Vec3 relative{0.0F, 0.0F, 0.0F};
    f32 reach = 0.0F;
    Vec3 axis{0.0F, -1.0F, 0.0F};
    /// Of the angle from the axis to the cone's edge. Minus one, a point light's, is everywhere.
    f32 cosine = -1.0F;
};

/// The lamps the last frames were lit by, in the world.
///
/// THE LAMPS ARE TOLD APART BY WHAT THEY SAY, not by their place in the list, which changes with
/// what the camera sees; and one that is where it was to within the rounding of a moving camera is
/// remembered as it was FIRST seen, so that creeping by less than that a frame is still seen.
class FogLampMemory {
public:
    void forget() noexcept { lamps_.clear(); }
    /// This frame's lamps, relative to an eye at `eye` in the world. Writes to `changes` those that
    /// came, went, moved or changed, as they were and as they are, and answers how many there are,
    /// which may be more than `changes` holds.
    [[nodiscard]] Expected<u32, Error> take(Span<const GpuLight> lamps, Vec3 eye,
                                            Span<FogLampChange> changes) noexcept;

private:
    struct Known {
        GpuLight lamp;
        bool seen = false;
    };
    /// The one of the last frame's not yet found that `lamp` is, or null.
    [[nodiscard]] GpuLight* find(const GpuLight& lamp, usize from, f32 rounding) noexcept;

    Array<Known> lamps_;
    Array<Known> next_;
};

/// The volumes of fog the last frame had, in the world.
class FogVolumeMemory {
public:
    void forget() noexcept { count_ = 0; }
    /// As `FogLampMemory::take`, of a medium's volumes. A volume whose mist drifted is as it was.
    [[nodiscard]] u32 take(const FogMedium& medium, Vec3 eye, Span<FogLampChange> changes) noexcept;

private:
    FogVolume volumes_[kMaxFogVolumes] = {};
    u32 count_ = 0;
};

/// Whether one of `changes` shines, or shone, within `across` metres of a point.
[[nodiscard]] bool fog_lamp_changed(Span<const FogLampChange> changes, Vec3 relative,
                                    f32 across) noexcept;

/// Last frame's volume as this frame reads it.
struct FogHistoryView {
    /// Whether there is one at all.
    bool kept = false;
    /// Whether it is of the same view, and each froxel its own.
    bool still = false;
    /// The most frames that any froxel's mean may be taken over: `fog_surroundings_frames`.
    f32 frames = kFogHistoryFrames;
    FogView view{};
    f32 near_plane = 0.0F;
    f32 far_plane = 1.0F;
};

/// Where a point of this frame's relative space is in last frame's volume, in froxels, a froxel's
/// own values at its whole number. False where it is outside it.
[[nodiscard]] bool fog_history_coordinate(const FogHistoryView& history, const FroxelVolume& volume,
                                          const FogView& now, Vec3 relative_position,
                                          Vec3& coordinate) noexcept;

/// The history's words of the constant block. `offset` is this frame's place in the froxel, and
/// `changes` are at most `kMaxFogLampChanges`.
void pack_fog_history(const FogHistoryView& history, const FogView& now, Vec3 offset,
                      Span<const FogLampChange> changes, FogConstants& constants) noexcept;

}  // namespace cy::rendering::fog
