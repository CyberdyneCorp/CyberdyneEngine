// SPDX-License-Identifier: MIT
//! A project's own input actions: `game/input/actions.cyinput`, as text the editor can change.
//!
//! **The format is the engine's.** `tools/import/src/input_map.cpp` cooks the same file for Play and
//! for the package, and says what each line means. [`InputMap::decode`] accepts and refuses what the
//! cook does, on the same line; both are held to `tools/import/tests/data/input_map_cases.txt`.
//!
//! **An edit changes the lines it is about.** The file keeps its comments, its order and whatever a
//! person wrote that this editor has no control for, and a diff shows the one change.
//!
//! **An action is its number, not its name.** The identity manifest beside the map gives each a
//! number that is never used again, so a rename keeps the bindings a player saved. Every edit here
//! gives both files, and the host saves them as one transaction.

use std::collections::BTreeMap;

use cy_editor_core::problem::{Problem, Result};

/// Where a project declares its actions. `cy::import::kProjectInput`.
pub const MAP: &str = "game/input/actions.cyinput";
/// The undo record kind for the two files: this prefix and the project-relative reference.
pub const DOMAIN_PREFIX: &str = "input_map:";
/// What a new map holds: the actions a project without one already has, by the same numbers.
const DEFAULT_MAP: &str = include_str!("input_map/default.cyinput");
const DEFAULT_IDENTITY: &str = include_str!("input_map/default.cyinput-ids");

const MAX_CONTROLS: usize = 4;
const MAX_PROCESSORS: usize = 6;
const MAX_NAME: usize = 64;
const CONTEXT_LINE: &str = "a context line is `context <name> [priority <n>] [cursor held|free]`";

/// Every control there is a name for, by device. `src/servers/input/src/types.cpp`.
pub const CONTROLS: [(&str, &[&str]); 4] = [
    (
        "keyboard",
        &[
            "a",
            "b",
            "c",
            "d",
            "e",
            "f",
            "g",
            "h",
            "i",
            "j",
            "k",
            "l",
            "m",
            "n",
            "o",
            "p",
            "q",
            "r",
            "s",
            "t",
            "u",
            "v",
            "w",
            "x",
            "y",
            "z",
            "space",
            "enter",
            "escape",
            "tab",
            "backspace",
            "leftShift",
            "rightShift",
            "leftControl",
            "rightControl",
            "leftAlt",
            "rightAlt",
            "left",
            "right",
            "up",
            "down",
            "0",
            "1",
            "2",
            "3",
            "4",
            "5",
            "6",
            "7",
            "8",
            "9",
            "f1",
            "f2",
            "f3",
            "f4",
            "f5",
            "f6",
            "f7",
            "f8",
            "f9",
            "f10",
            "f11",
            "f12",
        ],
    ),
    (
        "mouse",
        &[
            "left",
            "right",
            "middle",
            "extra1",
            "extra2",
            "moveX",
            "moveY",
            "wheel",
            "wheelX",
            "positionX",
            "positionY",
        ],
    ),
    (
        "gamepad",
        &[
            "south",
            "east",
            "west",
            "north",
            "back",
            "guide",
            "start",
            "leftStick",
            "rightStick",
            "leftShoulder",
            "rightShoulder",
            "dpadUp",
            "dpadDown",
            "dpadLeft",
            "dpadRight",
            "leftStickX",
            "leftStickY",
            "rightStickX",
            "rightStickY",
            "leftTrigger",
            "rightTrigger",
        ],
    ),
    ("touch", &["primary", "positionX", "positionY", "pressure"]),
];

const TYPES: [&str; 5] = ["Digital", "Scalar", "Axis2", "Axis3", "Pose"];
const KINDS: [&str; 6] = ["Simple", "Axis1D", "Axis2D", "Radial", "Chord", "Sequence"];
const SCHEMES: [&str; 5] = ["KeyboardMouse", "Gamepad", "Touch", "Wheel", "Project"];
const INTERPRETATIONS: [&str; 3] = ["Absolute", "Delta", "Rate"];
const PROCESSORS: [&str; 10] = [
    "DeadZone",
    "RadialDeadZone",
    "Normalize",
    "Scale",
    "Invert",
    "Sensitivity",
    "ResponseCurve",
    "Clamp",
    "Swizzle",
    "Smooth",
];
const MODIFIERS: [&str; 5] = [
    "None",
    "ReferenceFrame",
    "SettingScale",
    "Negate",
    "ActiveInState",
];
const TRIGGERS: [&str; 10] = [
    "Down",
    "Pressed",
    "Released",
    "Hold",
    "Tap",
    "DoubleTap",
    "Threshold",
    "Chord",
    "Sequence",
    "Pulse",
];

