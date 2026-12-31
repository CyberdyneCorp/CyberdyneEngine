// SPDX-License-Identifier: MIT
// `integration.play_host_without_vulkan`: a world that starts over under the play host. The new one
// has another mixer and other widgets, and may have been asked for from the pause menu or in a
// step. And the last frame of a window that is closed.

#include <cy/core/memory/system_allocator.h>
#include <cy/servers/audio/backend.h>
#include <cy/servers/audio/server.h>
#include <cy/test/test.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

#include "play_host.h"
#include "play_ui.h"

namespace {

using cy::Status;
using cy::u32;
using cy::u64;

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// What a start makes: a mixer and the menu's music slider.
struct World {
    explicit World(cy::ui::Toolkit& of) : toolkit(&of), server(allocator()) {
        cy::audio::AudioBackendConfig config;
        config.requested.sample_rate = 48000;
        config.requested.buffer_frames = 256;
        CY_REQUIRE(backend.initialize(config).has_value());
        cy::audio::AudioServerConfig mixed;
        mixed.requested = config.requested;
        mixed.block_frames = 256;
        CY_REQUIRE(server.configure(mixed).has_value());
        CY_REQUIRE(server.initialize_with(backend).has_value());
        cy::ui::WidgetDesc desc;
        desc.kind = cy::ui::WidgetKind::Slider;
        desc.id = "play-volume-music";
        const auto made = toolkit->create(cy::ui::kNoElement, desc);
        CY_REQUIRE(made.has_value());
        slider = *made;
    }
    ~World() { (void)toolkit->destroy(slider); }
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    World(World&&) = delete;
    World& operator=(World&&) = delete;

    cy::ui::Toolkit* toolkit;
    cy::audio::NullAudioBackend backend;
    cy::audio::AudioServer server;
    cy::ui::WidgetId slider{};
};

/// Asks to start over from its pause, or in a step that others follow in the same frame.
class Restarted final : public cy::play::PlayGame {
public:
    static constexpr u64 kAsksAt = 10;

    explicit Restarted(cy::ui::Toolkit& toolkit)
        : toolkit_(&toolkit), input_(allocator()), world(std::make_unique<World>(toolkit)) {
        CY_REQUIRE(input_.configure(cy::input::InputServerConfig{}).has_value());
        CY_REQUIRE(input_.initialize().has_value());
        CY_REQUIRE(input_.finalize_declarations().has_value());
    }

    [[nodiscard]] cy::input::InputServer& input() noexcept override { return input_; }
    [[nodiscard]] cy::audio::AudioServer* audio_server() noexcept override {
        return &world->server;
    }
    [[nodiscard]] Status tick(cy::Nanoseconds now) noexcept override {
        if (asked_) {
            asked_ = false;
            world.reset();
            world = std::make_unique<World>(*toolkit_);
            ++worlds;
            ticks_ = 0;
        }
        input_.resolve_tick(++ticks_, now, 1.0F / 60.0F);
        asked_ = frames == asks_in_step && ++steps_then_ == 1;
        return cy::ok();
    }
    [[nodiscard]] Status drain(cy::Nanoseconds now) noexcept override {
        input_.resolve_tick(ticks_, now, 0.0F);
        return cy::ok();
    }
    [[nodiscard]] Status frame(const cy::play::FrameClock& clock) noexcept override {
        asked_ = asked_ || (clock.paused && ++frames_paused == kAsksAt);
        ++frames;
        frames_closing += clock.closing ? 1U : 0U;
        std::this_thread::sleep_for(each);
        return cy::ok();
    }
    [[nodiscard]] cy::Expected<cy::play::PresentSource, cy::Error> draw() noexcept override {
        return cy::fail(cy::ErrorCode::Unavailable, "nothing is drawn");
    }
    [[nodiscard]] bool starts_over() noexcept override { return asked_; }

private:
    cy::ui::Toolkit* toolkit_;
    cy::input::InputServer input_;
    u64 ticks_ = 0;
    bool asked_ = false;
    u32 steps_then_ = 0;

public:
    /// How long each frame takes, and the frame in whose first step it asks.
    std::chrono::milliseconds each{0};
    u64 asks_in_step = ~u64{0};
    u64 frames = 0;
    u32 frames_closing = 0;
    std::unique_ptr<World> world;
    u32 worlds = 1;
    u64 frames_paused = 0;
};

constexpr const char* kSettings = "play_host_again.cfg";
constexpr const char* kScript = "play_host_again_script.txt";

/// A host whose player has turned the music down, with a hand that does `script`.
struct Played {
    explicit Played(const char* script, bool fixed_clock = true) : host(allocator()) {
        cy::play::PlayerSettings chosen;
        chosen.music_volume = 0.25F;
        CY_REQUIRE(cy::play::save_settings(kSettings, chosen).empty());
        std::FILE* const file = std::fopen(kScript, "w");
        CY_REQUIRE(file != nullptr);
        (void)std::fputs(script, file);
        (void)std::fclose(file);
        cy::play::PlayOptions options;
        options.title = "play_host_again";
        options.headless = true;
        options.fixed_clock = fixed_clock;
        options.input_script = kScript;
        options.settings = kSettings;
        CY_REQUIRE(host.open(options).has_value());
        game = std::make_unique<Restarted>(host.ui().toolkit());
        CY_REQUIRE(host.attach(*game).has_value());
    }
    ~Played() {
        game.reset();
        host.close();
        (void)std::remove(kSettings);
        (void)std::remove(kScript);
    }
    Played(const Played&) = delete;
    Played& operator=(const Played&) = delete;
    Played(Played&&) = delete;
    Played& operator=(Played&&) = delete;

