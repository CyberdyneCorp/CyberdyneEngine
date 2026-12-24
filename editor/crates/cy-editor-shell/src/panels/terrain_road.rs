// SPDX-License-Identifier: MIT
//! The road tool in the 3D view.
//!
//! While it is chosen, the viewport brush's press places and moves a road's points instead of
//! painting. A press takes hold of whatever is under it, and what is left when the button comes up
//! is one command, so one gesture is one undo step:
//!
//! - a point of a road: it is dragged;
//! - the line of the road being edited: a point is put in there, and dragged;
//! - another road: it becomes the one being edited;
//! - the ground: the road is carried on to there, or a new one is begun.
//!
//! `Delete` takes the chosen point out and `Escape` lets go of the road, so that the next press on
//! the ground begins another. What a press is near is decided by [`RoadLine::grip`], which has tests
//! of its own; the engine makes the road, and is shown it while it is dragged.

use cy_editor_commands::Arguments;
use cy_editor_core::ids::{DocumentId, NodeId};
use cy_editor_core::value::Value;
use cy_editor_interface::shell::Shell;
use cy_editor_services::notifications::Notification;
use cy_editor_services::terrain::{TerrainModifier, TerrainStack};
use cy_editor_services::terrain_engine::{LiveEdit, LiveRoad};
use cy_editor_services::terrain_generators::{Generator, generator};
use cy_editor_services::terrain_road::{Grip, RoadLine};
use cy_editor_services::terrain_surface::{Holes, TerrainSurface};
use cy_editor_viewport::interaction::Outcome;
use cy_editor_viewport::state::ViewState;
use cy_editor_visual::colour::Semantic;

use super::terrain_viewport::{aimed, armed, surface};
use super::{Inputs, Intent, Panels, secondary, terrain_author};
use crate::theme;

const ROAD: &str = "road";

/// What the road tool remembers between frames. The road being edited is the one whose parameters
/// the terrain panel shows.
#[derive(Default)]
pub struct RoadTool {
    /// Whether the road tool is the one chosen, rather than a brush.
    pub active: bool,
    /// The chosen point of the road being edited.
    point: Option<usize>,
    /// Where a road that has no second point yet begins.
    begun: Option<(NodeId, (f32, f32))>,
    drag: Option<RoadDrag>,
    /// The roads there were when one was added, until the added one is seen and edited.
    adding: Option<Vec<NodeId>>,
}

/// A road being moved, or drawn out for the first time.
struct RoadDrag {
    document: DocumentId,
    terrain: NodeId,
    /// The road, or `None` for one the document does not have yet.
    modifier: Option<NodeId>,
    line: RoadLine,
    held: usize,
    changed: bool,
}

/// Whether the viewport's press is the road tool's.
pub(super) fn chosen(inputs: &Inputs) -> bool {
    inputs.terrain_road.active && !inputs.terrain_author.placing
}

/// Whether a point is being dragged. Choosing a brush meanwhile does not drop it.
pub(super) fn is_dragging(inputs: &Inputs) -> bool {
    inputs.terrain_road.drag.is_some()
}

/// Whether `modifier` is the road the tool is editing.
pub(super) fn is_edited(inputs: &Inputs, modifier: &TerrainModifier) -> bool {
    inputs.terrain_road.active
        && modifier.kind == ROAD
        && inputs.terrain_author.shown() == Some(modifier.id)
}

fn road_generator() -> &'static Generator {
    generator(ROAD).expect("a road is one of the generators")
}

/// The open world's terrain and its stack.
fn edited(panels: &Panels<'_>) -> Option<(DocumentId, NodeId, TerrainStack)> {
    let document = panels.editor.workspace.active()?;
    let terrain = panels.editor.edited_terrain()?;
    let stack = TerrainStack::read(panels.editor.documents.get(document)?, terrain)?;
    Some((document, terrain, stack))
}

/// The stack's roads that can be read, the one being edited first.
fn roads(inputs: &Inputs, stack: &TerrainStack) -> Vec<(NodeId, RoadLine)> {
    let mut roads: Vec<(NodeId, RoadLine)> = stack
        .modifiers
        .iter()
        .filter(|modifier| modifier.kind == ROAD && modifier.enabled)
        .filter_map(|road| Some((road.id, RoadLine::new(road.road_points().ok()?))))
        .collect();
    roads.sort_by_key(|(id, _)| inputs.terrain_author.shown() != Some(*id));
    roads
}

