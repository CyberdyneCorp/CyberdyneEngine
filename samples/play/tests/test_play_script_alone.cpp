// SPDX-License-Identifier: MIT
// `integration.play_host_without_vulkan`, the scripted half: a script is a run's only hand.
//
// A scripted run on a desktop holds the real mouse in relative mode. When somebody nudged it, the
// motion was added to the script's: a drawn run's hero ended four metres from the headless run's
// that it is compared with.

#include <cy/core/memory/system_allocator.h>
#include <cy/platform/sdl3_event_injector.h>
#include <cy/test/test.h>

#include <cstdio>
#include <fstream>
#include <string>

#include "bare_host.h"
#include "play_host.h"

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// A game in front of which somebody moves the mouse and leans on a key, every frame.
struct NudgedHost final : cy::play::test::BareHost {
    using BareHost::BareHost;

    [[nodiscard]] cy::Status tick(cy::Nanoseconds now) noexcept override {
        const auto& pending = server.pending();
        for (cy::usize index = 0; index < pending.size(); ++index) {
            const cy::input::DeviceEvent& event = pending[index];
            moved += event.control == cy::input::mouse_control(cy::input::MouseControl::MoveX)
                         ? event.value
                         : 0.0F;
            keys += event.control.kind == cy::input::DeviceKind::Keyboard ? 1U : 0U;
        }
        return BareHost::tick(now);
    }
    [[nodiscard]] cy::Status update(const Step& /*step*/) noexcept override {
        if (cy::Status pushed = person.mouse_motion(3.0F, 0.0F, 400.0F, 300.0F); !pushed) {
            return pushed;
        }
        return person.key(cy::input::Key::D, ticks % 2U == 0U);
    }

    cy::Sdl3EventInjector person{cy::Sdl3EventInjector::Hand::Person};
    cy::f32 moved = 0.0F;
    cy::u32 keys = 0;
};

/// `host` played headless for ten frames, by the script at `script` when there is one.
[[nodiscard]] cy::play::PlayReport play(NudgedHost& nudged, const char* script) {
    cy::play::PlayHost host(allocator());
    cy::play::PlayOptions options;
    options.title = "play_host_script_alone";
    options.headless = true;
    options.fixed_clock = true;
    options.input_script = script;
    options.frame_limit = 10;
    CY_REQUIRE(host.open(options).has_value());
    CY_REQUIRE(nudged.start());
    cy::play::HostedGame<NudgedHost, cy::play::NoRenderer> game(nudged, host.ui(), nullptr);
    CY_REQUIRE(host.attach(game).has_value());
    const cy::Expected<cy::play::PlayReport, cy::Error> ran = host.run();
    CY_REQUIRE_MESSAGE(ran.has_value(), (ran ? "" : ran.error().message));
    host.close();
    return *ran;
}

}  // namespace

CY_TEST_CASE("play host: a mouse moved and a key pressed during a scripted run change nothing") {
    const std::string path = "play_host_script_alone.txt";
    {
        std::ofstream script(path);
        script << "3 mouse move 120 0\n4 key w down\n6 key w up\n";
    }
    NudgedHost scripted(allocator());
    const cy::play::PlayReport report = play(scripted, path.c_str());
    (void)std::remove(path.c_str());
    CY_CHECK_EQ(scripted.moved, 120.0F);
    CY_CHECK_EQ(scripted.keys, 2U);
    CY_CHECK_GT(report.events_turned_away, 10U);

    // With no script the same hand is the player's, and all of it is read.
    NudgedHost played(allocator());
    const cy::play::PlayReport person = play(played, nullptr);
    CY_CHECK_GT(played.moved, 20.0F);
    CY_CHECK_GT(played.keys, 5U);
    CY_CHECK_EQ(person.events_turned_away, 0U);
}
