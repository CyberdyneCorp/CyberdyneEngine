// SPDX-License-Identifier: MIT
//! Terrain authoring through the shared painting surface and ordinary document transactions.
//!
//! A terrain, each material layer, and every sculpt or paint gesture has a stable [`NodeId`]. A
//! completed gesture creates one modifier child in one transaction; enable and order edits are also
//! transactions. The encoded stroke is deliberately retained as authoring data instead of baking a
//! heightmap, which keeps the stack non-destructive and gives Task 5.3 a versioned evaluation input.
//!
//! The editor never evaluates a stroke. [`crate::terrain_engine`] sends the ordered stack to the
//! engine's `terrain.evaluate` after every change, undo and redo included, and shows what the
//! engine's terrain module answered.

use cy_editor_commands::{
    Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::brush::{Brush, Sample, Stroke};
use cy_editor_core::ids::{FieldId, NodeId, TypeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_documents::operation::Operation;
use cy_editor_documents::schema::DocumentSchema;
use cy_editor_documents::selection::Selection;

use crate::ground_materials::GroundMaterials;
use crate::terrain_generators::{Numbers, read_numbers};
use crate::terrain_heightmap::{HEIGHTMAP, HeightmapReference, reference};

/// Component names are persisted and form the editor/compiler join keys.
pub(crate) const TERRAIN: &str = "TerrainAuthoring";
const LAYER: &str = "TerrainMaterialLayer";
pub(crate) const MODIFIER: &str = "TerrainModifier";

/// Register the terrain authoring commands used by UI, scripts, tests, and agents alike.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create())?;
    registry.register(resize())?;
    registry.register(set_ground())?;
    registry.register(add_layer())?;
    registry.register(commit_stroke())?;
    registry.register(apply_brush())?;
    registry.register(set_modifier_enabled())?;
    registry.register(move_modifier())?;
    registry.register(status())?;
    crate::terrain_generators::register(registry)?;
    crate::terrain_heightmap::register(registry)
}

#[derive(Clone, Copy)]
pub(crate) struct TerrainBinding {
    pub(crate) component: TypeId,
    pub(crate) source: FieldId,
}

#[derive(Clone, Copy)]
pub(crate) struct LayerBinding {
    pub(crate) component: TypeId,
    pub(crate) material: FieldId,
    pub(crate) order: FieldId,
}

#[derive(Clone, Copy)]
pub(crate) struct ModifierBinding {
    pub(crate) component: TypeId,
    pub(crate) kind: FieldId,
    pub(crate) order: FieldId,
    pub(crate) enabled: FieldId,
    pub(crate) layer: FieldId,
    pub(crate) brush: FieldId,
    pub(crate) stroke: FieldId,
}

#[derive(Clone, Copy)]
pub(crate) struct Bindings {
    pub(crate) terrain: TerrainBinding,
    pub(crate) layer: LayerBinding,
    pub(crate) modifier: ModifierBinding,
}

impl Bindings {
    pub(crate) fn declare(schema: &mut DocumentSchema) -> Self {
        let terrain = component(schema, TERRAIN, false);
        let source = field(
            schema,
            terrain,
            "source",
            ValueKind::Text,
            "Source heightmap asset.",
        );
        let layer = component(schema, LAYER, true);
        let material = field(
            schema,
            layer,
            "material",
            ValueKind::Text,
            "Material asset painted by this layer.",
        );
        let layer_order = field(
            schema,
            layer,
            "order",
            ValueKind::Int,
            "Stable layer evaluation order.",
        );
        let modifier = component(schema, MODIFIER, true);
        Self {
            terrain: TerrainBinding {
                component: terrain,
                source,
            },
            layer: LayerBinding {
                component: layer,
                material,
                order: layer_order,
            },
            modifier: ModifierBinding {
                component: modifier,
                kind: field(
                    schema,
                    modifier,
                    "kind",
                    ValueKind::Text,
                    "Sculpt or material-paint operation.",
                ),
                order: field(
                    schema,
                    modifier,
                    "order",
                    ValueKind::Int,
                    "Stable modifier evaluation order.",
                ),
                enabled: field(
                    schema,
                    modifier,
                    "enabled",
                    ValueKind::Bool,
                    "Whether evaluation includes this modifier.",
                ),
                layer: field(
                    schema,
                    modifier,
                    "layer",
                    ValueKind::Text,
                    "Stable material-layer identity, or empty for sculpting.",
                ),
                brush: field(
                    schema,
                    modifier,
                    "brush",
                    ValueKind::Vec4,
                    "Radius, strength, falloff, and spacing.",
                ),
                stroke: field(
                    schema,
                    modifier,
                    "stroke",
                    ValueKind::Bytes,
                    "Versioned ordered brush samples.",
                ),
            },
        }
    }

    pub(crate) fn find(schema: &DocumentSchema) -> Option<Self> {
        let terrain = schema.type_named(TERRAIN)?;
        let layer = schema.type_named(LAYER)?;
        let modifier = schema.type_named(MODIFIER)?;
        Some(Self {
            terrain: TerrainBinding {
                component: terrain.id,
                source: terrain.field_named("source")?.id,
            },
            layer: LayerBinding {
                component: layer.id,
                material: layer.field_named("material")?.id,
                order: layer.field_named("order")?.id,
            },
            modifier: ModifierBinding {
                component: modifier.id,
                kind: modifier.field_named("kind")?.id,
                order: modifier.field_named("order")?.id,
                enabled: modifier.field_named("enabled")?.id,
                layer: modifier.field_named("layer")?.id,
                brush: modifier.field_named("brush")?.id,
                stroke: modifier.field_named("stroke")?.id,
            },
        })
    }
}

pub(crate) fn component(schema: &mut DocumentSchema, name: &str, authoring_only: bool) -> TypeId {
    if let Some(found) = schema.type_named(name) {
        return found.id;
    }
    schema.declare_type(name, authoring_only)
}

pub(crate) fn field(
    schema: &mut DocumentSchema,
    component: TypeId,
    name: &str,
    kind: ValueKind,
    description: &str,
) -> FieldId {
    if let Some(found) = schema
        .type_of(component)
        .and_then(|definition| definition.field_named(name))
    {
        return found.id;
    }
    schema
        .declare_field(component, name, kind, description)
        .expect("component was declared")
}

fn create() -> Command {
    Command::new(
        Metadata::new(
            "terrain.create",
            "Create Terrain",
            "Terrain",
            "Creates a terrain authoring root for an optional heightmap source as one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(ParameterSpec::optional("source", ValueKind::Text, "Project-relative heightmap source asset. terrain.heightmap.import cooks one and sets this.", Value::Text(String::new())))
        .with(ParameterSpec::optional("extent", ValueKind::Float, EXTENT_DESCRIPTION, Value::Float(TerrainSize::default().extent)))
        .with(ParameterSpec::optional("tiles", ValueKind::Int, TILES_DESCRIPTION, Value::Int(TerrainSize::default().tiles)))
        .with(optional_text("ground", GROUND_DESCRIPTION)),
        |context, arguments| {
            let document_id = active(context)?;
            let ground = ground_argument(arguments)?;
            let actor = context.actor();
            let source = arguments.text("source").unwrap_or_default().trim().to_string();
            let size = TerrainSize::argued(arguments)?;
            let document = context.document_mut(document_id).ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::declare(document.schema_mut());
            let node = document.with_transaction("Create terrain", actor, |document| {
                let node = document.create_node(None)?;
                document.set_name(node, "Terrain")?;
                document.add_component(
                    node,
                    bindings.terrain.component,
                    vec![(bindings.terrain.source, Value::Text(String::new()))],
                )?;
                size.record(document, node)?;
                if !ground.is_empty() {
                    record_ground(document, node, &ground)?;
                }
                if !source.is_empty() {
                    document.record(Operation::SetAssetReference {
                        node,
                        component: bindings.terrain.component,
                        field: bindings.terrain.source,
                        before: String::new(),
                        after: source.clone(),
                    })?;
                }
                Ok(node)
            })?;
            let mut selection = Selection::new();
            selection.add_node(node);
            context.set_selection(selection);
            Ok(Outcome::new("Created terrain").with("terrain", Value::Text(node.to_string())))
        },
    )
}

const EXTENT_DESCRIPTION: &str =
    "Metres along each edge of the square terrain, more than 0 and at most 65536.";
const TILES_DESCRIPTION: &str = "Engine tiles along each edge, from 1 to 16. A tile is 64 quads, so 2 tiles over 128 metres is one metre between samples.";

/// The most tiles along an edge the engine evaluates in one request.
pub const MAX_TILES: i64 = 16;
/// The most metres along an edge the engine evaluates.
pub const MAX_EXTENT: f32 = 65536.0;

/// How large a terrain is and how finely the engine samples it.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct TerrainSize {
    /// Metres along each edge. The painting surface's zero-to-one coordinates span this.
    pub extent: f32,
    /// Engine tiles along each edge, 64 quads each.
    pub tiles: i64,
}

impl Default for TerrainSize {
    /// What a terrain that records no size has: every terrain made before the size was authored.
    fn default() -> Self {
        Self {
            extent: 128.0,
            tiles: 2,
        }
    }
}

impl TerrainSize {
    /// A size the engine evaluates, or a refusal naming the limit.
    pub fn checked(extent: f32, tiles: i64) -> Result<Self> {
        if !(extent > 0.0 && extent <= MAX_EXTENT) {
            return Err(Problem::new(
                "size a terrain",
                format!("an extent of {extent} metres is out of range"),
            )
            .with_remedy("give more than 0 and at most 65536 metres"));
        }
        if !(1..=MAX_TILES).contains(&tiles) {
            return Err(Problem::new(
                "size a terrain",
                format!("{tiles} tiles along an edge is out of range"),
            )
            .with_remedy("give 1 to 16 tiles; a larger terrain needs a larger extent"));
        }
        Ok(Self { extent, tiles })
    }

    fn argued(arguments: &cy_editor_commands::Arguments) -> Result<Self> {
        let defaults = Self::default();
        Self::checked(
            match arguments.get("extent") {
                Some(Value::Float(extent)) => *extent,
                _ => defaults.extent,
            },
            match arguments.get("tiles") {
                Some(Value::Int(tiles)) => *tiles,
                _ => defaults.tiles,
            },
        )
    }

    fn read(document: &Document, terrain: NodeId) -> Self {
        let defaults = Self::default();
        Self {
            extent: match named_field(document, terrain, TERRAIN, "extent") {
                Some(Value::Float(extent)) => *extent,
                _ => defaults.extent,
            },
            tiles: match named_field(document, terrain, TERRAIN, "tiles") {
                Some(Value::Int(tiles)) => *tiles,
                _ => defaults.tiles,
            },
        }
    }

    /// Record the size on the terrain root, inside the caller's transaction.
    pub(crate) fn record(self, document: &mut Document, terrain: NodeId) -> Result<()> {
        record_on_root(
            document,
            terrain,
            &[
                ("extent", EXTENT_DESCRIPTION, Value::Float(self.extent)),
                ("tiles", TILES_DESCRIPTION, Value::Int(self.tiles)),
            ],
        )
    }
}

const GROUND_DESCRIPTION: &str = "Material of the unpainted ground: a shipped one as engine:ground/ and grass, dirt, rock, sand, gravel, meadow or field, or a project-relative asset. Empty is plain grey.";

/// Record the unpainted ground's material on the terrain root, inside the caller's transaction.
fn record_ground(document: &mut Document, terrain: NodeId, material: &str) -> Result<()> {
    record_on_root(
        document,
        terrain,
        &[(
            "ground",
            GROUND_DESCRIPTION,
            Value::Text(material.to_string()),
        )],
    )
}

/// Set fields of the terrain root that a terrain made by an earlier editor does not have.
pub(crate) fn record_on_root(
    document: &mut Document,
    terrain: NodeId,
    fields: &[(&str, &str, Value)],
) -> Result<()> {
    let component = component(document.schema_mut(), TERRAIN, false);
    let wanted: Vec<(FieldId, Value)> = fields
        .iter()
        .map(|(name, description, value)| {
            let schema = document.schema_mut();
            let declared = field(schema, component, name, value.kind(), description);
            (declared, value.clone())
        })
        .collect();
    record_fields(document, terrain, component, wanted)
}

/// Set fields of a component, one of which may be newer than the component's record.
pub(crate) fn record_fields(
    document: &mut Document,
    node: NodeId,
    component: TypeId,
    wanted: Vec<(FieldId, Value)>,
) -> Result<()> {
    let recorded =
        |(field, _): &(FieldId, Value)| document.content().field(node, component, *field).is_some();
    if wanted.iter().all(recorded) {
        for (field, value) in wanted {
            document.set_field(node, component, field, value)?;
        }
        return Ok(());
    }
    // A field is set only where one is, so the component is written again with them.
    let mut values: Vec<(FieldId, Value)> = document
        .content()
        .node(node)
        .and_then(|node| node.components.get(&component))
        .ok_or_else(|| Problem::not_found("that terrain or modifier"))?
        .iter()
        .filter(|(field, _)| wanted.iter().all(|(known, _)| known != *field))
        .map(|(field, value)| (*field, value.clone()))
        .collect();
    values.extend(wanted);
    document.remove_component(node, component)?;
    document.add_component(node, component, values)
}

/// A persisted field looked up by name, for the fields a document may predate.
pub(crate) fn named_field<'a>(
    document: &'a Document,
    node: NodeId,
    component: &str,
    name: &str,
) -> Option<&'a Value> {
    let definition = document.schema().type_named(component)?;
    let field = definition.field_named(name)?.id;
    document.content().field(node, definition.id, field)
}

