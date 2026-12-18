// SPDX-License-Identifier: MIT
// `physics` — "Collision events": "both a system reading the channel and a behaviour receiving the
// callback SHALL observe identical data in the same tick".
//
// One world, the real bridge in the Physics stage, and two readers in the Simulation stage: a
// system looping over the collision channel and `CollisionDispatch` handing the same records to a
// behaviour on each entity through ABI 1.21's `collision` slot. A crate lands on a floor; the case
// compares what each reader saw of that one contact.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/core/determinism/clock.h>
#include <cy/core/memory/ownership.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ecs/events.h>
#include <cy/game_backend/collision_dispatch.h>
#include <cy/physics/bridge.h>
#include <cy/scene/propagation.h>
#include <cy/scene/tree.h>
#include <cy/servers/physics/reference/server.h>
#include <cy/test/test.h>

namespace {

using namespace cy;
using namespace cy::physics;

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Physics);
}

/// The physics server, its world, and the bridge over an ECS scene.
struct Scene {
    Scene() noexcept : world(allocator()), tree(world) {
        ready = world.initialize().has_value() && tree.initialize().has_value() && start_server();
        if (!ready) {
            return;
        }
        const Expected<PhysicsComponents, Error> registered =
            PhysicsComponents::register_all(world);
        determinism::ClockConfig config;
        config.mode = determinism::TickMode::FixedStep;
        ready = registered.has_value() && clock.configure(config).has_value();
        if (!ready) {
            return;
        }
        components = *registered;
        Expected<UniquePtr<PhysicsBridge>, Error> made = make_unique<PhysicsBridge>(
            allocator(), allocator(), tree, components, *server, physics_world);
        ready = made.has_value();
        if (ready) {
            bridge = std::move(*made);
        }
    }

    ~Scene() {
        if (bridge) {
            bridge->teardown();
        }
        if (server != nullptr) {
            (void)server->destroy_world(physics_world);
            server->shutdown();
            reference::destroy_server(server, allocator());
        }
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    [[nodiscard]] bool start_server() noexcept {
        const Expected<PhysicsServer*, Error> made = reference::create_server(allocator());
        if (!made || !(*made)->initialize()) {
            return false;
        }
        server = *made;
        WorldDescription description;
        description.name = Name::intern("collision-dispatch-test");
        const Expected<WorldHandle, Error> created = server->create_world(description);
        physics_world = created ? *created : WorldHandle();
        return created.has_value();
    }

    /// A box on a scene node: dynamic, or static when `fixed`.
    [[nodiscard]] ecs::Entity box(const char* name, Vec3 position, Vec3 half, bool fixed) noexcept {
        Expected<scene::Node, Error> node =
            tree.create_node(Name::intern(name), tree.root(), Name());
        if (!node) {
            return ecs::Entity{};
        }
        const ecs::Entity entity = node->entity();
        scene::LocalTransform local;
        local.value = Transform::from_translation(position);
        Collider collider;
        collider.shape.type = ShapeType::Box;
        collider.shape.half_extents = half;
        RigidBody dynamic;
        dynamic.allow_sleeping = false;
        StaticBody immovable;
        const bool placed = world.set(entity, tree.components().local_transform, local) &&
                            scene::mark_transform_changed(tree, entity) &&
                            world.add(entity, components.collider, &collider).has_value();
        const bool bodied = fixed
                                ? world.add(entity, components.static_body, &immovable).has_value()
                                : world.add(entity, components.rigid_body, &dynamic).has_value();
        return placed && bodied ? entity : ecs::Entity{};
    }

    ecs::World world;
    scene::SceneTree tree;
    PhysicsServer* server = nullptr;
    WorldHandle physics_world;
    PhysicsComponents components;
    UniquePtr<PhysicsBridge> bridge;
    determinism::SimulationClock clock;
    bool ready = false;
};

// --- The system's view ---------------------------------------------------------------------------

struct SystemView {
    const Scene* scene = nullptr;
    ecs::EventChannelId channel = ecs::kInvalidResource;
    bool seen = false;
    u64 tick = 0;
    ContactEvent record;
};

void observe(const ecs::SystemContext& context) noexcept {
    auto* view = static_cast<SystemView*>(context.user);
    const u64 now = view->scene->clock.tick();
    const CollisionChannel* channel =
        ecs::event_channel<ContactEvent, kCollisionChannelCapacity>(*context.world, view->channel);
    CY_REQUIRE(channel != nullptr);
    for (const ContactEvent& event : channel->read(now)) {
        if (!view->seen && event.phase == ContactPhase::Enter) {
            view->seen = true;
            view->tick = now;
            view->record = event;
        }
    }
}

// --- The behaviour's view ------------------------------------------------------------------------

struct BehaviourSeen {
    CyCollisionEvent event{};
    u64 tick = 0;
    CyPhase phase = CY_PHASE_NONE;
};

const Scene* g_scene = nullptr;
cy::abi::Host* g_host = nullptr;
BehaviourSeen g_enters[4];
u32 g_enter_count = 0;

extern "C" CyInstance probe_create(CyEngine, CyEntity, void*) {
    static int instance = 0;
    return &instance;
}
extern "C" void probe_destroy(CyInstance, void*) {}
extern "C" void probe_collision(CyInstance, const CyCollisionEvent* event, void*) {
    if (event->phase != CY_COLLISION_ENTER || g_enter_count >= 4U) {
        return;
    }
    BehaviourSeen& seen = g_enters[g_enter_count++];
    seen.event = *event;
    seen.tick = g_scene->clock.tick();
    seen.phase = g_host->game.clock.phase;
}

CyBehaviourVTable probe_vtable() noexcept {
    CyBehaviourVTable vtable{};
    vtable.struct_size = sizeof(vtable);
    vtable.create = &probe_create;
    vtable.destroy = &probe_destroy;
    vtable.collision = &probe_collision;
    return vtable;
}

const BehaviourSeen* seen_by(CyEntity self) noexcept {
    for (u32 index = 0; index < g_enter_count; ++index) {
        if (g_enters[index].event.entity == self) {
            return &g_enters[index];
        }
    }
    return nullptr;
}

}  // namespace

