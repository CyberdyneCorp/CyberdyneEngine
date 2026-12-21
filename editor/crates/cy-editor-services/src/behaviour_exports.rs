// SPDX-License-Identifier: MIT
//! `script.set-export` and `script.clear-export`: a per-instance override of a Swift behaviour's
//! `@Export` property, authored on one entity's `ScriptBehaviour`.
//!
//! An override is a field of that component named as the export is (`class` names the behaviour),
//! so it saves with the world because it is part of the world, and Play applies it through the
//! engine's export path (ABI 1.22's `set_export`), which converts and range-checks it before the
//! instance sees it. The engine describes each export — its name, the kind it crosses as and its
//! range — through `script.behaviour.exports` (`src/editor_backend/include/cy/editor/
//! behaviour_service.h`); the inspector passes that description here, and this command refuses
//! what the engine would refuse, at authoring time rather than at Play.
//!
//! The field is declared on `ScriptBehaviour` the first time any entity overrides that export.
//! The other entities running the same behaviour do not get it — an entity without the field
//! keeps the behaviour's default, which is what "per instance" means. Adding the field to one
//! entity's component, or taking it away, replaces that component inside one transaction, so undo
//! restores the component exactly as it was.

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, Registry,
};
use cy_editor_core::ids::{FieldId, NodeId, TypeId};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;

use crate::builtin::parse_node;
use crate::components::parse_value;

const COMPONENT: &str = "ScriptBehaviour";

/// Register `script.set-export` and `script.clear-export`.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(set_export())?;
    registry.register(clear_export())?;
    Ok(())
}

/// The kind an export crosses the ABI as, spelled as `script.behaviour.exports` reports it, as the
/// world field kind that stores it. `CyVarType` names: every integer is `i64` (the Swift overlay
/// passes them all as one), `f32`, `f64`, `bool`, `string`.
pub fn kind_of_export(name: &str) -> Option<ValueKind> {
    match name {
        "bool" => Some(ValueKind::Bool),
        "i64" | "int" => Some(ValueKind::Int),
        "f32" | "float" => Some(ValueKind::Float),
        "f64" | "double" => Some(ValueKind::Double),
        "string" | "text" => Some(ValueKind::Text),
        _ => None,
    }
}

/// The export's declared range, when it has one: `"min..max"`, both inclusive.
fn parse_range(text: &str) -> Result<Option<(f64, f64)>> {
    let text = text.trim();
    if text.is_empty() {
        return Ok(None);
    }
    let refuse = || {
        Problem::new(format!("read the range {text:?}"), "it is not min..max")
            .with_remedy("write the range as the engine reports it, for example 0..20")
    };
    let (low, high) = text.split_once("..").ok_or_else(refuse)?;
    let low: f64 = low.trim().parse().map_err(|_| refuse())?;
    let high: f64 = high.trim().parse().map_err(|_| refuse())?;
    if low > high {
        return Err(refuse());
    }
    Ok(Some((low, high)))
}

/// The number a range is checked against. The engine compares an integer the same way, widened to
/// a double (`within_range` in src/abi/src/exports.cpp), so the two refuse the same values.
#[allow(clippy::cast_precision_loss)]
fn numeric(value: &Value) -> Option<f64> {
    match value {
        Value::Int(number) => Some(*number as f64),
        Value::Float(number) => Some(f64::from(*number)),
        Value::Double(number) => Some(*number),
        _ => None,
    }
}

fn within_range(export: &str, value: &Value, range: Option<(f64, f64)>) -> Result<()> {
    let (Some((low, high)), Some(number)) = (range, numeric(value)) else {
        return Ok(());
    };
    if number.is_nan() || number < low || number > high {
        return Err(Problem::new(
            format!("override {export}"),
            format!("{number} is outside the export's range {low}..{high}"),
        )
        .with_remedy("choose a value inside the range the behaviour declares"));
    }
    Ok(())
}

fn entity_parameter() -> ParameterSpec {
    ParameterSpec::required(
        "entity",
        ValueKind::Text,
        "The stable identity of the entity whose ScriptBehaviour is overridden: 32 hex digits.",
    )
}

fn export_parameter() -> ParameterSpec {
    ParameterSpec::required(
        "export",
        ValueKind::Text,
        "The @Export property's name, as script.behaviour.exports lists it.",
    )
}

