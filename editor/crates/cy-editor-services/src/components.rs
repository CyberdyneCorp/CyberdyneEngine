// SPDX-License-Identifier: MIT
//! Adding, removing and setting any component the world's schema declares, by name.
//!
//! The editor could create, rename, reparent and delete entities, and attach the particular
//! components a dedicated command knows — a body, a collider, a light, a camera. What it could not
//! do was attach anything else: a `ScriptBehaviour` naming a Swift `@Behaviour`, a navigation agent,
//! a game's own component. A person could edit a field the entity already had in the inspector;
//! nobody, human or agent, could give an entity a component it did not have.
//!
//! These three commands are that, over the document's own schema and nothing else. A component is
//! named as the schema names it; a new one starts at each field's zero value; a field is set from
//! text read against the field's declared kind, so a script, the palette and an agent all say the
//! same thing. Each is one undoable transaction.

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::ids::{DocumentId, NodeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::schema::{DocumentSchema, TypeDefinition};

use crate::builtin::parse_node;

/// Register `scene.add-component`, `scene.remove-component` and `scene.set-field`.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(add_component())?;
    registry.register(remove_component())?;
    registry.register(set_field())?;
    Ok(())
}

fn entity_parameter() -> ParameterSpec {
    ParameterSpec::required(
        "entity",
        ValueKind::Text,
        "The stable identity of the entity, as scene.create-entity printed it: 32 hex digits.",
    )
}

fn component_parameter() -> ParameterSpec {
    ParameterSpec::required(
        "component",
        ValueKind::Text,
        "The component type as the world's schema names it, for example ScriptBehaviour or \
         Transform.",
    )
}

fn add_component() -> Command {
    Command::new(
        Metadata::new(
            "scene.add-component",
            "Add Component",
            "Scene",
            "Gives an entity a component the world's schema declares, with every field at its \
             zero value, in one undoable transaction. A ScriptBehaviour starts with its class \
             alone, so every export keeps its default. Refuses a component the entity already has.",
            EffectClass::ReversibleMutation,
        )
        .with(entity_parameter())
        .with(component_parameter()),
        |context, arguments| {
            let target = Target::read(context, arguments, "add a component")?;
            let document = context
                .document_mut(target.document)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            declare_engine_contract(document.schema_mut(), &target.component);
            let (component, fields) = {
                let definition = type_named(document.schema(), &target.component)?;
                let fields = definition
                    .fields
                    .iter()
                    .filter(|field| starts_with_field(&target.component, &field.name))
                    .map(|field| (field.id, zero(field.kind)))
                    .collect::<Vec<_>>();
                (definition.id, fields)
            };
            if document.content().has_component(target.node, component) {
                return Err(Problem::new(
                    format!("add {} to the entity", target.component),
                    "the entity already has it",
                )
                .with_remedy("set its fields with scene.set-field"));
            }
            let actor = context.actor();
            let label = format!("Add {}", target.component);
            context
                .document_mut(target.document)
                .ok_or_else(|| Problem::not_found("the active document"))?
                .with_transaction(label, actor, |document| {
                    document.add_component(target.node, component, fields)
                })?;
            Ok(Outcome::new(format!("Added {}", target.component)))
        },
    )
}

fn remove_component() -> Command {
    Command::new(
        Metadata::new(
            "scene.remove-component",
            "Remove Component",
            "Scene",
            "Removes a component from an entity in one undoable transaction. Undo restores it \
             with the values it had.",
            EffectClass::ReversibleMutation,
        )
        .with(entity_parameter())
        .with(component_parameter()),
        |context, arguments| {
            let target = Target::read(context, arguments, "remove a component")?;
            let actor = context.actor();
            let document = context
                .document_mut(target.document)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let component = type_named(document.schema(), &target.component)?.id;
            let label = format!("Remove {}", target.component);
            document.with_transaction(label, actor, |document| {
                document.remove_component(target.node, component)
            })?;
            Ok(Outcome::new(format!("Removed {}", target.component)))
        },
    )
}

fn set_field() -> Command {
    Command::new(
        Metadata::new(
            "scene.set-field",
            "Set Field",
            "Scene",
            "Sets one field of one of an entity's components, read from text against the field's \
             declared kind, in one undoable transaction. Numbers are decimal; vectors and \
             quaternions are their components separated by spaces or commas; booleans are true or \
             false; entities are their identity. A number the engine does not take is refused with \
             the range it takes.",
            EffectClass::ReversibleMutation,
        )
        .with(entity_parameter())
        .with(component_parameter())
        .with(ParameterSpec::required(
            "field",
            ValueKind::Text,
            "The field as the schema names it, for example class or translation.",
        ))
        .with(ParameterSpec::required(
            "value",
            ValueKind::Text,
            "The new value, as text.",
        )),
        |context, arguments| {
            let target = Target::read(context, arguments, "set a field")?;
            let field_name = arguments
                .text("field")
                .unwrap_or_default()
                .trim()
                .to_string();
            let text = arguments.text("value").unwrap_or_default().to_string();
            let actor = context.actor();
            let document = context
                .document_mut(target.document)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let (component, field, value) = {
                let definition = type_named(document.schema(), &target.component)?;
                let field = definition.field_named(&field_name).ok_or_else(|| {
                    Problem::new(
                        format!("set {}.{field_name}", target.component),
                        "the component has no such field",
                    )
                    .with_remedy(format!(
                        "name one of: {}",
                        definition
                            .fields
                            .iter()
                            .map(|field| field.name.as_str())
                            .collect::<Vec<_>>()
                            .join(", ")
                    ))
                })?;
                let value = parse_value(field.kind, &text)?;
                crate::engine_fields::check(&target.component, &field_name, &value)?;
                (definition.id, field.id, value)
            };
            let label = format!("Set {}.{field_name}", target.component);
            document.with_transaction(label, actor, |document| {
                document.set_field(target.node, component, field, value)
            })?;
            Ok(Outcome::new(format!(
                "Set {}.{field_name} to {text}",
                target.component
            )))
        },
    )
}

