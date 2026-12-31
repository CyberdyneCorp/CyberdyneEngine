// SPDX-License-Identifier: MIT
// cy_sample_authored-world — a world authored in the editor, as a game.
//
//   --world <dir>        what cy_world_cook wrote; a packaged game has its own
//   --placements <file>  write every plant and patch of grass the game holds
//   --picture <file.png> draw one picture and leave: --size, --at, --look, --fov, --seconds, and
//                        --ticks to play it for that many fixed steps first
//   --moving <x,y,z>     with --picture: the eye arrives at it at so many metres a second
//   --cost <frames>      with --picture: draw that many more, say how long each took with the
//                        device's work, and write no file
//   --render-scale <n>   draw n percent of each side of the picture, 50 to 100, and upscale it, in
//                        place of what the world says
//   --sharpness <n>      sharpen an upscaled picture by n percent
//   --play               play it in a window (samples/play): its behaviours' camera, or one that
//   flies
//   --module <file>      the project's Swift module; a packaged game has its own
//   --draw-unseen        with --play: draw every picture and open no window, for --frame-log and
//                        --capture on a machine that somebody else is using
//   --state <file>       with --play: write the state the world was left in, and a digest of every
//   tick
//   --state-at <n,...>   with --state: write it to <file>.<n> too, as it is after each of those
//   ticks
//   --user-data <dir>    with --play: where the game keeps its player's files (`UserData`); without
//   it, below the player's own directory, and nowhere in a headless or a scripted run
//
//   --check              start the world without a window, say what it holds and leave, as with
//   none of
//                        the others

#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/memory/hash.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/game_backend/menu_backends.h>
#include <cy/ship/launch.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game_icon.h"
#include "golden.h"
#include "painted_plants.h"
#include "play_arguments.h"
#include "world_game.h"
#include "world_package.h"
#include "world_settings.h"
#include "world_view.h"

