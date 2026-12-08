// SPDX-License-Identifier: MIT
#pragma once
// A match on the seeded simulated network: a listen server and up to seven clients, each its own
// ECS world, its own physics world on one Jolt server and its own character adapter — what each
// process of a real match has — and one clock everybody is stepped by.
//
// The arena is a floor, four walls and a pillar: enough for a character to collide with, so a
// prediction that ignored collision would be caught, and small enough to read.

#include <cy/abi/host.h>
#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/game_backend/character_backend.h>
#include <cy/game_backend/netplay.h>
#include <cy/networking/datagram_socket.h>
#include <cy/networking/local_transport.h>
#include <cy/test/test.h>

#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace cy::netplay_test {

using namespace cy::netplay;

inline Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::World);
}

inline constexpr u32 kTickRate = 60;
inline constexpr u64 kTickUs = 1'000'000ULL / kTickRate;
inline constexpr u32 kArenaLayer = 0;
inline constexpr u32 kPlayerLayer = 3;

/// The game's own replicated component, as a Swift module would describe one.
struct Fighter {
    f32 health = 100.0F;
    f32 kills = 0.0F;
    f32 deaths = 0.0F;
    u32 hits = 0;
};

inline constexpr const char* kFighterName = "test.Fighter";

[[nodiscard]] inline std::unique_ptr<net::DynamicComponent> fighter_type(bool with_hits = true) {
    auto type = std::make_unique<net::DynamicComponent>(
        kFighterName, static_cast<u32>(sizeof(Fighter)), static_cast<u32>(alignof(Fighter)));
    (void)type->add_field("health", reflect::FieldKind::F32, offsetof(Fighter, health), 4);
    (void)type->add_field("kills", reflect::FieldKind::F32, offsetof(Fighter, kills), 4);
    (void)type->add_field("deaths", reflect::FieldKind::F32, offsetof(Fighter, deaths), 4);
    (void)type->add_field("hits", reflect::FieldKind::U32, offsetof(Fighter, hits), 4);
    for (const char* name : {"health", "kills", "deaths"}) {
        (void)type->replicate(name, net::TargetFilter::Everyone);
    }
    if (with_hits) {
        (void)type->replicate("hits", net::TargetFilter::OwnerOnly);
    }
    return type;
}

[[nodiscard]] inline NetplayConfig match_config() noexcept {
    NetplayConfig config;
    config.tick_rate_hz = kTickRate;
    config.avatar.layer = kPlayerLayer;
    config.avatar.mask = 1U << kArenaLayer;
    const Vec3 spawns[] = {{-6.0F, 0.0F, -6.0F}, {6.0F, 0.0F, 6.0F},  {-6.0F, 0.0F, 6.0F},
                           {6.0F, 0.0F, -6.0F},  {0.0F, 0.0F, -8.0F}, {0.0F, 0.0F, 8.0F},
                           {-8.0F, 0.0F, 0.0F},  {8.0F, 0.0F, 0.0F}};
    for (u32 index = 0; index < kMaxPlayers; ++index) {
        config.spawns[index] = spawns[index];
    }
    config.spawn_count = kMaxPlayers;
    config.platform = "test";
    config.architecture = "test";
    return config;
}

/// One process of the match.
struct End {
    ecs::World world;
    physics::WorldHandle physics_world;
    std::unique_ptr<game_backend::CharacterAdapter> characters;
    net::crypto::SeededEntropy entropy;
    std::unique_ptr<net::SimulatedSocket> socket;
    std::unique_ptr<NetplaySession> session;
    std::unique_ptr<net::DynamicComponent> fighter;
    ecs::ComponentTypeId fighter_component = ecs::kInvalidComponent;
    ecs::Entity local;

    explicit End(u64 seed) noexcept : world(allocator()), entropy(seed) {}
};

/// What a step asks of one end: its input, or none.
using InputFn = std::function<bool(u32 end, u64 tick, NetInput& input)>;

class Match {
public:
    Match(u32 clients, const net::NetworkConditions& conditions, u64 seed = 7,
          NetplayConfig config = match_config(), bool host_plays = true)
        : network_(allocator(), seed),
          config_(config),
          clients_(clients),
          seed_(seed),
          host_plays_(host_plays) {
        network_.set_conditions(conditions);
        auto server = physics::jolt::create_server(allocator(), nullptr);
        CY_REQUIRE(server.has_value());
        physics_ = *server;
        CY_REQUIRE(physics_->initialize().has_value());
    }

