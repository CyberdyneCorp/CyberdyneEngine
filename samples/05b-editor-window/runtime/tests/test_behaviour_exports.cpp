// SPDX-License-Identifier: MIT
// integration.editor_window_behaviour_exports — `swift-scripting`'s "Behaviour programming model"
// in the hosted editor, over a REAL Swift module (bindings/swift/fixtures/exports/):
//
//   1. the inspector's `script.behaviour.exports` lists the behaviour's `@Export`s with their kinds
//      and ranges, from the built module and before Play has ever run;
//   2. a per-instance override authored as a `ScriptBehaviour` field is written into the world
//      file, read back from it, and is the value the instance on THAT node has once Play starts —
//      the other instance of the same behaviour keeps its defaults;
//   3. an override outside its declared range is refused by name instead of reaching the
//      instance.

#include <cy/abi/var.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/editor/behaviour_service.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/reference/server.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <cstring>
#include <string>
#include <string_view>

#include "script_runtime.h"

namespace {

namespace ser = cy::scene::serialization;

// Two nodes running the same behaviour. `field 5..8` are the overrides the inspector authored on
// the first: written in a different order than the module declares them, and `jumpVelocity` as a
// double, to prove the engine converts by name and kind rather than position.
constexpr std::string_view kAuthored = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "ScriptBehaviour"
  field 4 text "class" ""
  field 5 int "lives" ""
  field 6 double "jumpVelocity" ""
  field 7 text "title" ""
node 0 - "test" "Overridden"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "Jumper"
    field 5 5
    field 6 12.5
    field 7 "veteran"
node 1 - "test" "Defaults"
  component 1
    field 1 0 0 0 1
    field 2 3 0 0
    field 3 1 1 1
  component 2
    field 4 "Jumper"
)";

cy::Status tick_script(void* user, cy::gameplay::PlaySession& play, cy::f32 dt) noexcept {
    return static_cast<cy::sample::editor_window::ScriptRuntime*>(user)->tick(play, dt);
}

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// A reply reader for the `script.behaviour.exports` wire (behaviour_service.h).
struct Reply {
    cy::Span<const cy::u8> bytes;
    cy::usize at = 0;

    cy::u32 u32v() {
        CY_REQUIRE(at + 4 <= bytes.size());
        cy::u32 value = 0;
        std::memcpy(&value, bytes.data() + at, 4);
        at += 4;
        return value;
    }
    cy::u8 u8v() {
        CY_REQUIRE(at < bytes.size());
        return bytes[at++];
    }
    double f64v() {
        CY_REQUIRE(at + 8 <= bytes.size());
        double value = 0;
        std::memcpy(&value, bytes.data() + at, 8);
        at += 8;
        return value;
    }
    std::string text() {
        const cy::u32 length = u32v();
        CY_REQUIRE(at + length <= bytes.size());
        std::string value(reinterpret_cast<const char*>(bytes.data() + at), length);
        at += length;
        return value;
    }
};

struct Session {
    cy::reflect::TypeRegistry registry;
    ser::AuthoringSchema schema{allocator()};
    cy::physics::PhysicsServer* physics = nullptr;

    Session() {
        CY_REQUIRE(cy::reflect::register_scene_types(registry).has_value());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        cy::Expected<cy::physics::PhysicsServer*, cy::Error> created =
            cy::physics::reference::create_server(allocator());
        CY_REQUIRE(created.has_value());
        physics = *created;
        CY_REQUIRE(physics->initialize().has_value());
    }
    ~Session() {
        physics->shutdown();
        cy::physics::reference::destroy_server(physics, allocator());
    }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Session(Session&&) = delete;
    Session& operator=(Session&&) = delete;

    cy::gameplay::PlayConfiguration configuration(
        cy::sample::editor_window::ScriptRuntime& scripts) {
        cy::gameplay::PlayConfiguration out;
        out.physics = physics;
        out.schema = &schema;
        out.gameplay_tick = &tick_script;
        out.gameplay_user = &scripts;
        return out;
    }
};

/// The authored world, saved to text and loaded back — the round trip a scene file makes.
void saved_and_loaded(std::string_view authored, ser::World& out, Session& session) {
    ser::World written(allocator());
    CY_REQUIRE(ser::read_world(authored, "worlds/jumpers.cyworld", written).has_value());
    cy::Array<char> text(allocator());
    CY_REQUIRE(ser::write_world(written, text).has_value());
    CY_REQUIRE(
        ser::read_world(std::string_view(text.data(), text.size()), "worlds/jumpers.cyworld", out)
            .has_value());
    CY_REQUIRE(ser::resolve_against(out, session.schema).has_value());
}

CyVar read(cy::sample::editor_window::ScriptRuntime& scripts, cy::u64 identity, const char* name) {
    cy::Expected<CyVar, cy::Error> value = scripts.read_export(identity, name);
    CY_REQUIRE(value.has_value());
    return *value;
}

std::string read_text(cy::sample::editor_window::ScriptRuntime& scripts, cy::u64 identity,
                      const char* name) {
    CyVar value = read(scripts, identity, name);
    CY_REQUIRE_EQ(value.type, static_cast<cy::u32>(CY_VAR_STRING));
    std::string text(static_cast<const char*>(cy::abi::var_data(value)),
                     static_cast<std::size_t>(value.length));
    cy::abi::release_var(&value);
    return text;
}

}  // namespace

