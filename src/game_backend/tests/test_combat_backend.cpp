// SPDX-License-Identifier: MIT
// integration.game_backend_combat — `CombatAdapter` over a real navigation mesh and crowd, through
// the ABI table. Openspec change `fight-in-an-authored-game`.
//
// The rules (cy/gameplay/combat_rules.h) are tested with the lockstep session, which fights by them
// too. This is what an authored game adds: who is where, whom a unit picks, that it leaves a
// group's way and comes back to it, structures, the dead, and that a battle is the same on every
// run.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>
#include <cy/core/memory/hash.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/combat_backend.h>
#include <cy/game_backend/navigation_backend.h>
#include <cy/navigation/components.h>
#include <cy/navigation/navmesh.h>
#include <cy/navigation/query.h>
#include <cy/test/quiet_host.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace {

using namespace cy;
using namespace cy::navigation;

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::World);
}

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

constexpr f32 kTile = 16.0F;
constexpr f32 kDelta = 1.0F / 60.0F;

/// Flat ground of one quad a tile.
NavTileData ground(TileCoord coord) noexcept {
    NavTileData data(allocator());
    data.coord = coord;
    const Vec3 corner{static_cast<f32>(coord.x) * kTile, 0.0F, static_cast<f32>(coord.z) * kTile};
    for (const Vec3 at : {Vec3{0.0F, 0.0F, 0.0F}, Vec3{kTile, 0.0F, 0.0F}, Vec3{kTile, 0.0F, kTile},
                          Vec3{0.0F, 0.0F, kTile}}) {
        CY_REQUIRE(data.vertices().push_back(corner + at).has_value());
    }
    NavPoly poly;
    poly.corner_count = 4;
    poly.cost = 1.0F;
    CY_REQUIRE(data.polys().push_back(poly).has_value());
    for (u32 index = 0; index < 4U; ++index) {
        CY_REQUIRE(data.corners().push_back(index).has_value());
    }
    data.finalise();
    return data;
}

/// Where the entities that are not agents are.
class Places final : public game_backend::AgentMotion {
public:
    std::map<CyEntity, Vec3> at;

    bool position(CyEntity entity, Vec3& out) const noexcept override {
        const auto found = at.find(entity);
        if (found == at.end()) {
            return false;
        }
        out = found->second;
        return true;
    }
    Vec3 drive(CyEntity /*entity*/, Vec3 from, Vec3 velocity, f32 dt) noexcept override {
        return from + (velocity * dt);
    }
};

/// Open ground of three by three tiles, and a battle on it.
struct Field {
    ecs::World world{allocator()};
    NavComponents components;
    NavMesh mesh{allocator(), Name::intern("game-backend.combat"), kTile};
    PathQueue queue{allocator(), mesh, 3};
    NavWorlds worlds{allocator()};
    abi::Host host{system_allocator(MemoryDomain::Scripting)};
    abi::World binding{allocator(), world};
    Places places;
    game_backend::NavigationAdapter* navigation = nullptr;
    game_backend::CombatAdapter* combat = nullptr;

    Field() {
        for (i32 index = 0; index < 9; ++index) {
            CY_REQUIRE(mesh.add_tile(ground(TileCoord{index % 3, index / 3, 0})).has_value());
        }
        AgentProfile profile;
        profile.radius = 0.35F;
        profile.cell_size = 0.5F;
        mesh.set_profile(profile);
        CY_REQUIRE(world.initialize().has_value());
        const Expected<NavComponents, Error> ids = NavComponents::register_all(world);
        CY_REQUIRE(ids.has_value());
        components = *ids;
        CY_REQUIRE(worlds.bind(0, mesh, queue).has_value());
        navigation = new game_backend::NavigationAdapter(allocator(), world, components, worlds,
                                                         host.game.clock, {});
        combat = new game_backend::CombatAdapter(allocator(), world, *navigation, &places);
        game_backend::bind(host, navigation);
        game_backend::bind(host, combat);
        host.bind_world(&binding);
        host.game.clock.tick = 1;
    }
    ~Field() {
        game_backend::bind(host, static_cast<game_backend::CombatAdapter*>(nullptr));
        game_backend::bind(host, static_cast<game_backend::NavigationAdapter*>(nullptr));
        host.bind_world(nullptr);
        delete combat;
        delete navigation;
    }
    Field(const Field&) = delete;
    Field& operator=(const Field&) = delete;

