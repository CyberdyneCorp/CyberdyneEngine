// SPDX-License-Identifier: MIT
//! What a camera of the world has of its own: depth of field and motion blur, each a component of
//! the object that is the `Camera`.
//!
//! `samples/effects/authored_lens.h` reads them. The viewport draws them only through a camera.

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, ParameterSpec, Registry,
};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;

use crate::builtin::parse_node;
use crate::scene_actors::{active, add_fields, select_created};

const CAMERA: &str = "Camera";

struct CameraEffect {
    command: &'static str,
    label: &'static str,
    component: &'static str,
    description: &'static str,
    /// Its numbers. `enabled` is every one's.
    fields: &'static [(&'static str, f32)],
}

const CAMERA_EFFECTS: [CameraEffect; 2] = [
    CameraEffect {
        command: "scene.add-depth-of-field",
        label: "Add Depth of Field",
        component: "DepthOfField",
        description: "Gives a camera depth of field, or selects the camera that has it. \
                      `focus_distance` is how far from the camera things are sharp, in metres; \
                      `blur` is how blurred the farthest things are, as a radius in percent of the \
                      picture's height, up to 3. It is drawn in the Game view, in Play and in \
                      packaged games, and never in the view the world is edited in. Without \
                      `entity` it is the selected camera, or else the world's first.",
        fields: &[("focus_distance", 5.0), ("blur", 1.0)],
    },
    CameraEffect {
        command: "scene.add-motion-blur",
        label: "Add Motion Blur",
        component: "MotionBlur",
        description: "Gives a camera motion blur, or selects the camera that has it. `amount` is \
                      how much of the time between two pictures the shutter is open, from 0 to 1; \
                      `camera` is the share of the camera's own motion, 0 to blur moving objects \
                      alone. It is drawn in the Game view, in Play and in packaged games, and \
                      never in the view the world is edited in. Without `entity` it is the selected \
                      camera, or else the world's first.",
        fields: &[("amount", 0.5), ("camera", 1.0)],
    },
];

/// Register the command of every effect.
pub fn register(registry: &mut Registry) -> Result<()> {
    for effect in &CAMERA_EFFECTS {
        registry.register(add(effect))?;
    }
    Ok(())
}

fn has(document: &Document, node: NodeId, component: &str) -> bool {
    document
        .schema()
        .type_named(component)
        .is_some_and(|known| document.content().has_component(node, known.id))
}

/// The camera a command is about: the one named, the one selected, or the world's first.
fn camera_of(
    context: &dyn CommandContext,
    document: &Document,
    arguments: &Arguments,
) -> Result<NodeId> {
    if let Some(named) = parse_node(arguments.text("entity").unwrap_or_default())? {
        return if has(document, named, CAMERA) {
            Ok(named)
        } else {
            Err(Problem::new(
                "give a camera an effect",
                "the entity has no Camera",
            ))
        };
    }
    let selected = context.selection().nodes();
    selected
        .chain(document.content().nodes().collect::<Vec<_>>())
        .find(|node| has(document, *node, CAMERA))
        .ok_or_else(|| {
            Problem::new("give a camera an effect", "the world has no camera")
                .with_remedy("create one with scene.create-camera")
        })
}

fn add(effect: &'static CameraEffect) -> Command {
    let metadata = Metadata::new(
        effect.command,
        effect.label,
        "Scene",
        effect.description,
        EffectClass::ReversibleMutation,
    )
    .with(ParameterSpec::optional(
        "entity",
        ValueKind::Text,
        "The camera's stable identity: 32 hex digits.",
        Value::Text(String::new()),
    ));
    Command::new(metadata, |context, arguments| {
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let camera = camera_of(context, document, arguments)?;
        if !has(document, camera, effect.component) {
            let mut fields = vec![("enabled", Value::Bool(true))];
            fields.extend(
                effect
                    .fields
                    .iter()
                    .map(|(name, starts)| (*name, Value::Float(*starts))),
            );
            context
                .document_mut(id)
                .ok_or_else(|| Problem::not_found("the world"))?
                .with_transaction(effect.label, actor, |document| {
                    add_fields(document, camera, effect.component, &fields)
                })?;
        }
        Ok(select_created(context, camera, "Camera selected"))
    })
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::Scope;

    use super::*;
    use crate::editor::Editor;
    use crate::engine_fields::ENGINE_FIELDS;

    fn run(editor: &mut Editor, command: &str, arguments: &Arguments) -> Result<()> {
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        editor
            .invoke(&registry, command, &Scope::unrestricted(), arguments)
            .map(|_| ())
    }

    fn with(editor: &Editor, component: &str) -> Vec<NodeId> {
        let id = editor.workspace.active().unwrap();
        let document = editor.documents.get(id).unwrap();
        document
            .content()
            .nodes()
            .filter(|node| has(document, *node, component))
            .collect()
    }

    #[test]
    fn a_camera_is_given_an_effect_once_and_undo_takes_it_away() {
        for effect in &CAMERA_EFFECTS {
            let mut editor = Editor::default();
            editor.open_document("worlds/lens.cyworld").unwrap();
            let none = Arguments::new();
            assert!(run(&mut editor, effect.command, &none).is_err());
            run(&mut editor, "scene.create-camera", &none).unwrap();
            for _ in 0..2 {
                run(&mut editor, effect.command, &none).unwrap();
                assert_eq!(with(&editor, effect.component), with(&editor, CAMERA));
            }
            run(&mut editor, "edit.undo", &none).unwrap();
            assert!(with(&editor, effect.component).is_empty());
            assert_eq!(with(&editor, CAMERA).len(), 1);
            run(&mut editor, "edit.redo", &none).unwrap();
            assert_eq!(with(&editor, effect.component).len(), 1);
        }
    }

    #[test]
    fn the_selected_camera_goes_before_the_first_and_the_named_one_before_both() {
        let mut editor = Editor::default();
        editor.open_document("worlds/lens.cyworld").unwrap();
        let none = Arguments::new();
        run(&mut editor, "scene.create-camera", &none).unwrap();
        let first = with(&editor, CAMERA)[0];
        run(&mut editor, "scene.create-camera", &none).unwrap();
        let second = editor.selection.get().nodes().next().unwrap();
        assert_ne!(first, second);
        run(&mut editor, "scene.add-motion-blur", &none).unwrap();
        assert_eq!(with(&editor, "MotionBlur"), [second]);
        let named = Arguments::new().with("entity", Value::Text(first.to_string()));
        run(&mut editor, "scene.add-depth-of-field", &named).unwrap();
        assert_eq!(with(&editor, "DepthOfField"), [first]);
        // What is no camera has neither.
        run(&mut editor, "scene.create-bloom", &none).unwrap();
        let bloom = editor.selection.get().nodes().next().unwrap();
        let named = Arguments::new().with("entity", Value::Text(bloom.to_string()));
        assert!(run(&mut editor, "scene.add-motion-blur", &named).is_err());
    }

    #[test]
    fn every_number_has_a_range_that_holds_what_it_starts_at() {
        for effect in &CAMERA_EFFECTS {
            for (field, starts) in effect.fields {
                let known = ENGINE_FIELDS
                    .iter()
                    .find(|known| known.component == effect.component && known.field == *field)
                    .unwrap_or_else(|| panic!("{}.{field} has no range", effect.component));
                assert!((known.minimum..=known.maximum).contains(starts));
            }
        }
    }
}
