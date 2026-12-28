// SPDX-License-Identifier: MIT
//! The world's volumetric fog and its local volumes, created as the other environment objects are.
//!
//! `VolumetricFog` is one to a world: creating it again selects it. `FogVolume` is any number of
//! them, each placed, turned and sized by its own `Transform`.

use cy_editor_commands::{
    Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::document::Document;
use cy_editor_documents::selection::Selection;

use crate::scene_actors::{active, add_fields, at, give_fields, place_sized};

const FOG: &str = "VolumetricFog";
const FOG_VOLUME: &str = "FogVolume";

/// A new volume's middle and size in metres: it stands on the ground at the origin.
const VOLUME_AT: [f32; 3] = [0.0, 2.0, 0.0];
const VOLUME_SIZE: [f32; 3] = [8.0, 4.0, 8.0];

/// How wide the banks of a new fog's and a new volume's mist are, metres.
const FOG_BANK: f32 = 12.0;
const VOLUME_BANK: f32 = 3.0;

/// The shapes the engine fills, and what a new one is called.
const SHAPES: [(&str, &str); 4] = [
    ("box", "Fog Box"),
    ("sphere", "Fog Sphere"),
    ("cylinder", "Fog Cylinder"),
    ("cone", "Fog Cone"),
];

/// Register the fog's creation commands.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_fog())?;
    registry.register(create_fog_volume())?;
    Ok(())
}

fn select(context: &mut dyn CommandContext, node: NodeId, said: &str) -> Outcome {
    let mut selection = Selection::new();
    selection.add_node(node);
    context.set_selection(selection);
    Outcome::new(said).with("entity", Value::Text(node.to_string()))
}

fn existing_fog(document: &Document) -> Option<NodeId> {
    let component = document.schema().type_named(FOG)?.id;
    document
        .content()
        .nodes()
        .find(|node| document.content().has_component(*node, component))
}

/// The mist's fields that a fog of an older world does not have, for its inspector to show.
fn missing_mist(document: &Document, node: NodeId) -> Vec<(&'static str, Value)> {
    let Some(component) = document.schema().type_named(FOG) else {
        return Vec::new();
    };
    [
        ("noise_strength", Value::Float(0.0)),
        ("noise_scale_metres", Value::Float(FOG_BANK)),
        ("noise_speed", Value::Float(1.0)),
    ]
    .into_iter()
    .filter(|(name, _)| {
        component.field_named(name).is_none_or(|field| {
            document
                .content()
                .field(node, component.id, field.id)
                .is_none()
        })
    })
    .collect()
}

fn create_fog() -> Command {
    let metadata = Metadata::new(
        "scene.create-fog",
        "Create or Select Volumetric Fog",
        "Scene",
        "Creates the world's volumetric fog or selects the existing one. Visibility, height, \
         colour, distance and quality are in the Inspector, and `noise_strength` above zero makes \
         it a mist whose banks drift on the wind (a fog from an older world is given those \
         fields, off); `enabled` turns off every fog in the world, local volumes included.",
        EffectClass::ReversibleMutation,
    );
    Command::new(metadata, |context, _| {
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = if let Some(node) = existing_fog(document) {
            let missing = missing_mist(document, node);
            if !missing.is_empty() {
                document.with_transaction("Give the Fog Its Mist", actor, |document| {
                    give_fields(document, node, FOG, &missing)
                })?;
            }
            node
        } else {
            document.with_transaction("Create Volumetric Fog", actor, |document| {
                let node = document.create_node(None)?;
                document.set_name(node, "Volumetric Fog")?;
                add_fields(
                    document,
                    node,
                    FOG,
                    &[
                        ("enabled", Value::Bool(true)),
                        ("visibility_metres", Value::Float(400.0)),
                        ("base_height_metres", Value::Float(0.0)),
                        ("falloff_height_metres", Value::Float(40.0)),
                        ("albedo.r", Value::Float(0.95)),
                        ("albedo.g", Value::Float(0.95)),
                        ("albedo.b", Value::Float(0.95)),
                        ("anisotropy", Value::Float(0.2)),
                        ("noise_strength", Value::Float(0.0)),
                        ("noise_scale_metres", Value::Float(FOG_BANK)),
                        ("noise_speed", Value::Float(1.0)),
                        ("max_distance_metres", Value::Float(500.0)),
                        ("quality", Value::Text("medium".into())),
                    ],
                )?;
                Ok(node)
            })?
        };
        Ok(select(context, node, "Volumetric Fog selected"))
    })
}

