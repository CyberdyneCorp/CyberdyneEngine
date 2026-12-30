// SPDX-License-Identifier: MIT
//! The world's effects that are one object each, created as its bloom is: creating one again selects it.
//!
//! `samples/effects` reads them. A new one is a row of [`WORLD_EFFECTS`], its ranges in
//! [`crate::engine_fields`], and its line of the Create menu.

use cy_editor_commands::{Command, EffectClass, Metadata, Registry};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;

use crate::scene_actors::{active, add_fields, select_created, the_one_with};

/// A field's value in a table, which holds no text of its own.
#[derive(Clone, Copy, Debug)]
enum Starts {
    Bool(bool),
    Float(f32),
    /// A text that is empty.
    Nothing,
}

impl From<Starts> for Value {
    fn from(starts: Starts) -> Self {
        match starts {
            Starts::Bool(value) => Self::Bool(value),
            Starts::Float(value) => Self::Float(value),
            Starts::Nothing => Self::Text(String::new()),
        }
    }
}

/// One effect: the command that creates it, and the component it is.
struct WorldEffect {
    command: &'static str,
    label: &'static str,
    /// The object's name in the outliner.
    name: &'static str,
    component: &'static str,
    description: &'static str,
    fields: &'static [(&'static str, Starts)],
}

const WORLD_EFFECTS: [WorldEffect; 4] = [
    WorldEffect {
        command: "scene.create-ambient-occlusion",
        label: "Create or Select Ambient Occlusion",
        name: "Ambient Occlusion",
        component: "AmbientOcclusion",
        description: "Creates the world's ambient occlusion, which darkens the corners and contacts \
                      that the light of the sky does not reach, or selects the existing one. \
                      `radius` is how far a surface looks for what hides the sky, in metres; \
                      `strength` is 1 for what the geometry gives, up to 4 for darker. The light \
                      of the sun and of lamps is not changed. Viewport, Play and packaged games \
                      draw with it.",
        fields: &[
            ("enabled", Starts::Bool(true)),
            ("radius", Starts::Float(1.0)),
            ("strength", Starts::Float(1.0)),
        ],
    },
    WorldEffect {
        command: "scene.create-contact-shadows",
        label: "Create or Select Contact Shadows",
        name: "Contact Shadows",
        component: "ContactShadows",
        description: "Creates the world's contact shadows, the sun's shadow in the last centimetres \
                      between an object and what it stands on, or selects the existing one. \
                      `length` is how far towards the sun a surface looks, in metres; `strength` \
                      is how dark they are, from 0 to 1. They need a sun that casts shadows. \
                      Viewport, Play and packaged games draw with them.",
        fields: &[
            ("enabled", Starts::Bool(true)),
            ("length", Starts::Float(0.3)),
            ("strength", Starts::Float(1.0)),
        ],
    },
    WorldEffect {
        command: "scene.create-colour-grading",
        label: "Create or Select Colour Grading",
        name: "Colour Grading",
        component: "ColourGrading",
        description: "Creates the world's colour grading, the colours of the finished picture, or \
                      selects the existing one. `warmth` and `tint` go from -1 to 1 about 0; \
                      `contrast` and `saturation` from 0 to 2 about 1; `lift`, `gamma` and `gain` \
                      colour the dark, the middle and the bright tones. `look` names a .cygrade or \
                      a .cube file of the project. `vignette` darkens the corners and `grain` adds \
                      a film's noise, each from 0 to 1. As created it changes nothing. Viewport, \
                      Play and packaged games draw with it.",
        fields: &[
            ("enabled", Starts::Bool(true)),
            ("warmth", Starts::Float(0.0)),
            ("tint", Starts::Float(0.0)),
            ("contrast", Starts::Float(1.0)),
            ("saturation", Starts::Float(1.0)),
            ("lift.r", Starts::Float(0.0)),
            ("lift.g", Starts::Float(0.0)),
            ("lift.b", Starts::Float(0.0)),
            ("gamma.r", Starts::Float(1.0)),
            ("gamma.g", Starts::Float(1.0)),
            ("gamma.b", Starts::Float(1.0)),
            ("gain.r", Starts::Float(1.0)),
            ("gain.g", Starts::Float(1.0)),
            ("gain.b", Starts::Float(1.0)),
            ("look", Starts::Nothing),
            ("vignette", Starts::Float(0.0)),
            ("vignette_softness", Starts::Float(0.6)),
            ("grain", Starts::Float(0.0)),
        ],
    },
    WorldEffect {
        command: "scene.create-upscaling",
        label: "Create or Select Upscaling",
        name: "Upscaling",
        component: "Upscaling",
        description: "Creates the world's upscaling, which draws the scene smaller than the picture \
                      and rebuilds the picture from several frames, for a faster frame, or selects \
                      the existing one. `scale` is how much of each side is drawn, from 0.5 to 1; \
                      1 is no upscaling. `sharpness` sharpens the rebuilt picture, from 0 to 1. \
                      Interfaces, outlines and text stay at the size of the picture. Viewport, Play \
                      and packaged games draw with it, and a packaged game's player may set both.",
        fields: &[
            ("enabled", Starts::Bool(true)),
            ("scale", Starts::Float(0.67)),
            ("sharpness", Starts::Float(0.3)),
        ],
    },
];

