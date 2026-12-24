// SPDX-License-Identifier: MIT
//! The terrain modifiers an author describes by numbers rather than by a stroke: noise, erosion,
//! craters and mounds, and roads.
//!
//! Each is one modifier in the same non-destructive stack a brush stroke joins, so it can be
//! disabled, moved under or over later work, undone, and edited after other modifiers exist
//! (`terrain.modifier.set`). [`GENERATORS`] states what each takes and the range the engine accepts;
//! the commands, the panel's form and the checks are all read from it. The engine evaluates them:
//! `src/editor_backend/include/cy/editor/terrain_service.h` has the wire form and the same limits.

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::brush::{Brush, Sample, Stroke};
use cy_editor_core::ids::{FieldId, NodeId, TypeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_documents::schema::DocumentSchema;

use crate::terrain::{
    Bindings, MODIFIER, NewModifier, active, add_modifier, count_children_with, field, named_field,
    node_argument, optional_text, parse_points, require_component, require_layer, require_terrain,
    required_text,
};

/// Heights a road may state, in metres: the range the engine stores.
pub const HEIGHT_RANGE: std::ops::RangeInclusive<f32> = -512.0..=1536.0;
/// The most points one road may have.
pub const MAX_ROAD_POINTS: usize = 256;

/// Which persisted field of the modifier a parameter is kept in.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Slot {
    /// Metres of change, or a strength from 0 to 1.
    Amplitude,
    /// A length in metres: a noise period, a crater radius, a road width.
    Size,
    /// Noise octaves or erosion passes.
    Iterations,
    /// Which hills a noise draws.
    Seed,
    /// Metres beyond a road's edge over which the ground returns to its own height.
    Falloff,
}

impl Slot {
    /// Whether the slot holds a whole number.
    #[must_use]
    pub const fn is_whole(self) -> bool {
        matches!(self, Self::Iterations | Self::Seed)
    }
}

/// One number a generator takes.
#[derive(Clone, Copy, Debug)]
pub struct Parameter {
    /// The command parameter's name.
    pub name: &'static str,
    /// The panel's label.
    pub label: &'static str,
    /// What it means, with its unit.
    pub description: &'static str,
    /// Where it is kept.
    pub slot: Slot,
    /// The value when none is given.
    pub default: f64,
    /// The least the engine accepts.
    pub min: f64,
    /// The most the engine accepts.
    pub max: f64,
}

impl Parameter {
    /// The number as this parameter's command takes it.
    #[must_use]
    pub fn value(&self, number: f64) -> Value {
        whole_or_float(self.slot, number)
    }
}

/// Where a generator stands.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Placement {
    /// Over the whole terrain.
    Everywhere,
    /// Around one point.
    Centre,
    /// Along two or more points.
    Path,
}

/// One kind of generator modifier.
#[derive(Clone, Copy, Debug)]
pub struct Generator {
    /// The persisted modifier kind.
    pub kind: &'static str,
    /// The author-facing name.
    pub label: &'static str,
    /// The command that adds one.
    pub command: &'static str,
    /// What the command says it does.
    pub description: &'static str,
    /// Where it stands.
    pub placement: Placement,
    /// The numbers it takes.
    pub parameters: &'static [Parameter],
}

