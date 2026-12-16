// SPDX-License-Identifier: MIT
// Composition, local players, and gameplay death. `gameplay-framework`, closed at M11.e.
//
// Four requirements meet here, each at the size it is cheap to observe at:
//
//   "Gameplay concepts are data and services" — a character is five components on an entity, and
//   every controllable character is found by asking for those components. No type test is
//   available to make: the engine declares no character type to test against, which
//   tools/gameplay/check_no_hierarchy.py holds for the headers.
//
//   "Participants, players, and local players" — two local humans in one process each own a
//   viewport, an input user and a listener, none shared; a remote participant is refused all three;
//   and an avatar destroyed and replaced leaves the participant and its player fragments alone.
//
//   "Gameplay lifecycle and death" — defeat is not destruction: the vehicle stays as a wreck the
//   marker component finds, and its death logic runs once. A despawn's reason carries a tag.
//
// The streaming half of that last requirement, and gameplay references, need cooked cells and a
// save; they are integration.gameplay_world (test_framework_world.cpp).

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/type_info.h>
#include <cy/ecs/query.h>
#include <cy/ecs/world.h>
#include <cy/gameplay/context.h>
#include <cy/gameplay/control.h>
#include <cy/gameplay/fragments.h>
#include <cy/gameplay/lifecycle.h>
#include <cy/gameplay/local_players.h>
#include <cy/gameplay/tags.h>
#include <cy/test/test.h>

namespace {

using namespace cy;
using namespace cy::gameplay;

Allocator& memory() noexcept {
    return system_allocator(MemoryDomain::World);
}

// The semantic pieces a character is made of. Plain data; none of them knows the others exist.
struct Movement {
    f32 speed = 0.0F;
};
struct Body {
    f32 radius = 0.0F;
};
struct Animation {
    u32 clip = 0;
};
struct Health {
    i32 points = 0;
};
struct Controlled {
    u32 channel_mask = 0;
};
struct Defeated {};

// Identifiers in the 9800s: visibly not ones identity/manifest.toml issued, and clear of the ECS
// (9000s), world (9100s) and save-translation (9700s) suites.
template <class T>
const reflect::TypeInfo& descriptor(const char* name, u32 id) noexcept {
    static reflect::TypeInfo info;
    info.name = name;
    info.id = reflect::TypeId(id);
    info.size = static_cast<u32>(sizeof(T));
    info.alignment = static_cast<u32>(alignof(T));
    info.trivially_relocatable = true;
    return info;
}

struct Kinds {
    ecs::ComponentTypeId movement = ecs::kInvalidComponent;
    ecs::ComponentTypeId body = ecs::kInvalidComponent;
    ecs::ComponentTypeId animation = ecs::kInvalidComponent;
    ecs::ComponentTypeId health = ecs::kInvalidComponent;
    ecs::ComponentTypeId controlled = ecs::kInvalidComponent;
    ecs::ComponentTypeId defeated = ecs::kInvalidComponent;
};

Kinds register_kinds(ecs::World& world) {
    Kinds kinds;
    auto& components = world.components();
    kinds.movement = *components.register_reflected(descriptor<Movement>("Movement", 9801));
    kinds.body = *components.register_reflected(descriptor<Body>("Body", 9802));
    kinds.animation = *components.register_reflected(descriptor<Animation>("Animation", 9803));
    kinds.health = *components.register_reflected(descriptor<Health>("Health", 9804));
    kinds.controlled = *components.register_reflected(descriptor<Controlled>("Controlled", 9805));
    ecs::ComponentOptions tag;
    tag.kind = ecs::ComponentKind::Tag;
    kinds.defeated = *components.register_reflected(descriptor<Defeated>("Defeated", 9806), tag);
    return kinds;
}

ecs::Entity spawn(ecs::World& world, std::initializer_list<ecs::ComponentTypeId> components) {
    auto created =
        world.create(Span<const ecs::ComponentTypeId>(components.begin(), components.size()));
    CY_REQUIRE(created.has_value());
    return *created;
}

/// Every entity a query over `components` visits.
u32 count_matching(ecs::World& world, std::initializer_list<ecs::ComponentTypeId> components) {
    ecs::QueryDesc desc(memory());
    for (const ecs::ComponentTypeId component : components) {
        CY_REQUIRE(desc.read(component).has_value());
    }
    ecs::Query query(world, std::move(desc));
    CY_REQUIRE(query.refresh().has_value());
    return static_cast<u32>(query.entity_count());
}

struct DeathLog {
    u32 deaths = 0;
    ecs::Entity last;
    u32 departures = 0;
    DespawnReason last_reason;
};

void on_death(void* user, ecs::Entity entity, u64 /*tick*/) noexcept {
    auto* log = static_cast<DeathLog*>(user);
    ++log->deaths;
    log->last = entity;
}

void on_despawn(void* user, const Departure& departure) noexcept {
    auto* log = static_cast<DeathLog*>(user);
    ++log->departures;
    log->last_reason = departure.reason;
}

}  // namespace