fn resize() -> Command {
    Command::new(
        Metadata::new(
            "terrain.resize",
            "Resize Terrain",
            "Terrain",
            "Sets a terrain's extent in metres and its tile count as one undoable transaction. Strokes, roads and craters keep their place as a fraction of the terrain, so they spread with it; radii, widths and heights stay in metres. An imported heightmap stretches to the new extent.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "terrain",
            "Stable identity of the terrain root.",
        ))
        .with(ParameterSpec::required(
            "extent",
            ValueKind::Float,
            EXTENT_DESCRIPTION,
        ))
        .with(ParameterSpec::required(
            "tiles",
            ValueKind::Int,
            TILES_DESCRIPTION,
        )),
        |context, arguments| {
            let document_id = active(context)?;
            let terrain = node_argument(arguments, "terrain")?;
            let size = TerrainSize::argued(arguments)?;
            let actor = context.actor();
            let document = context
                .document_mut(document_id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::declare(document.schema_mut());
            require_terrain(document, terrain, bindings)?;
            document.with_transaction("Resize terrain", actor, |document| {
                size.record(document, terrain)
            })?;
            Ok(Outcome::new(format!(
                "Resized terrain to {} metres and {} tiles along each edge",
                size.extent, size.tiles
            )))
        },
    )
}