/// Every generator, in the order the panel lists them.
pub const GENERATORS: [Generator; 4] = [
    Generator {
        kind: "noise",
        label: "Noise",
        command: "terrain.noise.add",
        description: "Adds rolling relief over the whole terrain as one undoable modifier. Its seed keeps the same hills when the modifier is moved in the stack.",
        placement: Placement::Everywhere,
        parameters: &[
            Parameter {
                name: "amplitude",
                label: "Amplitude",
                description: "Metres of relief the coarsest octave adds either way.",
                slot: Slot::Amplitude,
                default: 6.0,
                min: -1000.0,
                max: 1000.0,
            },
            Parameter {
                name: "period",
                label: "Period",
                description: "Metres between the coarsest octave's features.",
                slot: Slot::Size,
                default: 64.0,
                min: 0.1,
                max: 65536.0,
            },
            Parameter {
                name: "octaves",
                label: "Octaves",
                description: "Octaves, each at half the period and amplitude of the one before.",
                slot: Slot::Iterations,
                default: 4.0,
                min: 1.0,
                max: 12.0,
            },
            Parameter {
                name: "seed",
                label: "Seed",
                description: "Which hills. 0 picks a new seed, which is then kept.",
                slot: Slot::Seed,
                default: 0.0,
                min: 0.0,
                max: 4_294_967_295.0,
            },
        ],
    },
    Generator {
        kind: "erosion",
        label: "Erosion",
        command: "terrain.erosion.add",
        description: "Wears the ground beneath it down over the whole terrain as one undoable modifier. Modifiers above it keep their shape.",
        placement: Placement::Everywhere,
        parameters: &[
            Parameter {
                name: "strength",
                label: "Strength",
                description: "How far each pass moves a sample toward its neighbours, from 0 to 1.",
                slot: Slot::Amplitude,
                default: 0.5,
                min: 0.0,
                max: 1.0,
            },
            Parameter {
                name: "passes",
                label: "Passes",
                description: "How many passes run.",
                slot: Slot::Iterations,
                default: 8.0,
                min: 1.0,
                max: 64.0,
            },
        ],
    },
    Generator {
        kind: "crater",
        label: "Crater",
        command: "terrain.crater.add",
        description: "Digs a round crater, or raises a round mound when the amplitude is positive, as one undoable modifier.",
        placement: Placement::Centre,
        parameters: &[
            Parameter {
                name: "radius",
                label: "Radius",
                description: "Metres from the centre to the untouched ground.",
                slot: Slot::Size,
                default: 12.0,
                min: 0.01,
                max: 10000.0,
            },
            Parameter {
                name: "amplitude",
                label: "Amplitude",
                description: "Metres of change at the centre: negative digs, positive raises a mound.",
                slot: Slot::Amplitude,
                default: -4.0,
                min: -1000.0,
                max: 1000.0,
            },
        ],
    },
    Generator {
        kind: "road",
        label: "Road",
        command: "terrain.road.add",
        description: "Levels a road along a smooth curve through two or more points and surfaces it with a material layer, worn at its edges, as one undoable modifier.",
        placement: Placement::Path,
        parameters: &[
            Parameter {
                name: "width",
                label: "Width",
                description: "Metres across the road.",
                slot: Slot::Size,
                default: 6.0,
                min: 0.1,
                max: 1000.0,
            },
            Parameter {
                name: "falloff",
                label: "Falloff",
                description: "Metres beyond each edge over which the ground returns to its own height.",
                slot: Slot::Falloff,
                default: 4.0,
                min: 0.0,
                max: 1000.0,
            },
        ],
    },
];

/// The generator a persisted modifier kind names, or `None` for a brush stroke or a heightmap.
#[must_use]
pub fn generator(kind: &str) -> Option<&'static Generator> {
    GENERATORS.iter().find(|generator| generator.kind == kind)
}

/// The numbers a generator modifier persists. Which a kind reads is [`Generator::parameters`].
#[derive(Clone, PartialEq, Debug, Default)]
pub struct Numbers {
    /// [`Slot::Amplitude`].
    pub amplitude: f32,
    /// [`Slot::Size`].
    pub size: f32,
    /// [`Slot::Iterations`].
    pub iterations: i64,
    /// [`Slot::Seed`].
    pub seed: i64,
    /// A road's stated height, or `None` to stand on the ground under its points.
    pub height: Option<f32>,
    /// [`Slot::Falloff`], or `None` for a road recorded before roads had one. That road is level
    /// along its centre line only, and keeps the ground it was authored with until it is given one.
    pub falloff: Option<f32>,
}