    [[nodiscard]] cy::play::PlayReport run() {
        const cy::Expected<cy::play::PlayReport, cy::Error> ran = host.run();
        CY_REQUIRE(ran.has_value());
        return *ran;
    }

    /// The second world has the volume that the player chose, and shows it.
    void check_the_second_world() {
        CY_CHECK_EQ(game->worlds, 2U);
        // The queue is the mixer's to take: one block of it.
        std::vector<cy::f32> out(512);
        (void)game->world->backend.advance(out.data(), 256);
        cy::audio::BusGraph& buses = game->world->server.buses();
        cy::f32 volume = 1.0F;
        for (u32 index = 0; index < buses.size(); ++index) {
            volume = std::min(volume, buses.description(buses.handle_at(index))->volume);
        }
        CY_CHECK_EQ(volume, 0.25F);
        // The widgets are the interface's in the next frame.
        CY_REQUIRE(
            host.ui().frame(0.0F, {1280.0F, 720.0F}, {}, [](const CyUiEvent&) {}).has_value());
        CY_CHECK_EQ(host.ui().toolkit().value(game->world->slider), 0.25F);
    }

    cy::play::PlayHost host;
    std::unique_ptr<Restarted> game;
};

}  // namespace

// Asked from a pause it was done when the player resumed, if they did; and the new world played at
// full volume, its sliders all the way up, whatever the player had chosen.
CY_TEST_CASE("play host: a world starts over from the pause menu, with the player's settings") {
    Played played("3 key escape down\n4 key escape up\n60 quit\n");
    const cy::play::PlayReport report = played.run();
    CY_CHECK_EQ(report.pauses, 1U);
    CY_CHECK_EQ(report.resumes, 1U);
    CY_CHECK_EQ(played.game->frames_paused, Restarted::kAsksAt);
    played.check_the_second_world();
}

// The host looked once a frame, before its steps: a world that one of them ended and the next began
// again was at full volume.
CY_TEST_CASE("play host: a world that starts over within a frame has the player's settings") {
    Played played("8 quit\n", false);
    played.game->each = std::chrono::milliseconds(60);
    played.game->asks_in_step = 5;
    const cy::play::PlayReport report = played.run();
    CY_CHECK_GT(report.max_ticks_in_frame, 1U);
    played.check_the_second_world();
}

// Nothing said that the window was being closed, and up to two minutes of a match were lost.
CY_TEST_CASE("play host: a window that is closed has one more frame, which says so") {
    Played played("5 close\n60 quit\n");
    const cy::play::PlayReport report = played.run();
    CY_CHECK(report.closed);
    CY_CHECK_EQ(report.frames, 6U);
    CY_CHECK_EQ(played.game->frames_closing, 1U);
}
