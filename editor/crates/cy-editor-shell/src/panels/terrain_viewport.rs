// SPDX-License-Identifier: MIT
//! The terrain brush in the 3D view.
//!
//! `cy_editor_viewport::interaction` decides that a drag is a stroke. This aims it at the surface the
//! engine evaluated, keeps it on the shared painting surface with the terrain panel's tool and brush,
//! and draws the ring that shows its reach. A finished stroke ends in [`terrain::complete`], as one
//! drawn on the panel's field does, so it is the same command and one undo step. While foliage is
//! chosen the same gesture paints plants ([`super::terrain_foliage`]).
//!
//! While it is drawn, the stroke travels to the engine on top of the document's stack
//! (`TerrainEngine::draw`, or `FoliageEngine::draw`), so the ground or its plants change under the
//! brush and the document does not.

use cy_editor_core::ids::{DocumentId, NodeId};
use cy_editor_interface::specialised::painting::{Brush, Sample};
use cy_editor_services::Editor;
use cy_editor_services::foliage_engine::LiveFoliage;
use cy_editor_services::foliage_plants::Plants;
use cy_editor_services::notifications::Notification;
use cy_editor_services::terrain::TerrainStack;
use cy_editor_services::terrain_engine::{LiveEdit, LiveStroke};
use cy_editor_services::terrain_surface::{Holes, SurfaceHit, TerrainSurface};
use cy_editor_viewport::interaction::Outcome;
use cy_editor_viewport::state::ViewState;
use cy_editor_visual::colour::Semantic;

use super::terrain::{self, StrokeTool};
use super::{Panels, lighting_gi, navigation_baking, terrain_river, terrain_road};
use crate::theme;

/// What the viewport remembers of the brush between frames.
#[derive(Default)]
pub struct ViewportBrush {
    /// The stroke being drawn.
    stroke: Option<ViewportStroke>,
    /// Whether the brush is switched on, mirrored from the viewports for the panel's checkbox.
    pub(super) switched_on: bool,
}

/// A stroke on the ground, with what it was begun with: a tool or layer chosen meanwhile does not
/// change it.
struct ViewportStroke {
    document: DocumentId,
    terrain: NodeId,
    brush: StrokeTool,
    /// The last place it touched, or `None` while the cursor is off the ground.
    last: Option<(f32, f32)>,
}

/// Whether a plain left drag in the viewport is the brush's: it is switched on, the open world has a
/// terrain, and no other tool is waiting for a click.
pub(super) fn armed(panels: &Panels<'_>) -> bool {
    panels.editor.viewports.terrain_brush()
        && !lighting_gi::explaining(&panels.inputs.lighting.gi)
        && !navigation_baking::picking(&panels.inputs.navigation)
        && panels.editor.edited_terrain().is_some()
}

/// The brush in a few words, for the viewport's own corner.
pub(super) fn label(panels: &Panels<'_>) -> String {
    if panels.inputs.terrain_author.placing {
        return "Terrain: place".into();
    }
    if terrain_road::chosen(panels.inputs) {
        return "Terrain: Road".into();
    }
    if terrain_river::chosen(panels.inputs) {
        return "Terrain: River".into();
    }
    if let StrokeTool::Foliage { tool, .. } = StrokeTool::chosen(panels.inputs) {
        return format!("Foliage: {}", tool.label(Plants::installed()));
    }
    format!(
        "Terrain: {}",
        terrain::tool_label(&panels.inputs.terrain_tool)
    )
}

/// Act on the brush's outcomes and hand back every other one.
pub(super) fn take(panels: &mut Panels<'_>, outcome: Outcome) -> Option<Outcome> {
    if terrain_road::chosen(panels.inputs) || terrain_road::is_dragging(panels.inputs) {
        return terrain_road::take(panels, outcome);
    }
    if terrain_river::chosen(panels.inputs) || terrain_river::is_dragging(panels.inputs) {
        return terrain_river::take(panels, outcome);
    }
    match outcome {
        Outcome::BrushBegan { x, y } => begin(panels, x, y),
        Outcome::BrushMoved { x, y } => advance(panels, x, y),
        Outcome::BrushEnded => finish(panels),
        Outcome::BrushCancelled => abandon(panels),
        other => return Some(other),
    }
    None
}