    [[nodiscard]] CyEngine engine() noexcept { return &host; }

    [[nodiscard]] CyEntity entity() noexcept {
        const Expected<ecs::Entity, Error> made = world.create();
        CY_REQUIRE(made.has_value());
        return made->bits();
    }
    /// An agent that is not armed.
    [[nodiscard]] CyEntity agent(Vec3 position) noexcept {
        const CyEntity made = entity();
        NavAgent initial;
        initial.position = position;
        CY_REQUIRE(world.add(ecs::Entity::from_bits(made), components.agent, &initial).has_value());
        CyNavAgentParams params{};
        params.struct_size = sizeof(params);
        params.max_speed = 4.0F;
        params.radius = 0.35F;
        CY_REQUIRE(table().nav_agent_configure(engine(), made, &params) == CY_RESULT_OK);
        return made;
    }
    [[nodiscard]] CyEntity unit(const CyCombatSpec& spec, Vec3 position) noexcept {
        const CyEntity made = agent(position);
        CY_REQUIRE(table().combat_arm(engine(), made, &spec) == CY_RESULT_OK);
        return made;
    }
    /// Four metres by four.
    [[nodiscard]] CyEntity building(CyCombatSpec spec, Vec3 position) noexcept {
        const CyEntity made = entity();
        places.at[made] = position;
        spec.flags = CY_COMBAT_STRUCTURE;
        spec.half_extents[0] = 2.0F;
        spec.half_extents[1] = 2.0F;
        CY_REQUIRE(table().combat_arm(engine(), made, &spec) == CY_RESULT_OK);
        return made;
    }

    /// What a tick's scripts do, then the battle, then the walking.
    template <class Scripts>
    void tick(const Scripts& scripts) noexcept {
        {
            const abi::game::PhaseScope fixed(host.game.clock, CY_PHASE_FIXED_UPDATE);
            scripts();
        }
        CY_REQUIRE(combat->update(host.game.clock.tick, kDelta).has_value());
        CY_REQUIRE(navigation->update(kDelta).has_value());
        ++host.game.clock.tick;
    }
    void run(u32 ticks) noexcept {
        for (u32 index = 0; index < ticks; ++index) {
            tick([] {});
        }
    }
    CyResult order(const std::vector<CyEntity>& units, CyCombatOrderKind kind, Vec3 point = {},
                   CyEntity target = CY_ENTITY_NULL) noexcept {
        CyCombatOrder order{};
        order.struct_size = sizeof(order);
        order.kind = static_cast<u32>(kind);
        order.target = target;
        order.point[0] = point.x;
        order.point[1] = point.y;
        order.point[2] = point.z;
        order.spacing = 0.9F;
        CyResult answered = CY_RESULT_OK;
        tick([&] {
            answered = table().combat_order(engine(), units.data(), static_cast<u32>(units.size()),
                                            &order);
        });
        return answered;
    }

    [[nodiscard]] CyCombatState state(CyEntity entity) noexcept {
        CyCombatState out{};
        out.struct_size = sizeof(out);
        CY_REQUIRE(table().combat_state(engine(), entity, &out) == CY_RESULT_OK);
        return out;
    }
    [[nodiscard]] Vec3 at(CyEntity entity) const noexcept {
        game_backend::NavigationAdapter::Body body;
        CY_REQUIRE(navigation->body(entity, body));
        return body.position;
    }
    [[nodiscard]] bool alive(CyEntity entity) noexcept {
        return (state(entity).flags & CY_COMBAT_ALIVE) != 0U;
    }
};

CyCombatSpec soldier(u32 side) noexcept {
    CyCombatSpec spec{};
    spec.struct_size = sizeof(spec);
    spec.side = side;
    spec.health = 60;
    spec.armour = 2;
    spec.damage = 12;
    spec.cooldown = 0.5F;
    spec.range = 0.5F;
    spec.sight = 8.0F;
    return spec;
}
CyCombatSpec archer(u32 side) noexcept {
    CyCombatSpec spec = soldier(side);
    spec.health = 40;
    spec.armour = 0;
    spec.damage = 8;
    spec.range = 7.0F;
    spec.sight = 10.0F;
    return spec;
}
/// One that is fought and does not fight.
CyCombatSpec harmless(u32 side) noexcept {
    CyCombatSpec spec = soldier(side);
    spec.damage = 0;
    return spec;
}

