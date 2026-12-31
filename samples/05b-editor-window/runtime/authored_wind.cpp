// SPDX-License-Identifier: MIT
// See authored_wind.h.

#include "authored_wind.h"

#include <cy/core/math/scalar.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace ser = cy::scene::serialization;
using ser::ComponentReader;

constexpr std::string_view kType = "Wind";
/// `cy-editor-services`' `ENGINE_FIELDS` has the same.
constexpr f32 kStrongest = 50.0F;
constexpr f64 kTurn = 2.0 * std::numbers::pi;
/// How long a new wind takes to come most of the way.
constexpr f64 kEaseSeconds = 1.5;
/// Metres a second from the wind it eases towards, at which it is there.
constexpr f32 kArrived = 0.01F;

/// The waves a gust is made of: their share and their period in seconds. The shares come to one,
/// and the periods share no short multiple.
struct GustWave {
    f64 share;
    f64 period;
    f64 phase;
};
constexpr GustWave kGusts[] = {{0.45, 11.3, 0.9}, {0.35, 6.7, 2.6}, {0.2, 3.1, 4.4}};

[[nodiscard]] f32 number(const ComponentReader& from, std::string_view name, f32 fallback, f32 low,
                         f32 high) noexcept {
    const f32 value = from.real(name, fallback);
    return std::isfinite(value) ? math::clamp(value, low, high) : fallback;
}

/// The integral of `wind_gust` from zero.
[[nodiscard]] f64 gusts_until(f64 seconds) noexcept {
    f64 sum = 0.0;
    for (const GustWave& wave : kGusts) {
        const f64 rate = kTurn / wave.period;
        sum += wave.share / rate * (std::cos(wave.phase) - std::cos((rate * seconds) + wave.phase));
    }
    return sum;
}

/// The wind that `settings` have for materials.
[[nodiscard]] Vec3 material_wind(const AuthoredWindSettings& settings) noexcept {
    return settings.authored ? settings.velocity : kMaterialWind;
}

/// The strength of the wind at the clouds, of what it is in the usual one, and its direction.
[[nodiscard]] Vec3 high_wind(Vec3 ground) noexcept {
    const f32 speed = length(ground);
    if (!(speed > 0.0F)) {
        return Vec3{};
    }
    return ground * (std::sqrt(speed / length(kWorldWind)) / speed);
}

}  // namespace

AuthoredWindSettings read_wind(const ser::World& world) {
    AuthoredWindSettings out;
    for (const ser::WorldNode& node : world.nodes()) {
        const ComponentReader from(world, node, kType);
        if (!node.shown() || !from.present()) {
            continue;
        }
        if (!from.flag("enabled", true)) {
            break;
        }
        const f32 speed = number(from, "speed_mps", 3.0F, 0.0F, kStrongest);
        const f32 degrees = number(from, "direction_degrees", 30.0F, -3600.0F, 3600.0F);
        const f32 heading = math::radians(degrees);
        out.velocity = Vec3{std::cos(heading) * speed, 0.0F, std::sin(heading) * speed};
        out.gustiness = number(from, "gustiness", 0.0F, 0.0F, 1.0F);
        out.speed_mps = speed;
        out.direction_degrees = degrees;
        out.authored = true;
        break;
    }
    return out;
}

f32 wind_gust(f64 seconds) noexcept {
    f64 sum = 0.0;
    for (const GustWave& wave : kGusts) {
        sum += wave.share * std::sin((kTurn / wave.period * seconds) + wave.phase);
    }
    return static_cast<f32>(sum);
}

void WorldWind::step(const AuthoredWindSettings& settings, f64 seconds) noexcept {
    const bool first = !stepped_;
    const bool changed = !(settings == settings_);
    before_ = now_;
    settings_ = settings;
    authored_once_ = authored_once_ || settings.authored;
    if (first || seconds < seconds_) {
        // Another moment and not the next one: the wind has always been this one.
        authored_once_ = settings.authored;
        settle({0.0, {}, {}});
    } else if (changed && seconds == seconds_) {
        settle({seconds, way_, high_});
    } else if (changed) {
        easing_ = true;
    }
    if (easing_) {
        ease(seconds);
    } else {
        blow(seconds);
    }
    if (first) {
        before_ = now_;
    }
    seconds_ = seconds;
    stepped_ = true;
}

void WorldWind::settle(const Since& since) noexcept {
    since_ = since;
    steady_ = settings_.velocity;
    material_ = material_wind(settings_);
    gustiness_ = settings_.gustiness;
    easing_ = false;
}

void WorldWind::blow(f64 seconds) noexcept {
    const f64 passed = seconds - since_.seconds;
    const f64 blown = passed + (static_cast<f64>(gustiness_) *
                                (gusts_until(seconds) - gusts_until(since_.seconds)));
    const auto gone = [](Way from, Vec3 wind, f64 time) {
        return Way{from.x + (static_cast<f64>(wind.x) * time),
                   from.z + (static_cast<f64>(wind.z) * time)};
    };
    way_ = gone(since_.way, steady_, blown);
    high_ = gone(since_.high, high_wind(steady_), passed);
    now_ = gustiness_ > 0.0F ? steady_ * (1.0F + (gustiness_ * wind_gust(seconds))) : steady_;
}

void WorldWind::ease(f64 seconds) noexcept {
    const f64 passed = seconds - seconds_;
    const auto come = static_cast<f32>(1.0 - std::exp(-passed / kEaseSeconds));
    const Vec3 was_high = high_wind(steady_);
    steady_ = lerp(steady_, settings_.velocity, come);
    material_ = lerp(material_, material_wind(settings_), come);
    gustiness_ += (settings_.gustiness - gustiness_) * come;
    now_ = steady_ * (1.0F + (gustiness_ * wind_gust(seconds)));
    // Between two frames it is the mean of what it was in each.
    const auto gone = [passed](Way from, Vec3 one, Vec3 other) {
        return Way{from.x + (static_cast<f64>(one.x + other.x) * 0.5 * passed),
                   from.z + (static_cast<f64>(one.z + other.z) * 0.5 * passed)};
    };
    way_ = gone(way_, before_, now_);
    high_ = gone(high_, was_high, high_wind(steady_));
    // Each may be the only one that is on its way, and settling puts all of them where they go.
    const f32 off = std::max({length(settings_.velocity - steady_),
                              length(material_wind(settings_) - material_),
                              std::abs(settings_.gustiness - gustiness_) * length(steady_)});
    if (off < kArrived) {
        settle({seconds, way_, high_});
    }
}

Vec3 WorldWind::carried(f32 share, f64 period) const noexcept {
    const auto along = [&](f64 way) {
        return static_cast<f32>(std::fmod(way * static_cast<f64>(share), period));
    };
    return Vec3{along(way_.x), 0.0F, along(way_.z)};
}

Vec3 WorldWind::aloft(Vec3 layer) const noexcept {
    if (usual() || seconds_ == 0.0) {
        return layer;
    }
    // Turned as the wind below was turned, and as much stronger.
    const Vec3 usual_way = kWorldWind * (1.0F / length(kWorldWind));
    const auto x = static_cast<f32>(high_.x / seconds_);
    const auto z = static_cast<f32>(high_.z / seconds_);
    const f32 along = (x * usual_way.x) + (z * usual_way.z);
    const f32 across = (z * usual_way.x) - (x * usual_way.z);
    return Vec3{(layer.x * along) - (layer.z * across), 0.0F,
                (layer.z * along) + (layer.x * across)};
}

}  // namespace cy::sample::editor_window
