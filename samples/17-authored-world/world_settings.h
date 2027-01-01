// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_SETTINGS_H
#define CY_SAMPLE_AUTHORED_WORLD_SETTINGS_H
// The settings file of a packaged world: the play host's, and how its picture is upscaled.

#include <array>
#include <iterator>

#include "ship_settings.h"

namespace sample::authored {

inline constexpr auto kWorldSettings = [] {
    using cy::ship::Setting;
    using cy::ship::SettingKind;
    constexpr cy::usize kShared = std::size(cy::play::kShipSettings);
    std::array<Setting, kShared + 2U> all{};
    for (cy::usize index = 0; index < kShared; ++index) {
        all[index] = cy::play::kShipSettings[index];
    }
    all[kShared] = {
        "render_scale",
        "auto",
        SettingKind::Percent,
        "--render-scale",
        nullptr,
        "How much of each side of the picture is drawn before it is upscaled, in percent: "
        "50 is the fastest, 100 is all of it, auto is what the game's makers chose.",
        50U};
    all[kShared + 1U] = {
        "sharpness",   "auto",  SettingKind::Percent,
        "--sharpness", nullptr, "How much an upscaled picture is sharpened, 0 to 100, or auto."};
    return all;
}();

/// The launch of a packaged world.
[[nodiscard]] inline cy::ship::LaunchSpec world_ship_spec() noexcept {
    cy::ship::LaunchSpec spec = cy::play::ship_spec("world", "CyberdyneWorld");
    spec.settings = kWorldSettings.data();
    spec.setting_count = kWorldSettings.size();
    return spec;
}

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_SETTINGS_H
