// SPDX-License-Identifier: MIT
//! The lakes and pools of a world, created as the other environment objects are.
//!
//! `Lake` is any number of them, each placed, turned and sized by its own `Transform`: the height
//! of its translation is the water's level.

use cy_editor_commands::{Command, EffectClass, Metadata, ParameterSpec, Registry};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};

use crate::scene_actors::{active, add_fields, at, place_sized, select_created};

const LAKE: &str = "Lake";

/// Where a new one is and its full size in metres, whose middle number is not used.
const LAKE_AT: [f32; 3] = [0.0, 0.0, 0.0];
const LAKE_SIZE: [f32; 3] = [40.0, 1.0, 40.0];

/// The shapes the engine fills, and what a new one is called.
const SHAPES: [(&str, &str); 2] = [("ellipse", "Lake"), ("box", "Pool")];

/// Register the lakes' creation command.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_lake())
}

fn create_lake() -> Command {
    let metadata = Metadata::new(
        "scene.create-lake",
        "Create Lake",
        "Scene",
        "Creates a lake or a pool, one of any number. Its height is the water's level, and its \
         scale's x and z are its full size in metres; the ground that stands above the level hides \
         it, so make it wider than the hollow it fills. The world's wind raises its ripples.",
        EffectClass::ReversibleMutation,
    )
    .with(ParameterSpec::optional(
        "shape",
        ValueKind::Text,
        "The outline of its water: ellipse or box.",
        Value::Text("ellipse".into()),
    ))
    .with(ParameterSpec::optional(
        "at",
        ValueKind::Vec3,
        "The middle of the surface in metres.",
        Value::Vec3(LAKE_AT),
    ))
    .with(ParameterSpec::optional(
        "size",
        ValueKind::Vec3,
        "The full size in metres along x and z; y is not used.",
        Value::Vec3(LAKE_SIZE),
    ));
    Command::new(metadata, |context, arguments| {
        let shape = match arguments.text("shape").unwrap_or_default() {
            "" => "ellipse",
            named => named,
        };
        let label = SHAPES
            .iter()
            .find(|(name, _)| *name == shape)
            .map(|(_, label)| *label)
            .ok_or_else(|| {
                Problem::new("create a lake", format!("`{shape}` is not a lake's shape"))
                    .with_remedy("use ellipse or box")
            })?;
        let middle = arguments.get("at").map_or(LAKE_AT, |_| at(arguments));
        let size = match arguments.get("size") {
            Some(Value::Vec3([along, _, across])) => [*along, 1.0, *across],
            _ => LAKE_SIZE,
        };
        if !size
            .iter()
            .all(|metres| metres.is_finite() && *metres > 0.0)
        {
            return Err(Problem::new("create a lake", "its size is not above zero")
                .with_remedy("give its lengths along x and z in metres"));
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
                LAKE,
                &[
                    ("enabled", Value::Bool(true)),
                    ("shape", Value::Text(shape.into())),
                    ("depth_metres", Value::Float(30.0)),
                    ("clarity_metres", Value::Float(8.0)),
                    ("silt", Value::Float(0.25)),
                    ("ripples", Value::Float(1.0)),
                    ("foam", Value::Float(0.4)),
                    ("caustic_strength", Value::Float(1.0)),
                ],
            )?;
            Ok(node)
        })?;
        Ok(select_created(context, node, &format!("Created {label}")))
    })
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};
    use cy_editor_documents::Document;

    use super::*;
    use crate::editor::Editor;

    fn session() -> (Editor, Registry) {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        editor.open_document("worlds/lake.cyworld").unwrap();
        (editor, registry)
    }

    fn world(editor: &Editor) -> &Document {
        editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap()
    }

    #[test]
    fn a_world_has_as_many_lakes_as_are_made_each_where_it_was_put() {
        let (mut editor, registry) = session();
        for (index, (shape, label)) in SHAPES.into_iter().enumerate() {
            editor
                .invoke(
                    &registry,
                    "scene.create-lake",
                    &Scope::unrestricted(),
                    &Arguments::new()
                        .with("shape", Value::Text(shape.into()))
                        .with("at", Value::Vec3([1.0, 2.0, 3.0]))
                        .with("size", Value::Vec3([4.0, 0.0, 6.0])),
                )
                .unwrap();
            let node = editor.selection.get().nodes().next().unwrap();
            let document = world(&editor);
            assert_eq!(document.content().node_count(), index + 1);
            assert_eq!(document.content().node(node).unwrap().name, label);
            let value = |component: &str, field: &str| {
                let component = document.schema().type_named(component).unwrap();
                document
                    .content()
                    .field(node, component.id, component.field_named(field).unwrap().id)
                    .cloned()
            };
            assert_eq!(value(LAKE, "shape"), Some(Value::Text(shape.into())));
            assert_eq!(
                value("Transform", "translation"),
                Some(Value::Vec3([1.0, 2.0, 3.0]))
            );
            assert_eq!(
                value("Transform", "scale"),
                Some(Value::Vec3([4.0, 1.0, 6.0]))
            );
        }
        editor
            .invoke(
                &registry,
                "edit.undo",
                &Scope::unrestricted(),
                &Arguments::new(),
            )
            .unwrap();
        assert_eq!(world(&editor).content().node_count(), 1);
    }

    #[test]
    fn a_lake_of_no_shape_or_no_size_is_refused_and_leaves_the_world_alone() {
        let (mut editor, registry) = session();
        for bad in [
            Arguments::new().with("shape", Value::Text("star".into())),
            Arguments::new().with("size", Value::Vec3([0.0, 1.0, 5.0])),
            Arguments::new().with("size", Value::Vec3([5.0, 1.0, f32::NAN])),
        ] {
            editor
                .invoke(&registry, "scene.create-lake", &Scope::unrestricted(), &bad)
                .unwrap_err();
        }
        assert_eq!(world(&editor).content().node_count(), 0);
    }
}
