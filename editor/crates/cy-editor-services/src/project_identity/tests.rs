// SPDX-License-Identifier: MIT
use super::*;
use crate::editor::Editor;
use cy_editor_commands::{Arguments, Registry, Scope};
use cy_editor_core::value::Value;

const CASES: &str = include_str!("../../../../../tools/ship/identity_cases.json");
const PLAIN: &str =
    "{\n  \"name\": \"Yard\",\n  \"engine\": \"CyberEngine\",\n  \"worlds\": \"worlds\"\n}\n";
const GRAPH: &str = "{\n  \"schema_version\": 1,\n  \"project\": {\n    \"name\": \"yard\",\n    \
                     \"version\": \"1.0.0\"\n  },\n  \"modules\": []\n}\n";

fn cases(of: &str, which: &str) -> Vec<String> {
    let Json::Array(items) = parse(CASES).unwrap().get(of).get(which).clone() else {
        panic!("identity_cases.json has no {of}.{which}");
    };
    items
        .iter()
        .map(|item| item.as_text().unwrap().to_string())
        .collect()
}

struct Desk {
    editor: Editor,
    registry: Registry,
    root: std::path::PathBuf,
}

impl Desk {
    fn new(test: &str, manifest: &str) -> Self {
        let root = std::env::temp_dir().join(format!("cy-identity-{test}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&root);
        std::fs::create_dir_all(&root).unwrap();
        std::fs::write(root.join("project.json"), manifest).unwrap();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        Self {
            editor: Editor::default().with_project(ProjectService::new(&root)),
            registry,
            root,
        }
    }

    fn set(&mut self, key: &str, value: &str) -> Result<()> {
        self.set_within(&Scope::unrestricted(), key, value)
    }

    fn set_within(&mut self, scope: &Scope, key: &str, value: &str) -> Result<()> {
        let arguments = Arguments::new()
            .with("key", Value::Text(key.into()))
            .with("value", Value::Text(value.into()));
        self.editor
            .invoke(&self.registry, "settings.set-text", scope, &arguments)
            .map(|_| ())
    }

    fn reset(&mut self, key: &str) {
        let arguments = Arguments::new().with("key", Value::Text(key.into()));
        self.editor
            .invoke(
                &self.registry,
                "settings.reset",
                &Scope::unrestricted(),
                &arguments,
            )
            .unwrap();
    }

    fn manifest(&self) -> String {
        std::fs::read_to_string(self.root.join("project.json")).unwrap()
    }

    fn shown(&self, key: &str) -> String {
        self.editor
            .settings
            .effective(key, "linux")
            .unwrap()
            .entry_text()
    }

    fn icon(&self, name: &str, width: u32, height: u32) {
        image::RgbaImage::new(width, height)
            .save_with_format(self.root.join(name), image::ImageFormat::Png)
            .unwrap();
    }
}

impl Drop for Desk {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.root);
    }
}

#[test]
fn the_packagers_cases_are_taken_and_refused_here_too() {
    for name in cases("names", "taken") {
        assert_eq!(name_problem(&name), None, "{name:?}");
    }
    for name in cases("names", "refused") {
        assert!(name_problem(&name).is_some(), "{name:?} was taken");
    }
    for version in cases("versions", "taken") {
        assert_eq!(version_problem(&version), None, "{version:?}");
    }
    for version in cases("versions", "refused") {
        assert!(version_problem(&version).is_some(), "{version:?} was taken");
    }
}

#[test]
fn setting_the_name_changes_the_manifest_and_nothing_else_in_it() {
    let mut desk = Desk::new("name", PLAIN);
    assert_eq!(desk.shown("project.name"), "Yard");
    desk.set("project.name", "My Game").unwrap();
    assert_eq!(desk.manifest(), PLAIN.replace("Yard", "My Game"));
    assert_eq!(desk.shown("project.name"), "My Game");

    let reopened = Editor::default().with_project(ProjectService::new(&desk.root));
    assert_eq!(
        reopened.settings.project_value("project.name"),
        Some(&SettingValue::Text("My Game".into()))
    );
}

