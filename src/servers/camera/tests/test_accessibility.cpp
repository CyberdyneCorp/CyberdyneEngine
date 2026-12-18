// SPDX-License-Identifier: MIT
// `camera-system` — "Camera settings and accessibility": motion reduction and auto-centre.
//
// "**WHEN** motion reduction is enabled **THEN** shake, head motion, and camera acceleration SHALL
// all respond." Three things, one switch: each is measured here twice — once under the default
// settings and once with `CameraSettings::reduce_motion` — over the same inputs, so the only
// difference between the two runs is the setting.
//
// The sensitivity half of the requirement ("applied once in the pipeline") is
// `integration.camera_input`, which needs the input server and so cannot live in this layer-2
// suite.

#include <cy/core/math/scalar.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/servers/camera/first_person.h>
#include <cy/servers/camera/server.h>
#include <cy/test/test.h>

#include <cmath>
#include <utility>

using cy::f32;
using cy::Name;
using cy::u32;
using namespace cy::camera;

namespace {

cy::Allocator& allocator() {
    return cy::system_allocator(cy::MemoryDomain::Engine);
}

[[nodiscard]] RigNodeDesc node(const char* id, const char* input, RigNodeKind kind) {
    RigNodeDesc desc;
    desc.id = Name::intern(id);
    desc.input = input == nullptr ? Name{} : Name::intern(input);
    desc.kind = kind;
    return desc;
}

/// A follow rig that eases toward its target with a 0.2 s half-life: its acceleration.
[[nodiscard]] RigDefinition easing_rig() {
    RigDefinition definition(allocator());
    definition.name = Name::intern("easing");
    (void)definition.nodes.push_back(node("target", nullptr, RigNodeKind::Target));
    RigNodeDesc follow = node("follow", "target", RigNodeKind::Follow);
    follow.follow.space = FollowSpace::World;
    follow.follow.offset = cy::Vec3{0.0F, 0.0F, 0.0F};
    follow.follow.position_half_life = 0.2F;
    (void)definition.nodes.push_back(follow);
    (void)definition.nodes.push_back(node("output", "follow", RigNodeKind::Output));
    return definition;
}

/// A noise node anchored at the origin, so the shake is the pose's whole translation.
[[nodiscard]] RigDefinition shake_rig() {
    RigDefinition definition(allocator());
    definition.name = Name::intern("shake");
    RigNodeDesc noise = node("noise", nullptr, RigNodeKind::Noise);
    noise.noise.position_scale = 1.0F;
    noise.noise.rotation_scale = 0.0F;
    (void)definition.nodes.push_back(noise);
    (void)definition.nodes.push_back(node("output", "noise", RigNodeKind::Output));
    return definition;
}

/// An orbit around its target, eight metres out.
[[nodiscard]] RigDefinition orbit_rig() {
    RigDefinition definition(allocator());
    definition.name = Name::intern("orbit");
    (void)definition.nodes.push_back(node("target", nullptr, RigNodeKind::Target));
    RigNodeDesc orbit = node("orbit", "target", RigNodeKind::Orbit);
    orbit.orbit.near_distance = 8.0F;
    orbit.orbit.far_distance = 8.0F;
    orbit.orbit.distance_half_life = 0.0F;
    orbit.orbit.recentre_half_life = 0.1F;
    (void)definition.nodes.push_back(orbit);
    (void)definition.nodes.push_back(node("output", "orbit", RigNodeKind::Output));
    return definition;
}

struct Camera {
    CameraServer server{allocator()};
    RigHandle rig;

    Camera(const RigDefinition& definition, const CameraSettings& settings) {
        CY_REQUIRE(static_cast<bool>(server.configure(CameraServerConfig{})));
        CY_REQUIRE(static_cast<bool>(server.initialize()));
        server.set_settings(settings);
        const auto created = server.create_definition(definition);
        CY_REQUIRE(static_cast<bool>(created));
        const auto made = server.create_rig(*created, RigConfig{});
        CY_REQUIRE(static_cast<bool>(made));
        rig = *made;
        TargetBinding binding;
        binding.kind = TargetKind::Entity;
        binding.stable_id = 1;
        if (server.set_target(rig, binding)) {
            target.stable_id = 1;
            target.valid = true;
        }
    }

    const EvaluatedCamera& step(f32 delta = 1.0F / 60.0F) {
        EvaluationContext context;
        context.delta_seconds = delta;
        context.aspect = 16.0F / 9.0F;
        context.targets = cy::Span<const TargetSample>(&target, target.valid ? 1U : 0U);
        CY_REQUIRE(static_cast<bool>(server.evaluate(rig, context)));
        return *server.evaluated(rig);
    }