constexpr u32 kBlue = 0;
constexpr u32 kRed = 1;

}  // namespace

CY_TEST_CASE("a hit takes what armour leaves of it, at the pace of the cooldown") {
    Field field;
    const CyEntity blue = field.unit(archer(kBlue), Vec3{10.0F, 0.0F, 10.0F});
    CyCombatSpec thick = harmless(kRed);
    thick.armour = 3;
    const CyEntity red = field.unit(thick, Vec3{15.0F, 0.0F, 10.0F});
    field.run(1);
    // 8 through 3, at once.
    CY_CHECK_EQ(field.state(red).health, 55U);
    const u32 now = field.state(blue).flags;
    CY_CHECK_EQ(now, CY_COMBAT_ALIVE | CY_COMBAT_ENGAGED | CY_COMBAT_STRUCK);
    CY_CHECK_EQ(field.state(blue).target, red);
    // Half a second is thirty steps.
    field.run(29);
    CY_CHECK_EQ(field.state(red).health, 55U);
    CY_CHECK_EQ(field.state(blue).flags & CY_COMBAT_STRUCK, 0U);
    field.run(1);
    CY_CHECK_EQ(field.state(red).health, 50U);
    // It takes ten more, and then the last.
    field.run(9U * 30U);
    CY_CHECK_EQ(field.state(red).health, 5U);
    CY_CHECK(field.alive(red));
    field.run(30);
    CY_CHECK_EQ(field.state(red).health, 0U);
    CY_CHECK_FALSE(field.alive(red));
    CY_CHECK_EQ(field.state(blue).kills, 1U);
    // Nor whom it was about: a game that looks there may have destroyed it by now.
    CY_CHECK_EQ(field.state(blue).target, CY_ENTITY_NULL);
}

CY_TEST_CASE("the dead are out of the crowd at once, and forgotten with their entities") {
    Field field;
    const CyEntity blue = field.unit(archer(kBlue), Vec3{10.0F, 0.0F, 10.0F});
    CyCombatSpec weak = soldier(kRed);
    weak.health = 1;
    const CyEntity red = field.unit(weak, Vec3{13.0F, 0.0F, 10.0F});
    field.run(1);
    CY_CHECK_FALSE(field.alive(red));
    game_backend::NavigationAdapter::Body gone;
    CY_CHECK_FALSE(field.navigation->body(red, gone));
    // Still there to be asked about; an order passes over it, and so does one to fight it.
    CY_CHECK_EQ(field.order({red}, CY_COMBAT_ORDER_MOVE, Vec3{1.0F, 0.0F, 1.0F}), CY_RESULT_OK);
    CY_CHECK_EQ(field.order({blue}, CY_COMBAT_ORDER_ATTACK, {}, red), CY_RESULT_OK);
    CY_CHECK_EQ(field.state(blue).stance, static_cast<u32>(CY_COMBAT_STANCE_IDLE));
    CY_CHECK_EQ(field.combat->count(), 2U);
    CY_REQUIRE(field.world.destroy(ecs::Entity::from_bits(red)).has_value());
    field.run(1);
    CY_CHECK_EQ(field.combat->count(), 1U);
    CyCombatState state{};
    state.struct_size = sizeof(state);
    CY_CHECK_EQ(table().combat_state(field.engine(), red, &state), CY_RESULT_NOT_FOUND);
    abi::clear_last_error();
}