/// What the host keeps for itself, and why nothing can be bound to it.
const RESERVED: [(&str, &str); 2] = [
    (
        "keyboard/escape",
        "Escape pauses a packaged game, and gives the mouse back in the editor",
    ),
    ("gamepad/start", "Start pauses a packaged game"),
];

/// Why a control is the host's, when it is.
#[must_use]
pub fn reserved(control: &str) -> Option<&'static str> {
    RESERVED
        .iter()
        .find(|(name, _)| *name == control)
        .map(|(_, why)| *why)
}

fn is_control(path: &str) -> bool {
    path.split_once('/').is_some_and(|(device, name)| {
        CONTROLS
            .iter()
            .any(|(known, names)| *known == device && names.contains(&name))
    })
}

/// Whether a control moves along an axis instead of going down and up.
#[must_use]
pub fn is_motion(control: &str) -> bool {
    control.starts_with("mouse/move")
        || control.starts_with("mouse/wheel")
        || control.starts_with("mouse/position")
        || control.starts_with("touch/position")
        || (control.starts_with("gamepad/") && control.ends_with(['X', 'Y']))
}

/// The scheme a control belongs to, as the format spells it.
fn scheme_of(control: &str) -> &'static str {
    match control.split_once('/').map(|(device, _)| device) {
        Some("gamepad") => "Gamepad",
        Some("touch") => "Touch",
        _ => "KeyboardMouse",
    }
}

/// A control as a person says it: "Left shift", "Mouse left", "Gamepad south".
#[must_use]
pub fn control_label(control: &str) -> String {
    let (device, name) = control.split_once('/').unwrap_or(("", control));
    let mut words = String::new();
    for letter in name.chars() {
        if letter.is_ascii_uppercase() {
            words.push(' ');
        }
        words.push(letter.to_ascii_lowercase());
    }
    let capital = |text: &str| {
        let mut letters = text.chars();
        letters
            .next()
            .map_or_else(String::new, |first| first.to_ascii_uppercase().to_string())
            + letters.as_str()
    };
    match (device, name) {
        ("keyboard", "left" | "right" | "up" | "down") => format!("{} arrow", capital(name)),
        ("keyboard", _) => capital(&words),
        // Not pushing the stick, which is `leftStickX` and `leftStickY`.
        ("gamepad", "leftStick" | "rightStick") => capital(&format!("{device} {words} click")),
        _ => capital(&format!("{device} {words}")),
    }
}

/// An action, as the map declares it.
#[derive(Clone, PartialEq, Eq, Debug)]
pub struct Action {
    /// What a behaviour asks for: `Input.action("jump")`.
    pub name: String,
    /// `Digital`, `Scalar`, `Axis2` or `Axis3`.
    pub kind: String,
    line: usize,
}

/// One of the controls a binding reads.
#[derive(Clone, PartialEq, Debug)]
pub struct Component {
    /// `keyboard/w`.
    pub control: String,
    /// What it adds to the action when it is full on.
    pub weight: [f32; 3],
    line: usize,
}

/// What a person presses for an action.
#[derive(Clone, PartialEq, Debug)]
pub struct Binding {
    /// The action's name.
    pub action: String,
    /// `Simple`, `Axis2D`, …
    pub kind: String,
    /// The controls, in the order the file has them.
    pub components: Vec<Component>,
    processors: usize,
    line: usize,
    /// The line after its last.
    end: usize,
}

/// Bindings that are in effect together.
#[derive(Clone, PartialEq, Debug)]
pub struct Context {
    /// Its name, which a behaviour pushes it by.
    pub name: String,
    /// Its bindings, in the file's order.
    pub bindings: Vec<Binding>,
    /// Whether the cursor is shown and free while it is in effect, for a game that points at things.
    pub cursor_free: bool,
    line: usize,
}

/// Something about the map a person should see, which the engine accepts.
#[derive(Clone, PartialEq, Eq, Debug)]
pub struct Conflict {
    /// The control.
    pub control: String,
    /// What is wrong with it, for a person.
    pub why: String,
}

/// A line the engine would refuse, counted from one.
#[derive(Clone, PartialEq, Eq, Debug)]
struct Fault {
    line: usize,
    why: &'static str,
}

type Parsed<T> = std::result::Result<T, &'static str>;

/// A project's input: the map and its identity manifest.
#[derive(Clone, PartialEq, Debug)]
pub struct InputMap {
    lines: Vec<String>,
    manifest_name: String,
    manifest: Manifest,
    /// The actions, in the file's order.
    pub actions: Vec<Action>,
    /// The contexts, in the file's order. A game starts with the first.
    pub contexts: Vec<Context>,
}

