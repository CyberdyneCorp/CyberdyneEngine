// SPDX-License-Identifier: MIT
// When the fast cores are too crowded to be kept to: the rule, with no clock and no system in it.
//
// Kept off the slow cores, the main thread cannot leave when something else keeps the fast ones
// busy. With sixteen busy threads held on an i9-12900K's fast cores it waited 44 % of the time for
// one, and half of a game's frames were late; left to the system, one in a hundred was. Undisturbed
// it waits a thousandth of the time. So a thread that waits a tenth of a quarter second steps
// aside, and tries again later, each time later still when it had to leave again soon.

#pragma once

#include <cy/core/base/types.h>

#include <algorithm>

namespace cy::cores {

enum class CrowdMove : u8 { Stay, StepAside, StepBack };

class CrowdWatch {
public:
    static constexpr Nanoseconds kSecond = 1'000'000'000;
    static constexpr Nanoseconds kBetweenLooks = kSecond / 4;
    /// Waiting for more than this part of the time is a crowd.
    static constexpr Nanoseconds kCrowdedPart = 10;
    static constexpr Nanoseconds kFirstAway = 10 * kSecond;
    static constexpr Nanoseconds kLongestAway = 160 * kSecond;
    /// A stay this long forgets the crowds before it.
    static constexpr Nanoseconds kLongStay = 60 * kSecond;

    [[nodiscard]] bool due(Nanoseconds now) const noexcept { return now >= next_look_; }

    /// `waited` is how long the thread has been ready to run and had no core, since any fixed
    /// time; below zero where that is not known, and then it stays.
    [[nodiscard]] CrowdMove look(Nanoseconds now, Nanoseconds waited) noexcept {
        const bool first = !looked_;
        const Nanoseconds passed = now - looked_at_;
        const Nanoseconds waiting = waited - waited_before_;
        looked_ = true;
        looked_at_ = now;
        waited_before_ = waited;
        next_look_ = now + kBetweenLooks;
        if (aside_) {
            aside_ = false;
            came_ = now;
            return CrowdMove::StepBack;
        }
        if (first) {
            came_ = now;
            return CrowdMove::Stay;
        }
        if (waited < 0 || waiting * kCrowdedPart <= passed) {
            return CrowdMove::Stay;
        }
        away_ = (away_ == 0 || now - came_ >= kLongStay) ? kFirstAway
                                                         : std::min(away_ * 2, kLongestAway);
        aside_ = true;
        next_look_ = now + away_;
        return CrowdMove::StepAside;
    }

private:
    Nanoseconds next_look_ = 0;
    Nanoseconds looked_at_ = 0;
    Nanoseconds waited_before_ = 0;
    Nanoseconds came_ = 0;
    Nanoseconds away_ = 0;
    bool looked_ = false;
    bool aside_ = false;
};

}  // namespace cy::cores
