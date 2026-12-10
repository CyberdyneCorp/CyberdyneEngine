// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_FIRST_PERSON_ONLINE_SCRIPT_H
#define CY_SAMPLE_FIRST_PERSON_ONLINE_SCRIPT_H
// online_script.h — hands for a headless online run: `--host` or `--join` without `--play`.
//
// Two processes play each other through the loopback, each with these hands on its own scripted
// keyboard and mouse. The HUNTER (the host) waits for someone to join, turns onto the nearest other
// player as its screen draws them and fires whenever its sights are on; the QUARRY (a client)
// strafes back and forth across the hunter's view and jumps now and then. Both run in real time —
// their peer is another process — and what the game did is in the report.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

#include "fps_host.h"

namespace sample::fps {

class OnlineScript {
public:
    enum class Role : cy::u8 { Hunter, Quarry };

    OnlineScript(FpsHost& host, Role role) noexcept : host_(&host), role_(role) {}

    /// This frame's input, before the host runs it.
    [[nodiscard]] cy::Status before_frame(cy::u64 frame) noexcept;
    [[nodiscard]] cy::u32 trigger_pulls() const noexcept { return pulls_; }

private:
    [[nodiscard]] cy::Status hunt(cy::u64 frame) noexcept;
    [[nodiscard]] cy::Status flee(cy::u64 frame) noexcept;
    [[nodiscard]] cy::Status hold(cy::input::Key key, bool down) noexcept;

    FpsHost* host_;
    Role role_;
    cy::u32 pulls_ = 0;
    bool trigger_down_ = false;
    bool keys_[4] = {};
};

}  // namespace sample::fps

#endif  // CY_SAMPLE_FIRST_PERSON_ONLINE_SCRIPT_H
