// SPDX-License-Identifier: MIT
//! A world handed to the cook that packages it: `world.ground.export`.
//!
//! The document has one reader, and it is this editor's. A cook that read strokes, layers and roads
//! from a world file for itself would have to agree with it for ever. So the editor writes what it
//! sends the engine while the world is authored — the `terrain.evaluate` and `foliage.evaluate`
//! requests and the heightmap they need — beside the world itself, and the cook
//! (`samples/17-authored-world`) evaluates those.
//!
//! The world comes from the document, not from its file, so an export needs no save and cannot pair a
//! ground with an older world.

use std::path::{Path, PathBuf};

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, Outcome, Registry,
};
use cy_editor_core::codec::Writer;
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;
use cy_editor_documents::Document;

use crate::assets::COOKED_DIRECTORY;
use crate::foliage_plants::Plants;
use crate::project::ProjectService;
use crate::terrain::{TerrainStack, active};
use crate::terrain_engine::{evaluation_request, read_supply};
use crate::terrain_heightmap::cooked_path;

/// "CYGX", the first four bytes of an export.
const MAGIC: u32 = 0x5847_5943;
/// The layout the cook reads: the world, the terrain, foliage and heightmap payloads, and the world's
/// path, each with its length before it. A world on no heightmap has an empty one. Every node's
/// identity follows from the path, and the clouds' shapes from an identity.
pub const EXPORT_FORMAT: u32 = 1;

/// Register the export with the shared registry.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(export())
}

fn world_path(document: &Document) -> &str {
    document.assets().first().map_or("", String::as_str)
}

/// Where a world's export goes, relative to its project.
#[must_use]
pub fn export_path(world: &str) -> String {
    let stem = Path::new(world)
        .file_stem()
        .and_then(std::ffi::OsStr::to_str)
        .unwrap_or("world");
    format!("{COOKED_DIRECTORY}/worlds/{stem}.cyground")
}

/// The bytes a cook packages `document` from. `root` is where its heightmap was cooked.
///
/// # Errors
///
/// When the world has no terrain or more than one, when a stroke cannot be sent to the engine, and
/// when the heightmap is missing or is not the one the terrain was authored on.
pub fn encode(document: &Document, root: &Path, plants: &Plants) -> Result<Vec<u8>> {
    let terrain = only_terrain(document)?;
    let stack = TerrainStack::read(document, terrain)
        .ok_or_else(|| Problem::not_found("the world's terrain"))?;
    let ground = evaluation_request(document, terrain)
        .ok_or_else(|| Problem::not_found("the world's terrain"))??;
    let (foliage, _) = crate::foliage_engine::request(document, terrain, None, plants);
    let heightmap = stack
        .heightmap()
        .map(|named| read_supply(&cooked_path(root, &named.asset), named))
        .transpose()?
        .unwrap_or_default();

    let mut writer = Writer::new();
    writer.u32(MAGIC);
    writer.u32(EXPORT_FORMAT);
    writer.text(&crate::worldfile::write_world(document));
    writer.bytes(&ground);
    writer.bytes(&foliage?);
    writer.bytes(&heightmap);
    writer.text(world_path(document));
    Ok(writer.finish())
}

/// The engine evaluates one terrain at a time, and the viewport draws one.
fn only_terrain(document: &Document) -> Result<NodeId> {
    let refuse = |because: &str, remedy: &str| {
        Err(Problem::new("export the world's ground", because).with_remedy(remedy))
    };
    let mut pending = document.content().roots().to_vec();
    let mut found = Vec::new();
    while let Some(node) = pending.pop() {
        if TerrainStack::read(document, node).is_some() {
            found.push(node);
        }
        if let Some(node) = document.content().node(node) {
            pending.extend(&node.children);
        }
    }
    match found.as_slice() {
        [terrain] => Ok(*terrain),
        [] => refuse("the world has no terrain", "create one with terrain.create"),
        _ => refuse(
            "the world has more than one terrain",
            "keep the terrain the game is played on",
        ),
    }
}

fn export() -> Command {
    Command::new(
        Metadata::new(
            "world.ground.export",
            "Export World for Packaging",
            "File",
            "Writes the active world with its terrain and painted foliage as the engine is sent them, for just package world to cook. The file goes under the project's cooked assets.",
            EffectClass::IrreversibleMutation,
        ),
        run_export,
    )
}