namespace {

using cy::Status;
using cy::u32;
using sample::authored::AuthoredWorld;
using sample::authored::Eye;
using sample::authored::WorldPlay;
using sample::authored::WorldPresence;
using sample::authored::WorldView;

constexpr const char* kTag = "cy_sample_authored-world";
/// Frames drawn before the picture is kept: the temporal filter's history.
constexpr u32 kSettle = 24;

struct Arguments {
    std::string world;
    std::string placements;
    std::string picture;
    std::string module;
    std::string state;
    std::vector<cy::u64> moments;
    /// Where the player's files are kept.
    std::string user_data;
    u32 width = 1280;
    u32 height = 720;
    /// The time the picture is of: where the clouds have drifted to and how the wind bends.
    cy::f32 seconds = 0.0F;
    /// The fixed steps the world is played for before its picture is drawn.
    u32 ticks = 0;
    /// Metres a second, and frames to time.
    cy::Vec3 moving;
    u32 cost = 0;
    bool placed = false;
    Eye eye;
    /// The player's, in place of the world's.
    cy::sample::effects::UpscaleChoice upscaling;
    cy::play::PlayArguments play;
};

/// The finite number at `text`, which `ends` follows; `text` moves past both.
[[nodiscard]] bool read_number(const char*& text, char ends, cy::f32& out) noexcept {
    char* end = nullptr;
    out = std::strtof(text, &end);
    if (end == text || *end != ends || !std::isfinite(out)) {
        return false;
    }
    text = ends == '\0' ? end : end + 1;
    return true;
}

[[nodiscard]] bool read_vector(const char* text, cy::Vec3& out) noexcept {
    return read_number(text, ',', out.x) && read_number(text, ',', out.y) &&
           read_number(text, '\0', out.z);
}

[[nodiscard]] bool read_scalar(const char* text, cy::f32& out) noexcept {
    return read_number(text, '\0', out);
}

/// An hour of steps at most.
[[nodiscard]] bool read_count(const char* text, u32& out) noexcept {
    cy::f32 count = 0.0F;
    constexpr cy::f32 kMost = 216000.0F;
    if (!read_scalar(text, count) || count < 0.0F || count > kMost) {
        return false;
    }
    out = static_cast<u32>(count);
    return true;
}

/// "110,600,1320".
[[nodiscard]] bool read_moments(const char* text, std::vector<cy::u64>& out) {
    for (;;) {
        char* end = nullptr;
        const cy::u64 moment = std::strtoull(text, &end, 10);
        if (end == text || moment == 0 || (*end != ',' && *end != '\0')) {
            return false;
        }
        out.push_back(moment);
        if (*end == '\0') {
            return true;
        }
        text = end + 1;
    }
}

/// "1280x720".
[[nodiscard]] bool read_size(const char* text, u32& width, u32& height) noexcept {
    cy::f32 across = 0.0F;
    cy::f32 down = 0.0F;
    constexpr cy::f32 kLargest = 16384.0F;
    if (!read_number(text, 'x', across) || !read_number(text, '\0', down) || across < 1.0F ||
        down < 1.0F || across > kLargest || down > kLargest) {
        return false;
    }
    width = static_cast<u32>(across);
    height = static_cast<u32>(down);
    return true;
}

/// A whole number of hundredths, `least` or more.
[[nodiscard]] bool read_percent(const char* text, u32 least, std::optional<cy::f32>& out) noexcept {
    u32 hundredths = 0;
    if (!read_count(text, hundredths) || hundredths < least || hundredths > 100U) {
        return false;
    }
    out = static_cast<cy::f32>(hundredths) / 100.0F;
    return true;
}

/// A flag and its value; false when it is neither known nor well formed.
[[nodiscard]] bool read_flag(const char* flag, const char* value, Arguments& out) noexcept {
    const auto is = [flag](const char* name) { return std::strcmp(flag, name) == 0; };
    if (is("--world")) {
        out.world = value;
    } else if (is("--placements")) {
        out.placements = value;
    } else if (is("--picture")) {
        out.picture = value;
    } else if (is("--module")) {
        out.module = value;
    } else if (is("--state")) {
        out.state = value;
    } else if (is("--user-data")) {
        out.user_data = value;
    } else if (is("--state-at")) {
        return read_moments(value, out.moments);
    } else if (is("--size")) {
        return read_size(value, out.width, out.height);
    } else if (is("--seconds")) {
        return read_scalar(value, out.seconds);
    } else if (is("--ticks")) {
        return read_count(value, out.ticks);
    } else if (is("--cost")) {
        return read_count(value, out.cost);
    } else if (is("--moving")) {
        return read_vector(value, out.moving);
    } else if (is("--render-scale")) {
        return read_percent(value, 50U, out.upscaling.scale);
    } else if (is("--sharpness")) {
        return read_percent(value, 0U, out.upscaling.sharpness);
    } else if (is("--fov")) {
        return read_scalar(value, out.eye.fov_y);
    } else if (is("--at")) {
        out.placed = true;
        return read_vector(value, out.eye.position);
    } else if (is("--look")) {
        cy::Vec3 direction;
        const bool read = read_vector(value, direction);
        out.eye.look_along(direction);
        return read;
    } else {
        return false;
    }
    return true;
}

[[nodiscard]] bool parse(int argc, char** argv, Arguments& out) noexcept {
    for (int index = 1; index < argc; ++index) {
        if (cy::play::parse_play_flag(argc, argv, index, out.play) ||
            std::strcmp(argv[index], "--check") == 0) {
            continue;
        }
        if (index + 1 >= argc || !read_flag(argv[index], argv[index + 1], out)) {
            std::fprintf(stderr, "%s: '%s' is not a flag with a value it takes\n", kTag,
                         argv[index]);
            return false;
        }
        ++index;
    }
    return true;
}

[[nodiscard]] int failed(const char* what, const cy::Error& error) noexcept {
    std::fprintf(stderr, "%s: %s: %s\n", kTag, what, error.message);
    return 1;
}

/// A plant that is not drawn is a world drawn wrongly, whatever the reason.
[[nodiscard]] Status all_placed(const AuthoredWorld& world, const WorldView& view) noexcept {
    return view.frame().foliage_drawn().placed == world.foliage.painted.plant_count()
               ? cy::ok()
               : cy::fail(cy::ErrorCode::Internal, "the frame left out some of the plants");
}

/// Of the last frame.
[[nodiscard]] u32 particles_drawn([[maybe_unused]] const WorldView& view) noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    return view.frame().vfx_particle_report().particles;
#else
    return 0;
#endif
}

