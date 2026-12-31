// SPDX-License-Identifier: MIT
//! The visible terrain editor built on the one shared painting surface.
//!
//! Every stroke is one `terrain.stroke.commit` transaction, or one `foliage.stroke.commit` while foliage
//! is chosen; nothing here computes a height. The
//! brush field draws what the engine's terrain module evaluated for the document's stack
//! (`Editor::terrain`), with the holes it cut and the regions whose navigation it flagged stale.

use std::fmt::Write as _;

use cy_editor_commands::Arguments;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_interface::Domain;
use cy_editor_interface::shell::Shell;
use cy_editor_interface::specialised::Session;
use cy_editor_interface::specialised::painting::{PaintingSurface, Sample, Stroke};
use cy_editor_services::foliage::{FoliageTool, stroke_arguments};
use cy_editor_services::ground_images::GroundImages;
use cy_editor_services::terrain::{TOOLS, TerrainStack};
use cy_editor_services::terrain_evaluation::{StaleRegion, TILE_QUADS, TerrainEvaluation};
use cy_editor_visual::colour::{Semantic, Surface};

use super::specialised::{SpecialisedTool, ToolDiagnostic, ToolFrame};
use super::terrain_ground::Palette;
use super::{
    Inputs, Intent, Panels, heading, nothing_here, secondary, status, terrain_author,
    terrain_foliage, terrain_river, terrain_road,
};
use crate::theme;

/// The terrain editor, drawn in the specialised-editor frame.
pub(crate) struct TerrainTool;

impl SpecialisedTool for TerrainTool {
    const DOMAIN: Domain = Domain::Terrain;
    const TITLE: &'static str = "Terrain";
    const COMMANDS: &'static [&'static str] = &[
        "terrain.create",
        "terrain.resize",
        "terrain.heightmap.import",
        "terrain.ground.set",
        "terrain.layer.add",
        "terrain.stroke.commit",
        "terrain.modifier.set-enabled",
        "terrain.modifier.move",
        "terrain.noise.add",
        "terrain.erosion.add",
        "terrain.crater.add",
        "terrain.road.add",
        "scene.create-river",
        "terrain.river.carve",
        "terrain.modifier.set",
        "terrain.status",
        "foliage.stroke.commit",
        "foliage.stroke.set-enabled",
        "foliage.status",
    ];

    /// The selected terrain root, its authored stack, and what the engine made of it.
    type Target = (NodeId, TerrainStack, EngineView);

    fn target(panels: &mut Panels<'_>, ui: &mut egui::Ui) -> Option<Self::Target> {
        let Some(document_id) = panels.editor.workspace.active() else {
            nothing_here(
                ui,
                panels.shell,
                "No world is open.",
                "Open a world before creating terrain authoring data.",
            );
            return None;
        };
        let selected: Vec<NodeId> = panels.editor.selection.get().nodes().collect();
        let target = panels
            .editor
            .documents
            .get(document_id)
            .and_then(|document| {
                selected.iter().find_map(|node| {
                    TerrainStack::read(document, *node).map(|stack| (*node, stack))
                })
            });
        // A river that is selected is edited on the world's terrain.
        let target = target.or_else(|| {
            let terrain = terrain_river::chosen(panels.inputs)
                .then(|| panels.editor.edited_terrain())
                .flatten()?;
            let document = panels.editor.documents.get(document_id)?;
            Some((terrain, TerrainStack::read(document, terrain)?))
        });
        let Some((terrain, stack)) = target else {
            ui.label(secondary(
                panels.shell,
                "Create a terrain authoring root, then sculpt or paint it with stable modifiers.",
            ));
            let ground = &mut panels.inputs.terrain_ground;
            let images = &panels.editor.ground_images;
            redraw_while_reading(ui.ctx(), images);
            ground.choose_new_ground(ui, images);
            if ui.button("Create terrain").clicked() {
                panels.intents.push(Intent::Invoke(
                    "terrain.create".into(),
                    ground.create_arguments(images),
                ));
            }
            return None;
        };
        keep_selected_layer(panels.inputs, &stack);
        panels.inputs.terrain_brush.switched_on = panels.editor.viewports.terrain_brush();
        panels.inputs.terrain_foliage.follow(panels.editor, terrain);
        panels.inputs.terrain_river.follow(panels.editor);
        let images = &panels.editor.ground_images;
        redraw_while_reading(ui.ctx(), images);
        let palette = panels.inputs.terrain_ground.palette(&stack, images);
        let view = engine_view(panels, ui.ctx(), terrain, palette);
        Some((terrain, stack, view))
    }

    fn diagnostics(inputs: &Inputs) -> Vec<ToolDiagnostic> {
        inputs
            .terrain_problem
            .iter()
            .chain(inputs.terrain_engine_problem.iter())
            .chain(inputs.terrain_foliage.problem.iter())
            .chain(inputs.terrain_ground.problems.iter())
            .map(ToolDiagnostic::error)
            .collect()
    }

    fn body(
        frame: &mut ToolFrame<'_>,
        session: Session<'_>,
        (terrain, stack, view): Self::Target,
        ui: &mut egui::Ui,
    ) {
        let surface = session
            .painting
            .expect("terrain declares the shared painting surface");
        let ToolFrame {
            shell,
            inputs,
            grounds,
            intents,
            ..
        } = frame;
        let available = ui.available_size();
        ui.horizontal(|ui| {
            ui.allocate_ui_with_layout(
                egui::vec2(250.0_f32.min(available.x * 0.42), available.y),
                egui::Layout::top_down(egui::Align::Min),
                |ui| {
                    egui::ScrollArea::vertical()
                        .id_salt("terrain-controls")
                        .show(ui, |ui| {
                            controls(
                                inputs,
                                shell,
                                ui,
                                grounds,
                                (terrain, &stack),
                                surface,
                                intents,
                            );
                        });
                },
            );
            ui.separator();
            // Top-down explicitly: `allocate_ui` inherits the row's horizontal layout, which put
            // the heading, the hint and the field side by side and squeezed the field.
            ui.allocate_ui_with_layout(
                egui::vec2(ui.available_width(), available.y),
                egui::Layout::top_down(egui::Align::Min),
                |ui| {
                    let target = (terrain, stack.size.extent);
                    paint_field(inputs, shell, ui, target, surface, &view, intents);
                },
            );
        });
    }
}

