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
/// The deepest bed there is, in metres: eight such strokes, one over the other.
const DEEPEST_BED: f32 = 32.0;
/// A bed that widens has a brush for each time that it is so much wider, and no more than so many.
const WIDER_BRUSH: f32 = 1.5;
const MOST_BRUSHES: f32 = 8.0;
/// The share of a brush that its falloff takes, and the dabs that a radius has.
const FALLOFF: f32 = 0.75;
const DABS: f32 = 3.0;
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
         step, each place a little wider than its water. A river laid on the ground lies in its bed \
         after it. Carving twice cuts twice. A bed of more than 32 metres is refused.",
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
    for on in line.curve() {
        let [x, z] = into(on.at).map(|metres| metres / extent);
        if (0.0..=1.0).contains(&x) && (0.0..=1.0).contains(&z) {
            under.push(Place {
                x,
                z,
                depth: on.depth * deeper,
                radius: (on.width * 0.5 * BANKS).max(0.1) / extent,
            });
        }
    }
    if under.is_empty() {
        return Err(refuse("the river does not cross the terrain"));
    }
    let deepest = under.iter().fold(0.0_f32, |most, on| most.max(on.depth));
    if deepest > DEEPEST_BED {
        return Err(refuse(&format!(
            "it would be {deepest} metres deep, and {DEEPEST_BED} are the most in one go: take a \
             smaller `deeper`, and carve again"
        )));
    }
    let widths = brushes(&under, deepest)?;
    let mut strokes = Vec::new();
    let mut left = deepest;
    while left > 0.0 {
        let cut = left.min(STROKE_METRES);
        strokes.extend(widths.iter().map(|(radius, samples)| Stroke {
            brush: Brush {
                radius: radius * extent,
                strength: cut / STROKE_METRES,
                falloff: FALLOFF,
                spacing: Brush::default().spacing,
            },
            samples: samples.clone(),
        }));
        left -= cut;
    }
    Ok(strokes)
}

/// A place in the middle of a bed, in the terrain's own zero to one.
#[derive(Clone, Copy)]
struct Place {
    x: f32,
    z: f32,
    /// In metres.
    depth: f32,
    /// How far the bed reaches to each side.
    radius: f32,
}

impl Place {
    fn from(&self, other: &Self) -> f32 {
        (self.x - other.x).hypot(self.z - other.z)
    }
}

/// The brushes that cut a bed together, each its radius and what it presses where, of `deepest`.
///
/// A stroke has one radius, so a bed that widens is cut with several, and a place between two of
/// them with both. The widest comes first, and each narrower one takes what those before it have
/// left of the depth: along the middle all of them together go down by the depth and no further.
fn brushes(under: &[Place], deepest: f32) -> Result<Vec<(f32, Vec<Sample>)>> {
    let narrowest = under
        .iter()
        .fold(f32::MAX, |least, on| least.min(on.radius));
    let widest = under.iter().fold(0.0_f32, |most, on| most.max(on.radius));
    let count = ((widest / narrowest).ln() / WIDER_BRUSH.ln())
        .ceil()
        .clamp(0.0, MOST_BRUSHES - 1.0);
    let ratio = if count > 0.0 {
        (widest / narrowest).powf(count.recip())
    } else {
        1.0
    };
    let places = close(under, narrowest / DABS);
    let mut cut = vec![0.0_f32; places.len()];
    let mut brushes = Vec::new();
    #[expect(
        clippy::cast_possible_truncation,
        clippy::cast_sign_loss,
        reason = "clamped to a few"
    )]
    for level in (0..=count as u8).rev() {
        let level = f32::from(level);
        let radius = narrowest * ratio.powf(level);
        // How many of the brushes a place is wide enough for, and what those up to this one cut.
        let wanted = |on: &Place| {
            let steps = if count > 0.0 {
                (on.radius / narrowest).ln() / ratio.ln()
            } else {
                0.0
            };
            on.depth / deepest * (steps - level + 1.0).clamp(0.0, 1.0)
        };
        let left: Vec<f32> = places
            .iter()
            .zip(&cut)
            .map(|(on, cut)| (wanted(on) - cut).clamp(0.0, 1.0))
            .collect();
        let samples = stroke(&places, &left, radius, &mut cut)?;
        if !samples.is_empty() {
            brushes.push((radius, samples));
        }
    }
    Ok(brushes)
}