/// The two files, as text.
#[derive(Clone, PartialEq, Eq, Debug)]
pub struct InputFiles {
    /// [`MAP`]'s text.
    pub map: String,
    /// The manifest's project-relative path.
    pub manifest_path: String,
    /// The manifest's text.
    pub manifest: String,
}

/// The project-relative path of the manifest `map` names.
pub fn manifest_path(map: &str) -> Result<String> {
    let lines: Vec<String> = map.split('\n').map(str::to_owned).collect();
    manifest_name(&lines)
        .map(|name| beside(&name))
        .map_err(|fault| refusal(MAP, &fault))
}

fn beside(name: &str) -> String {
    let folder = MAP.rsplit_once('/').map_or("", |(folder, _)| folder);
    format!("{folder}/{name}")
}

fn refusal(file: &str, fault: &Fault) -> Problem {
    Problem::new(
        "read the project's input actions",
        format!("{file}:{}: {}", fault.line, fault.why),
    )
    .with_remedy("correct that line, or undo the change that made it")
}

/// A line's words, as the engine splits them: its comment dropped, on blanks only.
fn words(line: &str) -> Vec<&str> {
    line.split('#')
        .next()
        .unwrap_or_default()
        .split([' ', '\t', '\r'])
        .filter(|word| !word.is_empty())
        .collect()
}

fn number(text: &str) -> Option<f32> {
    let decimal = text
        .bytes()
        .all(|byte| byte.is_ascii_digit() || b"+-.eE".contains(&byte));
    text.parse()
        .ok()
        .filter(|value: &f32| decimal && value.is_finite())
}

/// A whole number, without the `+` Rust allows and the engine does not.
fn whole<T: std::str::FromStr>(text: &str) -> Option<T> {
    if text.starts_with('+') {
        return None;
    }
    text.parse().ok()
}

fn known(names: &[&str], word: Option<&&str>) -> bool {
    word.is_some_and(|word| names.contains(word))
}

fn manifest_name(lines: &[String]) -> std::result::Result<String, Fault> {
    let named = lines
        .iter()
        .map(|line| words(line))
        .find_map(|line| matches!(line.as_slice(), ["identity", _]).then(|| line[1].to_owned()));
    let Some(name) = named else {
        return Err(Fault {
            line: 1,
            why: "an input map names its identity manifest: `identity <file>`",
        });
    };
    if name.contains(['/', '\\', ':']) || name == "." || name == ".." {
        return Err(Fault {
            line: 1,
            why: "its identity manifest is not a file beside it",
        });
    }
    Ok(name)
}

impl InputMap {
    /// The map a project starts from.
    ///
    /// # Panics
    /// If the text built into the editor cannot be read, which its test rules out.
    #[must_use]
    pub fn starting() -> Self {
        Self::decode(DEFAULT_MAP, DEFAULT_IDENTITY).expect("the built-in input map")
    }

    /// Read both files, refusing what the engine's cook refuses by the file and the line.
    pub fn decode(map: &str, manifest: &str) -> Result<Self> {
        let lines: Vec<String> = map.split('\n').map(str::to_owned).collect();
        let name = manifest_name(&lines).map_err(|fault| refusal(MAP, &fault))?;
        let manifest =
            Manifest::decode(manifest).map_err(|fault| refusal(&beside(&name), &fault))?;
        let mut read = Self {
            lines,
            manifest_name: name,
            manifest,
            actions: Vec::new(),
            contexts: Vec::new(),
        };
        read.parse().map_err(|fault| refusal(MAP, &fault))?;
        Ok(read)
    }

    /// Both files' text.
    #[must_use]
    pub fn encode(&self) -> InputFiles {
        InputFiles {
            map: self.lines.join("\n"),
            manifest_path: beside(&self.manifest_name),
            manifest: self.manifest.lines.join("\n"),
        }
    }

    // --- Reading ---------------------------------------------------------------------------------

    fn parse(&mut self) -> std::result::Result<(), Fault> {
        self.actions.clear();
        self.contexts.clear();
        let split: Vec<Vec<String>> = self
            .lines
            .iter()
            .map(|line| words(line).into_iter().map(str::to_owned).collect())
            .collect();
        let first = split.iter().position(|line| !line.is_empty()).unwrap_or(0);
        if split[first] != ["cyinput", "1"] {
            return Err(Fault {
                line: first + 1,
                why: "an input map begins `cyinput 1`",
            });
        }
        for (index, line) in split.iter().enumerate().skip(first + 1) {
            let line: Vec<&str> = line.iter().map(String::as_str).collect();
            if !line.is_empty() {
                self.line(index, &line).map_err(|why| Fault {
                    line: index + 1,
                    why,
                })?;
            }
        }
        let unbound = self
            .bindings()
            .find(|binding| binding.components.is_empty());
        unbound.map_or(Ok(()), |binding| {
            Err(Fault {
                line: binding.line + 1,
                why: "a binding with no control",
            })
        })
    }