/// Draw again soon while a ground's image is on its way, so that it replaces its placeholder.
fn redraw_while_reading(ctx: &egui::Context, images: &GroundImages) {
    if images.is_reading() {
        ctx.request_repaint_after(std::time::Duration::from_millis(50));
    }
}

/// Keep the paint layer on one the stack still has, defaulting to its first.
pub(super) fn keep_selected_layer(inputs: &mut Inputs, stack: &TerrainStack) {
    if let Some(added) = inputs.terrain_ground.take_wanted(stack) {
        inputs.terrain_layer = Some(added);
    }
    if inputs
        .terrain_layer
        .is_some_and(|selected| !stack.layers.iter().any(|layer| layer.id == selected))
    {
        inputs.terrain_layer = None;
    }
    if inputs.terrain_layer.is_none() {
        inputs.terrain_layer = stack.layers.first().map(|layer| layer.id);
    }
}

fn controls(
    inputs: &mut Inputs,
    shell: &Shell,
    ui: &mut egui::Ui,
    images: &GroundImages,
    (terrain, stack): (NodeId, &TerrainStack),
    surface: &mut PaintingSurface,
    intents: &mut Vec<Intent>,
) {
    terrain_author::ground(ui, &mut inputs.terrain_author, terrain, stack, intents);
    ui.heading("Brush");
    tool_buttons(inputs, ui);

    let mut in_viewport = inputs.terrain_brush.switched_on;
    if ui
        .checkbox(&mut in_viewport, "Use in the viewport (B)")
        .on_hover_text(
            "Drag on the ground in the 3D view. Gizmo handles come first, the camera's other buttons \
             keep working, and Ctrl or Shift still selects.",
        )
        .changed()
    {
        intents.push(Intent::Invoke(
            "viewport.toggle-terrain-brush".into(),
            Arguments::new(),
        ));
    }

    if inputs.terrain_road.active {
        terrain_road::controls(inputs, shell, ui, stack, intents);
    } else if inputs.terrain_river.active {
        terrain_river::controls(inputs, shell, ui, terrain, intents);
    } else if inputs.terrain_foliage.active {
        terrain_foliage::controls(inputs, shell, ui, surface, intents);
    } else {
        brush_rows(inputs, ui, surface);
    }

    heading(ui, shell, "Material layers");
    egui::ComboBox::from_id_salt("terrain-material-layer")
        .selected_text(selected_layer_name(stack, inputs.terrain_layer))
        .show_ui(ui, |ui| {
            for layer in &stack.layers {
                ui.selectable_value(&mut inputs.terrain_layer, Some(layer.id), &layer.name)
                    .on_hover_text(&layer.material);
            }
        });
    let ground = &mut inputs.terrain_ground;
    if let Some(layer) = ground.material_buttons(ui, images, terrain, stack, intents) {
        inputs.terrain_layer = Some(layer);
    }
    ground.choose_ground(ui, images, terrain, &stack.ground, intents);
    ui.label(secondary(shell, "Or a layer with this project's material:"));
    ui.add(egui::TextEdit::singleline(&mut inputs.terrain_layer_name).hint_text("Layer name"));
    ui.add(
        egui::TextEdit::singleline(&mut inputs.terrain_layer_material)
            .hint_text("materials/ground.cymat"),
    );
    if ui.button("Add material layer").clicked() {
        intents.push(Intent::Invoke(
            "terrain.layer.add".into(),
            Arguments::new()
                .with("terrain", Value::Text(terrain.to_string()))
                .with("name", Value::Text(inputs.terrain_layer_name.clone()))
                .with(
                    "material",
                    Value::Text(inputs.terrain_layer_material.clone()),
                ),
        ));
    }

    terrain_author::add_generator(
        ui,
        &mut inputs.terrain_author,
        terrain,
        inputs.terrain_layer,
        intents,
    );
    heading(ui, shell, "Modifier stack");
    for (index, modifier) in stack.modifiers.iter().enumerate() {
        ui.horizontal(|ui| {
            let mut enabled = modifier.enabled;
            if ui.checkbox(&mut enabled, "").changed() {
                intents.push(Intent::Invoke(
                    "terrain.modifier.set-enabled".into(),
                    Arguments::new()
                        .with("modifier", Value::Text(modifier.id.to_string()))
                        .with("enabled", Value::Bool(enabled)),
                ));
            }
            terrain_author::modifier_name(ui, &mut inputs.terrain_author, modifier);
            if ui.add_enabled(index > 0, egui::Button::new("⬆")).clicked() {
                intents.push(move_modifier(modifier.id, index - 1));
            }
            if ui
                .add_enabled(index + 1 < stack.modifiers.len(), egui::Button::new("⬇"))
                .clicked()
            {
                intents.push(move_modifier(modifier.id, index + 1));
            }
        });
        // A road being edited in the viewport has them beside the tool.
        if !terrain_road::is_edited(inputs, modifier) {
            let author = &mut inputs.terrain_author;
            terrain_author::modifier_parameters(ui, author, modifier, &stack.layers, intents);
        }
    }
}

