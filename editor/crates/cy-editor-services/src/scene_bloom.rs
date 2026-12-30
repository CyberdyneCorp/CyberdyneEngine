// SPDX-License-Identifier: MIT
//! The world's bloom: one to a world, created as its exposure is. Creating it again selects it.

use cy_editor_commands::{Command, EffectClass, Metadata, Registry};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;

use crate::scene_actors::{active, add_fields, select_created, the_one_with};

const BLOOM: &str = "Bloom";

/// Register the bloom's creation command.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_bloom())
}

fn create_bloom() -> Command {
    let metadata = Metadata::new(
        "scene.create-bloom",
        "Create or Select Bloom",
        "Scene",
        "Creates the world's bloom, the glow around what is very bright, or selects the existing \
         one. `intensity` is how much of that light is spread, from 0 to 1; `threshold_stops` is \
         how many stops above the picture's white something must be to glow, faintly from one stop below; `scatter` is how far \
         the glow reaches, from 0 to 1. Viewport, Play and packaged games draw with it.",
        EffectClass::ReversibleMutation,
    );
    Command::new(metadata, |context, _| {
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = if let Some(node) = the_one_with(document, BLOOM) {
            node
        } else {
            document.with_transaction("Create Bloom", actor, |document| {
                let node = document.create_node(None)?;
                document.set_name(node, "Bloom")?;
                add_fields(
                    document,
                    node,
                    BLOOM,
                    &[
                        ("enabled", Value::Bool(true)),
                        ("intensity", Value::Float(0.3)),
                        ("threshold_stops", Value::Float(0.0)),
                        ("scatter", Value::Float(0.7)),
                    ],
                )?;
                Ok(node)
            })?
        };
        Ok(select_created(context, node, "Bloom selected"))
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
        editor.open_document("worlds/bloom.cyworld").unwrap();
        (editor, registry)
    }

    fn found(editor: &Editor) -> Option<cy_editor_core::ids::NodeId> {
        let id = editor.workspace.active().unwrap();
        the_one_with(editor.documents.get(id).unwrap(), BLOOM)
    }

    fn revision(editor: &Editor) -> cy_editor_core::observe::Revision {
        let id = editor.workspace.active().unwrap();
        editor.documents.get(id).unwrap().revision()
    }

    #[test]
    fn a_world_has_one_bloom_which_undo_takes_away() {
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
            run(&mut editor, "scene.create-bloom");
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
            .invoke(&registry, "scene.create-bloom", &scope, &Arguments::new())
            .unwrap();
        let entity = found(&editor).unwrap().to_string();
        let mut set = |field: &str, value: &str| {
            let arguments = Arguments::new()
                .with("entity", Value::Text(entity.clone()))
                .with("component", Value::Text(BLOOM.into()))
                .with("field", Value::Text(field.into()))
                .with("value", Value::Text(value.into()));
            let before = revision(&editor);
            let done = editor.invoke(&registry, "scene.set-field", &scope, &arguments);
            (done.is_ok(), revision(&editor) != before)
        };
        for (field, value) in [
            ("intensity", "-0.1"),
            ("intensity", "2"),
            ("scatter", "NaN"),
            ("threshold_stops", "40"),
        ] {
            assert_eq!(set(field, value), (false, false), "{field} {value}");
        }
        assert_eq!(set("intensity", "0.25"), (true, true));
    }
}
