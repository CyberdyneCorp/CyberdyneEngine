// SPDX-License-Identifier: MIT
use super::*;

const CASES: &str = concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/../../../tools/import/tests/data/input_map_cases.txt"
);
const NAMES: &str = concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/../../../src/servers/input/src/types.cpp"
);

/// The map's text after an edit to the one a project starts from.
fn edited(edit: impl FnOnce(&mut InputMap) -> Result<()>) -> InputFiles {
    let mut map = InputMap::starting();
    edit(&mut map).unwrap();
    let files = map.encode();
    // What an edit leaves is what reading the files gives, line for line.
    assert_eq!(InputMap::decode(&files.map, &files.manifest).unwrap(), map);
    files
}

/// The lines `after` has that `before` does not, and the other way round.
fn difference(before: &str, after: &str) -> (Vec<String>, Vec<String>) {
    let only = |a: &str, b: &str| {
        let mut other: Vec<&str> = b.lines().collect();
        a.lines()
            .filter(|line| match other.iter().position(|o| o == line) {
                Some(at) => {
                    other.remove(at);
                    false
                }
                None => true,
            })
            .map(str::to_owned)
            .collect()
    };
    (only(before, after), only(after, before))
}

#[test]
fn the_editor_accepts_and_refuses_what_the_engine_does() {
    let text = std::fs::read_to_string(CASES).unwrap().replace('\r', "");
    let (head, cases) = text.split_once("\n=== ").unwrap();
    let manifest = head.split_once("--- manifest\n").unwrap().1;
    let mut count = 0;
    for case in cases.split("\n=== ") {
        let (heading, source) = case.split_once('\n').unwrap_or((case, ""));
        // The split took the newline each map ends with.
        let source = if source.is_empty() {
            String::new()
        } else {
            format!("{}\n", source.replace("\\r", "\r").replace("\\f", "\u{c}"))
        };
        let read = InputMap::decode(&source, manifest);
        if let Some(expected) = heading.strip_prefix("refuse ") {
            let line = expected.split_once(' ').unwrap().0;
            let refused = read.expect_err(heading).because;
            assert!(
                refused.starts_with(&format!("{MAP}:{line}: ")),
                "{heading}: {refused}"
            );
        } else {
            let read = read.unwrap_or_else(|refused| panic!("{heading}: {refused}"));
            assert_eq!(read.encode().map, source, "{heading}");
        }
        count += 1;
    }
    assert!(count > 40, "{count}");
}

#[test]
fn every_control_the_engine_names_can_be_bound() {
    let engine = std::fs::read_to_string(NAMES).unwrap();
    for ((device, names), table) in CONTROLS
        .iter()
        .zip(["kKeys", "kMouse", "kGamepad", "kTouch"])
    {
        let declared = engine
            .split_once(&format!("constexpr NamedControl {table}[] = {{"))
            .and_then(|(_, rest)| rest.split_once("};"))
            .unwrap()
            .0;
        let declared: Vec<&str> = declared
            .lines()
            .filter_map(|line| line.split('"').nth(1))
            .collect();
        assert_eq!(declared, *names, "{device}");
    }
}

#[test]
fn a_new_action_is_one_line_and_the_next_number() {
    let files = edited(|map| map.add_action("dash", "Digital"));
    assert_eq!(
        difference(DEFAULT_MAP, &files.map),
        (vec![], vec!["action dash Digital".to_owned()])
    );
    assert_eq!(
        difference(DEFAULT_IDENTITY, &files.manifest),
        (
            vec!["next 27144".to_owned()],
            vec!["next 27145".to_owned(), "action 27144 dash".to_owned()]
        )
    );
}

#[test]
fn a_rename_keeps_the_number_and_everything_bound() {
    let files = edited(|map| map.rename_action("jump", "leap"));
    let (gone, new) = difference(DEFAULT_MAP, &files.map);
    assert_eq!(gone.len(), 3, "{gone:?}");
    assert!(new.iter().all(|line| line.contains("leap")), "{new:?}");
    assert!(files.map.contains("# What a behaviour reads"));
    assert_eq!(
        difference(DEFAULT_IDENTITY, &files.manifest).1,
        ["action 27140 leap"]
    );
}

