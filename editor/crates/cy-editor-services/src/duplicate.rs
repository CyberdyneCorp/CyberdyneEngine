// SPDX-License-Identifier: MIT
//! `scene.duplicate-entity`: copies of an entity and everything below it, one beside it or a whole grid.

use cy_editor_commands::{Command, EffectClass, Metadata, Outcome, ParameterSpec, Registry};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_documents::Document;
use cy_editor_documents::operation::Operation;
use cy_editor_documents::selection::Selection;
use cy_editor_viewport::gizmo::TransformBinding;

use crate::builtin::{active, parse_node};

/// The most entities one use makes, those below each copy included.
const MOST: usize = 4096;

/// Register the command.
///
/// # Errors
///
/// When the registry holds one of the name already.
pub fn register(registry: &mut Registry) -> Result<()> {
    registry.register(duplicate())
}

fn duplicate() -> Command {
    Command::new(
        Metadata::new(
            "scene.duplicate-entity",
            "Duplicate Entity",
            "Scene",
            "Copies an entity with its components and everything below it, and selects the copies. \
             One copy beside it, or a grid of `columns` by `rows` that has the entity in its first \
             corner. The copies are named after it and numbered. One undoable transaction.",
            EffectClass::ReversibleMutation,
        )
        .with(ParameterSpec::optional(
            "entity",
            ValueKind::Text,
            "The entity to copy; the selected one when omitted.",
            Value::Text(String::new()),
        ))
        .with(ParameterSpec::optional(
            "columns",
            ValueKind::Int,
            "How many stand along x, the entity itself included.",
            Value::Int(2),
        ))
        .with(ParameterSpec::optional(
            "rows",
            ValueKind::Int,
            "How many stand along z, the entity itself included.",
            Value::Int(1),
        ))
        .with(ParameterSpec::optional(
            "step",
            ValueKind::Vec3,
            "Metres from one column to the next (x) and from one row to the next (z); y is added \
             for each of either.",
            Value::Vec3([1.0, 0.0, 1.0]),
        ))
        .bound_to("Ctrl+D"),
        |context, arguments| {
            let id = active(context)?;
            let actor = context.actor();
            let named = parse_node(arguments.text("entity").unwrap_or_default())?;
            let source = named
                .or_else(|| context.selection().nodes().next())
                .ok_or_else(|| {
                    Problem::new("duplicate an entity", "none was named and none is selected")
                        .with_remedy("select one first")
                })?;
            let side = |name: &str, otherwise: i64| match arguments.get(name) {
                Some(Value::Int(value)) => *value,
                _ => otherwise,
            };
            let step = match arguments.get("step") {
                Some(Value::Vec3(lanes)) => *lanes,
                _ => [1.0, 0.0, 1.0],
            };
            let document = context
                .document_mut(id)
                .ok_or_else(|| Problem::not_found("the active document"))?;
            let offsets = offsets(document, source, side("columns", 2), side("rows", 1), step)?;
            let copies = document.with_transaction("Duplicate", actor, |document| {
                offsets
                    .iter()
                    .enumerate()
                    .map(|(index, offset)| copy_at(document, source, index + 2, *offset))
                    .collect::<Result<Vec<_>>>()
            })?;
            let mut selection = Selection::new();
            for copy in &copies {
                selection.add_node(*copy);
            }
            context.set_selection(selection);
            let first = copies.first().map(ToString::to_string).unwrap_or_default();
            Ok(Outcome::new(format!("Made {} copies", copies.len()))
                .with("entity", Value::Text(first)))
        },
    )
}

