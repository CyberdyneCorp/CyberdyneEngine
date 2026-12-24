// SPDX-License-Identifier: MIT
//! Painted foliage in the document: one node a stroke, under the terrain it grows on.
//!
//! A stroke records what was drawn and never a plant. [`crate::foliage_engine`] sends the ordered
//! strokes to the engine's `foliage.evaluate`, which places the plants on the ground as it is, so a
//! sculpt or an undo needs nothing recorded here. The seed is the terrain root's.

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::brush::{Brush, Stroke};
use cy_editor_core::ids::{FieldId, NodeId, TypeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_documents::schema::DocumentSchema;

use crate::foliage_plants::{EVERY_PLANT, Plants};
use crate::terrain::{
    Bindings, TERRAIN, active, component, field, index_value, named_field, node_argument,
    parse_points, record_on_root, require_component, require_terrain, required_text,
};

const STROKE: &str = "FoliageStroke";
const SEED: &str = "foliage_seed";
const SEED_DESCRIPTION: &str = "Where every painted plant stands and how it is turned.";
/// The seed a terrain's first stroke records.
const DEFAULT_SEED: i64 = 1;

/// Register the foliage commands used by the brush, scripts and agents alike.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(commit_stroke())?;
    registry.register(apply_brush())?;
    registry.register(set_stroke_enabled())?;
    registry.register(set_seed())?;
    registry.register(status())
}

/// Whether a stroke adds plants or takes them away. The discriminants are the wire's.
#[derive(Clone, Copy, PartialEq, Eq, Debug, Default)]
pub enum FoliageOp {
    /// Raise the density to the stroke's.
    #[default]
    Paint = 0,
    /// Lower it by the stroke's share.
    Erase = 1,
}

impl FoliageOp {
    fn keyword(self) -> &'static str {
        match self {
            Self::Paint => "paint",
            Self::Erase => "erase",
        }
    }

    fn parse(text: &str) -> Result<Self> {
        match text {
            "paint" => Ok(Self::Paint),
            "erase" => Ok(Self::Erase),
            _ => Err(
                Problem::new("paint foliage", format!("{text:?} is not a foliage tool"))
                    .with_remedy("use paint or erase"),
            ),
        }
    }
}

/// Where a painted plant may stand.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct FoliageLimits {
    /// The gentlest and steepest ground, in degrees.
    pub slope: [f32; 2],
    /// The lowest and highest ground, in metres.
    pub height: [f32; 2],
}

/// The ends of the height limits: past any ground a terrain can hold.
pub const HEIGHT_END: f32 = 10_000.0;

impl Default for FoliageLimits {
    fn default() -> Self {
        Self {
            slope: [0.0, 90.0],
            height: [-HEIGHT_END, HEIGHT_END],
        }
    }
}

impl FoliageLimits {
    fn validate(self) -> Result<()> {
        for (name, [least, most], within) in [
            ("slope", self.slope, 0.0..=90.0),
            ("height", self.height, -HEIGHT_END..=HEIGHT_END),
        ] {
            if !within.contains(&least) || !within.contains(&most) {
                return Err(Problem::new(
                    "limit where foliage grows",
                    format!(
                        "a {name} must be between {} and {}",
                        within.start(),
                        within.end()
                    ),
                ));
            }
            if least > most {
                return Err(Problem::new(
                    "limit where foliage grows",
                    format!("the least {name}, {least}, is above the greatest, {most}"),
                ));
            }
        }
        Ok(())
    }
}

/// What a stroke does wherever it is drawn. Its density is the brush's strength.
#[derive(Clone, PartialEq, Debug)]
pub struct FoliageTool {
    /// Paint or erase.
    pub op: FoliageOp,
    /// A listed species, or [`EVERY_PLANT`] for an erase.
    pub plant: String,
    /// Where paint grows.
    pub limits: FoliageLimits,
}

impl FoliageTool {
    fn validate(&self, plants: &Plants) -> Result<()> {
        self.limits.validate()?;
        if self.plant != EVERY_PLANT {
            return plants.check(&self.plant);
        }
        if self.op == FoliageOp::Erase {
            return Ok(());
        }
        Err(
            Problem::new("paint foliage", "only an erase takes every plant at once")
                .with_remedy("name the species to paint"),
        )
    }

    /// A short name for the stroke, the history and the viewport's corner.
    #[must_use]
    pub fn label(&self, plants: &Plants) -> String {
        let plant = plants.label(&self.plant).to_lowercase();
        match self.op {
            FoliageOp::Paint => format!("Paint {plant}"),
            FoliageOp::Erase => format!("Erase {plant}"),
        }
    }
}

