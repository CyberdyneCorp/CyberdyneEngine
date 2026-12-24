// SPDX-License-Identifier: MIT
//! The terrain panel's forms for what is authored by number rather than by a stroke: the terrain's
//! size, its generator modifiers, and an imported heightmap.
//!
//! The generator forms are read from [`GENERATORS`], which the commands are built from too, so a
//! parameter exists in the panel, the command and the range check or in none of them.

use std::collections::BTreeMap;

use cy_editor_commands::Arguments;
use cy_editor_core::brush::Stroke;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_interface::specialised::painting::Sample;
use cy_editor_services::terrain::{
    MAX_EXTENT, MAX_TILES, TerrainLayer, TerrainModifier, TerrainSize, TerrainStack,
};
use cy_editor_services::terrain_generators::{
    GENERATORS, Generator, Parameter, Placement, generator,
};
use cy_editor_services::terrain_heightmap::SAMPLE_FORMATS;

use super::Intent;

/// The most points a drawn road keeps: enough to follow a gesture, few enough to edit by hand.
const DRAWN_POINTS: usize = 24;

/// The forms' unsent values.
pub struct AuthorInputs {
    /// A size being typed, until it is applied.
    size: Option<TerrainSize>,
    /// The generator the add form shows, by its place in [`GENERATORS`].
    generator: usize,
    /// Values given in the add form, by command and parameter; the default where absent.
    values: BTreeMap<(&'static str, &'static str), f64>,
    /// The add form's crater centre or road points, as the command takes them.
    positions: String,
    /// The add form's road height; empty levels to the ground.
    height: String,
    /// Whether the next gesture on the surface places the generator instead of a brush stroke.
    pub placing: bool,
    /// The modifier whose parameters are shown.
    open: Option<NodeId>,
    /// A parameter being dragged or typed, committed once when the gesture ends.
    pending: Option<(NodeId, &'static str, String)>,
    heightmap: HeightmapForm,
}

struct HeightmapForm {
    source: String,
    resolution: i64,
    format: &'static str,
    sample_metres: f32,
    height_min: f32,
    height_max: f32,
}

impl Default for AuthorInputs {
    fn default() -> Self {
        Self {
            size: None,
            generator: 0,
            values: BTreeMap::new(),
            positions: String::new(),
            height: String::new(),
            placing: false,
            open: None,
            pending: None,
            // Starting values, not guesses about a file: every one is shown and sent.
            heightmap: HeightmapForm {
                source: String::new(),
                resolution: 513,
                format: SAMPLE_FORMATS[0],
                sample_metres: 1.0,
                height_min: 0.0,
                height_max: 100.0,
            },
        }
    }
}

impl AuthorInputs {
    /// Show a generator modifier's parameters, as clicking its name does.
    pub const fn show(&mut self, modifier: NodeId) {
        self.open = Some(modifier);
    }

    /// The generator modifier whose parameters are shown.
    #[must_use]
    pub const fn shown(&self) -> Option<NodeId> {
        self.open
    }

    /// Show no modifier's parameters.
    pub const fn show_none(&mut self) {
        self.open = None;
    }

    /// The value the add form has for one of a generator's parameters.
    pub(super) fn chosen(&self, generator: &Generator, parameter: &Parameter) -> Value {
        let value = self
            .values
            .get(&(generator.command, parameter.name))
            .copied()
            .unwrap_or(parameter.default);
        parameter.value(value)
    }

    /// Take a finished gesture as the add form's position. A crater stands where it ended.
    pub fn place(&mut self, samples: &[Sample]) {
        self.placing = false;
        self.positions = match GENERATORS[self.generator].placement {
            Placement::Everywhere => return,
            Placement::Centre => positions_text(samples.last().into_iter()),
            Placement::Path => {
                let step = samples.len().div_ceil(DRAWN_POINTS).max(1);
                let last = samples.len().saturating_sub(1);
                positions_text(
                    samples
                        .iter()
                        .enumerate()
                        .filter(|(at, _)| at % step == 0 || *at == last)
                        .map(|(_, sample)| sample),
                )
            }
        };
    }
}

fn positions_text<'a>(samples: impl Iterator<Item = &'a Sample>) -> String {
    samples
        .map(|sample| format!("{:.5} {:.5}", sample.x, sample.y))
        .collect::<Vec<_>>()
        .join("; ")
}