/// Which of the terrain's tools a press on the ground is for.
#[derive(Clone, Copy, PartialEq, Eq)]
enum GroundTool {
    Brush,
    Road,
    River,
    Foliage,
}

fn choose(inputs: &mut Inputs, tool: GroundTool) {
    inputs.terrain_road.active = tool == GroundTool::Road;
    inputs.terrain_river.active = tool == GroundTool::River;
    inputs.terrain_foliage.active = tool == GroundTool::Foliage;
}

/// The brushes, the road and river tools and the foliage brush, one of which is chosen.
fn tool_buttons(inputs: &mut Inputs, ui: &mut egui::Ui) {
    ui.horizontal_wrapped(|ui| {
        let others = [
            (
                GroundTool::Road,
                inputs.terrain_road.active,
                "Roads",
                "Place and move a road's points on the ground in the 3D view.",
            ),
            (
                GroundTool::River,
                inputs.terrain_river.active,
                "Rivers",
                "Place and move a river's points on the ground in the 3D view.",
            ),
            (
                GroundTool::Foliage,
                inputs.terrain_foliage.active,
                "Foliage",
                "Paint and erase trees, bushes and grass on the ground.",
            ),
        ];
        let brushing = others.iter().all(|(_, active, ..)| !active);
        for (tool, label) in TOOLS.into_iter().zip(TOOL_LABELS) {
            let chosen = brushing && inputs.terrain_tool == tool;
            if ui.selectable_label(chosen, label).clicked() {
                inputs.terrain_tool = tool.into();
                choose(inputs, GroundTool::Brush);
            }
        }
        for (tool, active, label, help) in others {
            let button = ui.selectable_label(active, label).on_hover_text(help);
            if button.clicked() {
                choose(inputs, tool);
            }
        }
    });
}

fn brush_rows(inputs: &mut Inputs, ui: &mut egui::Ui, surface: &mut PaintingSurface) {
    let mut brush = surface.brush();
    brush_row(ui, "Radius", &mut brush.radius, 0.1..=10_000.0);
    brush_row(ui, "Strength", &mut brush.strength, 0.0..=1.0);
    brush_row(ui, "Falloff", &mut brush.falloff, 0.0..=1.0);
    brush_row(ui, "Spacing", &mut brush.spacing, 0.0..=1.0);
    if brush != surface.brush()
        && let Err(problem) = surface.set_brush(brush)
    {
        inputs.terrain_problem = Some(problem.to_string());
    }
}

pub(super) fn brush_row(
    ui: &mut egui::Ui,
    label: &str,
    value: &mut f32,
    range: std::ops::RangeInclusive<f32>,
) {
    ui.horizontal(|ui| {
        ui.label(label);
        ui.add(egui::DragValue::new(value).range(range).speed(0.02));
    });
}

fn selected_layer_name(stack: &TerrainStack, selected: Option<NodeId>) -> String {
    selected
        .and_then(|id| stack.layers.iter().find(|layer| layer.id == id))
        .map_or_else(|| "No material layer".into(), |layer| layer.name.clone())
}

