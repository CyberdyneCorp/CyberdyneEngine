// SPDX-License-Identifier: MIT
// `integration.play_host_without_vulkan`, the text half: what a player types into a game's text
// field through the play host. `input-and-actions` — "Text entry is separate".
//
// The whole path a person's typing takes, with nothing stubbed but the game: an input script pushes
// SDL_EVENT_TEXT_EDITING and SDL_EVENT_TEXT_INPUT onto SDL's queue (`Sdl3EventInjector::text`), the
// input source turns them into the input server's text stream, `HostedGame` hands that stream to
// the interface, and the focused field shows the composition and then holds the commit. Keys are
// pressed in the same frames and the field does not see them.

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>

#include "hosted_game.h"
#include "play_host.h"
#include "play_ui.h"

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// The least a game host is: an input server, resolved once a tick, and nothing else.
struct TextHost {
    struct Step {
        cy::f32 seconds = 0.0F;
        cy::f64 interpolation = 0.0;
        bool paused = false;
    };

    TextHost() noexcept : server(allocator()) {}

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
    [[nodiscard]] cy::Status tick(cy::Nanoseconds now) noexcept {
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
    [[nodiscard]] static cy::Status update(const Step& /*step*/) noexcept { return cy::ok(); }

    cy::input::InputServer server;
    cy::u64 ticks = 0;
};

}  // namespace

CY_TEST_CASE("play host: typed and composed text reaches the focused field, and keys do not") {
    const std::string script_path = "play_host_text_script.txt";
    {
        std::ofstream script(script_path);
        // Frame 3: the player starts typing "k" and "a" into an input method, which composes;
        // frame 5 commits two kanji and ends the composition; frame 7 types a plain word with a
        // space in it. The keys go down and up in the same frames, as a person's would.
        script << "3 key k down\n3 compose k\n3 key k up\n"
               << "4 key a down\n4 compose \xE3\x81\x8B\n4 key a up\n"
               << "5 text \xE6\xBC\xA2\xE5\xAD\x97\n5 compose\n"
               << "7 text  and more\n"
               << "10 quit\n";
    }
    cy::play::PlayHost host(allocator());
    cy::play::PlayOptions options;
    options.title = "play_host_text";
    options.headless = true;
    options.fixed_clock = true;
    options.input_script = script_path.c_str();
    const cy::Status opened = host.open(options);
    CY_REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));

    cy::ui::Toolkit& toolkit = host.ui().toolkit();
    cy::ui::WidgetDesc desc;
    desc.kind = cy::ui::WidgetKind::TextField;
    desc.id = "player-name";
    const auto field = toolkit.create(cy::ui::kNoElement, desc);
    CY_REQUIRE(field.has_value());
    CY_REQUIRE(toolkit.focus(*field).has_value());
    CY_REQUIRE(host.ui().wants_text_input());

    TextHost game_host;
    CY_REQUIRE(game_host.start());
    cy::play::HostedGame<TextHost, cy::play::NoRenderer> game(game_host, host.ui(), nullptr);
    CY_REQUIRE(host.attach(game).has_value());
    const cy::Expected<cy::play::PlayReport, cy::Error> ran = host.run();
    CY_REQUIRE_MESSAGE(ran.has_value(), (ran ? "" : ran.error().message));

    // The commit and the plain text, in order; the composition was shown and replaced, and not one
    // of the four key presses became a character.
    CY_CHECK_EQ(toolkit.text(*field), std::string_view("\xE6\xBC\xA2\xE5\xAD\x97 and more"));
    // Two compositions, their end, and two commits came from the platform's text services, and the
    // focused field took every one of them.
    CY_CHECK_EQ(ran->text_events, 5U);
    CY_CHECK_EQ(ran->text_typed, 5U);
    CY_CHECK(ran->text_input);
    // The keys were device events, forwarded to the input server as ever.
    CY_CHECK(ran->events_forwarded >= 4U);
    // And the stream is empty once the interface has read it: nothing reaches a second consumer.
    CY_CHECK_EQ(game_host.server.text().size(), 0);
    host.close();
    (void)std::remove(script_path.c_str());
}