/// The sections above the brush: how large the terrain is, and what ground it starts from.
pub(super) fn ground(
    ui: &mut egui::Ui,
    inputs: &mut AuthorInputs,
    terrain: NodeId,
    stack: &TerrainStack,
    intents: &mut Vec<Intent>,
) {
    egui::CollapsingHeader::new("Terrain size")
        .id_salt("terrain-size")
        .show(ui, |ui| size(ui, inputs, terrain, stack.size, intents));
    egui::CollapsingHeader::new("Import heightmap")
        .id_salt("terrain-heightmap")
        .show(ui, |ui| {
            heightmap(ui, &mut inputs.heightmap, terrain, intents);
        });
}

fn size(
    ui: &mut egui::Ui,
    inputs: &mut AuthorInputs,
    terrain: NodeId,
    recorded: TerrainSize,
    intents: &mut Vec<Intent>,
) {
    let mut wanted = inputs.size.unwrap_or(recorded);
    row(
        ui,
        "Extent",
        egui::DragValue::new(&mut wanted.extent)
            .range(1.0..=MAX_EXTENT)
            .suffix(" m"),
    );
    row(
        ui,
        "Tiles per edge",
        egui::DragValue::new(&mut wanted.tiles).range(1..=MAX_TILES),
    );
    ui.label(format!("{} m between samples", spacing(wanted)));
    inputs.size = (wanted != recorded).then_some(wanted);
    if ui
        .add_enabled(wanted != recorded, egui::Button::new("Resize terrain"))
        .clicked()
    {
        inputs.size = None;
        intents.push(Intent::Invoke(
            "terrain.resize".into(),
            on(terrain)
                .with("extent", Value::Float(wanted.extent))
                .with("tiles", Value::Int(wanted.tiles)),
        ));
    }
}

#[expect(
    clippy::cast_precision_loss,
    reason = "a terrain has at most 1024 quads along an edge"
)]
fn spacing(size: TerrainSize) -> f32 {
    size.extent / (size.tiles * 64) as f32
}

fn heightmap(
    ui: &mut egui::Ui,
    form: &mut HeightmapForm,
    terrain: NodeId,
    intents: &mut Vec<Intent>,
) {
    ui.add(egui::TextEdit::singleline(&mut form.source).hint_text("terrain/island.r16"));
    row(
        ui,
        "Samples per edge",
        egui::DragValue::new(&mut form.resolution).range(65..=1025),
    );
    egui::ComboBox::from_id_salt("terrain-heightmap-format")
        .selected_text(form.format)
        .show_ui(ui, |ui| {
            for format in SAMPLE_FORMATS {
                ui.selectable_value(&mut form.format, format, format);
            }
        });
    for (label, value) in [
        ("Sample spacing", &mut form.sample_metres),
        ("Lowest height", &mut form.height_min),
        ("Highest height", &mut form.height_max),
    ] {
        row(ui, label, egui::DragValue::new(value).suffix(" m"));
    }
    let named = !form.source.trim().is_empty();
    if ui
        .add_enabled(named, egui::Button::new("Import and size terrain"))
        .on_hover_text("Replaces the ground beneath the modifiers and sizes the terrain to it.")
        .clicked()
    {
        intents.push(Intent::Invoke(
            "terrain.heightmap.import".into(),
            on(terrain)
                .with("source", Value::Text(form.source.clone()))
                .with("resolution", Value::Int(form.resolution))
                .with("sample-format", Value::Text(form.format.into()))
                .with("sample-metres", Value::Float(form.sample_metres))
                .with("height-min", Value::Float(form.height_min))
                .with("height-max", Value::Float(form.height_max)),
        ));
    }
}