/// The entity, its document and the export every command here starts from.
struct Target {
    node: NodeId,
    export: String,
}

impl Target {
    fn read(arguments: &Arguments, what: &str) -> Result<Self> {
        let node = parse_node(arguments.text("entity").unwrap_or_default())?
            .ok_or_else(|| Problem::new(what.to_string(), "no entity was named"))?;
        let export = arguments
            .text("export")
            .unwrap_or_default()
            .trim()
            .to_string();
        if export.is_empty() || export == "class" {
            return Err(Problem::new(
                what.to_string(),
                "an export is named, and `class` names the behaviour rather than an export",
            ));
        }
        Ok(Self { node, export })
    }
}

fn active_document<'a>(
    context: &'a mut dyn CommandContext,
    what: &str,
) -> Result<&'a mut Document> {
    let document = context.active_document().ok_or_else(|| {
        Problem::new(what.to_string(), "no world is open").with_remedy("open a world first")
    })?;
    context
        .document_mut(document)
        .ok_or_else(|| Problem::not_found("the active document"))
}

/// The entity's ScriptBehaviour type, refusing an entity that has none.
fn behaviour_type(document: &Document, node: NodeId, what: &str) -> Result<TypeId> {
    let component = document
        .schema()
        .type_named(COMPONENT)
        .map(|definition| definition.id)
        .filter(|component| document.content().has_component(node, *component));
    component.ok_or_else(|| {
        Problem::new(what.to_string(), "the entity has no ScriptBehaviour")
            .with_remedy("add one with scene.add-component and name its class first")
    })
}

/// The field that stores overrides of `export`, declared with `kind` if no entity overrode it
/// before; refused when an earlier override stored it as another kind.
fn override_field(
    document: &mut Document,
    component: TypeId,
    export: &str,
    kind: ValueKind,
) -> Result<FieldId> {
    let existing = document
        .schema()
        .type_named(COMPONENT)
        .and_then(|definition| definition.field_named(export))
        .map(|field| (field.id, field.kind));
    match existing {
        Some((field, held)) if held == kind => Ok(field),
        Some((_, held)) => Err(Problem::new(
            format!("override {export}"),
            format!("the world already stores {export} as {held:?}, not {kind:?}"),
        )
        .with_remedy("clear the other overrides of it first, or change the export back")),
        None => document.schema_mut().declare_field(
            component,
            export,
            kind,
            "An override of the behaviour's exported property of this name.",
        ),
    }
}

/// The component's fields with `field` set to `value`, or removed when `value` is `None`.
fn replaced_fields(
    document: &Document,
    node: NodeId,
    component: TypeId,
    field: FieldId,
    value: Option<Value>,
) -> Vec<(FieldId, Value)> {
    let mut fields: Vec<(FieldId, Value)> = document
        .content()
        .node(node)
        .and_then(|state| state.components.get(&component))
        .map(|held| {
            held.iter()
                .filter(|(id, _)| **id != field)
                .map(|(id, value)| (*id, value.clone()))
                .collect()
        })
        .unwrap_or_default();
    if let Some(value) = value {
        fields.push((field, value));
    }
    fields
}

/// Write the component back with `fields`, in one transaction: set in place when the field is
/// already there, otherwise remove and re-add, which undo reverses exactly.
fn write_component(
    context: &mut dyn CommandContext,
    target: &Target,
    component: TypeId,
    field: FieldId,
    value: Option<Value>,
    label: String,
) -> Result<()> {
    let actor = context.actor();
    let document = active_document(context, &label)?;
    let present = document
        .content()
        .field(target.node, component, field)
        .is_some();
    let node = target.node;
    if let (true, Some(value)) = (present, value.clone()) {
        return document.with_transaction(label, actor, |document| {
            document.set_field(node, component, field, value)
        });
    }
    if !present && value.is_none() {
        return Ok(());
    }
    let fields = replaced_fields(document, node, component, field, value);
    document.with_transaction(label, actor, |document| {
        document.remove_component(node, component)?;
        document.add_component(node, component, fields)
    })
}

