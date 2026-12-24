// SPDX-License-Identifier: MIT
// cy_sample_authored-world — a world authored in the editor, as a game.
//
//   --world <dir>        what cy_world_cook wrote; a packaged game has its own
//   --placements <file>  write every plant and patch of grass the game holds
//   --picture <file.png> draw one picture and leave: --size, --at, --look, --fov
//   --play               fly through it in a window (samples/play)
//
//   --check              load the world, say what it holds and leave, as with none of the others

#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/memory/hash.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ship/launch.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

#include "golden.h"
#include "painted_plants.h"
#include "play_arguments.h"
#include "ship_settings.h"
#include "world_game.h"
#include "world_package.h"
#include "world_view.h"

namespace {

using cy::Status;
using cy::u32;
using sample::authored::AuthoredWorld;
using sample::authored::Eye;
using sample::authored::WorldView;

constexpr const char* kTag = "cy_sample_authored-world";
/// Frames drawn before the picture is kept: the temporal filter's history.
constexpr u32 kSettle = 24;

struct Arguments {
    std::string world;
    std::string placements;
    std::string picture;
    u32 width = 1280;
    u32 height = 720;
    /// The time the picture is of: where the clouds have drifted to and how the wind bends.
    cy::f32 seconds = 0.0F;
    bool placed = false;
    Eye eye;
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

/// A flag and its value; false when it is neither known nor well formed.
[[nodiscard]] bool read_flag(const char* flag, const char* value, Arguments& out) noexcept {
    const auto is = [flag](const char* name) { return std::strcmp(flag, name) == 0; };
    if (is("--world")) {
        out.world = value;
    } else if (is("--placements")) {
        out.placements = value;
    } else if (is("--picture")) {
        out.picture = value;
    } else if (is("--size")) {
        return read_size(value, out.width, out.height);
    } else if (is("--seconds")) {
        return read_scalar(value, out.seconds);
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

[[nodiscard]] int picture(const AuthoredWorld& world, const Arguments& arguments) noexcept {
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
    Status drawn = cy::ok();
    cy::u64 errors = 0;
    {
        const auto view = std::make_unique<WorldView>(allocator, **device);
        drawn = view->start(world, arguments.world, arguments.width, arguments.height);
        const Eye eye = arguments.placed ? arguments.eye : view->first_eye();
        for (u32 frame = 0; drawn && frame < kSettle; ++frame) {
            drawn = view->draw(eye, arguments.seconds);
        }
        drawn = drawn ? all_placed(world, *view) : drawn;
        if (drawn) {
            cy::render_test::Image image(allocator);
            image.width = arguments.width;
            image.height = arguments.height;
            drawn = image.texels.append(view->frame().pixels());
            drawn = drawn ? cy::render_test::write_png(arguments.picture.c_str(), image) : drawn;
        }
        const auto& foliage = view->frame().foliage_drawn();
        std::printf("world picture placed=%u plants=%u grass_patches=%u\n", foliage.placed,
                    foliage.plants, foliage.grass_patches);
        errors = (*device)->statistics().validation_errors;
    }
    cy::rhi::destroy_device(allocator, *device);
    if (!drawn) {
        return failed("the picture was not drawn", drawn.error());
    }
    return errors == 0 ? 0 : 1;
}

[[nodiscard]] int play(const AuthoredWorld& world, const Arguments& arguments) noexcept {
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
    const auto width = static_cast<u32>(arguments.play.options.window_width);
    const auto height = static_cast<u32>(arguments.play.options.window_height);
    std::unique_ptr<WorldView> view;
    Status ready = cy::ok();
    Eye eye = arguments.eye;
    if (host.device() != nullptr) {
        view = std::make_unique<WorldView>(allocator, *host.device());
        ready = view->start(world, arguments.world, width, height);
        eye = arguments.placed ? eye : view->first_eye();
    }
    sample::authored::WorldGame game(allocator, view.get(), eye, width, height);
    ready = ready ? game.start(allocator) : ready;
    ready = ready ? host.attach(game) : ready;
    int code = 0;
    if (!ready) {
        code = failed("--play", ready.error());
    } else if (const auto report = host.run(); report) {
        cy::play::print_play_report(*report);
    } else {
        code = failed("--play", report.error());
    }
    view.reset();
    host.close();
    return code;
}

}  // namespace

int main(int process_argc, char** process_argv) {
    cy::ship::Launch launch;
    if (!cy::ship::start(process_argc, process_argv, cy::play::ship_spec("world", "CyberdyneWorld"),
                         launch)) {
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
    }
    cy::play::finish_play_arguments(
        arguments.play, "CyberdyneWorld",
        launch.packaged() ? launch.settings_file().string() : std::string());

    std::string detail;
    const auto world = sample::authored::load_package(
        cy::system_allocator(cy::MemoryDomain::Engine), arguments.world, detail);
    if (!world) {
        std::fprintf(stderr, "%s: %s: %s\n", kTag, detail.c_str(), world.error().message);
        return 1;
    }
    const AuthoredWorld& loaded = **world;
    const std::string placements =
        sample::authored::describe_placements(loaded.foliage.painted, loaded.foliage.keys.span());
    std::printf(
        "world loaded plants=%u species=%zu clusters=%zu files=%zu placements=%016llx\n",
        loaded.foliage.painted.plant_count(), loaded.foliage.keys.size(),
        loaded.foliage.painted.clusters().size(), loaded.files.size(),
        static_cast<unsigned long long>(cy::hash_bytes(placements.data(), placements.size(), 0)));
    if (!arguments.placements.empty() &&
        !(std::ofstream(arguments.placements, std::ios::binary) << placements)) {
        std::fprintf(stderr, "%s: %s could not be written\n", kTag, arguments.placements.c_str());
        return 1;
    }
    if (!arguments.picture.empty()) {
        return picture(loaded, arguments);
    }
    return arguments.play.play ? play(loaded, arguments) : 0;
}
