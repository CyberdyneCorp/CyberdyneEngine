// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_TESTS_BARE_HOST_H
#define CY_SAMPLE_PLAY_TESTS_BARE_HOST_H
// bare_host.h — a game host with no game, for the play host's own suites.

#include <cy/core/base/types.h>
#include <cy/servers/input/server.h>

#include "hosted_game.h"

namespace cy::play::test {

/// The least a game host is: an input server, resolved once a tick, and nothing else.
struct BareHost {
    struct Step {
        cy::f32 seconds = 0.0F;
        cy::f64 interpolation = 0.0;
        bool paused = false;
    };

    explicit BareHost(cy::Allocator& allocator) noexcept : server(allocator) {}
    virtual ~BareHost() = default;
    BareHost(const BareHost&) = delete;
    BareHost& operator=(const BareHost&) = delete;

    [[nodiscard]] bool start() noexcept {
        return server.configure(cy::input::InputServerConfig{}).has_value() &&
               server.initialize().has_value() && server.finalize_declarations().has_value();
    }

    [[nodiscard]] cy::input::InputServer& input() noexcept { return server; }
    [[nodiscard]] static cy::audio::AudioServer* audio_server() noexcept { return nullptr; }
    [[nodiscard]] static cy::game_backend::AudioAdapter* audio_adapter() noexcept {
        return nullptr;
    }
    [[nodiscard]] static cy::Status pump() noexcept { return cy::ok(); }
    [[nodiscard]] virtual cy::Status tick(cy::Nanoseconds now) noexcept {
        server.resolve_tick(++ticks, now, 1.0F / 60.0F);
        return cy::ok();
    }
    [[nodiscard]] cy::Status drain(cy::Nanoseconds now) noexcept {
        server.resolve_tick(ticks, now, 0.0F);
        return cy::ok();
    }
    static void begin_frame() noexcept {}
    [[nodiscard]] static CyInputPointer pointer() noexcept { return CyInputPointer{}; }
    static void ui_event(const CyUiEvent& /*event*/) noexcept {}
    static void set_pointer_over_ui(bool /*over*/) noexcept {}
    [[nodiscard]] virtual cy::Status update(const Step& /*step*/) noexcept { return cy::ok(); }

    cy::input::InputServer server;
    cy::u64 ticks = 0;
};

}  // namespace cy::play::test

#endif  // CY_SAMPLE_PLAY_TESTS_BARE_HOST_H
