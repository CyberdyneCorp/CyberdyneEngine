// SPDX-License-Identifier: MIT
#pragma once
// A world's text, a solver, and the game over them: what the suites that play an authored world
// share. The module is module/players.c.

#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/game_backend/authored_play.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/game_backend/remote_input.h>
#include <cy/game_backend/trunk_colliders.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <bit>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace cy::play_test {

using cy::f32;
using cy::Status;
using cy::u32;
using cy::u64;
using cy::Vec3;
using cy::game_backend::AuthoredPlay;
namespace ser = cy::scene::serialization;

inline constexpr f32 kStep = 1.0F / 60.0F;

[[nodiscard]] inline cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

inline constexpr std::string_view kTypes = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "ScriptBehaviour"
  field 4 text "class" ""
  field 5 float "speed" ""
  field 34 float "many" ""
  field 35 float "at" ""
  field 36 float "until" ""
type 3 runtime "Collider"
  field 6 text "shape" ""
  field 7 vec3 "extent" ""
  field 11 bool "trigger" ""
type 4 runtime "RigidBody"
  field 8 float "mass" ""
  field 9 float "gravity_scale" ""
type 5 runtime "TerrainAuthoring"
  field 10 text "source" ""
type 6 runtime "KinematicBody"
type 11 runtime "NodeFlags"
  field 32 bool "visible" ""
  field 33 bool "enabled" ""
type 10 authoring "FoliageStroke"
  field 30 text "tool" ""
  field 31 bool "enabled" ""
)";

/// One node of a world's text, below the one numbered `parent`; "-" for none.
[[nodiscard]] inline std::string node(int ordinal, std::string_view name, std::string_view at,
                                      std::string_view components, std::string_view parent = "-") {
    return "node " + std::to_string(ordinal) + " " + std::string(parent) + R"( "test" ")" +
           std::string(name) + "\"\n  component 1\n    field 1 0 0 0 1\n    field 2 " +
           std::string(at) + "\n    field 3 1 1 1\n" + std::string(components);
}

inline constexpr std::string_view kCrate = R"(  component 3
    field 6 "box"
    field 7 0.2 0.2 0.2
  component 4
    field 8 5
    field 9 1
)";
inline constexpr std::string_view kStruck = R"(  component 2
    field 4 "Struck"
)";
inline constexpr std::string_view kTerrain = "  component 5\n    field 10 \"ground\"\n";
/// How high the terrain's node stands.
inline constexpr f32 kGroundHeight = 1.0F;

[[nodiscard]] inline std::string mover(std::string_view speed) {
    return "  component 2\n    field 4 \"Mover\"\n    field 5 " + std::string(speed) + "\n";
}

/// A node that is only there to be copied.
inline constexpr std::string_view kOff = "  component 11\n    field 32 false\n    field 33 false\n";

[[nodiscard]] inline std::string maker(u32 many, u32 at, u32 until,
                                       std::string_view behaviour = "Maker") {
    return "  component 2\n    field 4 \"" + std::string(behaviour) + "\"\n    field 34 " +
           std::to_string(many) +
           "\n    field 35 " + std::to_string(at) + "\n    field 36 " + std::to_string(until) +
           "\n";
}

[[nodiscard]] inline std::string stroke(std::string_view tool, bool enabled) {
    return "  component 10\n    field 30 \"" + std::string(tool) + "\"\n    field 31 " +
           (enabled ? "true" : "false") + "\n";
}

/// The world most cases play: ground, a player, a crate in the air beside them.
[[nodiscard]] inline std::string yard() {
    return std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Player", "5 2.5 15", mover("3")) +
           node(2, "Crate", "9 3 9", std::string(kCrate) + std::string(kStruck));
}

/// Twenty metres square, flat, in quads of two metres, with the one at (4..6, 4..6) cut away.
inline void lay_ground(cy::terrain::RegionSnapshot& out) {
    constexpr u32 kEdge = 11;
    for (u32 row = 0; row < kEdge; ++row) {
        for (u32 column = 0; column < kEdge; ++column) {
            CY_REQUIRE(out.positions
                           .push_back(Vec3{static_cast<f32>(column) * 2.0F, 0.0F,
                                           static_cast<f32>(row) * 2.0F})
                           .has_value());
        }
    }
    for (u32 row = 0; row + 1 < kEdge; ++row) {
        for (u32 column = 0; column + 1 < kEdge; ++column) {
            if (row == 2 && column == 2) {
                continue;
            }
            const u32 at = (row * kEdge) + column;
            for (const u32 index : {at, at + kEdge, at + 1, at + 1, at + kEdge, at + kEdge + 1}) {
                CY_REQUIRE(out.indices.push_back(index).has_value());
            }
        }
    }
}

