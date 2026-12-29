// SPDX-License-Identifier: MIT
// cy_world_play_reference — an exported world run by the editor's Play mode, for
// smoke.playable_world to compare the packaged game with: the editor's `ScriptRuntime` over its
// `PlaySession`, on the ground its terrain service evaluates, stepped as
// samples/05b-editor-window/runtime/main.cpp steps Play.
//
// The one thing Play has no way to be given is input, so the play host feeds the script to Play's
// own input server as it feeds it to the game's.
//
//   --source <world.cyground> --project <dir> --module <library> --state <file>, and the play
//   host's own flags
//   --state-at <n,...>  the state after each of those ticks too, in <file>.<n>. They count on when
//   the game has its world start over.
//   --until <Class.export>  ends a little after a script says anything but 0 there, and at the last
//   of the frames at the latest.

#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/hash.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/game_backend/project_sound.h>
#include <cy/gameplay/play/session.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "plant_trunks.h"
#include "play_arguments.h"
#if defined(CY_WORLD_HAS_ANIMATION)
#    include "play_animation.h"
#endif
#include "script_runtime.h"
#include "viewport_interface.h"
#include "world_cook.h"
#include "world_package.h"

namespace {

using cy::f32;
using cy::Status;

constexpr const char* kTag = "cy_world_play_reference";

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Engine);
}

struct Arguments {
    std::string source;
    /// Whose sounds, input actions and baked navigation Play reads.
    std::string project;
    std::string module;
    std::string state;
    std::string moments;
    std::string until;
    cy::play::PlayArguments play;
};

/// The numbers in a list with a comma between each two.
[[nodiscard]] std::vector<cy::u64> numbers_in(const std::string& list) {
    std::vector<cy::u64> numbers;
    for (std::size_t at = 0; at < list.size(); at = list.find(',', at)) {
        at += list[at] == ',' ? 1U : 0U;
        numbers.push_back(std::strtoull(list.c_str() + at, nullptr, 10));
    }
    return numbers;
}

/// Whether a script says something other than 0 in `export`.
[[nodiscard]] bool says(const std::string& state, const std::string& name) {
    const std::string line = "export " + name + " ";
    const std::size_t at = state.find(line);
    return at != std::string::npos && state.compare(at + line.size(), 2, "0\n") != 0;
}

[[nodiscard]] std::string* value_of(const char* flag, Arguments& out) noexcept {
    if (std::strcmp(flag, "--source") == 0) {
        return &out.source;
    }
    if (std::strcmp(flag, "--project") == 0) {
        return &out.project;
    }
    if (std::strcmp(flag, "--module") == 0) {
        return &out.module;
    }
    if (std::strcmp(flag, "--state-at") == 0) {
        return &out.moments;
    }
    if (std::strcmp(flag, "--until") == 0) {
        return &out.until;
    }
    return std::strcmp(flag, "--state") == 0 ? &out.state : nullptr;
}

[[nodiscard]] bool parse(int argc, char** argv, Arguments& out) noexcept {
    for (int index = 1; index < argc; ++index) {
        if (cy::play::parse_play_flag(argc, argv, index, out.play)) {
            continue;
        }
        std::string* value = value_of(argv[index], out);
        if (value == nullptr || index + 1 >= argc) {
            std::fprintf(stderr, "%s: '%s' is not a flag with a value it takes\n", kTag,
                         argv[index]);
            return false;
        }
        *value = argv[++index];
    }
    return !out.source.empty() && !out.project.empty() && !out.state.empty();
}

class EditorPlay final : public cy::play::PlayGame {
public:
    EditorPlay(cy::scene::serialization::World& world, const Arguments& arguments) noexcept
        : project_(arguments.project),
          state_(arguments.state),
          moments_(numbers_in(arguments.moments)),
          until_(arguments.until),
          sound_(allocator()),
          interface_(allocator()),
          scripts_(allocator(), arguments.project.c_str(), arguments.module.c_str()),
#if defined(CY_WORLD_HAS_ANIMATION)
          animation_(allocator(), arguments.project.c_str()),
#endif
          session_(allocator(), world),
          world_(&world) {
        // The viewport is the window's size, as a packaged game's picture is.
        scripts_.set_picture(static_cast<cy::u32>(arguments.play.options.window_width),
                             static_cast<cy::u32>(arguments.play.options.window_height));
        scripts_.bind_interface(&interface_);
    }

