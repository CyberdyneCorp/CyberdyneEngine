// SPDX-License-Identifier: MIT
//! The Input Actions panel: what a project's behaviours can ask for by name, and what a person
//! presses for it.
//!
//! Drawn in the specialised tools' frame, as the physics panel is. It shows the file as it is and
//! changes nothing itself: every control is one `input.*` command, so an edit here is one step of
//! undo and the same thing an agent can do. Keys are pressed ([`crate::key_bind`]); mouse and
//! gamepad controls are chosen from a list, since the editor reads no gamepad.

use cy_editor_commands::Arguments;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;
use cy_editor_services::input_map::{
    self, Action, Binding, CONTROLS, Component, InputMap, MAP, control_label, is_motion,
};
use cy_editor_services::project::ProjectService;
use cy_editor_viewport::play::PlayState;
use cy_editor_visual::colour::Semantic;

use super::specialised::{ToolDiagnostic, diagnostics_area, header};
use super::{Intent, Panels, heading, nothing_here, secondary};
use crate::key_bind::{KeyBind, Wanted};

const TITLE: &str = "Input Actions";
/// How the parity check names this panel.
pub(crate) const PANEL: &str = "the input actions panel";

/// Every registered command the panel invokes, checked at start-up.
pub(crate) const COMMANDS: &[&str] = &[
    "input.map.create",
    "input.map.remove",
    "input.action.add",
    "input.action.rename",
    "input.action.remove",
    "input.binding.add",
    "input.binding.set",
    "input.binding.remove",
];

/// An action's types, with what each is to a person.
const TYPES: [(&str, &str); 3] = [
    ("Digital", "Button"),
    ("Scalar", "One axis"),
    ("Axis2", "Two axes"),
];

/// What a two-axis action can be bound to whole.
const PAIRS: [(&str, &str); 4] = [
    ("Mouse motion", "mouse/moveX mouse/moveY"),
    (
        "Gamepad left stick",
        "gamepad/leftStickX gamepad/leftStickY",
    ),
    (
        "Gamepad right stick",
        "gamepad/rightStickX gamepad/rightStickY",
    ),
    (
        "Gamepad D-pad",
        "gamepad/dpadLeft gamepad/dpadRight gamepad/dpadDown gamepad/dpadUp",
    ),
];

/// The panel's own state: what is being typed, and the key it waits for.
pub struct InputActionsInputs {
    /// The press-a-key capture.
    pub keys: KeyBind,
    /// A new action's name.
    pub name: String,
    /// A new action's type.
    pub kind: &'static str,
    /// The action being renamed, and its new name so far.
    pub rename: Option<(String, String)>,
}

impl Default for InputActionsInputs {
    fn default() -> Self {
        Self {
            keys: KeyBind::default(),
            name: String::new(),
            kind: TYPES[0].0,
            rename: None,
        }
    }
}

pub(super) fn show(panels: &mut Panels<'_>, ui: &mut egui::Ui) {
    header(panels, ui, TITLE);
    if panels.editor.workspace.active().is_none() {
        nothing_here(
            ui,
            panels.shell,
            "No world is open.",
            "Open a world; input edits undo in its history.",
        );
        return;
    }
    let project = &panels.editor.project;
    if !project.cached_source_exists(MAP) {
        without_a_map(panels, ui);
        return;
    }
    match read(project) {
        Ok(map) => {
            finish_keys(panels);
            with_a_map(panels, ui, &map);
        }
        Err(problem) => {
            let message = format!("{}. Play and packaging refuse it too.", problem.because);
            diagnostics_area(
                ui,
                panels.shell,
                &[ToolDiagnostic {
                    role: Semantic::Error,
                    message,
                }],
            );
            ui.label(secondary(
                panels.shell,
                "Correct that line in the file, or go back to the engine's actions.",
            ));
            remove_map(panels, ui);
        }
    }
}

fn read(project: &ProjectService) -> Result<InputMap> {
    let map = project.cached_source(MAP)?;
    let path = input_map::manifest_path(&map)?;
    let manifest = project.cached_source(&path).map_err(|_| {
        Problem::new(
            "read the project's input actions",
            format!("{path} is missing"),
        )
    })?;
    InputMap::decode(&map, &manifest)
}

