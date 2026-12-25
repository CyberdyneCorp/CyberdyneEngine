// SPDX-License-Identifier: MIT
//! The commands that give a project input actions of its own, which the Input Actions panel, scripts
//! and MCP share.
//!
//! Every edit reads [`MAP`] and its identity manifest, makes one change to them as an [`InputMap`],
//! and saves both as one undoable transaction. The engine reads them when a game starts, so an edit
//! counts from the next Play.
//!
//! An action is named as a behaviour names it, and a binding by its place among that action's, which
//! `input.map.read` lists.

use cy_editor_commands::{
    Arguments, Command, CommandContext, EffectClass, Metadata, Outcome, ParameterSpec, ProjectHost,
    Registry,
};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::{Value, ValueKind};

use crate::authoring::within_scope;
use crate::input_map::{Binding, InputMap, MAP, manifest_path};

const CATEGORY: &str = "Input";

/// Register every input command.
pub fn register(registry: &mut Registry) -> Result<()> {
    for command in [
        map_read(),
        map_create(),
        map_remove(),
        action_add(),
        action_rename(),
        action_remove(),
        binding_add(),
        binding_set(),
        binding_remove(),
    ] {
        registry.register(command)?;
    }
    Ok(())
}

fn host(context: &mut dyn CommandContext) -> Result<&mut dyn ProjectHost> {
    context
        .project()
        .ok_or_else(|| Problem::new("author input actions", "no project is open"))
}

fn text<'a>(arguments: &'a Arguments, name: &str) -> &'a str {
    arguments.text(name).unwrap_or_default().trim()
}

fn index(arguments: &Arguments, name: &str) -> Result<usize> {
    arguments
        .get(name)
        .and_then(Value::as_int)
        .and_then(|value| usize::try_from(value).ok())
        .ok_or_else(|| {
            Problem::new(
                "address an input binding",
                format!("`{name}` is a whole number, counted from 0"),
            )
        })
}

/// Refuse, with what to do, when the project has no actions of its own.
fn require_map(host: &dyn ProjectHost) -> Result<()> {
    if host.source_exists(MAP) {
        return Ok(());
    }
    Err(Problem::new(
        "read the project's input actions",
        "it has none of its own and uses the engine's",
    )
    .with_remedy("give it its own with input.map.create"))
}

fn read_map(host: &dyn ProjectHost) -> Result<InputMap> {
    require_map(host)?;
    let map = host.read_source(MAP)?;
    let manifest = host.read_source(&manifest_path(&map)?)?;
    InputMap::decode(&map, &manifest)
}

fn save(host: &mut dyn ProjectHost, map: &InputMap) -> Result<()> {
    let files = map.encode();
    host.input_files_save(&[
        (MAP.to_owned(), Some(files.map)),
        (files.manifest_path, Some(files.manifest)),
    ])
}

/// Read, change and save the map as one undoable transaction.
fn edit(
    context: &mut dyn CommandContext,
    summary: String,
    change: impl FnOnce(&mut InputMap) -> Result<()>,
) -> Result<Outcome> {
    within_scope(context, MAP)?;
    let host = host(context)?;
    let mut map = read_map(host)?;
    change(&mut map)?;
    save(host, &map)?;
    Ok(described(summary, &map))
}

fn binding_text(context: &str, binding: &Binding) -> String {
    let controls: Vec<&str> = binding
        .components
        .iter()
        .map(|component| component.control.as_str())
        .collect();
    format!("{} {} in {context}", binding.kind, controls.join(" "))
}

/// Every action with its bindings, and what a person should look at.
fn described(summary: String, map: &InputMap) -> Outcome {
    let mut outcome = Outcome::new(summary);
    for action in &map.actions {
        outcome = outcome.with(
            format!("action.{}", action.name),
            Value::Text(action.kind.clone()),
        );
        for (index, (context, binding)) in map.bindings_of(&action.name).enumerate() {
            outcome = outcome.with(
                format!("action.{}.binding.{index}", action.name),
                Value::Text(binding_text(&context.name, binding)),
            );
        }
    }
    for (index, conflict) in map.conflicts().into_iter().enumerate() {
        outcome = outcome.with(format!("conflict.{index}"), Value::Text(conflict.why));
    }
    outcome
}