/// The form that adds a generator modifier.
pub(super) fn add_generator(
    ui: &mut egui::Ui,
    inputs: &mut AuthorInputs,
    terrain: NodeId,
    layer: Option<NodeId>,
    intents: &mut Vec<Intent>,
) {
    egui::CollapsingHeader::new("Add generator")
        .id_salt("terrain-generator")
        .show(ui, |ui| {
            ui.horizontal_wrapped(|ui| {
                for (at, generator) in GENERATORS.iter().enumerate() {
                    if ui
                        .selectable_value(&mut inputs.generator, at, generator.label)
                        .on_hover_text(generator.description)
                        .changed()
                    {
                        inputs.positions.clear();
                        inputs.placing = false;
                    }
                }
            });
            let generator = &GENERATORS[inputs.generator];
            add_parameters(ui, inputs, generator);
            position_fields(ui, inputs, generator);
            if ui.button(format!("Add {}", generator.label)).clicked() {
                intents.push(Intent::Invoke(
                    generator.command.into(),
                    added(inputs, generator, terrain, layer),
                ));
            }
        });
}

/// The add form's fields for a generator's numbers.
pub(super) fn add_parameters(
    ui: &mut egui::Ui,
    inputs: &mut AuthorInputs,
    generator: &'static Generator,
) {
    for parameter in generator.parameters {
        let value = inputs
            .values
            .entry((generator.command, parameter.name))
            .or_insert(parameter.default);
        row(ui, parameter.label, drag(parameter, value)).on_hover_text(parameter.description);
    }
}

fn position_fields(ui: &mut egui::Ui, inputs: &mut AuthorInputs, generator: &Generator) {
    let hint = match generator.placement {
        Placement::Everywhere => return,
        Placement::Centre => "0.5 0.5",
        Placement::Path => "0.1 0.5; 0.9 0.5",
    };
    ui.add(egui::TextEdit::singleline(&mut inputs.positions).hint_text(hint));
    ui.toggle_value(&mut inputs.placing, "Place on the surface")
        .on_hover_text("The next gesture on the terrain surface sets the position.");
    if generator.placement == Placement::Path {
        ui.add(
            egui::TextEdit::singleline(&mut inputs.height)
                .hint_text("Height in metres, or the ground"),
        );
    }
}

/// The add form as the command's arguments.
fn added(
    inputs: &AuthorInputs,
    generator: &Generator,
    terrain: NodeId,
    layer: Option<NodeId>,
) -> Arguments {
    let mut arguments = on(terrain);
    for parameter in generator.parameters {
        arguments = arguments.with(parameter.name, inputs.chosen(generator, parameter));
    }
    let positions = Value::Text(inputs.positions.clone());
    match generator.placement {
        Placement::Everywhere => arguments,
        Placement::Centre => arguments.with("at", positions),
        Placement::Path => arguments
            .with("points", positions)
            .with("height", Value::Text(inputs.height.clone()))
            .with(
                "layer",
                Value::Text(layer.map_or_else(String::new, |layer| layer.to_string())),
            ),
    }
}

/// A modifier's name in the stack; a generator's opens its parameters.
pub(super) fn modifier_name(
    ui: &mut egui::Ui,
    inputs: &mut AuthorInputs,
    modifier: &TerrainModifier,
) {
    let hover = format!(
        "{} · {} samples · {}",
        modifier.kind, modifier.sample_count, modifier.id
    );
    if generator(&modifier.kind).is_none() {
        ui.label(&modifier.name).on_hover_text(hover);
        return;
    }
    let open = inputs.open == Some(modifier.id);
    if ui
        .selectable_label(open, &modifier.name)
        .on_hover_text(hover)
        .clicked()
    {
        inputs.open = (!open).then_some(modifier.id);
        inputs.pending = None;
    }
}

/// The open modifier's parameters, each committed once when its gesture ends.
pub(super) fn modifier_parameters(
    ui: &mut egui::Ui,
    inputs: &mut AuthorInputs,
    modifier: &TerrainModifier,
    layers: &[TerrainLayer],
    intents: &mut Vec<Intent>,
) {
    let Some(generator) = generator(&modifier.kind).filter(|_| inputs.open == Some(modifier.id))
    else {
        return;
    };
    ui.indent(("terrain-modifier", modifier.id), |ui| {
        for parameter in generator.parameters {
            let recorded = modifier.numbers.get(parameter.slot);
            let mut value = pending(inputs, modifier.id, parameter.name)
                .and_then(|text| text.parse().ok())
                .unwrap_or(recorded);
            let response = row(ui, parameter.label, drag(parameter, &mut value))
                .on_hover_text(parameter.description);
            commit(
                inputs,
                modifier.id,
                parameter.name,
                &response,
                value.to_string(),
                intents,
            );
        }
        for (name, label, recorded) in placed(generator, modifier) {
            let mut text = pending(inputs, modifier.id, name).map_or(recorded, str::to_owned);
            let response = row(ui, label, egui::TextEdit::singleline(&mut text));
            commit(inputs, modifier.id, name, &response, text, intents);
        }
        if generator.placement == Placement::Path {
            surface_layer(ui, modifier, layers, intents);
        }
    });
}