/// Where each copy stands from the entity: row by row, the entity's own place left out.
fn offsets(
    document: &Document,
    source: NodeId,
    columns: i64,
    rows: i64,
    step: [f32; 3],
) -> Result<Vec<[f32; 3]>> {
    let refuse = |why: String| Problem::new("duplicate an entity", why);
    let below = count_below(document, source)?;
    let most = i64::try_from(MOST).unwrap_or(i64::MAX);
    if !(1..=most).contains(&columns) || !(1..=most).contains(&rows) || columns * rows < 2 {
        return Err(refuse(format!(
            "{columns} columns by {rows} rows is no grid of copies"
        ))
        .with_remedy("ask for at least one row and two columns, or the other way round"));
    }
    if usize::try_from(columns * rows).unwrap_or(usize::MAX) > MOST / below {
        return Err(refuse(format!(
            "{columns} by {rows} copies of {below} entities are more than the {MOST} one use makes"
        ))
        .with_remedy("make them in parts"));
    }
    // The grid was held to MOST above, so a cell's number always fits.
    let cells = |count: i64| f32::from(u16::try_from(count).unwrap_or(u16::MAX));
    let at = |column: i64, row: i64| {
        [
            cells(column) * step[0],
            cells(column + row) * step[1],
            cells(row) * step[2],
        ]
    };
    Ok((0..rows)
        .flat_map(|row| (0..columns).map(move |column| (column, row)))
        .skip(1)
        .map(|(column, row)| at(column, row))
        .collect())
}

/// How many entities `node` is with everything below it. Refuses an instance of a prefab, whose
/// parts are the prefab's.
fn count_below(document: &Document, node: NodeId) -> Result<usize> {
    let state = document
        .content()
        .node(node)
        .ok_or_else(|| Problem::not_found("that entity"))?;
    if state.prefab.is_some() {
        return Err(Problem::new(
            "duplicate an entity",
            "it is, or has below it, an instance of a prefab",
        )
        .with_remedy("instantiate the prefab again instead"));
    }
    state
        .children
        .iter()
        .try_fold(1, |sum, child| Ok(sum + count_below(document, *child)?))
}

fn copy_at(
    document: &mut Document,
    source: NodeId,
    number: usize,
    offset: [f32; 3],
) -> Result<NodeId> {
    let parent = document
        .content()
        .node(source)
        .and_then(|state| state.parent);
    let copy = copy_under(document, source, parent)?;
    let name = document
        .content()
        .node(copy)
        .map(|state| state.name.clone())
        .unwrap_or_default();
    if !name.is_empty() {
        document.set_name(copy, format!("{name} {number}"))?;
    }
    let Some(binding) = TransformBinding::of_schema(document.schema()) else {
        return Ok(copy);
    };
    let placed = document
        .content()
        .field(copy, binding.component, binding.translation)
        .cloned();
    if let Some(Value::Vec3(at)) = placed {
        let moved = [at[0] + offset[0], at[1] + offset[1], at[2] + offset[2]];
        document.set_field(
            copy,
            binding.component,
            binding.translation,
            Value::Vec3(moved),
        )?;
    }
    Ok(copy)
}

fn copy_under(document: &mut Document, source: NodeId, parent: Option<NodeId>) -> Result<NodeId> {
    let state = document
        .content()
        .node(source)
        .cloned()
        .ok_or_else(|| Problem::not_found("that entity"))?;
    let copy = document.create_node(parent)?;
    if !state.name.is_empty() {
        document.set_name(copy, state.name)?;
    }
    if !state.layer.is_empty() {
        document.record(Operation::SetLayer {
            node: copy,
            before: String::new(),
            after: state.layer,
        })?;
    }
    for (component, fields) in state.components {
        document.add_component(copy, component, fields.into_iter().collect())?;
    }
    for child in state.children {
        copy_under(document, child, Some(copy))?;
    }
    Ok(copy)
}

#[cfg(test)]
mod tests {
    use cy_editor_commands::{Arguments, Scope};

    use super::*;
    use crate::editor::Editor;

    struct Desk {
        editor: Editor,
        registry: Registry,
    }