#[test]
fn a_validated_manifest_keeps_its_shape() {
    let mut desk = Desk::new("graph", GRAPH);
    assert_eq!(desk.shown("project.version"), "1.0.0");
    desk.set("project.version", "1.1.0").unwrap();
    assert_eq!(desk.manifest(), GRAPH.replace("1.0.0", "1.1.0"));
    desk.icon("icon.png", 64, 64);
    desk.set("project.icon", "icon.png").unwrap();
    let document = parse(&desk.manifest()).unwrap();
    assert_eq!(
        document.get("project").get("icon").as_text(),
        Some("icon.png")
    );
    assert!(document.get("icon").is_null());
}

#[test]
fn a_refused_value_leaves_the_file_and_the_setting_as_they_were() {
    let mut desk = Desk::new("refused", PLAIN);
    desk.icon("wide.png", 64, 32);
    desk.icon("odd.png", 100, 100);
    std::fs::write(desk.root.join("notes.png"), "not a picture").unwrap();
    for (key, value, why) in [
        ("project.name", "Half: Life", "':'"),
        ("project.version", "one", "three numbers"),
        ("project.icon", "gone.png", "no such file"),
        ("project.icon", "../icon.png", "file of the project"),
        ("project.icon", "wide.png", "64x32"),
        ("project.icon", "odd.png", "100x100"),
        ("project.icon", "notes.png", "PNG"),
    ] {
        let refused = desk.set(key, value).unwrap_err().to_string();
        assert!(refused.contains(why), "{key} = {value}: {refused}");
    }
    assert_eq!(desk.manifest(), PLAIN);
    assert_eq!(desk.shown("project.name"), "Yard");
}

#[test]
fn an_emptied_or_reset_member_leaves_the_manifest() {
    let mut desk = Desk::new("reset", PLAIN);
    desk.set("project.version", "1.2.0").unwrap();
    assert!(desk.manifest().contains("\"version\": \"1.2.0\""));
    desk.set("project.version", "").unwrap();
    assert_eq!(desk.manifest(), PLAIN);
    desk.reset("project.name");
    assert_eq!(
        desk.manifest(),
        PLAIN.replace("\"name\": \"Yard\",\n  ", "")
    );
    assert_eq!(desk.shown("project.name"), "untitled");
}

#[test]
fn a_platform_has_no_name_of_its_own() {
    let mut desk = Desk::new("platform", PLAIN);
    let arguments = Arguments::new()
        .with("key", Value::Text("project.name".into()))
        .with("value", Value::Text("Mine".into()))
        .with("platform", Value::Text("linux".into()));
    let refused = desk
        .editor
        .invoke(
            &desk.registry,
            "settings.set-text",
            &Scope::unrestricted(),
            &arguments,
        )
        .unwrap_err();
    assert!(refused.to_string().contains("one name"), "{refused}");
    assert_eq!(desk.shown("project.name"), "Yard");
}

#[test]
fn a_folder_that_declares_no_project_is_given_no_name() {
    let mut desk = Desk::new("undeclared", PLAIN);
    std::fs::remove_file(desk.root.join("project.json")).unwrap();
    assert!(desk.set("project.name", "Mine").is_err());
    desk.reset("project.name");
    assert_eq!(desk.shown("project.name"), "untitled");
}

#[test]
fn a_connection_kept_to_other_folders_cannot_rename_the_project() {
    let mut desk = Desk::new("scope", PLAIN);
    let mut scope = Scope::unrestricted();
    scope.directories = vec!["game/".into()];
    let refused = desk
        .set_within(&scope, "project.name", "Mine")
        .unwrap_err()
        .to_string();
    assert!(refused.contains("scope"), "{refused}");
    assert_eq!(desk.manifest(), PLAIN);
}