fn create_fog_volume() -> Command {
    let metadata = Metadata::new(
        "scene.create-fog-volume",
        "Create Fog Volume",
        "Scene",
        "Creates a local volume of fog. Move and turn it with the gizmo; its scale is its full \
         size in metres. It needs no global fog.",
        EffectClass::ReversibleMutation,
    )
    .with(ParameterSpec::optional(
        "shape",
        ValueKind::Text,
        "box, sphere, cylinder or cone.",
        Value::Text("box".into()),
    ))
    .with(ParameterSpec::optional(
        "at",
        ValueKind::Vec3,
        "The volume's middle in metres; standing on the ground at the origin when omitted.",
        Value::Vec3(VOLUME_AT),
    ))
    .with(ParameterSpec::optional(
        "size",
        ValueKind::Vec3,
        "The volume's full size in metres. What is round is as wide as x.",
        Value::Vec3(VOLUME_SIZE),
    ));
    Command::new(metadata, |context, arguments| {
        let shape = match arguments.text("shape").unwrap_or_default() {
            "" => "box",
            named => named,
        };
        let label = SHAPES
            .iter()
            .find(|(name, _)| *name == shape)
            .map(|(_, label)| *label)
            .ok_or_else(|| {
                Problem::new(
                    "create a fog volume",
                    format!("`{shape}` is not a fog shape"),
                )
                .with_remedy("use box, sphere, cylinder or cone")
            })?;
        let middle = arguments.get("at").map_or(VOLUME_AT, |_| at(arguments));
        let size = match arguments.get("size") {
            Some(Value::Vec3(size)) => *size,
            _ => VOLUME_SIZE,
        };
        if !size
            .iter()
            .all(|metres| metres.is_finite() && *metres > 0.0)
        {
            return Err(
                Problem::new("create a fog volume", "its size is not above zero")
                    .with_remedy("give three lengths in metres"),
            );
        }
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = document.with_transaction(format!("Create {label}"), actor, |document| {
            let node = document.create_node(None)?;
            document.set_name(node, label)?;
            place_sized(document, node, middle, [0.0, 0.0, 0.0, 1.0], size)?;
            add_fields(
                document,
                node,
                FOG_VOLUME,
                &[
                    ("enabled", Value::Bool(true)),
                    ("shape", Value::Text(shape.into())),
                    ("visibility_metres", Value::Float(20.0)),
                    ("edge_metres", Value::Float(1.0)),
                    ("albedo.r", Value::Float(0.95)),
                    ("albedo.g", Value::Float(0.95)),
                    ("albedo.b", Value::Float(0.95)),
                    ("emission.r", Value::Float(0.0)),
                    ("emission.g", Value::Float(0.0)),
                    ("emission.b", Value::Float(0.0)),
                    ("anisotropy", Value::Float(0.2)),
                    ("noise_strength", Value::Float(0.0)),
                    ("noise_scale_metres", Value::Float(VOLUME_BANK)),
                    ("noise_speed", Value::Float(1.0)),
                ],
            )?;
            Ok(node)
        })?;
        Ok(select(context, node, &format!("Created {label}")))
    })
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};

    use super::*;
    use crate::editor::Editor;

    fn session() -> (Editor, Registry) {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        editor.open_document("worlds/fog.cyworld").unwrap();
        (editor, registry)
    }

    fn run(editor: &mut Editor, registry: &Registry, command: &str, arguments: &Arguments) {
        editor
            .invoke(registry, command, &Scope::unrestricted(), arguments)
            .unwrap();
    }

    fn world(editor: &Editor) -> &Document {
        editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap()
    }

    #[test]
    fn a_world_has_one_fog_which_undo_takes_away() {
        let (mut editor, registry) = session();
        for _ in 0..2 {
            run(
                &mut editor,
                &registry,
                "scene.create-fog",
                &Arguments::new(),
            );
            assert_eq!(world(&editor).content().node_count(), 1);
            assert_eq!(
                editor.selection.get().nodes().next(),
                existing_fog(world(&editor))
            );
        }
        run(&mut editor, &registry, "edit.undo", &Arguments::new());
        assert_eq!(world(&editor).content().node_count(), 0);
        run(&mut editor, &registry, "edit.redo", &Arguments::new());
        assert!(existing_fog(world(&editor)).is_some());
    }

    #[test]
    fn a_fog_without_the_mists_fields_is_given_them_once() {
        let (mut editor, registry) = session();
        let id = editor.workspace.active().unwrap();
        let document = editor.documents.get_mut(id).unwrap();
        let node = document
            .with_transaction("Old", cy_editor_core::Actor::human("test"), |document| {
                let node = document.create_node(None)?;
                add_fields(document, node, FOG, &[("enabled", Value::Bool(false))])?;
                Ok(node)
            })
            .unwrap();
        assert_eq!(missing_mist(world(&editor), node).len(), 3);
        for _ in 0..2 {
            run(
                &mut editor,
                &registry,
                "scene.create-fog",
                &Arguments::new(),
            );
            assert_eq!(missing_mist(world(&editor), node), Vec::new());
            assert_eq!(world(&editor).content().node_count(), 1);
            let component = world(&editor).schema().type_named(FOG).unwrap();
            let enabled = component.field_named("enabled").unwrap().id;
            assert_eq!(
                world(&editor).content().field(node, component.id, enabled),
                Some(&Value::Bool(false))
            );
        }
        // One undo: the second time there was nothing to give.
        run(&mut editor, &registry, "edit.undo", &Arguments::new());
        assert_eq!(missing_mist(world(&editor), node).len(), 3);
    }

    #[test]
    fn a_volume_is_placed_and_sized_by_its_transform() {
        let (mut editor, registry) = session();
        for (shape, label) in SHAPES {
            run(
                &mut editor,
                &registry,
                "scene.create-fog-volume",
                &Arguments::new()
                    .with("shape", Value::Text(shape.into()))
                    .with("at", Value::Vec3([1.0, 2.0, 3.0]))
                    .with("size", Value::Vec3([4.0, 5.0, 6.0])),
            );
            let node = editor.selection.get().nodes().next().unwrap();
            let document = world(&editor);
            assert_eq!(document.content().node(node).unwrap().name, label);
            let value = |component: &str, field: &str| {
                let component = document.schema().type_named(component).unwrap();
                document
                    .content()
                    .field(node, component.id, component.field_named(field).unwrap().id)
                    .cloned()
            };
            assert_eq!(value(FOG_VOLUME, "shape"), Some(Value::Text(shape.into())));
            assert_eq!(
                value("Transform", "translation"),
                Some(Value::Vec3([1.0, 2.0, 3.0]))
            );
            assert_eq!(
                value("Transform", "scale"),
                Some(Value::Vec3([4.0, 5.0, 6.0]))
            );
        }
        assert_eq!(world(&editor).content().node_count(), SHAPES.len());
        for _ in SHAPES {
            run(&mut editor, &registry, "edit.undo", &Arguments::new());
        }
        assert_eq!(world(&editor).content().node_count(), 0);
    }

    #[test]
    fn a_volume_that_cannot_be_is_refused_and_leaves_nothing() {
        let (mut editor, registry) = session();
        for arguments in [
            Arguments::new().with("shape", Value::Text("torus".into())),
            Arguments::new().with("size", Value::Vec3([1.0, 0.0, 1.0])),
        ] {
            assert!(
                editor
                    .invoke(
                        &registry,
                        "scene.create-fog-volume",
                        &Scope::unrestricted(),
                        &arguments
                    )
                    .is_err()
            );
        }
        assert_eq!(world(&editor).content().node_count(), 0);
    }
}
