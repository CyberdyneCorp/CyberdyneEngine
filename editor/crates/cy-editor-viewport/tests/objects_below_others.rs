// SPDX-License-Identifier: MIT
//! Dragging an object that is below another.
//!
//! A document stores an object under its parent, and the gizmo, the ray and the snapping grid are the
//! world's. So an object below a parent has to end up where one with no parent would, dragged the same
//! way from the same place: most of these drag that twin beside it.

use cy_editor_core::Actor;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_viewport::gizmo::{
    Drag, DragInput, DragRequest, GizmoMode, GizmoRegistry, GizmoSpace, Handle, Pivot, Transform3,
    TransformBinding,
};
use cy_editor_viewport::interaction::{Context, Event, Interaction};
use cy_editor_viewport::layout::{GizmoLayout, HandleSpot};
use cy_editor_viewport::math::{Quat, Vec3};
use cy_editor_viewport::navigation::{Button, Modifiers};
use cy_editor_viewport::snapping::{SnapModes, SnapSettings};
use cy_editor_viewport::state::ViewState;
use cy_editor_viewport::transport::{FrameImage, PresentedFrame, TransportKind};
use cy_editor_viewport::viewport::{Viewport, ViewportId};

const NEAR: f32 = 2.0e-4;

struct Scene {
    document: Document,
    binding: TransformBinding,
    registry: GizmoRegistry,
    view: ViewState,
}

/// One drag, from the middle of the view to `to`.
#[derive(Clone, Copy)]
struct Pull {
    manipulator: &'static str,
    handle: Handle,
    space: GizmoSpace,
    pivot: Pivot,
    to: (f32, f32),
    duplicate: bool,
    snap: bool,
}

const FROM: (f32, f32) = (1010.0, 500.0);
const TO: (f32, f32) = (1190.0, 390.0);

impl Pull {
    const fn of(manipulator: &'static str, handle: Handle, space: GizmoSpace) -> Self {
        Self {
            manipulator,
            handle,
            space,
            pivot: Pivot::Pivot,
            to: TO,
            duplicate: false,
            snap: false,
        }
    }
}

fn at(x: f32, y: f32, z: f32) -> Vec3 {
    Vec3::new(x, y, z)
}

fn about(axis: Vec3, radians: f32) -> Quat {
    Quat::from_axis_angle(axis, radians)
}

fn transform(translation: Vec3, rotation: Quat, scale: Vec3) -> Transform3 {
    Transform3 {
        translation,
        rotation,
        scale,
    }
}

/// The parents put on one after another, as the engine's scene tree does. Written out here so that the
/// editor's own composition is not checked against itself.
fn carried(outer: Transform3, inner: Transform3) -> Transform3 {
    transform(
        outer.translation
            + outer
                .rotation
                .rotate(outer.scale.component_mul(inner.translation)),
        outer.rotation.after(inner.rotation),
        outer.scale.component_mul(inner.scale),
    )
}

fn same_turn(a: Quat, b: Quat) -> bool {
    let dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    (1.0 - dot.abs()) < 1.0e-5
}

#[track_caller]
fn assert_stands(got: Transform3, want: Transform3, what: &str) {
    assert!(
        got.translation.nearly_equals(want.translation, NEAR)
            && got.scale.nearly_equals(want.scale, NEAR)
            && same_turn(got.rotation, want.rotation),
        "{what}: {got:?} is not {want:?}"
    );
}

impl Scene {
    fn new() -> Self {
        let mut document = Document::new("worlds/nested.cyworld");
        let schema = document.schema_mut();
        let component = schema.declare_type("Transform", false);
        for (name, kind) in [
            ("translation", ValueKind::Vec3),
            ("rotation", ValueKind::Quat),
            ("scale", ValueKind::Vec3),
        ] {
            schema.declare_field(component, name, kind, "").unwrap();
        }
        let binding = TransformBinding::of_schema(document.schema()).unwrap();
        let mut view = ViewState::new();
        view.camera.position = at(12.0, 14.0, 18.0);
        view.camera.rotation = about(Vec3::Y, 0.588).after(about(Vec3::X, -0.575));
        Self {
            document,
            binding,
            registry: GizmoRegistry::with_builtins(),
            view,
        }
    }