    fn line(&mut self, index: usize, line: &[&str]) -> Parsed<()> {
        match line[0] {
            "identity" if line.len() == 2 => Ok(()),
            "identity" => Err("`identity <file>`"),
            "action" if self.contexts.is_empty() => self.action_line(index, line),
            "action" => Err("every action is declared before any context"),
            "context" => self.context_line(index, line),
            "binding" => self.binding_line(index, line),
            "control" | "processor" | "modifier" | "trigger" => self.within_binding(index, line),
            _ => Err("a keyword the input format does not have"),
        }
    }

    fn action_line(&mut self, index: usize, line: &[&str]) -> Parsed<()> {
        if line.len() < 3 {
            return Err("an action line is `action <name> <type> ...`");
        }
        if !known(&TYPES, line.get(2)) {
            return Err("an action's type is Digital, Scalar, Axis2 or Axis3");
        }
        let mut options = line[3..].iter();
        while let Some(option) = options.next() {
            let good = *option == "frame"
                || (*option == "buffer" && options.next().is_some_and(|s| number(s).is_some()));
            if !good {
                return Err("an action option is `frame` or `buffer <s>`");
            }
        }
        if self.action(line[1]).is_some() {
            return Err("an action is declared twice");
        }
        if self.manifest.find(line[1]).is_none() {
            return Err("an action the identity manifest has not given a number");
        }
        self.actions.push(Action {
            name: line[1].to_owned(),
            kind: line[2].to_owned(),
            line: index,
        });
        Ok(())
    }

    fn context_line(&mut self, index: usize, line: &[&str]) -> Parsed<()> {
        let options = match line {
            [_, _, "priority", priority, rest @ ..] => {
                if whole::<i32>(priority).is_none() {
                    return Err("a context's priority is an integer");
                }
                rest
            }
            [_, _, rest @ ..] => rest,
            _ => return Err(CONTEXT_LINE),
        };
        let cursor_free = match options {
            [] | ["cursor", "held"] => false,
            ["cursor", "free"] => true,
            _ => return Err(CONTEXT_LINE),
        };
        self.contexts.push(Context {
            name: line[1].to_owned(),
            bindings: Vec::new(),
            cursor_free,
            line: index,
        });
        Ok(())
    }

    fn binding_line(&mut self, index: usize, line: &[&str]) -> Parsed<()> {
        if self.contexts.is_empty() {
            return Err("a binding before any context");
        }
        if line.len() < 3 {
            return Err("a binding line is `binding <action> <kind> ...`");
        }
        if self.action(line[1]).is_none() {
            return Err("a binding names an action no line above declares");
        }
        if !known(&KINDS, line.get(2)) {
            return Err("a binding kind is Simple, Axis1D, Axis2D, Radial, Chord or Sequence");
        }
        binding_options(&line[3..])?;
        let binding = Binding {
            action: line[1].to_owned(),
            kind: line[2].to_owned(),
            components: Vec::new(),
            processors: 0,
            line: index,
            end: index + 1,
        };
        self.contexts
            .last_mut()
            .expect("checked above")
            .bindings
            .push(binding);
        Ok(())
    }

    fn within_binding(&mut self, index: usize, line: &[&str]) -> Parsed<()> {
        let Some(binding) = self
            .contexts
            .last_mut()
            .and_then(|context| context.bindings.last_mut())
        else {
            return Err("a control, processor, modifier or trigger line outside a binding");
        };
        binding.end = index + 1;
        match line[0] {
            "control" => control_line(binding, index, line),
            "processor" => {
                binding.processors += 1;
                if binding.processors > MAX_PROCESSORS || !known(&PROCESSORS, line.get(1)) {
                    return Err("a processor line is `processor <kind> [a] [b]`, at most six");
                }
                numbers(&line[2..], 2).map(|_| ())
            }
            "modifier" => modifier_line(line),
            _ => trigger_line(line),
        }
    }

    // --- Asking ----------------------------------------------------------------------------------

    /// The action called `name`.
    #[must_use]
    pub fn action(&self, name: &str) -> Option<&Action> {
        self.actions.iter().find(|action| action.name == name)
    }

    /// Every binding, in the file's order.
    pub fn bindings(&self) -> impl Iterator<Item = &Binding> {
        self.contexts.iter().flat_map(|context| &context.bindings)
    }