CY_TEST_CASE(
    "collision events: a system and a behaviour see one contact identically, in the same "
    "tick") {
    Scene scene;
    CY_REQUIRE(scene.ready);
    const ecs::Entity floor =
        scene.box("Floor", Vec3{0.0F, -0.5F, 0.0F}, Vec3{20.0F, 0.5F, 20.0F}, true);
    const ecs::Entity crate =
        scene.box("Crate", Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.5F, 0.5F, 0.5F}, false);
    CY_REQUIRE(floor.valid());
    CY_REQUIRE(crate.valid());

    cy::abi::Host host(allocator());
    cy::abi::BehaviourRuntime runtime(allocator(), host);
    g_scene = &scene;
    g_host = &host;
    g_enter_count = 0;
    CY_REQUIRE(host.register_behaviour("Probe", probe_vtable()).has_value());
    CY_REQUIRE(runtime.create("Probe", static_cast<CyEntity>(crate.bits())).has_value());
    CY_REQUIRE(runtime.create("Probe", static_cast<CyEntity>(floor.bits())).has_value());

    ecs::Schedule schedule(scene.world);
    CY_REQUIRE(scene.bridge->install(schedule, scene.clock).has_value());
    SystemView view;
    view.scene = &scene;
    view.channel = scene.bridge->collision_channel();
    ecs::SystemDesc desc;
    desc.name = "test::observe_collisions";
    desc.body = &observe;
    desc.user = &view;
    CY_REQUIRE(desc.access.event_read(view.channel).has_value());
    CY_REQUIRE(schedule.add(ecs::Stage::Simulation, desc).has_value());
    game_backend::CollisionDispatch dispatch(runtime, scene.clock, view.channel);
    CY_REQUIRE(dispatch.install(schedule).has_value());
    CY_REQUIRE(schedule.build().has_value());

    for (u32 index = 0; index < 60; ++index) {
        scene.clock.advance();
        CY_REQUIRE(schedule.run_serial(ecs::Stage::Physics).has_value());
        CY_REQUIRE(schedule.run_serial(ecs::Stage::Simulation).has_value());
    }
    CY_REQUIRE(scene.bridge->last_error().has_value());

    // The system saw the landing once.
    CY_REQUIRE(view.seen);
    CY_REQUIRE(view.record.point_count > 0U);
    const auto crate_id = static_cast<CyEntity>(crate.bits());
    const auto floor_id = static_cast<CyEntity>(floor.bits());
    const bool crate_is_a = view.record.user_data_a == crate_id;
    CY_REQUIRE((crate_is_a ? view.record.user_data_b : view.record.user_data_a) == floor_id);

    // Both behaviours saw it too: one Enter each, and nothing more of the Enter kind.
    CY_REQUIRE_EQ(g_enter_count, 2U);
    const BehaviourSeen* by_crate = seen_by(crate_id);
    const BehaviourSeen* by_floor = seen_by(floor_id);
    CY_REQUIRE(by_crate != nullptr);
    CY_REQUIRE(by_floor != nullptr);

    // The same tick as the system, in the fixed-update phase.
    CY_CHECK_EQ(by_crate->tick, view.tick);
    CY_CHECK_EQ(by_floor->tick, view.tick);
    CY_CHECK_EQ(by_crate->phase, CY_PHASE_FIXED_UPDATE);

    // The same data: the pair, the point, the impulse, and the normal — the record's, signed for
    // each receiver so it points from the other entity towards it.
    const ContactPoint& point = view.record.points[0];
    for (const BehaviourSeen* seen : {by_crate, by_floor}) {
        const CyCollisionEvent& event = seen->event;
        CY_CHECK_EQ(event.other, event.entity == crate_id ? floor_id : crate_id);
        CY_CHECK_EQ(event.trigger, view.record.trigger ? 1U : 0U);
        CY_CHECK_EQ(event.point_count, view.record.point_count);
        CY_CHECK_EQ(event.point[0], point.position.x);
        CY_CHECK_EQ(event.point[1], point.position.y);
        CY_CHECK_EQ(event.point[2], point.position.z);
        CY_CHECK_EQ(event.impulse, view.record.total_impulse);
        const bool is_a = event.entity == view.record.user_data_a;
        const f32 sign = is_a ? -1.0F : 1.0F;
        CY_CHECK_EQ(event.normal[0], sign * point.normal.x);
        CY_CHECK_EQ(event.normal[1], sign * point.normal.y);
        CY_CHECK_EQ(event.normal[2], sign * point.normal.z);
    }
    // The floor is below: the crate's normal points up, away from the floor, and the floor's down.
    CY_CHECK_GT(by_crate->event.normal[1], 0.5F);
    CY_CHECK_LT(by_floor->event.normal[1], -0.5F);
    CY_CHECK_GT(dispatch.delivered(), 2U);  // Stay records follow, to both, every tick

    g_scene = nullptr;
    g_host = nullptr;
}
