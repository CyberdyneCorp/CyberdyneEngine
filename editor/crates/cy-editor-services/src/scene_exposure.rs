// SPDX-License-Identifier: MIT
//! The world's exposure: one to a world, created as its fog is. Creating it again selects it.

use cy_editor_commands::{Command, EffectClass, Metadata, Registry};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;

use crate::scene_actors::{active, add_fields, select_created, the_one_with};

const EXPOSURE: &str = "Exposure";

/// Register the exposure's creation command.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(create_exposure())
}

fn create_exposure() -> Command {
    let metadata = Metadata::new(
        "scene.create-exposure",
        "Create or Select Exposure",
        "Scene",
        "Creates the world's exposure or selects the existing one. `mode` is manual or automatic; \
         `ev100` is about 15 at noon and 4 in a street at night, and a lower one is a brighter \
         picture. `sky_stops` is how much darker than noon's the sky's own light is, from 0 down: \
         about -12 at dusk. Viewport, Play and packaged games draw with it.",
        EffectClass::ReversibleMutation,
    );
    Command::new(metadata, |context, _| {
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = if let Some(node) = the_one_with(document, EXPOSURE) {
            node
        } else {
            document.with_transaction("Create Exposure", actor, |document| {
                let node = document.create_node(None)?;
                document.set_name(node, "Exposure")?;
                add_fields(
                    document,
                    node,
                    EXPOSURE,
                    &[
                        ("enabled", Value::Bool(true)),
                        ("mode", Value::Text("manual".into())),
                        // What a world without one is drawn at.
                        ("ev100", Value::Float(15.74)),
                        ("sky_stops", Value::Float(0.0)),
                        ("compensation_stops", Value::Float(0.0)),
                        ("min_ev100", Value::Float(0.0)),
                        ("max_ev100", Value::Float(16.0)),
                        ("brightening_per_second", Value::Float(3.0)),
                        ("darkening_per_second", Value::Float(1.0)),
                    ],
                )?;
                Ok(node)
            })?
        };
        Ok(select_created(context, node, "Exposure selected"))
    })
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};

    use super::*;
    use crate::editor::Editor;

    #[test]
    fn a_world_has_one_exposure_which_undo_takes_away() {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let id = editor.open_document("worlds/exposure.cyworld").unwrap();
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
        let found = |editor: &Editor| the_one_with(editor.documents.get(id).unwrap(), EXPOSURE);
        for _ in 0..2 {
            run(&mut editor, "scene.create-exposure");
            let document = editor.documents.get(id).unwrap();
            assert_eq!(document.content().node_count(), 1);
            assert_eq!(editor.selection.get().nodes().next(), found(&editor));
        }
        run(&mut editor, "edit.undo");
        assert_eq!(found(&editor), None);
        run(&mut editor, "edit.redo");
        assert!(found(&editor).is_some());
    }
}