[[nodiscard]] int refused(const std::string& detail, const cy::Error& error) noexcept {
    std::fprintf(stderr, "%s: the world cannot be played: %s", kTag, detail.c_str());
    // A refusal that names a node or an export already ends with its reason.
    if (detail.find(error.message) == std::string::npos) {
        std::fprintf(stderr, ": %s", error.message);
    }
    std::fputc('\n', stderr);
    return 1;
}

/// The world after `--ticks` steps with nobody at the controls.
[[nodiscard]] Status play_to(cy::input::InputServer& input, WorldPlay& play,
                             const Arguments& arguments, std::string& detail) {
    if (arguments.ticks == 0) {
        return cy::ok();
    }
    detail = "the game's input";
    Status played = cy::game_backend::start_gameplay_input(
        input, cy::system_allocator(cy::MemoryDomain::Engine));
    played = played ? play.start(arguments.world, arguments.module, detail) : played;
    constexpr cy::Nanoseconds kStep = 1'000'000'000 / 60;
    for (u32 tick = 0; played && tick < arguments.ticks; ++tick) {
        played = play.tick(static_cast<cy::Nanoseconds>(tick + 1) * kStep);
        played = played ? play.frame({1.0F / 60.0F, 0.0, false}) : played;
    }
    return played;
}

/// The frames before the picture, and the picture.
[[nodiscard]] Status draw_settled(WorldView& view, const Eye& eye, const Arguments& arguments,
                                  WorldPlay& play) noexcept {
    const bool moves = length(arguments.moving) > 0.0F;
    const u32 frames = kSettle + arguments.cost;
    // Reading the picture back is no part of what a frame costs.
    view.keep_pixels(arguments.cost == 0);
    view.time_frames(arguments.cost != 0);
    std::vector<cy::f64> costs;
    std::vector<cy::f64> device;
    for (u32 frame = 0; frame < frames; ++frame) {
        const cy::f32 before = moves ? static_cast<cy::f32>(frames - 1U - frame) / 60.0F : 0.0F;
        Eye there = eye;
        there.position = eye.position - (arguments.moving * before);
        const auto began = std::chrono::steady_clock::now();
        if (Status drawn =
                view.draw(there, arguments.seconds - before, play.presence(), play.session());
            !drawn) {
            return drawn;
        }
        if (frame >= kSettle) {
            costs.push_back(
                std::chrono::duration<cy::f64, std::milli>(std::chrono::steady_clock::now() - began)
                    .count());
            device.push_back(view.frame().frame_device_ms());
        }
    }
    if (!costs.empty()) {
        const auto say = [](const char* what, std::vector<cy::f64>& of) {
            std::ranges::sort(of);
            std::printf(" %s_median_ms=%.3f %s_p99_ms=%.3f", what, of[of.size() / 2], what,
                        of[of.size() * 99 / 100]);
        };
        std::printf("world cost frames=%zu", costs.size());
        say("device", device);
        say("frame", costs);
        std::putchar('\n');
    }
    return cy::ok();
}