    ~Match() {
        for (auto& end : ends_) {
            end->session.reset();
            end->characters.reset();
            (void)physics_->destroy_world(end->physics_world);
        }
        ends_.clear();
        physics_->shutdown();
        physics::jolt::destroy_server(physics_, allocator());
    }

    Match(const Match&) = delete;
    Match& operator=(const Match&) = delete;

    /// Build every end and connect the clients. `fighter_of(index)` chooses each end's component
    /// description; null uses the shared one.
    void start(const std::function<std::unique_ptr<net::DynamicComponent>(u32)>& fighter_of = {}) {
        const net::crypto::KeyPair keys = net::crypto::generate_key_pair(server_seed_.source());
        for (u32 index = 0; index <= clients_; ++index) {
            auto end = std::make_unique<End>((seed_ * 1000) + index);
            build_end(*end, index == 0 ? "server" : client_name(index),
                      fighter_of ? fighter_of(index) : fighter_type());
            if (index == 0) {
                CY_REQUIRE(end->session
                               ->host(*end->socket, keys.secret, end->local, end->entropy.source(),
                                      now_us_)
                               .has_value());
            } else {
                CY_REQUIRE(end->session
                               ->join(*end->socket, "server", keys.public_key, end->local,
                                      end->entropy.source(), now_us_)
                               .has_value());
            }
            ends_.push_back(std::move(end));
        }
    }