impl Numbers {
    /// The value in a slot.
    #[must_use]
    #[expect(
        clippy::cast_precision_loss,
        reason = "iterations and seeds are bounded to 32 bits, which f64 holds exactly"
    )]
    pub fn get(&self, slot: Slot) -> f64 {
        match slot {
            Slot::Amplitude => f64::from(self.amplitude),
            Slot::Size => f64::from(self.size),
            Slot::Iterations => self.iterations as f64,
            Slot::Seed => self.seed as f64,
            Slot::Falloff => f64::from(self.falloff.unwrap_or(0.0)),
        }
    }

    #[expect(
        clippy::cast_possible_truncation,
        reason = "the value was checked against the parameter's range"
    )]
    fn put(&mut self, slot: Slot, value: f64) {
        match slot {
            Slot::Amplitude => self.amplitude = value as f32,
            Slot::Size => self.size = value as f32,
            Slot::Iterations => self.iterations = value as i64,
            Slot::Seed => self.seed = value as i64,
            Slot::Falloff => self.falloff = Some(value as f32),
        }
    }
}

/// The persisted fields the numbers are kept in. Declared when the first generator is recorded, so
/// a document that has none is unchanged.
#[derive(Clone, Copy)]
struct NumberFields {
    amplitude: FieldId,
    size: FieldId,
    iterations: FieldId,
    seed: FieldId,
    has_height: FieldId,
    height: FieldId,
    falloff: FieldId,
}

impl NumberFields {
    fn declare(schema: &mut DocumentSchema, modifier: TypeId) -> Self {
        let mut declare =
            |name, kind, description| field(schema, modifier, name, kind, description);
        Self {
            amplitude: declare(
                "amplitude",
                ValueKind::Float,
                "Metres of change for noise and craters; strength from 0 to 1 for erosion.",
            ),
            size: declare(
                "size",
                ValueKind::Float,
                "Metres: a noise period, a crater radius or a road width.",
            ),
            iterations: declare(
                "iterations",
                ValueKind::Int,
                "Noise octaves or erosion passes.",
            ),
            seed: declare("seed", ValueKind::Int, "Which hills a noise draws."),
            has_height: declare(
                "has_height",
                ValueKind::Bool,
                "Whether a road levels to its height rather than the ground under it.",
            ),
            height: declare("height", ValueKind::Float, "Metres a road levels to."),
            falloff: declare(
                "falloff",
                ValueKind::Float,
                "Metres beyond a road's edge over which the ground returns to its own height.",
            ),
        }
    }

    fn all(&self, numbers: &Numbers) -> Vec<(FieldId, Value)> {
        let falloff = numbers
            .falloff
            .map(|falloff| (self.falloff, Value::Float(falloff)));
        [
            (self.amplitude, Value::Float(numbers.amplitude)),
            (self.size, Value::Float(numbers.size)),
            (self.iterations, Value::Int(numbers.iterations)),
            (self.seed, Value::Int(numbers.seed)),
            (self.has_height, Value::Bool(numbers.height.is_some())),
            (self.height, Value::Float(numbers.height.unwrap_or(0.0))),
        ]
        .into_iter()
        .chain(falloff)
        .collect()
    }

    const fn slot(&self, slot: Slot) -> FieldId {
        match slot {
            Slot::Amplitude => self.amplitude,
            Slot::Size => self.size,
            Slot::Iterations => self.iterations,
            Slot::Seed => self.seed,
            Slot::Falloff => self.falloff,
        }
    }
}

/// The numbers a modifier node records; zeros for one that records none.
pub(crate) fn read_numbers(document: &Document, node: NodeId) -> Numbers {
    let value = |name| named_field(document, node, MODIFIER, name);
    let float = |name| match value(name) {
        Some(Value::Float(value)) => *value,
        _ => 0.0,
    };
    let whole = |name| match value(name) {
        Some(Value::Int(value)) => *value,
        _ => 0,
    };
    Numbers {
        amplitude: float("amplitude"),
        size: float("size"),
        iterations: whole("iterations"),
        seed: whole("seed"),
        height: (value("has_height") == Some(&Value::Bool(true))).then(|| float("height")),
        falloff: value("falloff").is_some().then(|| float("falloff")),
    }
}

/// A seed for a noise nobody chose one for: from the modifier's own identity, so replaying the
/// document keeps the hills, and never zero, which would tie them to the stack position.
fn fresh_seed(modifier: NodeId, previous: i64) -> i64 {
    let identity = modifier.as_u128();
    let folded = (0..4)
        .map(|word| u32::try_from((identity >> (word * 32)) & 0xFFFF_FFFF).unwrap_or(0))
        .fold(0, |folded, word| folded ^ word);
    let next = folded.wrapping_add(
        u32::try_from(previous)
            .unwrap_or(0)
            .wrapping_mul(0x9E37_79B1),
    );
    i64::from(next.max(1))
}