/// The `ground` argument, refused when it names a shipped material there is not.
fn ground_argument(arguments: &cy_editor_commands::Arguments) -> Result<String> {
    let ground = arguments.text("ground").unwrap_or_default().trim();
    GroundMaterials::installed().check(ground)?;
    Ok(ground.to_string())
}

fn set_ground() -> Command {
    Command::new(
        Metadata::new(
            "terrain.ground.set",
            "Set Unpainted Ground",
            "Terrain",
            "Sets the material a terrain shows where no layer is painted, as one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "terrain",
            "Stable identity of the terrain root.",
        ))
        .with(optional_text("ground", GROUND_DESCRIPTION)),
        |context, arguments| {
            let document_id = active(context)?;
            let terrain = node_argument(arguments, "terrain")?;
            let ground = ground_argument(arguments)?;
            let actor = context.actor();
            let document = context
                .document_mut(document_id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::declare(document.schema_mut());
            require_terrain(document, terrain, bindings)?;
            document.with_transaction("Set unpainted ground", actor, |document| {
                record_ground(document, terrain, &ground)
            })?;
            Ok(Outcome::new(if ground.is_empty() {
                "Unpainted ground is plain".into()
            } else {
                format!("Unpainted ground is {ground}")
            }))
        },
    )
}

fn add_layer() -> Command {
    Command::new(
        Metadata::new(
            "terrain.layer.add",
            "Add Terrain Material Layer",
            "Terrain",
            "Adds an ordered material layer with stable identity in one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "terrain",
            "Stable identity of the terrain root.",
        ))
        .with(required_text("name", "Author-facing layer name."))
        .with(required_text(
            "material",
            "What the layer is painted with: a shipped ground as engine:ground/ and grass, dirt, rock, sand, gravel, meadow or field, or a project-relative material or image.",
        )),
        |context, arguments| {
            let document_id = active(context)?;
            let terrain = node_argument(arguments, "terrain")?;
            let name = non_empty(arguments.text("name"), "name a terrain layer")?;
            let material = non_empty(arguments.text("material"), "assign a terrain material")?;
            GroundMaterials::installed().check(material)?;
            let actor = context.actor();
            let document = context
                .document_mut(document_id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::declare(document.schema_mut());
            require_terrain(document, terrain, bindings)?;
            let order = count_children_with(document, terrain, bindings.layer.component);
            let layer = document.with_transaction(
                format!("Add terrain layer {name}"),
                actor,
                |document| {
                    let layer = document.create_node(Some(terrain))?;
                    document.set_name(layer, name)?;
                    document.add_component(
                        layer,
                        bindings.layer.component,
                        vec![
                            (bindings.layer.material, Value::Text(String::new())),
                            (bindings.layer.order, Value::Int(index_value(order)?)),
                        ],
                    )?;
                    document.record(Operation::SetAssetReference {
                        node: layer,
                        component: bindings.layer.component,
                        field: bindings.layer.material,
                        before: String::new(),
                        after: material.to_string(),
                    })?;
                    Ok(layer)
                },
            )?;
            Ok(Outcome::new(format!("Added terrain layer {name}"))
                .with("layer", Value::Text(layer.to_string()))
                .with("order", Value::Int(index_value(order)?)))
        },
    )
}

/// The tools a stroke can carry, in the order the panel lists them.
pub const TOOLS: [&str; 6] = ["raise", "lower", "smooth", "flatten", "paint", "hole"];

