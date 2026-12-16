// SPDX-License-Identifier: MIT
// `camera-system` — "Networking and replay", the networking half, over real world replication.
//
// "Camera state SHALL NOT be replicated per frame. Only semantic camera state that other peers
// require — a spectator's target, a cinematic cue, a camera mode — SHALL be replicated."
//
// A server world holds two players (`Body`, replicated) and, on the first, the camera's SEMANTIC
// state as a component of its own: `CameraDirective` — the mode and the network id of the entity a
// spectator watches. A client receives both through `WorldReplicator` / `ReplicaWorld` and runs its
// own `CameraServer`, evaluating its camera every frame from what arrived. Two things are measured:
//
//   * the bytes on the wire are the same, tick for tick, whether the client's camera is orbiting
//     wildly every frame or sitting still — and a tick when no gameplay state changed carries no
//     update at all, only the snapshot's empty frame, even while the camera moves — so no camera
//     transform is on the wire;
//   * a mode change and a spectator target change DO travel, and the client's camera follows them:
//     it frames the other player, from the other rig.

#include "world_fixture.h"

#include <cy/servers/camera/server.h>

#include <cstddef>

using namespace cy::net_test;
using cy::f32;
using cy::u16;
using cy::u32;
using cy::u64;

namespace {

/// `Body::position` travels quantised to 20 bits over [-1000, 1000]: one step is 2000 / 2^20.
constexpr f32 kPositionStep = 2000.0F / 1048576.0F;

const cy::net::PeerId kViewer = cy::net::PeerId::make(1, 1);

/// The camera's semantic state, as gameplay holds it. Not a transform: a mode and a subject.
struct CameraDirective {
    u64 spectating = 0;  // a NetworkId's value; zero watches the entity carrying this
    u16 mode = 0;        // 0: behind the player; 1: overhead
    u16 pad = 0;
    u32 pad2 = 0;
};

constexpr u32 kDirectiveType = 4400;

const cy::reflect::TypeInfo& directive_type() noexcept {
    static cy::reflect::FieldInfo fields[2];
    static cy::reflect::TypeInfo info;
    static bool built = false;
    if (!built) {
        fields[0] = replicated_field("spectating", 4401, cy::reflect::FieldKind::U64,
                                     static_cast<u32>(offsetof(CameraDirective, spectating)), 8,
                                     "raw", "", "on-change");
        fields[1] = replicated_field("mode", 4402, cy::reflect::FieldKind::U16,
                                     static_cast<u32>(offsetof(CameraDirective, mode)), 2,
                                     "bitfield", "bits=4", "on-change");
        info.name = "cy::net_test::CameraDirective";
        info.id = cy::reflect::TypeId(kDirectiveType);
        info.size = static_cast<u32>(sizeof(CameraDirective));
        info.alignment = static_cast<u32>(alignof(CameraDirective));
        info.trivially_relocatable = true;
        info.fields = fields;
        info.field_count = 2;
        built = true;
    }
    return info;
}

struct CameraSchemas {
    cy::Array<cy::net::FieldSchema> body_fields{allocator()};
    cy::Array<cy::net::FieldSchema> directive_fields{allocator()};
    cy::net::SchemaSet set{allocator()};

    CameraSchemas() noexcept {
        auto body = cy::net::schema_from_reflection(body_type(), body_fields);
        auto directive = cy::net::schema_from_reflection(directive_type(), directive_fields);
        fixture_requires(body.has_value() && directive.has_value());
        fixture_requires(set.add(body_type(), *body).has_value());
        fixture_requires(set.add(directive_type(), *directive).has_value());
    }
};

struct World {
    cy::ecs::World world{allocator()};
    cy::ecs::ComponentTypeId body = cy::ecs::kInvalidComponent;
    cy::ecs::ComponentTypeId directive = cy::ecs::kInvalidComponent;

    World() noexcept {
        fixture_requires(world.initialize().has_value());
        body = world.components().register_reflected(body_type()).value();
        directive = world.components().register_reflected(directive_type()).value();
    }
};

cy::camera::RigNodeDesc node(const char* id, const char* input, cy::camera::RigNodeKind kind) {
    cy::camera::RigNodeDesc desc;
    desc.id = cy::Name::intern(id);
    desc.input = input == nullptr ? cy::Name{} : cy::Name::intern(input);
    desc.kind = kind;
    return desc;
}

/// The client: a replica of the server's world and a camera evaluated locally from it.
struct Viewer {
    World game;
    cy::net::ReplicaWorld replica;
    cy::camera::CameraServer cameras{allocator()};
    cy::camera::RigHandle rigs[2];
    u16 mode = 0;

