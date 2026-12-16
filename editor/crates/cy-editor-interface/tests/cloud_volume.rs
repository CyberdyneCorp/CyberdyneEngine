// SPDX-License-Identifier: MIT
//! Verify that the cloud inspector and the hosted viewport share the same saved world.
use cy_editor_commands::{Arguments, Registry, Scope};
use cy_editor_core::{Actor, value::Value};
use cy_editor_documents::Document;
use cy_editor_interface::inspector::GeneratedInspector;
use cy_editor_reflection::Catalogue;
use cy_editor_services::{Editor, builtin, worldfile};

#[test]
fn the_inspector_saves_the_cloud_world_used_by_the_viewport() {
    let mut editor = Editor::default();
    let mut commands = Registry::new();
    builtin::register(&mut commands).unwrap();
    let id = editor.open_document("worlds/clouds.cyworld").unwrap();
    for preset in ["few", "overcast"] {
        editor
            .invoke(
                &commands,
                "scene.create-clouds",
                &Scope::unrestricted(),
                &Arguments::new().with("cover", Value::Text(preset.into())),
            )
            .unwrap();
    }
    let catalogue = Catalogue::of_document(editor.documents.get(id).unwrap().schema());
    let mut inspector = GeneratedInspector::with_catalogue(catalogue);
    for (name, value) in [
        ("quality", Value::Text("cinematic".into())),
        ("override_coverage", Value::Bool(true)),
        ("coverage", Value::Float(0.875)),
        ("self_shadow", Value::Text("defined".into())),
    ] {
        inspector.refresh(&editor);
        let row = inspector
            .rows()
            .into_iter()
            .find(|r| r.name == name)
            .unwrap();
        assert!(row.writable);
        inspector.begin_edit(row.component, row.field, value);
        assert_eq!(inspector.commit_edit(&mut editor).unwrap(), 1);
    }
    let saved = worldfile::write_world(editor.documents.get(id).unwrap());
    let mut reopened = Document::new("worlds/clouds.cyworld");
    worldfile::load(&saved, &mut reopened, Actor::human("test")).unwrap();
    assert_eq!(reopened.content().node_count(), 1);
    let expected = include_str!(
        "../../../../samples/05b-editor-window/runtime/tests/data/cloud_volume.cyworld"
    );
    assert_eq!(
        worldfile::write_world(&reopened),
        expected.replace("\r\n", "\n")
    );
}