/// The arguments [`commit_stroke`] takes for a gesture.
#[must_use]
pub fn stroke_arguments(terrain: NodeId, tool: &FoliageTool, stroke: &Stroke) -> Arguments {
    Arguments::new()
        .with("terrain", Value::Text(terrain.to_string()))
        .with("tool", Value::Text(tool.op.keyword().into()))
        .with("plant", Value::Text(tool.plant.clone()))
        .with("min_slope", Value::Float(tool.limits.slope[0]))
        .with("max_slope", Value::Float(tool.limits.slope[1]))
        .with("min_height", Value::Float(tool.limits.height[0]))
        .with("max_height", Value::Float(tool.limits.height[1]))
        .with("stroke", Value::Bytes(stroke.encode()))
}

/// One recorded stroke.
#[derive(Clone, PartialEq, Debug)]
pub struct FoliageStroke {
    /// The stroke's own node.
    pub id: NodeId,
    /// Its name in the outliner.
    pub name: String,
    /// What it does.
    pub tool: FoliageTool,
    /// Whether it is evaluated.
    pub enabled: bool,
    /// The versioned stroke, as the surface encoded it.
    pub stroke: Vec<u8>,
}

/// A terrain's painted foliage as the document holds it.
#[derive(Clone, PartialEq, Debug)]
pub struct FoliageStack {
    /// The seed every plant is drawn from.
    pub seed: i64,
    /// The strokes in the order they are applied.
    pub strokes: Vec<FoliageStroke>,
}

impl FoliageStack {
    /// The strokes under a terrain root.
    #[must_use]
    pub fn read(document: &Document, terrain: NodeId) -> Self {
        let seed = match named_field(document, terrain, TERRAIN, SEED) {
            Some(Value::Int(seed)) => *seed,
            _ => DEFAULT_SEED,
        };
        let mut strokes = read_strokes(document, terrain);
        strokes.sort_by_key(|(order, stroke)| (*order, stroke.id));
        Self {
            seed,
            strokes: strokes.into_iter().map(|(_, stroke)| stroke).collect(),
        }
    }

    /// The order of a stroke made now: after the last, whatever was deleted before it.
    fn next_order(document: &Document, terrain: NodeId) -> i64 {
        let last = read_strokes(document, terrain)
            .iter()
            .map(|(order, _)| *order)
            .max();
        last.map_or(0, |last| last.saturating_add(1))
    }
}

/// The strokes under a terrain root with their orders, as its children stand.
fn read_strokes(document: &Document, terrain: NodeId) -> Vec<(i64, FoliageStroke)> {
    let node = document.content().node(terrain);
    node.into_iter()
        .flat_map(|node| node.children.iter())
        .filter_map(|child| read_stroke(document, *child))
        .collect()
}

fn read_stroke(document: &Document, node: NodeId) -> Option<(i64, FoliageStroke)> {
    let value = |name| named_field(document, node, STROKE, name);
    let (
        Some(Value::Text(plant)),
        Some(Value::Text(op)),
        Some(Value::Vec4(limits)),
        Some(Value::Int(order)),
        Some(Value::Bool(enabled)),
        Some(Value::Bytes(stroke)),
    ) = (
        value("plant"),
        value("tool"),
        value("limits"),
        value("order"),
        value("enabled"),
        value("stroke"),
    )
    else {
        return None;
    };
    let [min_slope, max_slope, min_height, max_height] = *limits;
    let stroke = FoliageStroke {
        id: node,
        name: document.content().node(node)?.name.clone(),
        tool: FoliageTool {
            op: FoliageOp::parse(op).ok()?,
            plant: plant.clone(),
            limits: FoliageLimits {
                slope: [min_slope, max_slope],
                height: [min_height, max_height],
            },
        },
        enabled: *enabled,
        stroke: stroke.clone(),
    };
    Some((*order, stroke))
}

/// The stroke component's fields.
struct Fields {
    component: TypeId,
    plant: FieldId,
    tool: FieldId,
    limits: FieldId,
    order: FieldId,
    enabled: FieldId,
    stroke: FieldId,
}

impl Fields {
    fn declare(schema: &mut DocumentSchema) -> Self {
        let stroke = component(schema, STROKE, true);
        let mut declare = |name, kind, description| field(schema, stroke, name, kind, description);
        Self {
            component: stroke,
            plant: declare(
                "plant",
                ValueKind::Text,
                "The species, or * for an erase of every one.",
            ),
            tool: declare("tool", ValueKind::Text, "Paint or erase."),
            limits: declare(
                "limits",
                ValueKind::Vec4,
                "Least and greatest slope in degrees, then height in metres.",
            ),
            order: declare("order", ValueKind::Int, "Stable stroke evaluation order."),
            enabled: declare(
                "enabled",
                ValueKind::Bool,
                "Whether evaluation includes this stroke.",
            ),
            stroke: declare(
                "stroke",
                ValueKind::Bytes,
                "Versioned brush and its ordered samples. The strength is the density.",
            ),
        }
    }
}