CY_TEST_CASE("armed again, one has its new numbers and its old harm") {
    Field field;
    const CyEntity blue = field.unit(archer(kBlue), Vec3{10.0F, 0.0F, 10.0F});
    const CyEntity red = field.unit(harmless(kRed), Vec3{13.0F, 0.0F, 10.0F});
    field.run(1);
    CY_CHECK_EQ(field.state(red).health, 54U);
    CyCombatSpec better = harmless(kRed);
    better.health = 100;
    CY_CHECK_EQ(table().combat_arm(field.engine(), red, &better), CY_RESULT_OK);
    CY_CHECK_EQ(field.state(red).health, 94U);
    CY_CHECK_EQ(field.state(red).max_health, 100U);
    better.health = 3;
    CY_CHECK_EQ(table().combat_arm(field.engine(), red, &better), CY_RESULT_OK);
    CY_CHECK_EQ(field.state(red).health, 1U);
    field.run(30);
    CY_CHECK_FALSE(field.alive(red));
    CY_CHECK_EQ(table().combat_arm(field.engine(), red, &better), CY_RESULT_OK);
    CY_CHECK_FALSE(field.alive(red));
    CY_CHECK_EQ(field.state(blue).kills, 1U);
}

CY_TEST_CASE("only an agent fights as a unit, and only units take orders, all or none") {
    Field field;
    const CyEntity nobody = field.entity();
    const CyCombatSpec spec = soldier(kBlue);
    CY_CHECK_EQ(table().combat_arm(field.engine(), nobody, &spec), CY_RESULT_NOT_FOUND);
    const CyEntity blue = field.unit(spec, Vec3{10.0F, 0.0F, 10.0F});
    const CyEntity friendly = field.unit(spec, Vec3{12.0F, 0.0F, 10.0F});
    const CyEntity tower = field.building(archer(kBlue), Vec3{40.0F, 0.0F, 40.0F});
    const CyEntity unarmed = field.agent(Vec3{5.0F, 0.0F, 5.0F});
    const Vec3 there{20.0F, 0.0F, 20.0F};
    CY_CHECK_EQ(field.order({blue, tower}, CY_COMBAT_ORDER_MOVE, there), CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(field.order({blue, unarmed}, CY_COMBAT_ORDER_MOVE, there), CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(field.order({blue}, CY_COMBAT_ORDER_ATTACK, {}, unarmed), CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(field.order({blue}, CY_COMBAT_ORDER_ATTACK, {}, friendly),
                CY_RESULT_INVALID_ARGUMENT);
    field.run(30);
    CY_CHECK_EQ(field.state(blue).stance, static_cast<u32>(CY_COMBAT_STANCE_IDLE));
    CY_CHECK_LT(length(field.at(blue) - Vec3{10.0F, 0.0F, 10.0F}), 0.01F);
    abi::clear_last_error();
}

CY_TEST_CASE("one that stands goes for an enemy in its sight, and one that holds does not") {
    for (const bool holds : {false, true}) {
        Field field;
        const Vec3 post{10.0F, 0.0F, 10.0F};
        const CyEntity blue = field.unit(soldier(kBlue), post);
        const CyEntity red = field.unit(harmless(kRed), Vec3{16.0F, 0.0F, 10.0F});
        CY_CHECK_EQ(field.order({blue}, holds ? CY_COMBAT_ORDER_HOLD : CY_COMBAT_ORDER_STOP),
                    CY_RESULT_OK);
        field.run(400);
        CY_CHECK_EQ(field.alive(red), holds);
        CY_CHECK_EQ(length(field.at(blue) - post) < 0.01F, holds);
        if (!holds) {
            continue;
        }
        // What comes in its range it fights where it is.
        const CyEntity near = field.unit(harmless(kRed), Vec3{11.1F, 0.0F, 10.0F});
        field.run(200);
        CY_CHECK_FALSE(field.alive(near));
        CY_CHECK_LT(length(field.at(blue) - post), 0.01F);
    }
}

CY_TEST_CASE("nobody sees farther than their sight, or lets go of whom they picked just past it") {
    Field field;
    const CyEntity blue = field.unit(soldier(kBlue), Vec3{10.0F, 0.0F, 10.0F});
    // 8 metres of sight and two radii.
    const CyEntity red = field.unit(harmless(kRed), Vec3{18.8F, 0.0F, 10.0F});
    field.run(30);
    CY_CHECK_EQ(field.state(blue).target, CY_ENTITY_NULL);
    const CyEntity nearer = field.unit(harmless(kRed), Vec3{18.6F, 0.0F, 10.0F});
    field.run(1);
    CY_CHECK_EQ(field.state(blue).target, nearer);
    CY_CHECK((field.state(blue).flags & CY_COMBAT_CHASING) != 0U);
    // It runs, and faster than whoever is behind it.
    CyNavAgentParams swift{};
    swift.struct_size = sizeof(swift);
    swift.max_speed = 8.0F;
    swift.radius = 0.35F;
    CY_REQUIRE(table().nav_agent_configure(field.engine(), nearer, &swift) == CY_RESULT_OK);
    CY_CHECK_EQ(field.order({red, nearer}, CY_COMBAT_ORDER_MOVE, Vec3{47.0F, 0.0F, 10.0F}),
                CY_RESULT_OK);
    const auto apart = [&] { return length(field.at(nearer) - field.at(blue)) - 0.7F; };
    f32 farthest = 0.0F;
    for (u32 tick = 0; tick < 240U && field.state(blue).target == nearer; ++tick) {
        farthest = std::max(farthest, apart());
        field.run(1);
    }
    CY_CHECK_NE(field.state(blue).target, nearer);
    CY_CHECK_GT(farthest, 11.5F);
    CY_CHECK_LT(farthest, 12.5F);
}

CY_TEST_CASE("one that finds no way to an enemy goes on with its own") {
    Field field;
    // Ground of its own, a tile off the rest.
    CY_REQUIRE(field.mesh.add_tile(ground(TileCoord{1, 4, 0})).has_value());
    const CyEntity blue = field.unit(soldier(kBlue), Vec3{4.0F, 0.0F, 44.0F});
    const CyEntity far = field.unit(harmless(kRed), Vec3{24.0F, 0.0F, 65.0F});
    CyCombatSpec watchful = soldier(kBlue);
    watchful.sight = 25.0F;
    CY_REQUIRE(table().combat_arm(field.engine(), blue, &watchful) == CY_RESULT_OK);
    const Vec3 there{44.0F, 0.0F, 44.0F};
    CY_CHECK_EQ(field.order({blue}, CY_COMBAT_ORDER_ATTACK_MOVE, there), CY_RESULT_OK);
    bool saw = false;
    for (u32 tick = 0; tick < 1500U; ++tick) {
        field.run(1);
        saw = saw || field.state(blue).target == far;
    }
    CY_CHECK(saw);
    CY_CHECK(field.alive(far));
    CY_CHECK_LT(length(field.at(blue) - there), 1.0F);
    // What an order names is another thing.
    CY_CHECK_EQ(field.order({blue}, CY_COMBAT_ORDER_ATTACK, {}, far), CY_RESULT_OK);
    field.run(300);
    CY_CHECK_EQ(field.state(blue).target, far);
}

CY_TEST_CASE("a unit picks who can strike back, then who walks, then what stands") {
    Field field;
    const CyEntity wall = field.building(harmless(kRed), Vec3{13.5F, 0.0F, 10.0F});
    const CyEntity blue = field.unit(archer(kBlue), Vec3{10.0F, 0.0F, 10.0F});
    field.run(1);
    CY_CHECK_EQ(field.state(blue).target, wall);
    // It looks round again within a quarter of a second, for those who strike back and no others.
    const CyEntity worker = field.unit(harmless(kRed), Vec3{10.0F, 0.0F, 13.0F});
    field.run(20);
    CY_CHECK_EQ(field.state(blue).target, wall);
    const CyEntity enemy = field.unit(archer(kRed), Vec3{10.0F, 0.0F, 16.0F});
    field.run(20);
    CY_CHECK_EQ(field.state(blue).target, enemy);

    const CyEntity other = field.unit(archer(kBlue), Vec3{10.0F, 0.0F, 9.0F});
    CY_REQUIRE(field.world.destroy(ecs::Entity::from_bits(enemy)).has_value());
    field.run(1);
    CY_CHECK_EQ(field.state(other).target, worker);

    // An order's target is the one that is fought, whoever else there is.
    const CyEntity again = field.unit(archer(kRed), Vec3{10.0F, 0.0F, 16.0F});
    CY_CHECK_EQ(field.order({blue}, CY_COMBAT_ORDER_ATTACK, {}, wall), CY_RESULT_OK);
    field.run(40);
    CY_CHECK_EQ(field.state(blue).target, wall);
    CY_CHECK_EQ(field.state(other).target, again);
}

CY_TEST_CASE("of two as near, everybody picks the same one") {
    Field field;
    const CyEntity first = field.unit(harmless(kRed), Vec3{20.0F, 0.0F, 25.0F});
    const CyEntity second = field.unit(harmless(kRed), Vec3{20.0F, 0.0F, 15.0F});
    const CyEntity blue = field.unit(archer(kBlue), Vec3{20.0F, 0.0F, 20.0F});
    field.run(1);
    CY_CHECK_EQ(field.state(blue).target, std::min(first, second));
}

CY_TEST_CASE("one told to move passes enemies by, and one told to attack-move fights and goes on") {
    for (const bool fights : {false, true}) {
        Field field;
        std::vector<CyEntity> army;
        army.reserve(6);
        for (u32 index = 0; index < 6U; ++index) {
            army.push_back(field.unit(soldier(kBlue),
                                      Vec3{4.0F, 0.0F, 20.0F + (0.9F * static_cast<f32>(index))}));
        }
        const CyEntity red = field.unit(harmless(kRed), Vec3{22.0F, 0.0F, 27.0F});
        const Vec3 there{42.0F, 0.0F, 22.0F};
        CY_CHECK_EQ(
            field.order(army, fights ? CY_COMBAT_ORDER_ATTACK_MOVE : CY_COMBAT_ORDER_MOVE, there),
            CY_RESULT_OK);
        CY_CHECK_EQ(
            field.state(army[0]).stance,
            static_cast<u32>(fights ? CY_COMBAT_STANCE_ATTACK_MOVE : CY_COMBAT_STANCE_MOVE));
        field.run(1200);
        CY_CHECK_EQ(field.alive(red), !fights);
        for (const CyEntity each : army) {
            CY_CHECK_LT(length(field.at(each) - there), 3.0F);
            // There, it stands and fights what comes.
            CY_CHECK_EQ(field.state(each).stance, static_cast<u32>(CY_COMBAT_STANCE_IDLE));
        }
    }
}

CY_TEST_CASE("a group sent at somebody far away gets there, fells them and stands") {
    for (const bool walks : {false, true}) {
        Field field;
        std::vector<CyEntity> army;
        army.reserve(6);
        for (u32 index = 0; index < 6U; ++index) {
            army.push_back(field.unit(soldier(kBlue),
                                      Vec3{4.0F, 0.0F, 20.0F + (0.9F * static_cast<f32>(index))}));
        }
        // Somebody nearer, whom the order is not about, and the one it is, who may walk off.
        const CyEntity other = field.unit(harmless(kRed), Vec3{20.0F, 0.0F, 25.0F});
        const CyEntity red = field.unit(harmless(kRed), Vec3{38.0F, 0.0F, 22.0F});
        CY_CHECK_EQ(field.order(army, CY_COMBAT_ORDER_ATTACK, {}, red), CY_RESULT_OK);
        if (walks) {
            CY_CHECK_EQ(field.order({red}, CY_COMBAT_ORDER_MOVE, Vec3{38.0F, 0.0F, 45.0F}),
                        CY_RESULT_OK);
        }
        // Together, until they are near.
        field.run(120);
        game_backend::NavigationAdapter::Body body;
        CY_CHECK(field.navigation->body(army[0], body));
        CY_CHECK_FALSE(body.away);
        CY_CHECK_GT(body.position.x, 8.0F);
        field.run(1380);
        CY_CHECK_FALSE(field.alive(red));
        CY_CHECK(field.alive(other));
        for (const CyEntity each : army) {
            CY_CHECK_NE(field.state(each).stance, static_cast<u32>(CY_COMBAT_STANCE_ATTACK));
        }
    }
}

CY_TEST_CASE("a building is fought at its walls and falls, and a tower shoots who comes in range") {
    Field field;
    CyCombatSpec stone = harmless(kRed);
    stone.health = 200;
    const CyEntity house = field.building(stone, Vec3{24.0F, 0.0F, 24.0F});
    std::vector<CyEntity> army;
    army.reserve(5);
    for (u32 index = 0; index < 5U; ++index) {
        army.push_back(
            field.unit(soldier(kBlue), Vec3{8.0F, 0.0F, 22.0F + (0.9F * static_cast<f32>(index))}));
    }
    CY_CHECK_EQ(field.order(army, CY_COMBAT_ORDER_ATTACK, {}, house), CY_RESULT_OK);
    for (u32 tick = 0; tick < 1200U && field.alive(house); ++tick) {
        field.run(1);
        // The way of one that is near is to the wall.
        CyNavAgentState way{};
        way.struct_size = sizeof(way);
        CY_REQUIRE(table().nav_agent_state(field.engine(), army[0], &way) == CY_RESULT_OK);
        if (way.status == CY_NAV_PATH_STATUS_FOLLOWING &&
            (field.state(army[0]).flags & CY_COMBAT_CHASING) != 0U && field.at(army[0]).x > 16.0F) {
            CY_CHECK_NEAR(way.target[0], 22.0F, 0.01F);
        }
        for (const CyEntity each : army) {
            if ((field.state(each).flags & CY_COMBAT_STRUCK) != 0U) {
                // From its edge to the wall, not to the middle of the house.
                const f32 off = std::max(std::fabs(field.at(each).x - 24.0F),
                                         std::fabs(field.at(each).z - 24.0F));
                CY_CHECK_LT(off, 2.0F + 0.35F + 0.5F + 0.01F);
            }
        }
    }
    CY_CHECK_FALSE(field.alive(house));

    const CyEntity tower = field.building(archer(kRed), Vec3{40.0F, 0.0F, 40.0F});
    const CyEntity out = field.unit(harmless(kBlue), Vec3{40.0F, 0.0F, 30.5F});
    const CyEntity in = field.unit(harmless(kBlue), Vec3{40.0F, 0.0F, 30.8F});
    field.run(1);
    CY_CHECK_EQ(field.state(tower).target, in);
    field.run(400);
    CY_CHECK_FALSE(field.alive(in));
    CY_CHECK(field.alive(out));
}

namespace {

/// Two armies of `count` that meet, over `ticks`: what everybody was at in every one of them.
u64 battle(u32 count, u32 ticks, u32& fallen) {
    Field field;
    std::vector<CyEntity> armies[2];
    for (u32 index = 0; index < count; ++index) {
        const u32 behind = index / 10U;
        const f32 row = static_cast<f32>(index % 10U);
        const f32 rank = static_cast<f32>(behind);
        const bool shoots = index >= count / 2U;
        armies[0].push_back(field.unit(shoots ? archer(kBlue) : soldier(kBlue),
                                       Vec3{12.0F - rank, 0.0F, 18.0F + row}));
        armies[1].push_back(field.unit(shoots ? archer(kRed) : soldier(kRed),
                                       Vec3{32.0F + rank, 0.0F, 18.3F + row}));
    }
    CY_CHECK_EQ(field.order(armies[0], CY_COMBAT_ORDER_ATTACK_MOVE, Vec3{34.0F, 0.0F, 22.0F}),
                CY_RESULT_OK);
    CY_CHECK_EQ(field.order(armies[1], CY_COMBAT_ORDER_ATTACK_MOVE, Vec3{10.0F, 0.0F, 22.0F}),
                CY_RESULT_OK);
    u64 digest = 0;
    for (u32 tick = 0; tick < ticks; ++tick) {
        field.run(1);
        for (u32 index = 0; index < field.combat->count(); ++index) {
            digest = hash_combine(digest, field.combat->digest(index));
        }
    }
    fallen = 0;
    for (const auto& army : armies) {
        fallen += static_cast<u32>(
            std::ranges::count_if(army, [&](CyEntity each) { return !field.alive(each); }));
    }
    return digest;
}

}  // namespace

CY_TEST_CASE("a battle is the same on every run, and somebody loses it") {
    u32 fallen = 0;
    const u64 first = battle(20, 900, fallen);
    CY_CHECK_GE(fallen, 20U);
    u32 again = 0;
    CY_CHECK_EQ(battle(20, 900, again), first);
    CY_CHECK_EQ(again, fallen);
}
