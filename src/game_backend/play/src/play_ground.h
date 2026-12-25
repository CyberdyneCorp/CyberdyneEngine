// SPDX-License-Identifier: MIT
#pragma once
// The sculpted terrain as one static body: the triangles that are drawn, so a road is as solid as
// it looks and a hole is open to its edge. A height field drops every quad that touches a hole's
// samples, which leaves a rim that is drawn and not solid.

#include <cy/core/base/expected.h>
#include <cy/ecs/entity.h>
#include <cy/servers/physics/server.h>
#include <cy/terrain/region.h>

namespace cy::game_backend {

class PlayGround {
public:
    /// `owner` is the terrain's entity: what a contact and a character's ground name.
    [[nodiscard]] Status start(physics::PhysicsServer& server, physics::WorldHandle world,
                               const terrain::RegionSnapshot& surface, Vec3 origin,
                               ecs::Entity owner) noexcept;
    void stop() noexcept;
    [[nodiscard]] physics::BodyHandle body() const noexcept { return body_; }

private:
    physics::PhysicsServer* server_ = nullptr;
    physics::ShapeHandle shape_;
    physics::BodyHandle body_;
};

}  // namespace cy::game_backend
