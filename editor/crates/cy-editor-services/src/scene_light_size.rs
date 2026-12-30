// SPDX-License-Identifier: MIT
//! How wide a sun, a point or a spot light itself is: what its shadow is thrown by, and how soft
//! the edge of that shadow is.
//!
//! The engine throws no shadow from a point light that has no size. Every point light made before
//! there were such shadows has none, so this gives one, in the field the Inspector then shows.

use cy_editor_commands::{
    Arguments, Command, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;

use crate::builtin::parse_node;
use crate::lighting::LIGHT;
use crate::scene_actors::{active, give_fields};

const SIZE: &str = "source_width";
const ACTION: &str = "set a light's size";

/// The size the menus give a new lamp, metres across: a lantern's flame, or a large bulb.
pub const NEW_LAMP: f32 = 0.1;

/// The size the menus give a new sun, degrees across the sky: the real one's.
pub const NEW_SUN: f32 = 0.5;

/// What the menus ask of `scene.create-light`. The command itself gives a sun or a lamp no size
/// unless asked, so that a script which adds one makes the world it always made.
#[must_use]
pub fn from_menu(kind: &str) -> Arguments {
    let arguments = Arguments::new().with("kind", Value::Text(kind.into()));
    match kind {
        "directional" => arguments.with("size", Value::Float(NEW_SUN)),
        "point" => arguments.with("size", Value::Float(NEW_LAMP)),
        _ => arguments,
    }
}

/// The size of one light that throws its shadow by it.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct LightSize {
    /// What it is; zero where the light has none.
    pub size: f32,
    /// The largest it may be.
    pub maximum: f32,
    /// What it is measured in, as the Inspector writes it after the number.
    pub unit: &'static str,
}

/// The size of `node`, or `None` for what is not a light or is an area light, whose size is its
/// shape.
#[must_use]
pub fn size_of(document: &Document, node: NodeId) -> Option<LightSize> {
    let light = document.schema().type_named(LIGHT)?;
    if !document.content().has_component(node, light.id) {
        return None;
    }
    let value = |name: &str| {
        let field = light.field_named(name)?;
        document.content().field(node, light.id, field.id)
    };
    let (maximum, unit) = match value("kind")?.as_int()? {
        0 => (20.0, "\u{b0}"),
        1 | 2 => (10.0, " m"),
        _ => return None,
    };
    Some(LightSize {
        size: value(SIZE).and_then(Value::as_float).unwrap_or(0.0),
        maximum,
        unit,
    })
}

/// Register `scene.set-light-size`.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(set_size())
}

fn set_size() -> Command {
    let metadata = Metadata::new(
        "scene.set-light-size",
        "Set Light Size",
        "Scene",
        "Sets how wide a light itself is: a sun in degrees across the sky, a point or a spot light \
         in metres. The edge of its shadow is sharp where the shadow begins and softer farther off, \
         the more so the wider the light. A point light with a size and `casts_shadow` throws \
         shadows all round it; one without a size shines through everything. A sun or a spot \
         without one has the same narrow edge everywhere. One undoable transaction.",
        EffectClass::ReversibleMutation,
    )
    .with(ParameterSpec::required(
        "entity",
        ValueKind::Text,
        "Stable identity of the light's node.",
    ))
    .with(ParameterSpec::required(
        "size",
        ValueKind::Float,
        "Metres across, from 0 to 10: 0.1 is a lantern. For a sun, degrees from 0 to 20: 0.5 is \
         the real one.",
    ));
    Command::new(metadata, |context, arguments| {
        let node = parse_node(arguments.text("entity").unwrap_or_default())?
            .ok_or_else(|| Problem::new(ACTION, "no light was named"))?;
        let size = arguments
            .get("size")
            .and_then(Value::as_float)
            .unwrap_or(f32::NAN);
        let id = active(context)?;
        let actor = context.actor();
        let document = context
            .document_mut(id)
            .ok_or_else(|| Problem::not_found("the world"))?;
        let unit = document.with_transaction("Set Light Size", actor, |document| {
            give(document, node, size)
        })?;
        Ok(Outcome::new(format!(
            "Set the light's size to {size}{unit}"
        )))
    })
}