/// A world, a solver, and the game over them, stepped as a host steps it.
class Yard {
public:
    explicit Yard(const std::string& text) : world(allocator()), input(allocator()) {
        cy::reflect::TypeRegistry registry;
        CY_REQUIRE(cy::reflect::register_scene_types(registry).has_value());
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        CY_REQUIRE(ser::read_world(text, "worlds/yard.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        const auto made = cy::physics::jolt::create_server(allocator(), nullptr);
        CY_REQUIRE(made.has_value());
        solver = *made;
        CY_REQUIRE(solver->initialize().has_value());
        CY_REQUIRE(cy::game_backend::start_gameplay_input(input, allocator()).has_value());
        cy::input::DeviceDescription description;
        description.kind = cy::input::DeviceKind::Keyboard;
        const auto connected = input.devices().connect(description, 0);
        CY_REQUIRE(connected.has_value());
        keyboard = *connected;
        CY_REQUIRE(input.assign(keyboard, 0, 0).has_value());
        lay_ground(ground);
        session = std::make_unique<cy::gameplay::PlaySession>(allocator(), world);
        game = std::make_unique<AuthoredPlay>(allocator(), input);
        what.library = CY_PLAYERS_MODULE;
        what.manifest.name = "players";
        what.manifest.entry_symbol = "cy_module_entry";
        what.manifest.min_abi_major = CY_ABI_MAJOR;
        what.ground = &ground;
    }
    ~Yard() {
        game.reset();
        session.reset();
        solver->shutdown();
        cy::physics::jolt::destroy_server(solver, allocator());
    }
    Yard(const Yard&) = delete;
    Yard& operator=(const Yard&) = delete;
    Yard(Yard&&) = delete;
    Yard& operator=(Yard&&) = delete;

    [[nodiscard]] Status start() const {
        cy::gameplay::PlayConfiguration configuration;
        configuration.physics = solver;
        configuration.body_capacity = cy::game_backend::play_body_capacity(world, {});
        configuration.gameplay_tick = [](void* user, cy::gameplay::PlaySession&, f32 dt) noexcept {
            return static_cast<AuthoredPlay*>(user)->tick(dt);
        };
        configuration.gameplay_user = game.get();
        CY_REQUIRE(session->enter(configuration).has_value());
        const Status started = game->start(*session, world, what);
        if (!started) {
            CY_REQUIRE(session->stop().has_value());
        }
        return started;
    }

    void hold(cy::input::Key key, bool down) {
        cy::input::DeviceEvent event;
        event.timestamp = now;
        event.device = keyboard;
        event.control = cy::input::key_control(key);
        event.value = down ? 1.0F : 0.0F;
        input.submit(event);
    }

    void run(u32 ticks) {
        for (u32 tick = 0; tick < ticks; ++tick) {
            now += 16'666'667;
            game->resolve_input(now, kStep);
            CY_REQUIRE(session->tick().has_value());
            CY_REQUIRE(game->frame({kStep, 0.0, false}).has_value());
        }
    }

    [[nodiscard]] Vec3 place(u32 ordinal) {
        return session->tree()
            ->node(session->entity_for(world.nodes()[ordinal].identity))
            .world_transform()
            .translation;
    }

    [[nodiscard]] cy::i64 count(u32 ordinal, const char* name) const {
        const auto value = game->read_export(world.nodes()[ordinal].identity, name);
        CY_REQUIRE(value.has_value());
        return value->payload.as_i64;
    }

    ser::World world;
    cy::input::InputServer input;
    cy::input::DeviceId keyboard;
    cy::physics::PhysicsServer* solver = nullptr;
    cy::terrain::RegionSnapshot ground{allocator()};
    std::unique_ptr<cy::gameplay::PlaySession> session;
    std::unique_ptr<AuthoredPlay> game;
    cy::game_backend::AuthoredPlayStart what;
    cy::Nanoseconds now = 0;
};

}  // namespace cy::play_test
