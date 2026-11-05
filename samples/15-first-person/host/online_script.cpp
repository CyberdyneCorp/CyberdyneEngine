// SPDX-License-Identifier: MIT
// online_script.cpp — see online_script.h.

#include "online_script.h"

#include <cy/core/math/scalar.h>

#include <cmath>

namespace sample::fps {
namespace {

using cy::f32;
using cy::u32;
using cy::u64;
using cy::Vec3;

/// The first-person camera's default sensitivity (CyberdyneKit's `FirstPersonSettings`).
constexpr f32 kRadiansPerCount = 0.0022F;
constexpr f32 kMaxCounts = 60.0F;
/// Within this of the mark, the sights are on it.
constexpr f32 kOnAim = 0.02F;
/// Frames between two pulls, at least: the weapon's six-tick cooldown and then some.
constexpr u64 kPullEvery = 12;
/// The quarry's strafe: frames each way.
constexpr u64 kStrafeFrames = 70;

[[nodiscard]] f32 wrap(f32 angle) noexcept {
    constexpr f32 kPi = 3.14159265F;
    while (angle > kPi) {
        angle -= 2.0F * kPi;
    }
    while (angle < -kPi) {
        angle += 2.0F * kPi;
    }
    return angle;
}

}  // namespace

cy::Status OnlineScript::before_frame(u64 frame) noexcept {
    return role_ == Role::Hunter ? hunt(frame) : flee(frame);
}

cy::Status OnlineScript::hold(cy::input::Key key, bool down) noexcept {
    const auto slot = static_cast<u32>(key == cy::input::Key::A   ? 0
                                       : key == cy::input::Key::D ? 1
                                       : key == cy::input::Key::W ? 2
                                                                  : 3);
    if (keys_[slot] == down) {
        return cy::ok();
    }
    keys_[slot] = down;
    return host_->press_key(key, down);
}

cy::Status OnlineScript::hunt(u64 frame) noexcept {
    if (trigger_down_) {
        trigger_down_ = false;
        return host_->press_button(cy::input::MouseControl::Left, false);
    }
    DrawnPlayer players[kMaxRemotePlayers];
    const u32 seen = host_->drawn_players(players);
    const Vec3 eye = host_->eye().translation;
    const DrawnPlayer* mark = nullptr;
    f32 nearest = 1e9F;
    for (u32 index = 0; index < seen; ++index) {
        const f32 distance = cy::length(players[index].feet - eye);
        if (players[index].active && distance < nearest) {
            nearest = distance;
            mark = &players[index];
        }
    }
    if (mark == nullptr) {
        return cy::ok();
    }
    // The chest: a metre and a quarter above the feet.
    const Vec3 to = (mark->feet + Vec3{0.0F, 1.25F, 0.0F}) - eye;
    const f32 flat = std::sqrt((to.x * to.x) + (to.z * to.z));
    const f32 yaw_error = wrap(std::atan2(to.x, -to.z) - host_->look_yaw());
    const f32 pitch_error = std::atan2(to.y, flat) - host_->look_pitch();
    if (std::fabs(yaw_error) < kOnAim && std::fabs(pitch_error) < kOnAim &&
        frame % kPullEvery == 0) {
        trigger_down_ = true;
        ++pulls_;
        return host_->press_button(cy::input::MouseControl::Left, true);
    }
    // Mouse counts: +x turns right, and the pointer's +y is down, so looking up is −y.
    const f32 dx = cy::math::clamp(yaw_error / kRadiansPerCount, -kMaxCounts, kMaxCounts);
    const f32 dy = cy::math::clamp(-pitch_error / kRadiansPerCount, -kMaxCounts, kMaxCounts);
    return host_->move_pointer(std::round(dx), std::round(dy));
}

cy::Status OnlineScript::flee(u64 frame) noexcept {
    // Left for a while, then right, crossing the hunter's view; a hop now and then.
    const bool left = (frame / kStrafeFrames) % 2 == 0;
    if (cy::Status held = hold(cy::input::Key::A, left); !held) {
        return held;
    }
    if (cy::Status held = hold(cy::input::Key::D, !left); !held) {
        return held;
    }
    if (frame % 150 == 75) {
        return hold(cy::input::Key::Space, true);
    }
    if (frame % 150 == 80) {
        return hold(cy::input::Key::Space, false);
    }
    return cy::ok();
}

}  // namespace sample::fps