    /// `action`'s bindings with their contexts, in the order [`InputMap::unbind`] counts them.
    pub fn bindings_of(&self, action: &str) -> impl Iterator<Item = (&Context, &Binding)> {
        self.contexts.iter().flat_map(move |context| {
            context
                .bindings
                .iter()
                .filter(move |binding| binding.action == action)
                .map(move |binding| (context, binding))
        })
    }

    /// Controls two actions of one context share, and controls the host keeps.
    #[must_use]
    pub fn conflicts(&self) -> Vec<Conflict> {
        let mut found = Vec::new();
        for (place, context) in self.contexts.iter().enumerate() {
            let mut users: BTreeMap<&str, Vec<&str>> = BTreeMap::new();
            for binding in &context.bindings {
                for component in &binding.components {
                    let actions = users.entry(&component.control).or_default();
                    if !actions.contains(&binding.action.as_str()) {
                        actions.push(&binding.action);
                    }
                }
            }
            for (control, actions) in users {
                let label = control_label(control);
                // A context that the game pushes for a while may take it for that while.
                if let Some(why) = reserved(control).filter(|_| place == 0) {
                    found.push(Conflict {
                        control: control.to_owned(),
                        why: format!("{} is bound to {label}. {why}.", actions.join(" and ")),
                    });
                } else if actions.len() > 1 {
                    found.push(Conflict {
                        control: control.to_owned(),
                        why: format!("{label} is bound to {}.", actions.join(" and ")),
                    });
                }
            }
        }
        found
    }

    // --- Changing --------------------------------------------------------------------------------

    /// Declare an action with nothing bound to it.
    pub fn add_action(&mut self, name: &str, kind: &str) -> Result<()> {
        self.check_new_name(name)?;
        if !["Digital", "Scalar", "Axis2"].contains(&kind) {
            return Err(Problem::new(
                format!("add the action {name:?}"),
                format!("{kind:?} is not a type an action can have here"),
            )
            .with_remedy("use Digital for a button, Scalar for one axis or Axis2 for two"));
        }
        let at = self
            .actions
            .last()
            .map(|action| action.line + 1)
            .or_else(|| self.contexts.first().map(|context| context.line))
            .unwrap_or_else(|| self.last_line());
        self.manifest.add(name);
        self.lines.insert(at, format!("action {name} {kind}"));
        self.reread()
    }

    /// Call an action something else, everywhere the map names it. It keeps its number.
    pub fn rename_action(&mut self, from: &str, to: &str) -> Result<()> {
        let declared = self.require_action(from)?.line;
        self.check_new_name(to)?;
        let mut named = vec![declared];
        named.extend(self.bindings_of(from).map(|(_, binding)| binding.line));
        for line in named {
            replace_word(&mut self.lines[line], 1, to);
        }
        self.manifest.rename(from, to);
        self.reread()
    }

    /// Take an action and its bindings out. Its number is not used again.
    pub fn remove_action(&mut self, name: &str) -> Result<()> {
        let declared = self.require_action(name)?.line;
        let mut gone: Vec<(usize, usize)> = self
            .bindings_of(name)
            .map(|(_, binding)| (binding.line, binding.end))
            .collect();
        gone.push((declared, declared + 1));
        gone.sort_unstable();
        for (from, to) in gone.into_iter().rev() {
            self.lines.drain(from..to);
        }
        self.manifest.remove(name);
        self.reread()
    }

    /// Bind `controls` to `action`, after what the context has: a button, a stick, the mouse's
    /// motion, or keys for an axis in the order left, right, down, up.
    pub fn bind(&mut self, action: &str, controls: &[&str], context: Option<&str>) -> Result<()> {
        let kind = self.require_action(action)?.kind.clone();
        for control in controls {
            check_control(control)?;
        }
        let shape = shape(&kind, controls).ok_or_else(|| {
            Problem::new(
                format!("bind {} to {action:?}", controls.join(" ")),
                format!("{kind} actions do not take those controls"),
            )
            .with_remedy(match kind.as_str() {
                "Digital" => "name one key or button",
                "Scalar" => "name one stick axis, trigger, wheel or key, or two keys",
                "Axis2" => "name four keys (left, right, down, up), a stick's two axes, or mouse/moveX and mouse/moveY",
                _ => "write that binding in the file",
            })
        })?;
        let mut lines = shape.lines(action, controls);
        let at = if self.contexts.is_empty() {
            lines.insert(0, format!("context {}", context.unwrap_or("gameplay")));
            self.last_line()
        } else {
            let within = self.context_at(context)?;
            within
                .bindings
                .last()
                .map_or(within.line + 1, |binding| binding.end)
        };
        self.lines.splice(at..at, lines);
        self.reread()
    }

