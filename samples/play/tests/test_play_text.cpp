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

#include "bare_host.h"
#include "hosted_game.h"
#include "play_host.h"
#include "play_ui.h"

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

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

    cy::play::test::BareHost game_host(allocator());
    CY_REQUIRE(game_host.start());
    cy::play::HostedGame<cy::play::test::BareHost, cy::play::NoRenderer> game(game_host, host.ui(),
                                                                              nullptr);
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

// `ui-system` — "Editing keys in a text field". The field once took characters and nothing else: a
// mistake could not be deleted, and copy and paste did nothing.
CY_TEST_CASE("play host: a mistake is deleted, and text is copied and pasted") {
    const std::string script_path = "play_host_edit_script.txt";
    {
        std::ofstream script(script_path);
        script << "3 text ax\n3 key backspace down\n3 key backspace up\n3 text b\n"
               << "5 key leftControl down\n5 key a down\n5 key a up\n5 key c down\n5 key c up\n"
               << "5 key leftControl up\n"
               << "7 key right down\n7 key right up\n"
               << "8 key leftControl down\n8 key v down\n8 key v up\n8 key leftControl up\n"
               << "11 quit\n";
    }
    cy::play::PlayHost host(allocator());
    cy::play::PlayOptions options;
    options.title = "play_host_edit";
    options.headless = true;
    options.fixed_clock = true;
    options.input_script = script_path.c_str();
    CY_REQUIRE(host.open(options).has_value());

    cy::ui::Toolkit& toolkit = host.ui().toolkit();
    cy::ui::WidgetDesc desc;
    desc.kind = cy::ui::WidgetKind::TextField;
    desc.id = "player-name";
    const auto field = toolkit.create(cy::ui::kNoElement, desc);
    CY_REQUIRE(field.has_value());
    CY_REQUIRE(toolkit.focus(*field).has_value());

    cy::play::test::BareHost game_host(allocator());
    CY_REQUIRE(game_host.start());
    cy::play::HostedGame<cy::play::test::BareHost, cy::play::NoRenderer> game(game_host, host.ui(),
                                                                              nullptr);
    CY_REQUIRE(host.attach(game).has_value());
    CY_REQUIRE(host.run().has_value());

    // "ax", less its x, and "b", in the order they were typed within one frame; then all of it
    // copied and pasted after itself.
    CY_CHECK_EQ(toolkit.text(*field), std::string_view("abab"));
    // On the desktop's own clipboard, where another program finds it.
    char copied[8] = {};
    CY_REQUIRE(host.display().clipboard_text(copied, sizeof(copied)).has_value());
    CY_CHECK_EQ(std::string_view(copied), std::string_view("ab"));
    // A press is read once: no key is left for the next frame to edit by again.
    CY_CHECK_EQ(game_host.server.keys().size(), 0);
    host.close();
    (void)std::remove(script_path.c_str());
}