fn begin(panels: &mut Panels<'_>, x: f32, y: f32) {
    let Some((document, terrain)) = panels
        .editor
        .workspace
        .active()
        .zip(panels.editor.edited_terrain())
    else {
        return;
    };
    if let Some(stack) = panels
        .editor
        .documents
        .get(document)
        .and_then(|document| TerrainStack::read(document, terrain))
    {
        terrain::keep_selected_layer(panels.inputs, &stack);
    }
    let brush = StrokeTool::chosen(panels.inputs);
    if let Some(refusal) = brush
        .refusal()
        .filter(|_| !panels.inputs.terrain_author.placing)
    {
        panels.inputs.terrain_problem = Some(refusal.into());
        panels
            .editor
            .notifications
            .post(Notification::info(refusal));
        return;
    }
    let Some(surface) = surface(panels.editor) else {
        panels.editor.notifications.post(Notification::info(
            "The engine has not evaluated this terrain yet, so there is no ground to brush.",
        ));
        return;
    };
    let view = panels.editor.viewports.focused().interaction_view();
    let Some(hit) = surface.hit(view.ray_through_pixel(x, y), Holes::Open) else {
        return;
    };
    if let Err(problem) = panels
        .specialised
        .painting_mut()
        .begin(sample(hit.x, hit.z), surface.extent())
    {
        panels.inputs.terrain_problem = Some(problem.to_string());
        return;
    }
    panels.inputs.terrain_brush.stroke = Some(ViewportStroke {
        document,
        terrain,
        brush,
        last: Some((hit.x, hit.z)),
    });
    show_live(panels);
}

fn advance(panels: &mut Panels<'_>, x: f32, y: f32) {
    if panels.inputs.terrain_brush.stroke.is_none() {
        return;
    }
    let hit = aimed(panels.editor, x, y, Holes::Filled);
    let Some(stroke) = panels.inputs.terrain_brush.stroke.as_mut() else {
        return;
    };
    let Some((hit, extent)) = hit else {
        // Off the ground: what is painted stays, and the trail starts again where it comes back.
        stroke.last = None;
        return;
    };
    let to = (hit.x, hit.z);
    let from = stroke.last.replace(to).unwrap_or(to);
    let surface = panels.specialised.painting_mut();
    let step = trail_step(surface.brush(), extent);
    let mut changed = false;
    for (x, z) in trail(from, to, step) {
        changed |= surface.sample(sample(x, z)).unwrap_or(false);
    }
    if changed {
        show_live(panels);
    }
}

/// Record the stroke in progress, if there is one.
pub(super) fn finish(panels: &mut Panels<'_>) {
    terrain_road::finish(panels);
    terrain_river::finish(panels);
    let Some(stroke) = panels.inputs.terrain_brush.stroke.take() else {
        return;
    };
    hide_live(panels);
    // The terrain panel shares the surface, so its Escape may have cancelled the gesture first.
    if let Ok(drawn) = panels.specialised.painting_mut().finish() {
        terrain::complete(
            panels.inputs,
            stroke.terrain,
            &stroke.brush,
            &drawn,
            panels.intents,
        );
    }
}

fn abandon(panels: &mut Panels<'_>) {
    if panels.inputs.terrain_brush.stroke.take().is_some() {
        panels.specialised.painting_mut().cancel();
        hide_live(panels);
    }
}

/// Drop a stroke whose ground is no longer the ground being edited, and keep frames coming while one
/// is drawn, because the engine answers between pointer moves.
pub(super) fn keep(panels: &mut Panels<'_>, ctx: &egui::Context) {
    terrain_road::keep(panels, ctx);
    terrain_river::keep(panels, ctx);
    let Some(stroke) = panels.inputs.terrain_brush.stroke.as_ref() else {
        return;
    };
    let standing = panels.editor.workspace.active() == Some(stroke.document)
        && panels.editor.edited_terrain() == Some(stroke.terrain)
        && panels.specialised.painting_mut().is_active();
    if standing {
        ctx.request_repaint();
    } else {
        abandon(panels);
    }
}