    TargetSample target;
};

CameraSettings reduced() {
    CameraSettings settings;
    settings.reduce_motion = true;
    return settings;
}

/// The shake six frames into an explosion at the camera.
f32 shake_under(const CameraSettings& settings) {
    Camera camera(shake_rig(), settings);
    CameraImpulse explosion;
    explosion.source = Name::intern("explosion");
    explosion.strength = 1.0F;
    explosion.radius = 100.0F;
    explosion.duration_seconds = 1.0F;
    CY_REQUIRE(static_cast<bool>(camera.server.emit_impulse(explosion)));
    f32 peak = 0.0F;
    for (int frame = 0; frame < 12; ++frame) {
        peak = cy::math::max(peak, cy::length(camera.step().pose.translation));
    }
    return peak;
}

/// How far the camera has travelled 0.2 s after its target jumped ten metres.
f32 travel_under(const CameraSettings& settings) {
    Camera camera(easing_rig(), settings);
    (void)camera.step();
    camera.target.transform.translation = cy::Vec3{10.0F, 0.0F, 0.0F};
    f32 x = 0.0F;
    for (int frame = 0; frame < 12; ++frame) {
        x = camera.step().pose.translation.x;
    }
    return x;
}

/// The largest the head bob gets over a second of walking, and the eye's pitch thirty
/// milliseconds after a shot.
struct HeadMotion {
    f32 bob = 0.0F;
    f32 recoil_pitch = 0.0F;
};

HeadMotion head_motion_under(const CameraSettings& settings) {
    FirstPersonCamera camera;
    camera.set_camera_settings(settings);
    FirstPersonInput walk;
    walk.move_speed = 4.0F;
    walk.delta_seconds = 1.0F / 60.0F;
    HeadMotion motion;
    for (int frame = 0; frame < 60; ++frame) {
        motion.bob = cy::math::max(motion.bob, cy::length(camera.advance(walk).eye_offset));
    }
    camera.reset(0.0F, 0.0F);
    camera.kick(RecoilImpulse{6.0F, 0.0F});
    FirstPersonInput still;
    still.delta_seconds = 0.03F;
    const FirstPersonPose& pose = camera.advance(still);
    const cy::Vec3 view = pose.aims.view_aim;
    motion.recoil_pitch = std::asin(cy::math::clamp(view.y, -1.0F, 1.0F));
    return motion;
}

}  // namespace

CY_TEST_CASE(
    "camera settings: motion reduction moves shake, head motion and acceleration at once") {
    const CameraSettings full;
    const CameraSettings calm = reduced();

    // SHAKE: every impulse, scaled by the one factor.
    const f32 shake = shake_under(full);
    const f32 calm_shake = shake_under(calm);
    CY_REQUIRE(shake > 0.0F);
    CY_CHECK_NEAR(calm_shake, shake * kMotionReductionScale, shake * 0.02F);

    // HEAD MOTION: the first-person bob and the camera's share of the recoil, by the same factor,
    // through the same settings record the server took.
    const HeadMotion head = head_motion_under(full);
    const HeadMotion calm_head = head_motion_under(calm);
    CY_REQUIRE(head.bob > 0.0F);
    CY_REQUIRE(head.recoil_pitch > 0.0F);
    CY_CHECK_NEAR(calm_head.bob, head.bob * kMotionReductionScale, head.bob * 1e-3F);
    CY_CHECK_NEAR(calm_head.recoil_pitch, head.recoil_pitch * kMotionReductionScale,
                  head.recoil_pitch * 1e-2F);

    // ACCELERATION: the same jump, eased with a half-life twice as long. One authored half-life
    // in, the default camera has covered half the distance and the calm one 1 - 2^-1/2 of it.
    const f32 travel = travel_under(full);
    const f32 calm_travel = travel_under(calm);
    CY_CHECK_NEAR(travel, 5.0F, 0.05F);
    CY_CHECK_NEAR(calm_travel, 10.0F * (1.0F - std::exp2(-1.0F / kMotionReductionSmoothing)),
                  0.05F);
    CY_CHECK_LT(calm_travel, travel);
}

CY_TEST_CASE("camera settings: auto-centre brings an orbit back behind its target") {
    // "Camera auto-centre" — the player who cannot manage a second stick still gets a camera that
    // follows where their character faces. Without the setting, an orbit stays where the player
    // turned it; with it, it drifts back as soon as they stop looking around, and not while they
    // are.
    const auto yaw_of = [](const Camera& camera) {
        const cy::Vec3 offset = camera.server.evaluated(camera.rig)->pose.translation;
        return std::atan2(offset.x, offset.z);
    };
    const auto turned = [&](const CameraSettings& settings) {
        Camera camera(orbit_rig(), settings);
        (void)camera.step();
        CameraIntent turn;
        turn.look = cy::Vec2{1.0F, 0.0F};
        CY_REQUIRE(static_cast<bool>(camera.server.apply_intent(camera.rig, turn)));
        (void)camera.step();
        const f32 after_turn = std::fabs(yaw_of(camera));
        for (int frame = 0; frame < 120; ++frame) {
            (void)camera.step();
        }
        return std::pair<f32, f32>{after_turn, std::fabs(yaw_of(camera))};
    };
    const auto [manual_turn, manual_rest] = turned(CameraSettings{});
    CameraSettings centring;
    centring.auto_centre = true;
    const auto [centred_turn, centred_rest] = turned(centring);

    CY_REQUIRE(manual_turn > 0.5F);
    CY_CHECK_NEAR(manual_rest, manual_turn, 1e-4F);
    // The look itself is not fought: the frame the player turns, the camera turns.
    CY_CHECK_NEAR(centred_turn, manual_turn, 1e-4F);
    CY_CHECK_LT(centred_rest, 0.01F);
}
