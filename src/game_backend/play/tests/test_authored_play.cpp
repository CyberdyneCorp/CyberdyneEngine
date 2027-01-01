// SPDX-License-Identifier: MIT
// AuthoredPlay — a world the editor wrote, played: the ground, the input, the camera, the contacts,
// what is refused and that a run repeats. The module is C (module/players.c), so no Swift is
// needed.

#include <bit>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include <cy/game_backend/play_interface.h>
#include <cy/rendering/selection/highlight.h>
#include <cy/scene/node.h>

#include "yard.h"

using namespace cy::play_test;

namespace {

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

// --- Objects below another -----------------------------------------------------------------------

namespace {

/// Where a reader of the world finds a node: each parent's place put on the stored one.
[[nodiscard]] cy::Transform drawn(const ser::World& world, u32 row) {
    cy::Transform local;
    (void)ser::transform_of(world, world.nodes()[row], local);
    const u32 parent = world.nodes()[row].parent;
    return parent == ser::WorldNode::kNoParent ? local : drawn(world, parent) * local;
}

}  // namespace

CY_TEST_CASE("a terrain, a character and a body below another object are played where they stand") {
    // Everything of the yard's below an island thirty metres up and across.
    constexpr f32 kAcross = 40.0F;
    constexpr f32 kUp = 30.0F;
    Yard yard_(std::string(kTypes) + node(0, "Island", "40 30 0", "") +
               node(1, "Ground", "0 1 0", kTerrain, "0") +
               node(2, "Player", "5 2.5 15", mover("3"), "0") +
               node(3, "Crate", "9 3 9", std::string(kCrate) + std::string(kStruck), "0") +
               node(4, "Below", "7 2.5 15", mover("3"), "0"));
    CY_REQUIRE(yard_.start().has_value());
    // Both walk on the island: one still below it, and one a behaviour has taken out.
    const auto player = yard_.session->entity_for(yard_.world.nodes()[2].identity);
    CY_REQUIRE(yard_.session->tree()
                   ->node(player)
                   .set_parent(yard_.session->tree()->root(), cy::scene::Reparent::KeepWorld)
                   .has_value());
    yard_.run(120);
    // The crate fell on the island's ground and not past it.
    CY_CHECK_NEAR(yard_.place(3).x, 9.0F + kAcross, 0.05F);
    CY_CHECK_NEAR(yard_.place(3).y, kUp + kGroundHeight + 0.2F, 0.05F);
    CY_CHECK_EQ(yard_.count(3, "hits"), 1);
    for (const u32 walker : {2U, 4U}) {
        CY_TEST_INFO("walker ", walker);
        CY_CHECK_NEAR(yard_.place(walker).x, (walker == 2U ? 5.0F : 7.0F) + kAcross, 0.01F);
        CY_CHECK_NEAR(yard_.place(walker).y, kUp + kGroundHeight + 0.9F, 0.05F);
        CY_CHECK_NEAR(yard_.place(walker).z, 15.0F, 0.01F);
    }
    // And each is stored so that it is drawn where it is, one no longer below the island included.
    for (u32 row = 0; row < 5; ++row) {
        CY_TEST_INFO("node ", row);
        CY_CHECK(cy::length(drawn(yard_.world, row).translation - yard_.place(row)) < 1.0e-3F);
    }
}

// --- Triggers ------------------------------------------------------------------------------------

namespace {

/// What a Visitor does to itself; `module/players.c`.
enum class Act : u32 { Nothing, Destroy, Disable, Rise, ComeBack, PutCargoUp, Turn };

[[nodiscard]] std::string visitor(Act act, u32 at, bool character) {
    return "  component 2\n    field 4 \"Visitor\"\n    field 12 " +
           std::to_string(static_cast<u32>(act)) + "\n    field 13 " + std::to_string(at) +
           "\n    field 14 " + (character ? "1" : "0") + "\n";
}

/// Four metres each way, with no body authored.
constexpr std::string_view kVolume = R"(  component 3
    field 6 "box"
    field 7 2 2 2
    field 11 true
)";
constexpr std::string_view kLift = R"(  component 3
    field 6 "box"
    field 7 0.2 0.2 0.2
  component 6
)";