    [[nodiscard]] Status start(cy::physics::PhysicsServer& solver,
                               const cy::terrain::RegionSnapshot* ground,
                               const cy::game_backend::TrunkStand& trunks) noexcept {
        if (Status ready = sound_.initialize(); !ready) {
            return ready;
        }
        solver_ = &solver;
        ground_ = ground;
        trunks_ = &trunks;
        // As the editor: its author ends Play.
        scripts_.game().requests().allow(true, false);
        return enter();
    }
    [[nodiscard]] Status enter() noexcept {
        cy::gameplay::PlayConfiguration configuration;
        configuration.physics = solver_;
        configuration.body_capacity = cy::game_backend::play_body_capacity(*world_, *trunks_);
        configuration.gameplay_tick = &tick_gameplay;
        configuration.gameplay_user = this;
        Status ready = session_.enter(configuration);
        if (!ready) {
            return ready;
        }
        sound_.set_project(project_);
        std::string refused;
        ready =
            sound_.load_play(cy::game_backend::project_cues(project_), session_.tree(), refused);
        scripts_.bind_audio(&sound_.adapter());
#if defined(CY_WORLD_HAS_ANIMATION)
        ready = ready ? animation_.start(session_) : ready;
        scripts_.bind_animation(animation_.backend());
#endif
        ready = ready ? scripts_.start(session_, *world_, ground_, trunks_) : ready;
        return ready ? sound_.start_play(*world_, refused) : ready;
    }
    void stop() noexcept {
        sound_.stop_play();
        scripts_.stop();
#if defined(CY_WORLD_HAS_ANIMATION)
        animation_.stop();
#endif
        (void)session_.stop();
    }

    [[nodiscard]] const std::string& problem() const noexcept { return scripts_.problem(); }
    [[nodiscard]] cy::input::InputServer& input() noexcept override { return scripts_.input(); }
    [[nodiscard]] Status tick(cy::Nanoseconds /*now*/) noexcept override {
        if (scripts_.game().requests().asked(CY_PLAY_REQUEST_RESTART)) {
            stop();
            digest_ = 0;
            if (Status entered = enter(); !entered) {
                return entered;
            }
        }
        Status ticked = session_.tick();
        const std::string text = scripts_.game().describe();
        digest_ = cy::hash_bytes(text.data(), text.size(), digest_);
        ++ticks_;
        if (!until_.empty() && (said_ > 0 || says(text, until_))) {
            ++said_;
        }
        if (std::ranges::find(moments_, ticks_) != moments_.end() &&
            !(std::ofstream(state_ + "." + std::to_string(ticks_), std::ios::binary) << state())) {
            return cy::fail(cy::ErrorCode::Io, "a state could not be written");
        }
        return ticked;
    }
    [[nodiscard]] bool finished() noexcept override { return said_ >= kSettled; }
    [[nodiscard]] Status drain(cy::Nanoseconds /*now*/) noexcept override { return cy::ok(); }
    [[nodiscard]] Status frame(const cy::play::FrameClock& clock) noexcept override {
        sound_.pump(static_cast<f32>(clock.seconds));
        return cy::ok();
    }
    [[nodiscard]] cy::Expected<cy::play::PresentSource, cy::Error> draw() noexcept override {
        return cy::fail(cy::ErrorCode::Unavailable, "the reference draws nothing");
    }