CY_TEST_CASE(
    "the inspector lists a Swift behaviour's exports with their kinds and ranges, "
    "before Play") {
    cy::sample::editor_window::ScriptRuntime scripts(allocator(), "", CY_SWIFT_EXPORTS_MODULE);
    cy::Array<cy::u8> request(allocator());
    const cy::u8 header[] = {1, 0, 0, 0, 6, 0, 0, 0};
    CY_REQUIRE(request.append({header, sizeof(header)}).has_value());
    CY_REQUIRE(request.append({reinterpret_cast<const cy::u8*>("Jumper"), 6}).has_value());
    cy::Array<cy::u8> reply(allocator());
    const cy::editor::BehaviourRefusal refusal = cy::editor::answer_behaviour(
        &scripts, "script.behaviour.exports", {request.data(), request.size()}, reply);
    const char* detail = refusal.detail != nullptr ? refusal.detail : "";
    CY_REQUIRE_MESSAGE(!refusal.refused(), detail);

    Reply wire{{reply.data(), reply.size()}};
    CY_CHECK_EQ(wire.u32v(), cy::editor::kBehaviourWireFormat);
    CY_CHECK_EQ(wire.text(), "Jumper");
    CY_REQUIRE_EQ(wire.u32v(), 4U);
    struct Want {
        const char* name;
        CyVarType type;
        bool ranged;
        double min;
        double max;
    };
    const Want expected[] = {{"jumpVelocity", CY_VAR_F32, true, 0.0, 20.0},
                             {"lives", CY_VAR_I64, true, 1.0, 9.0},
                             {"title", CY_VAR_STRING, false, 0.0, 0.0},
                             {"bounces", CY_VAR_I64, false, 0.0, 0.0}};
    for (const Want& want : expected) {
        CY_CHECK_EQ(wire.text(), want.name);
        CY_CHECK_EQ(wire.u32v(), static_cast<cy::u32>(want.type));
        CY_CHECK_EQ(wire.u8v(), want.ranged ? 1U : 0U);
        CY_CHECK_EQ(wire.f64v(), want.min);
        CY_CHECK_EQ(wire.f64v(), want.max);
    }
    CY_CHECK_EQ(wire.at, reply.size());

    // A behaviour the module does not register is refused by name.
    cy::Array<cy::u8> unknown(allocator());
    const cy::u8 short_header[] = {1, 0, 0, 0, 4, 0, 0, 0, 'N', 'o', 'n', 'e'};
    CY_REQUIRE(unknown.append({short_header, sizeof(short_header)}).has_value());
    const cy::editor::BehaviourRefusal refused = cy::editor::answer_behaviour(
        &scripts, "script.behaviour.exports", {unknown.data(), unknown.size()}, reply);
    CY_REQUIRE(refused.refused());
    CY_CHECK_EQ(std::string_view(refused.code), "script.behaviour.unknown");
}

CY_TEST_CASE("a per-instance override saved with the scene is the instance's value in Play") {
    Session session;
    ser::World world(allocator());
    saved_and_loaded(kAuthored, world, session);
    const cy::u64 overridden = world.nodes()[0].identity;
    const cy::u64 defaults = world.nodes()[1].identity;

    cy::sample::editor_window::ScriptRuntime scripts(allocator(), "", CY_SWIFT_EXPORTS_MODULE);
    // The inspector asked first: the describing runtime is dropped before Play loads the module.
    CY_REQUIRE(scripts.exports("Jumper").has_value());

    cy::gameplay::PlaySession play(allocator(), world);
    CY_REQUIRE(play.enter(session.configuration(scripts)).has_value());
    CY_REQUIRE(scripts.start(play, world).has_value());
    CY_REQUIRE_EQ(scripts.count(), 2U);
    for (int step = 0; step < 4; ++step) {
        CY_REQUIRE(play.tick().has_value());
    }

    CY_CHECK_EQ(read(scripts, overridden, "jumpVelocity").payload.as_f32, 12.5F);
    CY_CHECK_EQ(read(scripts, overridden, "lives").payload.as_i64, 5);
    CY_CHECK_EQ(read_text(scripts, overridden, "title"), "veteran");
    CY_CHECK_EQ(read(scripts, defaults, "jumpVelocity").payload.as_f32, 8.0F);
    CY_CHECK_EQ(read(scripts, defaults, "lives").payload.as_i64, 3);
    CY_CHECK_EQ(read_text(scripts, defaults, "title"), "rookie");
    // Both ran: the overrides were applied to live instances, not to a copy.
    CY_CHECK_GT(read(scripts, overridden, "bounces").payload.as_i64, 0);

    scripts.stop();
    CY_REQUIRE(play.stop().has_value());
    // Stop restored the document, and the overrides are still the document's.
    cy::Array<char> after(allocator());
    CY_REQUIRE(ser::write_world(world, after).has_value());
    const std::string_view saved(after.data(), after.size());
    CY_CHECK(saved.find("\"veteran\"") != std::string_view::npos);
    CY_CHECK(saved.find("12.5") != std::string_view::npos);
}

CY_TEST_CASE("an override outside its declared range is refused by name, not applied") {
    Session session;
    std::string authored(kAuthored);
    const std::string_view lives = "    field 5 5\n";
    authored.replace(authored.find(lives), lives.size(), "    field 5 12\n");
    ser::World world(allocator());
    saved_and_loaded(authored, world, session);

    cy::sample::editor_window::ScriptRuntime scripts(allocator(), "", CY_SWIFT_EXPORTS_MODULE);
    cy::gameplay::PlaySession play(allocator(), world);
    CY_REQUIRE(play.enter(session.configuration(scripts)).has_value());
    const cy::Status started = scripts.start(play, world);
    CY_REQUIRE_FALSE(started.has_value());
    CY_CHECK_EQ(started.error().code, cy::ErrorCode::OutOfRange);
    CY_CHECK_EQ(scripts.refused_override(), "lives");
    CY_CHECK_FALSE(scripts.active());
    CY_REQUIRE(play.stop().has_value());
}