/// Ground, a trigger, and what stands in it. The trigger is node 1 and the other node 2.
[[nodiscard]] std::string watched(const std::string& watcher, const std::string& other) {
    std::string types(kTypes);
    const std::string_view speed = "  field 5 float \"speed\" \"\"\n";
    types.insert(types.find(speed) + speed.size(),
                 "  field 12 float \"act\" \"\"\n  field 13 float \"at\" \"\"\n"
                 "  field 14 float \"character\" \"\"\n");
    return types + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Zone", "9 2 9", std::string(kVolume) + watcher) +
           node(2, "Other", "9 2.5 9", other);
}

constexpr u32 kZone = 1;
constexpr u32 kOther = 2;

}  // namespace

CY_TEST_CASE("a character below another object keeps the turns its behaviour gives it") {
    // The other stands in a zone that is turned, turning a little every tick.
    std::string text = watched("", visitor(Act::Turn, 0, true));
    const auto put = [&text](std::string_view after, std::string_view old, std::string_view with) {
        text.replace(text.find(old, text.find(after)), old.size(), with);
    };
    put("node 1", "field 1 0 0 0 1", "field 1 0 0.6 0 0.8");
    put("node 2", "node 2 -", "node 2 1");
    Yard yard_(text);
    CY_REQUIRE(yard_.start().has_value());
    const Vec3 stood = yard_.place(kOther);
    constexpr u32 kTicks = 30;
    yard_.run(kTicks);
    const auto other = yard_.session->entity_for(yard_.world.nodes()[kOther].identity);
    const cy::Quat turned = yard_.session->tree()->node(other).local_transform().rotation;
    CY_CHECK(cy::same_rotation(
        turned, cy::Quat::from_axis_angle(cy::kAxisUp, 0.02F * static_cast<f32>(kTicks)), 1e-3F));
    CY_CHECK(cy::nearly_equal(yard_.place(kOther), stood, 1e-3F));
}

CY_TEST_CASE("a trigger authored without a body hears a character come and go once each") {
    Yard yard_(watched(visitor(Act::Nothing, 0, false),
                       "  component 2\n    field 4 \"Mover\"\n    field 5 3\n"));
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(60);
    CY_CHECK_EQ(yard_.count(kZone, "enters"), 1);
    CY_CHECK_EQ(yard_.count(kZone, "exits"), 0);
    // It walks out as if nothing were there.
    yard_.hold(cy::input::Key::W, true);
    yard_.run(90);
    CY_CHECK_NEAR(yard_.place(kOther).z, 4.5F, 0.3F);
    CY_CHECK_EQ(yard_.count(kZone, "enters"), 1);
    CY_CHECK_EQ(yard_.count(kZone, "exits"), 1);
    CY_CHECK_EQ(yard_.count(kZone, "solid"), 0);
}

CY_TEST_CASE("whichever is destroyed, disabled or sent away, the other hears one end") {
    for (const Act act : {Act::Destroy, Act::Disable, Act::Rise}) {
        for (const bool character : {true, false}) {
            CY_TEST_MESSAGE("the visitor, act ", static_cast<u32>(act), " character ", character);
            const std::string body = character ? "" : std::string(kLift);
            Yard yard_(
                watched(visitor(Act::Nothing, 0, false), body + visitor(act, 30, character)));
            CY_REQUIRE(yard_.start().has_value());
            yard_.run(29);
            CY_CHECK_EQ(yard_.count(kZone, "enters"), 1);
            CY_CHECK_EQ(yard_.count(kZone, "exits"), 0);
            yard_.run(30);
            CY_CHECK_EQ(yard_.count(kZone, "enters"), 1);
            CY_CHECK_EQ(yard_.count(kZone, "exits"), 1);
        }
        CY_TEST_MESSAGE("the trigger, act ", static_cast<u32>(act));
        Yard yard_(
            watched(visitor(act, 30, false), std::string(kLift) + visitor(Act::Nothing, 0, false)));
        CY_REQUIRE(yard_.start().has_value());
        yard_.run(29);
        CY_CHECK_EQ(yard_.count(kOther, "enters"), 1);
        CY_CHECK_EQ(yard_.count(kOther, "exits"), 0);
        yard_.run(30);
        CY_CHECK_EQ(yard_.count(kOther, "enters"), 1);
        CY_CHECK_EQ(yard_.count(kOther, "exits"), 1);
    }
}