fn commit_stroke() -> Command {
    Command::new(
        Metadata::new(
            "terrain.stroke.commit",
            "Commit Terrain Stroke",
            "Terrain",
            "Records one completed sculpt, material-paint or hole gesture as one non-destructive modifier transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text("terrain", "Stable identity of the terrain root."))
        .with(required_text("tool", "One of raise, lower, smooth, flatten, paint, or hole."))
        .with(ParameterSpec::optional("layer", ValueKind::Text, "Stable material-layer identity required by paint.", Value::Text(String::new())))
        .with(ParameterSpec::required("stroke", ValueKind::Bytes, "Versioned payload produced by the shared painting surface.")),
        |context, arguments| {
            let bytes = match arguments.get("stroke") { Some(Value::Bytes(bytes)) => bytes.clone(), _ => Vec::new() };
            commit(context, arguments, bytes)
        },
    )
}

/// The agent-facing form of a stroke: the same modifier, from numbers an MCP client can write.
fn apply_brush() -> Command {
    Command::new(
        Metadata::new(
            "terrain.brush.apply",
            "Apply Terrain Brush",
            "Terrain",
            "Applies one raise, lower, smooth, flatten, paint or hole stroke through normalised points as one undoable modifier transaction, exactly as the panel's gesture does.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text("terrain", "Stable identity of the terrain root."))
        .with(required_text("tool", "One of raise, lower, smooth, flatten, paint, or hole."))
        .with(required_text("points", "Dabs as \"x y [pressure]\" separated by semicolons, x and y from 0 to 1 across the terrain."))
        .with(ParameterSpec::optional("layer", ValueKind::Text, "Stable material-layer identity required by paint.", Value::Text(String::new())))
        .with(ParameterSpec::optional("radius", ValueKind::Float, "Dab radius in metres.", Value::Float(Brush::default().radius)))
        .with(ParameterSpec::optional("strength", ValueKind::Float, "Strength from 0 to 1.", Value::Float(Brush::default().strength)))
        .with(ParameterSpec::optional("falloff", ValueKind::Float, "Soft fraction of the radius from 0 to 1.", Value::Float(Brush::default().falloff))),
        |context, arguments| {
            let float = |name: &str, fallback: f32| match arguments.get(name) {
                Some(Value::Float(value)) => *value,
                _ => fallback,
            };
            let defaults = Brush::default();
            let brush = Brush {
                radius: float("radius", defaults.radius),
                strength: float("strength", defaults.strength),
                falloff: float("falloff", defaults.falloff),
                spacing: defaults.spacing,
            };
            brush.validate()?;
            let samples = parse_points(arguments.text("points").unwrap_or_default())?;
            commit(context, arguments, Stroke { brush, samples }.encode())
        },
    )
}

/// Parse `"x y [pressure]; ..."` into validated samples.
pub(crate) fn parse_points(text: &str) -> Result<Vec<Sample>> {
    let refuse = |detail: &str| {
        Problem::new("read terrain brush points", detail.to_string()).with_remedy(
            "write points as \"x y\" or \"x y pressure\" separated by semicolons, each from 0 to 1",
        )
    };
    let mut samples = Vec::new();
    for point in text
        .split(';')
        .map(str::trim)
        .filter(|point| !point.is_empty())
    {
        let numbers: Vec<f32> = point
            .split([' ', ','])
            .filter(|part| !part.is_empty())
            .map(|part| {
                part.parse::<f32>()
                    .map_err(|_| refuse("a coordinate is not a number"))
            })
            .collect::<Result<_>>()?;
        let (x, y, pressure) = match numbers.as_slice() {
            [x, y] => (*x, *y, 1.0),
            [x, y, pressure] => (*x, *y, *pressure),
            _ => return Err(refuse("a point has neither two nor three numbers")),
        };
        samples.push(Sample::new(x, y, pressure)?);
    }
    if samples.is_empty() {
        return Err(refuse("no points were given"));
    }
    Ok(samples)
}

/// One stroke, from either command, as one modifier child in one transaction.
fn commit(
    context: &mut dyn CommandContext,
    arguments: &cy_editor_commands::Arguments,
    bytes: Vec<u8>,
) -> Result<Outcome> {
    let document_id = active(context)?;
    let terrain = node_argument(arguments, "terrain")?;
    let tool = parse_tool(arguments.text("tool").unwrap_or_default())?;
    let layer_text = arguments.text("layer").unwrap_or_default();
    let stroke = Stroke::decode(&bytes)?;
    let actor = context.actor();
    let document = context
        .document_mut(document_id)
        .ok_or_else(|| Problem::not_found("the active document"))?;
    let bindings = Bindings::declare(document.schema_mut());
    require_terrain(document, terrain, bindings)?;
    let layer = validate_layer(document, bindings, terrain, tool, layer_text)?;
    let order = count_children_with(document, terrain, bindings.modifier.component);
    let modifier = document.with_transaction(
        format!("Terrain {} stroke", tool_label(tool)),
        actor,
        |document| {
            add_modifier(
                document,
                bindings,
                terrain,
                order,
                NewModifier {
                    kind: tool,
                    name: format!("{} stroke", tool_label(tool)),
                    layer,
                    brush: stroke.brush,
                    stroke: bytes,
                    extra: Vec::new(),
                },
            )
        },
    )?;
    Ok(
        Outcome::new(format!("Committed terrain {} stroke", tool_label(tool)))
            .with("modifier", Value::Text(modifier.to_string()))
            .with("samples", Value::Int(index_value(stroke.samples.len())?)),
    )
}

/// One modifier about to join a stack.
pub(crate) struct NewModifier<'a> {
    pub(crate) kind: &'a str,
    pub(crate) name: String,
    pub(crate) layer: Option<NodeId>,
    pub(crate) brush: Brush,
    pub(crate) stroke: Vec<u8>,
    /// The fields only some kinds record.
    pub(crate) extra: Vec<(FieldId, Value)>,
}

/// Record a modifier child, inside the caller's transaction.
pub(crate) fn add_modifier(
    document: &mut Document,
    bindings: Bindings,
    terrain: NodeId,
    order: usize,
    new: NewModifier<'_>,
) -> Result<NodeId> {
    let fields = bindings.modifier;
    let brush = new.brush;
    let node = document.create_node(Some(terrain))?;
    document.set_name(node, new.name)?;
    let mut values = vec![
        (fields.kind, Value::Text(new.kind.to_string())),
        (fields.order, Value::Int(index_value(order)?)),
        (fields.enabled, Value::Bool(true)),
        (
            fields.layer,
            Value::Text(new.layer.map_or_else(String::new, |id| id.to_string())),
        ),
        (
            fields.brush,
            Value::Vec4([brush.radius, brush.strength, brush.falloff, brush.spacing]),
        ),
        (fields.stroke, Value::Bytes(new.stroke)),
    ];
    values.extend(new.extra);
    document.add_component(node, fields.component, values)?;
    Ok(node)
}

fn status() -> Command {
    Command::new(
        Metadata::new(
            "terrain.status",
            "Terrain Engine Status",
            "Terrain",
            "Reports what the engine last evaluated for the terrain: heights and weights digests, rendered triangles, holes in rendering and collision, and the regions whose navigation is stale.",
            EffectClass::Read,
        ),
        |context, _| Ok(context.terrain_status()),
    )
}

fn set_modifier_enabled() -> Command {
    Command::new(
        Metadata::new(
            "terrain.modifier.set-enabled",
            "Enable Terrain Modifier",
            "Terrain",
            "Enables or disables a non-destructive terrain modifier without deleting its stroke.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "modifier",
            "Stable identity of the terrain modifier.",
        ))
        .with(ParameterSpec::required(
            "enabled",
            ValueKind::Bool,
            "Whether terrain evaluation includes this modifier.",
        )),
        |context, arguments| {
            let document_id = active(context)?;
            let modifier = node_argument(arguments, "modifier")?;
            let enabled = matches!(arguments.get("enabled"), Some(Value::Bool(true)));
            let actor = context.actor();
            let document = context
                .document_mut(document_id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::find(document.schema())
                .ok_or_else(|| Problem::not_found("terrain authoring schema"))?;
            require_component(
                document,
                modifier,
                bindings.modifier.component,
                "terrain modifier",
            )?;
            document.with_transaction(
                if enabled {
                    "Enable terrain modifier"
                } else {
                    "Disable terrain modifier"
                },
                actor,
                |document| {
                    document.set_field(
                        modifier,
                        bindings.modifier.component,
                        bindings.modifier.enabled,
                        Value::Bool(enabled),
                    )
                },
            )?;
            Ok(Outcome::new(if enabled {
                "Enabled terrain modifier"
            } else {
                "Disabled terrain modifier"
            }))
        },
    )
}

fn move_modifier() -> Command {
    Command::new(
        Metadata::new(
            "terrain.modifier.move",
            "Move Terrain Modifier",
            "Terrain",
            "Moves a modifier in its terrain's deterministic evaluation order as one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text("modifier", "Stable identity of the terrain modifier."))
        .with(ParameterSpec::required("order", ValueKind::Int, "Zero-based destination in the modifier stack.")),
        |context, arguments| {
            let document_id = active(context)?;
            let modifier = node_argument(arguments, "modifier")?;
            let requested = match arguments.get("order") { Some(Value::Int(value)) => *value, _ => 0 };
            let actor = context.actor();
            let document = context.document_mut(document_id).ok_or_else(|| Problem::not_found("the active document"))?;
            let bindings = Bindings::find(document.schema()).ok_or_else(|| Problem::not_found("terrain authoring schema"))?;
            let parent = document.content().node(modifier).and_then(|node| node.parent).ok_or_else(|| Problem::not_found("the modifier's terrain"))?;
            let mut modifiers = modifier_ids(document, parent, bindings);
            let from = modifiers.iter().position(|candidate| *candidate == modifier).ok_or_else(|| Problem::not_found("that terrain modifier"))?;
            let last = modifiers.len().saturating_sub(1);
            let destination = usize::try_from(requested.max(0)).unwrap_or(last).min(last);
            let moved = modifiers.remove(from);
            modifiers.insert(destination, moved);
            document.with_transaction("Move terrain modifier", actor, |document| {
                for (order, node) in modifiers.iter().enumerate() {
                    document.set_field(*node, bindings.modifier.component, bindings.modifier.order, Value::Int(index_value(order)?))?;
                }
                Ok(())
            })?;
            Ok(Outcome::new("Moved terrain modifier").with("order", Value::Int(index_value(destination)?)))
        },
    )
}

pub(crate) fn required_text(name: &'static str, description: &'static str) -> ParameterSpec {
    ParameterSpec::required(name, ValueKind::Text, description)
}

pub(crate) fn optional_text(name: &'static str, description: &'static str) -> ParameterSpec {
    ParameterSpec::optional(
        name,
        ValueKind::Text,
        description,
        Value::Text(String::new()),
    )
}

pub(crate) fn active(context: &dyn CommandContext) -> Result<cy_editor_core::ids::DocumentId> {
    context
        .active_document()
        .ok_or_else(|| Problem::new("edit terrain", "no document is open"))
}

pub(crate) fn node_argument(
    arguments: &cy_editor_commands::Arguments,
    name: &str,
) -> Result<NodeId> {
    parse_node(arguments.text(name).unwrap_or_default())?
        .ok_or_else(|| Problem::new("edit terrain", format!("no {name} identity was given")))
}

fn parse_node(text: &str) -> Result<Option<NodeId>> {
    if text.is_empty() {
        return Ok(None);
    }
    u128::from_str_radix(text, 16)
        .map(NodeId::from_u128)
        .map(Some)
        .map_err(|_| {
            Problem::new(
                "read a terrain identity",
                "it is not a 32-digit hexadecimal node identity",
            )
        })
}

fn non_empty<'a>(value: Option<&'a str>, action: &str) -> Result<&'a str> {
    value
        .map(str::trim)
        .filter(|value| !value.is_empty())
        .ok_or_else(|| Problem::new(action, "a non-empty value is required"))
}