/// The road being edited, when the stack still has it.
fn current(inputs: &Inputs, stack: &TerrainStack) -> Option<(NodeId, RoadLine)> {
    roads(inputs, stack)
        .into_iter()
        .next()
        .filter(|(id, _)| inputs.terrain_author.shown() == Some(*id))
}

/// Act on the pointer's outcomes and hand back every other one.
pub(super) fn take(panels: &mut Panels<'_>, outcome: Outcome) -> Option<Outcome> {
    match outcome {
        Outcome::BrushBegan { x, y } => begin(panels, x, y),
        Outcome::BrushMoved { x, y } => advance(panels, x, y),
        Outcome::BrushEnded => finish(panels),
        Outcome::BrushCancelled => abandon(panels),
        other => return Some(other),
    }
    None
}

/// Where a place on the terrain is drawn, in the viewport's pixels.
fn pixel(surface: &TerrainSurface<'_>, view: &ViewState, x: f32, z: f32) -> Option<(f32, f32)> {
    view.pixel_of(surface.ground(x * surface.extent(), z * surface.extent())?)
}

fn begin(panels: &mut Panels<'_>, x: f32, y: f32) {
    let Some((document, terrain, stack)) = edited(panels) else {
        return;
    };
    let Some(ground) = surface(panels.editor) else {
        panels.editor.notifications.post(Notification::info(
            "The engine has not evaluated this terrain yet, so there is no ground for a road.",
        ));
        return;
    };
    let hit = aimed(panels.editor, x, y, Holes::Filled).map(|(hit, _)| (hit.x, hit.z));
    let view = panels.editor.viewports.focused().interaction_view();
    let edited = panels.inputs.terrain_author.shown();
    let gripped = roads(panels.inputs, &stack)
        .into_iter()
        .find_map(|(id, line)| {
            let grip = line.grip((x, y), |x, z| pixel(&ground, view, x, z))?;
            Some((id, line, grip))
        });
    let drag = |modifier, line, held, changed| RoadDrag {
        document,
        terrain,
        modifier,
        line,
        held,
        changed,
    };
    let next = match gripped {
        Some((id, line, Grip::Point(at))) => {
            panels.inputs.terrain_author.show(id);
            Some(drag(Some(id), line, at, false))
        }
        Some((id, _, Grip::Line(_))) if edited != Some(id) => {
            // A press beside a road that is not being edited only chooses it.
            panels.inputs.terrain_author.show(id);
            panels.inputs.terrain_road.point = None;
            None
        }
        Some((id, mut line, Grip::Line(after))) => {
            let place = hit.and_then(|at| line.insert(after, at));
            place.map(|place| drag(Some(id), line, place, true))
        }
        None => match (hit, current(panels.inputs, &stack)) {
            (Some(at), Some((id, mut line))) => {
                let place = line.extend(panels.inputs.terrain_road.point, at);
                place.map(|place| drag(Some(id), line, place, true))
            }
            (Some(at), None) => {
                begin_new(panels.inputs, terrain, at).map(|line| drag(None, line, 1, true))
            }
            (None, _) => None,
        },
    };
    let tool = &mut panels.inputs.terrain_road;
    if next.is_some() {
        tool.begun = None;
    }
    if let Some(drag) = next {
        tool.point = Some(drag.held);
        tool.drag = Some(drag);
        show_live(panels);
    }
}

/// The first press of a new road marks its start, and the second makes the road.
fn begin_new(inputs: &mut Inputs, terrain: NodeId, at: (f32, f32)) -> Option<RoadLine> {
    let tool = &mut inputs.terrain_road;
    let begun = tool.begun.filter(|(on, _)| *on == terrain);
    if let Some((_, from)) = begun {
        return Some(RoadLine::new(vec![from, at]));
    }
    tool.begun = Some((terrain, at));
    None
}