fn move_modifier(modifier: NodeId, order: usize) -> Intent {
    Intent::Invoke(
        "terrain.modifier.move".into(),
        Arguments::new()
            .with("modifier", Value::Text(modifier.to_string()))
            .with(
                "order",
                Value::Int(i64::try_from(order).unwrap_or(i64::MAX)),
            ),
    )
}

fn paint_field(
    inputs: &mut Inputs,
    shell: &Shell,
    ui: &mut egui::Ui,
    (terrain, extent): (NodeId, f32),
    surface: &mut PaintingSurface,
    view: &EngineView,
    intents: &mut Vec<Intent>,
) {
    ui.heading("Terrain surface");
    ui.label(secondary(
        shell,
        "Drag to author one undoable non-destructive modifier. Escape cancels the gesture.",
    ));
    status(ui, shell, view.role, &view.summary);
    let desired = egui::vec2(
        ui.available_width(),
        (ui.available_height() - 24.0).max(180.0),
    );
    let (rect, response) = ui.allocate_exact_size(desired, egui::Sense::drag());
    response.widget_info(|| {
        egui::WidgetInfo::labeled(egui::WidgetType::Other, true, "Terrain brush field")
    });
    let painter = ui.painter_at(rect);
    painter.rect_filled(rect, 4.0, theme::surface(shell.theme, Surface::Sunken));
    if let Some(texture) = &view.texture {
        painter.image(
            texture.id(),
            rect,
            egui::Rect::from_min_max(egui::pos2(0.0, 0.0), egui::pos2(1.0, 1.0)),
            egui::Color32::WHITE,
        );
    }
    draw_grid(
        &painter,
        rect,
        theme::role(shell.theme, Semantic::SecondaryText),
    );
    draw_stale(
        &painter,
        rect,
        view,
        theme::role(shell.theme, Semantic::Warning),
    );

    if ui.input(|input| input.key_pressed(egui::Key::Escape)) {
        surface.cancel();
        inputs.terrain_problem = None;
    }
    // Roads and rivers are placed in the 3D view, where their points can be seen and moved.
    let strokes = !terrain_road::chosen(inputs) && !terrain_river::chosen(inputs);
    if strokes
        && response.drag_started()
        && let Some(position) = response.interact_pointer_pos()
        && let Err(problem) = surface.begin(sample(rect, position), extent)
    {
        inputs.terrain_problem = Some(problem.to_string());
    }
    if response.dragged()
        && let Some(position) = response.interact_pointer_pos()
    {
        let _ = surface.sample(sample(rect, position));
    }
    if response.drag_stopped() && surface.is_active() {
        if let Some(position) = response.interact_pointer_pos() {
            let _ = surface.sample(sample(rect, position));
        }
        match surface.finish() {
            Ok(stroke) => {
                let brush = StrokeTool::chosen(inputs);
                complete(inputs, terrain, &brush, &stroke, intents);
            }
            Err(problem) => inputs.terrain_problem = Some(problem.to_string()),
        }
    }

    let points: Vec<egui::Pos2> = surface
        .active_samples()
        .map(|sample| {
            egui::pos2(
                rect.left() + sample.x * rect.width(),
                rect.top() + sample.y * rect.height(),
            )
        })
        .collect();
    if points.len() > 1 {
        painter.add(egui::Shape::line(
            points,
            egui::Stroke::new(2.0, theme::role(shell.theme, Semantic::Selection)),
        ));
    }
}

/// What a gesture does, wherever it is drawn.
#[derive(Clone, PartialEq, Debug)]
pub(super) enum StrokeTool {
    /// It changes the ground.
    Ground {
        /// One of [`TOOLS`].
        tool: String,
        /// The layer it paints. Only paint names one: `terrain.stroke.commit` refuses a layer on a
        /// sculpt or hole stroke, and the panel keeps a layer selected whenever the stack has one.
        layer: Option<NodeId>,
    },
    /// It paints or erases plants, at a density that stands in for the brush's strength.
    Foliage { tool: FoliageTool, density: f32 },
}

impl StrokeTool {
    /// The tool the panel has selected.
    pub(super) fn chosen(inputs: &Inputs) -> Self {
        let foliage = &inputs.terrain_foliage;
        if foliage.active {
            return Self::Foliage {
                tool: foliage.tool(),
                density: foliage.density,
            };
        }
        let tool = inputs.terrain_tool.clone();
        let layer = inputs.terrain_layer.filter(|_| tool == "paint");
        Self::Ground { tool, layer }
    }

    /// Why this cannot stroke, when it cannot.
    pub(super) fn refusal(&self) -> Option<&'static str> {
        match self {
            Self::Ground { tool, layer: None } if tool == "paint" => {
                Some("Paint requires a material layer.")
            }
            Self::Foliage { tool, .. } if tool.plant.is_empty() => {
                Some("This installation lists no plants to paint.")
            }
            _ => None,
        }
    }

    /// The stroke this records for one drawn with the shared brush.
    pub(super) fn stroke(&self, drawn: &Stroke) -> Stroke {
        let mut stroke = drawn.clone();
        if let Self::Foliage { density, .. } = self {
            stroke.brush.strength = *density;
        }
        stroke
    }
}