    explicit Viewer(const cy::net::SchemaSet& schemas) noexcept
        : replica(allocator(), game.world, schemas) {
        fixture_requires(replica.initialize().has_value());
        fixture_requires(static_cast<bool>(cameras.configure(cy::camera::CameraServerConfig{})));
        fixture_requires(static_cast<bool>(cameras.initialize()));
        // Mode 0 orbits behind the subject; mode 1 looks down from above it.
        const cy::Vec3 offsets[2] = {cy::Vec3{0.0F, 2.0F, 6.0F}, cy::Vec3{0.0F, 20.0F, 0.0F}};
        for (u32 index = 0; index < 2; ++index) {
            cy::camera::RigDefinition definition(allocator());
            definition.name = cy::Name::intern(index == 0 ? "behind" : "overhead");
            (void)definition.nodes.push_back(
                node("target", nullptr, cy::camera::RigNodeKind::Target));
            cy::camera::RigNodeDesc orbit = node("orbit", "target", cy::camera::RigNodeKind::Orbit);
            orbit.orbit.near_distance = cy::length(offsets[index]);
            orbit.orbit.far_distance = orbit.orbit.near_distance;
            orbit.orbit.distance_half_life = 0.0F;
            (void)definition.nodes.push_back(orbit);
            (void)definition.nodes.push_back(
                node("output", "orbit", cy::camera::RigNodeKind::Output));
            auto created = cameras.create_definition(definition);
            fixture_requires(static_cast<bool>(created));
            auto made = cameras.create_rig(*created, cy::camera::RigConfig{});
            fixture_requires(static_cast<bool>(made));
            rigs[index] = *made;
            cy::camera::TargetBinding binding;
            binding.kind = cy::camera::TargetKind::Entity;
            binding.stable_id = 1;
            fixture_requires(static_cast<bool>(cameras.set_target(rigs[index], binding)));
        }
    }

    /// One frame: read the replicated directive, follow it, evaluate. `look` is the player turning
    /// the camera — state that exists only here.
    const cy::camera::EvaluatedCamera& frame(cy::net::NetworkId player, f32 look) {
        const cy::ecs::Entity carrier = replica.entity_of(player);
        fixture_requires(carrier.valid());
        const auto* directive = game.world.get<CameraDirective>(carrier, game.directive);
        fixture_requires(directive != nullptr);
        mode = directive->mode;
        cy::ecs::Entity subject = carrier;
        if (directive->spectating != 0) {
            subject = replica.entity_of(cy::net::NetworkId::make(
                static_cast<u16>(directive->spectating >> 48), directive->spectating));
        }
        const Body* body = game.world.get<Body>(subject, game.body);
        fixture_requires(body != nullptr);
        cy::camera::TargetSample sample;
        sample.stable_id = 1;
        sample.valid = true;
        sample.transform.translation =
            cy::Vec3{body->position[0], body->position[1], body->position[2]};
        cy::camera::CameraIntent intent;
        intent.look = cy::Vec2{look, 0.0F};
        const cy::camera::RigHandle rig = rigs[mode & 1U];
        fixture_requires(static_cast<bool>(cameras.apply_intent(rig, intent)));
        cy::camera::EvaluationContext context;
        context.delta_seconds = 1.0F / 60.0F;
        context.targets = cy::Span<const cy::camera::TargetSample>(&sample, 1);
        fixture_requires(static_cast<bool>(cameras.evaluate(rig, context)));
        subject_position = sample.transform.translation;
        return *cameras.evaluated(rig);
    }

    cy::Vec3 subject_position;
};

cy::net::ReplicatorConfig every_tick() noexcept {
    cy::net::ReplicatorConfig config;
    for (cy::net::BandPolicy& policy : config.bands.policies) {
        policy.interval_ticks = 1;
        policy.guaranteed_interval_ticks = 1;
    }
    return config;
}

cy::net::BandwidthBudget unlimited() noexcept {
    cy::net::BandwidthBudget budget;
    budget.bytes_per_tick = 1U << 30;
    return budget;
}

/// A server, one viewer, and the ticks between them.
struct Session {
    CameraSchemas schemas;
    World server;
    cy::net::WorldReplicator replicator{allocator(), server.world, schemas.set, every_tick()};
    Viewer viewer{schemas.set};
    cy::ecs::Entity runner;
    cy::ecs::Entity other;
    cy::net::NetworkId runner_id;
    cy::net::NetworkId other_id;

