// SPDX-License-Identifier: MIT
//! An imported heightfield as the ground a terrain's modifiers stand on.
//!
//! `terrain.heightmap.import` runs the engine's heightfield importer over a raw grid whose
//! dimensions, sample format, spacing and range the author states, and records the cooked asset as
//! one modifier at the bottom of the stack. The document keeps the asset's identity and the content
//! hash its cooked header records, never the samples; the engine is given the cooked file once per
//! connection and the stack names it by that hash ([`crate::terrain_engine`]).

use std::fmt::Write as _;
use std::path::{Path, PathBuf};

use cy_editor_commands::{
    Arguments, AssetImportRequest, Command, CommandContext, EffectClass, Metadata, Outcome,
    ParameterSpec, Registry,
};
use cy_editor_core::brush::Brush;
use cy_editor_core::ids::{FieldId, NodeId, TypeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_documents::operation::Operation;
use cy_editor_documents::schema::DocumentSchema;

use crate::assets::{COOKED_DIRECTORY, claimed, host, within_scope};
use crate::terrain::{
    Bindings, MODIFIER, NewModifier, TerrainSize, active, add_modifier, field, index_value,
    modifier_ids, named_field, node_argument, require_terrain, required_text,
};
use crate::terrain_generators::HEIGHT_RANGE;

/// The persisted modifier kind.
pub const HEIGHTMAP: &str = "heightmap";
/// The sample formats the importer reads, in the order the panel lists them.
pub const SAMPLE_FORMATS: [&str; 3] = ["u16-le", "i16-le", "f32-le"];
/// Quads along one engine tile, which a grid's edge must be a whole number of.
pub const TILE_QUADS: i64 = 64;

const HEADER_BYTES: usize = 80;
const HASH_AT: usize = 16;
const PAYLOAD_VERSION: u32 = 1;

/// The heightmap a modifier names.
#[derive(Clone, PartialEq, Eq, Debug, Default)]
pub struct HeightmapReference {
    /// The cooked asset's stable identity, which is also its file name.
    pub asset: String,
    /// The content hash the cooked asset had when it was imported.
    pub content: [u8; 32],
}

/// What a cooked heightmap says about itself.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct CookedHeightmap {
    /// The content hash its header records. The engine verifies it against the samples.
    pub content: [u8; 32],
    /// Samples along each edge.
    pub edge: u32,
    /// Metres between samples.
    pub sample_metres: f32,
    /// The height of the lowest stored sample.
    pub height_min: f32,
    /// The height of the highest stored sample.
    pub height_max: f32,
}

impl CookedHeightmap {
    /// Read the headers of a cooked terrain asset.
    pub fn read(bytes: &[u8]) -> Result<Self> {
        let refuse = |detail: &str| Problem::new("read the cooked heightmap", detail.to_string());
        let word = |at: usize| -> Result<[u8; 4]> {
            bytes
                .get(at..at + 4)
                .and_then(|slice| slice.try_into().ok())
                .ok_or_else(|| refuse("the file is truncated"))
        };
        let payload = |field: usize| word(HEADER_BYTES + field * 4);
        let content = bytes
            .get(HASH_AT..HASH_AT + 32)
            .and_then(|slice| slice.try_into().ok())
            .ok_or_else(|| refuse("the file is truncated"))?;
        if u32::from_le_bytes(payload(0)?) != PAYLOAD_VERSION {
            return Err(refuse("its version is not one this editor reads"));
        }
        let edge = u32::from_le_bytes(payload(1)?);
        if edge != u32::from_le_bytes(payload(2)?) {
            return Err(refuse("the grid is not square"));
        }
        Ok(Self {
            content,
            edge,
            sample_metres: f32::from_le_bytes(payload(6)?),
            height_min: f32::from_le_bytes(payload(7)?),
            height_max: f32::from_le_bytes(payload(8)?),
        })
    }
}

/// Where a project keeps the cooked asset with this identity.
#[must_use]
pub fn cooked_path(root: &Path, asset: &str) -> PathBuf {
    root.join(COOKED_DIRECTORY).join(format!("{asset}.cyasset"))
}

/// The persisted fields a heightmap modifier adds to the common ones.
#[derive(Clone, Copy)]
struct Fields {
    asset: FieldId,
    content: FieldId,
}

impl Fields {
    fn declare(schema: &mut DocumentSchema, modifier: TypeId) -> Self {
        let mut text =
            |name, description| field(schema, modifier, name, ValueKind::Text, description);
        Self {
            asset: text("asset", "Identity of the cooked heightmap asset."),
            content: text(
                "content",
                "Content hash of the cooked heightmap, in hexadecimal.",
            ),
        }
    }
}

/// The heightmap a modifier node names, or `None` when it records none.
pub(crate) fn reference(document: &Document, node: NodeId) -> Option<HeightmapReference> {
    let text = |name| match named_field(document, node, MODIFIER, name) {
        Some(Value::Text(text)) => Some(text.clone()),
        _ => None,
    };
    Some(HeightmapReference {
        asset: text("asset")?,
        content: from_hex(&text("content")?)?,
    })
}

