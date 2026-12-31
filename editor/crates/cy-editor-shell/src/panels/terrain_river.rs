// SPDX-License-Identifier: MIT
//! The river tool in the 3D view.
//!
//! It is used as the road tool is ([`super::terrain_road`]): a press takes hold of a point, puts one
//! in the line, takes up another river or carries the river on, and what is left when the button
//! comes up is one command. What differs is what a river is. It is an object of the world and no
//! part of the terrain, its points have heights of their own, and each has a width, a depth and a
//! speed. A point that is moved keeps its height above the ground, and the panel has its numbers.

use cy_editor_commands::Arguments;
use cy_editor_core::ids::{DocumentId, NodeId};
use cy_editor_core::value::Value;
use cy_editor_interface::shell::Shell;
use cy_editor_services::Editor;
use cy_editor_services::notifications::Notification;
use cy_editor_services::river_line::{CurvePoint, Grip, LAID_ABOVE, RiverLine, RiverPoint};
use cy_editor_services::scene_river::{AuthoredRiver, POINTS, RIVER, rivers};
use cy_editor_services::terrain_surface::{Holes, TerrainSurface};
use cy_editor_viewport::interaction::Outcome;
use cy_editor_viewport::math::Vec3;
use cy_editor_viewport::state::ViewState;
use cy_editor_visual::colour::Semantic;

use super::terrain_viewport::{aimed, armed, surface};
use super::{Inputs, Intent, Panels, secondary};
use crate::theme;

/// What the river tool remembers between frames.
#[derive(Default)]
pub struct RiverTool {
    /// Whether the river tool is the one chosen, rather than a brush.
    pub active: bool,
    /// The river being edited.
    edited: Option<NodeId>,
    /// The chosen point of it.
    point: Option<usize>,
    /// Where a river that has no second point yet begins.
    begun: Option<(DocumentId, [f32; 3])>,
    drag: Option<RiverDrag>,
    /// The river that the selection had last: it is edited when that changes.
    selected: Option<NodeId>,
    /// The open world's rivers, as of this frame.
    rivers: Vec<AuthoredRiver>,
    /// The ground under each point of the one being edited, where there is any.
    ground: Vec<Option<f32>>,
    /// A number of a point that is being changed.
    pending: Option<RiverLine>,
}

/// A river being moved, or drawn out for the first time.
struct RiverDrag {
    document: DocumentId,
    /// The river, or `None` for one the document does not have yet.
    river: Option<NodeId>,
    line: RiverLine,
    held: usize,
    /// How far above the ground the held point stays.
    above: f32,
    changed: bool,
}

impl RiverTool {
    /// The river being edited.
    #[must_use]
    pub const fn edited(&self) -> Option<NodeId> {
        self.edited
    }

    /// Edit this river.
    pub fn edit(&mut self, river: NodeId) {
        self.edited = Some(river);
        self.point = None;
        self.begun = None;
        self.pending = None;
    }

    /// Choose a point of it.
    pub const fn choose(&mut self, point: usize) {
        self.point = Some(point);
    }

    fn let_go(&mut self) {
        self.edited = None;
        self.point = None;
        self.begun = None;
        self.pending = None;
    }

    /// How far above the ground a point of the river being edited is, and what a river laid on the
    /// ground is where there is none under it.
    fn above(&self, point: usize) -> f32 {
        let level = self
            .current()
            .and_then(|river| river.line.points().get(point));
        let ground = self.ground.get(point).copied().flatten();
        level
            .zip(ground)
            .map_or(LAID_ABOVE, |(point, ground)| point.at[1] - ground)
    }

    fn current(&self) -> Option<&AuthoredRiver> {
        let edited = self.edited?;
        self.rivers.iter().find(|river| river.node == edited)
    }

    /// Take over what the document and the selection have now.
    pub(super) fn follow(&mut self, editor: &Editor) {
        let document = editor
            .workspace
            .active()
            .and_then(|id| editor.documents.get(id));
        self.rivers = document.map(rivers).unwrap_or_default();
        let known = |node: &NodeId| self.rivers.iter().any(|river| river.node == *node);
        let selected = editor.selection.get().nodes().find(known);
        if selected != self.selected {
            self.selected = selected;
            if let Some(river) = selected.filter(|river| self.edited != Some(*river)) {
                self.edit(river);
            }
        }
        // An undo may have taken the river with it, or its chosen point.
        let line = self.current().map(|river| river.line.clone());
        let Some(points) = line.as_ref().map(RiverLine::points) else {
            self.edited = None;
            self.point = None;
            self.ground.clear();
            return;
        };
        self.point = self.point.filter(|point| *point < points.len());
        let ground = surface(editor);
        self.ground = points
            .iter()
            .map(|point| height_under(ground.as_ref()?, point.at))
            .collect();
    }
}