[[nodiscard]] int picture(AuthoredWorld& world, const Arguments& arguments) noexcept {
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Gpu);
    (void)cy::rhi::vulkan::register_vulkan_backend();
    cy::rhi::DeviceDescription description;
    description.application_name = kTag;
    description.enable_validation = arguments.play.options.validation;
    cy::rhi::BackendSelection selection;
    const auto device = cy::rhi::create_device(allocator, "vulkan", description, selection);
    if (!device) {
        return failed("no Vulkan device on this machine", device.error());
    }
    std::string detail;
    cy::input::InputServer input(allocator);
    WorldPlay play(allocator, world, input);
    if (Status played = play_to(input, play, arguments, detail); !played) {
        cy::rhi::destroy_device(allocator, *device);
        return refused(detail, played.error());
    }
    Status drawn = cy::ok();
    cy::u64 errors = 0;
    {
        const auto view = std::make_unique<WorldView>(allocator, **device);
        view->prefer_upscaling(arguments.upscaling);
        drawn = view->start(world, arguments.world, arguments.width, arguments.height);
        const Eye eye = arguments.placed ? arguments.eye : view->first_eye();
        drawn = drawn ? draw_settled(*view, eye, arguments, play) : drawn;
        drawn = drawn ? all_placed(world, *view) : drawn;
        if (drawn && arguments.cost == 0) {
            cy::render_test::Image image(allocator);
            image.width = arguments.width;
            image.height = arguments.height;
            drawn = image.texels.append(view->frame().pixels());
            drawn = drawn ? cy::render_test::write_png(arguments.picture.c_str(), image) : drawn;
        }
        const auto& foliage = view->frame().foliage_drawn();
        std::printf(
            "world picture placed=%u plants=%u grass_patches=%u characters=%u effects=%u "
            "particles=%u\n",
            foliage.placed, foliage.plants, foliage.grass_patches, view->frame().characters(),
            play.presence().effect_count(), particles_drawn(*view));
        errors = (*device)->statistics().validation_errors;
    }
    cy::rhi::destroy_device(allocator, *device);
    if (!drawn) {
        return failed("the picture was not drawn", drawn.error());
    }
    return errors == 0 ? 0 : 1;
}

[[nodiscard]] int written(const std::string& path, const std::string& text) noexcept {
    if (std::ofstream(path, std::ios::binary) << text) {
        return 0;
    }
    std::fprintf(stderr, "%s: %s could not be written\n", kTag, path.c_str());
    return 1;
}

/// `--state` and `--state-at`.
[[nodiscard]] int write_states(const Arguments& arguments, const WorldPlay& play) {
    int code = written(arguments.state, play.state());
    for (const cy::u64 moment : arguments.moments) {
        const auto kept = play.kept().find(moment);
        if (kept == play.kept().end()) {
            std::fprintf(stderr, "%s: --state-at: the play ended before tick %llu\n", kTag,
                         static_cast<unsigned long long>(moment));
            return 1;
        }
        code |= written(arguments.state + "." + std::to_string(moment), kept->second);
    }
    return code;
}

/// `--capture`: a frame as the window showed it, the interface included.
[[nodiscard]] Status keep_frame(const std::string& directory, cy::u64 frame,
                                cy::Span<const u32> pixels, u32 width, u32 height) {
    cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Engine));
    image.width = width;
    image.height = height;
    char name[32] = {};
    (void)std::snprintf(name, sizeof(name), "/frame_%05llu.png",
                        static_cast<unsigned long long>(frame));
    const Status copied = image.texels.append(pixels);
    return copied ? cy::render_test::write_png((directory + name).c_str(), image) : copied;
}

/// The device of `--draw-unseen`, which no window gives.
class UnseenDevice {
public:
    explicit UnseenDevice(bool wanted) {
        if (!wanted) {
            return;
        }
        (void)cy::rhi::vulkan::register_vulkan_backend();
        cy::rhi::DeviceDescription description;
        description.application_name = kTag;
        cy::rhi::BackendSelection selection;
        const auto made = cy::rhi::create_device(cy::system_allocator(cy::MemoryDomain::Gpu),
                                                 "vulkan", description, selection);
        device_ = made ? *made : nullptr;
    }
    ~UnseenDevice() {
        if (device_ != nullptr) {
            cy::rhi::destroy_device(cy::system_allocator(cy::MemoryDomain::Gpu), device_);
        }
    }
    UnseenDevice(const UnseenDevice&) = delete;
    UnseenDevice& operator=(const UnseenDevice&) = delete;
    [[nodiscard]] cy::rhi::Device* get() const noexcept { return device_; }

private:
    cy::rhi::Device* device_ = nullptr;
};