fn parse_tool(tool: &str) -> Result<&str> {
    if TOOLS.contains(&tool) {
        return Ok(tool);
    }
    Err(Problem::new(
        "commit a terrain stroke",
        format!("tool {tool:?} is unsupported"),
    )
    .with_remedy("use raise, lower, smooth, flatten, paint, or hole"))
}

fn tool_label(tool: &str) -> &str {
    match tool {
        "raise" => "Raise",
        "lower" => "Lower",
        "smooth" => "Smooth",
        "flatten" => "Flatten",
        "paint" => "Paint",
        "hole" => "Hole",
        _ => tool,
    }
}

pub(crate) fn require_terrain(document: &Document, node: NodeId, bindings: Bindings) -> Result<()> {
    require_component(document, node, bindings.terrain.component, "terrain root")
}

pub(crate) fn require_component(
    document: &Document,
    node: NodeId,
    component: TypeId,
    description: &str,
) -> Result<()> {
    if document.content().has_component(node, component) {
        Ok(())
    } else {
        Err(Problem::new(
            "edit terrain",
            format!("the node is not a {description}"),
        ))
    }
}

fn validate_layer(
    document: &Document,
    bindings: Bindings,
    terrain: NodeId,
    tool: &str,
    text: &str,
) -> Result<Option<NodeId>> {
    if tool != "paint" {
        if text.is_empty() {
            return Ok(None);
        }
        return Err(Problem::new(
            "commit a sculpt stroke",
            "sculpt and hole tools do not take a material layer",
        ));
    }
    require_layer(document, bindings, terrain, text)?.map_or_else(
        || {
            Err(Problem::new(
                "commit a paint stroke",
                "paint requires a material layer",
            ))
        },
        |layer| Ok(Some(layer)),
    )
}

/// The layer `text` names, checked to be this terrain's; `None` when it names none.
pub(crate) fn require_layer(
    document: &Document,
    bindings: Bindings,
    terrain: NodeId,
    text: &str,
) -> Result<Option<NodeId>> {
    let Some(layer) = parse_node(text)? else {
        return Ok(None);
    };
    require_component(
        document,
        layer,
        bindings.layer.component,
        "terrain material layer",
    )?;
    let parent = document.content().node(layer).and_then(|node| node.parent);
    if parent != Some(terrain) {
        return Err(Problem::new(
            "use a terrain material layer",
            "the material layer belongs to another terrain",
        )
        .with_remedy("use a layer whose stable identity is a child of this terrain"));
    }
    Ok(Some(layer))
}

pub(crate) fn count_children_with(document: &Document, parent: NodeId, component: TypeId) -> usize {
    document.content().node(parent).map_or(0, |node| {
        node.children
            .iter()
            .filter(|child| document.content().has_component(**child, component))
            .count()
    })
}

pub(crate) fn modifier_ids(document: &Document, parent: NodeId, bindings: Bindings) -> Vec<NodeId> {
    let mut modifiers: Vec<(i64, NodeId)> = document
        .content()
        .node(parent)
        .into_iter()
        .flat_map(|node| node.children.iter().copied())
        .filter_map(|node| {
            let Value::Int(order) = document.content().field(
                node,
                bindings.modifier.component,
                bindings.modifier.order,
            )?
            else {
                return None;
            };
            Some((*order, node))
        })
        .collect();
    modifiers.sort_by_key(|(order, node)| (*order, *node));
    modifiers.into_iter().map(|(_, node)| node).collect()
}

pub(crate) fn index_value(value: usize) -> Result<i64> {
    i64::try_from(value).map_err(|_| {
        Problem::new(
            "record terrain authoring order",
            "the stack exceeds the supported size",
        )
    })
}

/// Read-only terrain state used by the panel without becoming a second source of truth.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct TerrainStack {
    /// How large the terrain is.
    pub size: TerrainSize,
    /// The unpainted ground's material; empty when the terrain names none.
    pub ground: String,
    /// Stable ordered material layers.
    pub layers: Vec<TerrainLayer>,
    /// Stable ordered non-destructive modifiers.
    pub modifiers: Vec<TerrainModifier>,
}

