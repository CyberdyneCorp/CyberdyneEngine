// SPDX-License-Identifier: MIT
// See history.h. fog_march.slang holds the device's half, statement for statement.
#include <cy/rendering/fog/history.h>

#include <cy/core/math/scalar.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace cy::rendering::fog {
namespace {

/// What takes a position relative to this frame's camera to one relative to last frame's eye.
[[nodiscard]] Vec3 to_last_eye(const FogView& last, const FogView& now) noexcept {
    return now.world_offset - last.world_offset - last.eye;
}

[[nodiscard]] Vec4 word(Vec3 value, f32 w) noexcept {
    return Vec4{value.x, value.y, value.z, w};
}

/// How far a lamp's place may be off between two frames for being a camera's distance added back.
[[nodiscard]] f32 rounding_at(Vec3 eye) noexcept {
    return 0.002F + (length(eye) * 1.0e-6F);
}

[[nodiscard]] Vec3 place_of(const GpuLight& lamp) noexcept {
    const f32* at = lamp.position_relative_to_camera;
    return Vec3{at[0], at[1], at[2]};
}

[[nodiscard]] Vec3 axis_of(const GpuLight& lamp) noexcept {
    return Vec3{lamp.direction[0], lamp.direction[1], lamp.direction[2]};
}

/// The same light, as far as the fog can tell. Which tile its shadow has is the frame's business.
[[nodiscard]] bool same_lamp(const GpuLight& a, const GpuLight& b, f32 rounding) noexcept {
    const bool shining = a.kind == b.kind && a.range == b.range && a.intensity == b.intensity &&
                         a.color[0] == b.color[0] && a.color[1] == b.color[1] &&
                         a.color[2] == b.color[2];
    const bool shaped = axis_of(a) == axis_of(b) && a.spot_scale == b.spot_scale &&
                        a.spot_bias == b.spot_bias &&
                        (a.shadow_slot == kNoShadowSlot) == (b.shadow_slot == kNoShadowSlot);
    return shining && shaped && length(place_of(a) - place_of(b)) <= rounding;
}

/// The largest difference of a channel, as a share of the larger value.
[[nodiscard]] f32 share_changed(Vec3 before, Vec3 now) noexcept {
    f32 change = 0.0F;
    for (u32 axis = 0; axis < 3; ++axis) {
        const f32 larger = math::max(std::fabs(before[axis]), std::fabs(now[axis]));
        change = math::max(change, std::fabs(now[axis] - before[axis]) / math::max(larger, 1e-12F));
    }
    return change;
}

/// The same volume, wherever the wind has its mist.
[[nodiscard]] bool same_volume(const FogVolume& a, const FogVolume& b) noexcept {
    const bool placed =
        a.shape == b.shape && a.centre == b.centre && a.size == b.size && a.rotation == b.rotation;
    const bool filled = a.edge == b.edge && a.extinction == b.extinction && a.albedo == b.albedo &&
                        a.emission == b.emission && a.anisotropy == b.anisotropy;
    return placed && filled && a.noise.strength == b.noise.strength &&
           a.noise.scale == b.noise.scale;
}

/// The ball a volume fits in. Its scale is of world space, where volumes are.
[[nodiscard]] FogLampChange change_of(const FogVolume& volume, Vec3 eye) noexcept {
    FogLampChange change;
    change.relative = volume.centre - eye;
    const Vec3 size = volume.size;
    switch (volume.shape) {
        case FogVolumeShape::Box:
            change.reach = length(size);
            break;
        case FogVolumeShape::Sphere:
            change.reach = size.x;
            break;
        case FogVolumeShape::Cylinder:
        // About the base's centre, which the apex is a whole height above.
        case FogVolumeShape::Cone:
            change.reach = length(Vec3{size.x, size.y, 0.0F});
            break;
    }
    return change;
}

[[nodiscard]] FogLampChange change_of(const GpuLight& lamp, Vec3 eye) noexcept {
    FogLampChange change;
    change.relative = place_of(lamp) - eye;
    change.reach = lamp.range;
    if (lamp.kind != kGpuLightPoint && lamp.spot_scale > 0.0F) {
        change.axis = axis_of(lamp);
        change.cosine = -lamp.spot_bias / lamp.spot_scale;
    }
    return change;
}

}  // namespace