/// Send the stroke as it stands to be evaluated on top of the document's stack. A gesture placing a
/// generator changes no ground.
fn show_live(panels: &mut Panels<'_>) {
    if panels.inputs.terrain_author.placing {
        return;
    }
    let Some((stroke, drawn)) = panels
        .inputs
        .terrain_brush
        .stroke
        .as_ref()
        .zip(panels.specialised.painting_mut().active())
    else {
        hide_live(panels);
        return;
    };
    let terrain = stroke.terrain;
    let drawn = stroke.brush.stroke(drawn);
    match &stroke.brush {
        StrokeTool::Ground { tool, layer } => {
            panels
                .editor
                .terrain
                .draw(Some(LiveEdit::Stroke(LiveStroke {
                    terrain,
                    tool: tool.clone(),
                    layer: *layer,
                    stroke: drawn,
                })));
        }
        StrokeTool::Foliage { tool, .. } => panels.editor.foliage.draw(Some(LiveFoliage {
            terrain,
            tool: tool.clone(),
            stroke: drawn,
        })),
    }
}

fn hide_live(panels: &mut Panels<'_>) {
    panels.editor.terrain.draw(None);
    panels.editor.foliage.draw(None);
}

/// The edited terrain's evaluated surface, when the engine has answered for it.
pub(super) fn surface(editor: &Editor) -> Option<TerrainSurface<'_>> {
    let terrain = editor.edited_terrain()?;
    let evaluation = editor
        .terrain
        .evaluation()
        .filter(|_| editor.terrain.terrain() == Some(terrain))?;
    let document = editor.documents.get(editor.workspace.active()?)?;
    TerrainSurface::new(document, terrain, evaluation)
}

/// Where a pixel of the picture on screen meets the ground, and the terrain's extent.
pub(super) fn aimed(editor: &Editor, x: f32, y: f32, holes: Holes) -> Option<(SurfaceHit, f32)> {
    let surface = surface(editor)?;
    let view = editor.viewports.focused().interaction_view();
    let hit = surface.hit(view.ray_through_pixel(x, y), holes)?;
    Some((hit, surface.extent()))
}

/// How far apart a trail's samples are, as a fraction of the terrain: near enough that a fast drag
/// leaves a groove rather than a row of dimples, and never nearer than the brush's own spacing.
fn trail_step(brush: Brush, extent: f32) -> f32 {
    (brush.radius * 0.25 / extent)
        .max(brush.step(extent))
        .max(1e-4)
}

/// The samples from the last place the brush touched to this one.
#[expect(
    clippy::cast_possible_truncation,
    clippy::cast_sign_loss,
    clippy::cast_precision_loss,
    reason = "at most a few thousand steps cross the terrain"
)]
fn trail(from: (f32, f32), to: (f32, f32), step: f32) -> impl Iterator<Item = (f32, f32)> {
    let across = (to.0 - from.0).hypot(to.1 - from.1);
    // The nudge keeps a distance of exactly n steps at n.
    let steps = (across / step + 1e-3).floor().max(1.0) as u32;
    (1..=steps).map(move |at| {
        let along = at as f32 / steps as f32;
        (
            from.0 + (to.0 - from.0) * along,
            from.1 + (to.1 - from.1) * along,
        )
    })
}

fn sample(x: f32, z: f32) -> Sample {
    Sample::new(x.clamp(0.0, 1.0), z.clamp(0.0, 1.0), 1.0).expect("a clamped finite position")
}

/// How many straight pieces a ring is drawn with.
const RING_SEGMENTS: u16 = 64;