    /// Read another control where `action`'s binding `index` reads its `part`-th.
    pub fn rebind(&mut self, action: &str, index: usize, part: usize, control: &str) -> Result<()> {
        check_control(control)?;
        let binding = self.require_binding(action, index)?;
        let what = format!("bind {control} to {action:?}");
        let Some(old) = binding.components.get(part) else {
            return Err(Problem::new(
                what,
                format!("that binding has {} control(s)", binding.components.len()),
            ));
        };
        if is_motion(control) != is_motion(&old.control) {
            return Err(Problem::new(
                what,
                format!(
                    "{} is not the same kind of control as {}",
                    control, old.control
                ),
            )
            .with_remedy("remove the binding and add another"));
        }
        let (scheme, was) = (scheme_of(control), scheme_of(&old.control));
        if scheme != was && binding.components.len() > 1 {
            return Err(Problem::new(
                what,
                "a binding of several controls is on one device".to_owned(),
            )
            .with_remedy("add another binding for the other device"));
        }
        let (header, line) = (binding.line, old.line);
        if scheme != was {
            replace_scheme(&mut self.lines[header], scheme);
        }
        replace_word(&mut self.lines[line], 1, control);
        self.reread()
    }

    /// Take `action`'s binding `index` out.
    pub fn unbind(&mut self, action: &str, index: usize) -> Result<()> {
        let binding = self.require_binding(action, index)?;
        let (from, to) = (binding.line, binding.end);
        self.lines.drain(from..to);
        self.reread()
    }

    fn reread(&mut self) -> Result<()> {
        self.parse().map_err(|fault| refusal(MAP, &fault))
    }

    /// Where a line goes to be the file's last, before the empty one a final newline leaves.
    fn last_line(&self) -> usize {
        let content = self.lines.iter().rposition(|line| !line.trim().is_empty());
        content.map_or(0, |line| line + 1)
    }

    fn require_action(&self, name: &str) -> Result<&Action> {
        self.action(name).ok_or_else(|| {
            let names: Vec<&str> = self.actions.iter().map(|a| a.name.as_str()).collect();
            Problem::new(
                format!("find the input action {name:?}"),
                "the project declares no such action",
            )
            .with_remedy(format!("it declares: {}", names.join(", ")))
        })
    }

    fn require_binding(&self, action: &str, index: usize) -> Result<&Binding> {
        self.require_action(action)?;
        self.bindings_of(action)
            .nth(index)
            .map(|(_, binding)| binding)
            .ok_or_else(|| {
                Problem::new(
                    format!("find binding {index} of {action:?}"),
                    format!("it has {}", self.bindings_of(action).count()),
                )
            })
    }

    fn context_at(&self, name: Option<&str>) -> Result<&Context> {
        name.map_or_else(
            || self.contexts.first(),
            |name| self.contexts.iter().find(|context| context.name == name),
        )
        .ok_or_else(|| {
            Problem::new(
                format!("find the input context {:?}", name.unwrap_or_default()),
                "the project declares no such context",
            )
        })
    }

    fn check_new_name(&self, name: &str) -> Result<()> {
        let what = format!("call an input action {name:?}");
        let spelled = name.len() <= MAX_NAME
            && name.starts_with(|first: char| first.is_ascii_alphabetic())
            && name
                .chars()
                .all(|letter| letter.is_ascii_alphanumeric() || "_.-".contains(letter));
        if !spelled {
            return Err(Problem::new(
                what,
                "a name is a letter, then letters, digits, underscores, hyphens or dots",
            ));
        }
        if self.action(name).is_some() {
            return Err(Problem::new(what, "another action has that name"));
        }
        Ok(())
    }
}

fn check_control(control: &str) -> Result<()> {
    let what = format!("bind {control:?}");
    if !is_control(control) {
        return Err(Problem::new(what, "the engine has no control by that name")
            .with_remedy("controls are named like keyboard/space, mouse/left and gamepad/south"));
    }
    reserved(control).map_or(Ok(()), |why| Err(Problem::new(what, why)))
}

fn binding_options(options: &[&str]) -> Parsed<()> {
    let mut options = options.iter();
    while let Some(option) = options.next() {
        let good = match *option {
            "passthrough" => true,
            "schemes" => options.next().is_some_and(|list| {
                let list = list.strip_suffix(',').unwrap_or(list);
                list.split(',').all(|scheme| SCHEMES.contains(&scheme))
            }),
            "interpretation" => known(&INTERPRETATIONS, options.next()),
            _ => false,
        };
        if !good {
            return Err(
                "a binding option is `schemes <A,B>`, `interpretation <kind>` or `passthrough`",
            );
        }
    }
    Ok(())
}

/// Up to `most` numbers, or why they are not.
fn numbers(line: &[&str], most: usize) -> Parsed<Vec<f32>> {
    let read: Option<Vec<f32>> = line.iter().map(|word| number(word)).collect();
    read.filter(|values| values.len() <= most)
        .ok_or("that line takes fewer words, and each a number")
}

