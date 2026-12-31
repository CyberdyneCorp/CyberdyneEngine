// SPDX-License-Identifier: MIT
#pragma once
// Water whose wind changes. The waves a wind raises cannot be turned or lengthened where they run:
// far from the world's middle a degree is many wavelengths. So the sea that was goes down while the
// one that will be comes up, over a few seconds, and the small ripples change one by one.

#include "../../10-world/water_surface.h"
#include "authored_wind.h"

#include <cy/core/base/types.h>
#include <cy/water/ocean.h>

namespace cy::sample::editor_window {

/// Give a sea the wind over it: how strong, and where to. A sea is not still under a wind of
/// nothing, only as good as.
void blow_over(const AuthoredWindSettings& wind, water::OceanParams& sea) noexcept;

/// Which two seas there are, and how far from the first to the second.
class SeaChange {
public:
    /// Another sea asked for while one is on its way waits until that has come. At once where the
    /// time stands still or goes back, for the first sea of all, and where the wind is the sea's
    /// `own` and not the world's: that is an edit of the sea.
    void step(const water::OceanParams& wanted, f64 seconds, bool own = false) noexcept;

    [[nodiscard]] const water::OceanParams& from() const noexcept { return from_; }
    [[nodiscard]] const water::OceanParams& to() const noexcept { return to_; }
    /// 0 to 1; one where the sea does not change.
    [[nodiscard]] f32 share() const noexcept { return share_; }
    [[nodiscard]] bool changing() const noexcept { return share_ < 1.0F; }

private:
    water::OceanParams from_;
    water::OceanParams to_;
    bool stepped_ = false;
    /// What was asked for last.
    water::OceanParams wanted_;
    bool own_ = false;
    f64 seconds_ = 0.0;
    f64 began_ = 0.0;
    f32 share_ = 1.0F;
};

/// Whether two winds raise the same waves.
[[nodiscard]] bool same_sea(const water::OceanParams& a, const water::OceanParams& b) noexcept;

/// How much of ripple `index` there is, and whether it is the new one's, `share` of the
/// way through a change. Each goes down, changes and comes up in its own part of the time.
struct RippleShare {
    f32 amount = 1.0F;
    bool next = true;
};
[[nodiscard]] RippleShare ripple_share(u32 index, f32 share) noexcept;

/// What the water is drawn with `share` of the way from `from` to `to`, both of one frame.
[[nodiscard]] world::WaterParams mix_seas(const world::WaterParams& from,
                                          const world::WaterParams& to, f32 share) noexcept;

}  // namespace cy::sample::editor_window