fn advance(panels: &mut Panels<'_>, x: f32, y: f32) {
    if panels.inputs.terrain_road.drag.is_none() {
        return;
    }
    // Off the ground, the point waits where it last was on it.
    let Some((hit, _)) = aimed(panels.editor, x, y, Holes::Filled) else {
        return;
    };
    let Some(drag) = panels.inputs.terrain_road.drag.as_mut() else {
        return;
    };
    if drag.line.place(drag.held, (hit.x, hit.z)) {
        drag.changed = true;
        show_live(panels);
    }
}

/// Show the engine the road as it is being moved. One that is not recorded yet has no place in the
/// stack, and is drawn as a line only.
fn show_live(panels: &mut Panels<'_>) {
    let live = panels
        .inputs
        .terrain_road
        .drag
        .as_ref()
        .filter(|drag| drag.changed && drag.line.is_road())
        .and_then(|drag| {
            Some(LiveEdit::Road(LiveRoad {
                terrain: drag.terrain,
                modifier: drag.modifier?,
                points: drag.line.points().to_vec(),
            }))
        });
    panels.editor.terrain.draw(live);
}

/// Record the road as it was let go, if it was changed.
pub(super) fn finish(panels: &mut Panels<'_>) {
    let Some(drag) = panels.inputs.terrain_road.drag.take() else {
        return;
    };
    panels.editor.terrain.draw(None);
    if !drag.changed || !drag.line.is_road() {
        return;
    }
    if let Some(modifier) = drag.modifier {
        let points = drag.line.text();
        panels
            .intents
            .push(terrain_author::set(modifier, "points", points));
        return;
    }
    let known = edited(panels).map(|(_, _, stack)| {
        let ids = stack.modifiers.iter().map(|modifier| modifier.id);
        ids.collect::<Vec<_>>()
    });
    panels.inputs.terrain_road.adding = known;
    panels
        .intents
        .push(add(panels.inputs, drag.terrain, &drag.line));
}

/// The command that adds a road with the add form's numbers and the selected material layer.
fn add(inputs: &Inputs, terrain: NodeId, line: &RoadLine) -> Intent {
    let road = road_generator();
    let layer = inputs.terrain_layer;
    let mut arguments = Arguments::new()
        .with("terrain", Value::Text(terrain.to_string()))
        .with("points", Value::Text(line.text()))
        .with(
            "layer",
            Value::Text(layer.map_or_else(String::new, |layer| layer.to_string())),
        );
    for parameter in road.parameters {
        let value = inputs.terrain_author.chosen(road, parameter);
        arguments = arguments.with(parameter.name, value);
    }
    Intent::Invoke(road.command.into(), arguments)
}

fn abandon(panels: &mut Panels<'_>) {
    if panels.inputs.terrain_road.drag.take().is_some() {
        panels.inputs.terrain_road.point = None;
        panels.editor.terrain.draw(None);
    }
}

/// Follow the document: choose a road that was just added, drop a drag whose road is gone, and keep
/// frames coming while one is dragged, because the engine answers between pointer moves.
pub(super) fn keep(panels: &mut Panels<'_>, ctx: &egui::Context) {
    let tool = &panels.inputs.terrain_road;
    if tool.drag.is_none() && tool.adding.is_none() && tool.point.is_none() {
        return;
    }
    let stack = edited(panels);
    let tool = &mut panels.inputs.terrain_road;
    let roads = |stack: &TerrainStack| -> Vec<(NodeId, usize)> {
        let roads = stack.modifiers.iter().filter(|known| known.kind == ROAD);
        roads.map(|road| (road.id, road.sample_count)).collect()
    };
    let present = stack.as_ref().map(|(_, _, stack)| roads(stack));
    let present = present.unwrap_or_default();
    if let Some(known) = &tool.adding
        && let Some((added, points)) = present.iter().find(|(id, _)| !known.contains(id))
    {
        panels.inputs.terrain_author.show(*added);
        tool.point = points.checked_sub(1);
        tool.adding = None;
    }
    if let Some(drag) = &tool.drag {
        let same = stack.as_ref().is_some_and(|(document, terrain, _)| {
            (*document, *terrain) == (drag.document, drag.terrain)
        });
        let recorded = |id| present.iter().any(|(known, _)| *known == id);
        if same && drag.modifier.is_none_or(recorded) {
            ctx.request_repaint();
        } else {
            abandon(panels);
        }
        return;
    }
    // An undo may have taken the chosen point with it.
    let edited = panels.inputs.terrain_author.shown();
    let points = present.iter().find(|(id, _)| Some(*id) == edited);
    tool.point = tool
        .point
        .filter(|point| points.is_some_and(|(_, count)| point < count));
}

