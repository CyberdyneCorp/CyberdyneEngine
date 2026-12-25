// SPDX-License-Identifier: MIT
// AuthoredPlay — a world the editor wrote, played: the ground, the input, the camera, the contacts,
// what is refused and that a run repeats. The module is C (module/players.c), so no Swift is
// needed.

#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/game_backend/authored_play.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/game_backend/remote_input.h>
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

namespace {

using cy::f32;
using cy::Status;
using cy::u32;
using cy::u64;
using cy::Vec3;
using cy::game_backend::AuthoredPlay;
namespace ser = cy::scene::serialization;

constexpr f32 kStep = 1.0F / 60.0F;

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

constexpr std::string_view kTypes = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "ScriptBehaviour"
  field 4 text "class" ""
  field 5 float "speed" ""
type 3 runtime "Collider"
  field 6 text "shape" ""
  field 7 vec3 "extent" ""
type 4 runtime "RigidBody"
  field 8 float "mass" ""
  field 9 float "gravity_scale" ""
type 5 runtime "TerrainAuthoring"
  field 10 text "source" ""
type 6 authoring "FoliageStroke"
  field 11 text "tool" ""
  field 12 bool "enabled" ""
)";

/// One node of a world's text.
[[nodiscard]] std::string node(int ordinal, std::string_view name, std::string_view at,
                               std::string_view components) {
    return "node " + std::to_string(ordinal) + R"( - "test" ")" + std::string(name) +
           "\"\n  component 1\n    field 1 0 0 0 1\n    field 2 " + std::string(at) +
           "\n    field 3 1 1 1\n" + std::string(components);
}

constexpr std::string_view kCrate = R"(  component 3
    field 6 "box"
    field 7 0.2 0.2 0.2
  component 4
    field 8 5
    field 9 1
)";
constexpr std::string_view kStruck = R"(  component 2
    field 4 "Struck"
)";
constexpr std::string_view kTerrain = "  component 5\n    field 10 \"ground\"\n";
/// How high the terrain's node stands.
constexpr f32 kGroundHeight = 1.0F;

[[nodiscard]] std::string mover(std::string_view speed) {
    return "  component 2\n    field 4 \"Mover\"\n    field 5 " + std::string(speed) + "\n";
}

[[nodiscard]] std::string stroke(std::string_view tool, bool enabled) {
    return "  component 6\n    field 11 \"" + std::string(tool) + "\"\n    field 12 " +
           (enabled ? "true" : "false") + "\n";
}

/// The world most cases play: ground, a player, a crate in the air beside them.
[[nodiscard]] std::string yard() {
    return std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Player", "5 2.5 15", mover("3")) +
           node(2, "Crate", "9 3 9", std::string(kCrate) + std::string(kStruck));
}

/// Twenty metres square, flat, in quads of two metres, with the one at (4..6, 4..6) cut away.
void lay_ground(cy::terrain::RegionSnapshot& out) {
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

constexpr u32 kPlayer = 1;
constexpr u32 kCrateNode = 2;

}  // namespace

CY_TEST_CASE("a player walks over the terrain by the keys pressed") {
    Yard yard_(yard());
    CY_REQUIRE(yard_.start().has_value());
    CY_CHECK_EQ(yard_.game->count(), 2U);
    yard_.run(60);
    const Vec3 landed = yard_.place(kPlayer);
    // The node stands at the centre of a 1.8 m capsule on the ground.
    CY_CHECK_NEAR(landed.y, kGroundHeight + 0.9F, 0.05F);
    CY_CHECK_NEAR(landed.z, 15.0F, 0.01F);

    yard_.hold(cy::input::Key::W, true);
    yard_.run(60);
    yard_.hold(cy::input::Key::W, false);
    yard_.run(10);
    const Vec3 walked = yard_.place(kPlayer);
    // The authored speed, three metres a second, for a second.
    CY_CHECK_NEAR(walked.z, 12.0F, 0.2F);
    CY_CHECK_NEAR(walked.y, landed.y, 0.05F);
    CY_CHECK_EQ(yard_.count(kPlayer, "found"), 1);
}

