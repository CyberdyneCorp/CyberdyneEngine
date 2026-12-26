// SPDX-License-Identifier: MIT
#include <cy/game_backend/trunk_colliders.h>

#include <cy/core/math/quat.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/transform.h>
#include <cy/servers/physics/body.h>
#include <cy/servers/physics/shapes.h>

namespace cy::game_backend {
namespace {

/// Below this a segment has no direction to stand a capsule along.
constexpr f32 kShortestSegment = 0.001F;

/// Where a cell's body stands: the middle of its trunks, so their places are kept near zero.
[[nodiscard]] Vec3 middle_of(Span<const TrunkSegment> trunks) noexcept {
    Aabb box = Aabb::empty();
    for (const TrunkSegment& trunk : trunks) {
        box.grow(trunk.foot);
        box.grow(trunk.top);
    }
    return box.center();
}

}  // namespace

Status TrunkColliders::start(physics::PhysicsServer& server, physics::WorldHandle world,
                             const TrunkStand& stand, Vec3 origin,
                             Span<const u64> owners) noexcept {
    stop();
    server_ = &server;
    bodies_.reserve(stand.cells.size());
    const Span<const TrunkSegment> all{stand.segments.data(), stand.segments.size()};
    for (const TrunkCell& cell : stand.cells) {
        const bool whole = cell.species < owners.size() && cell.count > 0 &&
                           cell.first <= all.size() && cell.count <= all.size() - cell.first;
        const Status added =
            whole
                ? add_cell(world, all.subspan(cell.first, cell.count), origin, owners[cell.species])
                : fail(ErrorCode::InvalidArgument, "a cell of trunks names what is not there");
        if (!added) {
            stop();
            return added;
        }
    }
    return ok();
}

Status TrunkColliders::add_cell(physics::WorldHandle world, Span<const TrunkSegment> trunks,
                                Vec3 origin, u64 owner) noexcept {
    const Vec3 middle = middle_of(trunks);
    std::vector<physics::ColliderDescription> colliders;
    colliders.reserve(trunks.size());
    Status made = ok();
    for (const TrunkSegment& trunk : trunks) {
        const Vec3 along = trunk.top - trunk.foot;
        const f32 metres = length(along);
        if (!(metres >= kShortestSegment)) {
            made = fail(ErrorCode::InvalidArgument, "a trunk has no height");
            break;
        }
        physics::ShapeDescription capsule;
        capsule.type = physics::ShapeType::Capsule;
        capsule.radius = trunk.radius;
        capsule.half_height = metres * 0.5F;
        const auto shape = server_->create_shape(capsule);
        if (!shape) {
            made = make_unexpected(shape.error());
            break;
        }
        physics::ColliderDescription collider;
        collider.shape = *shape;
        collider.local = Transform::from_translation(((trunk.foot + trunk.top) * 0.5F) - middle);
        collider.local.rotation = Quat::from_to(Vec3{0.0F, 1.0F, 0.0F}, along / metres);
        collider.filter.layer = kTrunkLayer;
        colliders.push_back(collider);
    }
    if (made) {
        physics::BodyDescription description;
        description.motion = physics::MotionType::Static;
        description.transform = Transform::from_translation(origin + middle);
        description.colliders = colliders.data();
        description.collider_count = static_cast<u32>(colliders.size());
        description.user_data = owner;
        const auto body = server_->create_body(world, description);
        if (body) {
            bodies_.push_back(*body);
        } else {
            made = make_unexpected(body.error());
        }
    }
    // The body holds its shapes.
    for (const physics::ColliderDescription& collider : colliders) {
        (void)server_->destroy_shape(collider.shape);
    }
    return made;
}

void TrunkColliders::stop() noexcept {
    for (const physics::BodyHandle body : bodies_) {
        (void)server_->destroy_body(body);
    }
    bodies_.clear();
    server_ = nullptr;
}

}  // namespace cy::game_backend