/// The height of the ground under a place in the world, if it has any.
fn height_under(ground: &TerrainSurface<'_>, [x, y, z]: [f32; 3]) -> Option<f32> {
    ground.under(Vec3::new(x, y, z)).map(|on| on.y)
}

/// Whether the viewport's press is the river tool's.
pub(super) fn chosen(inputs: &Inputs) -> bool {
    inputs.terrain_river.active && !inputs.terrain_author.placing
}

/// Whether a point is being dragged. Choosing a brush meanwhile does not drop it.
pub(super) fn is_dragging(inputs: &Inputs) -> bool {
    inputs.terrain_river.drag.is_some()
}

/// Act on the pointer's outcomes and hand back every other one.
pub(super) fn take(panels: &mut Panels<'_>, outcome: Outcome) -> Option<Outcome> {
    match outcome {
        Outcome::BrushBegan { x, y } => begin(panels, x, y),
        Outcome::BrushMoved { x, y } => advance(panels, x, y),
        Outcome::BrushEnded => finish(panels),
        Outcome::BrushCancelled => abandon(panels.inputs),
        other => return Some(other),
    }
    None
}

/// Where a place in the world is drawn, in the viewport's pixels.
fn pixel(view: &ViewState, [x, y, z]: [f32; 3]) -> Option<(f32, f32)> {
    view.pixel_of(Vec3::new(x, y, z))
}

/// What a press takes hold of: the river being edited first, and then any other.
fn gripped(tool: &RiverTool, view: &ViewState, at: (f32, f32)) -> Option<(NodeId, Grip)> {
    let others = tool
        .rivers
        .iter()
        .filter(|river| tool.edited != Some(river.node));
    tool.current().into_iter().chain(others).find_map(|river| {
        let grip = river.line.grip(at, |place| pixel(view, place))?;
        Some((river.node, grip))
    })
}

fn begin(panels: &mut Panels<'_>, x: f32, y: f32) {
    let Some(document) = panels.editor.workspace.active() else {
        return;
    };
    if surface(panels.editor).is_none() {
        panels.editor.notifications.post(Notification::info(
            "The engine has not evaluated this terrain yet, so there is no ground for a river.",
        ));
        return;
    }
    panels.inputs.terrain_river.follow(panels.editor);
    let ground = aimed(panels.editor, x, y, Holes::Filled).map(|(hit, _)| hit.point);
    let view = panels.editor.viewports.focused().interaction_view();
    let tool = &mut panels.inputs.terrain_river;
    let next = match gripped(tool, view, (x, y)) {
        Some((river, Grip::Line(_))) if tool.edited != Some(river) => {
            // A press beside a river that is not being edited only chooses it.
            tool.edit(river);
            None
        }
        Some((river, grip)) => hold(tool, document, river, grip, ground),
        None => ground.and_then(|ground| carry_on(tool, document, ground)),
    };
    if let Some(drag) = next {
        tool.begun = None;
        tool.point = Some(drag.held);
        tool.drag = Some(drag);
    }
}

/// Take hold of a point, or of a new one in the line.
fn hold(
    tool: &mut RiverTool,
    document: DocumentId,
    river: NodeId,
    grip: Grip,
    ground: Option<Vec3>,
) -> Option<RiverDrag> {
    let same = tool.edited == Some(river);
    if !same {
        tool.edit(river);
    }
    let mut line = tool.current()?.line.clone();
    let (held, above, changed) = match grip {
        // The ground under the points of a river just taken up is not known before the next frame.
        Grip::Point(point) if !same => {
            tool.point = Some(point);
            return None;
        }
        Grip::Point(point) => (point, tool.above(point), false),
        Grip::Line(after) => {
            let above = tool.above(after);
            (line.insert(after, laid(ground?, above))?, above, true)
        }
    };
    Some(RiverDrag {
        document,
        river: Some(river),
        line,
        held,
        above,
        changed,
    })
}