CY_TEST_CASE("a node with no script and no body is where a behaviour put it") {
    Yard yard_(watched(visitor(Act::PutCargoUp, 5, false), "") + node(3, "Cargo", "4 2 4", ""));
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(4);
    CY_CHECK_NEAR(yard_.place(3).y, 2.0F, 0.01F);
    yard_.run(2);
    CY_CHECK_NEAR(yard_.place(3).y, 50.0F, 0.01F);
}

CY_TEST_CASE("a node enabled again inside a trigger comes in again") {
    for (const bool character : {true, false}) {
        CY_TEST_MESSAGE("character ", character);
        const std::string body = character ? "" : std::string(kLift);
        Yard yard_(
            watched(visitor(Act::Nothing, 0, false), body + visitor(Act::ComeBack, 30, character)));
        CY_REQUIRE(yard_.start().has_value());
        yard_.run(29);
        const cy::i64 before = yard_.count(kZone, "enters");
        CY_CHECK_EQ(yard_.count(kZone, "exits"), before);
        yard_.run(30);
        CY_CHECK_EQ(yard_.count(kZone, "enters"), before + 1);
        CY_CHECK_EQ(yard_.count(kZone, "exits"), before);
    }
}

CY_TEST_CASE("nothing is told of a trigger once Play stops, and the next Play starts afresh") {
    Yard yard_(watched(visitor(Act::Nothing, 0, false), visitor(Act::Nothing, 0, true)));
    for (u32 play = 0; play < 2; ++play) {
        CY_REQUIRE(yard_.start().has_value());
        yard_.run(30);
        CY_CHECK_EQ(yard_.count(kZone, "enters"), 1);
        CY_CHECK_EQ(yard_.count(kZone, "exits"), 0);
        const u64 told = yard_.game->collisions();
        yard_.game->stop();
        CY_REQUIRE(yard_.session->tick().has_value());
        CY_CHECK(yard_.game->collisions() <= told);
        CY_CHECK_FALSE(yard_.game->scripted());
        CY_REQUIRE(yard_.session->stop().has_value());
    }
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

namespace {

constexpr std::string_view kMarked = "  component 2\n    field 4 \"Marked\"\n";
constexpr u32 kMark = 1;

/// Ground, one marked object with one below it, and one that is not.
[[nodiscard]] std::string marked_yard() {
    return std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Marked", "5 2 5", kMarked) + node(2, "Flag", "0 1 0", "", "1") +
           node(3, "Crate", "9 3 9", kCrate);
}

/// The mouse at a share of the picture, as the editor sends it.
[[nodiscard]] Batch pointed(f32 across, f32 down) {
    Batch out{1};
    word(out, 2);
    for (const auto& [control, value] : {std::pair{std::string_view("mouse/positionX"), across},
                                         std::pair{std::string_view("mouse/positionY"), down}}) {
        word(out, static_cast<u32>(control.size()));
        out.insert(out.end(), control.begin(), control.end());
        word(out, std::bit_cast<u32>(value));
    }
    return out;
}

[[nodiscard]] f32 number(const Yard& yard_, const char* name) {
    const auto value = yard_.game->read_export(yard_.world.nodes()[kMark].identity, name);
    CY_REQUIRE(value.has_value());
    return value->payload.as_f32;
}

/// An interface that is one widget over the left half of the window, which says so each frame.
class HalfPanel final : public cy::game_backend::PlayInterface {
public:
    void bind(cy::abi::Host& /*host*/) noexcept override { ++bound; }
    void clear() noexcept override { ++cleared; }
    [[nodiscard]] Status frame(
        f32 /*seconds*/, cy::Vec2 window, const CyInputPointer& pointer,
        const std::function<void(const CyUiEvent&)>& deliver) noexcept override {
        over = pointer.position[0] < window.x * 0.5F;
        CyUiEvent event{};
        event.struct_size = static_cast<u32>(sizeof(event));
        event.owner = owner;
        deliver(event);
        return cy::ok();
    }
    [[nodiscard]] bool pointer_over() const noexcept override { return over; }

    CyEntity owner = CY_ENTITY_NULL;
    int bound = 0;
    int cleared = 0;
    bool over = false;
};

}  // namespace

CY_TEST_CASE("a behaviour is told where the pointer is, in the picture's pixels") {
    Yard yard_(marked_yard());
    CY_REQUIRE(yard_.start().has_value());
    yard_.game->set_viewport(800, 600);
    cy::game_backend::RemoteInput remote(yard_.input);
    remote.set_picture({800.0F, 600.0F});
    CY_REQUIRE(remote.accept(1, span_of(kLetGo), yard_.now).has_value());
    yard_.run(2);
    // One that has not moved is nowhere, and not in the corner: an edge there would scroll.
    CY_CHECK_EQ(yard_.count(kMark, "flags") & CY_INPUT_POINTER_IN_WINDOW, 0);

    CY_REQUIRE(remote.accept(1, span_of(pointed(0.25F, 0.5F)), yard_.now).has_value());
    yard_.run(1);
    CY_CHECK_NEAR(number(yard_, "x"), 200.0F, 0.01F);
    CY_CHECK_NEAR(number(yard_, "y"), 300.0F, 0.01F);
    CY_CHECK((yard_.count(kMark, "flags") & CY_INPUT_POINTER_IN_WINDOW) != 0);
    CY_CHECK_EQ(yard_.count(kMark, "flags") & CY_INPUT_POINTER_OVER_UI, 0);

    CY_REQUIRE(remote.accept(1, span_of(pointed(1.5F, 0.5F)), yard_.now).has_value());
    yard_.run(1);
    CY_CHECK_EQ(yard_.count(kMark, "flags") & CY_INPUT_POINTER_IN_WINDOW, 0);
}

CY_TEST_CASE(
    "a game's interface takes the pointer over it, and tells its owner in the same frame") {
    HalfPanel panel;
    Yard yard_(marked_yard());
    yard_.game->set_interface(&panel);
    CY_REQUIRE(yard_.start().has_value());
    CY_CHECK_EQ(panel.bound, 1);
    yard_.game->set_viewport(800, 600);
    panel.owner = cy::abi::to_abi(yard_.session->entity_for(yard_.world.nodes()[kMark].identity));
    cy::game_backend::RemoteInput remote(yard_.input);
    remote.set_picture({800.0F, 600.0F});
    CY_REQUIRE(remote.accept(1, span_of(pointed(0.25F, 0.5F)), yard_.now).has_value());
    yard_.run(1);
    CY_CHECK_EQ(yard_.count(kMark, "told"), 1);
    CY_CHECK((yard_.count(kMark, "flags") & CY_INPUT_POINTER_OVER_UI) != 0);
    CY_REQUIRE(remote.accept(1, span_of(pointed(0.75F, 0.5F)), yard_.now).has_value());
    yard_.run(1);
    CY_CHECK_EQ(yard_.count(kMark, "flags") & CY_INPUT_POINTER_OVER_UI, 0);
    yard_.game->stop();
    CY_CHECK_EQ(panel.cleared, 1);
    yard_.game->set_interface(nullptr);
}

CY_TEST_CASE("what a behaviour marks is outlined with everything below it, and nothing else") {
    Yard yard_(marked_yard());
    cy::rendering::selection::HighlightSet marks(allocator());
    CY_REQUIRE(yard_.game->gather_marks(marks).has_value());
    CY_CHECK(marks.empty());
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(2);
    CY_REQUIRE(yard_.game->gather_marks(marks).has_value());
    const auto* mark = marks.find(yard_.world.nodes()[kMark].identity);
    CY_REQUIRE(mark != nullptr);
    CY_CHECK_EQ(mark->colour.packed(), 0xFF00FF40U);
    CY_CHECK(marks.find(yard_.world.nodes()[2].identity) != nullptr);
    CY_CHECK(marks.find(yard_.world.nodes()[3].identity) == nullptr);
    yard_.game->stop();
    CY_REQUIRE(yard_.game->gather_marks(marks).has_value());
    CY_CHECK(marks.empty());
}

CY_TEST_CASE("the solver has room for two bodies on each node, and the trees") {
    std::string nodes(kTypes);
    constexpr u32 kNodes = 1100;
    for (u32 index = 0; index < kNodes; ++index) {
        nodes += "node " + std::to_string(index) + " - \"test\" \"Crate\"\n";
    }
    ser::World large(allocator());
    CY_REQUIRE(ser::read_world(nodes, "worlds/large.cyworld", large).has_value());
    CY_REQUIRE_EQ(large.nodes().size(), kNodes);
    CY_CHECK_EQ(cy::game_backend::play_body_capacity(large, {}), kNodes * 2U);
    const ser::World none(allocator());
    CY_CHECK_EQ(cy::game_backend::play_body_capacity(none, {}), 1024U);
}

namespace {

/// Ground, a crate that is only a pattern, and what makes `many` of it on tick 10.
[[nodiscard]] std::string workshop(u32 many, u32 until = 0) {
    return std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Pattern", "15 3 15",
                std::string(kCrate) + std::string(kStruck) + std::string(kOff)) +
           node(2, "Maker", "8 3 9", maker(many, 10, until));
}

[[nodiscard]] u32 count_of(const std::string& text, std::string_view what) {
    u32 count = 0;
    for (cy::usize at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
        ++count;
    }
    return count;
}

}  // namespace

