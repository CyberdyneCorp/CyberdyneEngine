// SPDX-License-Identifier: MIT
// The bridge's characters and its collision channel, through the schedule a game runs.
//
//   a CharacterBody entity walks up a step       -> the controller is created, moved from
//                                                   CharacterMotion in the Physics stage, and its
//                                                   placement lands in LocalTransform
//   losing the component releases the controller -> no capsule is left behind in the solver
//   collisions reach the same tick's Simulation  -> one channel, one tick, no stale records

#include <cy/ecs/events.h>
#include <cy/test/test.h>

#include "fixture.h"

using cy::f32;
using cy::u32;
using cy::u64;
using cy::Vec3;
using namespace cy::physics;
using cy::physics::test::Fixture;

namespace {

/// The floor the controller suites in `servers/physics` use: a thick slab whose top is y = 0.
[[nodiscard]] bool floor(Fixture& fixture) noexcept {
    const cy::ecs::Entity slab = fixture.node("Floor", Vec3{0.0F, -0.5F, 0.0F});
    return slab.valid() && fixture.box(slab, Vec3{20.0F, 0.5F, 20.0F}) && fixture.immovable(slab);
}

/// A character node with the default 1.8 m capsule, standing at `position`, and its motion.
[[nodiscard]] cy::ecs::Entity character(Fixture& fixture, Vec3 position) noexcept {
    const cy::ecs::Entity walker = fixture.node("Walker", position);
    if (!walker.valid()) {
        return walker;
    }
    CharacterBody body;
    CharacterMotion motion;
    if (!fixture.world.add(walker, fixture.components.character_body, &body) ||
        !fixture.world.add(walker, fixture.components.character_motion, &motion)) {
        return cy::ecs::Entity{};
    }
    return walker;
}

[[nodiscard]] CharacterMotion& motion_of(Fixture& fixture, cy::ecs::Entity entity) noexcept {
    auto* motion =
        fixture.world.get_mut<CharacterMotion>(entity, fixture.components.character_motion);
    CY_REQUIRE(motion != nullptr);
    return *motion;
}

/// The Physics stage, once per tick — a host's fixed step.
void tick(Fixture& fixture, cy::ecs::Schedule& schedule) noexcept {
    fixture.clock.advance();
    CY_REQUIRE(schedule.run_serial(cy::ecs::Stage::Physics).has_value());
}

}  // namespace

CY_TEST_CASE("physics bridge: a CharacterBody entity walks up a step from its CharacterMotion") {
    Fixture fixture;
    CY_REQUIRE(fixture.started);
    CY_REQUIRE(floor(fixture));
    // A 0.25 m step, inside the 0.35 m default step offset.
    const cy::ecs::Entity step = fixture.node("Step", Vec3{2.0F, 0.125F, 0.0F});
    CY_REQUIRE(fixture.box(step, Vec3{2.0F, 0.125F, 2.0F}));
    CY_REQUIRE(fixture.immovable(step));
    const cy::ecs::Entity walker = character(fixture, Vec3{-1.0F, 0.9F, 0.0F});
    CY_REQUIRE(walker.valid());

    cy::ecs::Schedule schedule(fixture.world);
    CY_REQUIRE(fixture.bridge->install(schedule, fixture.clock).has_value());
    CY_REQUIRE(schedule.build().has_value());

    for (u32 index = 0; index < 10; ++index) {
        tick(fixture, schedule);
    }
    CY_REQUIRE(fixture.bridge->last_error().has_value());
    CY_REQUIRE_EQ(fixture.bridge->character_count(), 1U);
    CY_CHECK_EQ(motion_of(fixture, walker).ground, GroundState::Grounded);
    // The capsule the controller made is the one the component names, and a query for the
    // entity's body finds it — so a raycast that hits the character names the entity.
    const auto* body = fixture.world.get<CharacterBody>(walker, fixture.components.character_body);
    CY_REQUIRE(body != nullptr);
    CY_CHECK_FALSE(body->body.is_null());
    CY_CHECK_EQ(fixture.bridge->body_of(walker), body->body);
    const f32 standing_x = fixture.position_of(walker).x;

    motion_of(fixture, walker).desired_velocity = Vec3{2.0F, 0.0F, 0.0F};
    bool stepped_up = false;
    for (u32 index = 0; index < 90; ++index) {
        tick(fixture, schedule);
        stepped_up = stepped_up || motion_of(fixture, walker).stepped_up;
    }

    // Moved by the Physics stage alone, once per tick, and published into LocalTransform: the
    // floor puts the capsule's centre at 0.9 and the step's top at 1.15.
    CY_CHECK_EQ(fixture.bridge->statistics().characters_moved, 100U);
    CY_CHECK_GT(fixture.position_of(walker).x, standing_x + 2.0F);
    CY_CHECK_GT(fixture.position_of(walker).y, 0.9F + 0.15F);
    CY_CHECK(stepped_up);
    CY_CHECK_EQ(motion_of(fixture, walker).ground, GroundState::Grounded);
    CY_CHECK_NEAR(motion_of(fixture, walker).velocity.x, 2.0F, 0.05F);
}