/// One brush of `radius` along the river, that cuts `left` where it can. What it cuts comes on top of
/// `cut`.
fn stroke(places: &[Place], left: &[f32], radius: f32, cut: &mut [f32]) -> Result<Vec<Sample>> {
    let mut stroke = vec![0.0_f32; places.len()];
    let mut samples = Vec::new();
    for dab in spaced(places, radius / DABS) {
        // No more than leaves every place that it reaches as high as it is to be.
        let mut pressure = 1.0_f32;
        within(places, dab, radius, |index, share| {
            pressure = pressure.min(left[index] / share);
        });
        if pressure > 0.0 {
            samples.push(Sample::new(places[dab].x, places[dab].z, pressure)?);
            within(places, dab, radius, |index, share| {
                stroke[index] = stroke[index].max(share * pressure);
            });
        }
    }
    for (all, one) in cut.iter_mut().zip(stroke) {
        *all += one;
    }
    Ok(samples)
}

/// Tell `each` the places up and down the river from `dab` that it reaches, and how much of its
/// pressure is there. Not where a bend comes back to it.
fn within(places: &[Place], dab: usize, radius: f32, mut each: impl FnMut(usize, f32)) {
    let mut reach = |index: usize| {
        let share = falloff(places[dab].from(&places[index]) / radius);
        if share > 0.0 {
            each(index, share);
        }
        share > 0.0
    };
    let _ = (dab..places.len()).all(&mut reach);
    let _ = (0..dab).rev().all(&mut reach);
}

/// `terrain::brush_falloff` with this stroke's, `away` in radii.
fn falloff(away: f32) -> f32 {
    let t = ((1.0 - away) / FALLOFF).clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

/// The places between those of the curve too, `spacing` apart: a bed has no steps.
fn close(under: &[Place], spacing: f32) -> Vec<Place> {
    let mut places = vec![under[0]];
    for pair in under.windows(2) {
        let (from, to) = (pair[0], pair[1]);
        #[expect(
            clippy::cast_possible_truncation,
            clippy::cast_sign_loss,
            reason = "clamped to a few"
        )]
        let steps = (from.from(&to) / spacing).ceil().clamp(1.0, 64.0) as u16;
        for step in 1..=steps {
            let share = f32::from(step) / f32::from(steps);
            let between = |from: f32, to: f32| from + (to - from) * share;
            places.push(Place {
                x: between(from.x, to.x),
                z: between(from.z, to.z),
                depth: between(from.depth, to.depth),
                radius: between(from.radius, to.radius),
            });
        }
    }
    places
}