/// Register the generator commands.
pub fn register(registry: &mut Registry) -> Result<()> {
    for generator in &GENERATORS {
        registry.register(add(generator))?;
    }
    registry.register(set())
}

fn add(generator: &'static Generator) -> Command {
    let mut metadata = Metadata::new(
        generator.command,
        format!("Add Terrain {}", generator.label),
        "Terrain",
        generator.description,
        EffectClass::ReversibleMutation,
    )
    .with(required_text(
        "terrain",
        "Stable identity of the terrain root.",
    ));
    metadata = match generator.placement {
        Placement::Everywhere => metadata,
        Placement::Centre => metadata.with(required_text(
            "at",
            "The centre as \"x y\", each from 0 to 1 across the terrain.",
        )),
        Placement::Path => metadata
            .with(required_text(
                "points",
                "The road's points as \"x y\" separated by semicolons, each from 0 to 1 across the terrain.",
            ))
            .with(optional_text(
                "height",
                "Metres the road levels to; the ground under its points when omitted.",
            ))
            .with(optional_text(
                "layer",
                "Stable material-layer identity the road is surfaced with; the base layer when omitted.",
            )),
    };
    for parameter in generator.parameters {
        metadata = metadata.with(ParameterSpec::optional(
            parameter.name,
            if parameter.slot.is_whole() {
                ValueKind::Int
            } else {
                ValueKind::Float
            },
            parameter.description,
            whole_or_float(parameter.slot, parameter.default),
        ));
    }
    Command::new(metadata, move |context, arguments| {
        run_add(context, arguments, generator)
    })
}

#[expect(
    clippy::cast_possible_truncation,
    reason = "the number is the table's own default or was checked against its range"
)]
fn whole_or_float(slot: Slot, value: f64) -> Value {
    if slot.is_whole() {
        Value::Int(value as i64)
    } else {
        Value::Float(value as f32)
    }
}

fn run_add(
    context: &mut dyn CommandContext,
    arguments: &Arguments,
    generator: &'static Generator,
) -> Result<Outcome> {
    let document_id = active(context)?;
    let terrain = node_argument(arguments, "terrain")?;
    let mut numbers = Numbers::default();
    for parameter in generator.parameters {
        let value = match arguments.get(parameter.name) {
            #[expect(
                clippy::cast_precision_loss,
                reason = "a whole number past 2^53 is far outside every range checked next"
            )]
            Some(Value::Int(value)) => *value as f64,
            Some(Value::Float(value)) => f64::from(*value),
            _ => parameter.default,
        };
        numbers.put(parameter.slot, checked(generator, parameter, value)?);
    }
    let points = match generator.placement {
        Placement::Everywhere => Vec::new(),
        Placement::Centre => positions(generator, arguments.text("at").unwrap_or_default())?,
        Placement::Path => positions(generator, arguments.text("points").unwrap_or_default())?,
    };
    numbers.height = stated_height(arguments.text("height").unwrap_or_default())?;
    let layer = arguments.text("layer").unwrap_or_default().to_string();

    let actor = context.actor();
    let document = context
        .document_mut(document_id)
        .ok_or_else(|| Problem::not_found("the active document"))?;
    let bindings = Bindings::declare(document.schema_mut());
    require_terrain(document, terrain, bindings)?;
    let layer = require_layer(document, bindings, terrain, &layer)?;
    let component = bindings.modifier.component;
    let fields = NumberFields::declare(document.schema_mut(), component);
    let order = count_children_with(document, terrain, component);
    let seeded = generator
        .parameters
        .iter()
        .any(|known| known.slot == Slot::Seed);
    let modifier = document.with_transaction(
        format!("Add terrain {}", generator.label.to_lowercase()),
        actor,
        |document| {
            let modifier = add_modifier(
                document,
                bindings,
                terrain,
                order,
                NewModifier {
                    kind: generator.kind,
                    name: label(generator, &numbers),
                    layer,
                    brush: Brush::default(),
                    stroke: encode_positions(points),
                    extra: fields.all(&numbers),
                },
            )?;
            if seeded && numbers.seed == 0 {
                let seed = Value::Int(fresh_seed(modifier, 0));
                document.set_field(modifier, component, fields.seed, seed)?;
            }
            Ok(modifier)
        },
    )?;
    Ok(
        Outcome::new(format!("Added terrain {}", generator.label.to_lowercase()))
            .with("modifier", Value::Text(modifier.to_string())),
    )
}

