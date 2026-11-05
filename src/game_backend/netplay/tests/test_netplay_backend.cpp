// SPDX-License-Identifier: MIT
// ABI 1.19 END TO END: a game's calls through the interface table, the adapter, the session and the
// simulated network, on two ends. Issue #82.
//
// What a Swift module does, written in C against the table: register a component, declare which of
// its fields replicate, host or join, submit an input every fixed step, read the players and the
// status, fire, read the server's applied input, shoot it lag-compensated, hurt the target through
// the replicated component, and tell everyone with an event.

#include <cy/abi/host.h>
#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/game_backend/character_backend.h>
#include <cy/game_backend/netplay_backend.h>
#include <cy/networking/datagram_socket.h>
#include <cy/networking/local_transport.h>
#include <cy/test/test.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>

namespace {

using cy::f32;
using cy::u32;
using cy::u64;

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

/// The game's component, as a module declares it.
struct Score {
    f32 health = 100.0F;
    f32 kills = 0.0F;
};

u64 g_now_us = 1'000'000;

u64 clock_now(void* /*user*/) noexcept {
    return g_now_us;
}

/// One process: its world and binding, its physics world and characters, its ABI host and its
/// adapter on a simulated socket.
struct End {
    cy::ecs::World world{allocator()};
    std::unique_ptr<cy::abi::World> binding;
    cy::abi::Host host{cy::system_allocator(cy::MemoryDomain::Scripting)};
    cy::physics::WorldHandle physics_world;
    std::unique_ptr<cy::game_backend::CharacterAdapter> characters;
    std::unique_ptr<cy::net::SimulatedSocket> socket;
    cy::net::crypto::SeededEntropy entropy;
    std::unique_ptr<cy::game_backend::NetplayAdapter> adapter;
    CyComponentTypeId score = CY_COMPONENT_TYPE_INVALID;
    CyEntity avatar = CY_ENTITY_NULL;

    explicit End(u64 seed) : entropy(seed) {}

    void phase(CyPhase phase) noexcept { host.game.clock.phase = phase; }
};

class Pair {
public:
    Pair() : network_(allocator(), 3) {
        cy::net::NetworkConditions conditions;
        conditions.latency_ms = 40;
        conditions.jitter_ms = 10;
        conditions.loss_percent = 3;
        network_.set_conditions(conditions);
        auto made = cy::physics::jolt::create_server(allocator(), nullptr);
        CY_REQUIRE(made.has_value());
        physics_ = *made;
        CY_REQUIRE(physics_->initialize().has_value());
        build(server, "server");
        build(client, "client");
    }

    ~Pair() {
        for (End* end : {&server, &client}) {
            end->adapter.reset();
            end->characters.reset();
            (void)physics_->destroy_world(end->physics_world);
        }
        physics_->shutdown();
        cy::physics::jolt::destroy_server(physics_, allocator());
    }

    Pair(const Pair&) = delete;
    Pair& operator=(const Pair&) = delete;

    End server{21};
    End client{22};

    /// One fixed tick on both ends: each submits `input` in a fixed step, then the adapter ticks;
    /// then a frame.
    void step(const CyNetInput* server_input, const CyNetInput* client_input) {
        g_now_us += 16'667;
        for (End* end : {&server, &client}) {
            const CyNetInput* input = end == &server ? server_input : client_input;
            end->phase(CY_PHASE_FIXED_UPDATE);
            if (input != nullptr) {
                (void)table().net_submit(&end->host, input);
            }
            CY_REQUIRE(end->adapter->tick().has_value());
            end->phase(CY_PHASE_NONE);
            end->adapter->frame();
        }
    }

private:
    void build(End& end, const char* name) {
        CY_REQUIRE(end.world.initialize().has_value());
        end.binding = std::make_unique<cy::abi::World>(
            cy::system_allocator(cy::MemoryDomain::Scripting), end.world);
        cy::physics::WorldDescription description;
        description.name = cy::Name::intern(name);
        description.body_capacity = 16;
        auto world = physics_->create_world(description);
        CY_REQUIRE(world.has_value());
        end.physics_world = *world;
        floor(end.physics_world);
        end.characters = std::make_unique<cy::game_backend::CharacterAdapter>(
            allocator(), *physics_, end.physics_world);
        auto host = network_.add_host(name);
        CY_REQUIRE(host.has_value());
        end.socket = std::make_unique<cy::net::SimulatedSocket>(network_, *host);
        cy::netplay::NetplayWorld world_of;
        world_of.world = &end.world;
        world_of.physics = physics_;
        world_of.physics_world = end.physics_world;
        world_of.characters = end.characters.get();
        end.adapter = std::make_unique<cy::game_backend::NetplayAdapter>(allocator(), world_of,
                                                                         &clock_now, nullptr);
        end.adapter->use_socket(end.socket.get());
        end.adapter->use_entropy(end.entropy.source());
        cy::net::crypto::Key secret{};
        secret.bytes[0] = 42;
        end.adapter->use_secret(secret);
        cy::game_backend::bind_network(end.host, end.adapter.get());

        // THE GAME'S OWN: a component of two fields, and the local player's entity.
        const CyFieldDesc fields[2] = {
            {sizeof(CyFieldDesc), CY_VAR_F32, static_cast<u32>(offsetof(Score, health)), 4,
             "health"},
            {sizeof(CyFieldDesc), CY_VAR_F32, static_cast<u32>(offsetof(Score, kills)), 4,
             "kills"},
        };
        CyComponentTypeDesc desc{};
        desc.struct_size = sizeof(desc);
        desc.size = sizeof(Score);
        desc.alignment = alignof(Score);
        desc.field_count = 2;
        desc.name = "Score";
        desc.fields = fields;
        end.score = table().world_register_component(end.binding.get(), &desc);
        CY_REQUIRE(end.score != CY_COMPONENT_TYPE_INVALID);
        end.avatar = table().world_create_entity(end.binding.get());
    }