CY_TEST_CASE("a behaviour is ready once and hears its body land once") {
    Yard yard_(yard());
    CY_REQUIRE(yard_.start().has_value());
    CY_CHECK_EQ(yard_.count(kCrateNode, "ready"), 0);
    yard_.run(120);
    CY_CHECK_EQ(yard_.count(kCrateNode, "ready"), 1);
    CY_CHECK_EQ(yard_.count(kCrateNode, "hits"), 1);
    CY_CHECK(yard_.game->collisions() > 0U);
    CY_CHECK_NEAR(yard_.place(kCrateNode).y, kGroundHeight + 0.2F, 0.05F);
}

CY_TEST_CASE("a hole is open to its edge and the ground beside it is solid") {
    Yard yard_(std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
               node(1, "In", "5 2 5", kCrate) + node(2, "Beside", "6.3 2 5", kCrate));
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(90);
    CY_CHECK(yard_.place(1).y < kGroundHeight - 2.0F);
    CY_CHECK_NEAR(yard_.place(2).y, kGroundHeight + 0.2F, 0.05F);
}

CY_TEST_CASE("the camera is a behaviour's only once it asks, and stands off its target") {
    Yard still(std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
               node(1, "Crate", "9 3 9", std::string(kCrate) + std::string(kStruck)));
    CY_REQUIRE(still.start().has_value());
    still.run(5);
    CY_CHECK(still.game->camera() == nullptr);

    Yard yard_(yard());
    CY_REQUIRE(yard_.start().has_value());
    CY_CHECK(yard_.game->camera() == nullptr);
    yard_.run(120);
    const cy::camera::EvaluatedCamera* camera = yard_.game->camera();
    CY_REQUIRE(camera != nullptr);
    const Vec3 player = yard_.place(kPlayer);
    CY_CHECK_NEAR(cy::length(camera->pose.translation - player), 6.0F, 0.3F);
    // Looking at the player, along -Z.
    CY_CHECK(camera->pose.translation.z > player.z + 5.0F);
    CY_CHECK(camera->pose.forward().z < -0.9F);
}

CY_TEST_CASE("a node keeps the name its author gave it") {
    Yard yard_(yard());
    CY_REQUIRE(yard_.start().has_value());
    const auto crate = yard_.session->entity_for(yard_.world.nodes()[kCrateNode].identity);
    CY_CHECK(yard_.session->tree()->node(crate).name() == cy::Name::intern("Crate"));
}

CY_TEST_CASE("a world that paints no plant plays without waiting for any") {
    Yard yard_(yard() + node(3, "Erased", "0 0 0", stroke("erase", true)) +
               node(4, "Off", "0 0 0", stroke("paint", false)));
    CY_REQUIRE(yard_.start().has_value());
    CY_CHECK_EQ(yard_.game->trunk_bodies(), 0U);
}