/// A crater whose amplitude is positive is a mound, and is called one.
fn label(generator: &Generator, numbers: &Numbers) -> String {
    if generator.kind == "crater" && numbers.amplitude > 0.0 {
        "Mound".into()
    } else {
        generator.label.into()
    }
}

/// Refuse a number the engine would refuse, naming the range.
#[expect(
    clippy::cast_possible_truncation,
    reason = "a number too large for f32 becomes infinite, which no range contains"
)]
fn checked(generator: &Generator, parameter: &Parameter, value: f64) -> Result<f64> {
    let whole = parameter.slot.is_whole();
    // A number is stored as f32, so the limits are compared as f32 too: 0.1 given back as f32 is a
    // rounding error away from the 0.1 written here.
    let within = if whole {
        value.fract() == 0.0 && (parameter.min..=parameter.max).contains(&value)
    } else {
        (parameter.min as f32..=parameter.max as f32).contains(&(value as f32))
    };
    if within {
        return Ok(value);
    }
    Err(Problem::new(
        format!("set a terrain {}", generator.label.to_lowercase()),
        format!("{} {value} is out of range", parameter.name),
    )
    .with_remedy(format!(
        "{} is {} from {} to {}",
        parameter.name,
        if whole { "a whole number" } else { "a number" },
        parameter.min,
        parameter.max
    )))
}

fn stated_height(text: &str) -> Result<Option<f32>> {
    let text = text.trim();
    if text.is_empty() {
        return Ok(None);
    }
    text.parse::<f32>()
        .ok()
        .filter(|height| HEIGHT_RANGE.contains(height))
        .map(Some)
        .ok_or_else(|| {
            Problem::new(
                "set a terrain road",
                format!("{text:?} is not a height the terrain can hold"),
            )
            .with_remedy(
                "give metres from -512 to 1536, or leave it empty to stand on the ground under its points",
            )
        })
}

/// The positions a generator stands on, checked for its placement.
fn positions(generator: &Generator, text: &str) -> Result<Vec<Sample>> {
    let points = parse_points(text)?;
    let refuse = |detail: &str| {
        Err(Problem::new(
            format!("place a terrain {}", generator.label.to_lowercase()),
            detail.to_string(),
        ))
    };
    match generator.placement {
        Placement::Everywhere => refuse("it covers the whole terrain and takes no position"),
        Placement::Centre if points.len() != 1 => refuse("it stands on exactly one point"),
        Placement::Path if !(2..=MAX_ROAD_POINTS).contains(&points.len()) => {
            refuse("a road has between 2 and 256 points")
        }
        Placement::Path
            if points
                .iter()
                .all(|point| (point.x, point.y) == (points[0].x, points[0].y)) =>
        {
            refuse("the road's points are all in one place")
        }
        Placement::Centre | Placement::Path => Ok(points),
    }
}

/// Positions as the stack persists every position: an ordered, versioned sample payload.
fn encode_positions(samples: Vec<Sample>) -> Vec<u8> {
    if samples.is_empty() {
        return Vec::new();
    }
    Stroke {
        brush: Brush::default(),
        samples,
    }
    .encode()
}

fn set() -> Command {
    Command::new(
        Metadata::new(
            "terrain.modifier.set",
            "Set Terrain Modifier Parameter",
            "Terrain",
            "Changes one parameter of a noise, erosion, crater or road modifier in place, keeping its position in the stack, as one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "modifier",
            "Stable identity of the terrain modifier.",
        ))
        .with(required_text(
            "parameter",
            "The parameter as the command that added it names it: amplitude, period, octaves, seed, strength, passes, radius, width, falloff, height, layer, at or points.",
        ))
        .with(ParameterSpec::required(
            "value",
            ValueKind::Text,
            "The new value, written as that command takes it.",
        )),
        run_set,
    )
}