GpuLight* FogLampMemory::find(const GpuLight& lamp, usize from, f32 rounding) noexcept {
    const usize known = lamps_.size();
    for (usize step = 0; step < known; ++step) {
        Known& candidate = lamps_[(from + step) % known];
        if (!candidate.seen && same_lamp(candidate.lamp, lamp, rounding)) {
            candidate.seen = true;
            return &candidate.lamp;
        }
    }
    return nullptr;
}

Expected<u32, Error> FogLampMemory::take(Span<const GpuLight> lamps, Vec3 eye,
                                         Span<FogLampChange> changes) noexcept {
    u32 count = 0;
    const auto changed = [&](const GpuLight& lamp) {
        if (count < changes.size()) {
            changes[count] = change_of(lamp, eye);
        }
        ++count;
    };
    next_.clear();
    for (const GpuLight& relative : lamps) {
        if (!fog_takes_light(relative.kind)) {
            continue;
        }
        GpuLight now = relative;
        const Vec3 place = place_of(relative) + eye;
        for (u32 axis = 0; axis < 3; ++axis) {
            now.position_relative_to_camera[axis] = place[axis];
        }
        // From its own place in the list on: with nothing added or taken away it is the first
        // asked.
        const GpuLight* before = find(now, next_.size(), rounding_at(eye));
        if (before == nullptr) {
            changed(now);
        }
        if (Status kept = next_.push_back(Known{before != nullptr ? *before : now}); !kept) {
            return make_unexpected(kept.error());
        }
    }
    for (const Known& gone : lamps_.span()) {
        if (!gone.seen) {
            changed(gone.lamp);
        }
    }
    std::swap(lamps_, next_);
    return count;
}

f32 fog_surroundings_change(const FogSurroundings& before, const FogSurroundings& now) noexcept {
    const HeightFog& was = before.height;
    const HeightFog& is = now.height;
    const bool another = before.shadowed != now.shadowed || before.indirect != now.indirect ||
                         was.noise.strength != is.noise.strength ||
                         was.noise.scale != is.noise.scale ||
                         fog_history_thicker(is.extinction, was.extinction) <= 0.0F;
    if (another) {
        return 1.0F;
    }
    f32 change = share_changed(before.sun_illuminance, now.sun_illuminance);
    if (now.sun_illuminance != Vec3{}) {
        change = math::max(change, 2.0F * length(now.to_sun - before.to_sun));
    }
    change = math::max(change, share_changed(before.ambient_radiance, now.ambient_radiance));
    change = math::max(change, share_changed(was.albedo, is.albedo));
    return math::saturate(math::max(change, std::fabs(is.anisotropy - was.anisotropy)));
}

f32 fog_surroundings_frames(f32 change) noexcept {
    const f32 frames = (0.5F * kFogHistoryLag) / math::max(change, 1.0e-6F);
    return frames < kFogHistoryFewest ? 0.0F : math::min(frames, kFogHistoryFrames);
}

u32 FogVolumeMemory::take(const FogMedium& medium, Vec3 eye, Span<FogLampChange> changes) noexcept {
    u32 count = 0;
    const auto changed = [&](const FogVolume& volume) {
        if (count < changes.size()) {
            changes[count] = change_of(volume, eye);
        }
        ++count;
    };
    bool seen[kMaxFogVolumes] = {};
    const u32 volumes = math::min(medium.volume_count, kMaxFogVolumes);
    for (u32 index = 0; index < volumes; ++index) {
        const FogVolume& now = medium.volumes[index];
        u32 match = 0;
        while (match < count_ && (seen[match] || !same_volume(volumes_[match], now))) {
            ++match;
        }
        if (match < count_) {
            seen[match] = true;
        } else {
            changed(now);
        }
    }
    for (u32 index = 0; index < count_; ++index) {
        if (!seen[index]) {
            changed(volumes_[index]);
        }
    }
    std::copy_n(medium.volumes, volumes, volumes_);
    count_ = volumes;
    return count;
}

bool fog_lamp_changed(Span<const FogLampChange> changes, Vec3 relative, f32 across) noexcept {
    return std::ranges::any_of(changes, [&](const FogLampChange& change) {
        const Vec3 away = relative - change.relative;
        const f32 distance = length(away);
        return distance <= change.reach + across &&
               dot(away, change.axis) >= (distance * change.cosine) - across;
    });
}