/// Whether the project's game leaves the cursor free from the start: what the context it begins with,
/// its first, says. A project with no file of its own plays with the engine's, which hold it.
pub(super) fn cursor_free(project: &ProjectService) -> bool {
    read(project).is_ok_and(|map| {
        map.contexts
            .first()
            .is_some_and(|context| context.cursor_free)
    })
}

fn invoke(panels: &mut Panels<'_>, command: &str, arguments: &[(&str, &str)]) {
    let arguments = arguments
        .iter()
        .fold(Arguments::new(), |given, (name, value)| {
            given.with(*name, Value::Text((*value).to_owned()))
        });
    panels
        .intents
        .push(Intent::Invoke(command.into(), arguments));
}

fn whole(index: usize) -> Value {
    Value::Int(i64::try_from(index).unwrap_or(i64::MAX))
}

/// The keys a person pressed since the last frame, as the command they were for.
fn finish_keys(panels: &mut Panels<'_>) {
    match panels.inputs.input_actions.keys.take() {
        Some((Wanted::New { action, .. }, keys)) => {
            let controls = keys.join(" ");
            let given = [("action", action.as_str()), ("controls", controls.as_str())];
            invoke(panels, "input.binding.add", &given);
        }
        Some((
            Wanted::Part {
                action,
                binding,
                part,
            },
            keys,
        )) => panels.intents.push(Intent::Invoke(
            "input.binding.set".into(),
            Arguments::new()
                .with("action", Value::Text(action))
                .with("binding", whole(binding))
                .with("part", whole(part))
                .with("control", Value::Text(keys.concat())),
        )),
        None => {}
    }
}

// --- A project without its own ----------------------------------------------------------------------

fn without_a_map(panels: &mut Panels<'_>, ui: &mut egui::Ui) {
    let engines = InputMap::starting();
    let names: Vec<&str> = engines.actions.iter().map(|a| a.name.as_str()).collect();
    nothing_here(
        ui,
        panels.shell,
        "This project uses the engine's input actions.",
        &format!(
            "They are {}. Give the project its own to add to them or change what they are bound to.",
            names.join(", ")
        ),
    );
    if ui.button("Use this project's own actions").clicked() {
        invoke(panels, "input.map.create", &[]);
    }
}

fn remove_map(panels: &mut Panels<'_>, ui: &mut egui::Ui) {
    let button = ui
        .button("Use the engine's actions")
        .on_hover_text("Removes the project's own actions. Undo brings them back.");
    if button.clicked() {
        invoke(panels, "input.map.remove", &[]);
    }
}

// --- A project with its own -------------------------------------------------------------------------

fn with_a_map(panels: &mut Panels<'_>, ui: &mut egui::Ui, map: &InputMap) {
    let mut said: Vec<ToolDiagnostic> = map
        .conflicts()
        .into_iter()
        .map(|conflict| ToolDiagnostic {
            role: Semantic::Warning,
            message: conflict.why,
        })
        .collect();
    if panels.editor.viewports.focused().play != PlayState::Editing {
        said.push(ToolDiagnostic {
            role: Semantic::Active,
            message: "The running game keeps the actions it started with until the next Play."
                .into(),
        });
    }
    diagnostics_area(ui, panels.shell, &said);
    waiting(panels, ui);
    egui::ScrollArea::vertical()
        .id_salt("input-actions-panel")
        .auto_shrink([false, false])
        .show(ui, |ui| {
            for action in &map.actions {
                ui.push_id(&action.name, |ui| action_rows(panels, ui, map, action));
                ui.separator();
            }
            add_action(panels, ui);
            ui.separator();
            remove_map(panels, ui);
        });
}

/// What the panel is waiting for, above everything else.
fn waiting(panels: &mut Panels<'_>, ui: &mut egui::Ui) {
    let shell = &*panels.shell;
    let keys = &mut panels.inputs.input_actions.keys;
    let refused = keys.refused();
    let Some((wanted, pressed)) = keys.waiting() else {
        return;
    };
    let ask = match wanted {
        Wanted::New { action, keys: 1 } | Wanted::Part { action, .. } => {
            format!("Press the key for {action}. Escape cancels.")
        }
        Wanted::New { action, keys } => format!(
            "Press the key for {action}: {} ({} of {keys}). Escape cancels.",
            direction(*keys, pressed.len()),
            pressed.len() + 1
        ),
    };
    let mut said = vec![ToolDiagnostic {
        role: Semantic::Active,
        message: ask,
    }];
    said.extend(refused.map(|why| ToolDiagnostic {
        role: Semantic::Warning,
        message: why.into(),
    }));
    diagnostics_area(ui, shell, &said);
    if ui.button("Cancel").clicked() {
        keys.cancel();
    }
}