fn to_hex(bytes: &[u8; 32]) -> String {
    bytes.iter().fold(String::new(), |mut text, byte| {
        let _ = write!(text, "{byte:02x}");
        text
    })
}

fn from_hex(text: &str) -> Option<[u8; 32]> {
    if text.len() != 64 || !text.is_ascii() {
        return None;
    }
    let mut bytes = [0_u8; 32];
    for (at, byte) in bytes.iter_mut().enumerate() {
        *byte = u8::from_str_radix(&text[at * 2..at * 2 + 2], 16).ok()?;
    }
    Some(bytes)
}

/// Register the import.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(import())
}

fn import() -> Command {
    let number = |name, description| ParameterSpec::required(name, ValueKind::Float, description);
    Command::new(
        Metadata::new(
            "terrain.heightmap.import",
            "Import Terrain Heightmap",
            "Terrain",
            "Imports a raw square height grid as the ground beneath a terrain's modifiers and sizes the terrain to it, as one undoable transaction. A raw grid states nothing about itself, so its resolution, sample format, spacing and range are all required. Importing again replaces the grid and keeps every modifier.",
            EffectClass::ReversibleMutation,
        )
        .with(required_text(
            "terrain",
            "Stable identity of the terrain root.",
        ))
        .with(required_text(
            "source",
            "Project-relative .r16 or .raw file.",
        ))
        .with(ParameterSpec::required(
            "resolution",
            ValueKind::Int,
            "Samples along each edge: 64 times the tile count plus one, from 65 to 1025.",
        ))
        .with(required_text(
            "sample-format",
            "How a sample is stored: u16-le, i16-le or f32-le.",
        ))
        .with(number("sample-metres", "Metres between adjacent samples."))
        .with(number(
            "height-min",
            "Metres the lowest stored sample stands at, no less than -512.",
        ))
        .with(number(
            "height-max",
            "Metres the highest stored sample stands at, no more than 1536.",
        )),
        run_import,
    )
}

/// What the author stated about the grid, checked against what a terrain can hold.
struct Description {
    source: String,
    resolution: i64,
    format: String,
    sample_metres: f32,
    height_min: f32,
    height_max: f32,
}

impl Description {
    fn read(arguments: &Arguments) -> Result<Self> {
        let float = |name| match arguments.get(name) {
            Some(Value::Float(value)) => *value,
            _ => f32::NAN,
        };
        let text = |name| arguments.text(name).unwrap_or_default().trim().to_string();
        let described = Self {
            source: text("source"),
            resolution: match arguments.get("resolution") {
                Some(Value::Int(value)) => *value,
                _ => 0,
            },
            format: text("sample-format"),
            sample_metres: float("sample-metres"),
            height_min: float("height-min"),
            height_max: float("height-max"),
        };
        described.check()?;
        Ok(described)
    }

    fn check(&self) -> Result<()> {
        let refuse = |detail: &str, remedy: &str| {
            Err(
                Problem::new("import a terrain heightmap", detail.to_string())
                    .with_remedy(remedy.to_string()),
            )
        };
        if self.source.is_empty() {
            return refuse(
                "no source was given",
                "name a project-relative .r16 or .raw file",
            );
        }
        if !SAMPLE_FORMATS.contains(&self.format.as_str()) {
            return refuse(
                "the sample format is not one the importer reads",
                "use u16-le, i16-le or f32-le",
            );
        }
        if self.tiles().is_none() {
            return refuse(
                "the resolution is not a whole number of terrain tiles",
                "resample the grid to 64 samples per tile plus one: 65, 129, 257, 513 or 1025, or any multiple of 64 plus one between",
            );
        }
        if !(HEIGHT_RANGE.contains(&self.height_min)
            && HEIGHT_RANGE.contains(&self.height_max)
            && self.height_min < self.height_max)
        {
            return refuse(
                "the height range is not one a terrain can hold",
                "give a minimum below a maximum, both from -512 to 1536 metres",
            );
        }
        if self.sample_metres.is_nan() || self.sample_metres <= 0.0 {
            return refuse(
                "the sample spacing is not a positive distance",
                "give the metres between adjacent samples",
            );
        }
        Ok(())
    }

    /// Tiles along each edge, when the grid is a whole number of them the engine can hold.
    fn tiles(&self) -> Option<i64> {
        let quads = self.resolution.checked_sub(1)?;
        (quads % TILE_QUADS == 0 && (1..=16).contains(&(quads / TILE_QUADS)))
            .then_some(quads / TILE_QUADS)
    }

    fn request(&self) -> AssetImportRequest {
        let options = [
            ("resolution-x", self.resolution.to_string()),
            ("resolution-z", self.resolution.to_string()),
            ("sample-format", self.format.clone()),
            ("sample-metres", self.sample_metres.to_string()),
            ("height-min-metres", self.height_min.to_string()),
            ("height-max-metres", self.height_max.to_string()),
        ];
        AssetImportRequest {
            source: self.source.clone(),
            options: options
                .into_iter()
                .map(|(name, value)| (name.to_string(), value))
                .collect(),
            force: false,
        }
    }
}