CY_TEST_CASE("a refused start names what was refused and leaves nothing running") {
    struct Refused {
        const char* what;
        std::string world;
        void (*damage)(cy::game_backend::AuthoredPlayStart&);
        std::vector<std::string> named;
    };
    const auto nothing = [](cy::game_backend::AuthoredPlayStart&) {};
    const std::string ground = std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain);
    const Refused cases[] = {
        {"no module",
         yard(),
         [](cy::game_backend::AuthoredPlayStart& start) { start.library.clear(); },
         {"Mover", "Player"}},
        {"a module that is not there",
         yard(),
         [](cy::game_backend::AuthoredPlayStart& start) { start.library = "/no/such/game.so"; },
         {"/no/such/game.so"}},
        {"a module for a newer engine",
         yard(),
         [](cy::game_backend::AuthoredPlayStart& start) {
             start.manifest.min_abi_minor = CY_ABI_MINOR + 1;
         },
         {CY_PLAYERS_MODULE}},
        {"a terrain that is not built yet",
         yard(),
         [](cy::game_backend::AuthoredPlayStart& start) { start.ground = nullptr; },
         {"Ground", "terrain"}},
        {"painted plants that have not grown yet",
         yard() + node(3, "Trees", "0 0 0", stroke("paint", true)),
         nothing,
         {"Ground", "plants"}},
        {"a class the module lacks",
         ground + node(1, "Ghost", "0 2 0", "  component 2\n    field 4 \"Haunt\"\n"),
         nothing,
         {"Haunt", "Ghost"}},
        {"an export out of its range",
         ground + node(1, "Player", "5 2.5 15", mover("11")),
         nothing,
         {"Mover", "Player", "speed"}}};
    for (const Refused& each : cases) {
        CY_TEST_MESSAGE("refused: ", std::string(each.what));
        Yard yard_(each.world);
        const cy::game_backend::AuthoredPlayStart whole = yard_.what;
        each.damage(yard_.what);
        CY_REQUIRE_FALSE(yard_.start().has_value());
        for (const std::string& name : each.named) {
            CY_CHECK(yard_.game->problem().find(name) != std::string::npos);
        }
        CY_CHECK_FALSE(yard_.game->scripted());
        CY_CHECK(yard_.game->describe().empty());
        // And the same session plays a world that is whole.
        if (each.world == yard()) {
            yard_.what = whole;
            CY_REQUIRE(yard_.start().has_value());
            yard_.run(5);
            CY_CHECK_EQ(yard_.game->count(), 2U);
        }
    }
}

CY_TEST_CASE("the same input gives the same state at every tick") {
    const auto recorded = [] {
        std::vector<std::string> states;
        Yard yard_(yard());
        CY_REQUIRE(yard_.start().has_value());
        for (u32 tick = 0; tick < 150; ++tick) {
            if (tick == 30 || tick == 110) {
                yard_.hold(cy::input::Key::W, tick == 30);
            }
            if (tick == 50) {
                yard_.hold(cy::input::Key::D, true);
            }
            yard_.run(1);
            states.push_back(yard_.game->describe());
        }
        return states;
    };
    const std::vector<std::string> first = recorded();
    const std::vector<std::string> second = recorded();
    CY_CHECK(first == second);
    CY_CHECK(first.front() != first.back());
}

CY_TEST_CASE("stopping gives the world back as it was authored") {
    Yard yard_(yard());
    cy::Array<char> before(allocator());
    CY_REQUIRE(ser::write_world(yard_.world, before).has_value());
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(60);
    yard_.game->stop();
    CY_REQUIRE(yard_.session->stop().has_value());
    cy::Array<char> after(allocator());
    CY_REQUIRE(ser::write_world(yard_.world, after).has_value());
    CY_CHECK(std::string_view(before.data(), before.size()) ==
             std::string_view(after.data(), after.size()));
}