fn mutation(id: &'static str, label: &'static str, description: &'static str) -> Metadata {
    Metadata::new(
        id,
        label,
        CATEGORY,
        description,
        EffectClass::ReversibleMutation,
    )
}

fn action() -> ParameterSpec {
    ParameterSpec::required(
        "action",
        ValueKind::Text,
        "The action's name, as a behaviour asks for it.",
    )
}

fn binding() -> ParameterSpec {
    ParameterSpec::required(
        "binding",
        ValueKind::Int,
        "Which of the action's bindings, counted from 0 as input.map.read lists them.",
    )
}

fn map_read() -> Command {
    Command::new(
        Metadata::new(
            "input.map.read",
            "Read Input Actions",
            CATEGORY,
            "Returns the project's own input actions: each one's type and bindings, the controls two \
             actions share, and the file's text. A project without its own uses the engine's.",
            EffectClass::Read,
        ),
        |context, _| {
            let host = host(context)?;
            if !host.source_exists(MAP) {
                let engines = InputMap::starting();
                return Ok(described(
                    "The project has no input actions of its own; these are the engine's".into(),
                    &engines,
                )
                .with("own", Value::Bool(false)));
            }
            let map = read_map(host)?;
            Ok(
                described(format!("{} input action(s)", map.actions.len()), &map)
                    .with("own", Value::Bool(true))
                    .with("source", Value::Text(map.encode().map)),
            )
        },
    )
}

fn map_create() -> Command {
    Command::new(
        mutation(
            "input.map.create",
            "Create Input Actions",
            "Gives the project input actions of its own, starting from the engine's, as one undoable \
             transaction. Refused when it has them.",
        ),
        |context, _| {
            within_scope(context, MAP)?;
            let host = host(context)?;
            let map = InputMap::starting();
            for path in [MAP.to_owned(), map.encode().manifest_path] {
                if host.source_exists(&path) {
                    return Err(Problem::new(
                        "create the project's input actions",
                        format!("{path} already exists"),
                    )
                    .with_remedy("edit the actions there are, or move that file away"));
                }
            }
            save(host, &map)?;
            Ok(described(format!("Created {MAP}"), &map))
        },
    )
}

fn map_remove() -> Command {
    Command::new(
        mutation(
            "input.map.remove",
            "Remove Input Actions",
            "Takes the project's own input actions away, so that it uses the engine's again, as one \
             undoable transaction.",
        ),
        |context, _| {
            within_scope(context, MAP)?;
            let host = host(context)?;
            require_map(host)?;
            let mut files = vec![(MAP.to_owned(), None)];
            // A map that cannot be read can still be taken away.
            if let Ok(manifest) = manifest_path(&host.read_source(MAP)?) {
                files.push((manifest, None));
            }
            host.input_files_save(&files)?;
            Ok(Outcome::new("The project uses the engine's input actions"))
        },
    )
}

fn action_add() -> Command {
    Command::new(
        mutation(
            "input.action.add",
            "Add Input Action",
            "Declares an input action with nothing bound to it, as one undoable transaction.",
        )
        .with(action())
        .with(ParameterSpec::optional(
            "type",
            ValueKind::Text,
            "Digital for a button, Scalar for one axis, Axis2 for two.",
            Value::Text("Digital".into()),
        )),
        |context, arguments| {
            let name = text(arguments, "action");
            let kind = match text(arguments, "type") {
                "" => "Digital",
                kind => kind,
            };
            edit(context, format!("Added the action {name}"), |map| {
                map.add_action(name, kind)
            })
        },
    )
}

fn action_rename() -> Command {
    Command::new(
        mutation(
            "input.action.rename",
            "Rename Input Action",
            "Renames an input action and keeps its bindings, a player's saved ones among them, as one \
             undoable transaction. A behaviour that asks for the old name is not changed.",
        )
        .with(action())
        .with(ParameterSpec::required(
            "name",
            ValueKind::Text,
            "The new name, as behaviours will ask for it.",
        )),
        |context, arguments| {
            let from = text(arguments, "action");
            let to = text(arguments, "name");
            let summary = format!(
                "Renamed {from} to {to}; a behaviour that asks for \"{from}\" has to ask for \"{to}\""
            );
            edit(context, summary, |map| map.rename_action(from, to))
        },
    )
}