/// Take the chosen point out of the road.
fn remove_point(inputs: &mut Inputs, stack: &TerrainStack, intents: &mut Vec<Intent>) {
    let Some(((road, mut line), point)) = current(inputs, stack).zip(inputs.terrain_road.point)
    else {
        return;
    };
    if line.remove(point) && line.is_road() {
        inputs.terrain_problem = None;
        inputs.terrain_road.point = Some(point.min(line.points().len() - 1));
        intents.push(terrain_author::set(road, "points", line.text()));
    } else {
        inputs.terrain_problem =
            Some("A road keeps two points. Disable it in the stack to be rid of it.".into());
    }
}

fn let_go(inputs: &mut Inputs) {
    inputs.terrain_road.point = None;
    inputs.terrain_road.begun = None;
    inputs.terrain_author.show_none();
}

/// The panel's controls while the road tool is chosen.
pub(super) fn controls(
    inputs: &mut Inputs,
    shell: &Shell,
    ui: &mut egui::Ui,
    stack: &TerrainStack,
    intents: &mut Vec<Intent>,
) {
    let shown = inputs.terrain_author.shown();
    let road = stack
        .modifiers
        .iter()
        .find(|modifier| modifier.kind == ROAD && Some(modifier.id) == shown);
    if !inputs.terrain_brush.switched_on {
        ui.label(secondary(
            shell,
            "Roads are drawn in the 3D view: switch the brush on there.",
        ));
    }
    let Some(road) = road else {
        ui.label(secondary(
            shell,
            "Click the ground twice to begin a road, or click a road to edit it.",
        ));
        terrain_author::add_parameters(ui, &mut inputs.terrain_author, road_generator());
        return;
    };
    ui.label(secondary(
        shell,
        "Click the ground to carry the road on. Drag a point to move it, and the line to add one.",
    ));
    let author = &mut inputs.terrain_author;
    terrain_author::modifier_parameters(ui, author, road, &stack.layers, intents);
    ui.horizontal(|ui| {
        let chosen = inputs.terrain_road.point.is_some();
        if ui
            .add_enabled(chosen, egui::Button::new("Remove point"))
            .on_hover_text("Delete, over the viewport")
            .clicked()
        {
            remove_point(inputs, stack, intents);
        }
        if ui
            .button("New road")
            .on_hover_text("Escape, over the viewport")
            .clicked()
        {
            let_go(inputs);
        }
    });
}

/// The keys the tool takes while the pointer is over the picture and no field has the keyboard.
fn keys(panels: &mut Panels<'_>, ui: &egui::Ui, stack: &TerrainStack) {
    if panels.inputs.terrain_road.drag.is_some() || ui.ctx().egui_wants_keyboard_input() {
        return;
    }
    if ui.input(|input| input.key_pressed(egui::Key::Delete)) {
        remove_point(panels.inputs, stack, panels.intents);
    }
    if ui.input(|input| input.key_pressed(egui::Key::Escape)) {
        let_go(panels.inputs);
    }
}

