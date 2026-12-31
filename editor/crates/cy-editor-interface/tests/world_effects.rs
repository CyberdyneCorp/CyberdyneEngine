// SPDX-License-Identifier: MIT
//! The effects of a world (`cy_editor_services::scene_effects`) and the engine share one saved world:
//! what the commands create and the inspector edits is, byte for byte, the world that
//! `unit.editor_effect_settings` reads.
use cy_editor_commands::{Arguments, Registry, Scope};
use cy_editor_core::{Actor, value::Value};
use cy_editor_documents::Document;
use cy_editor_interface::inspector::{GeneratedInspector, engine_overrides};
use cy_editor_reflection::Catalogue;
use cy_editor_services::{Editor, builtin, worldfile};

/// Each effect's command, and what the inspector then sets.
const EFFECTS: [(&str, &[(&str, f32)]); 8] = [
    (
        "scene.create-ambient-occlusion",
        &[("radius", 0.75), ("strength", 1.5)],
    ),
    (
        "scene.create-contact-shadows",
        &[("length", 0.25), ("strength", 0.5)],
    ),
    (
        "scene.create-decal",
        &[
            ("colour.r", 0.5),
            ("colour.g", 0.25),
            ("colour.b", 0.125),
            ("roughness", 0.5),
            ("opacity", 0.75),
            ("fade_angle", 45.0),
            ("distance_metres", 60.0),
        ],
    ),
    (
        "scene.create-colour-grading",
        &[
            ("warmth", 0.25),
            ("tint", -0.125),
            ("contrast", 1.25),
            ("saturation", 0.75),
            ("lift.b", 0.0625),
            ("gamma.g", 1.5),
            ("gain.r", 1.125),
            ("vignette", 0.5),
            ("vignette_softness", 0.75),
            ("grain", 0.5),
        ],
    ),
    (
        "scene.create-upscaling",
        &[("scale", 0.625), ("sharpness", 0.75)],
    ),
    ("scene.create-camera", &[]),
    (
        "scene.add-depth-of-field",
        &[("focus_distance", 7.5), ("blur", 1.5)],
    ),
    (
        "scene.add-motion-blur",
        &[("amount", 0.25), ("camera", 0.5)],
    ),
];

fn inspector_of(editor: &Editor) -> GeneratedInspector {
    let id = editor.workspace.active().unwrap();
    let catalogue = Catalogue::of_document(editor.documents.get(id).unwrap().schema())
        .with_overrides(&engine_overrides());
    let mut inspector = GeneratedInspector::with_catalogue(catalogue);
    inspector.refresh(editor);
    inspector
}

fn edit(editor: &mut Editor, name: &str, value: Value) -> cy_editor_core::problem::Result<usize> {
    let mut inspector = inspector_of(editor);
    let row = inspector
        .rows()
        .into_iter()
        .find(|row| row.name == name)
        .unwrap_or_else(|| panic!("the inspector shows no {name}"));
    assert!(row.writable);
    assert!(row.range.is_some() && !row.tooltip.is_empty(), "{name}");
    inspector.begin_edit(row.component, row.field, value);
    inspector.commit_edit(editor)
}

#[test]
fn the_inspector_saves_the_effects_the_engine_reads() {
    let mut editor = Editor::default();
    let mut commands = Registry::new();
    builtin::register(&mut commands).unwrap();
    let id = editor.open_document("worlds/effects.cyworld").unwrap();
    for (command, fields) in EFFECTS {
        editor
            .invoke(
                &commands,
                command,
                &Scope::unrestricted(),
                &Arguments::new(),
            )
            .unwrap();
        for (name, value) in fields {
            assert_eq!(edit(&mut editor, name, Value::Float(*value)).unwrap(), 1);
            let refused = edit(&mut editor, name, Value::Float(100_000.0));
            assert!(refused.is_err(), "{command}: {name} takes any number");
        }
    }
    let saved = worldfile::write_world(editor.documents.get(id).unwrap());
    let mut reopened = Document::new("worlds/effects.cyworld");
    worldfile::load(&saved, &mut reopened, Actor::human("test")).unwrap();
    // Those of a camera are on its own object.
    assert_eq!(reopened.content().node_count(), EFFECTS.len() - 2);
    let expected = include_str!(
        "../../../../samples/05b-editor-window/runtime/tests/data/world_effects.cyworld"
    );
    assert_eq!(
        worldfile::write_world(&reopened),
        expected.replace("\r\n", "\n")
    );
}