/// What the `index`-th of an axis's keys does.
const fn direction(keys: usize, index: usize) -> &'static str {
    match (keys, index) {
        (2, 0) => "less",
        (2, _) => "more",
        (_, 0) => "left",
        (_, 1) => "right",
        (_, 2) => "down",
        _ => "up",
    }
}

fn action_rows(panels: &mut Panels<'_>, ui: &mut egui::Ui, map: &InputMap, action: &Action) {
    ui.horizontal(|ui| action_title(panels, ui, action));
    ui.indent("bindings", |ui| bindings(panels, ui, map, action));
}

fn bindings(panels: &mut Panels<'_>, ui: &mut egui::Ui, map: &InputMap, action: &Action) {
    let several = map.contexts.len() > 1;
    for (index, (context, binding)) in map.bindings_of(&action.name).enumerate() {
        ui.horizontal_wrapped(|ui| {
            binding_row(panels, ui, index, binding);
            if several {
                ui.label(secondary(panels.shell, format!("in {}", context.name)));
            }
        });
    }
    if map.bindings_of(&action.name).next().is_none() {
        ui.label(secondary(panels.shell, "Nothing is bound to it yet."));
    }
    ui.horizontal(|ui| bind_buttons(panels, ui, action));
}

fn action_title(panels: &mut Panels<'_>, ui: &mut egui::Ui, action: &Action) {
    let renaming = panels.inputs.input_actions.rename.take();
    if let Some((from, mut to)) = renaming {
        if from == action.name {
            if !rename_field(panels, ui, &from, &mut to) {
                panels.inputs.input_actions.rename = Some((from, to));
            }
            return;
        }
        panels.inputs.input_actions.rename = Some((from, to));
    }
    ui.strong(&action.name);
    let kind = TYPES
        .iter()
        .find(|(kind, _)| *kind == action.kind)
        .map_or(action.kind.as_str(), |(_, label)| label);
    ui.label(secondary(panels.shell, kind));
    if ui.small_button("Rename").clicked() {
        panels.inputs.input_actions.rename = Some((action.name.clone(), action.name.clone()));
    }
    if ui.small_button("Remove").clicked() {
        invoke(panels, "input.action.remove", &[("action", &action.name)]);
    }
}

/// Whether the renaming is over.
fn rename_field(panels: &mut Panels<'_>, ui: &mut egui::Ui, from: &str, to: &mut String) -> bool {
    let label = ui.label("New name");
    let field = ui.text_edit_singleline(to).labelled_by(label.id);
    let entered = field.lost_focus() && ui.input(|input| input.key_pressed(egui::Key::Enter));
    if ui.small_button("Apply").clicked() || entered {
        if to != from {
            invoke(
                panels,
                "input.action.rename",
                &[("action", from), ("name", to)],
            );
        }
        return true;
    }
    ui.small_button("Cancel rename").clicked()
}

fn binding_row(panels: &mut Panels<'_>, ui: &mut egui::Ui, index: usize, binding: &Binding) {
    let whole_device = pair_label(binding);
    if let Some(label) = whole_device {
        ui.label(label);
    }
    let parts = if whole_device.is_some() {
        &[]
    } else {
        binding.components.as_slice()
    };
    let alone = parts.len() == 1;
    for (part, component) in parts.iter().enumerate() {
        if !alone && let Some(way) = way(component) {
            ui.label(secondary(panels.shell, way));
        }
        let label = control_label(&component.control);
        // A key takes a key's place. An axis has nothing a person could press for it.
        if is_motion(&component.control) || !(alone || component.control.starts_with("keyboard/")) {
            ui.label(label);
            continue;
        }
        let button = ui.button(label).on_hover_text("Press another key for this");
        if button.clicked() {
            panels.inputs.input_actions.keys.listen(Wanted::Part {
                action: binding.action.clone(),
                binding: index,
                part,
            });
        }
    }
    if ui.small_button("Unbind").clicked() {
        panels.intents.push(Intent::Invoke(
            "input.binding.remove".into(),
            Arguments::new()
                .with("action", Value::Text(binding.action.clone()))
                .with("binding", whole(index)),
        ));
    }
}

