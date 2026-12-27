// SPDX-License-Identifier: MIT
// What a game makes while it plays: copies of authored nodes, what becomes of a node that is
// destroyed or hidden, and that Stop still gives the author's own bytes back.

#include "editor_play_fixture.h"

#include <cy/core/math/transform.h>
#include <cy/scene/node.h>
#include <cy/test/test.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

using cy::f32;
using cy::Quat;
using cy::Transform;
using cy::u32;
using cy::u64;
using cy::Vec3;
using cy::gameplay::CopiedNode;
using cy::gameplay::PlayConfiguration;
using cy::gameplay::PlaySession;
using namespace cy::test_editor;

namespace {

constexpr std::string_view kTypes = R"(cyworld 1
type 1 runtime "Transform"
  field 1 vec3 "translation" ""
  field 2 quat "rotation" ""
  field 3 vec3 "scale" ""
type 2 runtime "RigidBody"
  field 4 float "mass" ""
  field 5 float "gravity_scale" ""
type 3 runtime "Collider"
  field 6 text "shape" ""
  field 7 vec3 "extent" ""
type 4 runtime "NodeFlags"
  field 8 bool "visible" ""
  field 9 bool "enabled" ""
type 5 runtime "Aim"
  field 10 entity "at" ""
)";

constexpr std::string_view kBody = R"(  component 2
    field 4 1
    field 5 1
  component 3
    field 6 "box"
    field 7 0.5 0.5 0.5
)";
constexpr std::string_view kOff = "  component 4\n    field 8 false\n    field 9 false\n";
constexpr std::string_view kHidden = "  component 4\n    field 8 false\n    field 9 true\n";
constexpr std::string_view kAimed = "  component 5\n    field 10 1\n";

std::string placed(u32 row, std::string_view parent, std::string_view name, std::string_view at,
                   std::string_view more = "") {
    return "node " + std::to_string(row) + " " + std::string(parent) + R"( "test" ")" +
           std::string(name) + "\"\n  component 1\n    field 1 " + std::string(at) +
           "\n    field 2 0 0 0 1\n    field 3 2 2 2\n" + std::string(more);
}

/// A falling cart with a lamp on it, which it aims at; a shed that is only a pattern, with a door
/// that stands open and one that is not drawn.
std::string depot() {
    return std::string(kTypes) +
           placed(0, "-", "Cart", "4 10 0", std::string(kBody) + std::string(kAimed)) +
           placed(1, "0", "Lamp", "0 1 0") + placed(2, "-", "Shed", "-30 0 0", kOff) +
           placed(3, "2", "Door", "1 0 0") + placed(4, "2", "Hatch", "0 0 1", kHidden);
}
constexpr u32 kCart = 0;
constexpr u32 kLamp = 1;
constexpr u32 kShed = 2;