/// One persisted material layer.
#[derive(Clone, PartialEq, Eq, Debug)]
pub struct TerrainLayer {
    /// Stable node identity used by paint modifiers.
    pub id: NodeId,
    /// Author-facing layer name.
    pub name: String,
    /// Project-relative material asset, or a shipped ground as `engine:ground/<name>`.
    pub material: String,
}

/// One persisted modifier: a stroke, a generator or an imported heightmap.
#[derive(Clone, PartialEq, Debug)]
pub struct TerrainModifier {
    /// Stable node identity used by commands and history.
    pub id: NodeId,
    /// Author-facing modifier name.
    pub name: String,
    /// Stable tool keyword.
    pub kind: String,
    /// Whether evaluation includes this modifier.
    pub enabled: bool,
    /// Number of ordered points retained in the stroke payload.
    pub sample_count: usize,
    /// The painted material layer, for paint.
    pub layer: Option<NodeId>,
    /// The versioned stroke payload, as the surface encoded it. A crater's centre and a road's
    /// points are its samples; empty for a modifier that stands nowhere in particular.
    pub stroke: Vec<u8>,
    /// The numbers a generator takes.
    pub numbers: Numbers,
    /// The grid a heightmap modifier names.
    pub heightmap: Option<HeightmapReference>,
}

impl TerrainModifier {
    /// The points a road runs through, each from 0 to 1 across the terrain.
    pub fn road_points(&self) -> Result<Vec<(f32, f32)>> {
        let stroke = Stroke::decode(&self.stroke)?;
        Ok(stroke.samples.iter().map(|at| (at.x, at.y)).collect())
    }
}

impl TerrainStack {
    /// Project the document's stable authoring nodes into rows for presentation.
    #[must_use]
    pub fn read(document: &Document, terrain: NodeId) -> Option<Self> {
        let bindings = Bindings::find(document.schema())?;
        if !document
            .content()
            .has_component(terrain, bindings.terrain.component)
        {
            return None;
        }
        let mut layers = Vec::new();
        let mut modifiers = Vec::new();
        for child in &document.content().node(terrain)?.children {
            layers.extend(read_layer(document, bindings, *child));
            modifiers.extend(read_modifier(document, bindings, *child));
        }
        layers.sort_by_key(|(order, layer)| (*order, layer.id));
        modifiers.sort_by_key(|(order, modifier)| (*order, modifier.id));
        Some(Self {
            size: TerrainSize::read(document, terrain),
            ground: match named_field(document, terrain, TERRAIN, "ground") {
                Some(Value::Text(ground)) => ground.clone(),
                _ => String::new(),
            },
            layers: layers.into_iter().map(|(_, layer)| layer).collect(),
            modifiers: modifiers
                .into_iter()
                .map(|(_, modifier)| modifier)
                .collect(),
        })
    }

    /// The grid the engine needs before it can evaluate this stack.
    #[must_use]
    pub fn heightmap(&self) -> Option<&HeightmapReference> {
        self.modifiers
            .iter()
            .find_map(|modifier| modifier.heightmap.as_ref())
    }
}

fn read_layer(
    document: &Document,
    bindings: Bindings,
    node: NodeId,
) -> Option<(i64, TerrainLayer)> {
    let value = |field| {
        document
            .content()
            .field(node, bindings.layer.component, field)
    };
    let (Some(Value::Text(material)), Some(Value::Int(order))) =
        (value(bindings.layer.material), value(bindings.layer.order))
    else {
        return None;
    };
    Some((
        *order,
        TerrainLayer {
            id: node,
            name: document.content().node(node)?.name.clone(),
            material: material.clone(),
        },
    ))
}