CY_TEST_CASE("a behaviour makes copies of a node, each with its body and its behaviour") {
    Yard yard_(workshop(4));
    CY_REQUIRE(yard_.start().has_value());
    // The pattern is off, so it has no behaviour and does not fall.
    CY_CHECK_EQ(yard_.game->count(), 1U);
    yard_.run(9);
    CY_CHECK_EQ(yard_.world.nodes().size(), 3U);
    yard_.run(1);
    CY_CHECK_EQ(yard_.count(2, "made"), 4);
    CY_CHECK_EQ(yard_.count(2, "refused"), 0);
    CY_CHECK_EQ(yard_.game->count(), 5U);
    yard_.run(120);
    CY_CHECK_NEAR(yard_.place(1).y, 3.0F, 1e-6F);
    for (u32 index = 0; index < 4U; ++index) {
        const u32 row = 3U + index;
        CY_CHECK_NEAR(yard_.place(row).x, 8.0F + (1.2F * static_cast<f32>(index)), 0.05F);
        CY_CHECK_NEAR(yard_.place(row).y, kGroundHeight + 0.2F, 0.05F);
        CY_CHECK_EQ(yard_.count(row, "ready"), 1);
        CY_CHECK_EQ(yard_.count(row, "hits"), 1);
    }
    // Each is told from the others by the name the tree gave it.
    const std::string state = yard_.game->describe();
    CY_CHECK_EQ(count_of(state, "node Pattern"), 5U);
    CY_CHECK_EQ(count_of(state, "node Pattern "), 1U);
    CY_CHECK_EQ(count_of(state, "export Struck.hits"), 4U);

    CY_REQUIRE(yard_.session->stop().has_value());
    CY_CHECK(yard_.session->report().restored_exactly);
    CY_CHECK_EQ(yard_.world.nodes().size(), 3U);
}

