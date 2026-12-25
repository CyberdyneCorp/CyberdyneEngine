// SPDX-License-Identifier: MIT
// `physics` — "Trigger volumes": one Enter when something comes in and one Exit when it is no
// longer there, however it came to be gone. Every case runs on each server this build has, through
// the channel the engine's readers use.

#include "fixture.h"

#include <cy/ecs/events.h>
#include <cy/test/test.h>

#if defined(CY_PHYSICS)
#    include <cy/backends/physics/jolt/server.h>
#endif

#include <string>
#include <vector>

using cy::u32;
using cy::u64;
using cy::Vec3;
using namespace cy::physics;
using namespace cy::physics::test;
namespace ecs = cy::ecs;

namespace {

[[nodiscard]] std::vector<Backend::Kind> servers() {
    std::vector<Backend::Kind> out{Backend::Kind{}};
#if defined(CY_PHYSICS)
    out.push_back(
        {"jolt", []() noexcept { return jolt::create_server(allocator(), nullptr); },
         [](PhysicsServer* server) noexcept { jolt::destroy_server(server, allocator()); }});
#endif
    return out;
}

constexpr Vec3 kInside{0.0F, 0.0F, 0.0F};
constexpr Vec3 kOutside{20.0F, 0.0F, 0.0F};

/// A volume two metres across, a visitor that nothing pulls down, and what the channel said of the
/// two of them.
struct Room : Fixture {
    explicit Room(const Backend::Kind& kind, Vec3 at = kInside) : Fixture(kind) {
        CY_REQUIRE(started);
        volume = make_volume("Volume", kInside);
        visitor = make_visitor("Visitor", at);
    }

    [[nodiscard]] ecs::Entity make_volume(const char* name, Vec3 at) {
        const ecs::Entity entity = node(name, at);
        Trigger trigger;
        trigger.shape.type = ShapeType::Box;
        trigger.shape.half_extents = Vec3{1.0F, 1.0F, 1.0F};
        CY_REQUIRE(world.add(entity, components.trigger, &trigger).has_value());
        CY_REQUIRE(immovable(entity));
        return entity;
    }

    [[nodiscard]] ecs::Entity make_visitor(const char* name, Vec3 at, bool sleeps = false,
                                           cy::f32 threshold = 0.0F, cy::f32 half = 0.2F) {
        const ecs::Entity entity = node(name, at);
        Collider collider;
        collider.shape.type = ShapeType::Box;
        collider.shape.half_extents = Vec3{half, half, half};
        collider.contact_impulse_threshold = threshold;
        // Visitors meet the volume and not each other.
        collider.filter.layer = 1;
        collider.filter.mask = 1U;
        CY_REQUIRE(world.add(entity, components.collider, &collider).has_value());
        RigidBody body;
        body.gravity_scale = 0.0F;
        body.allow_sleeping = sleeps;
        CY_REQUIRE(world.add(entity, components.rigid_body, &body).has_value());
        return entity;
    }

    /// Steps, and adds a letter for every beginning (`+`) and ending (`-`) of the pair.
    void step(u32 ticks = 1) {
        for (u32 tick = 0; tick < ticks; ++tick) {
            CY_REQUIRE(cy::scene::propagate(tree, cy::scene::PropagationPhase::Simulation, nullptr,
                                            nullptr)
                           .has_value());
            CY_REQUIRE(run(1).has_value());
            const CollisionChannel* channel =
                ecs::event_channel<ContactEvent, kCollisionChannelCapacity>(
                    world, bridge->collision_channel());
            CY_REQUIRE(channel != nullptr);
            for (const ContactEvent& event : channel->read(clock.tick())) {
                note(event);
            }
        }
    }

    void note(const ContactEvent& event) {
        CY_CHECK(event.trigger);
        if (event.phase == ContactPhase::Stay) {
            return;
        }
        const bool ours =
            (event.user_data_a == volume.bits() && event.user_data_b == visitor.bits()) ||
            (event.user_data_b == volume.bits() && event.user_data_a == visitor.bits());
        const char letter = event.phase == ContactPhase::Enter ? '+' : '-';
        (ours ? seen : others) += letter;
    }

    void teleport(ecs::Entity entity, Vec3 to) {
        CY_REQUIRE(backend.server()
                       .set_body_transform(bridge->body_of(entity),
                                           cy::Transform::from_translation(to),
                                           TeleportMode::Teleport)
                       .has_value());
    }

    void enable(ecs::Entity entity, bool enabled) {
        CY_REQUIRE(tree.node(entity).set_enabled(enabled).has_value());
    }

    ecs::Entity volume;
    ecs::Entity visitor;
    std::string seen;
    std::string others;
};

/// One case, on each server.
template <typename Case>
void on_each_server(const Case& body) {
    for (const Backend::Kind& kind : servers()) {
        CY_TEST_INFO(kind.name);
        body(kind);
    }
}

}  // namespace