/// Components the engine reads BY NAME from a world's own type section rather than from its type
/// manifest, with the fields it reads. A world made from a template does not declare them until
/// something is given one, so adding one declares it — exactly as creating a camera declares
/// `Transform` in a world that lacks it.
///
/// `ScriptBehaviour.class` is the registered Swift `@Behaviour` the hosted runtime runs during
/// Play (`samples/05b-editor-window/runtime/script_runtime.cpp` reads both names).
/// A field the engine reads: its name, kind and one-sentence description.
type ContractField = (&'static str, ValueKind, &'static str);

const ENGINE_CONTRACT: [(&str, &[ContractField]); 1] = [(
    "ScriptBehaviour",
    &[(
        "class",
        ValueKind::Text,
        "The registered Swift behaviour to run during Play.",
    )],
)];

/// Whether a new component holds `field`. A contract component starts with its contract alone: a
/// field declared on `ScriptBehaviour` since is another entity's override of an export, and holding
/// it would override this one's too, with zero.
fn starts_with_field(component: &str, field: &str) -> bool {
    ENGINE_CONTRACT
        .iter()
        .find(|(known, _)| *known == component)
        .is_none_or(|(_, contract)| contract.iter().any(|(name, ..)| *name == field))
}

fn declare_engine_contract(schema: &mut DocumentSchema, name: &str) {
    if schema.type_named(name).is_some() {
        return;
    }
    let Some((_, fields)) = ENGINE_CONTRACT.iter().find(|(known, _)| *known == name) else {
        return;
    };
    let component = schema.declare_type(name, false);
    for (field, kind, description) in *fields {
        // Declaring into a type this call just declared cannot collide.
        let _ = schema.declare_field(component, *field, *kind, *description);
    }
}

/// The components `scene.add-component` would give `node`, sorted by name: every type the document's
/// schema declares that the node lacks, and each engine-contract component (`ScriptBehaviour`) the
/// schema does not declare yet — adding one declares it. Authoring-only types are the editor's own
/// bookkeeping and are not offered. This is the inspector's Add Component list.
#[must_use]
pub fn addable_components(document: &cy_editor_documents::Document, node: NodeId) -> Vec<String> {
    let schema = document.schema();
    let mut names: Vec<String> = schema
        .types()
        .filter(|definition| !definition.authoring_only)
        .filter(|definition| !document.content().has_component(node, definition.id))
        .map(|definition| definition.name.clone())
        .collect();
    names.extend(
        ENGINE_CONTRACT
            .iter()
            .map(|(name, _)| *name)
            .filter(|name| schema.type_named(name).is_none())
            .map(str::to_string),
    );
    names.sort_unstable();
    names
}

/// The document, entity and component name every command here starts from.
struct Target {
    document: DocumentId,
    node: NodeId,
    component: String,
}

impl Target {
    fn read(context: &dyn CommandContext, arguments: &Arguments, what: &str) -> Result<Self> {
        let document = context.active_document().ok_or_else(|| {
            Problem::new(what.to_string(), "no world is open").with_remedy("open a world first")
        })?;
        let node = parse_node(arguments.text("entity").unwrap_or_default())?
            .ok_or_else(|| Problem::new(what.to_string(), "no entity was named"))?;
        let component = arguments
            .text("component")
            .unwrap_or_default()
            .trim()
            .to_string();
        Ok(Self {
            document,
            node,
            component,
        })
    }
}

fn type_named<'a>(schema: &'a DocumentSchema, name: &str) -> Result<&'a TypeDefinition> {
    schema.type_named(name).ok_or_else(|| {
        let mut known: Vec<&str> = schema
            .types()
            .map(|definition| definition.name.as_str())
            .collect();
        known.sort_unstable();
        Problem::new(
            format!("find the component {name:?}"),
            "the world's schema declares no such type",
        )
        .with_remedy(format!("name one of: {}", known.join(", ")))
    })
}