#[expect(
    clippy::cast_precision_loss,
    reason = "a grid has at most 1025 samples along an edge"
)]
fn run_import(context: &mut dyn CommandContext, arguments: &Arguments) -> Result<Outcome> {
    let document_id = active(context)?;
    let terrain = node_argument(arguments, "terrain")?;
    let described = Description::read(arguments)?;
    let size = TerrainSize::checked(
        described.sample_metres * (described.resolution - 1) as f32,
        described.tiles().unwrap_or_default(),
    )?;
    {
        // Before the importer writes anything: a node that is not a terrain gets no asset.
        let document = context
            .document(document_id)
            .ok_or_else(|| Problem::not_found("the active document"))?;
        let bindings = Bindings::find(document.schema())
            .ok_or_else(|| Problem::not_found("a terrain in the active document"))?;
        require_terrain(document, terrain, bindings)?;
    }
    within_scope(context, &described.source)?;
    claimed(context, &described.source)?;
    let root = PathBuf::from(
        context
            .project()
            .ok_or_else(|| {
                Problem::new("import a terrain heightmap", "no project is open")
                    .with_remedy("open a project first")
            })?
            .project_root(),
    );
    let imported = host(context)?.import_asset(&described.request())?;
    let cooked = read_imported(&root, &imported.id, &described)?;

    let actor = context.actor();
    let document = context
        .document_mut(document_id)
        .ok_or_else(|| Problem::not_found("the active document"))?;
    let reference = HeightmapReference {
        asset: imported.id,
        content: cooked.content,
    };
    let modifier = document.with_transaction("Import terrain heightmap", actor, |document| {
        size.record(document, terrain)?;
        record_source(document, terrain, &described.source)?;
        record_ground(document, terrain, &reference)
    })?;
    Ok(Outcome::new(format!(
        "Imported {} as the terrain's ground",
        described.source
    ))
    .with("modifier", Value::Text(modifier.to_string()))
    .with("asset", Value::Text(reference.asset))
    .with("extent", Value::Float(size.extent))
    .with("tiles", Value::Int(size.tiles)))
}

/// The cooked asset the importer wrote, held to what the author described.
fn read_imported(root: &Path, asset: &str, described: &Description) -> Result<CookedHeightmap> {
    let path = cooked_path(root, asset);
    let bytes = std::fs::read(&path)
        .map_err(|error| Problem::new(format!("read {}", path.display()), error.to_string()))?;
    let cooked = CookedHeightmap::read(&bytes)?;
    if i64::from(cooked.edge) == described.resolution {
        return Ok(cooked);
    }
    Err(Problem::new(
        "import a terrain heightmap",
        format!(
            "the importer cooked {} samples along an edge, not {}",
            cooked.edge, described.resolution
        ),
    ))
}

/// Name the source on the terrain root, where the document's asset references are looked for.
fn record_source(document: &mut Document, terrain: NodeId, source: &str) -> Result<()> {
    let bindings = Bindings::declare(document.schema_mut());
    let before =
        match document
            .content()
            .field(terrain, bindings.terrain.component, bindings.terrain.source)
        {
            Some(Value::Text(text)) => text.clone(),
            _ => String::new(),
        };
    if before == source {
        return Ok(());
    }
    document.record(Operation::SetAssetReference {
        node: terrain,
        component: bindings.terrain.component,
        field: bindings.terrain.source,
        before,
        after: source.to_string(),
    })
}

/// The one heightmap modifier: replaced where it stands, or added beneath everything.
fn record_ground(
    document: &mut Document,
    terrain: NodeId,
    reference: &HeightmapReference,
) -> Result<NodeId> {
    let bindings = Bindings::declare(document.schema_mut());
    let component = bindings.modifier.component;
    let fields = Fields::declare(document.schema_mut(), component);
    let recorded = vec![
        (fields.asset, Value::Text(reference.asset.clone())),
        (fields.content, Value::Text(to_hex(&reference.content))),
    ];
    let modifiers = modifier_ids(document, terrain, bindings);
    let existing = modifiers.iter().copied().find(|node| {
        document
            .content()
            .field(*node, component, bindings.modifier.kind)
            == Some(&Value::Text(HEIGHTMAP.into()))
    });
    if let Some(existing) = existing {
        for (field, value) in recorded {
            document.set_field(existing, component, field, value)?;
        }
        return Ok(existing);
    }
    for (order, node) in modifiers.iter().enumerate() {
        document.set_field(
            *node,
            component,
            bindings.modifier.order,
            Value::Int(index_value(order + 1)?),
        )?;
    }
    add_modifier(
        document,
        bindings,
        terrain,
        0,
        NewModifier {
            kind: HEIGHTMAP,
            name: "Heightmap".into(),
            layer: None,
            brush: Brush::default(),
            stroke: Vec::new(),
            extra: recorded,
        },
    )
}

#[cfg(test)]
mod tests;