CY_TEST_CASE("gameplay: a character is a composition, and every controllable one is a query") {
    ecs::World world(memory());
    CY_REQUIRE(world.initialize().has_value());
    const Kinds k = register_kinds(world);

    // Three characters: the five components and nothing else marks them as such.
    const ecs::Entity hero =
        spawn(world, {k.movement, k.body, k.animation, k.health, k.controlled});
    (void)spawn(world, {k.movement, k.body, k.animation, k.health, k.controlled});
    (void)spawn(world, {k.movement, k.body, k.animation, k.health, k.controlled});
    // A character nobody controls yet, a controllable vehicle with no animation, and a structure.
    (void)spawn(world, {k.movement, k.body, k.animation, k.health});
    (void)spawn(world, {k.movement, k.body, k.health, k.controlled});
    (void)spawn(world, {k.body, k.health});

    // The role "controllable character" is the component set; the query is the whole test.
    CY_CHECK_EQ(count_matching(world, {k.movement, k.body, k.animation, k.health, k.controlled}),
                3U);
    // A role is something an entity HAS: adding control to the idle character makes it one, with
    // no change of type, and removing animation from the hero makes him a different composition.
    CY_CHECK_EQ(count_matching(world, {k.controlled}), 4U);
    CY_REQUIRE(world.remove(hero, k.animation).has_value());
    CY_CHECK_EQ(count_matching(world, {k.movement, k.body, k.animation, k.health, k.controlled}),
                2U);
    CY_CHECK(world.is_alive(hero));
}

CY_TEST_CASE("gameplay: two local players each own a viewport, an input user and a listener") {
    GameSession session(memory(), 0x5EEDULL);
    const ParticipantId left =
        *session.add_participant(ParticipantKind::LocalHuman, Name::intern("left"), 1, 0);
    const ParticipantId right =
        *session.add_participant(ParticipantKind::LocalHuman, Name::intern("right"), 2, 1);
    const ParticipantId remote =
        *session.add_participant(ParticipantKind::RemoteHuman, Name::intern("remote"), 2, 2);

    ViewportRect halves[2];
    CY_REQUIRE(split_screen(1920, 1080, 2, halves).has_value());
    LocalPlayers players;
    CY_REQUIRE(players.add(session, left, halves[0], 0, 0).has_value());
    CY_REQUIRE(players.add(session, right, halves[1], 1, 1).has_value());

    CY_REQUIRE_EQ(players.count(), 2U);
    const LocalPlayer* a = players.find(left);
    const LocalPlayer* b = players.find(right);
    CY_REQUIRE(a != nullptr);
    CY_REQUIRE(b != nullptr);
    CY_CHECK(a->viewport == (ViewportRect{0, 0, 960, 1080}));
    CY_CHECK(b->viewport == (ViewportRect{960, 0, 960, 1080}));
    CY_CHECK_NE(a->input_user, b->input_user);
    CY_CHECK_NE(a->listener, b->listener);
    CY_CHECK_FALSE(a->viewport.overlaps(b->viewport));

    // Nothing may be shared: a third local human asking for either player's input user, listener
    // or screen area is refused, each by name.
    const ParticipantId third =
        *session.add_participant(ParticipantKind::LocalHuman, Name::intern("third"), 1, 2);
    CY_CHECK_FALSE(players.add(session, third, ViewportRect{0, 1080, 960, 1}, 1, 2).has_value());
    CY_CHECK_FALSE(players.add(session, third, ViewportRect{0, 1080, 960, 1}, 2, 0).has_value());
    CY_CHECK_FALSE(players.add(session, third, ViewportRect{900, 0, 100, 100}, 2, 2).has_value());
    // A remote participant needs none of the three, so it is given none: the refusal is structural.
    CY_CHECK_FALSE(players.add(session, remote, ViewportRect{0, 1080, 960, 1}, 3, 3).has_value());
    CY_CHECK(players.find(remote) == nullptr);
    CY_CHECK_EQ(players.count(), 2U);
}