fn control_line(binding: &mut Binding, index: usize, line: &[&str]) -> Parsed<()> {
    if line.len() < 2 || binding.components.len() == MAX_CONTROLS {
        return Err("a control line is `control <path> [x y z]`, at most four per binding");
    }
    if !is_control(line[1]) {
        return Err("a control path the engine has no control for");
    }
    let mut weight = [1.0, 0.0, 0.0];
    for (axis, value) in numbers(&line[2..], 3)?.into_iter().enumerate() {
        weight[axis] = value;
    }
    binding.components.push(Component {
        control: line[1].to_owned(),
        weight,
        line: index,
    });
    Ok(())
}

fn modifier_line(line: &[&str]) -> Parsed<()> {
    let fallback = line.get(3).is_none_or(|value| number(value).is_some());
    if line.len() > 4 || !fallback || !known(&MODIFIERS, line.get(1)) {
        return Err("a modifier line is `modifier <kind> [setting-or-state] [fallback]`");
    }
    Ok(())
}

fn trigger_line(line: &[&str]) -> Parsed<()> {
    let options = line.get(2..).unwrap_or_default().chunks(2).all(|option| {
        matches!(option, ["actuation" | "duration" | "threshold", value] if number(value).is_some())
    });
    if !options || !known(&TRIGGERS, line.get(1)) {
        return Err("a trigger line is `trigger <kind> [actuation|duration|threshold <value>]...`");
    }
    Ok(())
}

/// Put `with` in place of a line's `index`-th word, leaving the rest as it was spelled.
fn replace_word(line: &mut String, index: usize, with: &str) {
    let mut from = 0;
    let mut left = index;
    // The pieces between single blanks, of which the empty ones are not words.
    for piece in line.split([' ', '\t', '\r']) {
        if !piece.is_empty() {
            if left == 0 {
                let word = piece.split('#').next().unwrap_or_default().len();
                line.replace_range(from..from + word, with);
                return;
            }
            left -= 1;
        }
        from += piece.len() + 1;
    }
}

fn replace_scheme(line: &mut String, scheme: &str) {
    if let Some(at) = words(line).iter().position(|word| *word == "schemes") {
        replace_word(line, at + 1, scheme);
    }
}

/// How the controls of a new binding make its action's value.
struct Shape {
    kind: &'static str,
    weights: &'static [&'static str],
    /// The mouse's motion is a distance, not a rate.
    delta: bool,
    dead_zone: Option<&'static str>,
    /// How far it moves before it counts. The engine's own is half way, which is a button's.
    actuation: Option<&'static str>,
}

/// `None` when an action of that type cannot read those controls.
fn shape(kind: &str, controls: &[&str]) -> Option<Shape> {
    let keys = controls.iter().all(|control| !is_motion(control));
    let one_device = controls
        .iter()
        .all(|control| scheme_of(control) == scheme_of(controls[0]));
    let mouse = controls
        .iter()
        .all(|control| control.starts_with("mouse/move") || control.starts_with("mouse/wheel"));
    let stick = controls
        .iter()
        .all(|control| control.starts_with("gamepad/") && is_motion(control));
    let plain = |kind, weights| Shape {
        kind,
        weights,
        delta: false,
        dead_zone: None,
        actuation: None,
    };
    let moved = |kind, weights| Shape {
        delta: true,
        actuation: Some("0"),
        ..plain(kind, weights)
    };
    let eased = |kind, weights, dead_zone| Shape {
        dead_zone,
        actuation: Some("0.001"),
        ..plain(kind, weights)
    };
    if !one_device {
        return None;
    }
    match (kind, controls.len()) {
        ("Digital", 1) if keys => Some(plain("Simple", &[""])),
        ("Scalar", 1) if mouse => Some(moved("Simple", &[""])),
        ("Scalar", 1) if stick => Some(eased("Simple", &[""], Some("DeadZone 0.15"))),
        ("Scalar", 1) if keys => Some(eased("Simple", &[""], None)),
        ("Scalar", 2) if keys => Some(plain("Axis1D", &[" -1", " 1"])),
        ("Axis2", 2) if stick => Some(eased(
            "Radial",
            &[" 1 0", " 0 1"],
            Some("RadialDeadZone 0.15"),
        )),
        // The window's +y is down.
        ("Axis2", 2) if controls == ["mouse/moveX", "mouse/moveY"] => {
            Some(moved("Axis2D", &[" 1 0", " 0 -1"]))
        }
        ("Axis2", 4) if keys => Some(plain("Axis2D", &[" -1 0", " 1 0", " 0 -1", " 0 1"])),
        _ => None,
    }
}

