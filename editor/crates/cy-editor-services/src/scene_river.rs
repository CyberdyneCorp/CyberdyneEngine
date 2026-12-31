// SPDX-License-Identifier: MIT
//! The rivers of a world: created as its lakes are, and their beds cut into the terrain.
//!
//! `River` is any number of them, each a line of points ([`RiverLine`]). The viewport's river tool
//! writes the same field that the commands here and `scene.set-field` do.

use cy_editor_commands::{Command, EffectClass, Metadata, Outcome, ParameterSpec, Registry};
use cy_editor_core::brush::{Brush, Sample, Stroke};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_viewport::gizmo::TransformBinding;

use crate::lightmap_description::{world, world_position};
use crate::river_line::RiverLine;
use crate::scene_actors::{active, add_fields, place, select_created};
use crate::terrain::{
    Bindings, NewModifier, TerrainStack, add_modifier, count_children_with, node_argument,
    required_text,
};
use crate::terrain_surface::level_inverse;

/// The component of a river.
pub const RIVER: &str = "River";
/// Its field that lists the points.
pub const POINTS: &str = "points";
/// The line of a river that is created without one.
const FIRST_LINE: &str = "0 0.6 0 6 1 1.2; 0 0.4 20 6 1 1.2; 0 0.2 40 6 1 1.2";
/// As far as one stroke of the lower brush at its strongest goes down, in metres:
/// `terrain::kBrushReliefMetres`.
const STROKE_METRES: f32 = 4.0;
/// The strokes that a bed is cut with at most.
const MOST_STROKES: usize = 8;
/// A bed is so much wider than its water, for the banks to stand above it.
const BANKS: f32 = 1.3;

/// Register the rivers' commands.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_river())?;
    registry.register(carve_river())
}

/// A river of the document, with its line in the world.
#[derive(Clone, PartialEq, Debug)]
pub struct AuthoredRiver {
    /// Its object.
    pub node: NodeId,
    /// Its points, in the world.
    pub line: RiverLine,
    /// Where its object is, which its stored points are from.
    origin: [f32; 3],
}

impl AuthoredRiver {
    /// The `points` that its object has for a line in the world.
    #[must_use]
    pub fn stored(&self, line: &RiverLine) -> String {
        moved(line, self.origin, -1.0).text()
    }
}

/// The river that `node` is, if it has a line.
#[must_use]
pub fn river(document: &Document, node: NodeId) -> Option<AuthoredRiver> {
    let component = document.schema().type_named(RIVER)?;
    let field = component.field_named(POINTS)?.id;
    let Value::Text(text) = document.content().field(node, component.id, field)? else {
        return None;
    };
    let line = RiverLine::parse(text).ok()?;
    let origin = world_position(document, node);
    Some(AuthoredRiver {
        node,
        line: moved(&line, origin, 1.0),
        origin,
    })
}

/// Every river of the document that has a line, in its order.
#[must_use]
pub fn rivers(document: &Document) -> Vec<AuthoredRiver> {
    let nodes = document.content().nodes();
    nodes.filter_map(|node| river(document, node)).collect()
}

fn moved(line: &RiverLine, by: [f32; 3], times: f32) -> RiverLine {
    let points = line.points().iter().map(|point| {
        let mut point = *point;
        for (metres, by) in point.at.iter_mut().zip(by) {
            *metres += by * times;
        }
        point
    });
    RiverLine::new(points.collect())
}

fn create_river() -> Command {
    let metadata = Metadata::new(
        "scene.create-river",
        "Create River",
        "Scene",
        "Creates a river, one of any number, along a line of points from its head down. Water runs \
         along it, faster where it is steep or narrow and white where it is fast, and it ends in the \
         lake or the ocean it comes to. A point's y is the water's level there: put it above the \
         ground, or cut the ground with terrain.river.carve.",
        EffectClass::ReversibleMutation,
    )
    .with(ParameterSpec::optional(
        POINTS,
        ValueKind::Text,
        "Its points as \"x y z width depth speed; ...\", in metres and metres a second. A straight \
         stream from the origin when omitted.",
        Value::Text(FIRST_LINE.into()),
    ));
    Command::new(metadata, |context, arguments| {
        let line = RiverLine::parse(arguments.text(POINTS).unwrap_or(FIRST_LINE))?;
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = document.with_transaction("Create River", actor, |document| {
            let node = document.create_node(None)?;
            document.set_name(node, "River")?;
            place(document, node, [0.0; 3], [0.0, 0.0, 0.0, 1.0])?;
            add_fields(
                document,
                node,
                RIVER,
                &[
                    ("enabled", Value::Bool(true)),
                    (POINTS, Value::Text(line.text())),
                    ("clarity_metres", Value::Float(5.0)),
                    ("silt", Value::Float(0.3)),
                    ("ripples", Value::Float(1.0)),
                    ("foam", Value::Float(0.8)),
                    ("caustic_strength", Value::Float(1.0)),
                ],
            )?;
            Ok(node)
        })?;
        Ok(select_created(context, node, "Created River"))
    })
}