const TOOL_DESCRIPTION: &str = "Whether the brush adds plants or takes them away: paint or erase.";
const PLANT_DESCRIPTION: &str =
    "The species: fir, broadleaf, shrub, fern or grass. An erase also takes *, for every one.";

fn number(name: &'static str, description: &'static str, fallback: f32) -> ParameterSpec {
    ParameterSpec::optional(name, ValueKind::Float, description, Value::Float(fallback))
}

/// The limits both stroke commands take.
fn with_limits(metadata: Metadata) -> Metadata {
    let FoliageLimits { slope, height } = FoliageLimits::default();
    metadata
        .with(number(
            "min_slope",
            "Gentlest ground painted on, in degrees.",
            slope[0],
        ))
        .with(number(
            "max_slope",
            "Steepest ground painted on, in degrees.",
            slope[1],
        ))
        .with(number(
            "min_height",
            "Lowest ground painted on, in metres.",
            height[0],
        ))
        .with(number(
            "max_height",
            "Highest ground painted on, in metres.",
            height[1],
        ))
}

fn float(arguments: &Arguments, name: &str, fallback: f32) -> f32 {
    match arguments.get(name) {
        Some(Value::Float(value)) => *value,
        _ => fallback,
    }
}

fn commit_stroke() -> Command {
    Command::new(
        with_limits(
            Metadata::new(
                "foliage.stroke.commit",
                "Commit Foliage Stroke",
                "Terrain",
                "Records one completed foliage gesture as one undoable stroke on a terrain.",
                EffectClass::ReversibleMutation,
            )
            .with(required_text("terrain", "Stable identity of the terrain root."))
            .with(required_text("tool", TOOL_DESCRIPTION))
            .with(required_text("plant", PLANT_DESCRIPTION)),
        )
        .with(ParameterSpec::required(
            "stroke",
            ValueKind::Bytes,
            "Versioned payload produced by the shared painting surface. Its strength is the density.",
        )),
        |context, arguments| {
            let stroke = match arguments.get("stroke") {
                Some(Value::Bytes(bytes)) => Stroke::decode(bytes)?,
                _ => return Err(Problem::new("paint foliage", "no stroke was given")),
            };
            commit(context, arguments, &stroke)
        },
    )
}

/// The agent-facing form of a stroke, from numbers an MCP client can write.
fn apply_brush() -> Command {
    Command::new(
        with_limits(
            Metadata::new(
                "foliage.brush.apply",
                "Apply Foliage Brush",
                "Terrain",
                "Paints or erases plants or grass through normalised points as one undoable stroke, exactly as a drag in the viewport does.",
                EffectClass::ReversibleMutation,
            )
            .with(required_text("terrain", "Stable identity of the terrain root."))
            .with(required_text("points", "Dabs as \"x y [pressure]\" separated by semicolons, x and y from 0 to 1 across the terrain."))
            .with(ParameterSpec::optional("tool", ValueKind::Text, TOOL_DESCRIPTION, Value::Text("paint".into())))
            .with(required_text("plant", PLANT_DESCRIPTION)),
        )
        .with(number("radius", "Dab radius in metres.", Brush::default().radius))
        .with(number("density", "From 0 to 1: the share of the species' places painted, or of its plants erased.", 1.0))
        .with(number("falloff", "Soft fraction of the radius from 0 to 1.", Brush::default().falloff)),
        |context, arguments| {
            let defaults = Brush::default();
            let brush = Brush {
                radius: float(arguments, "radius", defaults.radius),
                strength: float(arguments, "density", 1.0),
                falloff: float(arguments, "falloff", defaults.falloff),
                spacing: defaults.spacing,
            };
            if !(0.0..=1.0).contains(&brush.strength) {
                return Err(Problem::new(
                    "paint foliage",
                    format!("a density of {} is not between 0 and 1", brush.strength),
                ));
            }
            brush.validate()?;
            let samples = parse_points(arguments.text("points").unwrap_or_default())?;
            commit(context, arguments, &Stroke { brush, samples })
        },
    )
}