/// Two axes that are one thing in a person's hand: a stick, or the mouse.
fn pair_label(binding: &Binding) -> Option<&'static str> {
    let [x, y] = binding.components.as_slice() else {
        return None;
    };
    PAIRS
        .iter()
        .find(|(_, controls)| controls.split_once(' ') == Some((&x.control, &y.control)))
        .map(|(label, _)| *label)
}

/// Which way one of an axis's keys pushes it.
fn way(component: &Component) -> Option<&'static str> {
    if is_motion(&component.control) {
        return None;
    }
    let [x, y, _] = component.weight;
    if x < 0.0 {
        Some("Left")
    } else if x > 0.0 {
        Some("Right")
    } else if y < 0.0 {
        Some("Down")
    } else {
        (y > 0.0).then_some("Up")
    }
}

fn bind_buttons(panels: &mut Panels<'_>, ui: &mut egui::Ui, action: &Action) {
    let (label, keys) = match action.kind.as_str() {
        "Digital" => ("Bind a key", 1),
        "Scalar" => ("Bind two keys", 2),
        "Axis2" => ("Bind four keys", 4),
        // Nothing here makes a binding for the others; the file can.
        _ => return,
    };
    if ui.button(label).clicked() {
        panels.inputs.input_actions.keys.listen(Wanted::New {
            action: action.name.clone(),
            keys,
        });
    }
    ui.menu_button("Bind mouse or gamepad", |ui| {
        egui::ScrollArea::vertical().show(ui, |ui| {
            for (label, controls) in choices(&action.kind) {
                if ui.button(label).clicked() {
                    let given = [("action", action.name.as_str()), ("controls", &controls)];
                    invoke(panels, "input.binding.add", &given);
                    ui.close();
                }
            }
        });
    });
}

/// The mouse and gamepad controls an action of `kind` can read.
fn choices(kind: &str) -> Vec<(String, String)> {
    if kind == "Axis2" {
        return PAIRS
            .iter()
            .map(|(label, controls)| ((*label).to_owned(), (*controls).to_owned()))
            .collect();
    }
    let axis = kind == "Scalar";
    CONTROLS
        .iter()
        .filter(|(device, _)| ["mouse", "gamepad"].contains(device))
        .flat_map(|(device, names)| names.iter().map(move |name| format!("{device}/{name}")))
        .filter(|control| {
            let moves = is_motion(control) && !control.starts_with("mouse/position");
            let trigger = control.ends_with("Trigger");
            let fits = if axis {
                moves || trigger
            } else {
                !is_motion(control)
            };
            fits && input_map::reserved(control).is_none()
        })
        .map(|control| (control_label(&control), control))
        .collect()
}

fn add_action(panels: &mut Panels<'_>, ui: &mut egui::Ui) {
    heading(ui, panels.shell, "New action");
    let mut add = false;
    ui.horizontal(|ui| {
        let inputs = &mut panels.inputs.input_actions;
        let label = ui.label("Name");
        ui.add(egui::TextEdit::singleline(&mut inputs.name).desired_width(160.0))
            .labelled_by(label.id);
        for (kind, label) in TYPES {
            ui.selectable_value(&mut inputs.kind, kind, label);
        }
        add = ui
            .add_enabled(
                !inputs.name.trim().is_empty(),
                egui::Button::new("Add action"),
            )
            .on_disabled_hover_text("Type the name a behaviour will ask for")
            .clicked();
    });
    if add {
        let name = std::mem::take(&mut panels.inputs.input_actions.name);
        let kind = panels.inputs.input_actions.kind;
        invoke(
            panels,
            "input.action.add",
            &[("action", &name), ("type", kind)],
        );
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_whole_stick_does_not_read_as_a_control_of_its_own() {
        // REGRESSION: pushing the left stick and clicking it both read "Gamepad left stick".
        for (label, _) in PAIRS {
            for (device, names) in CONTROLS {
                for name in names {
                    let control = format!("{device}/{name}");
                    assert_ne!(control_label(&control), label, "{control}");
                }
            }
        }
    }
}