Vec3 fog_probe_of(Vec3 source, f32 extinction) noexcept {
    return Vec3{source.x + (0.5F * source.y), source.z + (0.5F * source.y), extinction};
}

f32 fog_history_change(Vec3 now, Vec3 before) noexcept {
    f32 change = 0.0F;
    for (u32 axis = 0; axis < 2; ++axis) {
        change = math::max(change, std::fabs(now[axis] - before[axis]) /
                                       math::max(math::max(now[axis], before[axis]), 1.0e-12F));
    }
    return change;
}

f32 fog_history_thicker(f32 now, f32 before) noexcept {
    if (std::fabs(now - before) <= kFogHistoryTolerance * math::max(now, before)) {
        return 1.0F;
    }
    const f32 ratio = now / math::max(before, 1.0e-12F);
    return ratio >= 0.25F && ratio <= 4.0F ? ratio : 0.0F;
}

f32 fog_history_frames(f32 change, bool still) noexcept {
    if (change <= kFogHistoryTolerance) {
        return still ? kFogHistoryFrames : kFogHistoryMovingFrames;
    }
    return math::clamp(kFogHistoryLag / change, 1.0F, kFogHistoryMovingFrames);
}

FogHistoryStep fog_history_step(FogHistoryStep kept, f32 sample, f32 probe, f32 change, bool still,
                                f32 most) noexcept {
    const f32 gone = math::saturate((change - (0.5F * kFogHistoryLag)) / (2.0F * kFogHistoryLag));
    const f32 frames = math::min(fog_history_frames(change, still), most);
    const f32 held = math::min(kept.count, frames - 1.0F) * (1.0F - gone);
    const f32 blended = math::lerp(kept.value, sample, 1.0F / (held + 1.0F));
    return FogHistoryStep{math::lerp(blended, probe, gone), held + 1.0F};
}

bool fog_history_coordinate(const FogHistoryView& history, const FroxelVolume& volume,
                            const FogView& now, Vec3 relative_position, Vec3& coordinate) noexcept {
    const FogView& last = history.view;
    const Vec3 offset = relative_position + to_last_eye(last, now);
    const f32 depth = dot(offset, last.forward);
    if (depth <= history.near_plane || depth >= history.far_plane) {
        return false;
    }
    const Vec2 uv{((dot(offset, last.right) / (depth * last.tan_half_fov_x)) * 0.5F) + 0.5F,
                  ((dot(offset, last.up) / (depth * last.tan_half_fov_y)) * 0.5F) + 0.5F};
    if (uv.x < 0.0F || uv.x > 1.0F || uv.y < 0.0F || uv.y > 1.0F) {
        return false;
    }
    const f32 span = math::max(history.far_plane - history.near_plane, 1e-6F);
    const f32 along = std::pow((depth - history.near_plane) / span,
                               1.0F / math::max(volume.depth_exponent, 1.0F));
    const Vec3 size{static_cast<f32>(volume.width), static_cast<f32>(volume.height),
                    static_cast<f32>(volume.depth)};
    const Vec3 at{uv.x * size.x, uv.y * size.y, along * size.z};
    for (u32 axis = 0; axis < 3; ++axis) {
        coordinate[axis] = math::clamp(at[axis] - 0.5F, 0.0F, size[axis] - 1.0F);
    }
    return true;
}

void pack_fog_history(const FogHistoryView& history, const FogView& now, Vec3 offset,
                      Span<const FogLampChange> changes, FogConstants& constants) noexcept {
    const FogView& last = history.view;
    Vec4* words = constants.words + kFogHistoryBase;
    words[0] = word(last.forward, history.kept ? 1.0F : 0.0F);
    words[1] = word(last.right, last.tan_half_fov_x);
    words[2] = word(last.up, last.tan_half_fov_y);
    words[3] = word(to_last_eye(last, now), history.still ? 1.0F : 0.0F);
    const u32 count = math::min(static_cast<u32>(changes.size()), kMaxFogLampChanges);
    words[4] = word(offset, static_cast<f32>(count));
    words[5] = Vec4{history.near_plane, history.far_plane, history.frames, 0.0F};
    for (u32 index = 0; index < count; ++index) {
        Vec4* change = words + kFogHistoryHeaderWords + (static_cast<usize>(index) * 2U);
        change[0] = word(changes[index].relative, changes[index].reach);
        change[1] = word(changes[index].axis, changes[index].cosine);
    }
}

}  // namespace cy::rendering::fog