fn run_export(context: &mut dyn CommandContext, _: &Arguments) -> Result<Outcome> {
    let id = active(context)?;
    let root = context
        .project()
        .map(|project| PathBuf::from(project.project_root()))
        .filter(|root| ProjectService::declares(root))
        .ok_or_else(|| {
            Problem::new("export the world's ground", "no project is open")
                .with_remedy("open a project first")
        })?;
    let document = context
        .document(id)
        .ok_or_else(|| Problem::not_found("the active document"))?;
    let bytes = encode(document, &root, Plants::installed())?;
    let path = export_path(world_path(document));
    write(&root.join(&path), &bytes)?;
    Ok(Outcome::new(format!("Exported the world to {path}"))
        .with("path", Value::Text(path))
        .with(
            "bytes",
            Value::Int(i64::try_from(bytes.len()).unwrap_or(i64::MAX)),
        ))
}

/// Through a sibling and a rename, so a cook never reads half an export.
fn write(path: &Path, bytes: &[u8]) -> Result<()> {
    let failed = |error: std::io::Error| {
        Problem::new(format!("write {}", path.display()), error.to_string())
    };
    if let Some(parent) = path.parent() {
        std::fs::create_dir_all(parent).map_err(failed)?;
    }
    let staging = path.with_extension("cyground.writing");
    std::fs::write(&staging, bytes).map_err(failed)?;
    std::fs::rename(&staging, path).map_err(failed)
}

#[cfg(test)]
mod tests {
    use cy_editor_core::codec::Reader;

    use super::*;
    use crate::foliage::tests::Desk;

    fn exported(desk: &Desk) -> Result<Vec<u8>> {
        encode(desk.document(), Path::new("nowhere"), Plants::installed())
    }

    #[test]
    fn an_export_is_what_the_engine_is_sent() {
        let mut desk = Desk::new();
        desk.apply("fir", &[]).unwrap();
        let bytes = exported(&desk).unwrap();
        let mut reader = Reader::new(&bytes);
        assert_eq!(reader.u32().unwrap(), MAGIC);
        assert_eq!(reader.u32().unwrap(), EXPORT_FORMAT);
        let world = String::from_utf8(reader.bytes().unwrap()).unwrap();
        assert_eq!(world, crate::worldfile::write_world(desk.document()));
        let ground = evaluation_request(desk.document(), desk.terrain);
        assert_eq!(reader.bytes().unwrap(), ground.unwrap().unwrap());
        let plants = Plants::installed();
        let (foliage, bare) =
            crate::foliage_engine::request(desk.document(), desk.terrain, None, plants);
        assert!(!bare);
        assert_eq!(reader.bytes().unwrap(), foliage.unwrap());
        assert!(reader.bytes().unwrap().is_empty(), "no heightmap");
        assert_eq!(reader.bytes().unwrap(), b"worlds/wood.cyworld");
        assert!(reader.is_empty());
        assert_eq!(bytes, exported(&desk).unwrap());
    }

    #[test]
    fn a_world_with_two_terrains_or_none_is_refused() {
        let mut desk = Desk::new();
        desk.invoke("terrain.create", Arguments::new()).unwrap();
        let problem = exported(&desk).unwrap_err();
        assert!(problem.because.contains("more than one"), "{problem}");
        desk.invoke("edit.undo", Arguments::new()).unwrap();
        desk.invoke("edit.undo", Arguments::new()).unwrap();
        let problem = exported(&desk).unwrap_err();
        assert!(problem.because.contains("no terrain"), "{problem}");
    }

    #[test]
    fn the_command_writes_under_the_cooked_assets_of_a_project() {
        let mut desk = Desk::new();
        let problem = desk
            .invoke("world.ground.export", Arguments::new())
            .unwrap_err();
        assert!(problem.because.contains("no project"), "{problem}");

        let root = std::env::temp_dir().join(format!("cy-world-export-{}", std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        std::fs::write(root.join(ProjectService::MANIFEST), "{}").unwrap();
        desk.editor = std::mem::take(&mut desk.editor).with_project(ProjectService::new(&root));
        let outcome = desk
            .invoke("world.ground.export", Arguments::new())
            .unwrap();
        let path = ".cy/cooked/worlds/wood.cyground";
        assert_eq!(outcome.values.get("path"), Some(&Value::Text(path.into())));
        let written = std::fs::read(root.join(path)).unwrap();
        assert_eq!(written, exported(&desk).unwrap());
        std::fs::remove_dir_all(&root).unwrap();
    }
}