    [[nodiscard]] std::string state() {
        char line[96] = {};
        (void)std::snprintf(line, sizeof(line), "ticks %llu digest %016llx\n",
                            static_cast<unsigned long long>(session_.report().ticks),
                            static_cast<unsigned long long>(digest_));
        return line + scripts_.game().describe();
    }

private:
    static Status tick_gameplay(void* user, cy::gameplay::PlaySession& session, f32 dt) noexcept {
        auto& play = *static_cast<EditorPlay*>(user);
        Status ticked = play.scripts_.tick(session, dt);
#if defined(CY_WORLD_HAS_ANIMATION)
        ticked = ticked ? play.animation_.tick(dt) : ticked;
        ticked = ticked ? play.animation_.begin_frame() : ticked;
#endif
        play.scripts_.frame(dt);
        return ticked;
    }

    std::string project_;
    std::string state_;
    std::vector<cy::u64> moments_;
    std::string until_;
    /// Ticks since it was said, and how many of them a script has to do what follows from it.
    cy::u32 said_ = 0;
    static constexpr cy::u32 kSettled = 10;
    /// Of all the worlds since the first start.
    cy::u64 ticks_ = 0;
    cy::game_backend::ProjectSound sound_;
    cy::sample::editor_window::ViewportInterface interface_;
    cy::sample::editor_window::ScriptRuntime scripts_;
#if defined(CY_WORLD_HAS_ANIMATION)
    cy::sample::editor_window::PlayAnimation animation_;
#endif
    cy::gameplay::PlaySession session_;
    cy::scene::serialization::World* world_;
    cy::physics::PhysicsServer* solver_ = nullptr;
    const cy::terrain::RegionSnapshot* ground_ = nullptr;
    const cy::game_backend::TrunkStand* trunks_ = nullptr;
    cy::u64 digest_ = 0;
};

[[nodiscard]] int run(EditorPlay& game, cy::physics::PhysicsServer& solver,
                      const cy::terrain::RegionSnapshot* ground,
                      const cy::game_backend::TrunkStand& trunks, const Arguments& arguments) {
    cy::play::PlayHost host(allocator());
    if (Status opened = host.open(arguments.play.options); !opened) {
        std::fprintf(stderr, "%s: %s\n", kTag, opened.error().message);
        return 1;
    }
    Status ready = game.start(solver, ground, trunks);
    ready = ready ? host.attach(game) : ready;
    int code = 1;
    if (!ready) {
        std::fprintf(stderr, "%s: %s %s\n", kTag, game.problem().c_str(), ready.error().message);
    } else if (const auto report = host.run(); !report) {
        std::fprintf(stderr, "%s: %s\n", kTag, report.error().message);
    } else {
        code = std::ofstream(arguments.state, std::ios::binary) << game.state() ? 0 : 1;
    }
    game.stop();
    host.close();
    return code;
}

}  // namespace

int main(int argc, char** argv) {
    Arguments arguments;
    if (!parse(argc, argv, arguments)) {
        return 2;
    }
    cy::play::finish_play_arguments(arguments.play, "CyberdyneWorldReference", std::string());
    sample::authored::ExportedWorld source(allocator());
    cy::scene::serialization::World world(allocator());
    cy::editor::TerrainPreview terrain(allocator());
    cy::editor::FoliagePreview foliage(allocator());
    cy::Array<cy::u8> reply(allocator());
    Status ready = sample::authored::read_export(arguments.source, source);
    ready =
        ready ? sample::authored::read_authored_world({source.path, source.world}, world) : ready;
    ready = ready ? sample::authored::evaluate_ground(source, terrain) : ready;
    ready = ready ? foliage.evaluate({reinterpret_cast<const cy::u8*>(source.foliage.data()),
                                      source.foliage.size()},
                                     terrain, reply)
                  : ready;
    const auto solver = cy::physics::jolt::create_server(allocator(), nullptr);
    if (!ready || !solver || !(*solver)->initialize()) {
        std::fprintf(stderr, "%s: %s\n", kTag, ready ? "no physics solver" : ready.error().message);
        return 1;
    }
    int code = 0;
    {
        EditorPlay game(world, arguments);
        code = run(game, **solver, terrain.snapshot(),
                   sample::plants::trunks_of(foliage.painted(), foliage.keys()), arguments);
    }
    (*solver)->shutdown();
    cy::physics::jolt::destroy_server(*solver, allocator());
    return code;
}