/// A world being played.
struct Stage {
    Stage() {
        CY_REQUIRE(physics.ready());
        CY_REQUIRE(cy::reflect::register_scene_types(registry).has_value());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        CY_REQUIRE(ser::read_world(depot(), kAssetPath, world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        authored = bytes_of(world);
        session = std::make_unique<PlaySession>(allocator(), world);
        CY_REQUIRE(session->enter(configuration_over(physics.server(), schema)).has_value());
    }

    void run(u32 count) const {
        for (u32 index = 0; index < count; ++index) {
            CY_REQUIRE(session->tick().has_value());
        }
    }

    [[nodiscard]] CopiedNode copy(u32 row, Vec3 at, cy::ecs::Entity parent = {}) const {
        Transform placement;
        placement.translation = at;
        const auto made = session->copy_node(row, placement, parent);
        CY_REQUIRE(made.has_value());
        return *made;
    }

    [[nodiscard]] cy::scene::Node node(cy::ecs::Entity entity) const {
        return session->tree()->node(entity);
    }
    void destroy(cy::ecs::Entity entity) const {
        CY_REQUIRE(session->tree()->destroy_node(node(entity)).has_value());
    }

    /// Where a reader of the world finds a row.
    [[nodiscard]] Vec3 drawn(u32 row) const {
        Transform stands;
        (void)ser::world_transform_of(world, world.nodes()[row], stands);
        return stands.translation;
    }

    void stop() const {
        CY_REQUIRE(session->stop().has_value());
        CY_CHECK(session->report().restored_exactly);
        CY_CHECK_FALSE(session->report().total_restore);
        CY_CHECK_EQ(bytes_of(world), authored);
        CY_CHECK_EQ(world.nodes().size(), 5U);
        for (const ser::WorldNode& row : world.nodes()) {
            CY_CHECK(row.shown());
        }
    }

    Reference physics;
    cy::reflect::TypeRegistry registry;
    ser::World world{allocator()};
    ser::AuthoringSchema schema{allocator()};
    std::string authored;
    std::unique_ptr<PlaySession> session;
};

void check_at(Vec3 found, Vec3 wanted) {
    CY_CHECK(cy::nearly_equal(found, wanted, 1.0e-4F));
}

}  // namespace

CY_TEST_CASE("a copy is a row of the world, with all below it, as its author left it") {
    Stage stage;
    stage.run(30);
    CY_REQUIRE(stage.drawn(kCart).y < 9.5F);
    const u64 next = stage.world.next_ordinal();
    const CopiedNode cart = stage.copy(kCart, {1, 20, 3});
    CY_REQUIRE_EQ(cart.count, 2U);
    CY_REQUIRE_EQ(cart.row, 5U);
    // At once, for a behaviour that asks in the same step.
    check_at(stage.node(cart.root).world_transform().translation, {1, 20, 3});
    const cy::scene::Node lamp = stage.node(cart.root).find("Lamp");
    CY_REQUIRE(lamp.valid());
    check_at(lamp.world_transform().translation, {1, 22, 3});
    CY_CHECK(stage.node(cart.root).name() == cy::Name::intern("Cart_2"));

    const ser::WorldNode& row = stage.world.nodes()[cart.row];
    CY_CHECK(row.shown());
    CY_CHECK_EQ(stage.world.text(row.name), "Cart");
    CY_CHECK_EQ(stage.world.nodes()[cart.row + 1].parent, cart.row);
    // It aims at its own lamp, not at the first cart's.
    const ser::WorldComponent* aim = row.find(5);
    CY_REQUIRE(aim != nullptr);
    CY_CHECK_EQ(static_cast<u64>(aim->find(10)->value.integer),
                stage.world.nodes()[cart.row + 1].identity);
    CY_CHECK_EQ(stage.world.next_ordinal(), next);

    // It has a body of its own, which falls, and is drawn where it falls to.
    stage.run(30);
    CY_CHECK(stage.drawn(cart.row).y < 19.5F);
    check_at(stage.drawn(cart.row + 1), stage.drawn(cart.row) + Vec3{0, 2, 0});
    stage.stop();
}

CY_TEST_CASE("a node its author turned off is a pattern: only its copies are there") {
    Stage stage;
    stage.run(1);
    CY_CHECK_FALSE(stage.world.nodes()[kShed].shown());
    CY_CHECK_FALSE(stage.world.nodes()[kShed + 1].shown());
    CY_CHECK_FALSE(stage.node(stage.session->entity_at(kShed)).effective_enabled());

    const CopiedNode shed = stage.copy(kShed, {8, 0, 8});
    stage.run(1);
    CY_CHECK(stage.node(shed.root).effective_enabled());
    CY_CHECK(stage.world.nodes()[shed.row].shown());
    CY_CHECK(stage.world.nodes()[shed.row + 1].shown());
    // What its author hid inside it stays hidden until a behaviour shows it.
    CY_CHECK_FALSE(stage.world.nodes()[shed.row + 2].shown());
    CY_REQUIRE(stage.node(shed.root).find("Hatch").set_visible(true).has_value());
    stage.run(1);
    CY_CHECK(stage.world.nodes()[shed.row + 2].shown());
    stage.stop();
}

CY_TEST_CASE("what is destroyed is not drawn, and Stop has it back") {
    Stage stage;
    stage.run(1);
    stage.destroy(stage.session->entity_at(kLamp));
    stage.run(1);
    CY_CHECK_FALSE(stage.world.nodes()[kLamp].shown());
    CY_CHECK(stage.world.nodes()[kLamp].live);
    CY_CHECK(stage.world.nodes()[kCart].shown());
    // A copy is of what was authored, whatever play made of it.
    const CopiedNode cart = stage.copy(kCart, {0, 5, 0});
    CY_CHECK(stage.node(cart.root).find("Lamp").valid());
    stage.stop();
}

CY_TEST_CASE("a game that makes and destroys all day has no more rows than it needs at once") {
    Stage stage;
    stage.run(1);
    std::vector<cy::ecs::Entity> carts;
    std::vector<u64> first;
    for (u32 round = 0; round < 50; ++round) {
        for (u32 index = 0; index < 3; ++index) {
            const CopiedNode made = stage.copy(kCart, {static_cast<f32>(index) * 5.0F, 9, 0});
            carts.push_back(made.root);
            if (round == 0) {
                first.push_back(stage.world.nodes()[made.row].identity);
            }
            CY_CHECK_EQ(stage.world.nodes()[made.row].identity, first[index]);
        }
        const CopiedNode shed = stage.copy(kShed, {0, 0, 40});
        carts.push_back(shed.root);
        stage.run(1);
        CY_CHECK_EQ(stage.session->report().copies, 9U);
        for (const cy::ecs::Entity cart : carts) {
            stage.destroy(cart);
        }
        carts.clear();
        stage.run(1);
        CY_CHECK_EQ(stage.session->report().copies, 0U);
        CY_REQUIRE_EQ(stage.world.nodes().size(), 5U + 9U);
    }
    stage.stop();
}

CY_TEST_CASE("a copy of a copy is another of the same, and can stand below something") {
    Stage stage;
    stage.run(1);
    const CopiedNode one = stage.copy(kShed, {8, 0, 8});
    CY_CHECK_EQ(stage.session->origin_of(one.row), kShed);
    CY_CHECK_EQ(stage.session->row_of(one.root), one.row);
    const CopiedNode two = stage.copy(one.row, {0, 1, 0}, one.root);
    CY_CHECK_EQ(stage.session->origin_of(two.row), kShed);
    stage.run(1);
    // Two up in the first, which is twice the size.
    check_at(stage.drawn(two.row), {8, 2, 8});
    check_at(stage.node(two.root).world_transform().translation, {8, 2, 8});
    // And it goes with what it stands below.
    stage.destroy(one.root);
    stage.run(1);
    CY_CHECK_FALSE(stage.world.nodes()[two.row].shown());
    CY_CHECK_EQ(stage.session->report().copies, 0U);
    stage.stop();
}

CY_TEST_CASE("a copy that cannot be made leaves nothing") {
    Stage stage;
    stage.run(1);
    const CopiedNode gone = stage.copy(kCart, {0, 5, 0});
    stage.destroy(gone.root);
    CY_CHECK_FALSE(stage.session->copy_node(kCart, {}, gone.root).has_value());
    CY_CHECK_FALSE(stage.session->copy_node(99, {}).has_value());
    stage.run(1);
    CY_CHECK_EQ(stage.session->report().copies, 0U);
    stage.stop();
    CY_CHECK_FALSE(stage.session->copy_node(kCart, {}).has_value());
}

CY_TEST_CASE("the author's document sent again in Play takes the copies with it") {
    Stage stage;
    stage.run(1);
    const CopiedNode cart = stage.copy(kCart, {0, 5, 0});
    stage.run(1);
    ser::World again(allocator());
    CY_REQUIRE(ser::read_world(depot(), kAssetPath, again).has_value());
    CY_REQUIRE(ser::resolve_against(again, stage.schema).has_value());
    stage.world = std::move(again);
    stage.run(1);
    CY_CHECK_FALSE(stage.node(cart.root).valid());
    const CopiedNode other = stage.copy(kCart, {0, 5, 0});
    CY_CHECK_EQ(other.row, 5U);
    stage.run(1);
    CY_CHECK(stage.world.nodes()[other.row].shown());
    stage.stop();
}