/// One edit of a generator modifier, checked and ready to record.
enum Edit {
    Number(Slot, f64),
    Height(Option<f32>),
    Layer(String),
    Positions(Vec<u8>),
}

fn run_set(context: &mut dyn CommandContext, arguments: &Arguments) -> Result<Outcome> {
    let document_id = active(context)?;
    let modifier = node_argument(arguments, "modifier")?;
    let name = arguments.text("parameter").unwrap_or_default().to_string();
    let value = arguments.text("value").unwrap_or_default().to_string();
    let actor = context.actor();
    let document = context
        .document_mut(document_id)
        .ok_or_else(|| Problem::not_found("the active document"))?;
    let bindings = Bindings::declare(document.schema_mut());
    let component = bindings.modifier.component;
    require_component(document, modifier, component, "terrain modifier")?;
    let generator = generator_of(document, bindings, modifier)?;
    let edit = parse_edit(generator, &name, &value)?;
    let previous = read_numbers(document, modifier).seed;
    let fields = NumberFields::declare(document.schema_mut(), component);
    let stroke = bindings.modifier.stroke;
    let changes = match edit {
        Edit::Number(Slot::Seed, 0.0) => {
            vec![(fields.seed, Value::Int(fresh_seed(modifier, previous)))]
        }
        Edit::Number(slot, value) => vec![(fields.slot(slot), whole_or_float(slot, value))],
        Edit::Height(height) => vec![
            (fields.has_height, Value::Bool(height.is_some())),
            (fields.height, Value::Float(height.unwrap_or(0.0))),
        ],
        Edit::Layer(text) => {
            let terrain = document
                .content()
                .node(modifier)
                .and_then(|node| node.parent)
                .ok_or_else(|| Problem::not_found("the road's terrain"))?;
            let layer = require_layer(document, bindings, terrain, &text)?;
            let named = layer.map_or_else(String::new, |layer| layer.to_string());
            vec![(bindings.modifier.layer, Value::Text(named))]
        }
        Edit::Positions(bytes) => vec![(stroke, Value::Bytes(bytes))],
    };
    document.with_transaction(format!("Set terrain {name}"), actor, |document| {
        crate::terrain::record_fields(document, modifier, component, changes)
    })?;
    Ok(Outcome::new(format!(
        "Set the {}'s {name}",
        generator.label.to_lowercase()
    )))
}

fn generator_of(
    document: &Document,
    bindings: Bindings,
    modifier: NodeId,
) -> Result<&'static Generator> {
    let kind = match document.content().field(
        modifier,
        bindings.modifier.component,
        bindings.modifier.kind,
    ) {
        Some(Value::Text(kind)) => kind.as_str(),
        _ => "",
    };
    generator(kind).ok_or_else(|| {
        Problem::new(
            "set a terrain modifier's parameter",
            format!("a {kind} modifier has none"),
        )
        .with_remedy("undo a stroke and draw it again; import a heightmap again to replace it")
    })
}

fn parse_edit(generator: &Generator, name: &str, text: &str) -> Result<Edit> {
    if let Some(parameter) = generator.parameters.iter().find(|known| known.name == name) {
        let value = text.trim().parse::<f64>().map_err(|_| {
            Problem::new(
                format!("set a terrain {}", generator.label.to_lowercase()),
                format!("{text:?} is not a number"),
            )
        })?;
        return Ok(Edit::Number(
            parameter.slot,
            checked(generator, parameter, value)?,
        ));
    }
    match (generator.placement, name) {
        (Placement::Path, "height") => stated_height(text).map(Edit::Height),
        (Placement::Path, "layer") => Ok(Edit::Layer(text.trim().to_string())),
        (Placement::Path, "points") | (Placement::Centre, "at") => {
            positions(generator, text).map(|points| Edit::Positions(encode_positions(points)))
        }
        _ => Err(Problem::new(
            format!("set a terrain {}", generator.label.to_lowercase()),
            format!("it has no parameter named {name:?}"),
        )),
    }
}

#[cfg(test)]
mod tests;