fn action_remove() -> Command {
    Command::new(
        mutation(
            "input.action.remove",
            "Remove Input Action",
            "Removes an input action and everything bound to it, as one undoable transaction.",
        )
        .with(action()),
        |context, arguments| {
            let name = text(arguments, "action");
            edit(context, format!("Removed the action {name}"), |map| {
                map.remove_action(name)
            })
        },
    )
}

fn binding_add() -> Command {
    Command::new(
        mutation(
            "input.binding.add",
            "Bind Input Action",
            "Binds controls to an input action, as one undoable transaction. A Digital action takes \
             one key or button; a Scalar takes one axis, trigger or wheel, or two keys (less, more); \
             an Axis2 takes four keys (left, right, down, up), a stick's two axes, or mouse/moveX and \
             mouse/moveY.",
        )
        .with(action())
        .with(ParameterSpec::required(
            "controls",
            ValueKind::Text,
            "The engine's control names with spaces between, e.g. keyboard/space or \
             gamepad/leftStickX gamepad/leftStickY.",
        ))
        .with(ParameterSpec::optional(
            "context",
            ValueKind::Text,
            "The context to bind it in; the first, which a game starts with, when omitted.",
            Value::Text(String::new()),
        )),
        |context, arguments| {
            let name = text(arguments, "action");
            let controls: Vec<&str> = text(arguments, "controls").split_whitespace().collect();
            let within = Some(text(arguments, "context")).filter(|name| !name.is_empty());
            let summary = format!("Bound {} to {name}", controls.join(" "));
            edit(context, summary, |map| map.bind(name, &controls, within))
        },
    )
}

fn binding_set() -> Command {
    Command::new(
        mutation(
            "input.binding.set",
            "Change Input Binding",
            "Makes one control of a binding another, as one undoable transaction.",
        )
        .with(action())
        .with(binding())
        .with(ParameterSpec::optional(
            "part",
            ValueKind::Int,
            "Which of the binding's controls, counted from 0.",
            Value::Int(0),
        ))
        .with(ParameterSpec::required(
            "control",
            ValueKind::Text,
            "The engine's name for the new control, e.g. keyboard/f1.",
        )),
        |context, arguments| {
            let name = text(arguments, "action");
            let control = text(arguments, "control");
            let at = index(arguments, "binding")?;
            let part = arguments
                .get("part")
                .map_or(Ok(0), |_| index(arguments, "part"))?;
            edit(context, format!("Bound {control} to {name}"), |map| {
                map.rebind(name, at, part, control)
            })
        },
    )
}