/// Carry the river being edited on to `ground`, or begin one there: the first press of a new river
/// marks its head, and the second makes the river.
fn carry_on(tool: &mut RiverTool, document: DocumentId, ground: Vec3) -> Option<RiverDrag> {
    let drag = |river, line, held, above| RiverDrag {
        document,
        river,
        line,
        held,
        above,
        changed: true,
    };
    if let Some(river) = tool.current() {
        let mut line = river.line.clone();
        let from = tool.point.unwrap_or(line.points().len() - 1);
        let above = tool.above(if from == 0 {
            0
        } else {
            line.points().len() - 1
        });
        let held = line.extend(tool.point, laid(ground, above))?;
        return Some(drag(Some(river.node), line, held, above));
    }
    let at = laid(ground, LAID_ABOVE);
    let begun = tool.begun.filter(|(on, _)| *on == document);
    let Some((_, from)) = begun else {
        tool.begun = Some((document, at));
        return None;
    };
    let line = RiverLine::new([from, at].map(RiverPoint::stream).to_vec());
    Some(drag(None, line, 1, LAID_ABOVE))
}

const fn laid(ground: Vec3, above: f32) -> [f32; 3] {
    [ground.x, ground.y + above, ground.z]
}

fn advance(panels: &mut Panels<'_>, x: f32, y: f32) {
    if !is_dragging(panels.inputs) {
        return;
    }
    // Off the ground, the point waits where it last was on it.
    let Some((hit, _)) = aimed(panels.editor, x, y, Holes::Filled) else {
        return;
    };
    let Some(drag) = panels.inputs.terrain_river.drag.as_mut() else {
        return;
    };
    let mut point = drag.line.points()[drag.held];
    point.at = laid(hit.point, drag.above);
    drag.changed |= drag.line.set(drag.held, point);
}

/// Record the river as it was let go, if it was changed.
pub(super) fn finish(panels: &mut Panels<'_>) {
    let tool = &mut panels.inputs.terrain_river;
    let Some(drag) = tool.drag.take().filter(|drag| drag.changed) else {
        return;
    };
    if drag.river.is_some() {
        panels.intents.extend(tool.write(&drag.line));
        return;
    }
    // The command selects what it makes, and what is selected is edited.
    panels.intents.push(Intent::Invoke(
        "scene.create-river".into(),
        Arguments::new().with(POINTS, Value::Text(drag.line.text())),
    ));
}

fn abandon(inputs: &mut Inputs) {
    if inputs.terrain_river.drag.take().is_some() {
        inputs.terrain_river.point = None;
    }
}

/// Follow the document and the selection, and drop a drag whose river is gone.
pub(super) fn keep(panels: &mut Panels<'_>, ctx: &egui::Context) {
    if !chosen(panels.inputs) && !is_dragging(panels.inputs) {
        return;
    }
    panels.inputs.terrain_river.follow(panels.editor);
    let tool = &panels.inputs.terrain_river;
    let Some(drag) = &tool.drag else {
        return;
    };
    let same = panels.editor.workspace.active() == Some(drag.document);
    if same && (drag.river.is_none() || drag.river == tool.edited) {
        ctx.request_repaint();
    } else {
        abandon(panels.inputs);
    }
}

impl RiverTool {
    /// The command that gives the river being edited the points of `line`.
    fn write(&self, line: &RiverLine) -> Option<Intent> {
        let river = self.current()?;
        Some(Intent::Invoke(
            "scene.set-field".into(),
            Arguments::new()
                .with("entity", Value::Text(river.node.to_string()))
                .with("component", Value::Text(RIVER.into()))
                .with("field", Value::Text(POINTS.into()))
                .with("value", Value::Text(river.stored(line))),
        ))
    }

    /// The river with every point's level from the ground under it. A point off the ground keeps its
    /// own.
    fn levelled(&self, level: impl Fn(&RiverPoint, f32) -> f32) -> Option<RiverLine> {
        let points = self.current()?.line.points();
        let points = points.iter().zip(&self.ground).map(|(point, ground)| {
            let mut point = *point;
            if let Some(ground) = ground {
                point.at[1] = level(&point, *ground);
            }
            point
        });
        Some(RiverLine::new(points.collect()))
    }
}

/// Take the chosen point out of the river.
fn remove_point(inputs: &mut Inputs, intents: &mut Vec<Intent>) {
    let tool = &mut inputs.terrain_river;
    let Some((mut line, point)) = tool
        .current()
        .map(|river| river.line.clone())
        .zip(tool.point)
    else {
        return;
    };
    if line.remove(point) {
        inputs.terrain_problem = None;
        tool.point = Some(point.min(line.points().len() - 1));
        intents.extend(tool.write(&line));
    } else {
        inputs.terrain_problem =
            Some("A river keeps two points. Delete the object to be rid of it.".into());
    }
}