/// Everything a run needs but a window: the bodies, the module, every behaviour and its exports.
[[nodiscard]] int check(AuthoredWorld& world, const Arguments& arguments) {
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Engine);
    sample::authored::WorldGame game(allocator, world, nullptr, arguments.eye, arguments.width,
                                     arguments.height);
    std::string detail;
    if (Status started = game.start(arguments.world, arguments.module, detail); !started) {
        return refused(detail, started.error());
    }
    const auto& report = game.play().session().report();
    const cy::game_backend::ProjectSound& sound = *game.play().sound().playing();
    const WorldPresence& presence = game.play().presence();
    std::printf(
        "world ready entities=%u bodies=%u behaviours=%u sources=%zu cues=%zu rigs=%u effects=%u\n",
        report.entities, report.bodies, game.play().game().count(), sound.play_voices(),
        sound.cues(), presence.rig_count(), presence.effect_count());
    return 0;
}

/// What the last frame of a played world was drawn with.
void print_drawn(const WorldView* view) {
    if (view == nullptr) {
        return;
    }
    const auto& drawn = view->frame().recorded();
    std::printf("world drawn  passes=%u draw_calls=%u draws=%u skinned_draws=%u characters=%u\n",
                drawn.passes, drawn.draw_calls, drawn.draws(), drawn.skinned_draws,
                view->frame().characters());
    const auto& sun = view->frame().sun_shadows();
    std::printf("world sun  cascades=%u texel=%.4f world_texel=%.4f bytes=%llu device_ms=%.3f\n",
                sun.cascade_count,
                static_cast<double>(sun.cascade_count > 0U ? sun.cascades[0].texel_world_size
                                                           : sun.texel_world_size),
                static_cast<double>(sun.texel_world_size),
                static_cast<unsigned long long>(view->frame().sun_shadow_bytes()),
                view->frame().sun_shadow_device_ms());
}

/// What the open window was given, and what the platform said of its icon.
void print_window(const cy::play::PlayHost& host, const cy::play::PlayOptions& options) {
    const std::string& refused = host.icon_refused();
    const std::string icon =
        refused.empty() ? std::to_string(options.icon.width) : "none (" + refused + ")";
    std::printf("world window title=\"%s\" icon=%s\n", options.title, icon.c_str());
}

[[nodiscard]] int play(AuthoredWorld& world, const Arguments& arguments) {
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Engine);
    cy::play::PlayHost host(allocator);
    if (Status opened = host.open(arguments.play.options); !opened) {
        // As the other games: a machine with no display or no device cannot play, and says so.
        if (opened.error().code == cy::ErrorCode::Unavailable) {
            std::printf("%s: --play: skipped: %s\n", kTag, opened.error().message);
            return 0;
        }
        return failed("--play", opened.error());
    }
    print_window(host, arguments.play.options);
    if (!arguments.play.capture_directory.empty()) {
        host.on_capture = [&arguments](cy::u64 frame, cy::Span<const u32> pixels, u32 across,
                                       u32 down) {
            return keep_frame(arguments.play.capture_directory, frame, pixels, across, down);
        };
    }
    const auto width = static_cast<u32>(arguments.play.options.window_width);
    const auto height = static_cast<u32>(arguments.play.options.window_height);
    const UnseenDevice unseen(arguments.play.options.draw_unseen);
    cy::rhi::Device* const device = unseen.get() != nullptr ? unseen.get() : host.device();
    const cy::u32 every = unseen.get() != nullptr ? arguments.play.options.capture_every : 0U;
    std::unique_ptr<WorldView> view;
    Status ready = cy::ok();
    Eye eye = arguments.eye;
    if (device != nullptr) {
        view = std::make_unique<WorldView>(allocator, *device);
        view->prefer_upscaling(arguments.upscaling);
        ready = view->start(world, arguments.world, width, height);
        view->keep_pixels(every != 0U);
        eye = arguments.placed ? eye : view->first_eye();
    }
    int code = 0;
    {
        sample::authored::WorldGame game(allocator, world, view.get(), eye, width, height,
                                         host.audio_device(), &host.ui());
        if (every != 0U) {
            game.on_picture = [&](cy::u64 frame, cy::Span<const u32> pixels) {
                return frame % every != 0U ? cy::ok()
                                           : keep_frame(arguments.play.capture_directory, frame,
                                                        pixels, width, height);
            };
        }
        std::string detail = "the player's files";
        cy::game_backend::UserDataDirectory files(allocator);
        if (ready && !arguments.user_data.empty()) {
            ready = files.start(arguments.user_data);
            game.play().keep_files(&files);
        }
        detail = ready ? "the picture" : detail;
        ready = ready ? game.start(arguments.world, arguments.module, detail) : ready;
        if (!arguments.state.empty()) {
            game.play().record_at(arguments.moments);
        }
        ready = ready ? host.attach(game) : ready;
        if (!ready) {
            code = refused(detail, ready.error());
        } else if (const auto report = host.run(); report) {
            cy::play::print_play_report(*report);
            print_drawn(view.get());
            code = arguments.state.empty() ? 0 : write_states(arguments, game.play());
        } else {
            code = failed("--play", report.error());
        }
    }
    view.reset();
    host.close();
    return code;
}

