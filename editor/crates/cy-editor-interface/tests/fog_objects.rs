// SPDX-License-Identifier: MIT
//! The fog inspector and the hosted viewport share one saved world: what the commands create and the
//! inspector edits is, byte for byte, the world `unit.editor_fog_settings` reads.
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
fn the_inspector_saves_the_fog_world_the_viewport_reads() {
    let mut editor = Editor::default();
    let mut commands = Registry::new();
    builtin::register(&mut commands).unwrap();
    let id = editor.open_document("worlds/fog.cyworld").unwrap();
    let scope = Scope::unrestricted();
    editor
        .invoke(&commands, "scene.create-fog", &scope, &Arguments::new())
        .unwrap();
    edit(
        &mut editor,
        &[
            ("visibility_metres", Value::Float(150.0)),
            ("base_height_metres", Value::Float(-2.0)),
            ("falloff_height_metres", Value::Float(12.0)),
            ("albedo.b", Value::Float(1.0)),
            ("anisotropy", Value::Float(0.75)),
            ("noise_strength", Value::Float(0.75)),
            ("noise_scale_metres", Value::Float(16.0)),
            ("noise_speed", Value::Float(0.5)),
            ("max_distance_metres", Value::Float(300.0)),
            ("quality", Value::Text("high".into())),
        ],
    );
    editor
        .invoke(
            &commands,
            "scene.create-fog-volume",
            &scope,
            &Arguments::new()
                .with("shape", Value::Text("cone".into()))
                .with("at", Value::Vec3([3.0, 4.0, -5.0]))
                .with("size", Value::Vec3([6.0, 8.0, 6.0])),
        )
        .unwrap();
    edit(
        &mut editor,
        &[
            ("edge_metres", Value::Float(0.25)),
            ("emission.g", Value::Float(50.0)),
            ("noise_strength", Value::Float(0.5)),
            ("noise_scale_metres", Value::Float(2.0)),
        ],
    );
    let saved = worldfile::write_world(editor.documents.get(id).unwrap());
    let mut reopened = Document::new("worlds/fog.cyworld");
    worldfile::load(&saved, &mut reopened, Actor::human("test")).unwrap();
    assert_eq!(reopened.content().node_count(), 2);
    let expected = include_str!(
        "../../../../samples/05b-editor-window/runtime/tests/data/fog_objects.cyworld"
    );
    assert_eq!(
        worldfile::write_world(&reopened),
        expected.replace("\r\n", "\n")
    );
}