/// The panel's controls while the river tool is chosen.
pub(super) fn controls(
    inputs: &mut Inputs,
    shell: &Shell,
    ui: &mut egui::Ui,
    terrain: NodeId,
    intents: &mut Vec<Intent>,
) {
    if !inputs.terrain_brush.switched_on {
        ui.label(secondary(
            shell,
            "Rivers are drawn in the 3D view: switch the brush on there.",
        ));
    }
    if inputs.terrain_river.current().is_none() {
        ui.label(secondary(
            shell,
            "Click the ground twice to begin a river, from its head down, or click a river to edit \
             it.",
        ));
        return;
    }
    ui.label(secondary(
        shell,
        "Click the ground to carry the river on. Drag a point to move it, and the line to add one.",
    ));
    point_rows(&mut inputs.terrain_river, shell, ui, intents);
    ui.horizontal_wrapped(|ui| {
        let chosen = inputs.terrain_river.point.is_some();
        if ui
            .add_enabled(chosen, egui::Button::new("Remove point"))
            .on_hover_text("Delete, over the viewport")
            .clicked()
        {
            remove_point(inputs, intents);
        }
        if ui
            .button("New river")
            .on_hover_text("Escape, over the viewport")
            .clicked()
        {
            inputs.terrain_river.let_go();
        }
    });
    whole_river(&inputs.terrain_river, ui, terrain, intents);
}

/// What is done to all of a river: its level, and its bed.
fn whole_river(tool: &RiverTool, ui: &mut egui::Ui, terrain: NodeId, intents: &mut Vec<Intent>) {
    ui.horizontal_wrapped(|ui| {
        if ui
            .button("Lay on ground")
            .on_hover_text("Put the water just above the ground at every point.")
            .clicked()
        {
            let line = tool.levelled(|_, ground| ground + LAID_ABOVE);
            intents.extend(line.and_then(|line| tool.write(&line)));
        }
        if ui
            .button("Fill to depth")
            .on_hover_text(
                "Put the water as far above the ground at every point as it is deep there.",
            )
            .clicked()
        {
            let line = tool.levelled(|point, ground| ground + point.depth);
            intents.extend(line.and_then(|line| tool.write(&line)));
        }
        if ui
            .button("Carve bed")
            .on_hover_text("Lower the ground under the river by its depth. Twice cuts twice.")
            .clicked()
            && let Some(river) = tool.current()
        {
            intents.push(Intent::Invoke(
                "terrain.river.carve".into(),
                Arguments::new()
                    .with("terrain", Value::Text(terrain.to_string()))
                    .with("river", Value::Text(river.node.to_string())),
            ));
        }
    });
}

/// The chosen point's numbers. One drag of one is one command.
fn point_rows(tool: &mut RiverTool, shell: &Shell, ui: &mut egui::Ui, intents: &mut Vec<Intent>) {
    let Some(line) = tool.current().map(|river| river.line.clone()) else {
        return;
    };
    let mut line = tool.pending.clone().unwrap_or(line);
    let Some((index, mut point)) = tool
        .point
        .and_then(|index| Some((index, *line.points().get(index)?)))
    else {
        ui.label(secondary(
            shell,
            "Choose a point in the 3D view for its level, width, depth and speed.",
        ));
        return;
    };
    ui.strong(format!("Point {} of {}", index + 1, line.points().len()));
    let rows = [
        ("Water level", &mut point.at[1], -1.0e6..=1.0e6, " m"),
        ("River width", &mut point.width, 0.2..=2000.0, " m"),
        ("River depth", &mut point.depth, 0.05..=200.0, " m"),
        ("Flow speed", &mut point.speed, 0.0..=20.0, " m/s"),
    ];
    let mut ended = false;
    let mut changed = false;
    for (label, value, range, unit) in rows {
        let number = egui::DragValue::new(value)
            .range(range)
            .speed(0.02)
            .max_decimals(3)
            .suffix(unit);
        let response = ui
            .horizontal(|ui| {
                let name = ui.label(label);
                ui.add(number).labelled_by(name.id)
            })
            .inner;
        changed |= response.changed();
        ended |= response.drag_stopped() || response.lost_focus();
    }
    if changed && line.set(index, point) {
        tool.pending = Some(line);
    }
    if ended && let Some(line) = tool.pending.take() {
        intents.extend(tool.write(&line));
    }
}

