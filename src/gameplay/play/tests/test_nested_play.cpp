// SPDX-License-Identifier: MIT
// Objects below another object, played.
//
// A node is stored where it stands under its parent, and everything that draws a world puts the
// parents back on. So what a session publishes, put back under the authored parents, has to be
// where the simulation has the node, whatever moved, and has to be the authored bytes again after
// Stop.

#include "editor_play_fixture.h"

#include <cy/core/math/transform.h>
#include <cy/scene/node.h>
#include <cy/test/test.h>

#include <functional>
#include <memory>
#include <string>
#include <string_view>

using cy::f32;
using cy::Quat;
using cy::Transform;
using cy::u32;
using cy::Vec3;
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
)";

constexpr std::string_view kBody = R"(  component 2
    field 4 1
    field 5 1
  component 3
    field 6 "box"
    field 7 0.5 0.5 0.5
)";

/// A quarter turn about +Y: what is at +X of the parent is at -Z of the world.
constexpr std::string_view kTurned = "0 0.70710678 0 0.70710678";
constexpr std::string_view kStraight = "0 0 0 1";
constexpr std::string_view kUnit = "1 1 1";

/// The head of a node with no component: what is in it, nothing says where it stands.
std::string bare(u32 row, std::string_view parent) {
    return "node " + std::to_string(row) + " " + std::string(parent) + R"( "test" "N)" +
           std::to_string(row) + "\"\n";
}

std::string placed(u32 row, std::string_view parent, std::string_view at, std::string_view turned,
                   std::string_view scale, std::string_view more = "") {
    return bare(row, parent) + "  component 1\n    field 1 " + std::string(at) + "\n    field 2 " +
           std::string(turned) + "\n    field 3 " + std::string(scale) + "\n" + std::string(more);
}

/// A post that is moved, turned and stretched, an arm on it, a hand on the arm, and a stone beside
/// them all.
std::string crane() {
    return std::string(kTypes) + placed(0, "-", "10 2 -4", kTurned, "2 1 3") +
           placed(1, "0", "1 0 0.5", "0.38268343 0 0 0.92387953", "1 2 1") +
           placed(2, "1", "0 1 0", kStraight, kUnit) + placed(3, "-", "-3 0 7", kTurned, kUnit);
}

struct Stage;
/// What a behaviour does each tick, between physics and propagation.
using Step = std::function<void(Stage&, u32 tick)>;

