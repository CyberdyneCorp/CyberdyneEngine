// SPDX-License-Identifier: MIT
// samples/15-first-person — a first-person shooter written in Swift, run by a scripted player.
//
//   just run-sample first-person                     the scripted session headless, then the report
//   just run-sample first-person --no-behaviours     the negative control: the same host, no game
//   cy_sample_first-person --render <dir>            the session drawn every frame on a device at
//                                                    1080p (render.h): the stills, the frame's cost
//       --width <n> --height <n>                     another extent
//       --video <dir> [--video-every <n>]            every n-th frame, for a video
//       --upscale off|native|quality|balanced|performance   the temporal upscaler (quality)
//       --no-gi --no-ao --no-shadows --no-weapon-view --no-decals --no-particles --no-flash
//                                                    each feature's control
//       --no-validation                              for timing: the layer's own checks are not
//                                                    part of what a frame costs
//
// ONLINE — with `--play` a window, without it a headless run whose hands are online_script.h's:
//   cy_sample_first-person [--play] --host [--port <n>] [--players <n>] [--key-file <path>]
//                                                    host a deathmatch; the public key is printed,
//                                                    and written to the file for a joiner to read
//   cy_sample_first-person [--play] --join <a.b.c.d:port> (--key <hex> | --key-file <path>)
//       --online-frames <n>                          a headless run's length, in real-time frames
//
// The report is one line per claim, and tests/test_first_person_sample.cpp reads it. Every number
// comes from the engine (the servers, the adapters, the AI) or from the game's `PlayerReport` and
// `Health`; none is computed here from anything the game decided.

#include <cy/core/memory/system_allocator.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <thread>

#include "fps_host.h"
#include "online_script.h"
#include "script.h"
#include "ship_settings.h"
#if defined(CY_FIRST_PERSON_RENDER)
#    include "golden.h"
#    include "render.h"
#endif
#if defined(CY_FIRST_PERSON_PLAY)
#    include "hosted_game.h"
#    include "play_arguments.h"
#endif

namespace {

using sample::fps::FpsHost;
using sample::fps::Observation;

[[nodiscard]] double wide(float value) noexcept {
    return static_cast<double>(value);
}

[[nodiscard]] unsigned long long bits(CyEntity entity) noexcept {
    return static_cast<unsigned long long>(entity);
}

/// Where the game's module, its manifest and the arena's textures are: the build tree's paths, or
/// a packaged installation's, which main() sets from the launch before anything reads them.
struct ContentPaths {
    const char* module_library = CY_FIRST_PERSON_MODULE_LIBRARY;
    const char* module_manifest = CY_FIRST_PERSON_MODULE_MANIFEST;
    /// Null: the renderer's own default, the source tree.
    const char* content_root = nullptr;
    /// A packaged game's settings.cfg, whose display a played run keeps in step; empty otherwise.
    std::string ship_settings;
};

[[nodiscard]] ContentPaths& paths() noexcept {
    static ContentPaths instance;
    return instance;
}

/// The packaged installation's paths in place of the build tree's (tools/ship/).
void use_installation(cy::ship::Launch& launch) noexcept {
    ContentPaths& out = paths();
    out.module_library = launch.library(out.module_library, "libCyGame_g0.so");
    out.module_manifest = launch.content(out.module_manifest, "module.toml");
    if (launch.packaged()) {
        out.content_root = launch.content("", ".");
        out.ship_settings = launch.settings_file().string();
    }
}

// --- Online --------------------------------------------------------------------------------------

/// `--host`, `--join` and their company: what the game is asked to do online, and where the key is.
struct NetFlags {
    sample::fps::NetOptions options;
    const char* key_file = nullptr;
    bool key_given = false;
    cy::u64 frames = 900;

    [[nodiscard]] bool hosting() const noexcept {
        return options.launch.request == CY_NET_LAUNCH_HOST;
    }
    [[nodiscard]] bool joining() const noexcept {
        return options.launch.request == CY_NET_LAUNCH_JOIN;
    }