/// Record a finished gesture: one stroke of the ground or of its foliage, or the place of the
/// generator being placed. The panel's field and the viewport both end here.
pub(super) fn complete(
    inputs: &mut Inputs,
    terrain: NodeId,
    brush: &StrokeTool,
    stroke: &Stroke,
    intents: &mut Vec<Intent>,
) {
    inputs.terrain_problem = None;
    if inputs.terrain_author.placing {
        inputs.terrain_author.place(&stroke.samples);
        return;
    }
    if let Some(refusal) = brush.refusal() {
        inputs.terrain_problem = Some(refusal.into());
        return;
    }
    let stroke = brush.stroke(stroke);
    intents.push(match brush {
        StrokeTool::Ground { tool, layer } => {
            let mut arguments = Arguments::new()
                .with("terrain", Value::Text(terrain.to_string()))
                .with("tool", Value::Text(tool.clone()))
                .with("stroke", Value::Bytes(stroke.encode()));
            if let Some(layer) = layer {
                arguments = arguments.with("layer", Value::Text(layer.to_string()));
            }
            Intent::Invoke("terrain.stroke.commit".into(), arguments)
        }
        StrokeTool::Foliage { tool, .. } => Intent::Invoke(
            "foliage.stroke.commit".into(),
            stroke_arguments(terrain, tool, &stroke),
        ),
    });
}

/// The panel's words for [`TOOLS`], in its order.
const TOOL_LABELS: [&str; 6] = ["Raise", "Lower", "Smooth", "Flatten", "Paint", "Hole"];

/// The panel's word for one tool.
pub(super) fn tool_label(tool: &str) -> &'static str {
    TOOLS
        .iter()
        .position(|known| *known == tool)
        .map_or("Terrain", |at| TOOL_LABELS[at])
}

/// What the engine made of the edited terrain, ready to draw.
pub(crate) struct EngineView {
    /// The engine's surface as an image, when it has evaluated this terrain.
    texture: Option<egui::TextureHandle>,
    /// One line: what the engine last evaluated, or why nothing is shown.
    summary: String,
    /// How that line reads.
    role: Semantic,
    /// Regions whose navigation is stale, in metres, and the extent they are over.
    stale: Vec<StaleRegion>,
    extent: f32,
}

/// Resolve the engine's answer for `terrain`, uploading its image once per evaluation.
fn engine_view(
    panels: &mut Panels<'_>,
    ctx: &egui::Context,
    terrain: NodeId,
    palette: Palette,
) -> EngineView {
    let engine = &panels.editor.terrain;
    panels.inputs.terrain_engine_problem = engine.problem().map(str::to_owned);
    let evaluation = engine
        .evaluation()
        .filter(|_| engine.terrain() == Some(terrain));
    let wanted = panels
        .editor
        .edited_terrain_request()
        .filter(|(edited, _)| *edited == terrain)
        .and_then(|(_, request)| request.ok());
    let current = engine.is_current(wanted.as_deref());
    let connected = panels.editor.runtime.is_connected();
    let (summary, role) = engine_summary(evaluation, connected, current);
    let Some(evaluation) = evaluation else {
        panels.inputs.terrain_surface = None;
        return EngineView {
            texture: None,
            summary,
            role,
            stale: Vec::new(),
            extent: 1.0,
        };
    };
    let kept = &mut panels.inputs.terrain_surface;
    let texture = surface_texture(kept, ctx, terrain, evaluation, palette);
    EngineView {
        texture: Some(texture),
        summary,
        role,
        stale: evaluation.stale.clone(),
        extent: evaluation.extent,
    }
}

/// The panel's picture of the engine's surface, and the evaluation it shows.
pub struct SurfaceTexture {
    terrain: NodeId,
    revision: u64,
    palette: Palette,
    texture: egui::TextureHandle,
}

/// The surface as a texture, drawing again only the tiles that changed since it was last asked for,
/// or all of it when the ground's colours did.
fn surface_texture(
    kept: &mut Option<SurfaceTexture>,
    ctx: &egui::Context,
    terrain: NodeId,
    evaluation: &TerrainEvaluation,
    palette: Palette,
) -> egui::TextureHandle {
    let quads = evaluation.quads();
    let usable = kept.take().filter(|kept| {
        kept.terrain == terrain && kept.texture.size() == [quads, quads] && kept.palette == palette
    });
    let mut surface = usable.unwrap_or_else(|| SurfaceTexture {
        terrain,
        revision: evaluation.revision,
        texture: ctx.load_texture(
            "terrain-engine-surface",
            surface_image(evaluation, &palette),
            egui::TextureOptions::NEAREST,
        ),
        palette,
    });
    for tile in evaluation.changed_since(surface.revision) {
        let square = changed_square(evaluation, tile);
        surface.texture.set_partial(
            square.corner,
            square_image(evaluation, &square, &surface.palette),
            egui::TextureOptions::NEAREST,
        );
    }
    surface.revision = evaluation.revision;
    let texture = surface.texture.clone();
    *kept = Some(surface);
    texture
}

