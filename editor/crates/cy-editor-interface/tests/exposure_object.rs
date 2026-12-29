// SPDX-License-Identifier: MIT
//! The exposure's inspector and the hosted viewport share one saved world: what the command creates and
//! the inspector edits is, byte for byte, the world `unit.editor_exposure_settings` reads.
use cy_editor_commands::{Arguments, Registry, Scope};
use cy_editor_core::{Actor, value::Value};
use cy_editor_documents::Document;
use cy_editor_interface::inspector::GeneratedInspector;
use cy_editor_reflection::Catalogue;
use cy_editor_services::{Editor, builtin, worldfile};

fn edit(editor: &mut Editor, values: &[(&str, Value)]) {
    let id = editor.workspace.active().unwrap();
    let catalogue = Catalogue::of_document(editor.documents.get(id).unwrap().schema());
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
fn the_inspector_saves_the_exposure_the_viewport_reads() {
    let mut editor = Editor::default();
    let mut commands = Registry::new();
    builtin::register(&mut commands).unwrap();
    let id = editor.open_document("worlds/exposure.cyworld").unwrap();
    editor
        .invoke(
            &commands,
            "scene.create-exposure",
            &Scope::unrestricted(),
            &Arguments::new(),
        )
        .unwrap();
    edit(
        &mut editor,
        &[
            ("mode", Value::Text("automatic".into())),
            ("ev100", Value::Float(4.5)),
            ("sky_stops", Value::Float(-12.0)),
            ("compensation_stops", Value::Float(0.75)),
            ("min_ev100", Value::Float(2.0)),
            ("max_ev100", Value::Float(12.0)),
            ("brightening_per_second", Value::Float(4.0)),
            ("darkening_per_second", Value::Float(0.5)),
        ],
    );
    let saved = worldfile::write_world(editor.documents.get(id).unwrap());
    let mut reopened = Document::new("worlds/exposure.cyworld");
    worldfile::load(&saved, &mut reopened, Actor::human("test")).unwrap();
    assert_eq!(reopened.content().node_count(), 1);
    let expected = include_str!(
        "../../../../samples/05b-editor-window/runtime/tests/data/exposure_object.cyworld"
    );
    assert_eq!(
        worldfile::write_world(&reopened),
        expected.replace("\r\n", "\n")
    );
}