    impl Desk {
        /// A box named Tent with an entity named Flag below it.
        fn with_a_tent() -> (Self, String) {
            let mut registry = Registry::new();
            crate::builtin::register(&mut registry).unwrap();
            let mut editor = Editor::default();
            editor.open_document("worlds/camp.cyworld").unwrap();
            let mut desk = Self { editor, registry };
            let tent = desk
                .run(
                    "scene.create-light",
                    &[
                        ("kind", Value::Text("point".into())),
                        ("at", Value::Vec3([1.0, 2.0, 3.0])),
                    ],
                )
                .unwrap();
            desk.run(
                "scene.rename-entity",
                &[
                    ("entity", Value::Text(tent.clone())),
                    ("name", Value::Text("Tent".into())),
                ],
            )
            .unwrap();
            let flag = desk
                .run(
                    "scene.create-entity",
                    &[("parent", Value::Text(tent.clone()))],
                )
                .unwrap();
            desk.run(
                "scene.rename-entity",
                &[
                    ("entity", Value::Text(flag)),
                    ("name", Value::Text("Flag".into())),
                ],
            )
            .unwrap();
            (desk, tent)
        }

        fn run(&mut self, command: &str, values: &[(&str, Value)]) -> Result<String> {
            let arguments = values.iter().fold(Arguments::new(), |all, (name, value)| {
                all.with(*name, value.clone())
            });
            let outcome =
                self.editor
                    .invoke(&self.registry, command, &Scope::unrestricted(), &arguments)?;
            Ok(match outcome.values.get("entity") {
                Some(Value::Text(entity)) => entity.clone(),
                _ => String::new(),
            })
        }

        fn document(&self) -> &Document {
            let id = self.editor.workspace.active().unwrap();
            self.editor.documents.get(id).unwrap()
        }

        /// Every root's name and place, with how many are below it.
        fn camp(&self) -> Vec<(String, [f32; 3], usize)> {
            let document = self.document();
            let binding = TransformBinding::of_schema(document.schema()).unwrap();
            document
                .content()
                .roots()
                .iter()
                .map(|root| {
                    let state = document.content().node(*root).unwrap();
                    let place =
                        document
                            .content()
                            .field(*root, binding.component, binding.translation);
                    let Some(Value::Vec3(at)) = place else {
                        panic!("{} is nowhere", state.name);
                    };
                    (state.name.clone(), *at, state.children.len())
                })
                .collect()
        }
    }

    #[test]
    fn a_grid_of_copies_is_whole_numbered_and_one_step_of_undo() {
        let (mut desk, tent) = Desk::with_a_tent();
        desk.run(
            "scene.duplicate-entity",
            &[
                ("entity", Value::Text(tent.clone())),
                ("columns", Value::Int(2)),
                ("rows", Value::Int(2)),
                ("step", Value::Vec3([4.0, 0.0, 5.0])),
            ],
        )
        .unwrap();
        assert_eq!(
            desk.camp(),
            [
                ("Tent".to_string(), [1.0, 2.0, 3.0], 1),
                ("Tent 2".to_string(), [5.0, 2.0, 3.0], 1),
                ("Tent 3".to_string(), [1.0, 2.0, 8.0], 1),
                ("Tent 4".to_string(), [5.0, 2.0, 8.0], 1),
            ]
        );
        let content = desk.document().content();
        let of = |name: &str| {
            content
                .nodes()
                .map(|node| content.node(node).unwrap())
                .find(|state| state.name == name)
                .unwrap()
                .components
                .len()
        };
        assert_eq!(of("Tent"), of("Tent 4"));
        assert_eq!(desk.editor.selection.get().nodes().count(), 3);
        desk.run("edit.undo", &[]).unwrap();
        assert_eq!(desk.camp().len(), 1);
        assert_eq!(desk.document().content().node_count(), 2);
    }

    #[test]
    fn a_grid_that_is_none_or_too_large_makes_nothing() {
        let (mut desk, tent) = Desk::with_a_tent();
        for (columns, rows) in [(1, 1), (0, 4), (64, 64), (i64::MAX, 2)] {
            let refused = desk.run(
                "scene.duplicate-entity",
                &[
                    ("entity", Value::Text(tent.clone())),
                    ("columns", Value::Int(columns)),
                    ("rows", Value::Int(rows)),
                ],
            );
            assert!(refused.is_err(), "{columns} by {rows} was made");
        }
        assert_eq!(desk.document().content().node_count(), 2);
    }
}