    void floor(cy::physics::WorldHandle world) {
        cy::physics::ShapeDescription shape;
        shape.type = cy::physics::ShapeType::Box;
        shape.half_extents = cy::Vec3{30.0F, 0.5F, 30.0F};
        auto made = physics_->create_shape(shape);
        CY_REQUIRE(made.has_value());
        cy::physics::ColliderDescription collider;
        collider.shape = *made;
        cy::physics::BodyDescription body;
        body.motion = cy::physics::MotionType::Static;
        body.transform = cy::Transform::from_translation(cy::Vec3{0.0F, -0.5F, 0.0F});
        body.colliders = &collider;
        body.collider_count = 1;
        CY_REQUIRE(physics_->create_body(world, body).has_value());
    }

    cy::net::LocalNetwork network_;
    cy::physics::PhysicsServer* physics_ = nullptr;
};

[[nodiscard]] CyNetSessionDesc session(CyEntity avatar) noexcept {
    static const float spawns[6] = {-4.0F, 0.0F, 0.0F, 4.0F, 0.0F, 0.0F};
    CyNetSessionDesc desc{};
    desc.struct_size = sizeof(desc);
    desc.max_players = 4;
    desc.avatar = avatar;
    desc.layer = 3;
    desc.mask = 1U << 0U;
    desc.spawns = spawns;
    desc.spawn_count = 2;
    return desc;
}

void replicate(End& end) {
    CyNetField fields[2] = {};
    fields[0] = CyNetField{sizeof(CyNetField), CY_NET_TO_EVERYONE, "health"};
    fields[1] = CyNetField{sizeof(CyNetField), CY_NET_TO_OWNER, "kills"};
    CY_REQUIRE_EQ(table().net_replicate(&end.host, end.binding.get(), end.score, fields, 2),
                  CY_RESULT_OK);
}

[[nodiscard]] CyNetStatus status_of(End& end) noexcept {
    CyNetStatus status{};
    status.struct_size = sizeof(status);
    CY_REQUIRE_EQ(table().net_status(&end.host, &status), CY_RESULT_OK);
    return status;
}

}  // namespace