fn carve_river() -> Command {
    let metadata = Metadata::new(
        "terrain.river.carve",
        "Carve River Bed",
        "Terrain",
        "Lowers the ground under a river by its depth, as strokes of the lower brush in one undo \
         step. A river laid on the ground lies in its bed after it. Carving twice cuts twice.",
        EffectClass::ReversibleMutation,
    )
    .with(required_text(
        "terrain",
        "Stable identity of the terrain root.",
    ))
    .with(required_text("river", "Stable identity of the river."))
    .with(ParameterSpec::optional(
        "deeper",
        ValueKind::Float,
        "How many times its depth to go down, 0.1 to 10.",
        Value::Float(1.0),
    ));
    Command::new(metadata, |context, arguments| {
        let terrain = node_argument(arguments, "terrain")?;
        let node = node_argument(arguments, "river")?;
        let deeper = match arguments.get("deeper") {
            Some(Value::Float(times)) => *times,
            _ => 1.0,
        };
        if !(0.1..=10.0).contains(&deeper) {
            return Err(Problem::new(
                "carve a river's bed",
                "`deeper` is not 0.1 to 10",
            ));
        }
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let line = river(document, node)
            .ok_or_else(|| Problem::not_found("a river with that identity"))?
            .line;
        let strokes = bed(document, terrain, &line, deeper)?;
        let bindings = Bindings::declare(document.schema_mut());
        let count = strokes.len();
        document.with_transaction("Carve River Bed", actor, |document| {
            for stroke in strokes {
                let order = count_children_with(document, terrain, bindings.modifier.component);
                let modifier = NewModifier {
                    kind: "lower",
                    name: "River bed".into(),
                    layer: None,
                    brush: stroke.brush,
                    stroke: stroke.encode(),
                    extra: Vec::new(),
                };
                add_modifier(document, bindings, terrain, order, modifier)?;
            }
            Ok(())
        })?;
        Ok(Outcome::new("Carved the river's bed").with(
            "strokes",
            Value::Int(i64::try_from(count).unwrap_or(i64::MAX)),
        ))
    })
}

/// The strokes that lower the ground under a river by its depth.
fn bed(document: &Document, terrain: NodeId, line: &RiverLine, deeper: f32) -> Result<Vec<Stroke>> {
    let refuse = |why: &str| Problem::new("carve a river's bed", why.to_string());
    let stack = TerrainStack::read(document, terrain)
        .ok_or_else(|| Problem::not_found("a terrain with that identity"))?;
    let extent = stack.size.extent;
    let binding = TransformBinding::of_schema(document.schema());
    let into = level_inverse(&world(document, binding, terrain))
        .ok_or_else(|| refuse("the terrain is scaled flat"))?;
    let mut under = Vec::new();
    let mut width = 0.0;
    for on in line.curve() {
        let [x, z] = into(on.at).map(|metres| metres / extent);
        if !(0.0..=1.0).contains(&x) || !(0.0..=1.0).contains(&z) {
            continue;
        }
        under.push((x, z, on.depth * deeper));
        width += on.width;
    }
    if under.is_empty() {
        return Err(refuse("the river does not cross the terrain"));
    }
    #[expect(clippy::cast_precision_loss, reason = "at most a few thousand places")]
    let radius = (width / under.len() as f32 * 0.5 * BANKS).max(0.1);
    let deepest = under
        .iter()
        .fold(0.0_f32, |most, (_, _, depth)| most.max(*depth));
    let mut strokes = Vec::new();
    let mut left = deepest;
    while left > 0.0 && strokes.len() < MOST_STROKES {
        let cut = left.min(STROKE_METRES);
        let samples = dabs(&under, radius / extent)
            .map(|(x, z, depth)| Sample::new(x, z, depth / deepest))
            .collect::<Result<Vec<_>>>()?;
        strokes.push(Stroke {
            brush: Brush {
                radius,
                strength: cut / STROKE_METRES,
                falloff: 0.75,
                spacing: Brush::default().spacing,
            },
            samples,
        });
        left -= cut;
    }
    Ok(strokes)
}