/// One stroke, from either command, as one child in one transaction.
fn commit(
    context: &mut dyn CommandContext,
    arguments: &Arguments,
    stroke: &Stroke,
) -> Result<Outcome> {
    let plants = Plants::installed();
    let document_id = active(context)?;
    let terrain = node_argument(arguments, "terrain")?;
    let any = FoliageLimits::default();
    let tool = FoliageTool {
        op: FoliageOp::parse(arguments.text("tool").unwrap_or("paint"))?,
        plant: arguments.text("plant").unwrap_or_default().to_string(),
        limits: FoliageLimits {
            slope: [
                float(arguments, "min_slope", any.slope[0]),
                float(arguments, "max_slope", any.slope[1]),
            ],
            height: [
                float(arguments, "min_height", any.height[0]),
                float(arguments, "max_height", any.height[1]),
            ],
        },
    };
    tool.validate(plants)?;
    let actor = context.actor();
    let document = context
        .document_mut(document_id)
        .ok_or_else(|| Problem::not_found("the active document"))?;
    let bindings = Bindings::declare(document.schema_mut());
    require_terrain(document, terrain, bindings)?;
    let fields = Fields::declare(document.schema_mut());
    let order = FoliageStack::next_order(document, terrain);
    let label = tool.label(plants);
    let node = document.with_transaction(label.clone(), actor, |document| {
        if named_field(document, terrain, TERRAIN, SEED).is_none() {
            record_seed(document, terrain, DEFAULT_SEED)?;
        }
        record_stroke(document, &fields, terrain, order, &tool, stroke, &label)
    })?;
    Ok(Outcome::new(label)
        .with("stroke", Value::Text(node.to_string()))
        .with("samples", Value::Int(index_value(stroke.samples.len())?)))
}

fn record_stroke(
    document: &mut Document,
    fields: &Fields,
    terrain: NodeId,
    order: i64,
    tool: &FoliageTool,
    stroke: &Stroke,
    name: &str,
) -> Result<NodeId> {
    let node = document.create_node(Some(terrain))?;
    document.set_name(node, name)?;
    let FoliageLimits { slope, height } = tool.limits;
    document.add_component(
        node,
        fields.component,
        vec![
            (fields.plant, Value::Text(tool.plant.clone())),
            (fields.tool, Value::Text(tool.op.keyword().into())),
            (
                fields.limits,
                Value::Vec4([slope[0], slope[1], height[0], height[1]]),
            ),
            (fields.order, Value::Int(order)),
            (fields.enabled, Value::Bool(true)),
            (fields.stroke, Value::Bytes(stroke.encode())),
        ],
    )?;
    Ok(node)
}

fn record_seed(document: &mut Document, terrain: NodeId, seed: i64) -> Result<()> {
    record_on_root(
        document,
        terrain,
        &[(SEED, SEED_DESCRIPTION, Value::Int(seed))],
    )
}

fn set_stroke_enabled() -> Command {
    Command::new(
        Metadata::new(
            "foliage.stroke.set-enabled",
            "Enable Foliage Stroke",
            "Terrain",
            "Enables or disables a foliage stroke without deleting it.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "stroke",
            "Stable identity of the foliage stroke.",
        ))
        .with(ParameterSpec::required(
            "enabled",
            ValueKind::Bool,
            "Whether evaluation includes this stroke.",
        )),
        |context, arguments| {
            let document_id = active(context)?;
            let stroke = node_argument(arguments, "stroke")?;
            let enabled = matches!(arguments.get("enabled"), Some(Value::Bool(true)));
            let actor = context.actor();
            let document = context
                .document_mut(document_id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let fields = Fields::declare(document.schema_mut());
            require_component(document, stroke, fields.component, "foliage stroke")?;
            let label = if enabled {
                "Enable foliage stroke"
            } else {
                "Disable foliage stroke"
            };
            document.with_transaction(label, actor, |document| {
                document.set_field(
                    stroke,
                    fields.component,
                    fields.enabled,
                    Value::Bool(enabled),
                )
            })?;
            Ok(Outcome::new(label))
        },
    )
}

fn set_seed() -> Command {
    Command::new(
        Metadata::new(
            "foliage.seed.set",
            "Set Foliage Seed",
            "Terrain",
            "Moves every painted plant of a terrain by drawing its place from another seed, as one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text("terrain", "Stable identity of the terrain root."))
        .with(ParameterSpec::required("seed", ValueKind::Int, "Any whole number from 0.")),
        |context, arguments| {
            let document_id = active(context)?;
            let terrain = node_argument(arguments, "terrain")?;
            let seed = match arguments.get("seed") {
                Some(Value::Int(seed)) if *seed >= 0 => *seed,
                _ => return Err(Problem::new("set the foliage seed", "it must be a whole number from 0")),
            };
            let actor = context.actor();
            let document = context
                .document_mut(document_id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::declare(document.schema_mut());
            require_terrain(document, terrain, bindings)?;
            document.with_transaction("Set foliage seed", actor, |document| {
                record_seed(document, terrain, seed)
            })?;
            Ok(Outcome::new("Set the foliage seed").with("seed", Value::Int(seed)))
        },
    )
}

fn status() -> Command {
    Command::new(
        Metadata::new(
            "foliage.status",
            "Foliage Engine Status",
            "Terrain",
            "Reports, for each species, how many plants the engine grew from the painted strokes and how many the slope, the height or missing ground refused.",
            EffectClass::Read,
        ),
        |context, _| Ok(context.foliage_status()),
    )
}

#[cfg(test)]
pub(crate) mod tests;