CY_TEST_CASE(
    "physics bridge: a character without motion stands still, and losing its body "
    "releases the controller") {
    Fixture fixture;
    CY_REQUIRE(fixture.started);
    CY_REQUIRE(floor(fixture));
    const cy::ecs::Entity walker = character(fixture, Vec3{0.0F, 0.9F, 0.0F});
    CY_REQUIRE(walker.valid());
    CY_REQUIRE(fixture.world.remove(walker, fixture.components.character_motion).has_value());

    CY_REQUIRE(fixture.run(30).has_value());
    CY_CHECK_NEAR(fixture.position_of(walker).x, 0.0F, 1e-4F);
    CY_CHECK_NEAR(fixture.position_of(walker).y, 0.9F, 0.1F);
    CY_CHECK_EQ(fixture.bridge->statistics().characters_created, 1U);

    const BodyHandle capsule = fixture.bridge->body_of(walker);
    CY_REQUIRE_FALSE(capsule.is_null());
    CY_REQUIRE(fixture.world.remove(walker, fixture.components.character_body).has_value());
    CY_REQUIRE(fixture.run(1).has_value());
    CY_CHECK_EQ(fixture.bridge->character_count(), 0U);
    CY_CHECK_EQ(fixture.bridge->statistics().characters_destroyed, 1U);
    CY_CHECK_FALSE(fixture.backend.server().body_alive(capsule));
    CY_CHECK(fixture.bridge->body_of(walker).is_null());
}

namespace {

/// What the Simulation-stage reader saw, tick by tick.
struct Reader {
    const Fixture* fixture = nullptr;
    cy::ecs::EventChannelId channel = cy::ecs::kInvalidResource;
    u64 enters = 0;
    u64 enter_tick = 0;
    u64 records = 0;
    u64 stale = 0;
    UserData first_a = 0;
    UserData first_b = 0;
};

void read_collisions(const cy::ecs::SystemContext& context) noexcept {
    auto* reader = static_cast<Reader*>(context.user);
    const u64 now = reader->fixture->clock.tick();
    const CollisionChannel* channel =
        cy::ecs::event_channel<ContactEvent, kCollisionChannelCapacity>(*context.world,
                                                                        reader->channel);
    CY_REQUIRE(channel != nullptr);
    // A record from another tick read now would be a stale event; the channel answers only `now`.
    if (channel->tick != now && channel->count != 0U) {
        ++reader->stale;
    }
    for (const ContactEvent& event : channel->read(now)) {
        ++reader->records;
        if (event.phase == ContactPhase::Enter && !event.trigger) {
            if (reader->enters == 0U) {
                reader->enter_tick = now;
                reader->first_a = event.user_data_a;
                reader->first_b = event.user_data_b;
            }
            ++reader->enters;
        }
    }
}

}  // namespace

CY_TEST_CASE(
    "physics bridge: a contact the Physics stage reports is read in the same tick's "
    "Simulation stage, and only then") {
    Fixture fixture;
    CY_REQUIRE(fixture.started);
    CY_REQUIRE(floor(fixture));
    const cy::ecs::Entity crate = fixture.node("Crate", Vec3{0.0F, 1.0F, 0.0F});
    CY_REQUIRE(fixture.box(crate, Vec3{0.5F, 0.5F, 0.5F}));
    CY_REQUIRE(fixture.dynamic(crate));

    cy::ecs::Schedule schedule(fixture.world);
    CY_REQUIRE(fixture.bridge->install(schedule, fixture.clock).has_value());
    Reader reader;
    reader.fixture = &fixture;
    reader.channel = fixture.bridge->collision_channel();
    CY_REQUIRE(reader.channel != cy::ecs::kInvalidResource);
    cy::ecs::SystemDesc desc;
    desc.name = "test::read_collisions";
    desc.body = &read_collisions;
    desc.user = &reader;
    CY_REQUIRE(desc.access.event_read(reader.channel).has_value());
    CY_REQUIRE(schedule.add(cy::ecs::Stage::Simulation, desc).has_value());
    CY_REQUIRE(schedule.build().has_value());

    u64 physics_enter_tick = 0;
    for (u32 index = 0; index < 60; ++index) {
        fixture.clock.advance();
        CY_REQUIRE(schedule.run_serial(cy::ecs::Stage::Physics).has_value());
        const CollisionChannel* channel =
            cy::ecs::event_channel<ContactEvent, kCollisionChannelCapacity>(fixture.world,
                                                                            reader.channel);
        CY_REQUIRE(channel != nullptr);
        for (const ContactEvent& event : channel->read(fixture.clock.tick())) {
            if (event.phase == ContactPhase::Enter && physics_enter_tick == 0U) {
                physics_enter_tick = fixture.clock.tick();
            }
        }
        CY_REQUIRE(schedule.run_serial(cy::ecs::Stage::Simulation).has_value());
    }

    // The crate landed, the Physics stage reported it, and the Simulation stage of THAT tick read
    // it — once, naming the two entities through the bodies' user data.
    CY_REQUIRE_NE(physics_enter_tick, 0U);
    CY_CHECK_EQ(reader.enters, 1U);
    CY_CHECK_EQ(reader.enter_tick, physics_enter_tick);
    CY_CHECK_EQ(reader.stale, 0U);
    CY_CHECK_GT(reader.records, 1U);  // the landing's Stay records follow it, tick by tick
    const auto crate_bits = static_cast<UserData>(crate.bits());
    CY_CHECK((reader.first_a == crate_bits || reader.first_b == crate_bits));
    CY_CHECK_NE(reader.first_a, reader.first_b);
    CY_CHECK_EQ(fixture.bridge->statistics().collisions_dropped, 0U);
    CY_CHECK_EQ(fixture.bridge->statistics().collisions_sent, reader.records);
}