/// Pixels of the surface's picture.
#[derive(Debug, PartialEq, Eq)]
struct Square {
    corner: [usize; 2],
    size: [usize; 2],
}

/// The pixels a changed tile changes: its own quads, and the line before them along each axis, whose
/// slope is measured to the tile's first samples.
fn changed_square(evaluation: &TerrainEvaluation, tile: usize) -> Square {
    let (x, z) = evaluation.tile_corner(tile);
    let corner = [x.saturating_sub(1), z.saturating_sub(1)];
    let end = |first: usize| (first + TILE_QUADS).min(evaluation.quads());
    Square {
        corner,
        size: [end(x) - corner[0], end(z) - corner[1]],
    }
}

/// The status line: what the engine evaluated, whether it is still the document's stack, and why
/// nothing is drawn when nothing is.
pub(crate) fn engine_summary(
    evaluation: Option<&TerrainEvaluation>,
    connected: bool,
    current: bool,
) -> (String, Semantic) {
    let Some(evaluation) = evaluation else {
        return if connected {
            (
                "Waiting for the engine to evaluate the terrain.".into(),
                Semantic::SecondaryText,
            )
        } else {
            (
                "No engine attached. Modifiers are recorded; the engine evaluates them when it connects."
                    .into(),
                Semantic::SecondaryText,
            )
        };
    };
    let holes = evaluation.rendered_hole_quads;
    let mut summary = format!(
        "Engine surface {}: {} triangles, {holes} holes cut from rendering and collision",
        evaluation.generation, evaluation.rendered_triangles
    );
    if !current {
        summary.push_str(" (updating)");
    }
    if evaluation.stale.is_empty() {
        (summary, Semantic::Live)
    } else {
        let _ = write!(
            summary,
            ". Navigation stale in {} region{} until it is rebaked",
            evaluation.stale.len(),
            if evaluation.stale.len() == 1 { "" } else { "s" }
        );
        (summary, Semantic::Warning)
    }
}

/// The engine's lattice as an image, one pixel per quad, rows along x.
fn surface_image(evaluation: &TerrainEvaluation, palette: &Palette) -> egui::ColorImage {
    let quads = evaluation.quads();
    square_image(
        evaluation,
        &Square {
            corner: [0, 0],
            size: [quads, quads],
        },
        palette,
    )
}

fn square_image(
    evaluation: &TerrainEvaluation,
    square: &Square,
    palette: &Palette,
) -> egui::ColorImage {
    let ([left, top], [width, height]) = (square.corner, square.size);
    let mut pixels = Vec::with_capacity(width * height);
    for z in top..top + height {
        pixels.extend((left..left + width).map(|x| quad_colour(evaluation, palette, x, z)));
    }
    egui::ColorImage::new(square.size, pixels)
}

/// Flat ground's grey, against which a ground's colour is lit.
const FLAT_GREY: f32 = 176.0;

/// One quad's pixel: a hillshade lit from the north-west, coloured by its texel's painted layers, and
/// transparent where a hole is cut so the field's sunken well shows through.
#[expect(
    clippy::cast_precision_loss,
    clippy::cast_possible_truncation,
    clippy::cast_sign_loss,
    reason = "pixel arithmetic over a lattice of at most 1025 samples, clamped to 0..=255"
)]
fn quad_colour(
    evaluation: &TerrainEvaluation,
    palette: &Palette,
    x: usize,
    z: usize,
) -> egui::Color32 {
    let quads = evaluation.quads();
    let at = z * quads + x;
    if evaluation.holes[at] != 0 {
        return egui::Color32::TRANSPARENT;
    }
    let spacing = evaluation.extent / quads as f32;
    let (x32, z32) = (x as u32, z as u32);
    let here = evaluation.height(x32, z32);
    let dx = evaluation.height(x32 + 1, z32) - here;
    let dz = evaluation.height(x32, z32 + 1) - here;
    let normal = [-dx / spacing, 1.0, -dz / spacing];
    let length = (normal[0] * normal[0] + 1.0 + normal[2] * normal[2]).sqrt();
    let light = [-0.5_f32, 0.707, -0.5];
    let lit = ((normal[0] * light[0] + normal[1] * light[1] + normal[2] * light[2]) / length)
        .clamp(0.0, 1.0);
    let grey = 70.0 + 150.0 * lit;
    let lit = |colour: [f32; 3]| colour.map(|channel| channel * grey / FLAT_GREY);
    let mut colour = palette.base.map_or([grey; 3], lit);
    let texel = evaluation.texels[at];
    for slot in 0..4 {
        let (layer, weight) = (texel[slot], f32::from(texel[4 + slot]) / 255.0);
        if layer == 0 || weight == 0.0 {
            continue;
        }
        let painted = palette.layer(layer);
        for (under, over) in colour.iter_mut().zip(lit(painted.colour)) {
            *under += (over - *under) * weight * painted.cover;
        }
    }
    let [red, green, blue] = colour.map(|channel| channel.clamp(0.0, 255.0) as u8);
    egui::Color32::from_rgb(red, green, blue)
}