fn binding_remove() -> Command {
    Command::new(
        mutation(
            "input.binding.remove",
            "Remove Input Binding",
            "Removes one binding of an input action, as one undoable transaction.",
        )
        .with(action())
        .with(binding()),
        |context, arguments| {
            let name = text(arguments, "action");
            let at = index(arguments, "binding")?;
            edit(context, format!("Removed a binding of {name}"), |map| {
                map.unbind(name, at)
            })
        },
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::editor::Editor;
    use crate::project::ProjectService;
    use cy_editor_commands::Scope;

    const MANIFEST: &str = "game/input/actions.cyinput-ids";

    struct Desk {
        editor: Editor,
        registry: Registry,
        root: std::path::PathBuf,
    }

    impl Desk {
        fn new(name: &str) -> Self {
            let root = std::env::temp_dir().join(format!("cy-input-{name}-{}", std::process::id()));
            let _ = std::fs::remove_dir_all(&root);
            std::fs::create_dir_all(&root).unwrap();
            let mut editor = Editor::default().with_project(ProjectService::new(&root));
            editor.open_document("worlds/city.cyworld").unwrap();
            let mut registry = Registry::new();
            crate::builtin::register(&mut registry).unwrap();
            Self {
                editor,
                registry,
                root,
            }
        }

        fn run(&mut self, command: &str, arguments: &[(&str, &str)]) -> Result<Outcome> {
            let mut given = Arguments::new();
            for (name, value) in arguments {
                let value = match value.parse::<i64>() {
                    Ok(whole) => Value::Int(whole),
                    Err(_) => Value::Text((*value).to_owned()),
                };
                given = given.with(*name, value);
            }
            self.editor
                .invoke(&self.registry, command, &Scope::unrestricted(), &given)
        }

        fn files(&self) -> [Option<String>; 2] {
            [MAP, MANIFEST].map(|path| self.editor.project.read_source(path).ok())
        }
    }

    impl Drop for Desk {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.root);
        }
    }

    #[test]
    fn every_edit_is_one_step_of_undo_over_both_files() {
        let mut desk = Desk::new("undo");
        let mut states = vec![desk.files()];
        assert_eq!(states[0], [None, None]);
        let edits: [(&str, &[(&str, &str)]); 8] = [
            ("input.map.create", &[]),
            ("input.action.add", &[("action", "dash")]),
            (
                "input.binding.add",
                &[("action", "dash"), ("controls", "keyboard/f1")],
            ),
            (
                "input.binding.set",
                &[
                    ("action", "dash"),
                    ("binding", "0"),
                    ("control", "keyboard/1"),
                ],
            ),
            (
                "input.action.rename",
                &[("action", "dash"), ("name", "sprint2")],
            ),
            (
                "input.binding.remove",
                &[("action", "sprint2"), ("binding", "0")],
            ),
            ("input.action.remove", &[("action", "sprint2")]),
            ("input.map.remove", &[]),
        ];
        for (command, arguments) in edits {
            desk.run(command, arguments).unwrap();
            states.push(desk.files());
        }
        assert_eq!(states[8], [None, None]);
        for state in states.iter().rev().skip(1) {
            desk.run("edit.undo", &[]).unwrap();
            assert_eq!(desk.files(), *state);
        }
        for state in &states[1..] {
            desk.run("edit.redo", &[]).unwrap();
            assert_eq!(desk.files(), *state);
        }
    }

    #[test]
    fn a_refused_edit_leaves_both_files_and_the_history_alone() {
        let mut desk = Desk::new("refused");
        let refused = desk.run("input.action.add", &[("action", "dash")]);
        assert!(
            refused.unwrap_err().because.contains("engine's"),
            "no map yet"
        );
        desk.run("input.map.create", &[]).unwrap();
        let before = desk.files();
        for (command, arguments) in [
            ("input.map.create", vec![]),
            ("input.action.add", vec![("action", "jump")]),
            (
                "input.action.add",
                vec![("action", "aim"), ("type", "Pose")],
            ),
            (
                "input.binding.add",
                vec![("action", "jump"), ("controls", "keyboard/escape")],
            ),
            (
                "input.binding.set",
                vec![
                    ("action", "jump"),
                    ("binding", "9"),
                    ("control", "keyboard/q"),
                ],
            ),
        ] {
            assert!(desk.run(command, &arguments).is_err(), "{command}");
            assert_eq!(desk.files(), before);
        }
        desk.run("edit.undo", &[]).unwrap();
        assert_eq!(desk.files(), [None, None]);
    }

    #[test]
    fn a_map_with_a_bad_line_is_refused_by_it_and_can_be_taken_away() {
        let mut desk = Desk::new("bad");
        desk.run("input.map.create", &[]).unwrap();
        let bad = desk.files()[0].clone().unwrap() + "  control keyboard/hyper\n";
        desk.editor.project.put_source(MAP, Some(&bad)).unwrap();
        let line = bad.lines().count();
        let refused = desk.run("input.map.read", &[]).unwrap_err().because;
        assert!(refused.contains(&format!("{MAP}:{line}")), "{refused}");
        desk.run("input.map.remove", &[]).unwrap();
        assert_eq!(desk.files(), [None, None]);
    }

    #[test]
    fn reading_lists_the_engines_actions_or_the_projects_and_what_they_share() {
        let mut desk = Desk::new("read");
        let read = desk.run("input.map.read", &[]).unwrap();
        assert_eq!(read.values.get("own"), Some(&Value::Bool(false)));
        desk.run("input.map.create", &[]).unwrap();
        desk.run(
            "input.binding.add",
            &[("action", "jump"), ("controls", "keyboard/e")],
        )
        .unwrap();
        let read = desk.run("input.map.read", &[]).unwrap();
        assert_eq!(read.values.get("own"), Some(&Value::Bool(true)));
        let said = format!("{read:?}");
        assert!(said.contains("Simple keyboard/e in gameplay"), "{said}");
        assert!(said.contains("E is bound to interact and jump."), "{said}");
    }
}