/// Register the creation command of every effect.
pub fn register(registry: &mut Registry) -> Result<()> {
    for effect in &WORLD_EFFECTS {
        registry.register(create(effect))?;
    }
    Ok(())
}

fn create(effect: &'static WorldEffect) -> Command {
    let metadata = Metadata::new(
        effect.command,
        effect.label,
        "Scene",
        effect.description,
        EffectClass::ReversibleMutation,
    );
    Command::new(metadata, |context, _| {
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let node = if let Some(node) = the_one_with(document, effect.component) {
            node
        } else {
            document.with_transaction(&format!("Create {}", effect.name), actor, |document| {
                let node = document.create_node(None)?;
                document.set_name(node, effect.name)?;
                let fields: Vec<(&str, Value)> = effect
                    .fields
                    .iter()
                    .map(|(name, starts)| (*name, (*starts).into()))
                    .collect();
                add_fields(document, node, effect.component, &fields)?;
                Ok(node)
            })?
        };
        Ok(select_created(
            context,
            node,
            &format!("{} selected", effect.name),
        ))
    })
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};

    use super::*;
    use crate::editor::Editor;
    use crate::engine_fields::ENGINE_FIELDS;

    #[test]
    fn a_world_has_one_of_each_effect_which_undo_takes_away() {
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        for effect in &WORLD_EFFECTS {
            let mut editor = Editor::default();
            editor.open_document("worlds/effects.cyworld").unwrap();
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
            let found = |editor: &Editor| {
                let id = editor.workspace.active().unwrap();
                the_one_with(editor.documents.get(id).unwrap(), effect.component)
            };
            for _ in 0..2 {
                run(&mut editor, effect.command);
                let id = editor.workspace.active().unwrap();
                let document = editor.documents.get(id).unwrap();
                assert_eq!(document.content().node_count(), 1, "{}", effect.command);
                assert_eq!(editor.selection.get().nodes().next(), found(&editor));
            }
            run(&mut editor, "edit.undo");
            assert_eq!(found(&editor), None);
            run(&mut editor, "edit.redo");
            assert!(found(&editor).is_some());
        }
    }

    #[test]
    fn every_number_of_an_effect_has_a_range_that_holds_what_it_starts_at() {
        for effect in &WORLD_EFFECTS {
            for (field, starts) in effect.fields {
                let Starts::Float(value) = starts else {
                    continue;
                };
                let known = ENGINE_FIELDS
                    .iter()
                    .find(|known| known.component == effect.component && known.field == *field)
                    .unwrap_or_else(|| panic!("{}.{field} has no range", effect.component));
                assert!((known.minimum..=known.maximum).contains(value));
            }
        }
    }
}