#[test]
fn a_removed_action_takes_its_bindings_and_its_number_is_never_given_again() {
    let files = edited(|map| map.remove_action("jump"));
    assert!(!files.map.contains("jump Digital"));
    assert!(!files.map.contains("keyboard/space"));
    assert!(files.map.contains("binding sprint Simple"));
    assert!(files.manifest.contains("removed 27140 jump"));

    let mut again = InputMap::decode(&files.map, &files.manifest).unwrap();
    again.add_action("jump", "Digital").unwrap();
    let manifest = again.encode().manifest;
    assert!(manifest.contains("removed 27140 jump"));
    assert!(manifest.contains("action 27144 jump"));
}

#[test]
fn controls_bind_by_what_the_action_is() {
    let cases: [(&str, &str, &[&str]); 8] = [
        ("Digital", "keyboard/1", &["Simple", "keyboard/1"]),
        ("Digital", "gamepad/dpadUp", &["Simple", "Gamepad"]),
        (
            "Scalar",
            "gamepad/leftTrigger",
            &["Simple", "actuation 0.001"],
        ),
        (
            "Scalar",
            "gamepad/rightStickY",
            &["Simple", "DeadZone 0.15"],
        ),
        (
            "Scalar",
            "mouse/wheel",
            &["interpretation Delta", "actuation 0"],
        ),
        (
            "Scalar",
            "keyboard/q keyboard/e",
            &["Axis1D", "keyboard/q -1"],
        ),
        (
            "Axis2",
            "gamepad/leftStickX gamepad/leftStickY",
            &["Radial", "RadialDeadZone 0.15"],
        ),
        (
            "Axis2",
            "keyboard/f1 keyboard/f2 keyboard/f3 keyboard/f4",
            &["Axis2D", "keyboard/f1 -1 0", "keyboard/f4 0 1"],
        ),
    ];
    for (kind, controls, expected) in cases {
        let controls: Vec<&str> = controls.split(' ').collect();
        let files = edited(|map| {
            map.add_action("new", kind)?;
            map.bind("new", &controls, None)
        });
        let added = difference(DEFAULT_MAP, &files.map).1.join("\n");
        for text in expected {
            assert!(added.contains(text), "{kind} {controls:?}: {added}");
        }
    }
}

#[test]
fn a_binding_that_could_not_work_is_refused() {
    let refused = |action: &str, controls: &[&str]| {
        let mut map = InputMap::starting();
        let before = map.clone();
        let problem = map.bind(action, controls, None).unwrap_err();
        assert_eq!(map, before, "a refused edit changes nothing");
        problem.because
    };
    assert!(refused("jump", &["keyboard/hyper"]).contains("no control"));
    assert!(refused("jump", &["keyboard/escape"]).contains("Escape"));
    assert!(refused("jump", &["mouse/moveX"]).contains("Digital"));
    assert!(refused("jump", &[]).contains("Digital"));
    assert!(refused("move", &["keyboard/w"]).contains("Axis2"));
    assert!(refused("move", &["keyboard/a", "gamepad/south"]).contains("Axis2"));
    assert!(refused("fly", &["keyboard/w"]).contains("no such action"));
    let mut map = InputMap::starting();
    assert!(map.bind("jump", &["keyboard/j"], Some("menu")).is_err());
}

#[test]
fn a_rebound_key_changes_its_own_line() {
    let files = edited(|map| map.rebind("move", 0, 3, "keyboard/up"));
    assert_eq!(
        difference(DEFAULT_MAP, &files.map),
        (
            vec!["  control keyboard/w 0 1".to_owned()],
            vec!["  control keyboard/up 0 1".to_owned()]
        )
    );
    // A lone button may move to another device, and its scheme goes with it.
    let files = edited(|map| map.rebind("jump", 0, 0, "gamepad/north"));
    assert!(
        files
            .map
            .contains("binding jump Simple schemes Gamepad\n  control gamepad/north")
    );
    let mut map = InputMap::starting();
    assert!(map.rebind("move", 0, 3, "gamepad/north").is_err());
    assert!(map.rebind("move", 1, 0, "gamepad/north").is_err());
    assert!(map.rebind("move", 0, 4, "keyboard/up").is_err());
    assert!(map.rebind("move", 2, 0, "keyboard/up").is_err());
}