fn set_export() -> Command {
    Command::new(
        Metadata::new(
            "script.set-export",
            "Override Export",
            "Script",
            "Overrides one @Export property of the Swift behaviour on one entity, in one undoable \
             transaction. The value is read against the kind the engine reports for the export \
             and refused outside its range; the override saves with the world and Play applies \
             it to that entity's instance only.",
            EffectClass::ReversibleMutation,
        )
        .with(entity_parameter())
        .with(export_parameter())
        .with(ParameterSpec::required(
            "kind",
            ValueKind::Text,
            "The export's kind as script.behaviour.exports reports it: bool, i64, f32, f64 or \
             string.",
        ))
        .with(ParameterSpec::required(
            "value",
            ValueKind::Text,
            "The overriding value, as text.",
        ))
        .with(ParameterSpec::optional(
            "range",
            ValueKind::Text,
            "The export's declared range, min..max, when it has one.",
            Value::Text(String::new()),
        )),
        |context, arguments| {
            let target = Target::read(arguments, "override an export")?;
            let kind_text = arguments
                .text("kind")
                .unwrap_or_default()
                .trim()
                .to_string();
            let kind = kind_of_export(&kind_text).ok_or_else(|| {
                Problem::new(
                    format!("override {}", target.export),
                    format!("{kind_text:?} is not a kind an export has"),
                )
                .with_remedy("name bool, i64, f32, f64 or string")
            })?;
            let text = arguments.text("value").unwrap_or_default().to_string();
            let value = parse_value(kind, &text)?;
            within_range(
                &target.export,
                &value,
                parse_range(arguments.text("range").unwrap_or_default())?,
            )?;
            let document = active_document(context, "override an export")?;
            let component = behaviour_type(document, target.node, "override an export")?;
            let field = override_field(document, component, &target.export, kind)?;
            let label = format!("Override {}", target.export);
            write_component(context, &target, component, field, Some(value), label)?;
            Ok(Outcome::new(format!(
                "Overrode {} with {text}",
                target.export
            )))
        },
    )
}

fn clear_export() -> Command {
    Command::new(
        Metadata::new(
            "script.clear-export",
            "Clear Export Override",
            "Script",
            "Removes one entity's override of an @Export property, so its instance takes the \
             behaviour's default again, in one undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(entity_parameter())
        .with(export_parameter()),
        |context, arguments| {
            let target = Target::read(arguments, "clear an export override")?;
            let document = active_document(context, "clear an export override")?;
            let component = behaviour_type(document, target.node, "clear an export override")?;
            let Some(field) = document
                .schema()
                .type_named(COMPONENT)
                .and_then(|definition| definition.field_named(&target.export))
                .map(|field| field.id)
            else {
                return Ok(Outcome::new(format!(
                    "{} was not overridden",
                    target.export
                )));
            };
            let label = format!("Clear {}", target.export);
            write_component(context, &target, component, field, None, label)?;
            Ok(Outcome::new(format!("Cleared {}", target.export)))
        },
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_kind_the_engine_reports_maps_to_a_world_field_kind() {
        assert_eq!(kind_of_export("i64"), Some(ValueKind::Int));
        assert_eq!(kind_of_export("f32"), Some(ValueKind::Float));
        assert_eq!(kind_of_export("f64"), Some(ValueKind::Double));
        assert_eq!(kind_of_export("string"), Some(ValueKind::Text));
        assert_eq!(kind_of_export("bool"), Some(ValueKind::Bool));
        assert_eq!(kind_of_export("vec9"), None);
    }

    #[test]
    fn a_range_is_inclusive_and_refuses_what_lies_outside_it() {
        let range = parse_range("1..9").unwrap();
        assert!(within_range("lives", &Value::Int(1), range).is_ok());
        assert!(within_range("lives", &Value::Int(9), range).is_ok());
        let refused = within_range("lives", &Value::Int(12), range).unwrap_err();
        assert!(refused.to_string().contains("1..9"), "{refused}");
        assert!(within_range("title", &Value::Text("x".into()), range).is_ok());
        assert!(parse_range("9..1").is_err());
        assert!(parse_range("").unwrap().is_none());
    }

    #[test]
    fn the_two_commands_register_with_complete_metadata() {
        let mut registry = Registry::new();
        register(&mut registry).unwrap();
        for id in ["script.set-export", "script.clear-export"] {
            assert!(registry.metadata(id).is_some(), "{id}");
        }
    }
}