CY_TEST_CASE("copies that are destroyed are gone, and the same things happen every time") {
    const auto recorded_run = [] {
        Yard yard_(workshop(5, 60));
        CY_REQUIRE(yard_.start().has_value());
        std::vector<std::string> states;
        for (u32 tick = 0; tick < 90; ++tick) {
            yard_.run(1);
            states.push_back(yard_.game->describe());
        }
        CY_CHECK_EQ(yard_.game->count(), 1U);
        for (u32 row = 3; row < yard_.world.nodes().size(); ++row) {
            CY_CHECK_FALSE(yard_.world.nodes()[row].shown());
        }
        return states;
    };
    const std::vector<std::string> states = recorded_run();
    CY_CHECK_EQ(count_of(states[40], "node Pattern"), 6U);
    CY_CHECK_EQ(count_of(states.back(), "node Pattern"), 1U);
    CY_CHECK_EQ(count_of(states.back(), "export Struck"), 0U);
    CY_CHECK(states == recorded_run());
}

CY_TEST_CASE("a world that starts over ten times is the same world each time") {
    // Copies made and destroyed, crates that fall, and in step 100 the game asks.
    constexpr u32 kAsks = 100;
    Yard yard_(workshop(5, 60) + node(3, "Caller", "0 0 0", maker(1, kAsks, 0, "Caller")) +
               node(4, "Player", "5 2.5 15", mover("3")));
    yard_.game->requests().allow(true, false);
    CY_REQUIRE(yard_.start().has_value());
    std::vector<std::string> first;
    for (u32 match = 0; match < 10; ++match) {
        CY_TEST_INFO("match ", match);
        std::vector<std::string> states;
        for (u32 tick = 0; tick < kAsks; ++tick) {
            CY_REQUIRE_FALSE(yard_.game->requests().asked(CY_PLAY_REQUEST_RESTART));
            yard_.run(1);
            states.push_back(yard_.game->describe());
        }
        CY_CHECK_EQ(yard_.count(3, "refused"), 0);
        CY_CHECK_EQ(yard_.world.nodes().size(), 10U);
        CY_CHECK_EQ(yard_.session->report().ticks, kAsks);
        // Every behaviour had the step it was asked in, and the world is as it was.
        CY_REQUIRE(yard_.game->requests().asked(CY_PLAY_REQUEST_RESTART));
        yard_.game->stop();
        CY_REQUIRE(yard_.session->stop().has_value());
        CY_CHECK(yard_.session->report().restored_exactly);
        CY_CHECK_EQ(yard_.world.nodes().size(), 5U);
        CY_CHECK_FALSE(yard_.game->requests().take().has_value());
        CY_REQUIRE(yard_.start().has_value());
        CY_CHECK_EQ(yard_.game->count(), 3U);
        if (match == 0) {
            first = states;
        }
        CY_CHECK(states == first);
    }
}

