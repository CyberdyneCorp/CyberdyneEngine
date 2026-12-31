// SPDX-License-Identifier: MIT
#pragma once
// The wind of an authored world, one for everything that it moves: painted plants, grass, mist,
// clouds, wind-driven materials, lakes, and the ocean where the world says what its wind is.
//
// One component, `Wind`, read from the world every frame. A world has one: the first shown is it,
// so a game changes the weather by hiding one and showing another.
//
// Its fields:
//
//   - `enabled`
//   - `direction_degrees`: where it blows to; 0 is along +x and 90 along +z, as an `Ocean` has it
//   - `speed_mps`: 0 to 50; at zero nothing moves
//   - `gustiness`: 0 to 1, how much of the speed comes and goes
//
// A world without one has `kWorldWind`, as every world had, and draws the same bytes.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/scene/serialization/worldfile.h>

namespace cy::sample::editor_window {

/// Metres a second. The wind of the third-person sample's hillside, at rest between gusts.
inline constexpr Vec3 kWorldWind{2.6F, 0.0F, 1.5F};
/// What wind-driven materials have in its place: `WindFieldPreview::kPreviewWind`.
inline constexpr Vec3 kMaterialWind{10.0F, 0.0F, 0.0F};

struct AuthoredWindSettings {
    /// Whether the world says what its wind is.
    bool authored = false;
    Vec3 velocity = kWorldWind;
    f32 gustiness = 0.0F;
    /// The same velocity as it was set, for what is set the same way.
    f32 speed_mps = 0.0F;
    f32 direction_degrees = 0.0F;

    friend bool operator==(const AuthoredWindSettings&, const AuthoredWindSettings&) = default;
};

[[nodiscard]] AuthoredWindSettings read_wind(const scene::serialization::World& world);

/// How much faster or slower than its mean a wind of full gustiness blows, -1 to 1, at a moment.
[[nodiscard]] f32 wind_gust(f64 seconds) noexcept;

/// The wind from frame to frame.
///
/// What is carried by a wind is carried by all the wind there has been and not by the last one, and
/// a new wind takes hold over a few seconds, so nothing jumps when it changes. Where a wind has not
/// changed since the first frame, all of it depends on the frame's time alone: a picture of one
/// moment is the same picture whatever was drawn before it.
class WorldWind {
public:
    /// `seconds` is the time of the frame. Where that stands still or goes back, the wind is at
    /// once what the settings say.
    void step(const AuthoredWindSettings& settings, f64 seconds) noexcept;

    /// Metres a second now, gusts and all.
    [[nodiscard]] Vec3 now() const noexcept { return now_; }
    [[nodiscard]] Vec3 before() const noexcept { return before_; }
    /// The wind without its gusts.
    [[nodiscard]] Vec3 steady() const noexcept { return steady_; }
    /// The one that materials read, without gusts. It eases as the other does, also from and to the
    /// one of a world that does not say what its wind is.
    [[nodiscard]] Vec3 for_materials() const noexcept { return material_; }
    [[nodiscard]] const AuthoredWindSettings& settings() const noexcept { return settings_; }

    /// Whether a new wind has yet to come up.
    [[nodiscard]] bool easing() const noexcept { return easing_; }
    /// Whether this world has only ever had the wind every world has, since the time last went
    /// back.
    [[nodiscard]] bool usual() const noexcept { return !authored_once_; }
    /// How far something carried at `share` of the wind's speed has gone, metres, less whole
    /// `period`s.
    [[nodiscard]] Vec3 carried(f32 share, f64 period) const noexcept;
    /// The one wind that would have taken a cloud that blows at `layer` in the usual wind to where
    /// it is by now. Up there it blows less strongly the more the wind below does.
    [[nodiscard]] Vec3 aloft(Vec3 layer) const noexcept;

private:
    struct Way {
        f64 x = 0.0;
        f64 z = 0.0;
    };
    /// Since when the wind has not changed, and how far had been gone by then.
    struct Since {
        f64 seconds = 0.0;
        Way way;
        Way high;
    };
    void settle(const Since& since) noexcept;
    void blow(f64 seconds) noexcept;
    void ease(f64 seconds) noexcept;

    AuthoredWindSettings settings_;
    bool stepped_ = false;
    bool authored_once_ = false;
    f64 seconds_ = 0.0;
    Since since_;
    bool easing_ = false;
    Vec3 steady_ = kWorldWind;
    Vec3 material_ = kMaterialWind;
    f32 gustiness_ = 0.0F;
    Vec3 now_ = kWorldWind;
    Vec3 before_ = kWorldWind;
    /// How far things have been carried near the ground, metres, and at the clouds, in metres for
    /// each metre a second they blow at in the usual wind.
    Way way_;
    Way high_;
};

}  // namespace cy::sample::editor_window