CY_TEST_CASE("netplay ABI: a game hosts, a game joins, and the two play through the table") {
    Pair pair;
    replicate(pair.server);
    replicate(pair.client);
    CyNetSessionDesc hosting = session(pair.server.avatar);
    CY_REQUIRE_EQ(table().net_host(&pair.server.host, &hosting), CY_RESULT_OK);
    const CyNetStatus hosted = status_of(pair.server);
    CY_CHECK_EQ(hosted.role, CY_NET_ROLE_SERVER);
    CY_CHECK_EQ(hosted.local_player, 1U);
    // A replication declared after hosting is refused: it would change what the join checks.
    CyNetField late = {sizeof(CyNetField), CY_NET_TO_EVERYONE, "health"};
    CY_CHECK_EQ(table().net_replicate(&pair.server.host, pair.server.binding.get(),
                                      pair.server.score, &late, 1),
                CY_RESULT_PERMISSION_DENIED);

    CyNetSessionDesc joining = session(pair.client.avatar);
    joining.address = "server";
    std::memcpy(joining.server_key, hosted.server_key, sizeof(joining.server_key));
    CY_REQUIRE_EQ(table().net_join(&pair.client.host, &joining), CY_RESULT_OK);
    for (u32 step = 0; step < 300 && status_of(pair.client).phase != CY_NET_PHASE_CONNECTED;
         ++step) {
        pair.step(nullptr, nullptr);
    }
    const CyNetStatus joined = status_of(pair.client);
    CY_REQUIRE_EQ(joined.phase, CY_NET_PHASE_CONNECTED);
    CY_CHECK_EQ(joined.role, CY_NET_ROLE_CLIENT);
    CY_CHECK_EQ(joined.local_player, 2U);

    // THE CLIENT FIRES at the host, standing still at its spawn, from its own spawn.
    uint32_t count = 0;
    CyNetPlayerInfo players[4] = {};
    for (u32 step = 0; step < 30; ++step) {
        pair.step(nullptr, nullptr);
    }
    CY_REQUIRE_EQ(table().net_players(&pair.client.host, players, 4, &count), CY_RESULT_OK);
    CY_REQUIRE_EQ(count, 2U);
    const CyNetPlayerInfo& host_seen = players[0].player == 1 ? players[0] : players[1];
    const CyNetPlayerInfo& self_seen = players[0].player == 2 ? players[0] : players[1];
    CY_CHECK((self_seen.flags & CY_NET_PLAYER_LOCAL) != 0U);
    CY_CHECK_NEAR(host_seen.position[0], -4.0F, 1e-3F);
    CyNetInput fire{};
    fire.struct_size = sizeof(fire);
    fire.buttons = CY_NET_BUTTON_FIRE;
    fire.aim_origin[0] = self_seen.position[0];
    fire.aim_origin[1] = self_seen.position[1] + 0.75F;
    fire.aim_origin[2] = self_seen.position[2];
    const f32 dx = host_seen.position[0] - fire.aim_origin[0];
    const f32 dy = host_seen.position[1] - fire.aim_origin[1];
    const f32 length = std::sqrt((dx * dx) + (dy * dy));
    fire.aim_direction[0] = dx / length;
    fire.aim_direction[1] = dy / length;
    pair.client.phase(CY_PHASE_FIXED_UPDATE);
    CY_REQUIRE_EQ(table().net_submit(&pair.client.host, &fire), CY_RESULT_OK);
    CyNetShot shot{};
    shot.struct_size = sizeof(shot);
    shot.range = 50.0F;
    shot.layer = 3;
    shot.mask = 1U;
    CyNetHit on_screen{};
    on_screen.struct_size = sizeof(on_screen);
    CY_REQUIRE_EQ(table().net_hitscan(&pair.client.host, &shot, &on_screen), CY_RESULT_OK);
    CY_CHECK_EQ(on_screen.kind, CY_NET_HIT_PLAYER);
    CY_CHECK_EQ(on_screen.player, 1U);
    // A client asks about its own shots only.
    shot.player = 1;
    CyNetHit forbidden{};
    forbidden.struct_size = sizeof(forbidden);
    CY_CHECK_EQ(table().net_hitscan(&pair.client.host, &shot, &forbidden),
                CY_RESULT_PERMISSION_DENIED);
    pair.client.phase(CY_PHASE_NONE);
    CY_REQUIRE(pair.client.adapter->tick().has_value());

    // THE SERVER'S GAME, each fixed step before the session's tick: what was applied, and the shot.
    bool judged = false;
    CyNetHit on_server{};
    for (u32 step = 0; step < 120 && !judged; ++step) {
        pair.server.phase(CY_PHASE_FIXED_UPDATE);
        CyNetInput applied{};
        applied.struct_size = sizeof(applied);
        if (table().net_input(&pair.server.host, 2, &applied) == CY_RESULT_OK &&
            (applied.buttons & CY_NET_BUTTON_FIRE) != 0U) {
            shot.player = 2;
            on_server.struct_size = sizeof(on_server);
            CY_REQUIRE_EQ(table().net_hitscan(&pair.server.host, &shot, &on_server),
                          CY_RESULT_OK);
            judged = true;
            // The hit hurts: the server writes the target's replicated component, and says so.
            Score hurt;
            hurt.health = 75.0F;
            CY_REQUIRE_EQ(table().world_add_component(pair.server.binding.get(),
                                                      pair.server.avatar, pair.server.score,
                                                      &hurt),
                          CY_RESULT_OK);
            CyNetEvent event{};
            event.struct_size = sizeof(event);
            event.type = 5;
            event.values[0] = 25.0F;
            CY_REQUIRE_EQ(table().net_send(&pair.server.host, &event), CY_RESULT_OK);
        }
        pair.server.phase(CY_PHASE_NONE);
        pair.step(nullptr, nullptr);
    }
    CY_REQUIRE(judged);
    CY_CHECK_EQ(on_server.kind, CY_NET_HIT_PLAYER);
    CY_CHECK_EQ(on_server.player, 1U);
    CY_CHECK_NEAR(on_server.distance, on_screen.distance, 1e-5F);

    for (u32 step = 0; step < 60; ++step) {
        pair.step(nullptr, nullptr);
    }
    // The client sees the host's health on its replica of the host, and the event.
    CY_REQUIRE_EQ(table().net_players(&pair.client.host, players, 4, &count), CY_RESULT_OK);
    const CyEntity host_here = players[0].player == 1 ? players[0].entity : players[1].entity;
    const auto* score = static_cast<const Score*>(
        pair.client.world.get(cy::abi::from_abi(host_here), pair.client.score));
    CY_REQUIRE(score != nullptr);
    CY_CHECK_EQ(score->health, 75.0F);
    CyNetEvent events[4] = {};
    CY_REQUIRE_EQ(table().net_events(&pair.client.host, 1, events, 4, &count), CY_RESULT_OK);
    CY_REQUIRE_EQ(count, 1U);
    CY_CHECK_EQ(events[0].type, 5U);
    CY_CHECK_EQ(events[0].from, 1U);
    CY_CHECK_EQ(events[0].values[0], 25.0F);

    // Leaving: the client is offline again and its own entity stays.
    CY_CHECK_EQ(table().net_leave(&pair.client.host), CY_RESULT_OK);
    CY_CHECK_EQ(status_of(pair.client).phase, CY_NET_PHASE_OFFLINE);
    CY_CHECK(pair.client.world.is_alive(cy::abi::from_abi(pair.client.avatar)));
}

