// SPDX-License-Identifier: MIT
//! The bloom's inspector and the hosted viewport share one saved world: what the command creates and
//! the inspector edits is, byte for byte, the world `unit.editor_bloom_settings` reads.
use cy_editor_commands::{Arguments, Registry, Scope};
use cy_editor_core::{Actor, value::Value};
use cy_editor_documents::Document;
use cy_editor_interface::inspector::{GeneratedInspector, engine_overrides};
use cy_editor_reflection::Catalogue;
use cy_editor_services::{Editor, builtin, worldfile};

fn edit(editor: &mut Editor, values: &[(&str, Value)]) {
    let id = editor.workspace.active().unwrap();
    let catalogue = Catalogue::of_document(editor.documents.get(id).unwrap().schema())
        .with_overrides(&engine_overrides());
    let mut inspector = GeneratedInspector::with_catalogue(catalogue);
    for (name, value) in values {
        inspector.refresh(editor);
        let row = inspector
            .rows()
            .into_iter()
            .find(|row| row.name == *name)
            .unwrap_or_else(|| panic!("the inspector shows no {name}"));
        assert!(row.writable);
        inspector.begin_edit(row.component, row.field, value.clone());
        assert_eq!(inspector.commit_edit(editor).unwrap(), 1);
    }
}

#[test]
fn the_inspector_saves_the_bloom_the_viewport_reads() {
    let mut editor = Editor::default();
    let mut commands = Registry::new();
    builtin::register(&mut commands).unwrap();
    let id = editor.open_document("worlds/bloom.cyworld").unwrap();
    editor
        .invoke(
            &commands,
            "scene.create-bloom",
            &Scope::unrestricted(),
            &Arguments::new(),
        )
        .unwrap();
    edit(
        &mut editor,
        &[
            ("intensity", Value::Float(0.25)),
            ("threshold_stops", Value::Float(1.5)),
            ("scatter", Value::Float(0.5)),
        ],
    );
    let saved = worldfile::write_world(editor.documents.get(id).unwrap());
    let mut reopened = Document::new("worlds/bloom.cyworld");
    worldfile::load(&saved, &mut reopened, Actor::human("test")).unwrap();
    assert_eq!(reopened.content().node_count(), 1);
    let expected = include_str!(
        "../../../../samples/05b-editor-window/runtime/tests/data/bloom_object.cyworld"
    );
    assert_eq!(
        worldfile::write_world(&reopened),
        expected.replace("\r\n", "\n")
    );

    let catalogue = Catalogue::of_document(editor.documents.get(id).unwrap().schema())
        .with_overrides(&engine_overrides());
    let mut inspector = GeneratedInspector::with_catalogue(catalogue);
    inspector.refresh(&editor);
    let row = |name: &str| {
        let rows = inspector.rows();
        rows.into_iter()
            .find(|row| row.name == name)
            .unwrap()
            .clone()
    };
    let intensity = row("intensity");
    let range = intensity.range.unwrap();
    assert_eq!((range.minimum, range.maximum), (0.0, 1.0));
    assert!(intensity.tooltip.contains("threshold"));
    assert_eq!(row("enabled").range, None);
    inspector.begin_edit(intensity.component, intensity.field, Value::Float(3.0));
    let refused = inspector.commit_edit(&mut editor).unwrap_err();
    assert!(refused.to_string().contains("0 to 1"), "{refused}");
    assert_eq!(
        worldfile::write_world(editor.documents.get(id).unwrap()),
        saved
    );
}