/// A thin outline around each region whose navigation is stale.
fn draw_stale(painter: &egui::Painter, rect: egui::Rect, view: &EngineView, colour: egui::Color32) {
    let to_screen = |x: f32, z: f32| {
        egui::pos2(
            rect.left() + (x / view.extent) * rect.width(),
            rect.top() + (z / view.extent) * rect.height(),
        )
    };
    for region in &view.stale {
        painter.rect_stroke(
            egui::Rect::from_two_pos(
                to_screen(region.min_x, region.min_z),
                to_screen(region.max_x, region.max_z),
            ),
            0.0,
            egui::Stroke::new(1.0, colour),
            egui::StrokeKind::Inside,
        );
    }
}

fn sample(rect: egui::Rect, position: egui::Pos2) -> Sample {
    Sample::new(
        ((position.x - rect.left()) / rect.width()).clamp(0.0, 1.0),
        ((position.y - rect.top()) / rect.height()).clamp(0.0, 1.0),
        1.0,
    )
    .expect("a clamped finite pointer position")
}

fn draw_grid(painter: &egui::Painter, rect: egui::Rect, colour: egui::Color32) {
    for fraction in [0.125_f32, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875] {
        let x = egui::lerp(rect.x_range(), fraction);
        let y = egui::lerp(rect.y_range(), fraction);
        painter.line_segment(
            [egui::pos2(x, rect.top()), egui::pos2(x, rect.bottom())],
            egui::Stroke::new(1.0, colour),
        );
        painter.line_segment(
            [egui::pos2(rect.left(), y), egui::pos2(rect.right(), y)],
            egui::Stroke::new(1.0, colour),
        );
    }
}

#[cfg(test)]
mod tests {
    use super::super::terrain_ground::GroundColour;
    use super::*;

    fn evaluation(holes: Vec<u8>, texels: Vec<[u8; 8]>, stale: usize) -> TerrainEvaluation {
        TerrainEvaluation {
            generation: 4,
            edge: 3,
            extent: 128.0,
            height_min: -512.0,
            height_max: 1536.0,
            rendered_triangles: 6,
            rendered_hole_quads: 1,
            collision_holes: 1,
            stale: vec![
                StaleRegion {
                    min_x: 0.0,
                    min_z: 0.0,
                    max_x: 64.0,
                    max_z: 64.0,
                };
                stale
            ],
            heights: vec![16384; 9],
            texels,
            holes,
            revision: 1,
            tile_revisions: vec![1],
        }
    }

    /// Two tiles along each edge, with ground that slopes everywhere and a painted, holed corner.
    fn two_tiles() -> TerrainEvaluation {
        let mut ground = evaluation(vec![0; 128 * 128], vec![[0; 8]; 128 * 128], 0);
        ground.edge = 129;
        ground.heights = (0..129_u16 * 129).map(|at| at.wrapping_mul(37)).collect();
        ground.texels[70 * 128 + 70] = [1, 0, 0, 0, 200, 0, 0, 0];
        ground.holes[90 * 128 + 90] = 1;
        ground.tile_revisions = vec![1; 4];
        ground
    }

    #[test]
    fn redrawing_the_changed_tiles_gives_the_picture_drawn_whole() {
        let mut ground = two_tiles();
        let mut picture = surface_image(&ground, &Palette::default());
        // The last tile's samples, its first row and column shared with the tiles before it.
        for z in 64..129 {
            for x in 64..129 {
                ground.heights[z * 129 + x] ^= 0x1F0;
            }
        }
        ground.holes[64 * 128 + 64] = 1;
        ground.tile_revisions[3] = 2;
        for tile in ground.changed_since(1) {
            let square = changed_square(&ground, tile);
            let patch = square_image(&ground, &square, &Palette::default());
            for (row, pixels) in patch.pixels.chunks_exact(square.size[0]).enumerate() {
                let start = (square.corner[1] + row) * 128 + square.corner[0];
                picture.pixels[start..start + pixels.len()].copy_from_slice(pixels);
            }
        }
        assert_eq!(picture, surface_image(&ground, &Palette::default()));
    }