CY_TEST_CASE("netplay ABI: a component that differs refuses the join, and says why") {
    Pair pair;
    replicate(pair.server);
    // The client replicates nothing: another component set, refused at the join by name.
    CyNetSessionDesc hosting = session(pair.server.avatar);
    CY_REQUIRE_EQ(table().net_host(&pair.server.host, &hosting), CY_RESULT_OK);
    CyNetSessionDesc joining = session(pair.client.avatar);
    joining.address = "server";
    std::memcpy(joining.server_key, status_of(pair.server).server_key, 32);
    CY_REQUIRE_EQ(table().net_join(&pair.client.host, &joining), CY_RESULT_OK);
    for (u32 step = 0; step < 300 && status_of(pair.client).phase != CY_NET_PHASE_REFUSED;
         ++step) {
        pair.step(nullptr, nullptr);
    }
    const CyNetStatus refused = status_of(pair.client);
    CY_CHECK_EQ(refused.phase, CY_NET_PHASE_REFUSED);
    CY_CHECK_EQ(refused.refusal, CY_NET_REFUSED_COMPONENTS);
}

CY_TEST_CASE("netplay ABI: a client stepping another capsule is refused as another component set") {
    // The same components on both ends, but the client's players are shorter: it would predict a
    // step the server never takes, so the join is refused exactly as another schema set is.
    Pair pair;
    replicate(pair.server);
    replicate(pair.client);
    CyNetSessionDesc hosting = session(pair.server.avatar);
    hosting.height = 1.8F;
    CY_REQUIRE_EQ(table().net_host(&pair.server.host, &hosting), CY_RESULT_OK);
    CyNetSessionDesc joining = session(pair.client.avatar);
    joining.height = 1.5F;
    joining.address = "server";
    std::memcpy(joining.server_key, status_of(pair.server).server_key, 32);
    CY_REQUIRE_EQ(table().net_join(&pair.client.host, &joining), CY_RESULT_OK);
    for (u32 step = 0; step < 300 && status_of(pair.client).phase != CY_NET_PHASE_REFUSED;
         ++step) {
        pair.step(nullptr, nullptr);
    }
    CY_CHECK_EQ(status_of(pair.client).phase, CY_NET_PHASE_REFUSED);
    CY_CHECK_EQ(status_of(pair.client).refusal, CY_NET_REFUSED_COMPONENTS);
}
