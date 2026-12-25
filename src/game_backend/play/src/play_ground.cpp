// SPDX-License-Identifier: MIT
#include "play_ground.h"

#include <cy/servers/physics/body.h>
#include <cy/servers/physics/shapes.h>

namespace cy::game_backend {

Status PlayGround::start(physics::PhysicsServer& server, physics::WorldHandle world,
                         const terrain::RegionSnapshot& surface, Vec3 origin,
                         ecs::Entity owner) noexcept {
    stop();
    if (surface.indices.empty()) {
        return ok();
    }
    physics::ShapeDescription triangles;
    triangles.type = physics::ShapeType::TriangleMesh;
    triangles.vertices = surface.positions.data();
    triangles.vertex_count = static_cast<u32>(surface.positions.size());
    triangles.indices = surface.indices.data();
    triangles.index_count = static_cast<u32>(surface.indices.size());
    const auto shape = server.create_shape(triangles);
    if (!shape) {
        return make_unexpected(shape.error());
    }
    server_ = &server;
    shape_ = *shape;
    physics::ColliderDescription collider;
    collider.shape = shape_;
    physics::BodyDescription description;
    description.motion = physics::MotionType::Static;
    description.transform = Transform::from_translation(origin);
    description.colliders = &collider;
    description.collider_count = 1;
    description.user_data = owner.bits();
    const auto body = server.create_body(world, description);
    if (!body) {
        stop();
        return make_unexpected(body.error());
    }
    body_ = *body;
    return ok();
}

void PlayGround::stop() noexcept {
    if (server_ == nullptr) {
        return;
    }
    if (!body_.is_null()) {
        (void)server_->destroy_body(body_);
    }
    (void)server_->destroy_shape(shape_);
    server_ = nullptr;
    shape_ = physics::ShapeHandle{};
    body_ = physics::BodyHandle{};
}

}  // namespace cy::game_backend