fn read_modifier(
    document: &Document,
    bindings: Bindings,
    node: NodeId,
) -> Option<(i64, TerrainModifier)> {
    let fields = bindings.modifier;
    let value = |field| document.content().field(node, fields.component, field);
    let (
        Some(Value::Text(kind)),
        Some(Value::Int(order)),
        Some(Value::Bool(enabled)),
        Some(Value::Bytes(stroke)),
    ) = (
        value(fields.kind),
        value(fields.order),
        value(fields.enabled),
        value(fields.stroke),
    )
    else {
        return None;
    };
    let layer = match value(fields.layer) {
        Some(Value::Text(text)) => parse_node(text).ok().flatten(),
        _ => None,
    };
    Some((
        *order,
        TerrainModifier {
            id: node,
            name: document.content().node(node)?.name.clone(),
            kind: kind.clone(),
            enabled: *enabled,
            sample_count: Stroke::decode(stroke).map_or(0, |stroke| stroke.samples.len()),
            layer,
            stroke: stroke.clone(),
            numbers: read_numbers(document, node),
            heightmap: (kind == HEIGHTMAP)
                .then(|| reference(document, node))
                .flatten(),
        },
    ))
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};
    use cy_editor_core::Actor;
    use cy_editor_core::brush::{Brush, Sample, Stroke};

    use super::*;
    use crate::Editor;

    fn setup() -> (Editor, Registry) {
        let mut editor = Editor::new(Actor::human("designer"));
        editor.open_document("worlds/terrain.cyworld").unwrap();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        (editor, registry)
    }

    #[allow(
        clippy::needless_pass_by_value,
        reason = "test calls mirror the registry's owned invocation arguments"
    )]
    fn invoke(registry: &Registry, editor: &mut Editor, id: &str, arguments: Arguments) -> Outcome {
        registry
            .invoke(id, &Scope::unrestricted(), editor, &arguments)
            .unwrap()
    }

    #[test]
    fn one_completed_gesture_is_one_undoable_transaction_with_stable_identity() {
        let (mut editor, registry) = setup();
        let terrain =
            invoke(&registry, &mut editor, "terrain.create", Arguments::new()).values["terrain"]
                .as_text()
                .unwrap()
                .to_string();
        let document_id = editor.workspace.active().unwrap();
        let before = editor
            .documents
            .get(document_id)
            .unwrap()
            .history()
            .entries()
            .len();
        let stroke = Stroke {
            brush: Brush::default(),
            samples: vec![
                Sample::new(0.1, 0.2, 1.0).unwrap(),
                Sample::new(0.8, 0.7, 0.5).unwrap(),
            ],
        };
        let outcome = invoke(
            &registry,
            &mut editor,
            "terrain.stroke.commit",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text("raise".into()))
                .with("stroke", Value::Bytes(stroke.encode())),
        );
        let modifier = outcome.values["modifier"].as_text().unwrap().to_string();
        let document = editor.documents.get(document_id).unwrap();
        assert_eq!(document.history().entries().len(), before + 1);
        assert!(
            document
                .content()
                .node(parse_node(&modifier).unwrap().unwrap())
                .is_some()
        );
        invoke(&registry, &mut editor, "edit.undo", Arguments::new());
        assert!(
            editor
                .documents
                .get(document_id)
                .unwrap()
                .content()
                .node(parse_node(&modifier).unwrap().unwrap())
                .is_none()
        );
        invoke(&registry, &mut editor, "edit.redo", Arguments::new());
        assert!(
            editor
                .documents
                .get(document_id)
                .unwrap()
                .content()
                .node(parse_node(&modifier).unwrap().unwrap())
                .is_some()
        );
    }

    #[test]
    fn paint_requires_a_stable_material_layer_and_disable_preserves_the_stroke() {
        let (mut editor, registry) = setup();
        let terrain =
            invoke(&registry, &mut editor, "terrain.create", Arguments::new()).values["terrain"]
                .as_text()
                .unwrap()
                .to_string();
        let layer = invoke(
            &registry,
            &mut editor,
            "terrain.layer.add",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("name", Value::Text("Rock".into()))
                .with("material", Value::Text("materials/rock.cymat".into())),
        )
        .values["layer"]
            .as_text()
            .unwrap()
            .to_string();
        let stroke = Stroke {
            brush: Brush::default(),
            samples: vec![Sample::new(0.5, 0.5, 1.0).unwrap()],
        };
        let modifier = invoke(
            &registry,
            &mut editor,
            "terrain.stroke.commit",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text("paint".into()))
                .with("layer", Value::Text(layer))
                .with("stroke", Value::Bytes(stroke.encode())),
        )
        .values["modifier"]
            .as_text()
            .unwrap()
            .to_string();
        invoke(
            &registry,
            &mut editor,
            "terrain.modifier.set-enabled",
            Arguments::new()
                .with("modifier", Value::Text(modifier))
                .with("enabled", Value::Bool(false)),
        );
        let terrain_id = parse_node(&terrain).unwrap().unwrap();
        let stack = TerrainStack::read(
            editor
                .documents
                .get(editor.workspace.active().unwrap())
                .unwrap(),
            terrain_id,
        )
        .unwrap();
        assert_eq!(stack.layers.len(), 1);
        assert_eq!(stack.modifiers.len(), 1);
        assert!(!stack.modifiers[0].enabled);
        assert_eq!(stack.modifiers[0].sample_count, 1);
    }

    fn stack_of(editor: &Editor, terrain: &str) -> TerrainStack {
        let document = editor.documents.get(editor.workspace.active().unwrap());
        TerrainStack::read(document.unwrap(), parse_node(terrain).unwrap().unwrap()).unwrap()
    }

    #[test]
    fn a_shipped_ground_is_one_undo_step_on_a_terrain_with_or_without_the_field() {
        let (mut editor, registry) = setup();
        let grass = || Value::Text("engine:ground/grass".into());
        let mut create = |arguments| {
            invoke(&registry, &mut editor, "terrain.create", arguments).values["terrain"]
                .as_text()
                .unwrap()
                .to_string()
        };
        // Made as every earlier terrain was: nothing about its ground is written.
        let sized = || {
            Arguments::new()
                .with("extent", Value::Float(256.0))
                .with("tiles", Value::Int(4))
        };
        let older = create(sized());
        let newer = create(sized().with("ground", grass()));
        assert_eq!(stack_of(&editor, &older).ground, "");
        assert_eq!(stack_of(&editor, &newer).ground, "engine:ground/grass");

        for terrain in [&older, &newer] {
            let before = stack_of(&editor, terrain);
            invoke(
                &registry,
                &mut editor,
                "terrain.ground.set",
                Arguments::new()
                    .with("terrain", Value::Text(terrain.clone()))
                    .with("ground", Value::Text("engine:ground/sand".into())),
            );
            let after = stack_of(&editor, terrain);
            assert_eq!(after.ground, "engine:ground/sand");
            assert_eq!(after.size, before.size);
            invoke(&registry, &mut editor, "edit.undo", Arguments::new());
            assert_eq!(stack_of(&editor, terrain), before);
        }
    }

    #[test]
    fn a_shipped_ground_that_does_not_exist_is_refused_and_records_nothing() {
        let (mut editor, registry) = setup();
        let terrain =
            invoke(&registry, &mut editor, "terrain.create", Arguments::new()).values["terrain"]
                .as_text()
                .unwrap()
                .to_string();
        let lava = || Value::Text("engine:ground/lava".into());
        let on = || Arguments::new().with("terrain", Value::Text(terrain.clone()));
        for (command, arguments) in [
            ("terrain.create", Arguments::new().with("ground", lava())),
            ("terrain.ground.set", on().with("ground", lava())),
            (
                "terrain.layer.add",
                on().with("name", Value::Text("Lava".into()))
                    .with("material", lava()),
            ),
        ] {
            let refused = registry
                .invoke(command, &Scope::unrestricted(), &mut editor, &arguments)
                .unwrap_err()
                .to_string();
            assert!(
                refused.contains("engine:ground/rock"),
                "{command}: {refused}"
            );
        }
        let stack = stack_of(&editor, &terrain);
        assert_eq!((stack.ground.as_str(), stack.layers.len()), ("", 0));
    }

    #[test]
    fn terrain_layers_and_modifiers_survive_world_save_and_reload() {
        let (mut editor, registry) = setup();
        let terrain = invoke(
            &registry,
            &mut editor,
            "terrain.create",
            Arguments::new().with("source", Value::Text("terrain/island.png".into())),
        )
        .values["terrain"]
            .as_text()
            .unwrap()
            .to_string();
        let layer = invoke(
            &registry,
            &mut editor,
            "terrain.layer.add",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("name", Value::Text("Grass".into()))
                .with("material", Value::Text("materials/grass.cymat".into())),
        )
        .values["layer"]
            .as_text()
            .unwrap()
            .to_string();
        let stroke = Stroke {
            brush: Brush::default(),
            samples: vec![Sample::new(0.25, 0.75, 1.0).unwrap()],
        };
        invoke(
            &registry,
            &mut editor,
            "terrain.stroke.commit",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text("paint".into()))
                .with("layer", Value::Text(layer))
                .with("stroke", Value::Bytes(stroke.encode())),
        );

        let document = editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap();
        let world = crate::worldfile::write_world(document);
        let mut reopened = Document::new("worlds/terrain.cyworld");
        crate::worldfile::load(&world, &mut reopened, Actor::system("reload")).unwrap();
        let terrain = reopened.content().roots()[0];
        let stack = TerrainStack::read(&reopened, terrain).expect("terrain authoring reloads");
        assert_eq!(stack.layers[0].material, "materials/grass.cymat");
        assert_eq!(stack.modifiers[0].kind, "paint");
        assert_eq!(stack.modifiers[0].sample_count, 1);
    }

    fn created(registry: &Registry, editor: &mut Editor) -> String {
        invoke(registry, editor, "terrain.create", Arguments::new()).values["terrain"]
            .as_text()
            .unwrap()
            .to_string()
    }

    fn request(editor: &Editor, terrain: &str) -> Vec<u8> {
        let document = editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap();
        crate::terrain_engine::evaluation_request(document, parse_node(terrain).unwrap().unwrap())
            .unwrap()
            .unwrap()
    }

    #[test]
    fn the_agent_brush_and_the_panel_stroke_record_the_same_modifier() {
        let (mut editor, registry) = setup();
        let terrain = created(&registry, &mut editor);
        let stroke = Stroke {
            brush: Brush {
                radius: 12.0,
                strength: 0.25,
                falloff: 0.75,
                spacing: Brush::default().spacing,
            },
            samples: vec![
                Sample::new(0.1, 0.2, 1.0).unwrap(),
                Sample::new(0.8, 0.7, 0.5).unwrap(),
            ],
        };
        invoke(
            &registry,
            &mut editor,
            "terrain.stroke.commit",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text("smooth".into()))
                .with("stroke", Value::Bytes(stroke.encode())),
        );
        invoke(
            &registry,
            &mut editor,
            "terrain.brush.apply",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text("smooth".into()))
                .with("points", Value::Text("0.1 0.2; 0.8, 0.7, 0.5".into()))
                .with("radius", Value::Float(12.0))
                .with("strength", Value::Float(0.25))
                .with("falloff", Value::Float(0.75)),
        );
        let stack = TerrainStack::read(
            editor
                .documents
                .get(editor.workspace.active().unwrap())
                .unwrap(),
            parse_node(&terrain).unwrap().unwrap(),
        )
        .unwrap();
        assert_eq!(stack.modifiers.len(), 2);
        assert_eq!(stack.modifiers[0].kind, stack.modifiers[1].kind);
        assert_eq!(stack.modifiers[0].stroke, stack.modifiers[1].stroke);
        assert_eq!(stack.modifiers[0].sample_count, 2);
    }

    #[test]
    fn brush_points_are_refused_when_they_are_not_on_the_surface() {
        for bad in [
            "",
            "0.5",
            "0.5 x",
            "1.5 0.5",
            "0.5 0.5 2",
            "0.1 0.2 0.3 0.4",
        ] {
            assert!(parse_points(bad).is_err(), "{bad:?} must be refused");
        }
        assert_eq!(parse_points("0.5 0.25;").unwrap().len(), 1);
    }

    #[test]
    fn every_tool_is_one_modifier_and_undo_restores_the_engine_request_byte_for_byte() {
        let (mut editor, registry) = setup();
        let terrain = created(&registry, &mut editor);
        let layer = invoke(
            &registry,
            &mut editor,
            "terrain.layer.add",
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("name", Value::Text("Rock".into()))
                .with("material", Value::Text("materials/rock.cymat".into())),
        )
        .values["layer"]
            .as_text()
            .unwrap()
            .to_string();
        for tool in TOOLS {
            let before = request(&editor, &terrain);
            let mut arguments = Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text(tool.into()))
                .with("points", Value::Text("0.3 0.3; 0.4 0.35".into()));
            if tool == "paint" {
                arguments = arguments.with("layer", Value::Text(layer.clone()));
            }
            invoke(&registry, &mut editor, "terrain.brush.apply", arguments);
            let stroked = request(&editor, &terrain);
            assert_ne!(
                stroked, before,
                "{tool} changes the stack the engine evaluates"
            );
            invoke(&registry, &mut editor, "edit.undo", Arguments::new());
            assert_eq!(
                request(&editor, &terrain),
                before,
                "undo of {tool} is exact"
            );
            invoke(&registry, &mut editor, "edit.redo", Arguments::new());
            assert_eq!(
                request(&editor, &terrain),
                stroked,
                "redo of {tool} is exact"
            );
        }
        let stack = TerrainStack::read(
            editor
                .documents
                .get(editor.workspace.active().unwrap())
                .unwrap(),
            parse_node(&terrain).unwrap().unwrap(),
        )
        .unwrap();
        let kinds: Vec<&str> = stack.modifiers.iter().map(|m| m.kind.as_str()).collect();
        assert_eq!(kinds, TOOLS);
    }

    #[test]
    fn a_hole_takes_no_layer_and_paint_requires_one() {
        let (mut editor, registry) = setup();
        let terrain = created(&registry, &mut editor);
        let arguments = |tool: &str, layer: &str| {
            Arguments::new()
                .with("terrain", Value::Text(terrain.clone()))
                .with("tool", Value::Text(tool.into()))
                .with("layer", Value::Text(layer.into()))
                .with("points", Value::Text("0.5 0.5".into()))
        };
        let refused = |arguments: Arguments, editor: &mut Editor| {
            registry
                .invoke(
                    "terrain.brush.apply",
                    &Scope::unrestricted(),
                    editor,
                    &arguments,
                )
                .is_err()
        };
        assert!(refused(arguments("paint", ""), &mut editor));
        assert!(refused(arguments("hole", &"1".repeat(32)), &mut editor));
        assert!(!refused(arguments("hole", ""), &mut editor));
    }

    #[test]
    fn disabled_and_moved_modifiers_travel_in_stack_order() {
        let (mut editor, registry) = setup();
        let terrain = created(&registry, &mut editor);
        let apply = |editor: &mut Editor, tool: &str| {
            invoke(
                &registry,
                editor,
                "terrain.brush.apply",
                Arguments::new()
                    .with("terrain", Value::Text(terrain.clone()))
                    .with("tool", Value::Text(tool.into()))
                    .with("points", Value::Text("0.5 0.5".into())),
            )
            .values["modifier"]
                .as_text()
                .unwrap()
                .to_string()
        };
        let raise = apply(&mut editor, "raise");
        let _lower = apply(&mut editor, "lower");
        invoke(
            &registry,
            &mut editor,
            "terrain.modifier.set-enabled",
            Arguments::new()
                .with("modifier", Value::Text(raise.clone()))
                .with("enabled", Value::Bool(false)),
        );
        invoke(
            &registry,
            &mut editor,
            "terrain.modifier.move",
            Arguments::new()
                .with("modifier", Value::Text(raise))
                .with("order", Value::Int(1)),
        );
        let bytes = request(&editor, &terrain);
        let mut reader = cy_editor_core::codec::Reader::new(&bytes[4 + 16 + 12..]);
        assert_eq!(reader.u32().unwrap(), 2);
        let mut ops = Vec::new();
        for _ in 0..2 {
            let _id = reader.u128().unwrap();
            assert_eq!(reader.u8().unwrap(), 0, "a brush record");
            let enabled = reader.u8().unwrap();
            let _layer = reader.u8().unwrap();
            let op = reader.u8().unwrap();
            for _ in 0..3 {
                reader.f32().unwrap();
            }
            let dabs = reader.u32().unwrap();
            for _ in 0..dabs * 3 {
                reader.f32().unwrap();
            }
            ops.push((op, enabled));
        }
        assert!(reader.is_empty());
        assert_eq!(
            ops,
            [(1, 1), (0, 0)],
            "lower first, then the disabled raise"
        );
    }
}