CY_TEST_CASE("gameplay: a destroyed and respawned avatar leaves identity and player state alone") {
    ecs::World world(memory());
    CY_REQUIRE(world.initialize().has_value());
    const Kinds k = register_kinds(world);

    GameSession session(memory(), 0x5EEDULL);
    const ParticipantId player =
        *session.add_participant(ParticipantKind::LocalHuman, Name::intern("player"), 1, 0);
    FragmentStore fragments(memory());
    FragmentDeclaration score;
    score.name = Name::intern("score");
    score.stable_id = 0x5C0E;
    score.scope = FragmentScope::Player;
    score.persistence = PersistenceClass::SaveGame;
    score.size = static_cast<u16>(sizeof(u32));
    const FragmentId score_id = *fragments.register_fragment(score);
    CY_REQUIRE(fragments.add_player(player).has_value());
    CY_REQUIRE(fragments.write_value(score_id, u32{7}, player).has_value());

    ControlRegistry control(memory());
    const ControlSourceId source =
        *control.create_source(ControlSourceKind::Human, player, Name::intern("pad"));
    const ecs::Entity first =
        spawn(world, {k.movement, k.body, k.animation, k.health, k.controlled});
    CY_REQUIRE(control.bind_entity(source, channels::movement(), first).has_value());

    // The avatar dies and is removed — a death, so the death logic runs.
    Lifecycle lifecycle(memory());
    DeathLog log;
    CY_REQUIRE(lifecycle.observe_death(&on_death, &log).has_value());
    CY_REQUIRE(lifecycle.despawn(first, DespawnReason{DespawnCause::Destroyed}, 40).has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK_EQ(log.deaths, 1U);
    CY_CHECK_FALSE(world.is_alive(first));
    control.unbind(source, channels::movement());

    // The respawn is a new entity bound to the same source.
    const ecs::Entity second =
        spawn(world, {k.movement, k.body, k.animation, k.health, k.controlled});
    CY_REQUIRE(control.bind_entity(source, channels::movement(), second).has_value());

    const Participant* record = session.participant(player);
    CY_REQUIRE(record != nullptr);
    CY_CHECK(record->id == player);
    CY_CHECK_EQ(record->local_player, 0U);
    CY_CHECK(control.source(source)->participant == player);
    CY_CHECK(control.controls(source, second, channels::movement()));
    CY_CHECK_FALSE(control.controls(source, first, channels::movement()));
    u32 kept = 0;
    CY_REQUIRE(fragments.read_value(score_id, kept, player).has_value());
    CY_CHECK_EQ(kept, 7U);
    CY_CHECK_EQ(session.participant_count(), 1U);
}

CY_TEST_CASE("gameplay: a defeated vehicle remains as a wreck, and its death runs once") {
    ecs::World world(memory());
    CY_REQUIRE(world.initialize().has_value());
    const Kinds k = register_kinds(world);
    const ecs::Entity tank = spawn(world, {k.movement, k.body, k.health, k.controlled});
    const ecs::Entity jeep = spawn(world, {k.movement, k.body, k.health, k.controlled});

    Lifecycle lifecycle(memory());
    lifecycle.set_defeated_marker(k.defeated);
    DeathLog log;
    CY_REQUIRE(lifecycle.observe_death(&on_death, &log).has_value());
    CY_REQUIRE(lifecycle.observe_despawn(&on_despawn, &log).has_value());

    CY_REQUIRE(lifecycle.defeat(tank, 12).has_value());
    // Queued, not applied: a system iterating chunks does not see the world move under it.
    CY_CHECK_EQ(log.deaths, 0U);
    CY_CHECK_FALSE(world.has(tank, k.defeated));
    CY_REQUIRE(lifecycle.flush(world).has_value());

    // Gameplay death did not destroy it: the wreck is an entity, and the marker finds it.
    CY_CHECK(world.is_alive(tank));
    CY_CHECK(lifecycle.defeated(tank));
    CY_CHECK(world.has(tank, k.defeated));
    CY_CHECK_EQ(count_matching(world, {k.defeated}), 1U);
    CY_CHECK_EQ(log.deaths, 1U);
    CY_CHECK(log.last == tank);
    CY_CHECK_EQ(log.departures, 0U);
    CY_CHECK_FALSE(lifecycle.defeated(jeep));

    // Defeating it again is refused, so its death logic cannot run twice; clearing the wreck later
    // is a removal and not a second death.
    CY_CHECK_FALSE(lifecycle.defeat(tank, 13).has_value());
    CY_REQUIRE(lifecycle.despawn(tank, DespawnReason{DespawnCause::Destroyed}, 90).has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK_EQ(log.deaths, 1U);
    CY_CHECK_EQ(log.departures, 1U);
    CY_CHECK_FALSE(world.is_alive(tank));
}

CY_TEST_CASE("gameplay: a despawn reason is one of six causes, refined by a gameplay tag") {
    ecs::World world(memory());
    CY_REQUIRE(world.initialize().has_value());
    const Kinds k = register_kinds(world);
    TagRegistry tags(memory());
    const TagId scripted = *tags.declare("Despawn.Scripted");
    const TagId cutscene = *tags.declare("Despawn.Scripted.Cutscene");

    Lifecycle lifecycle(memory());
    DeathLog log;
    CY_REQUIRE(lifecycle.observe_death(&on_death, &log).has_value());
    CY_REQUIRE(lifecycle.observe_despawn(&on_despawn, &log).has_value());

    const ecs::Entity extra = spawn(world, {k.movement, k.body});
    CY_REQUIRE(
        lifecycle.despawn(extra, DespawnReason{DespawnCause::Scripted, cutscene}, 5).has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK_FALSE(world.is_alive(extra));
    CY_CHECK_EQ(log.departures, 1U);
    CY_CHECK(log.last_reason.cause == DespawnCause::Scripted);
    CY_CHECK(tags.matches(scripted, log.last_reason.detail));
    // A scripted removal is not a death.
    CY_CHECK_EQ(log.deaths, 0U);

    CY_CHECK(despawn_is_death(DespawnCause::Destroyed));
    for (const DespawnCause cause :
         {DespawnCause::StreamedOut, DespawnCause::SessionEnded, DespawnCause::Replaced,
          DespawnCause::Scripted, DespawnCause::Editor}) {
        CY_CHECK_FALSE(despawn_is_death(cause));
    }
    CY_CHECK_FALSE(lifecycle.despawn(extra, DespawnReason{DespawnCause::Count}, 6).has_value());
}