    bool parse(int argc, char** argv, int& index) noexcept {
        const char* flag = argv[index];
        const bool valued = index + 1 < argc;
        CyNetLaunch& launch = options.launch;
        if (std::strcmp(flag, "--host") == 0) {
            launch.request = CY_NET_LAUNCH_HOST;
        } else if (std::strcmp(flag, "--join") == 0 && valued) {
            launch.request = CY_NET_LAUNCH_JOIN;
            (void)std::snprintf(launch.address, sizeof(launch.address), "%s", argv[++index]);
        } else if (std::strcmp(flag, "--port") == 0 && valued) {
            launch.port = static_cast<cy::u16>(std::strtoul(argv[++index], nullptr, 10));
        } else if (std::strcmp(flag, "--players") == 0 && valued) {
            launch.max_players = static_cast<cy::u32>(std::strtoul(argv[++index], nullptr, 10));
        } else if (std::strcmp(flag, "--key") == 0 && valued) {
            key_given = read_key(argv[++index]);
        } else if (std::strcmp(flag, "--key-file") == 0 && valued) {
            key_file = argv[++index];
        } else if (std::strcmp(flag, "--online-frames") == 0 && valued) {
            frames = std::strtoull(argv[++index], nullptr, 10);
        } else {
            return false;
        }
        return true;
    }

    /// Sixty-four hex digits into the key. False for anything else.
    bool read_key(const char* hex) noexcept {
        if (std::strlen(hex) != 64) {
            return false;
        }
        for (cy::u32 index = 0; index < 32; ++index) {
            const cy::usize at = static_cast<cy::usize>(index) * 2U;
            const char pair[3] = {hex[at], hex[at + 1U], '\0'};
            char* end = nullptr;
            options.launch.server_key[index] = static_cast<cy::u8>(std::strtoul(pair, &end, 16));
            if (end != pair + 2) {
                return false;
            }
        }
        return true;
    }