    #[test]
    fn a_changed_tile_redraws_its_quads_and_the_line_before_them() {
        let ground = two_tiles();
        let square = |corner, size| Square { corner, size };
        assert_eq!(changed_square(&ground, 0), square([0, 0], [64, 64]));
        assert_eq!(changed_square(&ground, 3), square([63, 63], [65, 65]));
    }

    #[test]
    fn the_surface_texture_is_kept_and_replaced_only_for_another_terrain_or_size() {
        let ctx = egui::Context::default();
        let (here, there) = (NodeId::from_u128(1), NodeId::from_u128(2));
        let mut ground = two_tiles();
        let mut kept = None;
        let plain = Palette::default();
        let first = surface_texture(&mut kept, &ctx, here, &ground, plain.clone()).id();
        ground.revision = 2;
        ground.tile_revisions[1] = 2;
        assert_eq!(
            surface_texture(&mut kept, &ctx, here, &ground, plain.clone()).id(),
            first
        );
        assert_eq!(kept.as_ref().map(|kept| kept.revision), Some(2));
        let other = surface_texture(&mut kept, &ctx, there, &ground, plain.clone()).id();
        assert_ne!(other, first);
        let small = evaluation(vec![0; 4], vec![[0; 8]; 4], 0);
        let resized = surface_texture(&mut kept, &ctx, there, &small, plain.clone());
        assert_ne!(resized.id(), other);
        assert_eq!(resized.size(), [2, 2]);
    }

    #[test]
    fn the_engine_surface_is_transparent_where_a_hole_is_cut_and_tinted_where_painted() {
        let base = [0, 0, 0, 0, 255, 0, 0, 0];
        let painted = [2, 0, 0, 0, 255, 0, 0, 0];
        let image = surface_image(
            &evaluation(vec![0, 1, 0, 0], vec![base, base, painted, base], 0),
            &Palette::default(),
        );
        assert_eq!(image.size, [2, 2]);
        assert_eq!(image.pixels[1], egui::Color32::TRANSPARENT);
        assert_eq!(image.pixels[0].a(), 255);
        // Flat ground is one grey; the painted quad is not that grey.
        let grey = image.pixels[0];
        assert_eq!(grey.r(), grey.g());
        assert_ne!(image.pixels[2], grey);
        assert_eq!(image.pixels[3], grey);
    }

    #[test]
    fn flat_ground_is_the_colour_of_what_it_is_painted_with() {
        let (grass, sand) = ([70.0, 96.0, 40.0], [170.0, 150.0, 120.0]);
        let palette = Palette {
            base: Some(grass),
            layers: vec![GroundColour {
                colour: sand,
                cover: 1.0,
            }],
        };
        let bare = [0, 0, 0, 0, 255, 0, 0, 0];
        let painted = [1, 0, 0, 0, 255, 0, 0, 0];
        let ground = evaluation(vec![0; 4], vec![bare, painted, bare, bare], 0);
        let image = surface_image(&ground, &palette);
        for (pixel, colour) in [(0, grass), (1, sand)] {
            let shown = image.pixels[pixel].to_array();
            for channel in 0..3 {
                let apart = (f32::from(shown[channel]) - colour[channel]).abs();
                assert!(apart <= 1.5, "{shown:?} is not {colour:?}");
            }
        }
        // Another ground's colours are another picture of the same evaluation.
        let ctx = egui::Context::default();
        let (mut kept, terrain) = (None, NodeId::from_u128(1));
        let first = surface_texture(&mut kept, &ctx, terrain, &ground, Palette::default()).id();
        let second = surface_texture(&mut kept, &ctx, terrain, &ground, palette.clone()).id();
        let third = surface_texture(&mut kept, &ctx, terrain, &ground, palette).id();
        assert_ne!(first, second);
        assert_eq!(second, third);
    }

    #[test]
    fn the_status_line_says_what_the_engine_evaluated_and_what_is_stale() {
        let (summary, role) = engine_summary(None, false, false);
        assert!(summary.contains("No engine attached"), "{summary}");
        assert_eq!(role, Semantic::SecondaryText);
        let (summary, _) = engine_summary(None, true, false);
        assert!(summary.contains("Waiting for the engine"), "{summary}");

        let base = [0, 0, 0, 0, 255, 0, 0, 0];
        let clean = evaluation(vec![0, 1, 0, 0], vec![base; 4], 0);
        let (summary, role) = engine_summary(Some(&clean), true, true);
        assert!(summary.contains("6 triangles, 1 holes"), "{summary}");
        assert!(!summary.contains("updating"), "{summary}");
        assert_eq!(role, Semantic::Live);

        let stale = evaluation(vec![0; 4], vec![base; 4], 2);
        let (summary, role) = engine_summary(Some(&stale), true, false);
        assert!(summary.contains("(updating)"), "{summary}");
        assert!(
            summary.contains("Navigation stale in 2 regions"),
            "{summary}"
        );
        assert_eq!(role, Semantic::Warning);
    }
}
