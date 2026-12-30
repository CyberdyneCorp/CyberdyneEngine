// SPDX-License-Identifier: MIT
//! Decals: pictures painted on whatever stands inside a box, each an object of its own.
//!
//! `samples/effects/authored_decals.h` reads them. The box is the object's `Transform`: its scale is
//! the full size in metres, and it is painted along its own -Y, so one that is not turned lies on
//! the ground.

use cy_editor_commands::{
    Command, CommandContext, EffectClass, Metadata, ParameterSpec, ProjectHost, Registry,
};
use cy_editor_core::ids::{FieldId, NodeId, TypeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};

use cy_editor_documents::Document;

use crate::scene_actors::{active, add_fields, at, place_sized, select_created};

/// The component of a decal, and its field that names an imported texture.
pub const DECAL: &str = "Decal";
/// See [`DECAL`].
pub const IMAGE: &str = "image";

/// Half above the ground and half below, so that it reaches down into a dip and up onto a kerb.
const DECAL_SIZE: [f32; 3] = [2.0, 1.0, 2.0];

/// Register the decals' creation command.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_decal())
}

/// The identity by which a world and a package know an imported texture of the project.
pub(crate) fn texture_identity(project: &dyn ProjectHost, path: &str) -> Result<String> {
    let refused = |because: &str, remedy: &str| {
        Err(Problem::new(format!("use {path} as an image"), because).with_remedy(remedy.to_owned()))
    };
    if !project.source_exists(path) {
        return Err(Problem::not_found(format!("asset {path}")));
    }
    let Ok(meta) = project.read_source(&format!("{path}.meta")) else {
        return refused(
            "it was not imported",
            "import it first, with `asset.import`",
        );
    };
    let field = |name: &str| {
        meta.lines().find_map(|line| {
            let (key, value) = line.split_once('=')?;
            (key.trim() == name).then(|| value.trim().trim_matches('"').to_owned())
        })
    };
    if field("kind").as_deref() != Some("texture") {
        return refused("it is not a texture", "choose an image file");
    }
    field("id").map_or_else(
        || refused("its .meta has no id", "import it again"),
        |identity| Ok(identity),
    )
}

/// The field of a decal that takes an image, and what it holds.
pub(crate) fn image_field(document: &Document, node: NodeId) -> Result<(TypeId, FieldId, String)> {
    let not_one = || {
        Problem::new(
            "assign an image",
            "the entity is not a decal, and an image is neither a mesh nor a material",
        )
        .with_remedy("drop the image onto an object with a Decal")
    };
    let (component, field) = document
        .schema()
        .types()
        .find(|known| known.name == DECAL)
        .and_then(|known| {
            let field = known.fields.iter().find(|field| field.name == IMAGE)?;
            Some((known.id, field.id))
        })
        .ok_or_else(not_one)?;
    match document.content().field(node, component, field) {
        Some(Value::Text(before)) => Ok((component, field, before.clone())),
        _ => Err(not_one()),
    }
}

fn image_of(context: &mut dyn CommandContext, path: &str) -> Result<String> {
    if path.is_empty() {
        return Ok(String::new());
    }
    let project = context
        .project()
        .ok_or_else(|| Problem::not_found("the project"))?;
    texture_identity(project, path)
}

fn create_decal() -> Command {
    let metadata = Metadata::new(
        "scene.create-decal",
        "Create Decal",
        "Scene",
        "Creates a decal: a picture painted on the ground, the walls and the meshes inside its box. \
         Move, turn and size it with the gizmo; its scale is the box's full size in metres, and it \
         is painted downwards, along the box's own -Y. What moves with a skeleton takes it only \
         when `on_characters` is set.",
        EffectClass::ReversibleMutation,
    )
    .with(ParameterSpec::optional(
        "image",
        ValueKind::Text,
        "An imported texture of the project, by its path. Its alpha is where the decal is. A plain \
         patch of colour when omitted.",
        Value::Text(String::new()),
    ))
    .with(ParameterSpec::optional(
        "at",
        ValueKind::Vec3,
        "The middle of its box in metres; the origin when omitted.",
        Value::Vec3([0.0, 0.0, 0.0]),
    ))
    .with(ParameterSpec::optional(
        "size",
        ValueKind::Vec3,
        "The box's full size in metres: the picture's width, the depth it reaches, the picture's \
         height.",
        Value::Vec3(DECAL_SIZE),
    ));
    Command::new(metadata, |context, arguments| {
        let image = image_of(context, arguments.text("image").unwrap_or_default().trim())?;
        let size = match arguments.get("size") {
            Some(Value::Vec3(size)) => *size,
            _ => DECAL_SIZE,
        };
        if !size
            .iter()
            .all(|metres| metres.is_finite() && *metres > 0.0)
        {
            return Err(Problem::new("create a decal", "its size is not above zero")
                .with_remedy("give three lengths in metres"));
        }
        let middle = at(arguments);
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = document.with_transaction("Create Decal", actor, |document| {
            let node = document.create_node(None)?;
            document.set_name(node, "Decal")?;
            place_sized(document, node, middle, [0.0, 0.0, 0.0, 1.0], size)?;
            add_fields(
                document,
                node,
                DECAL,
                &[
                    ("enabled", Value::Bool(true)),
                    (IMAGE, Value::Text(image)),
                    ("colour.r", Value::Float(1.0)),
                    ("colour.g", Value::Float(1.0)),
                    ("colour.b", Value::Float(1.0)),
                    ("roughness", Value::Float(0.8)),
                    ("opacity", Value::Float(1.0)),
                    ("fade_angle", Value::Float(65.0)),
                    ("distance_metres", Value::Float(100.0)),
                    ("order", Value::Int(0)),
                    ("on_characters", Value::Bool(false)),
                ],
            )?;
            Ok(node)
        })?;
        Ok(select_created(context, node, "Created Decal"))
    })
}