namespace {

/// A mark of the look `name` laid on the ground `metres` along, as a behaviour's `decal_spawn`
/// does.
CyResult leave_mark(Yard& yard_, const char* name, f32 metres, f32 importance = 0.5F) {
    CyDecalDesc mark{};
    mark.struct_size = sizeof(mark);
    mark.pose.position[0] = metres;
    mark.half_extent[0] = mark.half_extent[1] = mark.half_extent[2] = 0.5F;
    mark.importance = importance;
    const CyInterface& table = *cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    if (const CyResult found = table.decal_find_material(&yard_.game->host(), name, &mark.material);
        found != CY_RESULT_OK) {
        return found;
    }
    CyDecal made = CY_DECAL_NULL;
    return table.decal_spawn(&yard_.game->host(), &mark, &made);
}
std::vector<cy::game_backend::PlayPicture::Mark> marks_of(Yard& yard_) {
    cy::game_backend::PlayPicture picture;
    yard_.game->gather_picture(picture);
    return picture.marks;
}

}  // namespace

CY_TEST_CASE("a game leaves marks in the looks of the world's decals, and the oldest go first") {
    constexpr std::string_view kLook = "  component 12\n    field 40 false\n";
    const std::string text =
        std::string(kTypes) + "type 12 runtime \"Decal\"\n  field 40 bool \"enabled\" \"\"\n" +
        node(0, "Ground", "0 1 0", kTerrain) + node(1, "Player", "5 2.5 15", mover("3")) +
        node(2, "Scorch", "0 0 0", kLook) + node(3, "Blood", "0 0 0", kLook) +
        node(4, "Crate", "9 3 9", std::string(kCrate) + std::string(kStruck));
    Yard plain(text);
    Yard marked(text);
    CY_REQUIRE(plain.start().has_value());
    CY_REQUIRE(marked.start().has_value());
    plain.run(1);
    marked.run(1);
    CY_CHECK(marks_of(marked).empty());
    CY_CHECK_EQ(leave_mark(marked, "Crate", 0.0F), CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(leave_mark(marked, "Mud", 0.0F), CY_RESULT_NOT_FOUND);
    CY_REQUIRE_EQ(leave_mark(marked, "Blood", 0.0F, 1.0F), CY_RESULT_OK);
    CY_REQUIRE_EQ(marks_of(marked).size(), 1U);
    CY_CHECK_EQ(marks_of(marked)[0].node, marked.world.nodes()[3].identity);

    // One a step, so that each is older than the next. The one that matters more stays.
    constexpr u32 kMost = 256;
    for (u32 at = 1; at <= kMost + 10; ++at) {
        plain.run(1);
        marked.run(1);
        CY_REQUIRE_EQ(leave_mark(marked, "Scorch", static_cast<f32>(at)), CY_RESULT_OK);
    }
    const auto left = marks_of(marked);
    CY_REQUIRE_EQ(left.size(), kMost);
    u32 blood = 0;
    for (const auto& mark : left) {
        const bool scorch = mark.node == marked.world.nodes()[2].identity;
        blood += scorch ? 0U : 1U;
        CY_CHECK((!scorch || mark.placed.center.x > 11.0F));
    }
    CY_CHECK_EQ(blood, 1U);
    // Nothing of the game knows of them.
    CY_CHECK_EQ(marked.game->describe(), plain.game->describe());

    marked.game->stop();
    CY_REQUIRE(marked.session->stop().has_value());
    CY_CHECK(marks_of(marked).empty());
    CY_REQUIRE(marked.start().has_value());
    marked.run(1);
    CY_CHECK(marks_of(marked).empty());
}

CY_TEST_CASE("a host does what it says it does for a game, and ending wins") {
    for (const u32 what : {1U, 2U}) {
        for (const bool allowed : {true, false}) {
            CY_TEST_INFO("request ", what, " allowed ", allowed);
            Yard yard_(std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
                       node(1, "Caller", "0 0 0", maker(what, 3, 0, "Caller")));
            yard_.game->requests().allow(allowed && what == 1U, allowed && what == 2U);
            CY_REQUIRE(yard_.start().has_value());
            yard_.run(2);
            CY_CHECK_FALSE(yard_.game->requests().take().has_value());
            yard_.run(1);
            CY_CHECK_EQ(yard_.count(1, "refused"), allowed ? 0 : 1);
            const auto asked = yard_.game->requests().take();
            CY_CHECK_EQ(asked.has_value(), allowed);
            CY_CHECK_EQ(asked ? static_cast<u32>(*asked) + 1U : what, what);
        }
    }
    cy::game_backend::PlayRequests both;
    both.allow(true, true);
    for (const bool quit_first : {true, false}) {
        CY_TEST_INFO("quit first ", quit_first);
        const CyPlayRequest first = quit_first ? CY_PLAY_REQUEST_QUIT : CY_PLAY_REQUEST_RESTART;
        const CyPlayRequest second = quit_first ? CY_PLAY_REQUEST_RESTART : CY_PLAY_REQUEST_QUIT;
        CY_CHECK_EQ(both.request(first), CY_RESULT_OK);
        CY_CHECK_EQ(both.request(second), CY_RESULT_OK);
        CY_CHECK(both.take() == CY_PLAY_REQUEST_QUIT);
        CY_CHECK_FALSE(both.take().has_value());
    }
}

CY_TEST_CASE("a node its author hid or disabled is so from the start of Play") {
    // REGRESSION. What its author unticked was ignored: it was simulated and shown all the same.
    Yard yard_(
        std::string(kTypes) + node(0, "Ground", "0 1 0", kTerrain) +
        node(1, "Player", "5 2.5 15", mover("3")) +
        node(2, "Off", "9 3 9", std::string(kCrate) + std::string(kStruck) + std::string(kOff)) +
        node(3, "Below", "0 1 0", kStruck, "2"));
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(60);
    CY_CHECK_EQ(yard_.game->count(), 1U);
    CY_CHECK_NEAR(yard_.place(2).y, 3.0F, 1e-6F);
    CY_CHECK_FALSE(yard_.world.nodes()[2].shown());
    CY_CHECK_FALSE(yard_.world.nodes()[3].shown());
    CY_CHECK(yard_.world.nodes()[1].shown());
}
