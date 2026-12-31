// SPDX-License-Identifier: MIT
//! The world's wind: one to a world, created as its bloom is. Creating it again selects it.

use cy_editor_commands::{Command, EffectClass, Metadata, Registry};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;

use crate::scene_actors::{active, add_fields, select_created, the_one_with};

const WIND: &str = "Wind";

/// Register the wind's creation command.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_wind())
}

fn create_wind() -> Command {
    let metadata = Metadata::new(
        "scene.create-wind",
        "Create or Select Wind",
        "Scene",
        "Creates the world's wind, which trees, grass, mist, clouds, lakes and the ocean follow, or \
         selects the existing one. `direction_degrees` is where it blows to, 0 along +x and 90 along \
         +z; `speed_mps` is metres a second, from 0, where nothing moves, to 50; `gustiness` is how \
         much of that comes and goes, from 0 to 1. A world without one has a light breeze. \
         Viewport, Play and packaged games draw with it.",
        EffectClass::ReversibleMutation,
    );
    Command::new(metadata, |context, _| {
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = if let Some(node) = the_one_with(document, WIND) {
            node
        } else {
            document.with_transaction("Create Wind", actor, |document| {
                let node = document.create_node(None)?;
                document.set_name(node, "Wind")?;
                add_fields(
                    document,
                    node,
                    WIND,
                    &[
                        ("enabled", Value::Bool(true)),
                        ("direction_degrees", Value::Float(30.0)),
                        ("speed_mps", Value::Float(3.0)),
                        ("gustiness", Value::Float(0.3)),
                    ],
                )?;
                Ok(node)
            })?
        };
        Ok(select_created(context, node, "Wind selected"))
    })
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};

    use super::*;
    use crate::editor::Editor;

    fn editor() -> (Editor, Registry) {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        editor.open_document("worlds/wind.cyworld").unwrap();
        (editor, registry)
    }

    fn found(editor: &Editor) -> Option<cy_editor_core::ids::NodeId> {
        let id = editor.workspace.active().unwrap();
        the_one_with(editor.documents.get(id).unwrap(), WIND)
    }

    fn revision(editor: &Editor) -> cy_editor_core::observe::Revision {
        let id = editor.workspace.active().unwrap();
        editor.documents.get(id).unwrap().revision()
    }

    #[test]
    fn a_world_has_one_wind_which_undo_takes_away() {
        let (mut editor, registry) = editor();
        let run = |editor: &mut Editor, command: &str| {
            editor
                .invoke(
                    &registry,
                    command,
                    &Scope::unrestricted(),
                    &Arguments::new(),
                )
                .unwrap();
        };
        for _ in 0..2 {
            run(&mut editor, "scene.create-wind");
            let id = editor.workspace.active().unwrap();
            let document = editor.documents.get(id).unwrap();
            assert_eq!(document.content().node_count(), 1);
            assert_eq!(editor.selection.get().nodes().next(), found(&editor));
        }
        run(&mut editor, "edit.undo");
        assert_eq!(found(&editor), None);
        run(&mut editor, "edit.redo");
        assert!(found(&editor).is_some());
    }

    #[test]
    fn a_number_the_engine_would_not_take_is_refused_and_leaves_the_world_alone() {
        let (mut editor, registry) = editor();
        let scope = Scope::unrestricted();
        editor
            .invoke(&registry, "scene.create-wind", &scope, &Arguments::new())
            .unwrap();
        let entity = found(&editor).unwrap().to_string();
        let mut set = |field: &str, value: &str| {
            let arguments = Arguments::new()
                .with("entity", Value::Text(entity.clone()))
                .with("component", Value::Text(WIND.into()))
                .with("field", Value::Text(field.into()))
                .with("value", Value::Text(value.into()));
            let before = revision(&editor);
            let done = editor.invoke(&registry, "scene.set-field", &scope, &arguments);
            (done.is_ok(), revision(&editor) != before)
        };
        for (field, value) in [
            ("speed_mps", "-1"),
            ("speed_mps", "80"),
            ("gustiness", "NaN"),
            ("direction_degrees", "400"),
        ] {
            assert_eq!(set(field, value), (false, false), "{field} {value}");
        }
        assert_eq!(set("speed_mps", "12"), (true, true));
    }
}