/// What a road is surfaced with.
fn surface_layer(
    ui: &mut egui::Ui,
    modifier: &TerrainModifier,
    layers: &[TerrainLayer],
    intents: &mut Vec<Intent>,
) {
    const BASE: &str = "Unpainted ground";
    let mut wanted = modifier.layer;
    let named = layers.iter().find(|layer| Some(layer.id) == wanted);
    egui::ComboBox::new(("terrain-road-layer", modifier.id), "Surface")
        .selected_text(named.map_or(BASE, |layer| layer.name.as_str()))
        .show_ui(ui, |ui| {
            ui.selectable_value(&mut wanted, None, BASE);
            for layer in layers {
                ui.selectable_value(&mut wanted, Some(layer.id), &layer.name)
                    .on_hover_text(&layer.material);
            }
        });
    if wanted != modifier.layer {
        let layer = wanted.map_or_else(String::new, |layer| layer.to_string());
        intents.push(set(modifier.id, "layer", layer));
    }
}

/// One `terrain.modifier.set`.
pub(super) fn set(modifier: NodeId, parameter: &str, value: String) -> Intent {
    Intent::Invoke(
        "terrain.modifier.set".into(),
        Arguments::new()
            .with("modifier", Value::Text(modifier.to_string()))
            .with("parameter", Value::Text(parameter.into()))
            .with("value", Value::Text(value)),
    )
}

/// The parameters a generator takes as text: name, label, and what the modifier records.
fn placed(
    generator: &Generator,
    modifier: &TerrainModifier,
) -> Vec<(&'static str, &'static str, String)> {
    let positions = Stroke::decode(&modifier.stroke)
        .map(|stroke| positions_text(stroke.samples.iter()))
        .unwrap_or_default();
    match generator.placement {
        Placement::Everywhere => Vec::new(),
        Placement::Centre => vec![("at", "Centre", positions)],
        Placement::Path => vec![
            ("points", "Points", positions),
            (
                "height",
                "Height",
                modifier
                    .numbers
                    .height
                    .map_or_else(String::new, |height| height.to_string()),
            ),
        ],
    }
}

fn pending<'a>(inputs: &'a AuthorInputs, modifier: NodeId, name: &str) -> Option<&'a str> {
    inputs
        .pending
        .as_ref()
        .filter(|(node, known, _)| *node == modifier && *known == name)
        .map(|(_, _, value)| value.as_str())
}

/// Hold an edit while it is being made, and send it as one command when it ends, so one drag is
/// one undo entry.
fn commit(
    inputs: &mut AuthorInputs,
    modifier: NodeId,
    name: &'static str,
    response: &egui::Response,
    value: String,
    intents: &mut Vec<Intent>,
) {
    if response.changed() {
        inputs.pending = Some((modifier, name, value));
    }
    let ended = response.drag_stopped() || response.lost_focus();
    if !ended || pending(inputs, modifier, name).is_none() {
        return;
    }
    if let Some((_, _, value)) = inputs.pending.take() {
        intents.push(set(modifier, name, value));
    }
}

fn drag<'a>(parameter: &Parameter, value: &'a mut f64) -> egui::DragValue<'a> {
    let drag = egui::DragValue::new(value).range(parameter.min..=parameter.max);
    if parameter.slot.is_whole() {
        drag.speed(0.1).max_decimals(0)
    } else {
        drag.speed(0.05).max_decimals(3)
    }
}

fn row(ui: &mut egui::Ui, label: &str, widget: impl egui::Widget) -> egui::Response {
    ui.horizontal(|ui| {
        let name = ui.label(label);
        ui.add(widget).labelled_by(name.id)
    })
    .inner
}

fn on(terrain: NodeId) -> Arguments {
    Arguments::new().with("terrain", Value::Text(terrain.to_string()))
}
