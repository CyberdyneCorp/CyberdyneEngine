// SPDX-License-Identifier: MIT
#include "play_camera.h"

#include <cy/core/math/scalar.h>
#include <cy/core/values/name.h>
#include <cy/game_backend/trunk_colliders.h>

#include <cmath>
#include <numbers>
#include <utility>

namespace cy::game_backend {
namespace {

/// The distances `setTarget` maps onto the rig's one zoom: at the eye, to well above a map.
constexpr f32 kNearest = 0.0F;
constexpr f32 kFarthest = 60.0F;
constexpr f32 kProbeRadius = 0.2F;
constexpr f32 kFieldOfView = 1.0821F;  // 62 degrees

[[nodiscard]] camera::RigNodeDesc node(const char* id, const char* input,
                                       camera::RigNodeKind kind) noexcept {
    camera::RigNodeDesc desc;
    desc.id = Name::intern(id);
    desc.input = input == nullptr ? Name{} : Name::intern(input);
    desc.kind = kind;
    return desc;
}

[[nodiscard]] Status define_orbit(camera::RigDefinition& definition) noexcept {
    using camera::RigNodeKind;
    definition.name = Name::intern("authored-play");
    camera::RigNodeDesc target = node("target", nullptr, RigNodeKind::Target);
    target.target.anchor_half_life = 0.035F;
    camera::RigNodeDesc orbit = node("orbit", "target", RigNodeKind::Orbit);
    orbit.orbit.near_distance = kNearest;
    orbit.orbit.far_distance = kFarthest;
    orbit.orbit.min_pitch_radians = -1.5F;
    orbit.orbit.max_pitch_radians = 1.5F;
    orbit.orbit.distance_half_life = 0.0F;
    camera::RigNodeDesc collide = node("collide", "orbit", RigNodeKind::Collision);
    collide.collision.probe_radius = kProbeRadius;
    collide.collision.collision_response = camera::CollisionResponse::PullIn;
    collide.collision.occlusion_response = camera::CollisionResponse::FadeObstacle;
    collide.collision.recovery_half_life = 0.3F;
    camera::RigNodeDesc lens = node("lens", "collide", RigNodeKind::Lens);
    lens.lens.near_value = kFieldOfView;
    lens.lens.far_value = kFieldOfView;
    lens.lens.near_plane = 0.1F;
    const camera::RigNodeDesc nodes[] = {target, orbit, collide, lens,
                                         node("output", "lens", RigNodeKind::Output)};
    for (const camera::RigNodeDesc& each : nodes) {
        if (Status added = definition.nodes.push_back(each); !added) {
            return added;
        }
    }
    return ok();
}

[[nodiscard]] f32 wrapped(f32 angle) noexcept {
    return std::remainder(angle, 2.0F * std::numbers::pi_v<f32>);
}

}  // namespace

Status PlayCamera::start(physics::PhysicsServer& server, physics::WorldHandle world) noexcept {
    if (!configured_) {
        Status ready = server_.configure(camera::CameraServerConfig{});
        ready = ready ? server_.initialize() : ready;
        if (!ready) {
            return ready;
        }
        configured_ = true;
    }
    camera::RigDefinition orbit(*allocator_);
    if (Status defined = define_orbit(orbit); !defined) {
        return defined;
    }
    const auto definition = server_.create_definition(orbit);
    if (!definition) {
        return make_unexpected(definition.error());
    }
    definition_ = *definition;
    const auto rig = server_.create_rig(definition_, camera::RigConfig{});
    if (!rig) {
        return make_unexpected(rig.error());
    }
    rig_ = *rig;
    revision_ = 0;
    yaw_ = 0.0F;
    pitch_ = 0.0F;
    camera::TargetBinding origin;
    origin.kind = camera::TargetKind::Position;
    if (Status bound = server_.set_target(rig_, origin); !bound) {
        return bound;
    }
    auto collision = make_unique<CameraCollisionResolver>(*allocator_, *allocator_, server, world);
    if (!collision) {
        return make_unexpected(collision.error());
    }
    collision_ = std::move(*collision);
    physics::CollisionFilter solid;
    solid.mask = ~(1U << kTrunkLayer);
    collision_->set_filter(solid);
    set_viewport(viewport_.width, viewport_.height);
    // Once before any behaviour runs: `Camera.active()` answers with an evaluated camera.
    return evaluate(0.0F, {});
}

void PlayCamera::stop() noexcept {
    collision_.reset();
    adapter_.clear_primary_view();
    server_.destroy_rig(rig_);
    server_.destroy_definition(definition_);
    rig_ = camera::RigHandle{};
    definition_ = camera::DefinitionHandle{};
}

void PlayCamera::set_viewport(u32 width, u32 height) noexcept {
    viewport_.width = width;
    viewport_.height = height;
    camera::RenderViewRequest request;
    request.viewport = viewport_;
    adapter_.set_primary_view(rig_, request);
}

Status PlayCamera::apply_framing() noexcept {
    const CameraAdapter::Framing* framing = adapter_.framing(rig_);
    if (framing == nullptr || framing->revision == revision_) {
        return ok();
    }
    // The rig takes a look as a change of angle, and a request names the angle itself.
    camera::CameraIntent intent;
    intent.look = Vec2{wrapped(framing->yaw - yaw_), framing->pitch - pitch_};
    intent.zoom = math::clamp((framing->distance - kNearest) / (kFarthest - kNearest), 0.0F, 1.0F);
    intent.zoom_set = true;
    revision_ = framing->revision;
    yaw_ = framing->yaw;
    pitch_ = framing->pitch;
    return server_.apply_intent(rig_, intent);
}

Status PlayCamera::evaluate(f32 seconds, Span<const camera::TargetSample> targets) noexcept {
    server_.begin_frame();
    camera::EvaluationContext context;
    context.delta_seconds = seconds;
    context.aspect = static_cast<f32>(viewport_.width) / static_cast<f32>(viewport_.height);
    context.targets = targets;
    const auto evaluated = server_.evaluate(rig_, context);
    return evaluated ? ok() : Status{make_unexpected(evaluated.error())};
}

Status PlayCamera::frame(f32 seconds, Span<const camera::TargetSample> targets,
                         Span<const physics::BodyHandle> characters) noexcept {
    Status done = apply_framing();
    done = done ? evaluate(seconds, targets) : done;
    if (!done || driven() == nullptr) {
        return done;
    }
    done = collision_->set_ignored(characters);
    return done ? collision_->resolve(server_) : done;
}

const camera::EvaluatedCamera* PlayCamera::driven() const noexcept {
    const camera::EvaluatedCamera* evaluated = server_.evaluated(rig_);
    const bool asked =
        evaluated != nullptr && (evaluated->pose_overridden || adapter_.framing(rig_) != nullptr);
    return asked ? evaluated : nullptr;
}

}  // namespace cy::game_backend