    fn place(&mut self, parent: Option<NodeId>, own: Transform3) -> NodeId {
        let binding = self.binding;
        self.document
            .with_transaction("Place", Actor::human("designer"), |document| {
                let node = document.create_node(parent)?;
                document.add_component(
                    node,
                    binding.component,
                    vec![
                        (binding.translation, Value::Vec3(own.translation.to_array())),
                        (binding.rotation, Value::Quat(own.rotation.to_array())),
                        (binding.scale, Value::Vec3(own.scale.to_array())),
                    ],
                )?;
                Ok(node)
            })
            .unwrap()
    }

    /// An object that nothing says the place of.
    fn container(&mut self, parent: Option<NodeId>) -> NodeId {
        self.document
            .with_transaction("Place", Actor::human("designer"), |document| {
                document.create_node(parent)
            })
            .unwrap()
    }

    fn own(&self, node: NodeId) -> Option<Transform3> {
        let field = |field| {
            self.document
                .content()
                .field(node, self.binding.component, field)
        };
        let Some(Value::Vec3(translation)) = field(self.binding.translation) else {
            return None;
        };
        let Some(Value::Quat(rotation)) = field(self.binding.rotation) else {
            return None;
        };
        let Some(Value::Vec3(scale)) = field(self.binding.scale) else {
            return None;
        };
        Some(transform(
            Vec3::from_array(*translation),
            Quat::from_array(*rotation),
            Vec3::from_array(*scale),
        ))
    }

    fn stands(&self, node: NodeId) -> Transform3 {
        let own = self.own(node).unwrap_or_default();
        match self.document.content().node(node).unwrap().parent {
            Some(parent) => carried(self.stands(parent), own),
            None => own,
        }
    }

    fn bits(&self, node: NodeId) -> Vec<u32> {
        let own = self.own(node).unwrap();
        own.translation
            .to_array()
            .into_iter()
            .chain(own.rotation.to_array())
            .chain(own.scale.to_array())
            .map(f32::to_bits)
            .collect()
    }

    fn pull(&mut self, nodes: &[NodeId], pull: Pull) -> Drag {
        let snap = SnapSettings {
            modes: SnapModes {
                grid: pull.snap,
                angle: pull.snap,
                scale: pull.snap,
                vertex: false,
                surface: false,
            },
            ..SnapSettings::default()
        };
        let mut drag = Drag::begin(
            &self.registry,
            &mut self.document,
            &DragRequest {
                manipulator: pull.manipulator,
                handle: pull.handle,
                space: pull.space,
                pivot: pull.pivot,
                nodes,
                binding: self.binding,
                view: &self.view,
                pixel: FROM,
                actor: Actor::human("designer"),
                duplicate: pull.duplicate,
                bounds: None,
            },
        )
        .unwrap();
        for step in 1_u8..=8 {
            let along = f32::from(step) / 8.0;
            drag.update(
                &self.registry,
                &mut self.document,
                &self.view,
                (
                    FROM.0 + (pull.to.0 - FROM.0) * along,
                    FROM.1 + (pull.to.1 - FROM.1) * along,
                ),
                &snap,
                DragInput::NONE,
            )
            .unwrap();
        }
        drag.commit(&mut self.document).unwrap();
        drag
    }
}