/// Which of `places` a stroke has, no farther apart than `spacing` where they allow it. The last of
/// them is one.
fn spaced(places: &[Place], spacing: f32) -> Vec<usize> {
    let mut kept = vec![0];
    let mut last = 0;
    for index in 1..places.len() {
        let ends = index + 1 == places.len();
        if ends || places[last].from(&places[index + 1]) > spacing {
            kept.push(index);
            last = index;
        }
    }
    kept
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

    /// A terrain of `extent` metres with the river `line`, and what carves its bed.
    fn uncarved(extent: f32, line: &str) -> ((Editor, Registry), [(&'static str, Value); 2]) {
        let mut session = session();
        let size = [("extent", Value::Float(extent))];
        let made = run(&mut session, "terrain.create", &size).unwrap();
        run(&mut session, "scene.create-river", &[(POINTS, text(line))]).unwrap();
        let node = session.0.selection.get().nodes().next().unwrap();
        let carve = [
            ("terrain", made.values["terrain"].clone()),
            ("river", text(&node.to_string())),
        ];
        (session, carve)
    }

    /// The strokes in the document's terrain.
    fn strokes(session: &(Editor, Registry)) -> Vec<Stroke> {
        let root = session.0.edited_terrain().unwrap();
        let stack = TerrainStack::read(document(session), root).unwrap();
        let lowers = stack.modifiers.iter().inspect(|modifier| {
            assert_eq!(modifier.kind, "lower");
        });
        lowers
            .map(|modifier| Stroke::decode(&modifier.stroke).unwrap())
            .collect()
    }

    /// How far `strokes` lower the ground of a terrain of `extent` metres at a place.
    fn lowered(strokes: &[Stroke], extent: f32, x: f32, z: f32) -> f32 {
        let one = |stroke: &Stroke| {
            let dabs = stroke.samples.iter().map(|dab| {
                let away = (dab.x * extent - x).hypot(dab.y * extent - z);
                falloff(away / stroke.brush.radius) * dab.pressure
            });
            STROKE_METRES * stroke.brush.strength * dabs.fold(0.0, f32::max)
        };
        strokes.iter().map(one).sum()
    }

    #[test]
    fn a_bed_is_as_deep_as_the_river_along_all_of_it_and_is_one_undo_step() {
        let (mut session, carve) = uncarved(100.0, LINE);
        let before = document(&session).content().node_count();
        run(&mut session, "terrain.river.carve", &carve).unwrap();

        // Six metres are more than one stroke goes down.
        let strokes = strokes(&session);
        for on in RiverLine::parse(LINE).unwrap().curve() {
            let cut = lowered(&strokes, 100.0, on.at[0], on.at[2]);
            // The shallower water that the last dab reaches back to is no deeper for it.
            assert!(
                (on.depth - cut).abs() < 0.15,
                "{cut} m under {} m of water",
                on.depth
            );
        }
        for stroke in &strokes {
            for pair in stroke.samples.windows(2) {
                let apart = (pair[1].x - pair[0].x).hypot(pair[1].y - pair[0].y) * 100.0;
                assert!(
                    apart <= stroke.brush.radius * 0.34,
                    "{apart} m between two dabs"
                );
            }
        }
        run(&mut session, "edit.undo", &[]).unwrap();
        assert_eq!(document(&session).content().node_count(), before);
    }

    #[test]
    fn a_bed_is_as_wide_as_its_water_where_the_river_is_narrow_and_where_it_is_wide() {
        const WIDENS: &str = "20 9 100 4 2 1; 80 8 100 4 2 1; 200 7 100 40 2 1; 280 6 100 40 2 1";
        let (mut session, carve) = uncarved(300.0, WIDENS);
        run(&mut session, "terrain.river.carve", &carve).unwrap();
        let strokes = strokes(&session);
        for on in RiverLine::parse(WIDENS).unwrap().curve() {
            let cut = |aside: f32| lowered(&strokes, 300.0, on.at[0], on.at[2] + aside);
            assert!((1.95..2.05).contains(&cut(0.0)), "{} m deep", cut(0.0));
            // There is some bed at the water's edge, and a width from its middle there is none.
            let edge = cut(on.width * 0.5);
            assert!(edge > 0.1, "{edge} m at the edge of {} m", on.width);
            assert!(edge < 1.2, "{edge} m at the edge of {} m", on.width);
            assert!(
                cut(on.width) < 0.05,
                "{} m beside {} m of river",
                cut(on.width),
                on.width
            );
        }
    }

    #[test]
    fn a_bed_that_would_be_cut_short_is_refused_with_its_depth() {
        let (mut session, carve) = uncarved(100.0, "10 5 20 4 9 1; 60 4 20 4 9 1");
        let before = document(&session).content().node_count();
        let carved = |times: f32| {
            [
                carve[0].clone(),
                carve[1].clone(),
                ("deeper", Value::Float(times)),
            ]
        };
        let refused = run(&mut session, "terrain.river.carve", &carved(4.0)).unwrap_err();
        assert!(refused.to_string().contains("36 metres"), "{refused}");
        assert_eq!(document(&session).content().node_count(), before);

        run(&mut session, "terrain.river.carve", &carved(3.5)).unwrap();
        let cut = lowered(&strokes(&session), 100.0, 30.0, 20.0);
        assert!((cut - 31.5).abs() < 0.01, "{cut} m");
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