CY_TEST_CASE("a trigger hears a visitor come once and go once") {
    on_each_server([](const Backend::Kind& kind) {
        Room room(kind, kOutside);
        room.step(3);
        CY_CHECK_EQ(room.seen, "");
        room.teleport(room.visitor, kInside);
        room.step(5);
        CY_CHECK_EQ(room.seen, "+");
        room.teleport(room.visitor, kOutside);
        room.step(5);
        CY_CHECK_EQ(room.seen, "+-");
    });
}

CY_TEST_CASE("a trigger that is moved away leaves what was in it") {
    on_each_server([](const Backend::Kind& kind) {
        Room room(kind);
        room.step(3);
        room.teleport(room.volume, kOutside);
        room.step(5);
        CY_CHECK_EQ(room.seen, "+-");
    });
}

CY_TEST_CASE("destroying the visitor or the trigger ends the overlap once") {
    on_each_server([](const Backend::Kind& kind) {
        for (const bool visitor : {true, false}) {
            CY_TEST_INFO(visitor);
            Room room(kind);
            room.step(3);
            CY_REQUIRE(room.tree.destroy_node(room.tree.node(visitor ? room.visitor : room.volume))
                           .has_value());
            room.step(5);
            CY_CHECK_EQ(room.seen, "+-");
        }
    });
}

CY_TEST_CASE("disabling the visitor or the trigger ends the overlap, and enabling begins another") {
    on_each_server([](const Backend::Kind& kind) {
        for (const bool visitor : {true, false}) {
            CY_TEST_INFO(visitor);
            Room room(kind);
            const ecs::Entity entity = visitor ? room.visitor : room.volume;
            room.step(3);
            room.enable(entity, false);
            room.step(5);
            CY_CHECK_EQ(room.seen, "+-");
            room.enable(entity, true);
            room.step(5);
            CY_CHECK_EQ(room.seen, "+-+");
        }
    });
}

CY_TEST_CASE("a visitor that falls asleep inside has not left") {
    on_each_server([](const Backend::Kind& kind) {
        Room room(kind, kOutside);
        const ecs::Entity sleeper = room.make_visitor("Sleeper", kInside, true);
        room.step(120);
        const auto state = room.backend.server().body_state(room.bridge->body_of(sleeper));
        CY_REQUIRE(state.has_value());
        CY_REQUIRE(state->asleep);
        CY_CHECK_EQ(room.others, "+");
        CY_REQUIRE(room.tree.destroy_node(room.tree.node(sleeper)).has_value());
        room.step(3);
        CY_CHECK_EQ(room.others, "+-");
    });
}

CY_TEST_CASE("a trigger is told of a body that reports only hard contacts") {
    on_each_server([](const Backend::Kind& kind) {
        Room room(kind, kOutside);
        (void)room.make_visitor("Heavy", kInside, false, 1000.0F);
        room.step(3);
        CY_CHECK_EQ(room.others, "+");
    });
}

CY_TEST_CASE("two triggers that never move say nothing of each other") {
    on_each_server([](const Backend::Kind& kind) {
        Room room(kind, kOutside);
        (void)room.make_volume("Second", Vec3{0.5F, 0.0F, 0.0F});
        room.step(3);
        CY_CHECK_EQ(room.seen + room.others, "");
    });
}

CY_TEST_CASE("a crowd that stays does not crowd out the one that leaves") {
    // More pairs than the channel has room for, so some of them must go unreported.
    static_assert(kCollisionChannelCapacity == 256);
    on_each_server([](const Backend::Kind& kind) {
        Room room(kind, kOutside);
        std::vector<ecs::Entity> crowd;
        for (u32 index = 0; index < 270; ++index) {
            if (index % 128 == 0) {
                room.step();
            }
            // Side by side: bodies that share a place are pairs for the solver, whatever they
            // filter.
            const u32 row = index / 7;
            const u32 layer = row / 7;
            const Vec3 beside{static_cast<cy::f32>(index % 7) * 0.1F,
                              static_cast<cy::f32>(layer) * 0.1F,
                              static_cast<cy::f32>(row % 7) * 0.1F};
            crowd.push_back(room.make_visitor(("Crowd" + std::to_string(index)).c_str(),
                                              kInside + beside, false, 0.0F, 0.03F));
        }
        room.step(2);
        CY_CHECK_EQ(room.others.size(), 270U);
        room.others.clear();
        CY_REQUIRE(room.tree.destroy_node(room.tree.node(crowd.front())).has_value());
        CY_REQUIRE(room.tree.destroy_node(room.tree.node(crowd.back())).has_value());
        room.step(2);
        CY_CHECK_EQ(room.others, "--");
    });
}