    Session() noexcept {
        fixture_requires(replicator.initialize().has_value());
        const cy::ecs::ComponentTypeId with_camera[] = {server.body, server.directive};
        const cy::ecs::ComponentTypeId plain[] = {server.body};
        runner = server.world.create(with_camera).value();
        other = server.world.create(plain).value();
        Body far;
        far.position[0] = 50.0F;
        fixture_requires(server.world.set(other, server.body, far).has_value());
        runner_id = replicator.replicate(runner, 1, kViewer).value();
        other_id = replicator.replicate(other, 1, kViewer).value();
        fixture_requires(replicator.add_peer(kViewer).has_value());
    }

    /// One tick: gameplay moves the runner (or not), the server sends, the viewer applies and
    /// renders a frame. Returns what this tick put on the wire.
    cy::net::ReplicationReport tick(u64 number, bool runner_moves, f32 look) {
        if (runner_moves) {
            server.world.get_mut<Body>(runner, server.body)->position[0] =
                static_cast<f32>(number) * 0.1F;
        }
        fixture_requires(replicator.gather(number).has_value());
        auto bytes = replicator.build(kViewer, number, unlimited());
        fixture_requires(bytes.has_value());
        fixture_requires(viewer.replica.apply(*bytes).has_value());
        replicator.acknowledge(kViewer, viewer.replica.newest(), viewer.replica.previous_mask());
        last_pose = viewer.frame(runner_id, look).pose;
        return replicator.last_report(kViewer);
    }

    cy::Transform last_pose;
};

}  // namespace

CY_TEST_CASE("camera wire: a camera that moves every frame puts nothing on the wire") {
    Session still;
    Session orbiting;
    u64 still_bytes = 0;
    u64 orbiting_bytes = 0;
    bool camera_moved = true;
    for (u64 number = 1; number <= 120; ++number) {
        // The runner runs for the first eighty ticks and then stands; the orbiting viewer turns its
        // camera every single frame throughout.
        const bool moves = number <= 80;
        const cy::Transform before = orbiting.last_pose;
        const cy::net::ReplicationReport a = still.tick(number, moves, 0.0F);
        const cy::net::ReplicationReport b = orbiting.tick(number, moves, 0.05F);
        CY_CHECK_EQ(a.bytes, b.bytes);
        still_bytes += a.bytes;
        orbiting_bytes += b.bytes;
        if (number > 85) {
            // Nothing in the game changed, so no update was sent — while the camera kept turning.
            CY_CHECK_EQ(b.updates + b.spawns, 0U);
            camera_moved = camera_moved &&
                           cy::length(orbiting.last_pose.translation - before.translation) > 1e-3F;
        }
    }
    CY_CHECK(camera_moved);
    CY_CHECK_GT(still_bytes, 0U);
    CY_CHECK_EQ(orbiting_bytes, still_bytes);
}

CY_TEST_CASE("camera wire: a spectator target and a camera mode travel, and the camera follows") {
    Session session;
    for (u64 number = 1; number <= 10; ++number) {
        (void)session.tick(number, false, 0.0F);
    }
    CY_CHECK_EQ(session.tick(11, false, 0.0F).updates, 0U);
    CY_CHECK_EQ(session.viewer.mode, 0U);
    CY_CHECK_LT(cy::length(session.viewer.subject_position), kPositionStep);

    // Gameplay decides the viewer now spectates the other player, from overhead. That is a
    // gameplay write to semantic camera state — and it is on the wire the same tick.
    auto* directive =
        session.server.world.get_mut<CameraDirective>(session.runner, session.server.directive);
    directive->spectating = session.other_id.value();
    directive->mode = 1;
    CY_CHECK_EQ(session.tick(12, false, 0.0F).updates, 1U);
    CY_CHECK_EQ(session.viewer.mode, 1U);
    CY_CHECK_NEAR(session.viewer.subject_position.x, 50.0F, kPositionStep);
    // The overhead rig frames the other player twenty metres out.
    CY_CHECK_NEAR(cy::length(session.last_pose.translation - cy::Vec3{50.0F, 0.0F, 0.0F}), 20.0F,
                  1e-3F);
    // And once delivered, it is not sent again.
    CY_CHECK_EQ(session.tick(13, false, 0.0F).updates, 0U);
}