fn parents() -> [(&'static str, Transform3); 3] {
    let one = at(1.0, 1.0, 1.0);
    [
        (
            "turned",
            transform(at(3.0, -1.0, 2.0), about(Vec3::Y, 1.570_796_4), one),
        ),
        (
            "turned and scaled",
            transform(
                at(-2.0, 1.0, 0.0),
                about(at(1.0, 2.0, 0.5), 1.1),
                at(2.0, 2.0, 2.0),
            ),
        ),
        (
            "turned and stretched",
            transform(
                at(1.0, 0.0, -1.0),
                about(at(0.3, 1.0, -0.4), 0.8),
                at(3.0, 0.5, 1.5),
            ),
        ),
    ]
}

fn child() -> Transform3 {
    transform(
        at(0.4, 0.6, -0.3),
        about(at(1.0, 0.2, 0.1), 0.5),
        at(1.0, 2.0, 0.5),
    )
}

#[test]
fn an_object_below_another_is_dragged_as_one_with_no_parent_is() {
    let handles: [(&str, &[Handle]); 3] = [
        (
            "translate",
            &[
                Handle::AxisX,
                Handle::AxisY,
                Handle::AxisZ,
                Handle::PlaneXY,
                Handle::PlaneYZ,
                Handle::PlaneZX,
                Handle::Screen,
            ],
        ),
        (
            "rotate",
            &[
                Handle::RingX,
                Handle::RingY,
                Handle::RingZ,
                Handle::ScreenRing,
            ],
        ),
        (
            "scale",
            &[Handle::BoxX, Handle::BoxY, Handle::BoxZ, Handle::Uniform],
        ),
    ];
    let (mut drags, mut dragged) = (0, 0);
    for (kind, parent) in parents() {
        for (manipulator, handles) in handles {
            for &handle in handles {
                for space in [GizmoSpace::World, GizmoSpace::Local, GizmoSpace::View] {
                    let mut scene = Scene::new();
                    let holder = scene.place(None, parent);
                    let nested = scene.place(Some(holder), child());
                    let start = scene.stands(nested);
                    let twin = scene.place(None, start);
                    let entries = scene.document.history().entries().len();

                    let pull = Pull::of(manipulator, handle, space);
                    scene.pull(&[twin], pull);
                    scene.pull(&[nested], pull);

                    let what = format!("{kind}, {manipulator} by {handle:?} in {space:?}");
                    let moved = scene.stands(nested);
                    assert_stands(moved, scene.stands(twin), &what);
                    // Nothing is dragged in a plane seen edge on, which some of these are.
                    let one_a_drag = if moved == start { 0 } else { 2 };
                    assert_eq!(
                        scene.document.history().entries().len(),
                        entries + one_a_drag,
                        "{what}: one entry a drag"
                    );
                    drags += 1;
                    dragged += one_a_drag / 2;
                    assert_eq!(scene.own(holder), Some(parent));
                }
            }
        }
    }
    assert!(dragged * 10 > drags * 8, "{dragged} of {drags} moved");
}

#[test]
fn an_arrow_moves_an_object_below_another_along_itself_and_with_the_pointer() {
    // Against the ray rather than against another drag: where the pointer is nearest the arrow's line.
    for (kind, parent) in parents() {
        let mut scene = Scene::new();
        let holder = scene.place(None, parent);
        let nested = scene.place(Some(holder), child());
        let start = scene.stands(nested).translation;
        let along = |pixel: (f32, f32)| {
            scene
                .view
                .ray_through_pixel(pixel.0, pixel.1)
                .closest_parameter_on_axis(start, Vec3::X)
                .unwrap()
        };
        let by = along(TO) - along(FROM);
        scene.pull(
            &[nested],
            Pull::of("translate", Handle::AxisX, GizmoSpace::World),
        );
        let moved = scene.stands(nested).translation - start;
        assert!(
            by > 1.0 && moved.nearly_equals(at(by, 0.0, 0.0), NEAR),
            "{kind}: {moved:?} is not {by} along X"
        );
    }
}

#[test]
fn the_gizmo_stands_on_the_object_and_turns_with_what_its_space_names() {
    let (_, parent) = parents()[2];
    let mut scene = Scene::new();
    let holder = scene.place(None, parent);
    let nested = scene.place(Some(holder), child());
    let stands = scene.stands(nested);
    for (manipulator, handle, space, turned) in [
        (
            "translate",
            Handle::AxisX,
            GizmoSpace::World,
            Quat::IDENTITY,
        ),
        (
            "translate",
            Handle::AxisX,
            GizmoSpace::Local,
            stands.rotation,
        ),
        (
            "translate",
            Handle::AxisX,
            GizmoSpace::Parent,
            parent.rotation,
        ),
        // An object grows along its own axes whatever the space, so that is where its boxes are.
        ("scale", Handle::BoxX, GizmoSpace::World, stands.rotation),
    ] {
        let mut pull = Pull::of(manipulator, handle, space);
        pull.to = FROM;
        let intent = scene.pull(&[nested], pull).intent();
        assert!(intent.pivot.nearly_equals(stands.translation, NEAR));
        assert!(
            same_turn(intent.orientation, turned),
            "{manipulator} in {space:?}: {:?}",
            intent.orientation
        );
        assert_eq!(intent.mode == GizmoMode::Scale, manipulator == "scale");
    }
}

#[test]
fn a_selected_object_below_a_selected_one_moves_once() {
    let (_, parent) = parents()[1];
    for (manipulator, handle) in [
        ("translate", Handle::AxisX),
        ("rotate", Handle::RingY),
        ("scale", Handle::Uniform),
    ] {
        for between in [false, true] {
            for reversed in [false, true] {
                let mut scene = Scene::new();
                let holder = scene.place(None, parent);
                // With an object between them that is not selected, or none.
                let above = if between {
                    scene.place(Some(holder), child())
                } else {
                    holder
                };
                let nested = scene.place(Some(above), child());
                let (own, was) = (scene.bits(nested), scene.bits(holder));
                let entries = scene.document.history().entries().len();
                let nodes = if reversed {
                    [nested, holder]
                } else {
                    [holder, nested]
                };
                scene.pull(&nodes, Pull::of(manipulator, handle, GizmoSpace::World));
                let what = format!("{manipulator}, between {between}, reversed {reversed}");
                assert_ne!(scene.bits(holder), was, "{what}: the parent did not move");
                assert_eq!(scene.bits(nested), own, "{what}: the child moved on it");
                assert_eq!(scene.document.history().entries().len(), entries + 1);
                scene.document.undo().unwrap();
                assert_eq!(scene.bits(holder), was, "{what}: one undo");
            }
        }
    }
}

#[test]
fn an_object_below_a_selected_container_that_has_no_place_still_moves() {
    let mut scene = Scene::new();
    let container = scene.container(None);
    let nested = scene.place(Some(container), child());
    let start = scene.stands(nested).translation;
    scene.pull(
        &[container, nested],
        Pull::of("translate", Handle::AxisX, GizmoSpace::World),
    );
    assert!(scene.stands(nested).translation.x > start.x + 1.0);
}

#[test]
fn objects_below_different_parents_turn_about_the_middle_of_where_they_stand() {
    let mut scene = Scene::new();
    let [(_, first), (_, second), _] = parents();
    let holders = [scene.place(None, first), scene.place(None, second)];
    let nodes = holders.map(|holder| scene.place(Some(holder), child()));
    let twins = nodes.map(|node| {
        let stands = scene.stands(node);
        scene.place(None, stands)
    });
    for pivot in Pivot::ALL {
        let pull = Pull {
            pivot,
            ..Pull::of("rotate", Handle::RingZ, GizmoSpace::World)
        };
        scene.pull(&nodes, pull);
        scene.pull(&twins, pull);
        for (node, twin) in nodes.into_iter().zip(twins) {
            assert_stands(
                scene.stands(node),
                scene.stands(twin),
                &format!("about {pivot:?}"),
            );
        }
    }
}

#[test]
fn snapping_puts_an_object_below_another_on_the_worlds_grid_and_its_scale_on_the_increment() {
    let mut scene = Scene::new();
    let (_, parent) = parents()[2];
    let holder = scene.place(None, parent);
    let nested = scene.place(Some(holder), child());
    let snapped = Pull {
        snap: true,
        ..Pull::of("translate", Handle::Screen, GizmoSpace::World)
    };
    scene.pull(&[nested], snapped);
    let on = |value: f32, step: f32| ((value / step).round() * step - value).abs() < NEAR;
    let grid = SnapSettings::default();
    let stands = scene.stands(nested).translation;
    assert!(
        stands.to_array().into_iter().all(|x| on(x, grid.grid)),
        "{stands:?} is not on the grid"
    );
    // The increment is the one the Inspector's number moves by.
    let grown = Pull {
        snap: true,
        ..Pull::of("scale", Handle::Uniform, GizmoSpace::World)
    };
    scene.pull(&[nested], grown);
    let scale = scene.own(nested).unwrap().scale;
    assert!(
        scale.to_array().into_iter().all(|x| on(x, grid.scale)),
        "{scale:?} is not on the increment"
    );
}

#[test]
fn an_object_below_another_dragged_out_and_back_keeps_its_bits_and_records_nothing() {
    for (manipulator, handle) in [
        ("translate", Handle::Screen),
        ("rotate", Handle::RingY),
        ("scale", Handle::BoxX),
    ] {
        let mut scene = Scene::new();
        let (_, parent) = parents()[2];
        let holder = scene.place(None, parent);
        let nested = scene.place(Some(holder), child());
        let before = scene.bits(nested);
        let entries = scene.document.history().entries().len();
        let mut pull = Pull::of(manipulator, handle, GizmoSpace::World);
        pull.to = FROM;
        scene.pull(&[nested], pull);
        assert_eq!(scene.bits(nested), before, "{manipulator}");
        assert_eq!(scene.document.history().entries().len(), entries);
    }
}

#[test]
fn a_parent_and_its_child_are_duplicated_as_a_parent_and_its_child() {
    let mut scene = Scene::new();
    let (_, parent) = parents()[1];
    let holder = scene.place(None, parent);
    let nested = scene.place(Some(holder), child());
    let other = scene.place(Some(nested), child());
    let before = [holder, nested, other].map(|node| scene.bits(node));
    let start = scene.stands(nested).translation;
    let dragged = scene.pull(
        &[nested, holder],
        Pull {
            duplicate: true,
            ..Pull::of("translate", Handle::AxisX, GizmoSpace::World)
        },
    );
    let copies: Vec<NodeId> = dragged.starts().iter().map(|start| start.node).collect();
    let [copy, holder_copy] = copies[..] else {
        panic!("two copies, not {copies:?}");
    };
    assert_eq!(
        scene.document.content().node(copy).unwrap().parent,
        Some(holder_copy)
    );
    assert_eq!(
        [holder, nested, other].map(|node| scene.bits(node)),
        before,
        "the originals stay"
    );
    let holder_by = scene.stands(holder_copy).translation - parent.translation;
    let by = scene.stands(copy).translation - start;
    assert!(holder_by.x > 1.0 && by.nearly_equals(holder_by, NEAR));
    scene.document.undo().unwrap();
    assert!(scene.document.content().node(copy).is_none());
    assert!(scene.document.content().node(holder_copy).is_none());
}

#[test]
fn a_hand_on_the_mouse_moves_an_object_below_another_with_the_pointer() {
    // The path a person takes: a press on the handle the engine published, and a move.
    let mut scene = Scene::new();
    let (_, parent) = parents()[1];
    let holder = scene.place(None, parent);
    let nested = scene.place(Some(holder), child());
    let start = scene.stands(nested).translation;
    let mut viewport = Viewport::new(
        ViewportId::from_raw(1),
        "Perspective",
        TransportKind::LocalSurface,
    );
    viewport.state = scene.view.clone();
    viewport.snap.modes.grid = false;
    let frame = cy_editor_protocol::FrameId::from_raw(1);
    viewport.stream.accept(
        PresentedFrame::new(frame, viewport.state.clone(), FrameImage::Surface(1), 0),
        0,
    );
    let nodes = [nested];
    let mut interaction = Interaction::new();
    interaction.set_layout(Some(GizmoLayout {
        frame,
        mode: GizmoMode::Translate,
        centre: (960.0, 540.0),
        extent: 90.0,
        spots: vec![HandleSpot {
            handle: Handle::AxisY,
            x: FROM.0,
            y: FROM.1,
            radius: 8.0,
            depth: 1.0,
        }],
    }));
    let mut context = Context {
        viewport: &mut viewport,
        document: &mut scene.document,
        registry: &scene.registry,
        binding: Some(scene.binding),
        nodes: &nodes,
        actor: Actor::human("designer"),
    };
    interaction.handle(
        &mut context,
        Event::PointerDown {
            button: Button::Left,
            x: FROM.0,
            y: FROM.1,
            modifiers: Modifiers::NONE,
        },
    );
    interaction.handle(&mut context, Event::PointerMoved { x: TO.0, y: TO.1 });
    interaction.handle(
        &mut context,
        Event::PointerUp {
            button: Button::Left,
            x: TO.0,
            y: TO.1,
            modifiers: Modifiers::NONE,
        },
    );
    let along = |pixel: (f32, f32)| {
        scene
            .view
            .ray_through_pixel(pixel.0, pixel.1)
            .closest_parameter_on_axis(start, Vec3::Y)
            .unwrap()
    };
    let by = along(TO) - along(FROM);
    let moved = scene.stands(nested).translation - start;
    assert!(
        by > 0.5 && moved.nearly_equals(at(0.0, by, 0.0), NEAR),
        "{moved:?} is not {by} up"
    );
}