impl Shape {
    fn lines(&self, action: &str, controls: &[&str]) -> Vec<String> {
        let mut lines = vec![format!(
            "binding {action} {} schemes {}{}",
            self.kind,
            scheme_of(controls[0]),
            if self.delta {
                " interpretation Delta"
            } else {
                ""
            }
        )];
        for (control, weight) in controls.iter().zip(self.weights) {
            lines.push(format!("  control {control}{weight}"));
        }
        if let Some(dead_zone) = self.dead_zone {
            lines.push(format!("  processor {dead_zone}"));
        }
        if let Some(actuation) = self.actuation {
            lines.push(format!("  trigger Down actuation {actuation}"));
        }
        lines
    }
}

// --- The identity manifest --------------------------------------------------------------------------

#[derive(Clone, PartialEq, Eq, Debug)]
struct Identity {
    id: u32,
    name: String,
    removed: bool,
    line: usize,
}

/// `cyinput-identity 1`: the number of every action there is or was.
#[derive(Clone, PartialEq, Eq, Debug)]
struct Manifest {
    lines: Vec<String>,
    next: u32,
    next_line: usize,
    entries: Vec<Identity>,
}

impl Manifest {
    fn decode(text: &str) -> std::result::Result<Self, Fault> {
        let mut manifest = Self {
            lines: text.split('\n').map(str::to_owned).collect(),
            next: 0,
            next_line: 0,
            entries: Vec::new(),
        };
        let lines = manifest.lines.clone();
        let mut content = lines
            .iter()
            .enumerate()
            .map(|(index, line)| (index, words(line)))
            .filter(|(_, line)| !line.is_empty());
        let first = content.next();
        if first
            .as_ref()
            .is_none_or(|(_, line)| line != &["cyinput-identity", "1"])
        {
            return Err(Fault {
                line: first.map_or(1, |(index, _)| index + 1),
                why: "an input identity manifest begins `cyinput-identity 1`",
            });
        }
        for (index, line) in content {
            manifest.entry(index, &line).map_err(|why| Fault {
                line: index + 1,
                why,
            })?;
        }
        let highest = manifest.entries.iter().map(|entry| entry.id).max();
        if manifest.next_line == 0 || highest.is_some_and(|id| id >= manifest.next) {
            return Err(Fault {
                line: manifest.next_line + 1,
                why: "`next` is missing, or not above every number ever given",
            });
        }
        Ok(manifest)
    }

    fn entry(&mut self, index: usize, line: &[&str]) -> Parsed<()> {
        const SHAPE: &str = "an identity line is `action <id> <name>` or `removed <id> <name>`";
        if let ["next", next] = line
            && let Some(next) = whole(next)
        {
            self.next = next;
            self.next_line = index;
            return Ok(());
        }
        let [state @ ("action" | "removed"), id, name] = line else {
            return Err(SHAPE);
        };
        let id = whole(id).filter(|id| *id != 0).ok_or(SHAPE)?;
        let removed = *state == "removed";
        if self.entries.iter().any(|entry| entry.id == id)
            || (!removed && self.find(name).is_some())
        {
            return Err("a number or a live name appears twice");
        }
        self.entries.push(Identity {
            id,
            name: (*name).to_owned(),
            removed,
            line: index,
        });
        Ok(())
    }

    fn find(&self, name: &str) -> Option<&Identity> {
        self.entries
            .iter()
            .find(|entry| !entry.removed && entry.name == name)
    }

    /// Give `name` the next number.
    fn add(&mut self, name: &str) {
        let id = self.next;
        self.next += 1;
        self.lines[self.next_line] = format!("next {}", self.next);
        let content = self.lines.iter().rposition(|line| !line.trim().is_empty());
        let line = content.map_or(0, |line| line + 1);
        self.lines.insert(line, format!("action {id} {name}"));
        self.entries.push(Identity {
            id,
            name: name.to_owned(),
            removed: false,
            line,
        });
    }

    fn rename(&mut self, from: &str, to: &str) {
        self.change(from, |entry| to.clone_into(&mut entry.name));
    }

    fn remove(&mut self, name: &str) {
        self.change(name, |entry| entry.removed = true);
    }

    fn change(&mut self, name: &str, change: impl FnOnce(&mut Identity)) {
        let live = |entry: &&mut Identity| !entry.removed && entry.name == name;
        if let Some(entry) = self.entries.iter_mut().find(live) {
            change(entry);
            let state = if entry.removed { "removed" } else { "action" };
            self.lines[entry.line] = format!("{state} {} {}", entry.id, entry.name);
        }
    }
}

#[cfg(test)]
#[path = "input_map/tests.rs"]
mod tests;
