// SPDX-License-Identifier: MIT
// cy_world_viewport_picture — a packaged world as the editor's viewport draws it, for
// smoke.packaged_materials to compare with the game's own `--picture`: the frame with the shader
// compiler in it, reading the graphs of the project and not what the package stored.
//
//   cy_world_viewport_picture <package dir> <project dir> <plants> <eye> <direction> <seconds>
//                             <width> <height> <out.png>

#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/memory/system_allocator.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

// The game's, and not the editor window's file of the same name.
#include "../world_view.h"
#include "authored_frame.h"
#include "golden.h"
#include "world_package.h"

namespace {

using cy::Status;
using cy::u32;
using cy::sample::editor_window::AuthoredFrame;

/// As the game's `--picture`.
constexpr u32 kSettle = 24;

struct Shot {
    cy::sample::first_light::Camera camera;
    cy::f32 seconds = 0.0F;
    u32 width = 0;
    u32 height = 0;
    std::string out;
};

[[nodiscard]] bool read_vector(const char* text, cy::f32 (&out)[3]) noexcept {
    for (int lane = 0; lane < 3; ++lane) {
        char* end = nullptr;
        out[lane] = std::strtof(text, &end);
        if (end == text || *end != (lane < 2 ? ',' : '\0')) {
            return false;
        }
        text = end + 1;
    }
    return true;
}

[[nodiscard]] Status draw(AuthoredFrame& frame, const sample::authored::AuthoredWorld& world,
                          const std::string& project, const std::string& plants, const Shot& shot) {
    frame.use_engine_content(CY_ENGINE_ROOT, plants);
    Status drawn = frame.initialize(shot.width, shot.height, project.c_str());
    drawn = drawn ? frame.prepare_world(world.world) : drawn;
    for (const auto& problem : frame.material_problems()) {
        std::fprintf(stderr, "%s: %s: %s\n", problem.object.c_str(), problem.material.c_str(),
                     problem.reason);
        return cy::fail(cy::ErrorCode::InvalidArgument, "a material was not drawn");
    }
    drawn =
        drawn ? frame.set_terrain(&world.ground.snapshot, world.ground.region.extent, 1) : drawn;
    drawn = drawn ? frame.set_foliage(&world.foliage.painted, world.foliage.keys.span()) : drawn;
    cy::sample::editor_window::AuthoredGiWorld gi(cy::system_allocator(cy::MemoryDomain::Renderer),
                                                  project);
    gi.bind(&world.world);
    const bool lit = cy::sample::editor_window::names_global_illumination(world.world);
    const cy::Vec3 eye{static_cast<cy::f32>(shot.camera.position[0]),
                       static_cast<cy::f32>(shot.camera.position[1]),
                       static_cast<cy::f32>(shot.camera.position[2])};
    for (u32 index = 0; drawn && index < kSettle; ++index) {
        drawn = sample::authored::light_by(frame, lit ? &gi : nullptr, eye, false);
        drawn =
            !drawn ? drawn : frame.render(world.world, shot.camera, false, nullptr, shot.seconds);
    }
    // The frame outlives the GI that it was lit by.
    const Status let_go = frame.set_global_illumination(nullptr);
    drawn = drawn ? let_go : drawn;
    if (!drawn) {
        return drawn;
    }
    cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Gpu));
    image.width = shot.width;
    image.height = shot.height;
    drawn = image.texels.append(frame.pixels());
    return drawn ? cy::render_test::write_png(shot.out.c_str(), image) : drawn;
}

}  // namespace

int main(int argc, char** argv) {
    Shot shot;
    cy::f32 eye[3] = {};
    cy::f32 direction[3] = {};
    if (argc != 10 || !read_vector(argv[4], eye) || !read_vector(argv[5], direction)) {
        std::fprintf(stderr, "cy_world_viewport_picture: nine arguments; see its source\n");
        return 2;
    }
    for (int lane = 0; lane < 3; ++lane) {
        shot.camera.position[lane] = static_cast<cy::f64>(eye[lane]);
    }
    // Through the game's own yaw and pitch, which round.
    sample::authored::Eye look;
    look.look_along(cy::Vec3{direction[0], direction[1], direction[2]});
    shot.camera.forward = look.forward();
    shot.camera.up = cy::Vec3{0.0F, 1.0F, 0.0F};
    shot.camera.fov_y_radians = 1.0F;
    shot.seconds = std::strtof(argv[6], nullptr);
    shot.width = static_cast<u32>(std::strtoul(argv[7], nullptr, 10));
    shot.height = static_cast<u32>(std::strtoul(argv[8], nullptr, 10));
    shot.out = argv[9];

    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Gpu);
    std::string detail;
    const auto world = sample::authored::load_package(allocator, argv[1], detail);
    if (!world) {
        std::fprintf(stderr, "%s: %s\n", detail.c_str(), world.error().message);
        return 1;
    }
    (void)cy::rhi::vulkan::register_vulkan_backend();
    cy::rhi::DeviceDescription description;
    description.application_name = "cy_world_viewport_picture";
    cy::rhi::BackendSelection selection;
    const auto device = cy::rhi::create_device(allocator, "vulkan", description, selection);
    if (!device) {
        std::fprintf(stderr, "no Vulkan device on this machine: %s\n", device.error().message);
        return 1;
    }
    Status drawn = cy::ok();
    {
        const auto frame = std::make_unique<AuthoredFrame>(allocator, **device);
        drawn = draw(*frame, **world, argv[2], argv[3], shot);
    }
    cy::rhi::destroy_device(allocator, *device);
    if (!drawn) {
        std::fprintf(stderr, "%s\n", drawn.error().message);
        return 1;
    }
    return 0;
}
