// The transform model: propagation, dirty subtrees, world writes and interpolation. Task 3.1.3.

#include <cy/test/test.h>

#include <type_traits>

#include <cy/scene/coherence.h>
#include <cy/scene/propagation.h>
#include <cy/scene/tree.h>

#include "fixtures.h"

using cy::scene::test::Fixture;
using cy::scene::test::make_child;

namespace {

[[nodiscard]] bool near_vec(cy::Vec3 left, cy::Vec3 right) noexcept {
    return cy::nearly_equal(left, right, 1.0e-4F);
}

}  // namespace

CY_TEST_CASE("a root's world transform is its local transform, exactly") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node root_child = make_child(fixture.tree, fixture.tree.root(), "A");
    const cy::Transform placed = cy::Transform::from_translation(cy::Vec3{3.0F, -1.0F, 0.5F});
    CY_REQUIRE(root_child.set_local_transform(placed).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());

    // The tree root is at the identity, so a first-level node's world transform is its local one.
    // The equality is exact, not close: propagation assigns rather than multiplying by an identity.
    CY_CHECK(root_child.world_transform() == placed);
}

CY_TEST_CASE("a child's world transform is the parent chain composed with its local") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node parent = make_child(fixture.tree, fixture.tree.root(), "Parent");
    cy::scene::Node child = make_child(fixture.tree, parent, "Child");

    CY_REQUIRE(parent.set_local_transform(cy::Transform::from_translation(cy::Vec3{10.0F, 0, 0}))
                   .has_value());
    CY_REQUIRE(child.set_local_transform(cy::Transform::from_translation(cy::Vec3{0, 5.0F, 0}))
                   .has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());

    CY_CHECK(near_vec(child.world_transform().translation, cy::Vec3{10.0F, 5.0F, 0.0F}));
    CY_CHECK(cy::scene::coherent(fixture.tree));
}

CY_TEST_CASE("only the moved node's subtree is recomputed") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());

    // A wide, deep tree: eight branches of ten, so a subtree is a small fraction of the whole.
    cy::Array<cy::scene::Node> branches(cy::scene::test::allocator());
    for (cy::u32 index = 0; index < 8; ++index) {
        const cy::scene::Node branch = make_child(fixture.tree, fixture.tree.root(), "Branch");
        CY_REQUIRE(branch.valid());
        CY_REQUIRE(cy::scene::test::make_chain(fixture.tree, branch, 9).valid());
        CY_REQUIRE(branches.push_back(branch).has_value());
    }
    const cy::u32 total = fixture.tree.stats().nodes;
    CY_CHECK_EQ(total, 1U + (8U * 10U));

    cy::scene::PropagationStats first;
    CY_REQUIRE(fixture.tree.propagate(cy::scene::PropagationPhase::Simulation, &first).has_value());
    // Everything is dirty on the first pass, by construction: a new node has never been propagated.
    CY_CHECK_EQ(first.transforms_recomputed, total);

    // Nothing moved. The second pass visits the roots, finds no subtree bit, and stops.
    cy::scene::PropagationStats quiet;
    CY_REQUIRE(fixture.tree.propagate(cy::scene::PropagationPhase::Simulation, &quiet).has_value());
    CY_CHECK_EQ(quiet.transforms_recomputed, 0U);
    CY_CHECK_EQ(quiet.nodes_visited, 1U);
    CY_CHECK_EQ(quiet.subtrees_skipped, 1U);

    // One node in the middle of one branch moves. Its subtree is recomputed and nothing else is.
    cy::scene::Node middle = branches[3].child(0).child(0);
    CY_REQUIRE(middle.valid());
    CY_REQUIRE(
        middle.set_local_transform(cy::Transform::from_translation(cy::Vec3{1, 0, 0})).has_value());

    cy::scene::PropagationStats moved;
    CY_REQUIRE(fixture.tree.propagate(cy::scene::PropagationPhase::Simulation, &moved).has_value());
    // Its subtree is itself plus the seven links below it, and nothing else is recomputed. The walk
    // visits more than it recomputes — the root, all eight branches because the root descends to
    // its children, and the one link above the moved node — and stops at each of the seven quiet
    // branches without entering it. That is the shape the requirement asks for: recomputation is
    // the subtree, and the visit is `depth + subtree` plus the siblings met on the way.
    CY_CHECK_EQ(moved.transforms_recomputed, 8U);
    CY_CHECK_EQ(moved.nodes_visited, 18U);
    CY_CHECK_EQ(moved.subtrees_skipped, 7U);
    CY_CHECK_LT(moved.nodes_visited, total);
    CY_CHECK(cy::scene::coherent(fixture.tree));
}