namespace {

using Batch = std::vector<cy::u8>;

[[nodiscard]] cy::Span<const cy::u8> span_of(const Batch& batch) noexcept {
    return {batch.data(), batch.size()};
}

/// `w` down, the mouse four right and two towards the person, its left button down: the batch
/// `cy_editor_viewport::game_input`'s suite checks that it writes.
[[nodiscard]] Batch editors_batch() {
    std::ifstream file(CY_GAME_INPUT_WIRE, std::ios::binary);
    CY_REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void word(Batch& out, u32 value) {
    for (u32 lane = 0; lane < 4; ++lane) {
        out.push_back(static_cast<cy::u8>(value >> (lane * 8U)));
    }
}

[[nodiscard]] Batch batch_of(std::string_view control, f32 value) {
    Batch out{1};
    word(out, 1);
    word(out, static_cast<u32>(control.size()));
    out.insert(out.end(), control.begin(), control.end());
    word(out, std::bit_cast<u32>(value));
    return out;
}

const Batch kLetGo(5, 0);

}  // namespace

CY_TEST_CASE("the editor's batch plays the game as a window's events do") {
    Yard yard_(yard());
    CY_REQUIRE(yard_.start().has_value());
    cy::game_backend::RemoteInput remote(yard_.input);
    yard_.run(60);
    const f32 stood = yard_.place(kPlayer).z;

    CY_REQUIRE(remote.accept(1, span_of(editors_batch()), yard_.now).has_value());
    CY_CHECK_EQ(remote.held(), 2U);
    yard_.run(1);
    const auto pointer = yard_.input.actions().find(cy::Name::intern("pointer"));
    const cy::Vec2 turned = yard_.input.user(0).action_state(pointer).value.axis2();
    CY_CHECK_NEAR(turned.x, 4.0F, 0.001F);
    CY_CHECK_NEAR(std::abs(turned.y), 2.0F, 0.001F);
    yard_.run(59);
    CY_CHECK_NEAR(yard_.place(kPlayer).z, stood - 3.0F, 0.2F);
    CY_CHECK_NEAR(yard_.input.user(0).action_state(pointer).value.axis2().x, 0.0F, 0.001F);

    CY_REQUIRE(remote.accept(1, span_of(kLetGo), yard_.now).has_value());
    CY_CHECK_EQ(remote.held(), 0U);
    yard_.run(5);
    const f32 stopped = yard_.place(kPlayer).z;
    yard_.run(30);
    CY_CHECK_NEAR(yard_.place(kPlayer).z, stopped, 0.01F);
}

CY_TEST_CASE("a batch this build does not know is refused by name and lets go of what was held") {
    Batch cut = editors_batch();
    cut.pop_back();
    Batch longer = editors_batch();
    longer.push_back(0);
    const struct {
        u32 schema;
        Batch batch;
        std::string_view named;
    } refusals[] = {
        {2, editors_batch(), "schema 2"},
        {1, batch_of("keyboard/any", 1.0F), "keyboard/any"},
        {1, batch_of("gamepad/south", 1.0F), "gamepad/south"},
        {1, batch_of("mouse/moveX", std::numeric_limits<f32>::quiet_NaN()), "mouse/moveX"},
        {1, cut, "event 3"},
        {1, longer, "after its last event"},
        {1, {}, "header"},
    };
    cy::input::InputServer input(allocator());
    CY_REQUIRE(cy::game_backend::start_gameplay_input(input, allocator()).has_value());
    cy::game_backend::RemoteInput remote(input);
    const auto move = input.actions().find(cy::Name::intern("move"));
    const auto forward = [&] {
        input.resolve_tick(input.tick() + 1, 0, kStep);
        return input.user(0).action_state(move).value.axis2().y;
    };
    for (const auto& refusal : refusals) {
        CY_REQUIRE(remote.accept(1, span_of(batch_of("keyboard/w", 1.0F)), 0).has_value());
        CY_CHECK_NEAR(forward(), 1.0F, 0.001F);
        CY_CHECK_FALSE(remote.accept(refusal.schema, span_of(refusal.batch), 0).has_value());
        CY_CHECK(remote.problem().find(refusal.named) != std::string::npos);
        CY_CHECK_NEAR(forward(), 0.0F, 0.001F);
    }
}

CY_TEST_CASE("a project's tables that cannot be read are refused, not replaced by the engine's") {
    const cy::u8 torn[] = {1, 2, 3};
    cy::input::InputServer server(allocator());
    CY_CHECK_FALSE(cy::game_backend::start_gameplay_input(
                       server, allocator(), cy::Span<const cy::u8>{torn, sizeof(torn)})
                       .has_value());
    CY_CHECK_EQ(server.actions().count(), 0U);
}