/// The brush on the ground under the cursor: its radius, where its falloff starts, and its centre.
pub(super) fn draw(
    panels: &mut Panels<'_>,
    ui: &egui::Ui,
    rect: egui::Rect,
    response: &egui::Response,
) {
    if terrain_road::chosen(panels.inputs) {
        terrain_road::draw(panels, ui, rect, response);
        return;
    }
    if terrain_river::chosen(panels.inputs) {
        terrain_river::draw(panels, ui, rect, response);
        return;
    }
    let stroking = panels.inputs.terrain_brush.stroke.is_some();
    let hovering = armed(panels) && response.contains_pointer();
    if !stroking && !hovering {
        return;
    }
    let Some(surface) = surface(panels.editor) else {
        return;
    };
    let view = panels.editor.viewports.focused().interaction_view();
    let (x, y) = panels.inputs.interaction.pointer();
    let holes = if stroking { Holes::Filled } else { Holes::Open };
    let Some(hit) = surface.hit(view.ray_through_pixel(x, y), holes) else {
        return;
    };
    let ring = Ring {
        surface: &surface,
        view,
        centre: (hit.x * surface.extent(), hit.z * surface.extent()),
        origin: rect.min,
    };
    let colour = theme::role(panels.shell.theme, Semantic::Selection);
    let painter = ui.painter_at(rect);
    if !panels.inputs.terrain_author.placing {
        let brush = panels.specialised.painting_mut().brush();
        ring.draw(&painter, brush.radius, 2.0, colour);
        let hard = brush.radius * (1.0 - brush.falloff);
        if brush.falloff > 0.0 && hard > 0.0 {
            ring.draw(&painter, hard, 1.0, colour.gamma_multiply(0.7));
        }
    }
    if let Some((x, y)) = view.pixel_of(hit.point) {
        let at = rect.min + egui::vec2(x, y);
        painter.circle_filled(at, 3.0, egui::Color32::from_black_alpha(150));
        painter.circle_filled(at, 2.0, colour);
    }
}

/// Circles around one place, following the ground.
struct Ring<'a> {
    surface: &'a TerrainSurface<'a>,
    view: &'a ViewState,
    centre: (f32, f32),
    origin: egui::Pos2,
}

impl Ring<'_> {
    fn draw(&self, painter: &egui::Painter, radius: f32, width: f32, colour: egui::Color32) {
        let points: Vec<Option<egui::Pos2>> = (0..=RING_SEGMENTS)
            .map(|at| {
                let angle = f32::from(at) / f32::from(RING_SEGMENTS) * std::f32::consts::TAU;
                self.point(radius, angle)
            })
            .collect();
        // A dark line under the coloured one keeps the ring legible on pale ground.
        for (width, colour) in [
            (width + 2.0, egui::Color32::from_black_alpha(110)),
            (width, colour),
        ] {
            for pair in points.windows(2) {
                if let [Some(from), Some(to)] = *pair {
                    painter.line_segment([from, to], egui::Stroke::new(width, colour));
                }
            }
        }
    }

    /// One place on a circle, or nothing where it is past the edge, off the view or behind a hill.
    fn point(&self, radius: f32, angle: f32) -> Option<egui::Pos2> {
        let ground = self.surface.ground(
            self.centre.0 + radius * angle.cos(),
            self.centre.1 + radius * angle.sin(),
        )?;
        let (x, y) = self.view.pixel_of(ground)?;
        let ray = self.view.ray_through_pixel(x, y);
        let distance = (ground - ray.origin).dot(ray.direction);
        self.surface
            .sees(ray, distance)
            .then(|| self.origin + egui::vec2(x, y))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_fast_drag_leaves_a_continuous_trail() {
        let brush = Brush {
            radius: 4.0,
            spacing: 0.01,
            ..Brush::default()
        };
        let step = trail_step(brush, 128.0);
        let points: Vec<(f32, f32)> = trail((0.1, 0.5), (0.9, 0.5), step).collect();
        let mut before = (0.1_f32, 0.5_f32);
        for point in &points {
            let metres = (point.0 - before.0).hypot(point.1 - before.1) * 128.0;
            assert!(metres < brush.radius * 0.5, "a gap of {metres} m");
            before = *point;
        }
        assert_eq!(points.last(), Some(&(0.9, 0.5)));
        // The brush's own spacing is a floor, and standing still is one sample for it to refuse.
        let wide = Brush {
            spacing: 1.0,
            ..brush
        };
        assert_eq!(
            trail((0.1, 0.5), (0.9, 0.5), trail_step(wide, 128.0)).count(),
            25
        );
        assert_eq!(trail((0.3, 0.3), (0.3, 0.3), step).count(), 1);
    }
}
