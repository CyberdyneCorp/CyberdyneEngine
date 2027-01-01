// SPDX-License-Identifier: MIT
//! A river's inspector and the hosted viewport share one saved world: what the command creates and
//! the inspector edits is, byte for byte, the world `unit.editor_water_settings` reads.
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
fn the_inspector_saves_the_river_the_viewport_reads() {
    let mut editor = Editor::default();
    let mut commands = Registry::new();
    builtin::register(&mut commands).unwrap();
    let id = editor.open_document("worlds/river.cyworld").unwrap();
    editor
        .invoke(
            &commands,
            "scene.create-river",
            &Scope::unrestricted(),
            &Arguments::new().with(
                "points",
                Value::Text("10 5 20 4 1 1; 40 4 20 6.5 0.75 2; 60 3 60 8 1 1.5".into()),
            ),
        )
        .unwrap();
    edit(
        &mut editor,
        &[
            ("translation", Value::Vec3([100.0, 2.0, 200.0])),
            ("clarity_metres", Value::Float(3.0)),
            ("silt", Value::Float(0.5)),
            ("ripples", Value::Float(0.75)),
            ("foam", Value::Float(0.25)),
            ("caustic_strength", Value::Float(1.5)),
        ],
    );
    let saved = worldfile::write_world(editor.documents.get(id).unwrap());
    let mut reopened = Document::new("worlds/river.cyworld");
    worldfile::load(&saved, &mut reopened, Actor::human("test")).unwrap();
    assert_eq!(reopened.content().node_count(), 1);
    let expected = include_str!(
        "../../../../samples/05b-editor-window/runtime/tests/data/river_object.cyworld"
    );
    assert_eq!(
        worldfile::write_world(&reopened),
        expected.replace("\r\n", "\n")
    );
}