#[test]
fn an_empty_map_can_be_filled_again() {
    let files = edited(|map| {
        for name in [
            "move", "look", "pointer", "jump", "sprint", "interact", "fire",
        ] {
            map.remove_action(name)?;
        }
        assert!(map.actions.is_empty());
        map.add_action("go", "Digital")?;
        map.bind("go", &["mouse/right"], None)?;
        map.unbind("go", 0)?;
        map.bind("go", &["mouse/left"], None)
    });
    assert!(files.map.ends_with("control mouse/left\n"), "{}", files.map);

    let bare = "cyinput 1\nidentity ids\naction go Digital\n";
    let mut map = InputMap::decode(bare, "cyinput-identity 1\nnext 2\naction 1 go\n").unwrap();
    map.bind("go", &["mouse/left"], None).unwrap();
    assert!(map.encode().map.contains("\ncontext gameplay\nbinding go"));
}

#[test]
fn what_a_person_wrote_by_hand_survives_an_edit() {
    let mine = DEFAULT_MAP.replace(
        "context gameplay",
        "context menu priority 9 # over everything\nbinding fire Hold9\n",
    );
    assert!(InputMap::decode(&mine, DEFAULT_IDENTITY).is_err());
    let mine = DEFAULT_MAP.replace(
        "  control keyboard/space",
        "  control \t  keyboard/space# the big one\n  trigger Hold duration 0.2",
    );
    let mut map = InputMap::decode(&mine, DEFAULT_IDENTITY).unwrap();
    map.rebind("jump", 0, 0, "keyboard/j").unwrap();
    let text = map.encode().map;
    assert!(text.contains("  control \t  keyboard/j# the big one\n  trigger Hold duration 0.2"));
}

#[test]
fn a_control_two_actions_share_is_a_conflict_and_the_starting_map_has_none() {
    let mut map = InputMap::starting();
    assert_eq!(map.conflicts(), []);
    map.rebind("jump", 0, 0, "keyboard/e").unwrap();
    let conflicts = map.conflicts();
    assert_eq!(conflicts.len(), 1);
    assert_eq!(conflicts[0].why, "E is bound to jump and interact.");

    let escape = DEFAULT_MAP.replace("keyboard/space", "keyboard/escape");
    let conflicts = InputMap::decode(&escape, DEFAULT_IDENTITY)
        .unwrap()
        .conflicts();
    assert_eq!(conflicts.len(), 1);
    assert!(conflicts[0].why.contains("pauses"));

    // A context that the game pushes for a while may have it for that while.
    let tool = format!(
        "{DEFAULT_MAP}\ncontext tool priority 1\nbinding jump Simple schemes KeyboardMouse\n  \
         control keyboard/escape\n"
    );
    let map = InputMap::decode(&tool, DEFAULT_IDENTITY).unwrap();
    assert_eq!(map.conflicts(), []);
}

#[test]
fn names_a_behaviour_could_not_ask_for_are_refused() {
    let mut map = InputMap::starting();
    for name in ["", "1st", "two words", "a#b", "jump", &"a".repeat(65)] {
        assert!(map.add_action(name, "Digital").is_err(), "{name:?}");
        assert!(map.rename_action("fire", name).is_err(), "{name:?}");
    }
    assert!(map.add_action("aim", "Pose").is_err());
    assert_eq!(map, InputMap::starting());
}

#[test]
fn controls_read_as_a_person_says_them() {
    for (control, label) in [
        ("keyboard/w", "W"),
        ("keyboard/leftShift", "Left shift"),
        ("keyboard/up", "Up arrow"),
        ("keyboard/f1", "F1"),
        ("mouse/left", "Mouse left"),
        ("gamepad/leftStickX", "Gamepad left stick x"),
        ("gamepad/leftStick", "Gamepad left stick click"),
        ("gamepad/rightStick", "Gamepad right stick click"),
    ] {
        assert_eq!(control_label(control), label);
    }
}

#[test]
fn no_two_controls_read_the_same() {
    let mut read = std::collections::BTreeMap::new();
    for (device, names) in CONTROLS {
        for name in names {
            let control = format!("{device}/{name}");
            if let Some(other) = read.insert(control_label(&control), control.clone()) {
                panic!("{other} and {control} read the same");
            }
        }
    }
}