/// Every road's line on the ground, with the width, falloff and points of the one being edited.
pub(super) fn draw(
    panels: &mut Panels<'_>,
    ui: &egui::Ui,
    rect: egui::Rect,
    response: &egui::Response,
) {
    let Some((_, terrain, stack)) = armed(panels).then(|| edited(panels)).flatten() else {
        return;
    };
    if response.contains_pointer() {
        keys(panels, ui, &stack);
    }
    let Some(ground) = surface(panels.editor) else {
        return;
    };
    let sketch = Sketch {
        ground: &ground,
        view: panels.editor.viewports.focused().interaction_view(),
        painter: ui.painter_at(rect),
        origin: rect.min,
        colour: theme::role(panels.shell.theme, Semantic::Selection),
    };
    let inputs = &*panels.inputs;
    let drag = inputs.terrain_road.drag.as_ref();
    let edited = inputs.terrain_author.shown();
    for (id, line) in roads(inputs, &stack) {
        if drag.is_some_and(|drag| drag.modifier == Some(id)) {
            continue;
        }
        if edited != Some(id) {
            sketch.line(&line, 0.0, 1.5, 0.55);
            continue;
        }
        sketch.edited(&line, inputs.terrain_road.point, widths(&stack, id));
    }
    if let Some(drag) = drag {
        let across = drag.modifier.map_or((0.0, 0.0), |id| widths(&stack, id));
        sketch.edited(&drag.line, Some(drag.held), across);
    }
    if let Some((_, at)) = inputs.terrain_road.begun.filter(|(on, _)| *on == terrain) {
        let (x, y) = inputs.interaction.pointer();
        let to = aimed(panels.editor, x, y, Holes::Filled).map(|(hit, _)| (hit.x, hit.z));
        let line = RoadLine::new(std::iter::once(at).chain(to).collect());
        sketch.edited(&line, Some(0), (0.0, 0.0));
    }
}

/// Half a road's width, and that with its falloff, in metres.
fn widths(stack: &TerrainStack, road: NodeId) -> (f32, f32) {
    let numbers = stack
        .modifiers
        .iter()
        .find(|modifier| modifier.id == road)
        .map(|modifier| &modifier.numbers);
    numbers.map_or((0.0, 0.0), |numbers| {
        let half = numbers.size * 0.5;
        (half, half + numbers.falloff.unwrap_or(0.0))
    })
}

/// Roads drawn over the picture.
struct Sketch<'a> {
    ground: &'a TerrainSurface<'a>,
    view: &'a ViewState,
    painter: egui::Painter,
    origin: egui::Pos2,
    colour: egui::Color32,
}

impl Sketch<'_> {
    fn edited(&self, line: &RoadLine, chosen: Option<usize>, (edge, reach): (f32, f32)) {
        for (offset, width, strength) in [(reach, 1.0, 0.45), (edge, 1.5, 0.8)] {
            if offset > 0.0 {
                self.line(line, offset, width, strength);
                self.line(line, -offset, width, strength);
            }
        }
        self.line(line, 0.0, 2.0, 1.0);
        for (at, (x, z)) in line.points().iter().enumerate() {
            let Some(at_pixel) = self.at(*x, *z) else {
                continue;
            };
            let (radius, fill) = if chosen == Some(at) {
                (6.0, self.colour)
            } else {
                (4.5, egui::Color32::WHITE)
            };
            let dark = egui::Color32::from_black_alpha(170);
            self.painter.circle_filled(at_pixel, radius + 1.5, dark);
            self.painter.circle_filled(at_pixel, radius, fill);
        }
    }

    /// The road's curve on the ground, `offset` metres to one side of it.
    fn line(&self, line: &RoadLine, offset: f32, width: f32, strength: f32) {
        let curve = line.curve();
        let last = curve.len().saturating_sub(1);
        let points: Vec<Option<egui::Pos2>> = (0..curve.len())
            .map(|at| {
                let (before, after) = (curve[at.saturating_sub(1)], curve[(at + 1).min(last)]);
                let (dx, dz) = (after.x - before.x, after.z - before.z);
                let aside = offset / (dx.hypot(dz).max(1e-6) * self.ground.extent());
                self.at(curve[at].x - dz * aside, curve[at].z + dx * aside)
            })
            .collect();
        for (width, colour) in [
            (width + 2.0, egui::Color32::from_black_alpha(110)),
            (width, self.colour),
        ] {
            let stroke = egui::Stroke::new(width, colour.gamma_multiply(strength));
            for pair in points.windows(2) {
                if let [Some(from), Some(to)] = *pair {
                    self.painter.line_segment([from, to], stroke);
                }
            }
        }
    }

    fn at(&self, x: f32, z: f32) -> Option<egui::Pos2> {
        let (x, y) = pixel(self.ground, self.view, x, z)?;
        Some(self.origin + egui::vec2(x, y))
    }
}
