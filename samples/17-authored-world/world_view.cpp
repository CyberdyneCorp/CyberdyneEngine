// SPDX-License-Identifier: MIT
#include "world_view.h"

#include <cy/terrain/detail.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "authored_components.h"

namespace sample::authored {
namespace {

using cy::Status;
using cy::Vec3;
namespace ser = cy::scene::serialization;
namespace window = cy::sample::editor_window;

[[nodiscard]] Vec3 terrain_origin(const ser::World& world) noexcept {
    for (const ser::WorldNode& node : world.nodes()) {
        if (node.live && window::ComponentReader(world, node, "TerrainAuthoring").present()) {
            cy::Transform placed;
            (void)ser::world_transform_of(world, node, placed);
            return placed.translation;
        }
    }
    return Vec3{0.0F, 0.0F, 0.0F};
}

[[nodiscard]] bool has_light(const ser::World& world) noexcept {
    return std::ranges::any_of(world.nodes(), [&](const ser::WorldNode& node) {
        return node.live && window::ComponentReader(world, node, "LightSource").present();
    });
}

}  // namespace

Status light_by(window::AuthoredFrame& frame, window::AuthoredGiWorld* gi, Vec3 eye,
                bool studio_light) noexcept {
    if (gi == nullptr || !frame.global_illumination_supported()) {
        return frame.set_global_illumination(nullptr);
    }
    // As the editor's viewport does: the GI's sky is the ambient that it takes the place of.
    gi->set_sky_radiance(frame.ambient_radiance(studio_light));
    window::AuthoredGi lit;
    if (!gi->lights_frame() || !gi->advance(eye, lit)) {
        return frame.set_global_illumination(nullptr);
    }
    return frame.set_global_illumination(&lit);
}

Vec3 Eye::forward() const noexcept {
    return Vec3{std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

void Eye::look_along(Vec3 direction) noexcept {
    const Vec3 unit = cy::normalize(direction);
    yaw = std::atan2(unit.x, -unit.z);
    pitch = std::asin(std::clamp(unit.y, -1.0F, 1.0F));
}

Status WorldView::start(const AuthoredWorld& world, const std::string& directory, cy::u32 width,
                        cy::u32 height) noexcept {
    world_ = &world;
    project_ = directory + "/" + kProjectName;
    studio_light_ = !has_light(world.world);
    frame_.set_playing(true);
    frame_.use_engine_content(directory, directory + "/" + kPlantsName);
    if (Status ready = frame_.initialize(width, height, project_.c_str()); !ready) {
        return ready;
    }
    if (Status ready = frame_.add_overlay(selection_); !ready) {
        return ready;
    }
    if (Status ready = played_.add_to(frame_); !ready) {
        return ready;
    }
    if (Status ready = frame_.prepare_world(world.world); !ready) {
        return ready;
    }
    // The editor draws an object whose material is broken in magenta. A game does not start.
    if (!frame_.material_problems().empty()) {
        const window::MaterialProblem& problem = *frame_.material_problems().begin();
        std::fprintf(stderr, "'%s' cannot be drawn with %s\n", problem.object.c_str(),
                     problem.material.c_str());
        return cy::fail(cy::ErrorCode::InvalidArgument, problem.reason);
    }
    if (Status ready = frame_.set_terrain(&world.ground.snapshot, world.ground.region.extent, 1);
        !ready) {
        return ready;
    }
    if (Status ready = frame_.set_foliage(&world.foliage.painted, world.foliage.keys.span());
        !ready) {
        return ready;
    }
    if (window::names_global_illumination(world.world) && frame_.global_illumination_supported()) {
        gi_ = std::make_unique<window::AuthoredGiWorld>(*allocator_, project_);
        gi_->bind(&world.world);
        // Read here, where a game loads. It is lit with the first picture, which knows what the
        // player sees of the world.
        gi_->prepare();
    }
    return cy::ok();
}

Status WorldView::draw(const Eye& eye, cy::f32 seconds, WorldPresence& presence) noexcept {
    frame_.set_animated_nodes(
        presence.posed(eye.position, cy::terrain::pixels_per_radian(frame_.height(), eye.fov_y),
                       frame_.hidden_nodes()));
    cy::sample::first_light::Camera camera;
    camera.position[0] = static_cast<cy::f64>(eye.position.x);
    camera.position[1] = static_cast<cy::f64>(eye.position.y);
    camera.position[2] = static_cast<cy::f64>(eye.position.z);
    camera.forward = eye.forward();
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fov_y_radians = eye.fov_y;
    frame_.look_through(eye.camera);
    // Whatever moves the view of a game, it is the view of the world's camera.
    frame_.see_as(0);
    if (gi_ != nullptr) {
        const auto began = std::chrono::steady_clock::now();
        // What this picture draws of the world is what lights it.
        (void)gi_->follow(frame_.hidden_nodes());
        const auto followed = std::chrono::steady_clock::now();
        if (Status lit = light_by(frame_, gi_.get(), eye.position, studio_light_); !lit) {
            return lit;
        }
        using Milliseconds = std::chrono::duration<cy::f64, std::milli>;
        gi_follow_ms_ = Milliseconds(followed - began).count();
        gi_update_ms_ = Milliseconds(std::chrono::steady_clock::now() - followed).count();
    }
    const Status drawn =
        frame_.render(world_->world, camera, studio_light_, nullptr, seconds, presence.effects());
    name_unshadowed_spots();
    return drawn;
}

void WorldView::name_unshadowed_spots() noexcept {
    const auto spots = frame_.unshadowed_spots();
    for (; unshadowed_spots_named_ < spots.size(); ++unshadowed_spots_named_) {
        std::fprintf(stderr, "'%s' casts no shadow: %s\n",
                     spots[unshadowed_spots_named_].object.c_str(),
                     window::unshadowed_reason(spots[unshadowed_spots_named_]));
    }
}

Eye WorldView::first_eye() const noexcept {
    Eye eye;
    cy::sample::first_light::Camera camera;
    if (window::AuthoredFrame::scene_camera(world_->world, 0, camera)) {
        eye.position =
            Vec3{static_cast<cy::f32>(camera.position[0]), static_cast<cy::f32>(camera.position[1]),
                 static_cast<cy::f32>(camera.position[2])};
        eye.look_along(camera.forward);
        eye.fov_y = camera.fov_y_radians;
        return eye;
    }
    const cy::f32 extent = world_->ground.region.extent;
    cy::f32 top = 0.0F;
    for (const cy::terrain::RegionTile& tile : world_->ground.snapshot.tiles) {
        top = std::max(top, tile.high);
    }
    eye.position =
        terrain_origin(world_->world) + Vec3{extent * 0.5F, top + (extent * 0.08F), extent * 0.95F};
    eye.pitch = -0.15F;
    return eye;
}

}  // namespace sample::authored