/// The keys the tool takes while the pointer is over the picture and no field has the keyboard.
fn keys(panels: &mut Panels<'_>, ui: &egui::Ui) {
    if is_dragging(panels.inputs) || ui.ctx().egui_wants_keyboard_input() {
        return;
    }
    if ui.input(|input| input.key_pressed(egui::Key::Delete)) {
        remove_point(panels.inputs, panels.intents);
    }
    if ui.input(|input| input.key_pressed(egui::Key::Escape)) {
        panels.inputs.terrain_river.let_go();
    }
}

/// Every river's line, with the banks and points of the one being edited.
pub(super) fn draw(
    panels: &mut Panels<'_>,
    ui: &egui::Ui,
    rect: egui::Rect,
    response: &egui::Response,
) {
    if !armed(panels) {
        return;
    }
    if response.contains_pointer() {
        keys(panels, ui);
    }
    let sketch = Sketch {
        view: panels.editor.viewports.focused().interaction_view(),
        painter: ui.painter_at(rect),
        origin: rect.min,
        colour: theme::role(panels.shell.theme, Semantic::Selection),
    };
    let tool = &panels.inputs.terrain_river;
    let dragged = tool.drag.as_ref().map(|drag| drag.river);
    for river in &tool.rivers {
        if dragged == Some(Some(river.node)) {
            continue;
        }
        if tool.edited == Some(river.node) {
            let line = tool.pending.as_ref().unwrap_or(&river.line);
            sketch.edited(line, tool.point);
        } else {
            sketch.line(&river.line, 0.0, 1.5, 0.55);
        }
    }
    if let Some(drag) = &tool.drag {
        sketch.edited(&drag.line, Some(drag.held));
    }
    if let Some((_, from)) = tool
        .begun
        .filter(|(on, _)| panels.editor.workspace.active() == Some(*on))
    {
        let (x, y) = panels.inputs.interaction.pointer();
        let to =
            aimed(panels.editor, x, y, Holes::Filled).map(|(hit, _)| laid(hit.point, LAID_ABOVE));
        let points = std::iter::once(from).chain(to).map(RiverPoint::stream);
        sketch.edited(&RiverLine::new(points.collect()), Some(0));
    }
}

/// Rivers drawn over the picture.
struct Sketch<'a> {
    view: &'a ViewState,
    painter: egui::Painter,
    origin: egui::Pos2,
    colour: egui::Color32,
}

impl Sketch<'_> {
    fn edited(&self, line: &RiverLine, chosen: Option<usize>) {
        self.line(line, 0.5, 1.5, 0.8);
        self.line(line, -0.5, 1.5, 0.8);
        self.line(line, 0.0, 2.0, 1.0);
        for (index, point) in line.points().iter().enumerate() {
            let Some(at) = self.at(point.at) else {
                continue;
            };
            let (radius, fill) = if chosen == Some(index) {
                (6.0, self.colour)
            } else {
                (4.5, egui::Color32::WHITE)
            };
            let dark = egui::Color32::from_black_alpha(170);
            self.painter.circle_filled(at, radius + 1.5, dark);
            self.painter.circle_filled(at, radius, fill);
        }
    }

    /// The river's curve, or a line `aside` of its widths to one side of it.
    fn line(&self, line: &RiverLine, aside: f32, width: f32, strength: f32) {
        let curve = line.curve();
        let last = curve.len().saturating_sub(1);
        let points: Vec<Option<egui::Pos2>> = (0..curve.len())
            .map(|at| {
                let around = [curve[at.saturating_sub(1)], curve[(at + 1).min(last)]];
                self.at(beside(curve[at], around, aside))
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

    fn at(&self, place: [f32; 3]) -> Option<egui::Pos2> {
        let (x, y) = pixel(self.view, place)?;
        Some(self.origin + egui::vec2(x, y))
    }
}

/// A place `aside` of the river's widths to the side of its middle.
fn beside(on: CurvePoint, [before, after]: [CurvePoint; 2], aside: f32) -> [f32; 3] {
    let (dx, dz) = (after.at[0] - before.at[0], after.at[2] - before.at[2]);
    let metres = aside * on.width / dx.hypot(dz).max(1e-6);
    [on.at[0] - dz * metres, on.at[1], on.at[2] + dx * metres]
}