    /// One fixed tick for everyone: the server's game reads what its last tick applied (`before`),
    /// then each end draws, submits its input, and ticks.
    void step(const InputFn& input, const std::function<void(Match&)>& before_server = {}) {
        now_us_ += kTickUs;
        ++tick_;
        if (before_server) {
            before_server(*this);
        }
        for (u32 index = 0; index < ends_.size(); ++index) {
            NetplaySession& session = *ends_[index]->session;
            session.frame(now_us_);
            NetInput wanted;
            const bool playing = index != 0 || host_plays_;
            if (playing && input && input(index, tick_, wanted)) {
                (void)session.submit(wanted);
            } else if (playing) {
                (void)session.submit(NetInput{});
            }
            const auto started = std::chrono::steady_clock::now();
            CY_REQUIRE(session.tick(now_us_).has_value());
            if (index == 0) {
                server_tick_us_.push_back(
                    static_cast<f64>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                         std::chrono::steady_clock::now() - started)
                                         .count()) /
                    1000.0);
            }
        }
    }

    /// Wall microseconds each server tick took, in order: the session's own work — inputs,
    /// characters, the record, snapshots, the transport.
    [[nodiscard]] std::vector<f64>& server_tick_us() noexcept { return server_tick_us_; }

    /// Step until every client is playing, or fail.
    void connect() {
        for (u32 attempt = 0; attempt < 600 && !all_connected(); ++attempt) {
            step({});
        }
        CY_REQUIRE(all_connected());
    }

    [[nodiscard]] bool all_connected() const noexcept {
        for (u32 index = 1; index < ends_.size(); ++index) {
            if (ends_[index]->session->phase() != NetPhase::Connected) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] End& end(u32 index) noexcept { return *ends_[index]; }
    /// The network's weather from now on: a latency spike, say.
    void set_conditions(const net::NetworkConditions& conditions) noexcept {
        network_.set_conditions(conditions);
    }
    [[nodiscard]] NetplaySession& session(u32 index) noexcept { return *ends_[index]->session; }
    [[nodiscard]] NetplaySession& server() noexcept { return session(0); }
    [[nodiscard]] u64 now_us() const noexcept { return now_us_; }
    [[nodiscard]] u64 tick() const noexcept { return tick_; }
    [[nodiscard]] physics::PhysicsServer& physics() noexcept { return *physics_; }
    [[nodiscard]] u32 ends() const noexcept { return static_cast<u32>(ends_.size()); }

    /// The server's avatar of `player`, or null.
    [[nodiscard]] const Avatar* server_avatar(u32 player) noexcept {
        const NetPlayer* found = server().player(player);
        return found == nullptr ? nullptr
                                : static_cast<const Avatar*>(
                                      end(0).world.get(found->entity, server().avatar_component()));
    }

    /// The character state of `entity` on `end`.
    [[nodiscard]] const physics::CharacterController* character(u32 index, ecs::Entity entity) {
        return end(index).characters->controller(abi::to_abi(entity));
    }

private:
    [[nodiscard]] static const char* client_name(u32 index) noexcept {
        static const char* names[] = {"server",   "client-1", "client-2", "client-3",
                                      "client-4", "client-5", "client-6", "client-7"};
        return names[index];
    }

    void build_end(End& end, const char* name, std::unique_ptr<net::DynamicComponent> fighter) {
        CY_REQUIRE(end.world.initialize().has_value());
        physics::WorldDescription description;
        description.name = Name::intern(name);
        description.body_capacity = 64;
        auto world = physics_->create_world(description);
        CY_REQUIRE(world.has_value());
        end.physics_world = *world;
        build_arena(end.physics_world);
        end.characters = std::make_unique<game_backend::CharacterAdapter>(allocator(), *physics_,
                                                                          end.physics_world);
        auto host = network_.add_host(name);
        CY_REQUIRE(host.has_value());
        end.socket = std::make_unique<net::SimulatedSocket>(network_, *host);
        NetplayWorld world_of;
        world_of.world = &end.world;
        world_of.physics = physics_;
        world_of.physics_world = end.physics_world;
        world_of.characters = end.characters.get();
        end.session = std::make_unique<NetplaySession>(allocator(), world_of, config_);
        auto registered = end.world.components().register_builtin(kFighterName, sizeof(Fighter),
                                                                  alignof(Fighter));
        CY_REQUIRE(registered.has_value());
        end.fighter_component = *registered;
        end.fighter = std::move(fighter);
        CY_REQUIRE(end.session->declare_replicated(*end.fighter).has_value());
        auto local = end.world.create();
        CY_REQUIRE(local.has_value());
        end.local = *local;
    }

    void build_arena(physics::WorldHandle world) {
        struct Box {
            Vec3 centre;
            Vec3 half;
        };
        const Box boxes[] = {
            {{0.0F, -0.5F, 0.0F}, {20.0F, 0.5F, 20.0F}},  // floor
            {{0.0F, 1.5F, -12.0F}, {12.0F, 1.5F, 0.3F}},  // walls
            {{0.0F, 1.5F, 12.0F}, {12.0F, 1.5F, 0.3F}},
            {{-12.0F, 1.5F, 0.0F}, {0.3F, 1.5F, 12.0F}},
            {{12.0F, 1.5F, 0.0F}, {0.3F, 1.5F, 12.0F}},
            {{0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}},  // the pillar
        };
        for (const Box& box : boxes) {
            physics::ShapeDescription shape;
            shape.type = physics::ShapeType::Box;
            shape.half_extents = box.half;
            auto made = physics_->create_shape(shape);
            CY_REQUIRE(made.has_value());
            physics::ColliderDescription collider;
            collider.shape = *made;
            collider.filter.layer = static_cast<u8>(kArenaLayer);
            collider.filter.mask = 0xFFFFFFFFU;
            physics::BodyDescription body;
            body.motion = physics::MotionType::Static;
            body.transform = Transform::from_translation(box.centre);
            body.colliders = &collider;
            body.collider_count = 1;
            CY_REQUIRE(physics_->create_body(world, body).has_value());
        }
    }

    net::LocalNetwork network_;
    NetplayConfig config_;
    u32 clients_;
    u64 seed_;
    bool host_plays_;
    net::crypto::SeededEntropy server_seed_{0x5E55'1011ULL};
    physics::PhysicsServer* physics_ = nullptr;
    std::vector<std::unique_ptr<End>> ends_;
    u64 now_us_ = 1'000'000;
    u64 tick_ = 0;
    std::vector<f64> server_tick_us_;
};

/// The shot a player at `from` takes at a capsule centred at `target`: the angles to its chest.
inline void aim_at(Vec3 eye, Vec3 target, NetInput& input) noexcept {
    input.aim_origin = eye;
    aim_angles(target - eye, input.aim_yaw, input.aim_pitch);
}

}  // namespace cy::netplay_test