/// The places between those of the curve too, a third of the brush apart: a bed has no steps.
fn dabs(under: &[(f32, f32, f32)], radius: f32) -> impl Iterator<Item = (f32, f32, f32)> {
    let mut dabs = vec![under[0]];
    for pair in under.windows(2) {
        let (from, to) = (pair[0], pair[1]);
        let apart = (to.0 - from.0).hypot(to.1 - from.1);
        #[expect(
            clippy::cast_possible_truncation,
            clippy::cast_sign_loss,
            reason = "clamped to a few"
        )]
        let steps = (apart / (radius / 3.0)).ceil().clamp(1.0, 64.0) as u16;
        for step in 1..=steps {
            let share = f32::from(step) / f32::from(steps);
            dabs.push((
                from.0 + (to.0 - from.0) * share,
                from.1 + (to.1 - from.1) * share,
                from.2 + (to.2 - from.2) * share,
            ));
        }
    }
    dabs.into_iter()
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};

    use super::*;
    use crate::editor::Editor;

    const LINE: &str = "10 5 20 4 1 1; 60 4 20 6 6 1";

    fn session() -> (Editor, Registry) {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        editor.open_document("worlds/river.cyworld").unwrap();
        (editor, registry)
    }

    fn run(
        (editor, registry): &mut (Editor, Registry),
        name: &str,
        arguments: &[(&str, Value)],
    ) -> Result<Outcome> {
        let arguments = arguments
            .iter()
            .fold(Arguments::new(), |all, (name, value)| {
                all.with(*name, value.clone())
            });
        editor.invoke(registry, name, &Scope::unrestricted(), &arguments)
    }

    fn document(session: &(Editor, Registry)) -> &Document {
        let id = session.0.workspace.active().unwrap();
        session.0.documents.get(id).unwrap()
    }

    fn text(value: &str) -> Value {
        Value::Text(value.into())
    }

    #[test]
    fn a_river_has_its_line_where_its_object_is_and_undo_takes_it_away() {
        let mut session = session();
        run(&mut session, "scene.create-river", &[(POINTS, text(LINE))]).unwrap();
        let node = session.0.selection.get().nodes().next().unwrap();
        let line = RiverLine::parse(LINE).unwrap();
        let made = rivers(document(&session));
        assert_eq!((made.len(), made[0].node, &made[0].line), (1, node, &line));

        let entity = text(&node.to_string());
        let place = [
            ("entity", entity),
            ("component", text("Transform")),
            ("field", text("translation")),
            ("value", text("0 2 100")),
        ];
        run(&mut session, "scene.set-field", &place).unwrap();
        let moved = river(document(&session), node).unwrap();
        let below = RiverLine::parse("10 7 120 4 1 1; 60 6 120 6 6 1").unwrap();
        assert_eq!(moved.line, below);
        assert_eq!(moved.stored(&moved.line), LINE);

        for _ in 0..2 {
            run(&mut session, "edit.undo", &[]).unwrap();
        }
        assert_eq!(document(&session).content().node_count(), 0);
    }

    #[test]
    fn a_line_that_is_no_river_is_refused_and_leaves_the_world_alone() {
        let mut session = session();
        for bad in ["-", "1 2 3 4 1 1", "1 2 3; 4 5 6"] {
            run(&mut session, "scene.create-river", &[(POINTS, text(bad))]).unwrap_err();
        }
        assert_eq!(document(&session).content().node_count(), 0);
    }

    #[test]
    fn a_bed_is_as_deep_as_the_river_along_all_of_it_and_is_one_undo_step() {
        let mut session = session();
        let made = run(
            &mut session,
            "terrain.create",
            &[("extent", Value::Float(100.0))],
        )
        .unwrap();
        let terrain = made.values["terrain"].clone();
        run(&mut session, "scene.create-river", &[(POINTS, text(LINE))]).unwrap();
        let node = session.0.selection.get().nodes().next().unwrap();
        let before = document(&session).content().node_count();
        let carve = [
            ("terrain", terrain.clone()),
            ("river", text(&node.to_string())),
        ];
        run(&mut session, "terrain.river.carve", &carve).unwrap();

        let root = session.0.edited_terrain().unwrap();
        let stack = TerrainStack::read(document(&session), root).unwrap();
        // Six metres are more than one stroke goes down.
        assert_eq!(stack.modifiers.len(), 2);
        let mut cut = [0.0_f32; 2];
        for modifier in &stack.modifiers {
            assert_eq!(modifier.kind, "lower");
            let stroke = Stroke::decode(&modifier.stroke).unwrap();
            let (first, last) = (stroke.samples[0], *stroke.samples.last().unwrap());
            assert!((first.x - 0.1).abs() < 1e-5 && (first.y - 0.2).abs() < 1e-5);
            assert!((last.x - 0.6).abs() < 1e-5);
            for (metres, end) in cut.iter_mut().zip([first, last]) {
                *metres += STROKE_METRES * stroke.brush.strength * end.pressure;
            }
            for pair in stroke.samples.windows(2) {
                let apart = (pair[1].x - pair[0].x).hypot(pair[1].y - pair[0].y) * 100.0;
                assert!(
                    apart <= stroke.brush.radius * 0.34,
                    "{apart} m between two dabs"
                );
            }
        }
        assert!(
            (cut[0] - 1.0).abs() < 1e-4 && (cut[1] - 6.0).abs() < 1e-4,
            "{cut:?}"
        );
        run(&mut session, "edit.undo", &[]).unwrap();
        assert_eq!(document(&session).content().node_count(), before);
    }

    #[test]
    fn a_river_beside_the_terrain_has_no_bed_in_it() {
        let mut session = session();
        let made = run(
            &mut session,
            "terrain.create",
            &[("extent", Value::Float(100.0))],
        )
        .unwrap();
        let away = "200 5 20 4 1 1; 260 4 20 6 1 1";
        run(&mut session, "scene.create-river", &[(POINTS, text(away))]).unwrap();
        let node = session.0.selection.get().nodes().next().unwrap();
        let carve = [
            ("terrain", made.values["terrain"].clone()),
            ("river", text(&node.to_string())),
        ];
        run(&mut session, "terrain.river.carve", &carve).unwrap_err();
    }
}