    /// A joiner's key from its file: written by the host when it started, so waited for a while.
    [[nodiscard]] bool await_key() noexcept {
        if (key_given || key_file == nullptr) {
            return key_given;
        }
        for (cy::u32 attempt = 0; attempt < 200; ++attempt) {
            if (std::FILE* file = std::fopen(key_file, "rb"); file != nullptr) {
                char hex[65] = {};
                const bool read = std::fread(hex, 1, 64, file) == 64;
                (void)std::fclose(file);
                if (read && read_key(hex)) {
                    key_given = true;
                    return true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return false;
    }

    /// Checked once everything is parsed: a join needs a key, and online play needs networking.
    [[nodiscard]] bool valid() noexcept {
#if !defined(CY_FIRST_PERSON_ONLINE)
        if (options.launch.request != CY_NET_LAUNCH_NONE) {
            std::fprintf(stderr, "first-person: this build has no networking (CY_NETWORKING)\n");
            return false;
        }
#endif
        if (joining() && !await_key()) {
            std::fprintf(stderr, "first-person: --join needs --key <hex> or a --key-file\n");
            return false;
        }
        return true;
    }
};

/// A host's public key: printed, and written where a joiner reads it.
void announce(sample::fps::FpsHost& host, const NetFlags& net) noexcept {
    if (!net.hosting()) {
        return;
    }
    cy::u8 key[32] = {};
    host.host_key(key);
    char hex[65] = {};
    for (cy::u32 index = 0; index < 32; ++index) {
        (void)std::snprintf(hex + (static_cast<cy::usize>(index) * 2U), 3, "%02x", key[index]);
    }
    std::printf(
        "fps net host port=%u key=%s\n",
        static_cast<unsigned>(net.options.launch.port == 0 ? 27016 : net.options.launch.port), hex);
    std::fflush(stdout);
    if (net.key_file != nullptr) {
        if (std::FILE* file = std::fopen(net.key_file, "wb"); file != nullptr) {
            (void)std::fwrite(hex, 1, 64, file);
            (void)std::fclose(file);
        }
    }
}

/// What an online run did: the session, and every player's standing.
void print_online(sample::fps::FpsHost& host) noexcept {
    const CyNetStatus status = host.net_status();
    const Observation::Game game = host.observe().game;
    std::printf(
        "fps online   role=%u phase=%u local=%u players=%u rtt=%u loss=%u refusal=%u tick=%llu "
        "predicted=%llu corrected=%llu replayed=%llu shots_refused=%llu in=%llu out=%llu "
        "shots=%.0f player_hits=%.0f\n",
        status.role, status.phase, status.local_player, status.players, status.round_trip_ms,
        status.loss_per_mille, status.refusal, static_cast<unsigned long long>(status.tick),
        static_cast<unsigned long long>(status.predicted),
        static_cast<unsigned long long>(status.corrected),
        static_cast<unsigned long long>(status.replayed),
        static_cast<unsigned long long>(status.shots_refused),
        static_cast<unsigned long long>(status.bytes_in),
        static_cast<unsigned long long>(status.bytes_out), wide(game.shots),
        wide(game.target_hits));
    sample::fps::FpsHost::Standing standings[8];
    const cy::u32 count = host.standings(standings);
    for (cy::u32 index = 0; index < count; ++index) {
        const auto& standing = standings[index];
        std::printf("fps standing player=%u local=%d health=%.0f kills=%.0f deaths=%.0f\n",
                    standing.player, standing.local ? 1 : 0, wide(standing.health),
                    wide(standing.kills), wide(standing.deaths));
    }
}

/// A headless online run: real-time frames, online_script.h's hands, the report.
[[nodiscard]] int run_online(sample::fps::FpsHost& host, NetFlags& net) noexcept {
    announce(host, net);
    sample::fps::OnlineScript script(host, net.hosting() ? sample::fps::OnlineScript::Role::Hunter
                                                         : sample::fps::OnlineScript::Role::Quarry);
    const auto period = std::chrono::microseconds(16'667);
    auto next = std::chrono::steady_clock::now();
    for (cy::u64 frame = 0; frame < net.frames; ++frame) {
        cy::Status ran = script.before_frame(frame);
        ran = ran ? host.frame() : ran;
        if (!ran) {
            std::fprintf(stderr, "first-person: online frame %llu failed: %s\n",
                         static_cast<unsigned long long>(frame), ran.error().message);
            return 1;
        }
        next += period;
        std::this_thread::sleep_until(next);
    }
    print_online(host);
    std::printf("fps script   online_pulls=%u\n", script.trigger_pulls());
    host.shutdown();
    return 0;
}

/// The flags of a drawn run. Parsed whatever the build, so a build without the Vulkan renderer
/// refuses `--render` by name rather than calling its flags unknown.
struct RenderFlags {
    const char* directory = nullptr;
#if defined(CY_FIRST_PERSON_RENDER)
    sample::fps::RenderOptions options = installed_render_options();

    [[nodiscard]] static sample::fps::RenderOptions installed_render_options() {
        sample::fps::RenderOptions options;
        if (paths().content_root != nullptr) {
            options.content_root = paths().content_root;
        }
        return options;
    }
#endif

    bool parse(int argc, char** argv, int& index) noexcept {
        const char* flag = argv[index];
        const bool valued = index + 1 < argc;
        if (std::strcmp(flag, "--render") == 0 && valued) {
            directory = argv[++index];
            return true;
        }
#if defined(CY_FIRST_PERSON_RENDER)
        if (std::strcmp(flag, "--width") == 0 && valued) {
            options.width = static_cast<cy::u32>(std::strtoul(argv[++index], nullptr, 10));
        } else if (std::strcmp(flag, "--height") == 0 && valued) {
            options.height = static_cast<cy::u32>(std::strtoul(argv[++index], nullptr, 10));
        } else if (std::strcmp(flag, "--video") == 0 && valued) {
            options.video_directory = argv[++index];
        } else if (std::strcmp(flag, "--video-every") == 0 && valued) {
            options.video_every = static_cast<cy::u32>(std::strtoul(argv[++index], nullptr, 10));
        } else if (std::strcmp(flag, "--upscale") == 0 && valued) {
            options.upscale = argv[++index];
        } else {
            return parse_switch(flag);
        }
        return true;
#else
        return false;
#endif
    }

#if defined(CY_FIRST_PERSON_RENDER)
    bool parse_switch(const char* flag) noexcept {
        const struct {
            const char* name;
            bool sample::fps::RenderOptions::* field;
        } kSwitches[] = {
            {"--no-gi", &sample::fps::RenderOptions::gi},
            {"--no-ao", &sample::fps::RenderOptions::ambient_occlusion},
            {"--no-shadows", &sample::fps::RenderOptions::shadows},
            {"--no-weapon-view", &sample::fps::RenderOptions::weapon_view},
            {"--no-decals", &sample::fps::RenderOptions::decals},
            {"--no-particles", &sample::fps::RenderOptions::particles},
            {"--no-flash", &sample::fps::RenderOptions::flashes},
            {"--no-validation", &sample::fps::RenderOptions::validation},
        };
        const auto* found = std::ranges::find_if(
            kSwitches, [flag](const auto& entry) { return std::strcmp(flag, entry.name) == 0; });
        if (found == std::end(kSwitches)) {
            return false;
        }
        options.*(found->field) = false;
        return true;
    }
#endif
};

void print_targets(FpsHost& host, const Observation& now) noexcept {
    for (cy::u32 index = 0; index < sample::fps::kTargetCount; ++index) {
        const sample::fps::TargetState& state = host.target(index);
        std::printf(
            "fps target   %s mode=%s hits=%.0f felt=%u points=%.0f fall=%.2f patrol=%u engage=%u "
            "flinch=%u down=%u sighted=%u at=%.2f,%.2f yaw=%.3f\n",
            sample::fps::target_spots()[index].node, sample::fps::target_mode_name(state.mode),
            wide(now.health[index].hits), state.hits_felt, wide(now.health[index].points),
            wide(state.fall), state.ticks_in[0], state.ticks_in[1], state.ticks_in[2],
            state.ticks_in[3], state.first_sighting, wide(state.feet.x), wide(state.feet.z),
            wide(state.yaw));
    }
}

void print_shots(const FpsHost& host) noexcept {
    cy::u32 index = 0;
    for (const sample::fps::ShotRecord& shot : host.shots()) {
        std::printf(
            "fps shot     %u frame=%llu kind=%u hit=%llu point=%.4f,%.4f,%.4f "
            "normal=%.3f,%.3f,%.3f distance=%.4f confirmed=%d\n",
            index++, static_cast<unsigned long long>(shot.frame), shot.kind, bits(shot.hit),
            wide(shot.point.x), wide(shot.point.y), wide(shot.point.z), wide(shot.normal.x),
            wide(shot.normal.y), wide(shot.normal.z), wide(shot.distance), shot.confirmed ? 1 : 0);
    }
}

void print_report(FpsHost& host, const sample::fps::ScriptFindings& script) noexcept {
    const Observation now = host.observe();
    const Observation::Game& game = now.game;
    std::printf(
        "fps module   behaviours=%u frames=%llu digest=%016llx pulls=%u abandoned=%u "
        "tasks=%u\n",
        host.behaviours(), static_cast<unsigned long long>(host.frames()),
        static_cast<unsigned long long>(host.digest()), script.trigger_pulls, script.abandoned,
        script.tasks);
    std::printf(
        "fps move     walk=%.3f sprint=%.3f crouch=%.3f jumps=%.0f airborne=%.0f peak=%.3f "
        "crouched=%.0f stand_refused=%.0f under_beam=%.0f at=%.3f,%.3f,%.3f grounded=%d "
        "height=%.2f\n",
        wide(game.walk_speed), wide(game.sprint_speed), wide(game.crouch_speed), wide(game.jumps),
        wide(game.airborne), wide(game.peak_height), wide(game.crouched), wide(game.stand_refused),
        wide(game.under_beam), wide(now.player.x), wide(now.player.y), wide(now.player.z),
        now.grounded ? 1 : 0, wide(now.capsule_height));
    std::printf(
        "fps weapon   shots=%.0f target_hits=%.0f prop_hits=%.0f world_hits=%.0f misses=%.0f "
        "kills=%.0f kicks=%.0f impulses=%.0f peak_recoil=%.4f aimed=%.0f peak_aim=%.3f "
        "yaw=%.3f pitch=%.3f refused=%.0f\n",
        wide(game.shots), wide(game.target_hits), wide(game.prop_hits), wide(game.world_hits),
        wide(game.misses), wide(game.kills), wide(game.kicks), wide(game.impulses),
        wide(now.peak_recoil), wide(game.aimed), wide(now.peak_aim), wide(now.yaw), wide(now.pitch),
        wide(game.refused));
    std::printf(
        "fps effects  flashes=%.0f lights_spawned=%llu lights_peak=%u bursts=%.0f sparks=%.0f "
        "played=%llu muzzle=%llu spark_plays=%llu marks=%.0f decals=%llu decals_live=%u "
        "peak_particles=%u particle_frames=%llu sounds=%.0f peak_voices=%u\n",
        wide(game.flashes), static_cast<unsigned long long>(now.lights_spawned),
        now.lights_live_peak, wide(game.bursts), wide(game.sparks),
        static_cast<unsigned long long>(now.effects_played),
        static_cast<unsigned long long>(now.muzzle_plays),
        static_cast<unsigned long long>(now.spark_plays), wide(game.marks),
        static_cast<unsigned long long>(now.decals_spawned), now.decals_live, now.peak_particles,
        static_cast<unsigned long long>(now.particle_frames), wide(game.sounds), now.peak_voices);
    print_targets(host, now);
    const sample::fps::Targets& targets = host.targets();
    std::printf("fps ai       sightings=%u traces=%u program=%016llx think=%016llx\n",
                targets.sightings(), targets.traces(),
                static_cast<unsigned long long>(targets.program_digest()),
                static_cast<unsigned long long>(targets.think_hash()));
    std::printf("fps props    moved=%.3f,%.3f,%.3f,%.3f\n", wide(now.prop_moved[0]),
                wide(now.prop_moved[1]), wide(now.prop_moved[2]), wide(now.prop_moved[3]));
    print_shots(host);
}

/// The run's arguments: the host's options, the picture's, and how many frames. False, having said
/// why, for an argument the sample does not take.
[[nodiscard]] bool parse_arguments(int argc, char** argv, sample::fps::HostOptions& options,
                                   RenderFlags& render, NetFlags& net, cy::u64& frames) noexcept {
    for (int index = 1; index < argc; ++index) {
        if (render.parse(argc, argv, index) || net.parse(argc, argv, index)) {
            continue;
        }
        if (std::strcmp(argv[index], "--no-behaviours") == 0) {
            options.behaviours = false;
        } else if (std::strcmp(argv[index], "--frames") == 0 && index + 1 < argc) {
            frames = std::strtoull(argv[++index], nullptr, 10);
        } else if (std::strcmp(argv[index], "--headless") != 0) {
            std::fprintf(stderr, "first-person: unknown argument '%s'\n", argv[index]);
            return false;
        }
    }
    // THE GI IS PRESENTATION: a run with no picture has nothing to light, and nothing the game
    // decides reads it, so a headless run leaves it off — the drawn run's game is held to it.
    options.illumination = render.directory != nullptr;
#if defined(CY_FIRST_PERSON_RENDER)
    options.illumination = options.illumination && render.options.gi;
#endif
    // Online, the peer is another process: the session keeps the machine's time.
    net.options.steady_clock = true;
    if (!net.valid()) {
        return false;
    }
    options.network = net.options;
    return true;
}

/// The picture, when the run asked for one: nothing at all otherwise, and a refusal by name in a
/// build without the Vulkan renderer.
class Picture {
public:
    /// 0 to go on, otherwise the exit code: a machine with no device skips with 0, saying so.
    [[nodiscard]] int start(FpsHost& host, const RenderFlags& render) noexcept {
        if (render.directory == nullptr) {
            return 0;
        }
#if defined(CY_FIRST_PERSON_RENDER)
        renderer_ = std::make_unique<sample::fps::FpsRenderer>(
            cy::system_allocator(cy::MemoryDomain::Renderer));
        sample::fps::RenderOptions drawn = render.options;
        drawn.directory = render.directory;
        if (const cy::Status started = renderer_->start(host, drawn); !started) {
            std::fprintf(stderr, "first-person: --render: %s\n", started.error().message);
            return started.error().code == cy::ErrorCode::Unavailable ? 0 : 1;
        }
        return 0;
#else
        (void)host;
        std::fprintf(
            stderr, "first-person: --render needs the Vulkan renderer, which this build has not\n");
        return 2;
#endif
    }

    [[nodiscard]] bool skipped(const RenderFlags& render) const noexcept {
#if defined(CY_FIRST_PERSON_RENDER)
        return render.directory != nullptr && renderer_ == nullptr;
#else
        (void)render;
        return false;
#endif
    }

    [[nodiscard]] cy::Status frame(FpsHost& host) noexcept {
#if defined(CY_FIRST_PERSON_RENDER)
        if (renderer_ != nullptr) {
            return renderer_->frame(host);
        }
#endif
        (void)host;
        return cy::ok();
    }

    void report() const noexcept {
#if defined(CY_FIRST_PERSON_RENDER)
        if (renderer_ != nullptr) {
            renderer_->print_report();
        }
#endif
    }

private:
#if defined(CY_FIRST_PERSON_RENDER)
    std::unique_ptr<sample::fps::FpsRenderer> renderer_;
#endif
};

#if defined(CY_FIRST_PERSON_PLAY)
// --- Played --------------------------------------------------------------------------------------
//
// `--play`: the arena in a window, a person at the mouse and the keyboard (or a pad), through the
// desktop play host (samples/play). The game is the same Swift module; nothing scripts it. With
// `--input-script`, the person's hands are written down and pushed through the platform, which is
// how the tests and the capture play it.

#    if defined(CY_FIRST_PERSON_RENDER)
using PlayedRenderer = sample::fps::FpsRenderer;
#    else
using PlayedRenderer = cy::play::NoRenderer;
#    endif

struct PlayFlags {
    cy::play::PlayArguments play;
    NetFlags net;
#    if defined(CY_FIRST_PERSON_RENDER)
    sample::fps::RenderOptions render = RenderFlags::installed_render_options();
#    endif
};

[[nodiscard]] bool parse_play(int argc, char** argv, PlayFlags& out) noexcept {
    out.play.options.title = "CyberEngine — first person (Esc: pause)";
#    if defined(CY_FIRST_PERSON_RENDER)
    out.render.validation = false;
#    endif
    for (int index = 1; index < argc; ++index) {
        if (cy::play::parse_play_flag(argc, argv, index, out.play) ||
            out.net.parse(argc, argv, index)) {
            continue;
        }
#    if defined(CY_FIRST_PERSON_RENDER)
        RenderFlags render;
        render.options = out.render;
        if (render.parse(argc, argv, index)) {
            out.render = render.options;
            continue;
        }
#    endif
        std::fprintf(stderr, "first-person: --play does not take '%s'\n", argv[index]);
        return false;
    }
#    if defined(CY_FIRST_PERSON_RENDER)
    out.render.validation = out.play.options.validation;
#    endif
    if (out.net.hosting()) {
        out.play.options.title = "CyberEngine — first person, hosting (Esc: pause)";
    } else if (out.net.joining()) {
        out.play.options.title = "CyberEngine — first person, joined (Esc: pause)";
    }
    cy::play::finish_play_arguments(out.play, "CyberdyneFPS", paths().ship_settings);
    return out.net.valid();
}

/// What only a played run has: the magazine, and the targets the game stood back up. A line of
/// its own, so the scripted run's report is the one it always was.
void print_played(FpsHost& host) noexcept {
    const Observation::Game game = host.observe().game;
    std::printf("fps played   ammo=%.0f reloads=%.0f dry_fires=%.0f respawns=%.0f\n",
                wide(game.ammo), wide(game.reloads), wide(game.dry_fires), wide(game.respawns));
}

/// Each captured frame as `<dir>/frame-<n>.png`.
[[nodiscard]] cy::Status write_capture(const std::string& directory, cy::u64 frame,
                                       cy::Span<const cy::u32> pixels, cy::u32 width,
                                       cy::u32 height) noexcept {
#    if defined(CY_FIRST_PERSON_RENDER)
    cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Renderer));
    if (cy::Status adopted = cy::render_test::adopt(image, pixels, width, height); !adopted) {
        return adopted;
    }
    char name[64];
    (void)std::snprintf(name, sizeof(name), "/frame-%05llu.png",
                        static_cast<unsigned long long>(frame));
    return cy::render_test::write_png((directory + name).c_str(), image);
#    else
    (void)directory;
    (void)frame;
    (void)pixels;
    (void)width;
    (void)height;
    return cy::ok();
#    endif
}

/// The renderer on the play host's device, when the run draws.
[[nodiscard]] cy::Status start_renderer(FpsHost& host, cy::play::PlayHost& play,
                                        const PlayFlags& flags,
                                        std::unique_ptr<PlayedRenderer>& out) noexcept {
    if (play.device() == nullptr) {
        return cy::ok();
    }
#    if defined(CY_FIRST_PERSON_RENDER)
    out = std::make_unique<PlayedRenderer>(cy::system_allocator(cy::MemoryDomain::Renderer));
    sample::fps::RenderOptions render = flags.render;
    render.device = play.device();
    return out->start(host, render);
#    else
    (void)host;
    (void)flags;
    (void)out;
    return cy::ok();
#    endif
}

[[nodiscard]] int run_play(int argc, char** argv) noexcept {
    PlayFlags flags;
    if (!parse_play(argc, argv, flags)) {
        return 2;
    }
    cy::play::PlayHost play(cy::system_allocator(cy::MemoryDomain::Engine));
    if (cy::Status opened = play.open(flags.play.options); !opened) {
        // NO DISPLAY OR NO DEVICE is a machine that cannot play, said so and skipped, as `--render`
        // skips; anything else is a failure.
        const bool absent = opened.error().code == cy::ErrorCode::Unavailable;
        std::printf("first-person: --play: %s%s\n", absent ? "skipped: " : "",
                    opened.error().message);
        return absent ? 0 : 1;
    }
    sample::fps::HostOptions options;
    options.module_library = paths().module_library;
    options.module_manifest = paths().module_manifest;
    options.scripted_devices = false;
    options.audio_device = play.audio_device();
#    if defined(CY_FIRST_PERSON_RENDER)
    options.illumination = play.device() != nullptr && flags.render.gi;
#    else
    options.illumination = false;
#    endif
    cy::play::PlayUi& ui = play.ui();
    options.bind_services = [&ui](cy::abi::Host& abi) { ui.bind(abi); };
    options.network = flags.net.options;
    int code = 0;
    {
        FpsHost host(cy::system_allocator(cy::MemoryDomain::World), options);
        const char* detail = "";
        std::unique_ptr<PlayedRenderer> renderer;
        cy::Status ready = host.start(&detail);
        ready = ready ? start_renderer(host, play, flags, renderer) : ready;
        cy::play::HostedGame<FpsHost, PlayedRenderer> game(host, ui, renderer.get());
        ready = ready ? play.attach(game) : ready;
        if (!ready) {
            std::fprintf(stderr, "first-person: --play: %s %s\n", detail, ready.error().message);
            return 1;
        }
        announce(host, flags.net);
        const std::string directory = flags.play.capture_directory;
        play.on_capture = [&directory](cy::u64 frame, cy::Span<const cy::u32> pixels, cy::u32 width,
                                       cy::u32 height) {
            return write_capture(directory, frame, pixels, width, height);
        };
        const cy::Expected<cy::play::PlayReport, cy::Error> report = play.run();
        if (report) {
            print_report(host, sample::fps::ScriptFindings{});
            print_played(host);
            if (host.online()) {
                print_online(host);
            }
            cy::play::print_play_report(*report);
        } else {
            std::fprintf(stderr, "first-person: --play: %s\n", report.error().message);
            code = 1;
        }
        renderer.reset();
        host.shutdown();
    }
    play.close();
    return code;
}
#endif

}  // namespace

int main(int process_argc, char** process_argv) {
    // A packaged game verifies its installation before anything else, and refuses to start when
    // it does not hold (tools/ship/include/cy/ship/launch.h). Out of a build tree this is a no-op.
    cy::ship::Launch launch;
    if (!cy::ship::start(process_argc, process_argv, cy::play::ship_spec("fps", "CyberdyneFPS"),
                         launch)) {
        return cy::ship::kRefusedExit;
    }
    use_installation(launch);
    const int argc = launch.argc();
    char** argv = launch.argv();
#if defined(CY_FIRST_PERSON_PLAY)
    if (cy::play::wants_play(argc, argv)) {
        return run_play(argc, argv);
    }
#endif
    sample::fps::HostOptions options;
    options.module_library = paths().module_library;
    options.module_manifest = paths().module_manifest;
    RenderFlags render;
    NetFlags net;
    cy::u64 frames = sample::fps::ScriptedPlayer::kFrames;
    if (!parse_arguments(argc, argv, options, render, net, frames)) {
        return 2;
    }
    FpsHost host(cy::system_allocator(cy::MemoryDomain::World), options);
    const char* detail = "";
    if (const cy::Status started = host.start(&detail); !started) {
        std::fprintf(stderr, "first-person: start failed at '%s': %s\n", detail,
                     started.error().message);
        return 1;
    }
    if (host.online()) {
        return run_online(host, net);
    }
    Picture picture;
    if (const int refused = picture.start(host, render); refused != 0 || picture.skipped(render)) {
        return refused;
    }
    sample::fps::ScriptedPlayer player(host);
    for (cy::u64 frame = 0; frame < frames; ++frame) {
        cy::Status ran = player.before_frame(frame);
        ran = ran ? host.frame() : ran;
        ran = ran ? picture.frame(host) : ran;
        if (!ran) {
            std::fprintf(stderr, "first-person: frame %llu failed: %s\n",
                         static_cast<unsigned long long>(frame), ran.error().message);
            return 1;
        }
    }
    print_report(host, player.findings());
    picture.report();
    host.shutdown();
    return 0;
}