/// A world being played.
struct Stage {
    explicit Stage(const std::string& text, Step behaviour = {}) : step(std::move(behaviour)) {
        CY_REQUIRE(physics.ready());
        CY_REQUIRE(cy::reflect::register_scene_types(registry).has_value());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        CY_REQUIRE(ser::read_world(text, kAssetPath, world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        authored = bytes_of(world);
        session = std::make_unique<PlaySession>(allocator(), world);
        PlayConfiguration configuration = configuration_over(physics.server(), schema);
        configuration.gameplay_tick = [](void* user, PlaySession&, f32) noexcept {
            auto& stage = *static_cast<Stage*>(user);
            if (stage.step) {
                stage.step(stage, stage.ticks);
            }
            return cy::ok();
        };
        configuration.gameplay_user = this;
        CY_REQUIRE(session->enter(configuration).has_value());
    }

    void run(u32 count) {
        for (u32 index = 0; index < count; ++index) {
            CY_REQUIRE(session->tick().has_value());
            ++ticks;
        }
    }

    [[nodiscard]] cy::scene::Node node(u32 row) {
        return session->tree()->node(session->entity_for(world.nodes()[row].identity));
    }

    /// What the world file says of a node: its own place, under its parent.
    [[nodiscard]] Transform stored(u32 row) const {
        Transform local;
        (void)ser::transform_of(world, world.nodes()[row], local);
        return local;
    }

    /// Where a reader of the world finds a node: the parents put on one after another, from the
    /// top. Written out here so that the engine's own composition is not checked against itself.
    [[nodiscard]] Transform drawn(u32 row) const {
        const u32 parent = world.nodes()[row].parent;
        return parent == ser::WorldNode::kNoParent ? stored(row) : drawn(parent) * stored(row);
    }

    [[nodiscard]] Transform simulated(u32 row) { return node(row).world_transform(); }

    void stop() const {
        CY_REQUIRE(session->stop().has_value());
        CY_CHECK(session->report().restored_exactly);
        CY_CHECK_FALSE(session->report().total_restore);
        CY_CHECK_EQ(bytes_of(world), authored);
    }

    Step step;
    u32 ticks = 0;
    Reference physics;
    cy::reflect::TypeRegistry registry;
    ser::World world{allocator()};
    ser::AuthoringSchema schema{allocator()};
    std::string authored;
    std::unique_ptr<PlaySession> session;
};

constexpr f32 kNear = 1.0e-4F;

void check_drawn_where_simulated(Stage& stage) {
    for (u32 row = 0; row < stage.world.nodes().size(); ++row) {
        CY_TEST_INFO("node ", row);
        CY_CHECK(cy::nearly_equal(stage.drawn(row), stage.simulated(row), kNear));
    }
}

}  // namespace

CY_TEST_CASE("an object below another is played where it was authored") {
    Stage stage(crane());
    Transform before[4];
    for (u32 row = 0; row < 4; ++row) {
        before[row] = stage.drawn(row);
    }
    for (u32 turn = 0; turn < 3; ++turn) {
        stage.run(1);
        for (u32 row = 0; row < 4; ++row) {
            CY_TEST_INFO("tick ", turn, " node ", row);
            // Nothing moves, so not one bit does.
            CY_CHECK(stage.drawn(row) == before[row]);
        }
        check_drawn_where_simulated(stage);
    }
    stage.stop();
}

CY_TEST_CASE("an object a behaviour moves carries what is below it, once") {
    Stage stage(crane(), [](Stage& playing, u32 tick) {
        const cy::scene::Node post = playing.node(0);
        CY_REQUIRE(post.valid());
        Transform at = post.local_transform();
        at.translation.x += 0.5F;
        at.rotation = cy::normalize(
            at.rotation * Quat::from_axis_angle(cy::kAxisUp, 0.1F * static_cast<f32>(tick)));
        CY_REQUIRE(post.set_local_transform(at).has_value());
    });
    const Transform arm = stage.stored(1);
    const Transform hand = stage.stored(2);
    const Vec3 started = stage.drawn(2).translation;
    for (u32 turn = 0; turn < 8; ++turn) {
        stage.run(1);
        check_drawn_where_simulated(stage);
        // Only the post moved: the arm is where it was on it, and the hand on the arm.
        CY_CHECK(stage.stored(1) == arm);
        CY_CHECK(stage.stored(2) == hand);
    }
    CY_CHECK_GT(cy::length(stage.drawn(2).translation - started), 1.0F);
    stage.stop();
}

CY_TEST_CASE("a falling body below another object is drawn where the solver has it") {
    Stage stage(std::string(kTypes) + placed(0, "-", "10 2 -4", kTurned, kUnit) +
                placed(1, "0", "1 6 0", kStraight, kUnit, kBody));
    CY_CHECK(cy::nearly_equal(stage.drawn(1).translation, Vec3{10.0F, 8.0F, -5.0F}, kNear));
    stage.run(30);
    check_drawn_where_simulated(stage);
    const Vec3 fell = stage.drawn(1).translation;
    CY_CHECK_NEAR(fell.x, 10.0F, kNear);
    CY_CHECK_LT(fell.y, 7.0F);
    CY_CHECK_NEAR(fell.z, -5.0F, kNear);
    stage.stop();
}

CY_TEST_CASE("a container with no place of its own carries what is in it") {
    // Nothing in the file can say where the container went, so what is in it has to.
    Stage stage(std::string(kTypes) + placed(0, "-", "10 2 -4", kTurned, kUnit) + bare(1, "0") +
                    bare(2, "1") + placed(3, "2", "1 0 0", kStraight, kUnit) +
                    placed(4, "3", "0 1 0", kStraight, kUnit),
                [](Stage& playing, u32) {
                    const cy::scene::Node container = playing.node(1);
                    CY_REQUIRE(container.valid());
                    Transform at = container.local_transform();
                    at.translation.y += 1.0F;
                    CY_REQUIRE(container.set_local_transform(at).has_value());
                });
    stage.run(5);
    CY_CHECK(cy::nearly_equal(stage.drawn(3), stage.simulated(3), kNear));
    CY_CHECK(cy::nearly_equal(stage.drawn(4), stage.simulated(4), kNear));
    CY_CHECK_NEAR(stage.drawn(4).translation.y, 8.0F, kNear);
    stage.stop();
}

CY_TEST_CASE("an object a behaviour puts below another, or takes out, is drawn where it is") {
    // The file keeps the parents its author gave: the place under them is what has to change.
    Stage stage(crane(), [](Stage& playing, u32 tick) {
        if (tick == 1) {
            CY_REQUIRE(playing.node(3).set_parent(playing.node(1)).has_value());
        }
        if (tick == 3) {
            CY_REQUIRE(playing.node(2).set_parent(playing.session->tree()->root()).has_value());
        }
        if (tick == 5) {
            const cy::scene::Node post = playing.node(0);
            Transform at = post.local_transform();
            at.translation.x += 4.0F;
            CY_REQUIRE(post.set_local_transform(at).has_value());
        }
    });
    for (u32 turn = 0; turn < 8; ++turn) {
        stage.run(1);
        check_drawn_where_simulated(stage);
    }
    stage.stop();
}

CY_TEST_CASE("an object taken out of one that is then destroyed is drawn where it is") {
    Stage stage(crane(), [](Stage& playing, u32 tick) {
        if (tick == 1) {
            CY_REQUIRE(playing.node(2).set_parent(playing.session->tree()->root()).has_value());
        }
        if (tick == 2) {
            CY_REQUIRE(playing.session->tree()->destroy_node(playing.node(1)).has_value());
        }
        if (tick > 2) {
            const cy::scene::Node post = playing.node(0);
            Transform at = post.local_transform();
            at.translation.x += 1.0F;
            CY_REQUIRE(post.set_local_transform(at).has_value());
        }
    });
    for (u32 turn = 0; turn < 6; ++turn) {
        stage.run(1);
        CY_CHECK(cy::nearly_equal(stage.drawn(2), stage.simulated(2), kNear));
    }
    stage.stop();
}

CY_TEST_CASE("an object below another that is built again stays below it") {
    Stage stage(std::string(kTypes) + placed(0, "-", "10 2 -4", kTurned, kUnit) +
                placed(1, "0", "1 6 0", kStraight, kUnit));
    stage.run(3);
    const Transform before = stage.drawn(1);
    CY_REQUIRE(stage.session->recreate_entity(stage.world.nodes()[1].identity).has_value());
    CY_CHECK(stage.node(1).parent().entity() == stage.node(0).entity());
    CY_CHECK(cy::nearly_equal(stage.simulated(1), before, kNear));
    stage.run(3);
    CY_CHECK(cy::nearly_equal(stage.drawn(1), before, kNear));
    check_drawn_where_simulated(stage);
    stage.stop();
}