/// Where the game keeps its player's files. A run that nobody plays keeps none unless it is told
/// where, as it keeps no settings.
void finish_user_data(Arguments& arguments, const char* application) {
    const cy::play::PlayOptions& options = arguments.play.options;
    cy::ship::LaunchDirectories directories;
    if (arguments.user_data.empty() && !options.headless && arguments.play.input_script.empty() &&
        cy::ship::user_directories(application, directories)) {
        arguments.user_data = (directories.data / "saves").string();
    }
}

/// The window under the name and icon the package's project declares; `icon` holds the pixels.
void take_identity(cy::ship::Launch& launch, sample::authored::GameIcon& icon,
                   cy::play::PlayOptions& options) {
    using sample::authored::kIconName;
    options.title = launch.title(options.title);
    if (!launch.packaged() || launch.verification().manifest.find_content(kIconName) == nullptr) {
        return;
    }
    if (const Status loaded = load_game_icon(launch.content("", kIconName), icon); !loaded) {
        std::fprintf(stderr, "%s: the window has no icon: %s\n", kTag, loaded.error().message);
        return;
    }
    options.icon = icon.image();
}

}  // namespace

int main(int process_argc, char** process_argv) {
    cy::ship::Launch launch;
    if (!cy::ship::start(process_argc, process_argv, sample::authored::world_ship_spec(), launch)) {
        return cy::ship::kRefusedExit;
    }
    Arguments arguments;
    arguments.play.options.title = "CyberEngine — authored world (Esc: pause)";
    arguments.play.options.srgb_picture = true;
    if (!parse(launch.argc(), launch.argv(), arguments)) {
        return 2;
    }
    if (launch.packaged()) {
        arguments.world = launch.content("", "world");
        arguments.module = launch.library("", sample::authored::kModuleLibrary);
    }
    sample::authored::GameIcon icon;
    take_identity(launch, icon, arguments.play.options);
    cy::play::finish_play_arguments(
        arguments.play, launch.application(),
        launch.packaged() ? launch.settings_file().string() : std::string());

    finish_user_data(arguments, launch.application());

    std::string detail;
    const auto world = sample::authored::load_package(
        cy::system_allocator(cy::MemoryDomain::Engine), arguments.world, detail);
    if (!world) {
        std::fprintf(stderr, "%s: %s: %s\n", kTag, detail.c_str(), world.error().message);
        return 1;
    }
    AuthoredWorld& loaded = **world;
    const std::string placements =
        sample::authored::describe_placements(loaded.foliage.painted, loaded.foliage.keys.span());
    std::printf(
        "world loaded plants=%u species=%zu clusters=%zu files=%zu placements=%016llx\n",
        loaded.foliage.painted.plant_count(), loaded.foliage.keys.size(),
        loaded.foliage.painted.clusters().size(), loaded.files.size(),
        static_cast<unsigned long long>(cy::hash_bytes(placements.data(), placements.size(), 0)));
    if (!arguments.placements.empty() && written(arguments.placements, placements) != 0) {
        return 1;
    }
    if (!arguments.picture.empty()) {
        return picture(loaded, arguments);
    }
    return arguments.play.play ? play(loaded, arguments) : check(loaded, arguments);
}