/// Give the light `node` a size, inside the caller's transaction, and say what it is measured in.
pub(crate) fn give(document: &mut Document, node: NodeId, size: f32) -> Result<&'static str> {
    let known = size_of(document, node).ok_or_else(|| {
        Problem::new(ACTION, "it is not a sun, a point or a spot light").with_remedy(
            "name one of those; an area light's size is its source_width and source_height",
        )
    })?;
    if !(0.0..=known.maximum).contains(&size) {
        return Err(
            Problem::new(ACTION, format!("{size} is not a size")).with_remedy(format!(
                "give one from 0 to {}{}",
                known.maximum, known.unit
            )),
        );
    }
    write(document, node, size)?;
    Ok(known.unit)
}

fn write(document: &mut Document, node: NodeId, size: f32) -> Result<()> {
    let held = document.schema().type_named(LIGHT).and_then(|light| {
        let field = light.field_named(SIZE)?.id;
        document
            .content()
            .field(node, light.id, field)
            .map(|_| (light.id, field))
    });
    match held {
        Some((light, field)) => document.set_field(node, light, field, Value::Float(size)),
        None => give_fields(document, node, LIGHT, &[(SIZE, Value::Float(size))]),
    }
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::Scope;

    use super::*;
    use crate::editor::Editor;

    fn sized(node: &str, size: f32) -> Arguments {
        Arguments::new()
            .with("entity", Value::Text(node.into()))
            .with("size", Value::Float(size))
    }

    #[test]
    fn a_suns_size_is_an_angle_and_an_area_lights_is_its_shape() {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let id = editor.open_document("worlds/sun.cyworld").unwrap();
        let mut create = |arguments: Arguments| {
            editor
                .invoke(
                    &registry,
                    "scene.create-light",
                    &Scope::unrestricted(),
                    &arguments,
                )
                .unwrap();
            let node = editor.selection.get().nodes().next().unwrap();
            size_of(editor.documents.get(id).unwrap(), node)
        };
        let sun = create(from_menu("directional")).unwrap();
        assert_eq!(Value::Float(sun.size), Value::Float(NEW_SUN));
        assert_eq!(sun.unit, "\u{b0}");
        let lamp = create(from_menu("point")).unwrap();
        assert_eq!(Value::Float(lamp.size), Value::Float(NEW_LAMP));
        assert!(sun.maximum > lamp.maximum);
        assert_eq!(create(from_menu("rect")), None);
        // A script that adds one and says no size makes the world it always made.
        for kind in ["directional", "point", "spot"] {
            let bare = Arguments::new().with("kind", Value::Text(kind.into()));
            let light = create(bare).unwrap();
            assert_eq!(Value::Float(light.size), Value::Float(0.0), "{kind}");
        }
    }

    #[test]
    fn a_light_without_a_size_is_given_one_and_undo_takes_it_away() {
        let mut editor = Editor::default();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let id = editor.open_document("worlds/old.cyworld").unwrap();
        // A lamp as worlds have it that were made before lamps threw shadows.
        let node = editor
            .documents
            .get_mut(id)
            .unwrap()
            .with_transaction(
                "Old lamp",
                cy_editor_core::Actor::human("test"),
                |document| {
                    let node = document.create_node(None)?;
                    crate::scene_actors::add_fields(
                        document,
                        node,
                        LIGHT,
                        &[
                            ("kind", Value::Int(1)),
                            ("casts_shadow", Value::Bool(true)),
                            ("intensity", Value::Float(12.0)),
                        ],
                    )?;
                    Ok(node)
                },
            )
            .unwrap();
        let size = |editor: &Editor| {
            Value::Float(
                size_of(editor.documents.get(id).unwrap(), node)
                    .unwrap()
                    .size,
            )
        };
        let run = |editor: &mut Editor, command: &str, arguments: Arguments| {
            editor.invoke(&registry, command, &Scope::unrestricted(), &arguments)
        };
        assert_eq!(size(&editor), Value::Float(0.0));
        for width in [0.2, 0.4] {
            run(
                &mut editor,
                "scene.set-light-size",
                sized(&node.to_string(), width),
            )
            .unwrap();
            assert_eq!(size(&editor), Value::Float(width));
        }
        run(&mut editor, "edit.undo", Arguments::new()).unwrap();
        assert_eq!(size(&editor), Value::Float(0.2));
        run(&mut editor, "edit.undo", Arguments::new()).unwrap();
        assert_eq!(size(&editor), Value::Float(0.0));
        for bad in [-1.0, 11.0, f32::NAN] {
            let refused = run(
                &mut editor,
                "scene.set-light-size",
                sized(&node.to_string(), bad),
            );
            assert!(refused.is_err(), "{bad}");
        }
    }
}