CY_TEST_CASE("writing a world transform derives the local one and keeps it authoritative") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node parent = make_child(fixture.tree, fixture.tree.root(), "Parent");
    cy::scene::Node child = make_child(fixture.tree, parent, "Child");
    CY_REQUIRE(parent.set_local_transform(cy::Transform::from_translation(cy::Vec3{10, 0, 0}))
                   .has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());

    const cy::Transform wanted = cy::Transform::from_translation(cy::Vec3{12.0F, 3.0F, 0.0F});
    CY_REQUIRE(child.set_world_transform(wanted).has_value());

    // The local value is what was written; the world value is still the propagation's to produce.
    CY_CHECK(near_vec(child.local_transform().translation, cy::Vec3{2.0F, 3.0F, 0.0F}));
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(near_vec(child.world_transform().translation, wanted.translation));
}

CY_TEST_CASE("a world transform written below a stretched and turned parent is the one it gets") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node parent = make_child(fixture.tree, fixture.tree.root(), "Parent");
    cy::scene::Node child = make_child(fixture.tree, parent, "Child");
    const cy::Quat turned = cy::Quat::from_axis_angle(cy::kAxisUp, 0.6F);
    CY_REQUIRE(parent.set_local_transform({turned, cy::Vec3{10, 1, -2}, cy::Vec3{4, 1, 0.5F}})
                   .has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());

    const cy::Transform wanted{cy::Quat::from_axis_angle(cy::kAxisRight, 0.4F),
                               cy::Vec3{12.0F, 3.0F, 5.0F}, cy::Vec3{1, 2, 3}};
    CY_REQUIRE(child.set_world_transform(wanted).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(cy::nearly_equal(child.world_transform(), wanted, 1.0e-4F));

    // And taken from one such parent to another it stays where it is.
    cy::scene::Node other = make_child(fixture.tree, fixture.tree.root(), "Other");
    CY_REQUIRE(
        other.set_local_transform({turned, cy::Vec3{-3, 0, 0}, cy::Vec3{1, 3, 2}}).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_REQUIRE(child.set_parent(other, cy::scene::Reparent::KeepWorld).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(cy::nearly_equal(child.world_transform(), wanted, 1.0e-4F));
}

CY_TEST_CASE("reparenting with keep-world recomputes the local transform") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node first = make_child(fixture.tree, fixture.tree.root(), "First");
    cy::scene::Node second = make_child(fixture.tree, fixture.tree.root(), "Second");
    cy::scene::Node child = make_child(fixture.tree, first, "Child");

    CY_REQUIRE(
        first.set_local_transform(cy::Transform::from_translation(cy::Vec3{10, 0, 0})).has_value());
    CY_REQUIRE(second.set_local_transform(cy::Transform::from_translation(cy::Vec3{0, 20, 0}))
                   .has_value());
    CY_REQUIRE(
        child.set_local_transform(cy::Transform::from_translation(cy::Vec3{1, 1, 1})).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    const cy::Vec3 before = child.world_transform().translation;

    CY_REQUIRE(child.set_parent(second, cy::scene::Reparent::KeepWorld).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(near_vec(child.world_transform().translation, before));
    CY_CHECK(near_vec(child.local_transform().translation, cy::Vec3{11.0F, -19.0F, 1.0F}));

    // The default keeps the local value, so the node moves with its new parent's frame.
    cy::scene::Node other = make_child(fixture.tree, first, "Other");
    CY_REQUIRE(
        other.set_local_transform(cy::Transform::from_translation(cy::Vec3{1, 0, 0})).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_REQUIRE(other.set_parent(second).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(near_vec(other.world_transform().translation, cy::Vec3{1.0F, 20.0F, 0.0F}));
}

CY_TEST_CASE("the interpolated transform is presentation state, and the firewall says so") {
    // Task 1.3. `Classified<>` was correct at M2 and adopted by nothing, so the determinism
    // firewall guarded zero fields. `InterpolatedTransform` is the first component to adopt it, and
    // these are the properties that make the adoption worth having rather than decorative.
    //
    // WHAT CANNOT BE WRITTEN HERE IS THE POINT, and it cannot be written as a test: a crossing the
    // firewall forbids does not compile, so an authoritative read of these fields is not an
    // assertion that fails but an expression that does not exist. src/core/determinism/'s
    // test_classification.cpp holds that proof against the wrapper itself. What is asserted here is
    // that this component really carries it, and that the layout the ECS depends on survived.
    static_assert(cy::scene::InterpolatedTransform{}.previous.kClass ==
                      cy::determinism::SimulationClass::Presentation,
                  "the previous world transform is presentation state: it exists so a renderer can "
                  "blend between two ticks");
    static_assert(cy::scene::InterpolatedTransform{}.teleport.kClass ==
                  cy::determinism::SimulationClass::Presentation);
    static_assert(
        !cy::determinism::participation_of(cy::determinism::SimulationClass::Presentation).hashed,
        "presentation state is not part of the state hash, which is what stops a render "
        "blend from being reported as a divergence");

    // Layout, because the ECS computes a chunk's column width from `sizeof` and refuses a component
    // that is not trivially relocatable. A wrapper that broke either would be found here rather
    // than as a failed registration in whichever suite happened to run first.
    static_assert(sizeof(cy::scene::InterpolatedTransform) ==
                  sizeof(cy::Transform) + alignof(cy::Transform));
    static_assert(std::is_trivially_copyable_v<cy::scene::InterpolatedTransform>);

    // And the value really is reachable through the witness, rather than the wrapper merely
    // compiling: a component that stored nothing would satisfy every assertion above.
    constexpr cy::determinism::PresentationContext kPresentation;
    cy::scene::InterpolatedTransform held;
    held.teleport.write(cy::determinism::AuthoritativeContext{}, true);
    CY_CHECK(held.teleport.read(kPresentation));
    CY_CHECK_FALSE(held.previous.read(kPresentation).translation.x != 0.0F);
}

CY_TEST_CASE(
    "interpolation blends the previous and current world transforms, and teleport does not") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node node = make_child(fixture.tree, fixture.tree.root(), "Mover");
    CY_REQUIRE(node.set_interpolated(true).has_value());
    CY_CHECK(node.interpolated());

    CY_REQUIRE(
        node.set_local_transform(cy::Transform::from_translation(cy::Vec3{0, 0, 0})).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_REQUIRE(
        node.set_local_transform(cy::Transform::from_translation(cy::Vec3{10, 0, 0})).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());

    // Halfway between the previous tick's placement and this one.
    CY_CHECK(near_vec(node.render_transform(0.5F).translation, cy::Vec3{5.0F, 0.0F, 0.0F}));
    CY_CHECK(near_vec(node.render_transform(1.0F).translation, cy::Vec3{10.0F, 0.0F, 0.0F}));

    // A teleport suppresses the blend for that frame: the history collapses onto the new placement.
    CY_REQUIRE(
        node.set_local_transform(cy::Transform::from_translation(cy::Vec3{100, 0, 0})).has_value());
    CY_REQUIRE(node.teleport().has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(near_vec(node.render_transform(0.5F).translation, cy::Vec3{100.0F, 0.0F, 0.0F}));

    // And the next tick blends normally again, from the teleported placement.
    CY_REQUIRE(
        node.set_local_transform(cy::Transform::from_translation(cy::Vec3{110, 0, 0})).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK(near_vec(node.render_transform(0.5F).translation, cy::Vec3{105.0F, 0.0F, 0.0F}));

    // A node that never opted in renders at its world transform, with no history column at all.
    cy::scene::Node plain = make_child(fixture.tree, fixture.tree.root(), "Plain");
    CY_REQUIRE(
        plain.set_local_transform(cy::Transform::from_translation(cy::Vec3{4, 0, 0})).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_CHECK_FALSE(plain.interpolated());
    CY_CHECK(near_vec(plain.render_transform(0.25F).translation, cy::Vec3{4.0F, 0.0F, 0.0F}));
}

CY_TEST_CASE("the render phase leaves the interpolation history alone") {
    Fixture fixture;
    CY_REQUIRE(fixture.start());
    cy::scene::Node node = make_child(fixture.tree, fixture.tree.root(), "Mover");
    CY_REQUIRE(node.set_interpolated(true).has_value());
    CY_REQUIRE(fixture.tree.propagate().has_value());
    CY_REQUIRE(
        node.set_local_transform(cy::Transform::from_translation(cy::Vec3{10, 0, 0})).has_value());
    CY_REQUIRE(fixture.tree.propagate(cy::scene::PropagationPhase::Simulation).has_value());

    // Two render-phase propagations between ticks must not roll the history forward, or the blend
    // would collapse the moment a frame ran twice between simulation steps.
    CY_REQUIRE(fixture.tree.propagate(cy::scene::PropagationPhase::Render).has_value());
    CY_REQUIRE(fixture.tree.propagate(cy::scene::PropagationPhase::Render).has_value());
    CY_CHECK(near_vec(node.render_transform(0.5F).translation, cy::Vec3{5.0F, 0.0F, 0.0F}));
}