/// A field's value before anybody has set it.
#[must_use]
pub fn zero(kind: ValueKind) -> Value {
    match kind {
        ValueKind::Nil => Value::Nil,
        ValueKind::Bool => Value::Bool(false),
        ValueKind::Int => Value::Int(0),
        ValueKind::Float => Value::Float(0.0),
        ValueKind::Double => Value::Double(0.0),
        ValueKind::Vec2 => Value::Vec2([0.0; 2]),
        ValueKind::Vec3 => Value::Vec3([0.0; 3]),
        ValueKind::Vec4 => Value::Vec4([0.0; 4]),
        ValueKind::Quat => Value::Quat([0.0, 0.0, 0.0, 1.0]),
        ValueKind::Text => Value::Text(String::new()),
        ValueKind::Bytes => Value::Bytes(Vec::new()),
        ValueKind::Entity => Value::Entity(0),
    }
}

/// Read `text` as a value of `kind`.
pub fn parse_value(kind: ValueKind, text: &str) -> Result<Value> {
    let refuse = |expected: &str| {
        Problem::new(
            format!("read {text:?} as {kind:?}"),
            format!("it is not {expected}"),
        )
        .with_remedy(format!("write {expected}"))
    };
    let trimmed = text.trim();
    match kind {
        ValueKind::Text => Ok(Value::Text(text.to_string())),
        ValueKind::Bool => match trimmed {
            "true" => Ok(Value::Bool(true)),
            "false" => Ok(Value::Bool(false)),
            _ => Err(refuse("true or false")),
        },
        ValueKind::Int => trimmed
            .parse()
            .map(Value::Int)
            .map_err(|_| refuse("a whole number")),
        ValueKind::Float => trimmed
            .parse()
            .map(Value::Float)
            .map_err(|_| refuse("a number")),
        ValueKind::Double => trimmed
            .parse()
            .map(Value::Double)
            .map_err(|_| refuse("a number")),
        ValueKind::Vec2 => lanes::<2>(trimmed)
            .map(Value::Vec2)
            .ok_or_else(|| refuse("two numbers")),
        ValueKind::Vec3 => lanes::<3>(trimmed)
            .map(Value::Vec3)
            .ok_or_else(|| refuse("three numbers")),
        ValueKind::Vec4 => lanes::<4>(trimmed)
            .map(Value::Vec4)
            .ok_or_else(|| refuse("four numbers")),
        ValueKind::Quat => lanes::<4>(trimmed)
            .map(Value::Quat)
            .ok_or_else(|| refuse("four numbers, x y z w")),
        ValueKind::Entity => parse_node(trimmed)?
            .map(|node| Value::Entity(crate::mirror::engine_identity(node)))
            .ok_or_else(|| refuse("an entity identity")),
        ValueKind::Nil | ValueKind::Bytes => Err(Problem::new(
            format!("set a {kind:?} field from text"),
            "this kind has no text form",
        )),
    }
}

fn lanes<const N: usize>(text: &str) -> Option<[f32; N]> {
    let parts: Vec<&str> = text
        .split(|character: char| character == ',' || character.is_whitespace())
        .filter(|part| !part.is_empty())
        .collect();
    if parts.len() != N {
        return None;
    }
    let mut out = [0.0; N];
    for (lane, part) in out.iter_mut().zip(parts) {
        *lane = part.parse().ok()?;
    }
    Some(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_kind_with_a_text_form_reads_back_what_was_written() {
        assert_eq!(
            parse_value(ValueKind::Vec3, "1, 2.5 -3").unwrap(),
            Value::Vec3([1.0, 2.5, -3.0])
        );
        assert_eq!(
            parse_value(ValueKind::Quat, "0 0 0 1").unwrap(),
            Value::Quat([0.0, 0.0, 0.0, 1.0])
        );
        assert_eq!(
            parse_value(ValueKind::Bool, "true").unwrap(),
            Value::Bool(true)
        );
        assert_eq!(parse_value(ValueKind::Int, " 42 ").unwrap(), Value::Int(42));
        assert_eq!(
            parse_value(ValueKind::Float, "0.5").unwrap(),
            Value::Float(0.5)
        );
        assert_eq!(
            parse_value(ValueKind::Text, "Player").unwrap(),
            Value::Text("Player".into())
        );
    }

    #[test]
    fn a_value_of_the_wrong_shape_is_refused_with_what_was_expected() {
        let refused = parse_value(ValueKind::Vec3, "1 2").unwrap_err();
        assert!(refused.to_string().contains("three numbers"), "{refused}");
        assert!(parse_value(ValueKind::Bool, "yes").is_err());
        assert!(parse_value(ValueKind::Bytes, "00").is_err());
    }

    #[test]
    fn a_new_component_starts_at_zero_and_a_rotation_at_identity() {
        assert_eq!(zero(ValueKind::Quat), Value::Quat([0.0, 0.0, 0.0, 1.0]));
        assert_eq!(zero(ValueKind::Text), Value::Text(String::new()));
    }

    #[test]
    fn the_three_commands_register_with_complete_metadata() {
        let mut registry = Registry::new();
        register(&mut registry).unwrap();
        for id in [
            "scene.add-component",
            "scene.remove-component",
            "scene.set-field",
        ] {
            assert!(registry.metadata(id).is_some(), "{id}");
        }
    }
}
