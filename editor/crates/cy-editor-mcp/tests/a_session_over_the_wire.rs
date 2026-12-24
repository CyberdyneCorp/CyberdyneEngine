//! One agent, one editor, and the whole authoring loop over the protocol. M5.5 task 3.1.
//!
//! Driven as bytes on both sides rather than by calling the server's methods, because the claims
//! here are about the **wire**: that a tool list is the registry, that a call produces a
//! transaction, that a refusal teaches, and that an image comes back as an image. A test that called
//! `dispatch` directly would prove the projection and nothing about the protocol.

use std::sync::{Arc, Mutex};

use cy_editor_agent::budget::Budget;
use cy_editor_agent::session::{AgentIdentity, AgentSession, RefuseEverything};
use cy_editor_commands::metadata::EffectClass;
use cy_editor_commands::registry::Registry;
use cy_editor_commands::scope::{DocumentScope, Scope};
use cy_editor_core::Actor;
use cy_editor_core::codec::Writer;
use cy_editor_mcp::json::{Json, parse};
use cy_editor_mcp::{McpServer, PROTOCOL_VERSION, serve};
use cy_editor_protocol::{Message, ServiceEventKind, Session, read_frame, write_frame};
use cy_editor_services::backend::MaterialRequestState;
use cy_editor_services::editor::Editor;
use cy_editor_services::notifications::NotificationService;
use cy_editor_services::project::ProjectService;
use cy_editor_services::runtime::RuntimeSession;
use cy_editor_viewport::state::ViewState;
use cy_editor_viewport::transport::{
    FrameImage, Mailbox, MailboxTransport, PresentedFrame, TransportKind,
};

/// A writer a test can read back, shared with the server that writes into it.
#[derive(Clone, Default)]
struct Sink(Arc<Mutex<Vec<u8>>>);

impl std::io::Write for Sink {
    fn write(&mut self, bytes: &[u8]) -> std::io::Result<usize> {
        self.0
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
            .extend_from_slice(bytes);
        Ok(bytes.len())
    }

    fn flush(&mut self) -> std::io::Result<()> {
        Ok(())
    }
}

impl Sink {
    /// Every reply, decoded, in the order they were written.
    fn replies(&self) -> Vec<Json> {
        let held = self
            .0
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        String::from_utf8_lossy(&held)
            .lines()
            .filter(|line| !line.trim().is_empty())
            .map(|line| parse(line).expect("every line this server writes is JSON"))
            .collect()
    }
}

/// A directory that removes itself.
struct Sandbox(std::path::PathBuf);

impl Sandbox {
    fn new(name: &str) -> Self {
        let unique = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .map_or(0, |elapsed| elapsed.as_nanos());
        let path =
            std::env::temp_dir().join(format!("cy-mcp-{name}-{}-{unique}", std::process::id()));
        std::fs::create_dir_all(path.join("game")).expect("a writable temporary directory");
        Self(path)
    }
}

impl Drop for Sandbox {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn registry() -> Registry {
    let mut registry = Registry::new();
    cy_editor_services::builtin::register(&mut registry)
        .expect("the built-in commands satisfy their own metadata");
    cy_editor_interface::specialised::material_authoring_commands::register(&mut registry)
        .expect("material graph commands satisfy their metadata");
    cy_editor_interface::specialised::vfx_authoring_commands::register(&mut registry)
        .expect("VFX graph commands satisfy their metadata");
    cy_editor_interface::specialised::script_authoring_commands::register(&mut registry)
        .expect("gameplay graph commands satisfy their metadata");
    cy_editor_interface::specialised::animation_authoring_commands::register(&mut registry)
        .expect("animation graph commands satisfy their metadata");
    registry
}

fn session() -> AgentSession {
    AgentSession::new(
        AgentIdentity {
            agent: "claude".to_string(),
            session: "s-1".to_string(),
        },
        "compose the opening scene",
        Scope::new(
            "authoring",
            DocumentScope::All,
            [EffectClass::Read, EffectClass::ReversibleMutation],
        )
        .with_directory("game/"),
        Budget::default(),
        "r-1",
        0,
    )
}

/// Run a whole conversation and hand back what the server said.
fn converse(lines: &[&str], editor: &mut Editor) -> Vec<Json> {
    let sink = Sink::default();
    let mut server = McpServer::new(sink.clone(), session());
    let script = lines.join("\n");
    serve(
        script.as_bytes(),
        &mut server,
        editor,
        &registry(),
        &mut RefuseEverything,
    )
    .expect("the conversation runs to the end of the input");
    sink.replies()
}

/// `converse`, with the agent's write scope granted `directory` instead of `game/`.
fn converse_within(lines: &[&str], editor: &mut Editor, directory: &str) -> Vec<Json> {
    let sink = Sink::default();
    let session = AgentSession::new(
        AgentIdentity {
            agent: "author".to_string(),
            session: "s-1".to_string(),
        },
        "author a reusable VFX module",
        Scope::new(
            "authoring",
            DocumentScope::All,
            [EffectClass::Read, EffectClass::ReversibleMutation],
        )
        .with_directory(directory),
        Budget::default(),
        "r-1",
        0,
    );
    let mut server = McpServer::new(sink.clone(), session);
    let script = lines.join("\n");
    serve(
        script.as_bytes(),
        &mut server,
        editor,
        &registry(),
        &mut RefuseEverything,
    )
    .expect("the conversation runs to the end of the input");
    sink.replies()
}

/// Give the editor a catalogue through the same backend request/response path as the engine.
fn install_vfx_stage_catalogue(editor: &mut Editor) -> (std::io::PipeReader, std::io::PipeWriter) {
    let (editor_reader, mut runtime_writer) = std::io::pipe().unwrap();
    let (mut runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));

    let mut vfx = Writer::new();
    vfx.u32(2);
    vfx.u32(2);
    vfx.u32(4);
    for (identity, name, pin, direction, property) in [
        (1001, "vfx.constant", "out", 1, "value"),
        (1002, "vfx.parameter", "out", 1, "parameter"),
        (1029, "vfx.set_attribute", "value", 0, "attribute"),
        (1031, "vfx.spawn_count", "value", 0, ""),
    ] {
        vfx.u32(identity);
        vfx.u32(1);
        vfx.text(name);
        vfx.u32(1);
        vfx.u32(1);
        vfx.u8(direction);
        vfx.text(pin);
        vfx.text("value");
        if property.is_empty() {
            vfx.u32(0);
        } else {
            vfx.u32(1);
            vfx.u32(1);
            vfx.u8(0);
            vfx.text(property);
            vfx.text(if property == "value" { "0" } else { "" });
            vfx.text(property);
            vfx.text(if property == "value" {
                "vfx-literal"
            } else {
                "identifier"
            });
            vfx.text("");
            vfx.u32(0);
            vfx.text("compile");
            vfx.text("vfx");
            vfx.u64(0);
            vfx.u8(0);
            vfx.u8(0);
            for _ in 0..3 {
                vfx.f64(0.0);
            }
        }
    }
    for (operation, payload) in [
        ("material.catalogue.get", material_edit_catalogue()),
        ("vfx.catalogue.get", vfx.finish()),
    ] {
        assert!(editor.backend.maintain(&editor.runtime).is_none());
        let request = Message::decode(&read_frame(&mut runtime_reader).unwrap().unwrap()).unwrap();
        let Message::ServiceRequest {
            request,
            operation: actual,
            ..
        } = request
        else {
            panic!("catalogue discovery must use a service request");
        };
        assert_eq!(actual, operation);
        write_frame(
            &mut runtime_writer,
            &Message::ServiceEvent {
                request,
                kind: ServiceEventKind::Completed,
                schema_version: 1,
                payload,
            }
            .encode(),
        )
        .unwrap();
        let mut notifications = NotificationService::new();
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        let received = |editor: &Editor| {
            if operation == "material.catalogue.get" {
                editor.backend.material_catalogue().is_some()
            } else {
                editor.backend.vfx_catalogue().is_some()
            }
        };
        while !received(editor) && std::time::Instant::now() < deadline {
            for event in editor.runtime.pump(&mut notifications) {
                assert!(editor.backend.accept(&event).is_none());
            }
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        assert!(received(editor), "{operation} must arrive from the runtime");
    }
    assert!(editor.backend.vfx_catalogue().is_some());
    (runtime_reader, runtime_writer)
}

fn material_edit_catalogue() -> Vec<u8> {
    let mut material = Writer::new();
    material.u32(1);
    material.u32(1);
    material.u32(2);
    material.u32(42);
    material.u32(3);
    material.text("material.constant");
    material.u32(1);
    material.u32(9);
    material.u8(1);
    material.text("out");
    material.text("value");
    material.u32(1);
    material.u32(2);
    material.u8(2);
    material.text("value");
    material.text("0");
    material.text("");
    material.text("Constant value");
    material.u32(43);
    material.u32(3);
    material.text("material.sink");
    material.u32(1);
    material.u32(10);
    material.u8(0);
    material.text("in");
    material.text("value");
    material.u32(0);
    material.finish()
}

/// The `result` of the nth reply.
fn result(replies: &[Json], index: usize) -> &Json {
    replies
        .get(index)
        .unwrap_or_else(|| panic!("no reply {index}; there were {}", replies.len()))
        .get("result")
}

const INITIALIZE: &str =
    r#"{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}}"#;

#[test]
fn a_client_is_told_what_this_server_is_and_what_it_can_do() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(&[INITIALIZE], &mut editor);
    let announced = result(&replies, 0);
    assert_eq!(
        announced.get("protocolVersion").as_text().unwrap(),
        PROTOCOL_VERSION
    );
    assert_eq!(
        announced.get("serverInfo").get("name").as_text().unwrap(),
        cy_editor_mcp::SERVER_NAME
    );
    assert!(!announced.get("capabilities").get("tools").is_null());
    assert!(!announced.get("capabilities").get("resources").is_null());
    // The instructions tell an agent to LOOK, which is what makes the loop authoring rather than
    // data entry — `design.md` §3.
    assert!(
        announced
            .get("instructions")
            .as_text()
            .unwrap()
            .contains("viewport:"),
    );
}

#[test]
fn calling_a_tool_before_initialising_is_refused_with_what_to_do() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[r#"{"jsonrpc":"2.0","id":9,"method":"tools/list"}"#],
        &mut editor,
    );
    assert_eq!(
        replies[0].get("error").get("data").get("remedy").as_text(),
        Some("send initialize first, and read the protocol version it answers with")
    );
}

#[test]
fn the_tool_list_is_the_registry_and_carries_every_effect_class() {
    // "Every registered command SHALL be exposed as a tool, automatically" — so the count is the
    // registry's count, and a hand-written entry would make these two disagree.
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#,
        ],
        &mut editor,
    );
    let tools = match result(&replies, 1).get("tools") {
        Json::Array(items) => items.clone(),
        other => panic!("tools is not an array: {other:?}"),
    };
    assert_eq!(tools.len(), registry().len());

    let create = tools
        .iter()
        .find(|tool| tool.get("name").as_text() == Some("scene.create-entity"))
        .expect("the command a menu registered is a tool with no further work");
    let description = create.get("description").as_text().unwrap();
    assert!(
        description.contains("reversible-mutation"),
        "each tool states its effect class before it is invoked: {description}"
    );
    assert!(description.contains("undo reverses it"), "{description}");
    assert_eq!(
        create.get("inputSchema").get("type").as_text(),
        Some("object")
    );

    // A command that computes its class says so, so an agent does not budget its confirmations
    // against the worst case.
    let write = tools
        .iter()
        .find(|tool| tool.get("name").as_text() == Some("source.write"))
        .expect("source.write is registered");
    assert!(
        write
            .get("description")
            .as_text()
            .unwrap()
            .contains("at most"),
        "{:?}",
        write.get("description")
    );
    // And its typed parameters became a schema, generated from the command's own metadata.
    let path = write.get("inputSchema").get("properties").get("path");
    assert_eq!(path.get("type").as_text(), Some("string"));
    assert!(
        path.get("description")
            .as_text()
            .unwrap()
            .contains("project-relative"),
    );
    for command in [
        "asset.import",
        "asset.import-external",
        "asset.place",
        "asset.assign",
    ] {
        assert!(
            tools
                .iter()
                .any(|tool| tool.get("name").as_text() == Some(command)),
            "{command} is projected from the same registry onto MCP"
        );
    }
}

#[test]
fn vfx_preview_controls_and_status_are_projected_over_mcp() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.preview.status","arguments":{}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.preview.control","arguments":{"action":"invalid"}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.preview.load","arguments":{"source":"invalid"}}}"#,
        ],
        &mut editor,
    );
    let Json::Array(tools) = result(&replies, 1).get("tools") else {
        panic!("tools/list must contain the registry projection");
    };
    for command in [
        "vfx.preview.load",
        "vfx.preview.control",
        "vfx.preview.step",
        "vfx.preview.parameter.set",
        "vfx.preview.status",
    ] {
        assert!(
            tools
                .iter()
                .any(|tool| tool.get("name").as_text() == Some(command)),
            "{command} must be available over MCP"
        );
    }
    let status = result(&replies, 2).get("content");
    let Json::Array(content) = status else {
        panic!("status must be tool content");
    };
    assert!(
        content[0]
            .get("text")
            .as_text()
            .unwrap()
            .contains("pending = false")
    );
    for (index, diagnostic) in [(3, "action must be"), (4, "expected cyvfxdoc 1")] {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(true));
        let Json::Array(content) = result(&replies, index).get("content") else {
            panic!("refusal must be tool content");
        };
        assert!(
            content[0]
                .get("text")
                .as_text()
                .unwrap()
                .contains(diagnostic)
        );
    }
}

#[test]
fn vfx_hierarchy_and_parameter_edits_use_the_same_undo_history_over_mcp() {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    let sandbox = Sandbox::new("vfx-authoring");
    let reference = "game/sparks.cyvfxdoc";
    let original = VfxDocument::new("sparks").unwrap().encode_text().unwrap();
    std::fs::write(sandbox.0.join(reference), &original).unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.parameter.set","arguments":{"reference":"game/sparks.cyvfxdoc","name":"speed","kind":"float","values":[2,0,0,0],"exposed":true}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.node.add","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","node_type":"vfx.constant","x":12,"y":30}}}"#,
        ],
        &mut editor,
    );
    for index in [1, 2] {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    assert_eq!(result(&replies, 3).get("isError"), &Json::Bool(true));
    let Json::Array(content) = result(&replies, 3).get("content") else {
        panic!("a missing catalogue must explain the refusal");
    };
    assert!(
        content[0]
            .get("text")
            .as_text()
            .unwrap()
            .contains("engine VFX node catalogue is unavailable")
    );
    let saved =
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap();
    assert_eq!(saved.emitters[0].name, "embers");
    assert_eq!(saved.parameters[0].value[0].to_bits(), 2.0_f32.to_bits());
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let after_undo =
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap();
    assert_eq!(after_undo.emitters[0].name, "embers");
    assert!(after_undo.parameters.is_empty());
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join(reference)).unwrap(),
        saved.encode_text().unwrap()
    );
    assert_eq!(
        editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap()
            .history()
            .entries()
            .len(),
        2
    );
}

fn vertex_material_sources() -> (String, String) {
    let mut source = include_str!(
        "../../../../samples/05b-editor-window/project/materials/copper_clay.cymatcanvas"
    )
    .replace("material copper_clay", "material sway");
    source.push_str("node 5 material.constant\n");
    source.push_str("prop 5 type float3\n");
    source.push_str("prop 5 value 0 0.25 0 0\n");
    source.push_str("node 6 material.vertex_output\n");
    source.push_str("link 5 out 6 offset\n");
    let graph =
        include_str!("../../../../samples/05b-editor-window/project/materials/copper_clay.cygraph")
            .replace("graph \"copper_clay\"", "graph \"sway\"")
            .replace(
                "link 1 \"out\" -> 3 \"colour\"",
                concat!(
                    "node 5 \"material.constant\" v1 {\n",
                    "    prop \"type\" : \"name\" = \"float3\"\n",
                    "    prop \"value\" : \"vec4\" = (0, 0.25, 0, 0, 0)\n",
                    "}\nnode 6 \"material.vertex_output\" v1 {\n}\n",
                    "link 5 \"out\" -> 6 \"offset\"\n",
                    "link 1 \"out\" -> 3 \"colour\""
                ),
            );
    (source, graph)
}

fn material_graph_call(id: u32, name: &str, reference: &str, source: &str) -> String {
    Json::object([
        ("jsonrpc", Json::text("2.0")),
        ("id", Json::Number(f64::from(id))),
        ("method", Json::text("tools/call")),
        (
            "params",
            Json::object([
                ("name", Json::text(name)),
                (
                    "arguments",
                    Json::object([
                        ("reference", Json::text(reference)),
                        ("source", Json::text(source)),
                    ]),
                ),
            ]),
        ),
    ])
    .render()
}

#[test]
fn material_node_add_uses_engine_catalogue_and_undoes_over_mcp() {
    let sandbox = Sandbox::new("material-node-add");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let (mut runtime_reader, mut runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let reference = "game/sway.cygraph";
    let source = "cymatcanvas 1\nmaterial sway\n";
    let graph = "cygraph 1\ngraph \"sway\" version 1\ncapability\ndeterministic true\n";
    let save = material_graph_call(2, "material.graph.save", reference, source);
    assert_eq!(
        result(&converse(&[INITIALIZE, &save], &mut editor), 1).get("isError"),
        &Json::Bool(false)
    );
    reply_material_author(&mut runtime_reader, &mut runtime_writer, graph);
    wait_for_material_source(&mut editor, reference, source);

    let refused = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"material.node.add","arguments":{"reference":"game/sway.cygraph","node_type":"material.unknown","x":12,"y":30}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&refused, 1).get("isError"), &Json::Bool(true));
    let add = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"material.node.add","arguments":{"reference":"game/sway.cygraph","node_type":"material.constant","x":12,"y":30}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&add, 1).get("isError"), &Json::Bool(false));
    reply_material_author(&mut runtime_reader, &mut runtime_writer, graph);
    let added = "cymatcanvas 1\nmaterial sway\nnode 1 material.constant\n# layout 1 12 30\n";
    wait_for_material_source(&mut editor, reference, added);
    let undo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/sway.cymatcanvas")).unwrap(),
        source
    );
    let redo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/sway.cymatcanvas")).unwrap(),
        added
    );
}

#[test]
fn material_node_edits_round_trip_as_individual_mcp_transactions() {
    let sandbox = Sandbox::new("material-node-edits");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let (mut runtime_reader, mut runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let reference = "game/sway.cygraph";
    let initial = "cymatcanvas 1\nmaterial sway\n";
    let graph = "cygraph 1\ngraph \"sway\" version 1\ncapability\ndeterministic true\n";
    let save = material_graph_call(2, "material.graph.save", reference, initial);
    assert_eq!(
        result(&converse(&[INITIALIZE, &save], &mut editor), 1).get("isError"),
        &Json::Bool(false)
    );
    reply_material_author(&mut runtime_reader, &mut runtime_writer, graph);
    wait_for_material_source(&mut editor, reference, initial);

    let edits = [
        r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"material.node.add","arguments":{"reference":"game/sway.cygraph","node_type":"material.constant","x":12,"y":30}}}"#,
        r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"material.node.add","arguments":{"reference":"game/sway.cygraph","node_type":"material.sink","x":90,"y":30}}}"#,
        r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"material.node.connect","arguments":{"reference":"game/sway.cygraph","from":1,"from_pin":"out","to":2,"to_pin":"in"}}}"#,
        r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"material.node.move","arguments":{"reference":"game/sway.cygraph","node":1,"x":15,"y":40}}}"#,
        r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"material.node.property.set","arguments":{"reference":"game/sway.cygraph","node":1,"property":"value","value":"0.5"}}}"#,
        r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"material.node.disconnect","arguments":{"reference":"game/sway.cygraph","from":1,"from_pin":"out","to":2,"to_pin":"in"}}}"#,
        r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"material.node.remove","arguments":{"reference":"game/sway.cygraph","node":2}}}"#,
    ];
    let mut source = initial.to_owned();
    let mut sources = Vec::new();
    for edit in edits {
        source = invoke_material_edit(
            &mut editor,
            &mut runtime_reader,
            &mut runtime_writer,
            graph,
            reference,
            edit,
            &source,
        );
        sources.push(source.clone());
    }
    assert!(sources[1].contains("node 2 material.sink"));
    assert!(sources[2].contains("link 1 out 2 in"));
    assert!(sources[3].contains("# layout 1 15 40"));
    assert!(sources[4].contains("prop 1 value 0.5"));
    assert!(!sources[5].contains("link 1 out 2 in"));
    assert!(!sources[6].contains("node 2 material.sink"));
    assert_eq!(
        editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap()
            .history()
            .entries()
            .len(),
        8,
        "the first save and seven node gestures each record one undo entry"
    );
    assert_material_property_refusal_preserves_history(&mut editor, &sandbox.0, &sources[6]);
    let undo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":11,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/sway.cymatcanvas")).unwrap(),
        sources[5]
    );
    let redo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":12,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/sway.cymatcanvas")).unwrap(),
        sources[6]
    );
}

#[test]
fn material_draft_gestures_undo_before_canonical_authoring() {
    let sandbox = Sandbox::new("material-draft-history");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let (_runtime_reader, _runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let reference = "game/draft.cygraph";
    let blank = "cymatcanvas 1\nmaterial draft\n";
    let draft = material_graph_call(2, "material.canvas.draft.save", reference, blank);
    assert_eq!(
        result(&converse(&[INITIALIZE, &draft], &mut editor), 1).get("isError"),
        &Json::Bool(false)
    );
    assert!(!sandbox.0.join(reference).exists());
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/draft.cymatcanvas")).unwrap(),
        blank
    );

    let add = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"material.node.add","arguments":{"reference":"game/draft.cygraph","node_type":"material.constant","x":12,"y":30}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&add, 1).get("isError"), &Json::Bool(false));
    let with_node = std::fs::read_to_string(sandbox.0.join("game/draft.cymatcanvas")).unwrap();
    assert!(with_node.contains("node 1 material.constant"));
    assert!(!sandbox.0.join(reference).exists());
    let undo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/draft.cymatcanvas")).unwrap(),
        blank
    );
    let redo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/draft.cymatcanvas")).unwrap(),
        with_node
    );
}

fn assert_material_property_refusal_preserves_history(
    editor: &mut Editor,
    root: &std::path::Path,
    source: &str,
) {
    let invalid = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"material.node.property.set","arguments":{"reference":"game/sway.cygraph","node":1,"property":"value","value":"not-a-number"}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&invalid, 1).get("isError"), &Json::Bool(true));
    assert_eq!(
        std::fs::read_to_string(root.join("game/sway.cymatcanvas")).unwrap(),
        source
    );
    assert_eq!(
        editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap()
            .history()
            .entries()
            .len(),
        8,
        "a refused property edit must not add a transaction"
    );
}

fn invoke_material_edit(
    editor: &mut Editor,
    runtime_reader: &mut std::io::PipeReader,
    runtime_writer: &mut std::io::PipeWriter,
    graph: &str,
    reference: &str,
    call: &str,
    before: &str,
) -> String {
    let replies = converse(&[INITIALIZE, call], editor);
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    reply_material_author(runtime_reader, runtime_writer, graph);
    wait_for_material_source_change(editor, reference, before)
}

fn wait_for_material_source_change(editor: &mut Editor, reference: &str, before: &str) -> String {
    let source_path = editor
        .project
        .root()
        .join(reference)
        .with_extension("cymatcanvas");
    for _ in 0..100 {
        editor.pump();
        if let Ok(source) = std::fs::read_to_string(&source_path)
            && source != before
        {
            return source;
        }
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
    panic!("material canvas did not change: {}", source_path.display());
}

fn reply_material_author(
    runtime_reader: &mut std::io::PipeReader,
    runtime_writer: &mut std::io::PipeWriter,
    graph: &str,
) {
    let request = material_request(runtime_reader, "material.author");
    let mut payload = Writer::new();
    payload.u32(1);
    payload.u8(1);
    payload.text(graph);
    write_frame(
        runtime_writer,
        &Message::ServiceEvent {
            request,
            kind: ServiceEventKind::Completed,
            schema_version: 1,
            payload: payload.finish(),
        }
        .encode(),
    )
    .unwrap();
}

fn wait_for_material_source(editor: &mut Editor, reference: &str, expected: &str) {
    let source_path = editor
        .project
        .root()
        .join(reference)
        .with_extension("cymatcanvas");
    for _ in 0..100 {
        editor.pump();
        if std::fs::read_to_string(&source_path).ok().as_deref() == Some(expected) {
            return;
        }
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
    panic!("material canvas was not saved: {}", source_path.display());
}

fn material_request(
    reader: &mut std::io::PipeReader,
    expected: &str,
) -> cy_editor_protocol::RequestId {
    material_request_with_payload(reader, expected).0
}

fn material_request_with_payload(
    reader: &mut std::io::PipeReader,
    expected: &str,
) -> (cy_editor_protocol::RequestId, Vec<u8>) {
    (0..4)
        .find_map(|_| {
            let message = Message::decode(&read_frame(reader).unwrap().unwrap()).unwrap();
            match message {
                Message::ServiceRequest {
                    request,
                    operation,
                    payload,
                    ..
                } if operation == expected => Some((request, payload)),
                Message::ServiceRequest { operation, .. }
                    if operation == "vfx.authoring-capabilities.get" =>
                {
                    None
                }
                Message::ServiceRequest { operation, .. } => {
                    panic!("unexpected material request: {operation}")
                }
                Message::SyncWorld { .. } | Message::Apply { .. } => None,
                other => panic!("unexpected message while waiting for {expected}: {other:?}"),
            }
        })
        .unwrap_or_else(|| panic!("the MCP call must request {expected} from the engine"))
}

#[test]
fn vertex_material_canvas_saves_and_undoes_over_mcp() {
    use cy_editor_documents::operation::Operation;
    use cy_editor_services::primitives::{MaterialBinding, create_mesh_instance};
    use cy_editor_viewport::gizmo::Transform3;

    let sandbox = Sandbox::new("vertex-material-wire");
    let reference = "game/sway.cygraph";
    let (source, graph) = vertex_material_sources();

    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    let document_id = editor.open_document("worlds/city.cyworld").unwrap();
    editor
        .documents
        .get_mut(document_id)
        .unwrap()
        .with_transaction("Assign material", Actor::human("designer"), |document| {
            let node =
                create_mesh_instance(document, None, "meshes/box.cyprim", Transform3::default())?;
            let binding = MaterialBinding::of_schema(document.schema()).unwrap();
            document.record(Operation::SetAssetReference {
                node,
                component: binding.component,
                field: binding.material,
                before: String::new(),
                after: reference.into(),
            })?;
            Ok(())
        })
        .unwrap();
    let (mut runtime_reader, mut runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let save = material_graph_call(2, "material.graph.save", reference, &source);
    let replies = converse(&[INITIALIZE, &save], &mut editor);
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    let (request, payload) = material_request_with_payload(&mut runtime_reader, "material.author");
    assert_eq!(
        payload,
        [
            b"cymatrequest 1\ngeometry StaticMesh\n".as_slice(),
            source.as_bytes()
        ]
        .concat()
    );
    let mut payload = Writer::new();
    payload.u32(1);
    payload.u8(1);
    payload.text(&graph);
    write_frame(
        &mut runtime_writer,
        &Message::ServiceEvent {
            request,
            kind: ServiceEventKind::Completed,
            schema_version: 1,
            payload: payload.finish(),
        }
        .encode(),
    )
    .unwrap();
    let graph_path = sandbox.0.join(reference);
    let canvas_path = sandbox.0.join("game/sway.cymatcanvas");
    for _ in 0..100 {
        editor.pump();
        if graph_path.exists() && canvas_path.exists() {
            break;
        }
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
    assert_eq!(std::fs::read_to_string(&graph_path).unwrap(), graph);
    assert_eq!(std::fs::read_to_string(&canvas_path).unwrap(), source);
    assert_eq!(
        editor
            .documents
            .get(document_id)
            .unwrap()
            .history()
            .entries()
            .len(),
        2,
        "the graph save and generated property sync share one undo entry"
    );
    let read = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"material.graph.read","arguments":{"reference":"game/sway.cygraph"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&read, 1).get("isError"), &Json::Bool(false));
    assert!(read[1].render().contains("material.vertex_output"));

    assert_material_save_undo_redo(&mut editor, &graph_path, &canvas_path, &graph, &source);
}

fn assert_material_save_undo_redo(
    editor: &mut Editor,
    graph_path: &std::path::Path,
    canvas_path: &std::path::Path,
    graph: &str,
    source: &str,
) {
    let undo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&undo, 1).get("isError"), &Json::Bool(false));
    assert!(!graph_path.exists());
    assert!(!canvas_path.exists());
    let redo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&redo, 1).get("isError"), &Json::Bool(false));
    assert_eq!(std::fs::read_to_string(graph_path).unwrap(), graph);
    assert_eq!(std::fs::read_to_string(canvas_path).unwrap(), source);
}

#[test]
fn vertex_material_canvas_previews_over_mcp_without_saving() {
    let sandbox = Sandbox::new("vertex-material-preview-wire");
    let reference = "game/sway.cygraph";
    let (source, _) = vertex_material_sources();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    let document = editor.open_document("worlds/city.cyworld").unwrap();
    let (mut runtime_reader, mut runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let preview = material_graph_call(2, "material.graph.preview", reference, &source);
    let replies = converse(&[INITIALIZE, &preview], &mut editor);
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    let request = material_request(&mut runtime_reader, "material.preview.set");
    let mut payload = Writer::new();
    payload.u32(1);
    payload.u8(1);
    write_frame(
        &mut runtime_writer,
        &Message::ServiceEvent {
            request,
            kind: ServiceEventKind::Completed,
            schema_version: 1,
            payload: payload.finish(),
        }
        .encode(),
    )
    .unwrap();
    for _ in 0..100 {
        editor.pump();
        if matches!(
            editor.backend.material_request_state(),
            MaterialRequestState::Previewed { .. }
        ) {
            break;
        }
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
    assert!(matches!(
        editor.backend.material_request_state(),
        MaterialRequestState::Previewed { .. }
    ));
    let status = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"material.graph.status","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert!(status[1].render().contains("previewed"));
    assert!(!sandbox.0.join(reference).exists());
    assert!(!sandbox.0.join("game/sway.cymatcanvas").exists());
    assert!(
        editor
            .documents
            .get(document)
            .unwrap()
            .history()
            .entries()
            .is_empty()
    );
}

#[test]
fn vfx_system_is_created_with_two_emitters_and_reopened_over_mcp() {
    use cy_editor_interface::specialised::vfx::{SimulationPath, VfxDocument};

    let sandbox = Sandbox::new("vfx-create-two-emitters");
    let reference = "game/two_emitters.cyvfxdoc";
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let _runtime = install_vfx_stage_catalogue(&mut editor);
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.document.create","arguments":{"reference":"game/two_emitters.cyvfxdoc","name":"two_emitters"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/two_emitters.cyvfxdoc","name":"embers_cpu","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/two_emitters.cyvfxdoc","name":"embers_gpu","target":"gpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.document.create","arguments":{"reference":"game/two_emitters.cyvfxdoc","name":"replacement"}}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"vfx.document.read","arguments":{"reference":"game/two_emitters.cyvfxdoc"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=3 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    assert_eq!(result(&replies, 4).get("isError"), &Json::Bool(true));
    assert_eq!(result(&replies, 5).get("isError"), &Json::Bool(false));
    author_vfx_spawn_stage(&mut editor, reference, "embers_cpu");
    author_vfx_spawn_stage(&mut editor, reference, "embers_gpu");
    let source = std::fs::read_to_string(sandbox.0.join(reference)).unwrap();
    let saved = VfxDocument::decode_text(&source).unwrap();
    assert_eq!(saved.emitters.len(), 2);
    assert_eq!(saved.emitters[0].path, SimulationPath::CpuRequired);
    assert_eq!(saved.emitters[1].path, SimulationPath::GpuPreferred);
    for emitter in &saved.emitters {
        let spawn = &emitter.stages[0].canvas;
        assert!(spawn.contains("node 1 vfx.constant"));
        assert!(spawn.contains("node 2 vfx.spawn_count"));
        assert!(spawn.contains("link 1 out 2 value"));
        assert!(spawn.contains("prop 1 value 3"));
    }
    assert_eq!(
        editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap()
            .history()
            .entries()
            .len(),
        11,
    );

    for _ in 0..11 {
        let reply = converse(
            &[
                INITIALIZE,
                r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
            ],
            &mut editor,
        );
        assert_eq!(result(&reply, 1).get("isError"), &Json::Bool(false));
    }
    assert!(!sandbox.0.join(reference).exists());
    for _ in 0..11 {
        let reply = converse(
            &[
                INITIALIZE,
                r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
            ],
            &mut editor,
        );
        assert_eq!(result(&reply, 1).get("isError"), &Json::Bool(false));
    }
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join(reference)).unwrap(),
        source
    );
    let reopened = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"vfx.document.read","arguments":{"reference":"game/two_emitters.cyvfxdoc"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&reopened, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        result(&reopened, 1)
            .get("structuredContent")
            .get("source")
            .as_text(),
        Some(source.as_str()),
    );
}

fn author_vfx_spawn_stage(editor: &mut Editor, reference: &str, emitter: &str) {
    fn request(id: u32, name: &str, arguments: Json) -> String {
        Json::object([
            ("jsonrpc", Json::text("2.0")),
            ("id", Json::Number(f64::from(id))),
            ("method", Json::text("tools/call")),
            (
                "params",
                Json::object([("name", Json::text(name)), ("arguments", arguments)]),
            ),
        ])
        .render()
    }
    fn stage(reference: &str, emitter: &str, more: &[(&'static str, Json)]) -> Json {
        let mut fields = vec![
            ("reference", Json::text(reference)),
            ("emitter", Json::text(emitter)),
            ("stage", Json::text("spawn")),
        ];
        fields.extend_from_slice(more);
        Json::object(fields)
    }
    let calls = [
        request(
            2,
            "vfx.node.add",
            stage(
                reference,
                emitter,
                &[
                    ("node_type", Json::text("vfx.constant")),
                    ("x", Json::Number(12.0)),
                    ("y", Json::Number(30.0)),
                ],
            ),
        ),
        request(
            3,
            "vfx.node.add",
            stage(
                reference,
                emitter,
                &[
                    ("node_type", Json::text("vfx.spawn_count")),
                    ("x", Json::Number(90.0)),
                    ("y", Json::Number(30.0)),
                ],
            ),
        ),
        request(
            4,
            "vfx.node.property.set",
            stage(
                reference,
                emitter,
                &[
                    ("node", Json::Number(1.0)),
                    ("property", Json::text("value")),
                    ("value", Json::text("3")),
                ],
            ),
        ),
        request(
            5,
            "vfx.node.connect",
            stage(
                reference,
                emitter,
                &[
                    ("from", Json::Number(1.0)),
                    ("from_pin", Json::text("out")),
                    ("to", Json::Number(2.0)),
                    ("to_pin", Json::text("value")),
                ],
            ),
        ),
    ];
    let lines: Vec<&str> = std::iter::once(INITIALIZE)
        .chain(calls.iter().map(String::as_str))
        .collect();
    let replies = converse(&lines, editor);
    for index in 1..=4 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
}

#[test]
#[expect(
    clippy::too_many_lines,
    reason = "full sample requires a linear MCP command sequence"
)]
fn committed_two_emitter_sample_can_be_authored_through_mcp_commands() {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    fn call(lines: &mut Vec<String>, name: &str, fields: Vec<(&'static str, Json)>) {
        let id = u32::try_from(lines.len() + 1).unwrap();
        let arguments = Json::object(fields);
        lines.push(
            Json::object([
                ("jsonrpc", Json::text("2.0")),
                ("id", Json::Number(f64::from(id))),
                ("method", Json::text("tools/call")),
                (
                    "params",
                    Json::object([("name", Json::text(name)), ("arguments", arguments)]),
                ),
            ])
            .render(),
        );
    }

    fn stage_fields(reference: &str, emitter: &str, stage: &str) -> Vec<(&'static str, Json)> {
        vec![
            ("reference", Json::text(reference)),
            ("emitter", Json::text(emitter)),
            ("stage", Json::text(stage)),
        ]
    }

    fn normalise_canvas(canvas: &str) -> String {
        let mut facts: Vec<&str> = canvas
            .lines()
            .filter(|line| !line.starts_with("# layout "))
            .collect();
        facts.sort_unstable();
        facts.join("\n")
    }

    let sandbox = Sandbox::new("vfx-committed-sample-over-mcp");
    let reference = "game/issue15_two_emitters.cyvfxdoc";
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let _runtime = install_vfx_stage_catalogue(&mut editor);
    let mut lines = vec![INITIALIZE.to_string()];
    call(
        &mut lines,
        "vfx.document.create",
        vec![
            ("reference", Json::text(reference)),
            ("name", Json::text("Issue15Sparks")),
        ],
    );
    for (emitter, target) in [("CpuEmitter", "cpu"), ("GpuEmitter", "gpu")] {
        call(
            &mut lines,
            "vfx.emitter.add",
            vec![
                ("reference", Json::text(reference)),
                ("name", Json::text(emitter)),
                ("target", Json::text(target)),
                ("renderer", Json::text("Sprite")),
            ],
        );
    }
    call(
        &mut lines,
        "vfx.parameter.set",
        vec![
            ("reference", Json::text(reference)),
            ("name", Json::text("speed")),
            ("kind", Json::text("float")),
            (
                "values",
                Json::Array(
                    vec![2.0, 0.0, 0.0, 0.0]
                        .into_iter()
                        .map(Json::Number)
                        .collect(),
                ),
            ),
            ("exposed", Json::Bool(true)),
        ],
    );
    call(
        &mut lines,
        "vfx.channel.set",
        vec![
            ("reference", Json::text(reference)),
            ("name", Json::text("on_death")),
            ("max_events_per_frame", Json::Number(128.0)),
            ("max_chain_depth", Json::Number(2.0)),
            ("readback", Json::Bool(false)),
        ],
    );
    let attributes = [
        ("position", "vec3", -100.0, 100.0, 0.0),
        ("lifetime", "float", 0.0, 8.0, 0.0),
        ("size", "float", 0.0, 1.0, 0.0),
        ("color", "vec4", 0.0, 1.0, f64::from(1.0_f32 / 255.0)),
        ("emission", "float", 0.0, 40000.0, 0.0),
    ];
    let constants = [
        ("position", "0 0 0"),
        ("lifetime", "2"),
        ("size", "0.22"),
        ("color", "1 0.45 0.12 0.9"),
        ("emission", "14000"),
    ];
    for emitter in ["CpuEmitter", "GpuEmitter"] {
        call(
            &mut lines,
            "vfx.emitter.capacity.set",
            vec![
                ("reference", Json::text(reference)),
                ("emitter", Json::text(emitter)),
                ("capacity", Json::Number(2048.0)),
            ],
        );
        call(
            &mut lines,
            "vfx.interface.bind",
            vec![
                ("reference", Json::text(reference)),
                ("emitter", Json::text(emitter)),
                ("interface", Json::text("texture")),
            ],
        );
        for (name, kind, minimum, maximum, tolerance) in attributes {
            call(
                &mut lines,
                "vfx.attribute.set",
                vec![
                    ("reference", Json::text(reference)),
                    ("emitter", Json::text(emitter)),
                    ("name", Json::text(name)),
                    ("kind", Json::text(kind)),
                    ("minimum", Json::Number(minimum)),
                    ("maximum", Json::Number(maximum)),
                    ("tolerance", Json::Number(tolerance)),
                    ("precision", Json::text("Auto")),
                ],
            );
        }
        for (node_type, x) in [("vfx.parameter", 12.0), ("vfx.spawn_count", 210.0)] {
            let mut fields = stage_fields(reference, emitter, "spawn");
            fields.extend([
                ("node_type", Json::text(node_type)),
                ("x", Json::Number(x)),
                ("y", Json::Number(34.0)),
            ]);
            call(&mut lines, "vfx.node.add", fields);
        }
        let mut fields = stage_fields(reference, emitter, "spawn");
        fields.extend([
            ("node", Json::Number(1.0)),
            ("property", Json::text("parameter")),
            ("value", Json::text("speed")),
        ]);
        call(&mut lines, "vfx.node.property.set", fields);
        let mut fields = stage_fields(reference, emitter, "spawn");
        fields.extend([
            ("from", Json::Number(1.0)),
            ("from_pin", Json::text("out")),
            ("to", Json::Number(2.0)),
            ("to_pin", Json::text("value")),
        ]);
        call(&mut lines, "vfx.node.connect", fields);
        for (index, (attribute, value)) in constants.into_iter().enumerate() {
            let index = u32::try_from(index).unwrap();
            let y = 34.0 + 70.0 * f64::from(index);
            for (node_type, x) in [("vfx.constant", 12.0), ("vfx.set_attribute", 210.0)] {
                let mut fields = stage_fields(reference, emitter, "initialise");
                fields.extend([
                    ("node_type", Json::text(node_type)),
                    ("x", Json::Number(x)),
                    ("y", Json::Number(y)),
                ]);
                call(&mut lines, "vfx.node.add", fields);
            }
            let source = f64::from(index * 2 + 1);
            let target = source + 1.0;
            for (node, property, value) in
                [(source, "value", value), (target, "attribute", attribute)]
            {
                let mut fields = stage_fields(reference, emitter, "initialise");
                fields.extend([
                    ("node", Json::Number(node)),
                    ("property", Json::text(property)),
                    ("value", Json::text(value)),
                ]);
                call(&mut lines, "vfx.node.property.set", fields);
            }
            let mut fields = stage_fields(reference, emitter, "initialise");
            fields.extend([
                ("from", Json::Number(source)),
                ("from_pin", Json::text("out")),
                ("to", Json::Number(target)),
                ("to_pin", Json::text("value")),
            ]);
            call(&mut lines, "vfx.node.connect", fields);
        }
    }
    for (batch, calls) in lines[1..].chunks(40).enumerate() {
        if batch != 0 {
            std::thread::sleep(std::time::Duration::from_millis(1100));
        }
        let requests: Vec<&str> = std::iter::once(INITIALIZE)
            .chain(calls.iter().map(String::as_str))
            .collect();
        let replies = converse(&requests, &mut editor);
        for index in 1..=calls.len() {
            assert_eq!(
                result(&replies, index).get("isError"),
                &Json::Bool(false),
                "request {}: {}",
                batch * 40 + index,
                result(&replies, index).render()
            );
        }
    }

    let saved_source = std::fs::read_to_string(sandbox.0.join(reference)).unwrap();
    let refused = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.node.property.set","arguments":{"reference":"game/issue15_two_emitters.cyvfxdoc","emitter":"CpuEmitter","stage":"initialise","node":1,"property":"value","value":"1 2 3 4 5"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&refused, 1).get("isError"), &Json::Bool(true));
    assert!(
        result(&refused, 1)
            .render()
            .contains("one to four numeric components")
    );
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join(reference)).unwrap(),
        saved_source
    );
    let actual = VfxDocument::decode_text(&saved_source).unwrap();
    let expected = VfxDocument::decode_text(include_str!(
        "../../../../samples/05b-editor-window/project/effects/issue15_two_emitters.cyvfxdoc"
    ))
    .unwrap();
    let mut actual_semantic = actual;
    let mut expected_semantic = expected;
    for document in [&mut actual_semantic, &mut expected_semantic] {
        for emitter in &mut document.emitters {
            for stage in &mut emitter.stages {
                stage.canvas = normalise_canvas(&stage.canvas);
            }
        }
    }
    assert_eq!(actual_semantic, expected_semantic);
    let reopened = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.document.read","arguments":{"reference":"game/issue15_two_emitters.cyvfxdoc"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&reopened, 1).get("isError"), &Json::Bool(false));
}

#[test]
fn vfx_stage_wire_and_property_round_trip_over_mcp() {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    let sandbox = Sandbox::new("vfx-stage-wire");
    let reference = "game/sparks.cyvfxdoc";
    std::fs::write(
        sandbox.0.join(reference),
        VfxDocument::new("sparks").unwrap().encode_text().unwrap(),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    install_vfx_stage_catalogue(&mut editor);

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.node.add","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","node_type":"vfx.constant","x":12,"y":30}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.node.add","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","node_type":"vfx.spawn_count","x":90,"y":30}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.node.property.set","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","node":1,"property":"value","value":"3"}}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"vfx.node.connect","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","from":1,"from_pin":"out","to":2,"to_pin":"value"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=5 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    let read = || {
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    let connected = read();
    let canvas = &connected.emitters[0].stages[0].canvas;
    assert!(canvas.contains("node 1 vfx.constant"));
    assert!(canvas.contains("node 2 vfx.spawn_count"));
    assert!(canvas.contains("link 1 out 2 value"));
    assert!(canvas.contains("prop 1 value 3"));

    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(
        !read().emitters[0].stages[0]
            .canvas
            .contains("link 1 out 2 value")
    );
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read(), connected);

    exercise_vfx_stage_moves(&mut editor, &sandbox, &connected);
}

fn exercise_vfx_stage_moves(
    editor: &mut Editor,
    sandbox: &Sandbox,
    connected: &cy_editor_interface::specialised::vfx::VfxDocument,
) {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    let read = || {
        VfxDocument::decode_text(
            &std::fs::read_to_string(sandbox.0.join("game/sparks.cyvfxdoc")).unwrap(),
        )
        .unwrap()
    };

    let moved = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":12,"method":"tools/call","params":{"name":"vfx.node.move","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","node":1,"x":40,"y":50}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&moved, 1).get("isError"), &Json::Bool(false));
    assert!(
        read().emitters[0].stages[0]
            .canvas
            .contains("# layout 1 40 50")
    );
    let undo_move = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":13,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&undo_move, 1).get("isError"), &Json::Bool(false));
    assert_eq!(&read(), connected);

    let disconnected = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"vfx.node.disconnect","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","from":1,"from_pin":"out","to":2,"to_pin":"value"}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&disconnected, 1).get("isError"), &Json::Bool(false));
    assert!(
        !read().emitters[0].stages[0]
            .canvas
            .contains("link 1 out 2 value")
    );
    let removed = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"vfx.node.remove","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","stage":"spawn","node":1}}}"#,
        ],
        editor,
    );
    assert_eq!(result(&removed, 1).get("isError"), &Json::Bool(false));
    assert!(
        !read().emitters[0].stages[0]
            .canvas
            .contains("node 1 vfx.constant")
    );
    for expected in ["node 1 vfx.constant", "link 1 out 2 value"] {
        let replies = converse(
            &[
                INITIALIZE,
                r#"{"jsonrpc":"2.0","id":11,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
            ],
            editor,
        );
        assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
        assert!(read().emitters[0].stages[0].canvas.contains(expected));
    }
    assert_eq!(&read(), connected);
}

#[test]
fn vfx_module_canvas_round_trips_over_mcp() {
    use cy_editor_interface::specialised::vfx_module::VfxModule;

    let sandbox = Sandbox::new("vfx-module-canvas");
    let reference = "game/shared_spawn.cyvfxmodule";
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    install_vfx_stage_catalogue(&mut editor);

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.module.create","arguments":{"reference":"game/shared_spawn.cyvfxmodule","name":"shared_spawn","stage":"spawn"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.module.node.add","arguments":{"reference":"game/shared_spawn.cyvfxmodule","node_type":"vfx.constant","x":12,"y":30}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.module.node.add","arguments":{"reference":"game/shared_spawn.cyvfxmodule","node_type":"vfx.spawn_count","x":90,"y":30}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.module.node.property.set","arguments":{"reference":"game/shared_spawn.cyvfxmodule","node":1,"property":"value","value":"5"}}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"vfx.module.node.connect","arguments":{"reference":"game/shared_spawn.cyvfxmodule","from":1,"from_pin":"out","to":2,"to_pin":"value"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=5 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    let read = || {
        VfxModule::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    let connected = read();
    assert!(connected.canvas.contains("prop 1 value 5"));
    assert!(connected.canvas.contains("link 1 out 2 value"));
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(!read().canvas.contains("link 1 out 2 value"));
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read(), connected);

    let moved = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"vfx.module.node.move","arguments":{"reference":"game/shared_spawn.cyvfxmodule","node":1,"x":40,"y":50}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&moved, 1).get("isError"), &Json::Bool(false));
    assert!(read().canvas.contains("# layout 1 40 50"));
    let undo_move = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undo_move, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read(), connected);
}

#[test]
fn vfx_capacity_attributes_and_channels_round_trip_with_mcp_undo() {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    let sandbox = Sandbox::new("vfx-metadata-authoring");
    let reference = "game/sparks.cyvfxdoc";
    std::fs::write(
        sandbox.0.join(reference),
        VfxDocument::new("sparks").unwrap().encode_text().unwrap(),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.emitter.capacity.set","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","capacity":2048}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.attribute.set","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","name":"velocity","kind":"vec3","minimum":-8,"maximum":8,"tolerance":0.01,"precision":"Float16"}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.channel.set","arguments":{"reference":"game/sparks.cyvfxdoc","name":"impact","max_events_per_frame":32,"max_chain_depth":3,"readback":true}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=4 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    let read = || {
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    assert_eq!(read().emitters[0].capacity, 2048);
    assert_eq!(read().emitters[0].attributes[0].precision, "Float16");
    assert_eq!(read().channels[0].name, "impact");

    let refused = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"vfx.emitter.capacity.set","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","capacity":0}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&refused, 1).get("isError"), &Json::Bool(true));
    assert_eq!(read().emitters[0].capacity, 2048);

    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(read().channels.is_empty());
    assert_eq!(read().emitters[0].attributes[0].name, "velocity");

    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read().channels[0].name, "impact");

    let removed = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"vfx.attribute.remove","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","name":"velocity"}}}"#,
            r#"{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"vfx.channel.remove","arguments":{"reference":"game/sparks.cyvfxdoc","name":"impact"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&removed, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&removed, 2).get("isError"), &Json::Bool(false));
    assert!(read().emitters[0].attributes.is_empty());
    assert!(read().channels.is_empty());

    let parameter = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":11,"method":"tools/call","params":{"name":"vfx.parameter.set","arguments":{"reference":"game/sparks.cyvfxdoc","name":"speed","kind":"float","values":[2,0,0,0],"exposed":true}}}"#,
            r#"{"jsonrpc":"2.0","id":12,"method":"tools/call","params":{"name":"vfx.parameter.remove","arguments":{"reference":"game/sparks.cyvfxdoc","name":"speed"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&parameter, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&parameter, 2).get("isError"), &Json::Bool(false));
    assert!(read().parameters.is_empty());
}

#[test]
fn vfx_canvas_removal_commands_are_projected_over_mcp() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#,
        ],
        &mut editor,
    );
    let Json::Array(tools) = result(&replies, 1).get("tools") else {
        panic!("tools/list must contain VFX canvas commands");
    };
    for command in [
        "vfx.node.disconnect",
        "vfx.node.remove",
        "vfx.module.node.add",
        "vfx.module.node.connect",
        "vfx.module.node.disconnect",
        "vfx.module.node.remove",
        "vfx.module.node.property.set",
    ] {
        assert!(
            tools
                .iter()
                .any(|tool| tool.get("name").as_text() == Some(command)),
            "{command} must be available over MCP"
        );
    }
}

#[test]
fn vfx_renderer_target_and_interface_edits_round_trip_over_mcp() {
    use cy_editor_interface::specialised::vfx::{SimulationPath, VfxDocument};

    let sandbox = Sandbox::new("vfx-emitter-settings");
    let reference = "game/sparks.cyvfxdoc";
    std::fs::write(
        sandbox.0.join(reference),
        VfxDocument::new("sparks").unwrap().encode_text().unwrap(),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"gpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.emitter.configure","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","target":"cpu","renderer":"Mesh"}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.interface.bind","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","interface":"texture"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=3 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    let read_document = || {
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    let saved = read_document();
    assert_eq!(saved.emitters[0].path, SimulationPath::CpuRequired);
    assert_eq!(saved.emitters[0].renderer, "Mesh");
    assert_eq!(saved.emitters[0].interfaces, ["texture"]);

    let refused = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"vfx.interface.bind","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","interface":"texture"}}}"#,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"vfx.emitter.configure","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","target":"automatic","renderer":"Mesh"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=2 {
        assert_eq!(result(&refused, index).get("isError"), &Json::Bool(true));
    }
    assert_eq!(read_document(), saved);

    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(read_document().emitters[0].interfaces.is_empty());
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read_document(), saved);

    let removed = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"vfx.interface.unbind","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","interface":"texture"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&removed, 1).get("isError"), &Json::Bool(false));
    assert!(read_document().emitters[0].interfaces.is_empty());
}

#[test]
fn vfx_emitter_removal_preserves_other_emitters_and_undoes_over_mcp() {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    let sandbox = Sandbox::new("vfx-emitter-removal");
    let reference = "game/sparks.cyvfxdoc";
    std::fs::write(
        sandbox.0.join(reference),
        VfxDocument::new("sparks").unwrap().encode_text().unwrap(),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"smoke","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"gpu","renderer":"Mesh"}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.emitter.remove","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"smoke"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=3 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    let read_document = || {
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    let removed = read_document();
    assert_eq!(removed.emitters.len(), 1);
    assert_eq!(removed.emitters[0].name, "embers");
    assert_eq!(removed.emitters[0].renderer, "Mesh");

    let refused = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.emitter.remove","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"missing"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&refused, 1).get("isError"), &Json::Bool(true));
    assert_eq!(read_document(), removed);

    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read_document().emitters.len(), 2);
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read_document(), removed);
}

#[test]
fn reusable_vfx_module_edits_and_attachment_round_trip_over_mcp() {
    use cy_editor_interface::specialised::vfx::VfxDocument;
    use cy_editor_interface::specialised::vfx_module::VfxModule;

    let sandbox = Sandbox::new("vfx-module-authoring");
    let system = "game/sparks.cyvfxdoc";
    let module = "game/shared_drag.cyvfxmodule";
    std::fs::write(
        sandbox.0.join(system),
        VfxDocument::new("sparks").unwrap().encode_text().unwrap(),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.module.create","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"shared_drag","stage":"update"}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.module.input.add","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"velocity","kind":"vec3"}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"vfx.module.dependency.add","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"shared_noise"}}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"vfx.module.attach","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","module_reference":"game/shared_drag.cyvfxmodule"}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=5 {
        assert_eq!(result(&replies, index).get("isError"), &Json::Bool(false));
    }
    let saved_module =
        VfxModule::decode_text(&std::fs::read_to_string(sandbox.0.join(module)).unwrap()).unwrap();
    assert_eq!(saved_module.inputs[0].kind, "vec3");
    assert_eq!(saved_module.dependencies, ["shared_noise"]);
    let saved_system =
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(system)).unwrap())
            .unwrap();
    assert_eq!(saved_system.emitters[0].modules, ["shared_drag"]);
    assert_eq!(saved_system.module_assets[0].path, module);

    let duplicate = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"vfx.module.create","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"replacement","stage":"spawn"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&duplicate, 1).get("isError"), &Json::Bool(true));
    assert_eq!(
        VfxModule::decode_text(&std::fs::read_to_string(sandbox.0.join(module)).unwrap()).unwrap(),
        saved_module
    );
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let after_undo =
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(system)).unwrap())
            .unwrap();
    assert!(after_undo.emitters[0].modules.is_empty());
    assert!(after_undo.module_assets.is_empty());
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(system)).unwrap())
            .unwrap(),
        saved_system
    );
}

#[test]
fn reusable_vfx_module_stage_change_round_trips_with_history_over_mcp() {
    use cy_editor_interface::specialised::vfx::Stage;
    use cy_editor_interface::specialised::vfx_module::VfxModule;

    let sandbox = Sandbox::new("vfx-module-stage");
    let reference = "game/shared_drag.cyvfxmodule";
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let read_stage = || {
        VfxModule::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
            .stage
    };

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.module.create","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"shared_drag","stage":"update"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.module.stage.set","arguments":{"reference":"game/shared_drag.cyvfxmodule","stage":"spawn"}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.module.stage.set","arguments":{"reference":"game/shared_drag.cyvfxmodule","stage":"unknown"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&replies, 2).get("isError"), &Json::Bool(false));
    assert_eq!(result(&replies, 3).get("isError"), &Json::Bool(true));
    assert_eq!(read_stage(), Stage::Spawn);

    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read_stage(), Stage::Update);
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read_stage(), Stage::Spawn);
}

#[test]
fn vfx_module_declarations_can_be_removed_and_undone_over_mcp() {
    use cy_editor_interface::specialised::vfx::Stage;
    use cy_editor_interface::specialised::vfx_module::{ModuleInput, VfxModule};

    let sandbox = Sandbox::new("vfx-module-removal");
    let reference = "game/shared_drag.cyvfxmodule";
    let mut module = VfxModule::new("shared_drag", Stage::Update).unwrap();
    module.inputs.push(ModuleInput {
        name: "velocity".into(),
        kind: "vec3".into(),
    });
    module.dependencies.push("shared_noise".into());
    std::fs::write(sandbox.0.join(reference), module.encode_text().unwrap()).unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.module.input.remove","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"velocity"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.module.dependency.remove","arguments":{"reference":"game/shared_drag.cyvfxmodule","name":"shared_noise"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&replies, 2).get("isError"), &Json::Bool(false));
    let read = || {
        VfxModule::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    assert!(read().inputs.is_empty());
    assert!(read().dependencies.is_empty());
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(read().inputs.is_empty());
    assert_eq!(read().dependencies, ["shared_noise"]);
}

/// `text` as a JSON string literal.
fn quoted(text: &str) -> String {
    let mut out = String::from("\"");
    for character in text.chars() {
        match character {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            other => out.push(other),
        }
    }
    out.push('"');
    out
}

fn hex_envelope(header: &str, bytes: Vec<u8>) -> String {
    use std::fmt::Write as _;
    let mut text = header.to_owned();
    for byte in bytes {
        write!(text, "{byte:02x}").expect("writing to a string");
    }
    text
}

/// A reusable Update module `shared_drag` that writes `value` to every particle's size.
fn drag_module(value: &str) -> String {
    let mut out = cy_editor_core::codec::Writer::new();
    out.u32(1);
    out.text("shared_drag");
    out.u8(2);
    out.u32(0);
    out.u32(0);
    out.text(&format!(
        "cyvfxcanvas 1\nmodule shared_drag\nnode 1 vfx.constant\nprop 1 value {value}\n\
         node 2 vfx.set_attribute\nprop 2 attribute size\nlink 1 out 2 value\n"
    ));
    hex_envelope("cyvfxmodule 1\n", out.finish())
}

/// A one-emitter version 3 system whose emitter references `shared_drag` at `module`.
fn system_using_drag(module: &str) -> String {
    let mut out = cy_editor_core::codec::Writer::new();
    out.u32(3);
    out.text("sparks");
    out.u32(1);
    out.text("smoke");
    out.u8(0);
    out.text("Sprite");
    out.u32(0);
    out.u32(1);
    out.text("shared_drag");
    for word in [0, 1024, 0, 0, 0] {
        out.u32(word);
    }
    out.u32(1);
    out.text("shared_drag");
    out.text(module);
    hex_envelope("cyvfxdoc 1\n", out.finish())
}

fn tool_call(id: u32, name: &str, arguments: &[(&str, &str)]) -> String {
    let arguments: Vec<String> = arguments
        .iter()
        .map(|(key, value)| format!("{}:{}", quoted(key), quoted(value)))
        .collect();
    format!(
        r#"{{"jsonrpc":"2.0","id":{id},"method":"tools/call","params":{{"name":"{name}","arguments":{{{}}}}}}}"#,
        arguments.join(",")
    )
}

fn tool_text(replies: &[Json], index: usize) -> String {
    let Json::Array(content) = result(replies, index).get("content") else {
        panic!(
            "reply {index} is not tool content: {:?}",
            replies.get(index)
        );
    };
    content[0]
        .get("text")
        .as_text()
        .unwrap_or_default()
        .to_owned()
}

#[test]
fn a_vfx_module_and_its_user_save_reopen_undo_and_redo_over_mcp() {
    let sandbox = Sandbox::new("vfx-module");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor
        .open_document("worlds/city.cyworld")
        .expect("a document opens");
    let module = "effects/modules/shared_drag.cyvfxmodule";
    let system = "effects/sparks.cyvfxdoc";
    let first = drag_module("0.5");
    let edited = drag_module("0.25");
    let source = system_using_drag(module);
    let lines = [
        INITIALIZE.to_owned(),
        r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#.to_owned(),
        tool_call(
            3,
            "vfx.module.save",
            &[("reference", module), ("source", &first)],
        ),
        tool_call(
            4,
            "vfx.document.save",
            &[("reference", system), ("source", &source)],
        ),
        tool_call(
            5,
            "vfx.module.save",
            &[("reference", module), ("source", &edited)],
        ),
        tool_call(6, "vfx.module.read", &[("reference", module)]),
        tool_call(7, "vfx.document.read", &[("reference", system)]),
        tool_call(8, "edit.undo", &[]),
        tool_call(9, "vfx.module.read", &[("reference", module)]),
        tool_call(10, "edit.redo", &[]),
        tool_call(11, "vfx.module.read", &[("reference", module)]),
    ];
    let lines: Vec<&str> = lines.iter().map(String::as_str).collect();
    let replies = converse_within(&lines, &mut editor, "effects/");

    let Json::Array(tools) = result(&replies, 1).get("tools") else {
        panic!("tools/list must contain the registry projection");
    };
    for command in ["vfx.module.save", "vfx.module.read"] {
        assert!(
            tools
                .iter()
                .any(|tool| tool.get("name").as_text() == Some(command)),
            "{command} must be available over MCP"
        );
    }
    for index in 2..=10 {
        assert_eq!(
            result(&replies, index).get("isError"),
            &Json::Bool(false),
            "reply {index}: {}",
            tool_text(&replies, index)
        );
    }
    assert!(tool_text(&replies, 5).contains(&edited));
    assert!(tool_text(&replies, 6).contains(&source));
    assert!(tool_text(&replies, 8).contains(&first));
    assert!(tool_text(&replies, 10).contains(&edited));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join(module)).expect("the module is saved"),
        edited
    );
}

#[test]
fn a_tool_call_produces_one_transaction_attributed_to_the_agent() {
    let mut editor = Editor::new(Actor::human("designer"));
    let document = editor
        .open_document("worlds/city.cyworld")
        .expect("a document opens");
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"scene.create-entity","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let called = result(&replies, 1);
    assert_eq!(called.get("isError"), &Json::Bool(false));
    // The structured half beside the prose one: an agent that had to parse a sentence to learn
    // which entity was created would eventually get it wrong.
    assert!(!called.get("structuredContent").get("entity").is_null());

    let entry = editor
        .documents
        .get(document)
        .expect("open")
        .history()
        .entries()
        .last()
        .expect("one entry");
    assert!(entry.actor.is_agent());
    assert_eq!(entry.actor.intent(), Some("compose the opening scene"));
}

#[test]
fn a_refusal_comes_back_as_a_result_the_model_can_read_rather_than_a_swallowed_error() {
    // The protocol's own rule for tools, and the reason for it: a transport-level error is handled
    // by the client library and never reaches the model, which then cannot act on the reason.
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"scene.create-entity","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let called = result(&replies, 1);
    assert_eq!(called.get("isError"), &Json::Bool(true));
    let text = match called.get("content") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("content is not an array: {other:?}"),
    };
    assert!(text.contains("no document is open"), "{text}");
    assert!(
        text.contains("What would help: open a document first"),
        "{text}"
    );
}

#[test]
fn a_command_outside_the_connections_scope_is_refused_by_name() {
    let mut editor = Editor::new(Actor::human("designer"));
    editor
        .open_document("worlds/city.cyworld")
        .expect("a document opens");
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"file.save","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let text = match result(&replies, 1).get("content") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("content is not an array: {other:?}"),
    };
    assert!(text.contains("authoring"), "the scope is named: {text}");
}

#[test]
fn an_unknown_method_is_a_protocol_error_listing_what_there_is() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/invent"}"#,
        ],
        &mut editor,
    );
    let failure = replies[1].get("error");
    assert_eq!(failure.get("code").as_number(), Some(-32601.0));
    assert!(
        failure
            .get("data")
            .get("remedy")
            .as_text()
            .unwrap()
            .contains("resources/read"),
    );
}

#[test]
fn a_notification_is_never_answered() {
    // Replying to one produces a response matching no request, which most clients log and ignore —
    // so the defect is invisible until something stricter arrives.
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","method":"notifications/initialized"}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"ping"}"#,
        ],
        &mut editor,
    );
    assert_eq!(replies.len(), 2, "the notification produced no reply");
    assert_eq!(replies[1].get("id"), &Json::Number(3.0));
}

#[test]
fn a_malformed_line_is_answered_rather_than_ending_the_session() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            "this is not JSON",
            r#"{"jsonrpc":"2.0","id":4,"method":"ping"}"#,
        ],
        &mut editor,
    );
    assert!(!replies[1].get("error").is_null());
    assert_eq!(replies[1].get("id"), &Json::Null);
    assert_eq!(replies[2].get("id"), &Json::Number(4.0));
}

#[test]
fn the_resource_list_carries_the_read_surface_including_what_can_be_looked_at() {
    let mut editor = Editor::new(Actor::human("designer"));
    editor
        .open_document("worlds/city.cyworld")
        .expect("a document opens");
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"resources/list"}"#,
        ],
        &mut editor,
    );
    let uris: Vec<String> = match result(&replies, 1).get("resources") {
        Json::Array(items) => items
            .iter()
            .map(|item| item.get("uri").as_text().unwrap().to_string())
            .collect(),
        other => panic!("resources is not an array: {other:?}"),
    };
    for wanted in [
        "selection:",
        "documents:",
        "diagnostics:",
        "play:",
        "operations:",
        "sources:",
        "build:",
        "budget:",
        "viewport:",
        "viewport:overlays",
    ] {
        assert!(
            uris.iter().any(|uri| uri == wanted),
            "{wanted} is missing from {uris:?}"
        );
    }
    assert!(uris.iter().any(|uri| uri.starts_with("hierarchy:")));
    assert!(uris.iter().any(|uri| uri.starts_with("history:")));
}

#[test]
fn reading_the_scene_changes_nothing() {
    // "WHEN an agent reads the scene hierarchy THEN no document SHALL become dirty and no selection
    // SHALL change." Held here at the wire, because a transport that cached or normalised on the way
    // through would be a second place the guarantee could break.
    let mut editor = Editor::new(Actor::human("designer"));
    let document = editor
        .open_document("worlds/city.cyworld")
        .expect("a document opens");
    let before = editor.summary_revision();
    let replies = converse(
        &[
            INITIALIZE,
            &format!(
                r#"{{"jsonrpc":"2.0","id":2,"method":"resources/read","params":{{"uri":"hierarchy:{document}"}}}}"#
            ),
        ],
        &mut editor,
    );
    assert!(!result(&replies, 1).get("contents").is_null());
    assert!(!editor.documents.any_dirty());
    assert_eq!(editor.summary_revision(), before);
}

#[test]
fn the_viewport_comes_back_as_an_image_with_its_media_type() {
    // Task 3.4, at the wire. The image is the engine's own frame, delivered through the transport
    // the human's viewport uses, and the reply says which kind of image it is.
    //
    // One server across both halves, deliberately: it reads the focused viewport after the
    // runtime delivers a frame, without opening an unpumped agent viewport.
    let mut editor = Editor::new(Actor::human("designer"));
    let sink = Sink::default();
    let mut server = McpServer::new(sink.clone(), session());
    let registry = registry();
    let look = r#"{"jsonrpc":"2.0","id":2,"method":"resources/read","params":{"uri":"viewport:"}}"#;

    for line in [INITIALIZE, look] {
        server
            .handle(line, &mut editor, &registry, &mut RefuseEverything)
            .expect("the server answers");
    }
    let text = match result(&sink.replies(), 1).get("content") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("a refusal is content: {other:?}"),
    };
    assert!(text.contains("no frame has arrived"), "{text}");

    // The desktop transport pumps the focused viewport, so MCP reads that same runtime frame.
    let agent_viewport = editor.viewports.focused_id();
    let mailbox = Mailbox::new();
    mailbox.publish(PresentedFrame::new(
        cy_editor_protocol::FrameId::from_raw(21),
        ViewState::new(),
        FrameImage::Encoded(vec![0x89, b'P', b'N', b'G', 0x0d, 0x0a, 0x1a, 0x0a]),
        0,
    ));
    let mut transport = MailboxTransport::new(TransportKind::SharedTexture, mailbox);
    editor
        .viewports
        .all_mut()
        .get_mut(agent_viewport)
        .expect("open")
        .pump(&mut transport, 0);

    server
        .handle(look, &mut editor, &registry, &mut RefuseEverything)
        .expect("the server answers");
    let replies = sink.replies();
    let entry = match result(&replies, 2).get("contents") {
        Json::Array(items) => items[0].clone(),
        other => panic!("contents is not an array: {other:?}"),
    };
    assert_eq!(entry.get("uri").as_text(), Some("viewport:"));
    assert_eq!(entry.get("mimeType").as_text(), Some("image/png"));
    assert_eq!(entry.get("blob").as_text(), Some("iVBORw0KGgo="));
    assert_eq!(
        editor
            .viewports
            .all()
            .iter()
            .filter(|viewport| viewport.name == cy_editor_agent::observe::AGENT_VIEWPORT)
            .count(),
        0,
        "ordinary frame reads do not open an unpumped viewport"
    );
}

#[test]
fn the_whole_authoring_loop_runs_over_the_wire() {
    // `design.md` §3, as one conversation:
    //
    //     compose a scene -> write a gameplay script -> build and reload -> play -> LOOK -> decide
    //
    // The build is refused here for want of a Swift toolchain on every machine, and the reload for
    // want of a runtime; both refusals are part of the loop rather than a gap in it, because each
    // says what would make it work. Everything else runs end to end.
    let sandbox = Sandbox::new("loop");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor
        .open_document("worlds/city.cyworld")
        .expect("a document opens");

    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"scene.create-entity","arguments":{}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"source.write","arguments":{"path":"game/Player.swift","contents":"struct Player {}","expected_fingerprint":"missing","base":""}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"resources/read","params":{"uri":"sources:game/Player.swift"}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"resources/read","params":{"uri":"build:"}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"play.enter","arguments":{}}}"#,
            r#"{"jsonrpc":"2.0","id":7,"method":"resources/read","params":{"uri":"play:"}}"#,
            r#"{"jsonrpc":"2.0","id":8,"method":"resources/read","params":{"uri":"budget:"}}"#,
        ],
        &mut editor,
    );

    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        result(&replies, 2).get("isError"),
        &Json::Bool(false),
        "the script was written: {:?}",
        result(&replies, 2)
    );
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/Player.swift")).expect("written"),
        "struct Player {}"
    );

    let read_back = match result(&replies, 3).get("contents") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("contents is not an array: {other:?}"),
    };
    assert_eq!(read_back, "struct Player {}");

    let build = match result(&replies, 4).get("contents") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("contents is not an array: {other:?}"),
    };
    assert!(build.contains("never-built"), "{build}");

    assert_eq!(result(&replies, 5).get("isError"), &Json::Bool(false));
    let play = match result(&replies, 6).get("contents") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("contents is not an array: {other:?}"),
    };
    assert!(play.contains("connected: no"), "{play}");

    let budget = match result(&replies, 7).get("contents") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("contents is not an array: {other:?}"),
    };
    assert!(budget.contains("invocations"), "{budget}");
    assert!(budget.contains("compose the opening scene"), "{budget}");
}

#[test]
fn an_mcp_save_with_a_stale_fingerprint_reports_conflict_without_overwriting() {
    let sandbox = Sandbox::new("source-conflict");
    let path = sandbox.0.join("game/Player.swift");
    let base = "struct Player { var hp = 1 }";
    let disk = "struct Player { var hp = 3 }";
    let buffer = "struct Player { var hp = 2 }";
    std::fs::write(&path, base).expect("a writable temporary source");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    let expected = editor
        .sources
        .fingerprint("game/Player.swift")
        .expect("the source path is valid")
        .to_string();
    std::fs::write(&path, disk).expect("an external editor can change the source");
    let call = format!(
        r#"{{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{{"name":"source.write","arguments":{{"path":"game/Player.swift","contents":"{buffer}","expected_fingerprint":"{expected}","base":"{base}"}}}}}}"#
    );

    let replies = converse(&[INITIALIZE, &call], &mut editor);
    let result = result(&replies, 1);
    assert_eq!(result.get("isError"), &Json::Bool(false));
    let conflict = result.get("structuredContent");
    assert_eq!(conflict.get("conflict").as_text(), Some("true"));
    assert_eq!(conflict.get("base").as_text(), Some(base));
    assert_eq!(conflict.get("buffer").as_text(), Some(buffer));
    assert_eq!(conflict.get("disk").as_text(), Some(disk));
    assert_eq!(
        std::fs::read_to_string(path).expect("the source remains readable"),
        disk,
        "an MCP call must not silently replace an external edit"
    );
}

#[test]
fn a_headless_server_refuses_the_window_and_says_what_would_work() {
    let mut editor = Editor::new(Actor::human("designer"));
    let window = r#"{"jsonrpc":"2.0","id":2,"method":"resources/read","params":{"uri":"editor:window?panel=viewport"}}"#;
    let replies = converse(&[INITIALIZE, window], &mut editor);
    let text = match result(&replies, 1).get("content") {
        Json::Array(items) => items[0].get("text").as_text().unwrap().to_string(),
        other => panic!("a refusal is content: {other:?}"),
    };
    assert!(text.contains("headless"), "{text}");
    assert!(text.contains("--mcp"), "{text}");
}

#[test]
fn emitter_parameter_commands_save_reopen_and_undo_over_mcp() {
    use cy_editor_interface::specialised::vfx::VfxDocument;

    let sandbox = Sandbox::new("vfx-emitter-parameters");
    let reference = "game/sparks.cyvfxdoc";
    std::fs::write(
        sandbox.0.join(reference),
        VfxDocument::new("sparks").unwrap().encode_text().unwrap(),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"vfx.emitter.add","arguments":{"reference":"game/sparks.cyvfxdoc","name":"embers","target":"cpu","renderer":"Sprite"}}}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"vfx.emitter.parameter.set","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers","name":"speed","kind":"float","values":[2,0,0,0],"exposed":true}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&replies, 2).get("isError"), &Json::Bool(false));
    let read = || {
        VfxDocument::decode_text(&std::fs::read_to_string(sandbox.0.join(reference)).unwrap())
            .unwrap()
    };
    assert_eq!(
        read().emitter_parameters[0].parameter.value[0].to_bits(),
        2.0_f32.to_bits()
    );
    let refused = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"vfx.emitter.parameter.set","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"missing","name":"speed","kind":"float","values":[3,0,0,0],"exposed":true}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&refused, 1).get("isError"), &Json::Bool(true));
    assert_eq!(
        read().emitter_parameters[0].parameter.value[0].to_bits(),
        2.0_f32.to_bits()
    );
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(read().emitter_parameters.is_empty());
    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(read().emitter_parameters.len(), 1);
    let removed = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"vfx.emitter.remove","arguments":{"reference":"game/sparks.cyvfxdoc","emitter":"embers"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&removed, 1).get("isError"), &Json::Bool(false));
    assert!(read().emitter_parameters.is_empty());
}

#[test]
fn scene_effect_instances_keep_independent_overrides_through_mcp_and_world_reopen() {
    use cy_editor_core::value::Value;
    use cy_editor_documents::selection::Selection;
    use cy_editor_interface::inspector::{Control, GeneratedInspector};
    use cy_editor_reflection::Catalogue;

    let sandbox = Sandbox::new("vfx-scene-instances");
    write_scene_effect_sample(&sandbox);
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/city.cyworld").unwrap();

    let create = r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"scene.vfx-effect.create","arguments":{"asset":"game/sparks.cyvfxdoc"}}}"#;
    let first = converse(&[INITIALIZE, create], &mut editor);
    assert_eq!(result(&first, 1).get("isError"), &Json::Bool(false));
    let a = editor.selection.get().nodes().next().unwrap();
    let second = converse(&[INITIALIZE, create], &mut editor);
    assert_eq!(result(&second, 1).get("isError"), &Json::Bool(false));
    let b = editor.selection.get().nodes().next().unwrap();
    assert_ne!(a, b);
    assert_invalid_scene_integer_overrides(&mut editor, a);

    let active = editor.workspace.active().unwrap();
    let mut selected = Selection::new();
    selected.add_node(a);
    editor.selection.set(selected);
    let document = editor.documents.get(active).unwrap();
    let effect = document.schema().type_named("cy::vfx::Effect").unwrap();
    let effect_type = effect.id;
    let intensity = effect.field_named("system.intensity.float").unwrap().id;
    let mut inspector =
        GeneratedInspector::with_catalogue(Catalogue::of_document(document.schema()));
    inspector.refresh(&editor);
    let section = inspector
        .sections()
        .iter()
        .find(|section| section.title == "cy::vfx::Effect")
        .expect("the scene effect has a generated Inspector section");
    assert!(
        section
            .rows
            .iter()
            .any(|row| row.name == "emitter.embers.speed.float" && row.control == Control::Number)
    );
    inspector.begin_edit(effect_type, intensity, Value::Float(5.0));
    assert_eq!(inspector.commit_edit(&mut editor).unwrap(), 1);
    let document = editor.documents.get(active).unwrap();
    assert_eq!(
        document.content().field(a, effect_type, intensity),
        Some(&Value::Float(5.0))
    );
    assert_eq!(
        document.content().field(b, effect_type, intensity),
        Some(&Value::Float(1.0))
    );

    for (node, value) in [(a, 3), (b, 7)] {
        let request = format!(
            "{{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{{\"name\":\"scene.vfx-effect.parameter.set\",\"arguments\":{{\"entity\":\"{node}\",\"name\":\"intensity\",\"values\":[{value},0,0,0]}}}}}}"
        );
        let replies = converse(&[INITIALIZE, &request], &mut editor);
        assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));
    }
    let local = format!(
        "{{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{{\"name\":\"scene.vfx-effect.parameter.set\",\"arguments\":{{\"entity\":\"{a}\",\"emitter\":\"embers\",\"name\":\"speed\",\"values\":[9,0,0,0]}}}}}}"
    );
    let replies = converse(&[INITIALIZE, &local], &mut editor);
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(false));

    let folded = format!(
        "{{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{{\"name\":\"scene.vfx-effect.parameter.set\",\"arguments\":{{\"entity\":\"{a}\",\"name\":\"gravity\",\"values\":[2,0,0,0]}}}}}}"
    );
    let refusal = converse(&[INITIALIZE, &folded], &mut editor);
    assert_eq!(result(&refusal, 1).get("isError"), &Json::Bool(true));
    let undo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undo, 1).get("isError"), &Json::Bool(false));
    let active = editor.workspace.active().unwrap();
    let document = editor.documents.get(active).unwrap();
    let effect = document.schema().type_named("cy::vfx::Effect").unwrap();
    let speed = effect.field_named("emitter.embers.speed.float").unwrap().id;
    assert_eq!(
        document.content().field(a, effect.id, speed),
        Some(&Value::Float(2.0))
    );
    let redo = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redo, 1).get("isError"), &Json::Bool(false));

    assert_scene_effect_reopen(&editor, a, b);
}

fn write_scene_effect_sample(sandbox: &Sandbox) {
    use cy_editor_interface::specialised::vfx::{
        Emitter, EmitterParameter, Parameter, SimulationPath, VfxDocument,
    };

    let mut vfx = VfxDocument::new("sparks").unwrap();
    vfx.parameters.push(Parameter {
        name: "intensity".into(),
        kind: "float".into(),
        value: [1.0, 0.0, 0.0, 0.0],
        exposed: true,
    });
    vfx.parameters.push(Parameter {
        name: "gravity".into(),
        kind: "float".into(),
        value: [9.8, 0.0, 0.0, 0.0],
        exposed: false,
    });
    vfx.parameters.push(Parameter {
        name: "bursts".into(),
        kind: "int".into(),
        value: [2.0, 0.0, 0.0, 0.0],
        exposed: true,
    });
    vfx.emitters.push(Emitter {
        name: "embers".into(),
        path: SimulationPath::CpuRequired,
        renderer: "Sprite".into(),
        stages: Vec::new(),
        modules: Vec::new(),
        interfaces: Vec::new(),
        capacity: 1024,
        attributes: Vec::new(),
    });
    vfx.emitter_parameters.push(EmitterParameter {
        emitter: "embers".into(),
        parameter: Parameter {
            name: "speed".into(),
            kind: "float".into(),
            value: [2.0, 0.0, 0.0, 0.0],
            exposed: true,
        },
    });
    std::fs::write(
        sandbox.0.join("game/sparks.cyvfxdoc"),
        vfx.encode_text().unwrap(),
    )
    .unwrap();
}

fn assert_invalid_scene_integer_overrides(
    editor: &mut Editor,
    entity: cy_editor_core::ids::NodeId,
) {
    use cy_editor_core::value::Value;

    for value in ["2.5", "2147483648"] {
        let request = format!(
            "{{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{{\"name\":\"scene.vfx-effect.parameter.set\",\"arguments\":{{\"entity\":\"{entity}\",\"name\":\"bursts\",\"values\":[{value},0,0,0]}}}}}}"
        );
        let replies = converse(&[INITIALIZE, &request], editor);
        assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(true));
        let document = editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap();
        let effect = document.schema().type_named("cy::vfx::Effect").unwrap();
        let bursts = effect.field_named("system.bursts.int").unwrap();
        assert_eq!(
            document.content().field(entity, effect.id, bursts.id),
            Some(&Value::Int(2))
        );
    }
}

fn assert_scene_effect_reopen(
    editor: &Editor,
    a: cy_editor_core::ids::NodeId,
    b: cy_editor_core::ids::NodeId,
) {
    use cy_editor_core::value::Value;
    use cy_editor_documents::Document;

    let active = editor.workspace.active().unwrap();
    let saved = cy_editor_services::worldfile::write_world(editor.documents.get(active).unwrap());
    let mut reopened = Document::new("worlds/city.cyworld");
    cy_editor_services::worldfile::load(&saved, &mut reopened, Actor::human("reopen")).unwrap();
    let component = reopened.schema().type_named("cy::vfx::Effect").unwrap();
    let intensity = component.field_named("system.intensity.float").unwrap().id;
    let speed = component
        .field_named("emitter.embers.speed.float")
        .unwrap()
        .id;
    assert_eq!(
        reopened.content().field(a, component.id, intensity),
        Some(&Value::Float(3.0))
    );
    assert_eq!(
        reopened.content().field(b, component.id, intensity),
        Some(&Value::Float(7.0))
    );
    assert_eq!(
        reopened.content().field(a, component.id, speed),
        Some(&Value::Float(9.0))
    );
    assert_eq!(
        reopened.content().field(b, component.id, speed),
        Some(&Value::Float(2.0))
    );
}

/// The terrain panel's commands, driven over the wire the way the panel drives them through the
/// registry: create a root, add a layer, then undo and redo the layer in the one history.
#[test]
fn terrain_authoring_is_an_undoable_mcp_peer_of_the_terrain_panel() {
    use cy_editor_services::terrain::TerrainStack;

    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/terrain.cyworld").unwrap();
    let created = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"terrain.create","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&created, 1).get("isError"), &Json::Bool(false));
    let terrain = editor
        .selection
        .get()
        .nodes()
        .next()
        .expect("terrain.create selects the root it created");
    let layers = |editor: &Editor| {
        let document = editor
            .documents
            .get(editor.workspace.active().unwrap())
            .unwrap();
        TerrainStack::read(document, terrain)
            .expect("the root is a terrain")
            .layers
            .len()
    };
    assert_eq!(layers(&editor), 0);

    let add = format!(
        r#"{{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{{"name":"terrain.layer.add","arguments":{{"terrain":"{terrain}","name":"Grass","material":"materials/grass.cymat"}}}}}}"#
    );
    let added = converse(&[INITIALIZE, &add], &mut editor);
    assert_eq!(result(&added, 1).get("isError"), &Json::Bool(false));
    assert_eq!(layers(&editor), 1);

    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        layers(&editor),
        0,
        "undo removes the layer and keeps the root"
    );

    let redone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(layers(&editor), 1);
}

/// A person at the interface who confirms whatever is asked.
struct ConfirmEverything;

impl cy_editor_agent::session::Confirmer for ConfirmEverything {
    fn confirm(
        &mut self,
        _confirmation: &cy_editor_agent::session::Confirmation,
    ) -> cy_editor_agent::session::Decision {
        cy_editor_agent::session::Decision::Allow
    }
}

/// `converse`, with external effects in scope and a person confirming them.
fn converse_with_external_effects(lines: &[&str], editor: &mut Editor) -> Vec<Json> {
    let sink = Sink::default();
    let session = AgentSession::new(
        AgentIdentity {
            agent: "lighter".to_string(),
            session: "s-1".to_string(),
        },
        "bake the level's lightmaps",
        Scope::new(
            "lighting",
            DocumentScope::All,
            [
                EffectClass::Read,
                EffectClass::ReversibleMutation,
                EffectClass::ExternalEffect,
            ],
        )
        .with_directory("game/"),
        Budget::default(),
        "r-1",
        0,
    );
    let mut server = McpServer::new(sink.clone(), session);
    serve(
        lines.join("\n").as_bytes(),
        &mut server,
        editor,
        &registry(),
        &mut ConfirmEverything,
    )
    .expect("the conversation runs to the end of the input");
    sink.replies()
}

fn tool_reply(replies: &[Json], index: usize) -> (String, bool) {
    let reply = result(replies, index);
    let text = match reply.get("content") {
        Json::Array(items) => items
            .first()
            .and_then(|item| item.get("text").as_text())
            .unwrap_or_default()
            .to_string(),
        other => panic!("content is not an array: {other:?}"),
    };
    (text, reply.get("isError") == &Json::Bool(true))
}

/// The lighting editor's panel invokes these three and nothing else
/// (`cy-editor-shell`'s `LightingTool`); an agent reaches the same three here.
#[test]
fn the_lighting_editor_bake_and_density_view_are_mcp_tools() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"lighting.bake-lightmaps","arguments":{"description":"game/levels/corner.cylightmap"}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"lighting.cancel-lightmap-bake","arguments":{}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"viewport.view-mode.lightmap-density","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let tools = match result(&replies, 1).get("tools") {
        Json::Array(items) => items.clone(),
        other => panic!("tools is not an array: {other:?}"),
    };
    let described = |name: &str| {
        tools
            .iter()
            .find(|tool| tool.get("name").as_text() == Some(name))
            .and_then(|tool| tool.get("description").as_text())
            .unwrap_or_else(|| panic!("{name} is not a tool"))
            .to_string()
    };
    assert!(described("lighting.bake-lightmaps").contains("external-effect"));
    assert!(described("lighting.cancel-lightmap-bake").contains("Effect: read"));
    assert!(described("viewport.view-mode.lightmap-density").contains("Effect: read"));

    // A bake writes a cooked file, so a connection must be granted external effects to start one.
    let (refused, is_error) = tool_reply(&replies, 2);
    assert!(is_error && refused.contains("external-effect"), "{refused}");
    let (nothing, is_error) = tool_reply(&replies, 3);
    assert!(
        is_error && nothing.contains("no lightmap bake"),
        "{nothing}"
    );
    let (view, is_error) = tool_reply(&replies, 4);
    assert!(!is_error && view.contains("LightmapDensity"), "{view}");

    // In scope and confirmed, the bake is still held to the connection's directory.
    let replies = converse_with_external_effects(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"lighting.bake-lightmaps","arguments":{"description":"elsewhere/corner.cylightmap"}}}"#,
        ],
        &mut editor,
    );
    let (outside, is_error) = tool_reply(&replies, 1);
    assert!(
        is_error && outside.contains("does not include it") && outside.contains("game/"),
        "{outside}"
    );
}

/// One MCP tool call, answering whether the server reported an error, and the reply's text.
fn call_tool(
    editor: &mut Editor,
    id: u32,
    name: &str,
    arguments: &[(&str, &str)],
) -> (bool, String) {
    let replies = converse(&[INITIALIZE, &tool_call(id, name, arguments)], editor);
    let failed = result(&replies, 1).get("isError") == &Json::Bool(true);
    (failed, tool_text(&replies, 1))
}

/// Two entities with dynamic bodies, created over the wire.
fn two_bodies_over_the_wire(
    editor: &mut Editor,
) -> (cy_editor_core::ids::NodeId, cy_editor_core::ids::NodeId) {
    let mut bodies = Vec::new();
    for id in 2..4 {
        let (failed, text) = call_tool(editor, id, "scene.create-entity", &[]);
        assert!(!failed, "{text}");
        let node = editor
            .selection
            .get()
            .nodes()
            .next()
            .expect("the created entity");
        let (failed, text) = call_tool(
            editor,
            id + 10,
            "scene.add-body",
            &[("entity", &node.to_string())],
        );
        assert!(!failed, "{text}");
        bodies.push(node);
    }
    (bodies[0], bodies[1])
}

/// The door's joint's upper limit, compared by bits: the values crossed the wire as text.
fn upper_limit_is(editor: &Editor, door: cy_editor_core::ids::NodeId, expected: f32) -> bool {
    let document = editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap();
    cy_editor_services::joints::joint_of(document, door)
        .is_some_and(|joint| joint.limit[1].to_bits() == expected.to_bits())
}

/// The physics panel's commands, driven over the wire as the panel drives them through the
/// registry: two bodies, a hinge between them, a field changed, undo and redo in the one history,
/// the joint removed and restored, and a physics debug layer shown in the viewport.
#[test]
fn physics_authoring_is_an_undoable_mcp_peer_of_the_physics_panel() {
    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/joints.cyworld").unwrap();
    let (door, frame) = two_bodies_over_the_wire(&mut editor);
    let door_text = door.to_string();
    let entity = ("entity", door_text.as_str());

    let (failed, text) = call_tool(
        &mut editor,
        20,
        "physics.joint.add",
        &[entity, ("kind", "hinge"), ("target", &frame.to_string())],
    );
    assert!(!failed, "{text}");
    assert!(upper_limit_is(&editor, door, -1.0), "a hinge starts free");

    let set = [entity, ("field", "limit_max"), ("value", "0.5")];
    let (failed, text) = call_tool(&mut editor, 21, "physics.joint.set", &set);
    assert!(!failed, "{text}");
    assert!(upper_limit_is(&editor, door, 0.5));

    assert!(!call_tool(&mut editor, 22, "edit.undo", &[]).0);
    assert!(
        upper_limit_is(&editor, door, -1.0),
        "undo takes back the one field"
    );
    assert!(!call_tool(&mut editor, 23, "edit.redo", &[]).0);
    assert!(upper_limit_is(&editor, door, 0.5));

    assert!(!call_tool(&mut editor, 24, "physics.joint.remove", &[entity]).0);
    assert!(!upper_limit_is(&editor, door, 0.5), "the joint is gone");
    assert!(!call_tool(&mut editor, 25, "edit.undo", &[]).0);
    assert!(
        upper_limit_is(&editor, door, 0.5),
        "undo restores what was removed"
    );

    // A refusal comes back as a result the model can read, and changes nothing.
    let negative = [entity, ("field", "break_force"), ("value", "-3")];
    let (failed, text) = call_tool(&mut editor, 26, "physics.joint.set", &negative);
    assert!(failed, "a negative break force is refused");
    assert!(text.contains("negative"), "{text}");

    let (failed, text) = call_tool(
        &mut editor,
        27,
        "viewport.physics.colliders",
        &[("state", "on")],
    );
    assert!(!failed, "{text}");
    assert!(
        editor
            .viewports
            .focused()
            .physics
            .contains(cy_editor_viewport::PhysicsLayer::Colliders)
    );
}

/// The frames the editor writes to the fake runtime, read on a thread of their own so a test can
/// give up waiting instead of blocking on the pipe forever.
fn runtime_frames(mut runtime_reader: std::io::PipeReader) -> std::sync::mpsc::Receiver<Vec<u8>> {
    let (sender, frames) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        while let Ok(Some(frame)) = read_frame(&mut runtime_reader) {
            if sender.send(frame).is_err() {
                break;
            }
        }
    });
    frames
}

/// The next `terrain.evaluate` the editor sent the fake runtime, skipping catalogue discovery.
/// Fails, rather than hangs, when none arrives within five seconds.
fn next_terrain_request(
    frames: &std::sync::mpsc::Receiver<Vec<u8>>,
) -> (cy_editor_protocol::RequestId, Vec<u8>) {
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    loop {
        let left = deadline.saturating_duration_since(std::time::Instant::now());
        let frame = frames
            .recv_timeout(left)
            .expect("the editor sends terrain.evaluate within five seconds");
        if let Message::ServiceRequest {
            request,
            operation,
            payload,
            ..
        } = Message::decode(&frame).unwrap()
            && operation == "terrain.evaluate"
        {
            return (request, payload);
        }
    }
}

/// The stack of a request for what changed since `held`, the last answer the editor took.
fn stack_since(request: &[u8], held: u64) -> &[u8] {
    let mut header = cy_editor_core::codec::Reader::new(request);
    assert_eq!(
        header.u32().unwrap(),
        cy_editor_services::terrain_engine::TERRAIN_CHANGES_REQUEST_FORMAT,
        "format"
    );
    assert_eq!(header.u64().unwrap(), held, "the answer the editor holds");
    &request[4 + 8..]
}

/// An engine reply over a 3 x 3 lattice: `height` everywhere, holes where listed, one stale
/// region per entry.
fn terrain_reply(generation: u64, height: u16, holes: &[usize], stale: usize) -> Vec<u8> {
    let mut reply = Writer::new();
    reply.u32(1);
    reply.u64(generation);
    reply.u32(3);
    reply.f32(128.0);
    reply.f32(-512.0);
    reply.f32(1536.0);
    reply.u32(8 - 2 * u32::try_from(holes.len()).unwrap());
    reply.u32(u32::try_from(holes.len()).unwrap());
    reply.u32(u32::try_from(holes.len()).unwrap());
    reply.u32(u32::try_from(stale).unwrap());
    for _ in 0..stale {
        for value in [40.0_f32, 30.0, 90.0, 60.0] {
            reply.f32(value);
        }
    }
    for _ in 0..9 {
        reply.u8((height & 0xFF) as u8);
        reply.u8((height >> 8) as u8);
    }
    for _ in 0..4 {
        for byte in [0_u8, 0, 0, 0, 255, 0, 0, 0] {
            reply.u8(byte);
        }
    }
    for quad in 0..4 {
        reply.u8(u8::from(holes.contains(&quad)));
    }
    reply.finish()
}

fn answer_terrain(
    editor: &mut Editor,
    runtime_writer: &mut std::io::PipeWriter,
    request: cy_editor_protocol::RequestId,
    payload: Vec<u8>,
) {
    let generation = cy_editor_core::codec::Reader::new(&payload[4..])
        .u64()
        .unwrap();
    write_frame(
        runtime_writer,
        &Message::ServiceEvent {
            request,
            kind: ServiceEventKind::Completed,
            schema_version: 1,
            payload,
        }
        .encode(),
    )
    .unwrap();
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while editor
        .terrain
        .evaluation()
        .map(|evaluation| evaluation.generation)
        != Some(generation)
        && std::time::Instant::now() < deadline
    {
        editor.pump();
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
    assert_eq!(
        editor
            .terrain
            .evaluation()
            .map(|evaluation| evaluation.generation),
        Some(generation),
        "the engine's terrain reply must arrive"
    );
}

/// The brush tools over the wire: an agent sculpts and cuts a hole with `terrain.brush.apply`, the
/// editor sends each resulting stack to the engine's `terrain.evaluate`, `terrain.status` reports
/// what the engine answered, and `edit.undo` sends the engine the pre-stroke stack byte for byte.
#[test]
#[expect(
    clippy::too_many_lines,
    reason = "one conversation: stroke, status, hole, status, undo, status, undo, in order"
)]
fn terrain_brushes_are_evaluated_by_the_engine_and_undo_over_mcp() {
    use cy_editor_core::codec::Reader;

    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/terrain.cyworld").unwrap();
    let (editor_reader, mut runtime_writer) = std::io::pipe().unwrap();
    let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
    let frames = runtime_frames(runtime_reader);

    let created = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"terrain.create","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&created, 1).get("isError"), &Json::Bool(false));
    let terrain = editor
        .edited_terrain()
        .expect("terrain.create selects its root");
    let (request, before_stroke) = next_terrain_request(&frames);
    let mut header = Reader::new(&before_stroke);
    assert_eq!(header.u32().unwrap(), 2, "format");
    assert_eq!(header.u128().unwrap(), terrain.as_u128());
    answer_terrain(
        &mut editor,
        &mut runtime_writer,
        request,
        terrain_reply(1, 100, &[], 0),
    );

    let raise = format!(
        r#"{{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{{"name":"terrain.brush.apply","arguments":{{"terrain":"{terrain}","tool":"raise","points":"0.4 0.3; 0.5 0.35 0.8","radius":8,"strength":0.8,"falloff":0.5}}}}}}"#
    );
    let raised = converse(&[INITIALIZE, &raise], &mut editor);
    assert_eq!(result(&raised, 1).get("isError"), &Json::Bool(false));
    let (request, stroked) = next_terrain_request(&frames);
    let stroked = stack_since(&stroked, 1).to_vec();
    assert_ne!(stroked, before_stroke[4..]);
    let mut body = Reader::new(&stroked[16 + 12..]);
    assert_eq!(body.u32().unwrap(), 1, "one modifier");
    let _identity = body.u128().unwrap();
    assert_eq!(body.u8().unwrap(), 0, "a brush stroke");
    assert_eq!(body.u8().unwrap(), 1, "enabled");
    assert_eq!(body.u8().unwrap(), 0, "a sculpt names no layer");
    assert_eq!(body.u8().unwrap(), 0, "raise");
    assert!((body.f32().unwrap() - 8.0).abs() < f32::EPSILON);
    answer_terrain(
        &mut editor,
        &mut runtime_writer,
        request,
        terrain_reply(2, 140, &[], 1),
    );

    let status = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"terrain.status","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let reported = result(&status, 1).get("structuredContent");
    assert_eq!(reported.get("evaluated").as_text(), Some("true"));
    assert_eq!(reported.get("generation").as_text(), Some("2"));
    assert_eq!(reported.get("navigation_stale").as_text(), Some("true"));
    assert_eq!(
        reported.get("navigation_stale_regions").as_text(),
        Some("40 30 90 60")
    );
    let raised_digest = reported
        .get("heights_digest")
        .as_text()
        .unwrap()
        .to_string();

    let hole = format!(
        r#"{{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{{"name":"terrain.brush.apply","arguments":{{"terrain":"{terrain}","tool":"hole","points":"0.5 0.5"}}}}}}"#
    );
    let holed = converse(&[INITIALIZE, &hole], &mut editor);
    assert_eq!(result(&holed, 1).get("isError"), &Json::Bool(false));
    let (request, with_hole) = next_terrain_request(&frames);
    let mut body = Reader::new(&stack_since(&with_hole, 2)[16 + 12..]);
    assert_eq!(body.u32().unwrap(), 2, "raise, then the hole above it");
    answer_terrain(
        &mut editor,
        &mut runtime_writer,
        request,
        terrain_reply(3, 140, &[1], 1),
    );
    let status = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"terrain.status","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let reported = result(&status, 1).get("structuredContent");
    assert_eq!(reported.get("collision_holes").as_text(), Some("1"));
    assert_eq!(reported.get("rendered_hole_quads").as_text(), Some("1"));

    // Undo both strokes over MCP: each sends the engine the stack as it was, and the last is the
    // pre-stroke stack byte for byte.
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let (request, after_one_undo) = next_terrain_request(&frames);
    assert_eq!(
        stack_since(&after_one_undo, 3),
        stroked,
        "undoing the hole sends the raised stack again"
    );
    answer_terrain(
        &mut editor,
        &mut runtime_writer,
        request,
        terrain_reply(4, 140, &[], 1),
    );
    let status = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"terrain.status","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(
        result(&status, 1)
            .get("structuredContent")
            .get("heights_digest")
            .as_text(),
        Some(raised_digest.as_str())
    );
    let undone = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let (_, after_both) = next_terrain_request(&frames);
    assert_eq!(stack_since(&after_both, 4), &before_stroke[4..]);
}

/// Paint names its layer by order, and a sculpt or hole stroke naming one is refused.
/// The terrain panel's size, generator and heightmap forms over the wire: the same commands, one
/// undo each, and refusals an agent can read.
#[test]
fn terrain_size_and_generators_are_undoable_mcp_peers_of_the_panels_forms() {
    use cy_editor_services::terrain::TerrainStack;

    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/terrain.cyworld").unwrap();
    let (failed, text) = call_tool(&mut editor, 2, "terrain.create", &[]);
    assert!(!failed, "{text}");
    let root = editor.edited_terrain().unwrap();
    let id = root.to_string();
    let terrain = ("terrain", id.as_str());
    let stack = |editor: &Editor| {
        let document = editor.workspace.active().unwrap();
        TerrainStack::read(editor.documents.get(document).unwrap(), root).unwrap()
    };
    let calls: [(&str, &[(&str, &str)]); 5] = [
        (
            "terrain.resize",
            &[terrain, ("extent", "512"), ("tiles", "8")],
        ),
        ("terrain.noise.add", &[terrain, ("amplitude", "9.5")]),
        ("terrain.erosion.add", &[terrain, ("passes", "4")]),
        ("terrain.crater.add", &[terrain, ("at", "0.4 0.6")]),
        ("terrain.road.add", &[terrain, ("points", "0 0.5; 1 0.5")]),
    ];
    for (id, (name, arguments)) in (3..).zip(calls) {
        let before = stack(&editor);
        let (failed, text) = call_tool(&mut editor, id, name, arguments);
        assert!(!failed, "{name}: {text}");
        let after = stack(&editor);
        assert_ne!(after, before, "{name}");
        assert!(!call_tool(&mut editor, id + 20, "edit.undo", &[]).0);
        assert_eq!(stack(&editor), before, "undo of {name}");
        assert!(!call_tool(&mut editor, id + 40, "edit.redo", &[]).0);
        assert_eq!(stack(&editor), after, "redo of {name}");
    }
    let authored = stack(&editor);
    assert_eq!((authored.size.extent, authored.size.tiles), (512.0, 8));
    let kinds: Vec<&str> = authored.modifiers.iter().map(|m| m.kind.as_str()).collect();
    assert_eq!(kinds, ["noise", "erosion", "crater", "road"]);

    let noise = authored.modifiers[0].id.to_string();
    let edit = |value| {
        [
            ("modifier", noise.as_str()),
            ("parameter", "octaves"),
            ("value", value),
        ]
    };
    let (failed, text) = call_tool(&mut editor, 60, "terrain.modifier.set", &edit("7"));
    assert!(!failed, "{text}");
    assert_eq!(stack(&editor).modifiers[0].numbers.iterations, 7);
    let (failed, text) = call_tool(&mut editor, 61, "terrain.modifier.set", &edit("40"));
    assert!(failed && text.contains("from 1 to 12"), "{text}");
    let grid = [
        terrain,
        ("source", "terrain/island.r16"),
        ("resolution", "500"),
        ("sample-format", "u16-le"),
        ("sample-metres", "1"),
        ("height-min", "0"),
        ("height-max", "100"),
    ];
    let (failed, text) = call_tool(&mut editor, 62, "terrain.heightmap.import", &grid);
    assert!(
        failed && text.contains("whole number of terrain tiles"),
        "{text}"
    );
}

#[test]
fn terrain_paint_over_mcp_requires_a_layer_and_a_hole_refuses_one() {
    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/terrain.cyworld").unwrap();
    converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"terrain.create","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let terrain = editor.edited_terrain().unwrap();
    let add = format!(
        r#"{{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{{"name":"terrain.layer.add","arguments":{{"terrain":"{terrain}","name":"Rock","material":"materials/rock.cymat"}}}}}}"#
    );
    let added = converse(&[INITIALIZE, &add], &mut editor);
    let layer = result(&added, 1)
        .get("structuredContent")
        .get("layer")
        .as_text()
        .unwrap()
        .to_string();
    let call = |id: u32, tool: &str, layer: &str| {
        format!(
            r#"{{"jsonrpc":"2.0","id":{id},"method":"tools/call","params":{{"name":"terrain.brush.apply","arguments":{{"terrain":"{terrain}","tool":"{tool}","layer":"{layer}","points":"0.2 0.2"}}}}}}"#
        )
    };
    let replies = converse(
        &[
            INITIALIZE,
            &call(4, "paint", ""),
            &call(5, "hole", &layer),
            &call(6, "paint", &layer),
        ],
        &mut editor,
    );
    assert_eq!(result(&replies, 1).get("isError"), &Json::Bool(true));
    assert_eq!(result(&replies, 2).get("isError"), &Json::Bool(true));
    assert_eq!(result(&replies, 3).get("isError"), &Json::Bool(false));
    let document = editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap();
    let request = cy_editor_services::terrain_engine::evaluation_request(document, terrain)
        .unwrap()
        .unwrap();
    let mut body = cy_editor_core::codec::Reader::new(&request[4 + 16 + 12..]);
    assert_eq!(body.u32().unwrap(), 1);
    let _identity = body.u128().unwrap();
    assert_eq!(body.u8().unwrap(), 0, "a brush stroke");
    assert_eq!(body.u8().unwrap(), 1, "enabled");
    assert_eq!(
        body.u8().unwrap(),
        1,
        "the first layer is layer 1; 0 is the base"
    );
    assert_eq!(body.u8().unwrap(), 4, "paint");
}

// --- Navigation authoring (issue #28) -------------------------------------------------------------

/// Every `navigation.*` command `cy_editor_services::navmesh` registers.
const NAVIGATION_TOOLS: [&str; 18] = [
    "navigation.world.create",
    "navigation.settings.get",
    "navigation.settings.set",
    "navigation.overlay.set",
    "navigation.bake",
    "navigation.bake.status",
    "navigation.surface.add",
    "navigation.surface.set",
    "navigation.obstacle.add",
    "navigation.obstacle.set",
    "navigation.area.add",
    "navigation.area.set",
    "navigation.link.add",
    "navigation.link.set",
    "navigation.component.remove",
    "navigation.path.query",
    "navigation.flowfield.query",
    "navigation.point.pick",
];

#[test]
fn navigation_tools_are_projected_over_mcp() {
    let mut editor = Editor::new(Actor::human("designer"));
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#,
        ],
        &mut editor,
    );
    let Json::Array(tools) = result(&replies, 1).get("tools") else {
        panic!("tools/list must contain the registry projection");
    };
    for command in NAVIGATION_TOOLS {
        assert!(
            tools
                .iter()
                .any(|tool| tool.get("name").as_text() == Some(command)),
            "{command} must be available over MCP"
        );
    }
}

/// What the fake runtime saw before the navigation request it waited for.
struct NavigationRequest {
    request: cy_editor_protocol::RequestId,
    payload: Vec<u8>,
    synced: Vec<Message>,
}

/// Read what the editor sent until the service request `expected`, keeping world syncs.
fn navigation_request(reader: &mut std::io::PipeReader, expected: &str) -> NavigationRequest {
    let mut synced = Vec::new();
    for _ in 0..64 {
        let message = Message::decode(&read_frame(reader).unwrap().unwrap()).unwrap();
        match message {
            Message::ServiceRequest {
                request,
                operation,
                payload,
                schema_version,
            } if operation == expected => {
                assert_eq!(schema_version, 1);
                return NavigationRequest {
                    request,
                    payload,
                    synced,
                };
            }
            Message::ServiceRequest { operation, .. } => {
                assert!(
                    !operation.starts_with("navigation."),
                    "unexpected {operation} while waiting for {expected}"
                );
            }
            message @ (Message::SyncWorld { .. } | Message::Apply { .. }) => synced.push(message),
            _ => {}
        }
    }
    panic!("the editor never asked the engine for {expected}");
}

fn reply_navigation(
    writer: &mut std::io::PipeWriter,
    request: cy_editor_protocol::RequestId,
    kind: ServiceEventKind,
    payload: Vec<u8>,
) {
    write_frame(
        writer,
        &Message::ServiceEvent {
            request,
            kind,
            schema_version: 1,
            payload,
        }
        .encode(),
    )
    .unwrap();
}

/// A `navigation.bake` COMPLETED payload for one non-empty tile, as `encode_completed` writes it.
fn navigation_bake_completed(world: u32, identity: u64, fingerprint: u64) -> Vec<u8> {
    let mut payload = Writer::new();
    payload.u32(world);
    payload.u64(fingerprint);
    payload.u64(identity);
    payload.text(&format!("navigation/{identity:016x}.cynavmesh"));
    for counter in [12_u32, 0, 0, 40, 6, 14] {
        payload.u32(counter);
    }
    payload.u64(1000);
    payload.u8(1);
    payload.u32(1);
    payload.u32(0);
    payload.u32(0);
    payload.u32(1);
    for coordinate in [0_u32, 0, 0] {
        payload.u32(coordinate);
    }
    payload.u32(6);
    payload.u8(0);
    payload.u64(0xD1CE);
    payload.finish()
}

fn navigation_path_answer(found: bool) -> Vec<u8> {
    let mut payload = Writer::new();
    payload.u8(u8::from(found));
    payload.u8(0);
    payload.u8(0);
    payload.f32(if found { 11.5 } else { 0.0 });
    payload.u32(7);
    payload.u32(if found { 2 } else { 0 });
    if found {
        for point in [[1.0_f32, 0.0, 8.0], [15.0, 0.0, 8.0]] {
            for lane in point {
                payload.f32(lane);
            }
            payload.u8(0);
        }
    }
    payload.finish()
}

fn recorded_bake_identity(editor: &Editor) -> u64 {
    let document = editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap();
    cy_editor_services::navmesh::NavmeshSettings::find(document, 1)
        .map_or(0, |settings| settings.bake_identity)
}

fn active_history(editor: &Editor) -> Vec<String> {
    editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap()
        .history()
        .entries()
        .iter()
        .map(|entry| entry.name.clone())
        .collect()
}

fn pump_until(editor: &mut Editor, done: impl Fn(&Editor) -> bool) {
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while !done(editor) && std::time::Instant::now() < deadline {
        editor.pump();
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
    assert!(
        done(editor),
        "the editor did not settle the engine's answer"
    );
}

type Gesture = (&'static str, Vec<(&'static str, &'static str)>);

/// The authoring gestures of criterion 4, before the bake.
fn navigation_gestures() -> Vec<Gesture> {
    vec![
        ("navigation.world.create", vec![]),
        (
            "navigation.settings.set",
            vec![("values", "agent_radius=0.25; tile_size=8; backend=engine")],
        ),
        (
            "navigation.obstacle.add",
            vec![("values", "shape.offset=4, 0, 4; shape.radius=1")],
        ),
        (
            "navigation.overlay.set",
            vec![("overlays", "polygons, obstacles")],
        ),
    ]
}

fn assert_tools_succeeded(replies: &[Json], indices: std::ops::RangeInclusive<usize>) {
    for index in indices {
        assert_eq!(
            result(replies, index).get("isError"),
            &Json::Bool(false),
            "{}",
            tool_text(replies, index)
        );
    }
}

/// The `navigation.bake` request the settings of criterion 4 produce: world 1, the edited radius
/// and tile size, every layer and tag, the engine back end.
fn edited_bake_request() -> Vec<u8> {
    let mut expected = Writer::new();
    expected.u32(1);
    for value in [0.25_f32, 2.0, 45.0, 0.4, 0.3, 0.2, 8.0] {
        expected.f32(value);
    }
    expected.u64(u64::MAX);
    expected.u64(u64::MAX);
    expected.u8(1);
    expected.finish()
}

fn one_tile_progress() -> Vec<u8> {
    let mut progress = Writer::new();
    progress.u32(1);
    progress.u32(1);
    for field in [0_u32, 0, 0, 6] {
        progress.u32(field);
    }
    progress.u8(0);
    progress.u64(0xD1CE);
    progress.finish()
}

/// After undoing the bake, the overlay and the obstacle: the settings edit is all that is left.
fn assert_only_the_settings_edit_remains(editor: &Editor) {
    use cy_editor_services::navmesh::NavmeshSettings;
    let document = editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap();
    let settings = NavmeshSettings::find(document, 1).unwrap();
    assert!((settings.settings.agent_radius - 0.25).abs() < f32::EPSILON);
    assert_eq!(settings.overlay, 0, "the overlay edit is undone");
    assert_eq!(
        document.content().nodes().count(),
        1,
        "the obstacle node is undone"
    );
}

/// The history the desktop records for the same gestures, through the same registry.
fn desktop_history(gestures: &[Gesture]) -> Vec<String> {
    let mut desktop = Editor::new(Actor::human("designer"));
    desktop.open_document("worlds/nav.cyworld").unwrap();
    let registry = registry();
    for (name, arguments) in gestures {
        let arguments = arguments.iter().fold(
            cy_editor_commands::registry::Arguments::new(),
            |arguments, (key, value)| {
                arguments.with(*key, cy_editor_core::value::Value::Text((*value).into()))
            },
        );
        desktop
            .invoke(&registry, name, &Scope::unrestricted(), &arguments)
            .unwrap();
    }
    active_history(&desktop)
}

/// Run the gestures and a bake over MCP; the fake runtime answers the bake. Returns the history.
fn author_and_bake_over_mcp(
    editor: &mut Editor,
    runtime_reader: &mut std::io::PipeReader,
    runtime_writer: &mut std::io::PipeWriter,
) -> Vec<String> {
    let mut lines: Vec<String> = vec![INITIALIZE.to_string()];
    for (id, (name, arguments)) in (2_u32..).zip(navigation_gestures()) {
        lines.push(tool_call(id, name, &arguments));
    }
    lines.push(tool_call(9, "navigation.bake", &[]));
    let lines: Vec<&str> = lines.iter().map(String::as_str).collect();
    let replies = converse(&lines, editor);
    assert_tools_succeeded(&replies, 1..=5);
    assert_eq!(active_history(editor).len(), 4, "one entry per gesture");

    let bake = navigation_request(runtime_reader, "navigation.bake");
    assert_eq!(
        bake.payload,
        edited_bake_request(),
        "the bake carries the edited settings"
    );
    reply_navigation(
        runtime_writer,
        bake.request,
        ServiceEventKind::Progress,
        one_tile_progress(),
    );
    reply_navigation(
        runtime_writer,
        bake.request,
        ServiceEventKind::Completed,
        navigation_bake_completed(1, 0xBA4E_0001, 0xF1_0001),
    );
    pump_until(editor, |editor| {
        recorded_bake_identity(editor) == 0xBA4E_0001
    });
    active_history(editor)
}

/// Issue #28 criterion 4: settings, component and bake edits undo and redo over MCP, one history
/// entry each, and the history is the one the desktop produces for the same gestures.
#[test]
fn navigation_settings_component_and_bake_edits_undo_and_redo_over_mcp() {
    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/nav.cyworld").unwrap();
    let (mut runtime_reader, mut runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let history = author_and_bake_over_mcp(&mut editor, &mut runtime_reader, &mut runtime_writer);
    assert_eq!(
        history.len(),
        5,
        "the completed bake is exactly one entry: {history:?}"
    );
    let document = editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap();
    assert!(
        document.history().entries()[4].actor.is_agent(),
        "the bake is the agent's"
    );

    let undo = tool_call(10, "edit.undo", &[]);
    let replies = converse(&[INITIALIZE, &undo], &mut editor);
    assert_tools_succeeded(&replies, 1..=1);
    assert_eq!(
        recorded_bake_identity(&editor),
        0,
        "undo restores the unbaked identity"
    );
    let replies = converse(&[INITIALIZE, &undo, &undo], &mut editor);
    assert_tools_succeeded(&replies, 1..=2);
    assert_only_the_settings_edit_remains(&editor);

    let redo = tool_call(11, "edit.redo", &[]);
    let replies = converse(&[INITIALIZE, &redo, &redo, &redo], &mut editor);
    assert_tools_succeeded(&replies, 1..=3);
    assert_eq!(
        recorded_bake_identity(&editor),
        0xBA4E_0001,
        "redo restores the bake"
    );
    assert_eq!(active_history(&editor), history);
    assert_eq!(
        desktop_history(&navigation_gestures()),
        history[..4].to_vec()
    );
    drop(runtime_writer);
}

/// Every operation of every transaction the editor applied to the runtime's world.
fn applied_operations(synced: &[Message]) -> Vec<cy_editor_documents::operation::Operation> {
    synced
        .iter()
        .filter_map(|message| match message {
            Message::Apply { transaction, .. } => Some(
                cy_editor_documents::transaction::Transaction::decode(
                    &mut cy_editor_core::codec::Reader::new(transaction),
                )
                .unwrap()
                .operations,
            ),
            _ => None,
        })
        .flatten()
        .collect()
}

/// The `navigation.path.query` request from (1, 0, 8) to (15, 0, 8) with the default extents.
fn corridor_path_request() -> Vec<u8> {
    let mut expected = Writer::new();
    expected.u32(1);
    for lane in [1.0_f32, 0.0, 8.0, 15.0, 0.0, 8.0, 1.0, 2.0, 1.0] {
        expected.f32(lane);
    }
    expected.finish()
}

fn corridor_path_call(id: u32) -> String {
    tool_call(
        id,
        "navigation.path.query",
        &[("start", "1, 0, 8"), ("end", "15, 0, 8")],
    )
}

/// Answer the path query the runtime was asked, and wait for the editor to hold the answer.
fn answer_path(
    editor: &mut Editor,
    runtime_writer: &mut std::io::PipeWriter,
    request: cy_editor_protocol::RequestId,
    found: bool,
) {
    reply_navigation(
        runtime_writer,
        request,
        ServiceEventKind::Completed,
        navigation_path_answer(found),
    );
    pump_until(editor, |editor| {
        editor
            .navmesh
            .path()
            .is_some_and(|path| path.found == found)
            && editor.navmesh.pending_request().is_none()
    });
}

/// Issue #28 criterion 3, editor side: an obstacle added and removed over MCP reaches the engine
/// as a synced component, and each test path after it is asked of the engine.
#[test]
fn navigation_obstacle_add_and_remove_reach_the_engine_over_mcp() {
    use cy_editor_core::value::Value;
    use cy_editor_documents::operation::Operation;

    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/nav.cyworld").unwrap();
    let (mut runtime_reader, mut runtime_writer) = install_vfx_stage_catalogue(&mut editor);
    let add = tool_call(
        3,
        "navigation.obstacle.add",
        &[("values", "shape.offset=8, 0, 8; shape.radius=1.5")],
    );
    let create = tool_call(2, "navigation.world.create", &[]);
    let replies = converse(
        &[INITIALIZE, &create, &add, &corridor_path_call(4)],
        &mut editor,
    );
    assert_tools_succeeded(&replies, 1..=3);
    let node = editor
        .selection
        .get()
        .nodes()
        .next()
        .expect("the new obstacle is selected");
    let schema = editor
        .documents
        .get(editor.workspace.active().unwrap())
        .unwrap()
        .schema();
    let obstacle = schema.type_named("NavObstacle").unwrap().id;
    let offset = schema
        .type_named("NavObstacle")
        .unwrap()
        .field_named("shape.offset")
        .unwrap()
        .id;

    let blocked = navigation_request(&mut runtime_reader, "navigation.path.query");
    assert_eq!(blocked.payload, corridor_path_request());
    let added = applied_operations(&blocked.synced)
        .into_iter()
        .any(|operation| {
            matches!(
                operation,
                Operation::AddComponent { node: at, component, after }
                    if at == node
                        && component == obstacle
                        && after.contains(&(offset, Value::Vec3([8.0, 0.0, 8.0])))
            )
        });
    assert!(
        added,
        "the engine received the NavObstacle before the path query"
    );
    answer_path(&mut editor, &mut runtime_writer, blocked.request, false);

    let remove = tool_call(
        5,
        "navigation.component.remove",
        &[("node", &node.to_string()), ("component", "obstacle")],
    );
    let replies = converse(&[INITIALIZE, &remove, &corridor_path_call(6)], &mut editor);
    assert_tools_succeeded(&replies, 1..=2);
    let restored = navigation_request(&mut runtime_reader, "navigation.path.query");
    let removed = applied_operations(&restored.synced)
        .into_iter()
        .any(|operation| {
            matches!(
                operation,
                Operation::RemoveComponent { node: at, component, .. }
                    if at == node && component == obstacle
            )
        });
    assert!(
        removed,
        "the engine received the removal before the second path query"
    );
    answer_path(&mut editor, &mut runtime_writer, restored.request, true);
    let status = tool_call(7, "navigation.bake.status", &[]);
    let replies = converse(&[INITIALIZE, &status], &mut editor);
    assert!(tool_text(&replies, 1).contains("path_found"));
    drop(runtime_writer);
}

// --- Audio (#29) -----------------------------------------------------------------------------------

/// The engine's audio fixtures: the bytes `cy_test_integration_editor_backend_audio` submits and
/// the replies it produced. See `src/editor_backend/tests/test_audio_service.cpp`.
fn engine_audio_fixture(name: &str) -> Vec<u8> {
    let path = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("../../../src/editor_backend/tests/data")
        .join(name);
    std::fs::read(&path).unwrap_or_else(|error| panic!("{}: {error}", path.display()))
}

/// What the audio double was asked: every `audio.*` operation with its payload, and the plays.
#[derive(Default)]
struct AudioAsked {
    requests: Vec<(String, Vec<u8>)>,
    plays: Vec<String>,
}

/// A runtime that answers `audio.*` with the ENGINE'S OWN replies, byte for byte: the state after
/// the canonical mixer and preview, and after Play started the world's sources.
fn audio_runtime_double(editor: &mut Editor) -> Arc<Mutex<AudioAsked>> {
    let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
    let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
    let asked = Arc::new(Mutex::new(AudioAsked::default()));
    let recorded = Arc::clone(&asked);
    let state = engine_audio_fixture("audio_state_v1.wire");
    let playing = engine_audio_fixture("audio_state_play_v1.wire");
    let vocabulary = engine_audio_fixture("audio_capabilities_v1.wire");
    std::thread::spawn(move || {
        let (mut reader, mut writer) = (runtime_reader, runtime_writer);
        let mut sounding = false;
        let _ = cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| {
            let mut asked = recorded.lock().unwrap();
            Some(match message {
                Message::ServiceRequest {
                    request,
                    operation,
                    payload,
                    ..
                } => {
                    let (kind, reply) = if operation == "audio.capabilities.get" {
                        (ServiceEventKind::Completed, vocabulary.clone())
                    } else if operation.starts_with("audio.") {
                        let reply = if sounding { &playing } else { &state };
                        (ServiceEventKind::Completed, reply.clone())
                    } else {
                        let mut failure = Writer::new();
                        failure.u32(1);
                        failure.text("operation-unsupported");
                        failure.text("the audio double serves audio only");
                        (ServiceEventKind::Failed, failure.finish())
                    };
                    if operation.starts_with("audio.") {
                        asked.requests.push((operation, payload));
                    }
                    vec![Message::ServiceEvent {
                        request,
                        kind,
                        schema_version: 1,
                        payload: reply,
                    }]
                }
                Message::Play {
                    request,
                    state,
                    mode,
                } => {
                    sounding = state == "playing";
                    asked.plays.push(state.clone());
                    vec![Message::Playing {
                        request,
                        state,
                        mode,
                        detail: "1 entities; audio: 1 source(s) on null".into(),
                    }]
                }
                Message::Apply { request, .. } | Message::SyncWorld { request, .. } => {
                    vec![Message::Applied {
                        request,
                        frame: cy_editor_protocol::FrameId::from_raw(1),
                        observed: Vec::new(),
                    }]
                }
                _ => Vec::new(),
            })
        });
    });
    asked
}

/// Pump the editor until the double has answered everything the editor queued.
fn settle_audio(editor: &mut Editor) {
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    loop {
        editor.pump();
        if !editor.backend.audio.pending() && editor.backend.audio.vocabulary().is_some() {
            return;
        }
        assert!(
            std::time::Instant::now() < deadline,
            "the audio requests were never answered"
        );
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
}

fn last_audio_payload(asked: &Arc<Mutex<AudioAsked>>, operation: &str) -> Vec<u8> {
    let asked = asked.lock().unwrap();
    let Some((_, payload)) = asked
        .requests
        .iter()
        .rev()
        .find(|(sent, _)| sent == operation)
    else {
        panic!("the engine was never sent {operation}");
    };
    payload.clone()
}

/// A structured result, which the wire carries as text.
fn structured(replies: &[Json], index: usize, key: &str) -> String {
    result(replies, index)
        .get("structuredContent")
        .get(key)
        .as_text()
        .unwrap_or_else(|| panic!("no {key} in the result"))
        .to_owned()
}

fn structured_number(replies: &[Json], index: usize, key: &str) -> f64 {
    structured(replies, index, key)
        .parse()
        .unwrap_or_else(|_| panic!("{key} is not a number"))
}

#[test]
fn the_mixer_is_an_undoable_mcp_peer_of_the_panel_and_reaches_the_engine() {
    let sandbox = Sandbox::new("audio-mixer");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/audio.cyworld").unwrap();
    let asked = audio_runtime_double(&mut editor);

    // The canonical mixer, authored call by call — the same text the engine's suite applies.
    let authored = converse(
        &[
            INITIALIZE,
            &tool_call(2, "audio.bus.add", &[("name", "Music")]),
            &tool_call(3, "audio.bus.add", &[("name", "SFX")]),
            &tool_call(4, "audio.bus.add", &[("name", "Reverb")]),
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"audio.bus.volume","arguments":{"name":"Music","volume":0.5}}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"audio.bus.volume","arguments":{"name":"SFX","volume":0.8}}}"#,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"audio.bus.volume","arguments":{"name":"Reverb","volume":0.6}}}"#,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"audio.bus.send","arguments":{"from":"SFX","to":"Reverb","level":0.3}}}"#,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"audio.bus.effect.add","arguments":{"bus":"Master","kind":"limiter","a":0.95,"b":0}}}"#,
            r#"{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"audio.bus.effect.add","arguments":{"bus":"SFX","kind":"low-pass","a":0,"b":0.5}}}"#,
            // A send back into its own source is the cycle the engine would never finish mixing.
            r#"{"jsonrpc":"2.0","id":11,"method":"tools/call","params":{"name":"audio.bus.send","arguments":{"from":"Reverb","to":"SFX","level":0.5}}}"#,
        ],
        &mut editor,
    );
    for index in 1..=9 {
        assert_eq!(
            result(&authored, index).get("isError"),
            &Json::Bool(false),
            "{}",
            tool_text(&authored, index)
        );
    }
    assert_eq!(result(&authored, 10).get("isError"), &Json::Bool(true));
    assert!(tool_text(&authored, 10).contains("cycle"));
    let canonical = engine_audio_fixture("audio_mixer_v1.cymixer");
    let on_disk = std::fs::read(sandbox.0.join("game/audio/mixer.cymixer")).unwrap();
    assert_eq!(
        String::from_utf8_lossy(&on_disk),
        String::from_utf8_lossy(&canonical),
        "the MCP-authored mixer is the text the engine's suite applies"
    );

    settle_audio(&mut editor);
    assert_eq!(
        last_audio_payload(&asked, "audio.mixer.apply"),
        canonical,
        "every save went to the engine, the last one last"
    );
    let status = converse(
        &[INITIALIZE, &tool_call(12, "audio.status", &[])],
        &mut editor,
    );
    // The engine's numbers, not the editor's: decoded from the reply `unit` produced.
    assert_eq!(structured(&status, 1, "backend"), "null");
    assert!((structured_number(&status, 1, "bus.Music.volume") - 0.5).abs() < 1e-6);
    assert!(
        structured(&status, 1, "bus.SFX.route").contains("sends=[Reverb:0.3] effects=[low-pass]")
    );

    // Undo goes back one transaction, and the engine is sent what the file now says.
    let undone = converse(&[INITIALIZE, &tool_call(13, "edit.undo", &[])], &mut editor);
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let reverted = std::fs::read_to_string(sandbox.0.join("game/audio/mixer.cymixer")).unwrap();
    assert!(!reverted.contains("effect SFX"), "{reverted}");
    settle_audio(&mut editor);
    assert_eq!(
        last_audio_payload(&asked, "audio.mixer.apply"),
        reverted.into_bytes()
    );
    let redone = converse(&[INITIALIZE, &tool_call(14, "edit.redo", &[])], &mut editor);
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    settle_audio(&mut editor);
    assert_eq!(last_audio_payload(&asked, "audio.mixer.apply"), canonical);
    assert_eq!(
        std::fs::read(sandbox.0.join("game/audio/mixer.cymixer")).unwrap(),
        canonical
    );
}

#[test]
fn a_cue_and_a_spatial_source_preview_through_the_engine_over_mcp() {
    let sandbox = Sandbox::new("audio-cue");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/audio.cyworld").unwrap();
    let asked = audio_runtime_double(&mut editor);
    std::fs::create_dir_all(sandbox.0.join("game/audio")).unwrap();
    std::fs::write(
        sandbox.0.join("game/audio/mixer.cymixer"),
        engine_audio_fixture("audio_mixer_v1.cymixer"),
    )
    .unwrap();

    let saved = converse_within(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "audio.cue.save",
                &[
                    ("reference", "audio/cues/ping.cycue"),
                    ("clip", "tone:660:0.5"),
                    ("bus", "SFX"),
                ],
            ),
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"audio.source.create","arguments":{"cue":"audio/cues/ping.cycue","at":[3,0,0],"min_distance":1,"max_distance":50,"attenuation":"inverse"}}}"#,
        ],
        &mut editor,
        "audio/",
    );
    assert_eq!(
        result(&saved, 1).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&saved, 1)
    );
    assert_eq!(
        std::fs::read(sandbox.0.join("audio/cues/ping.cycue")).unwrap(),
        engine_audio_fixture("audio_cue_v1.cycue")
    );
    assert_eq!(result(&saved, 2).get("isError"), &Json::Bool(false));
    let entity = structured(&saved, 2, "entity");

    // The viewport camera starts at the origin looking down -Z, so the request is exactly the one
    // the engine's suite submits: the source three metres to the listener's right.
    let previewed = converse(
        &[
            INITIALIZE,
            &tool_call(4, "audio.source.preview", &[("entity", &entity)]),
        ],
        &mut editor,
    );
    assert_eq!(
        result(&previewed, 1).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&previewed, 1)
    );
    settle_audio(&mut editor);
    assert_eq!(
        last_audio_payload(&asked, "audio.cue.preview"),
        engine_audio_fixture("audio_cue_preview_v1.wire")
    );
    let status = converse(
        &[INITIALIZE, &tool_call(5, "audio.status", &[])],
        &mut editor,
    );
    assert_eq!(
        structured(&status, 1, "preview.cue"),
        "audio/cues/ping.cycue"
    );
    assert_eq!(structured(&status, 1, "preview.playing"), "true");
    let gain = structured_number(&status, 1, "preview.gain");
    assert!((gain - 1.0 / 3.0).abs() < 1e-4, "{gain}");
    let (left, right) = (
        structured_number(&status, 1, "preview.left"),
        structured_number(&status, 1, "preview.right"),
    );
    assert!(right > 0.99 && left < 0.01);

    // Undo removes the source the preview played from, in the world's own history.
    let undone = converse(&[INITIALIZE, &tool_call(6, "edit.undo", &[])], &mut editor);
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let gone = converse(
        &[
            INITIALIZE,
            &tool_call(7, "audio.source.preview", &[("entity", &entity)]),
        ],
        &mut editor,
    );
    assert_eq!(result(&gone, 1).get("isError"), &Json::Bool(true));
}

#[test]
fn play_reports_the_sources_the_engine_is_sounding() {
    let sandbox = Sandbox::new("audio-play");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/audio.cyworld").unwrap();
    let asked = audio_runtime_double(&mut editor);
    let played = converse(
        &[
            INITIALIZE,
            &tool_call(2, "play.enter", &[]),
            &tool_call(3, "audio.refresh", &[]),
        ],
        &mut editor,
    );
    assert_eq!(result(&played, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&played, 2).get("isError"), &Json::Bool(false));
    settle_audio(&mut editor);
    assert_eq!(asked.lock().unwrap().plays, ["playing"]);
    let status = converse(
        &[INITIALIZE, &tool_call(4, "audio.status", &[])],
        &mut editor,
    );
    assert_eq!(structured(&status, 1, "playing"), "true");
    assert_eq!(structured(&status, 1, "play_voices"), "1");
}

/// The mixer on disk, read back as the editor's own model.
fn saved_mixer(sandbox: &Sandbox) -> cy_editor_services::audio::Mixer {
    let text = std::fs::read_to_string(sandbox.0.join("game/audio/mixer.cymixer")).unwrap();
    cy_editor_services::audio::Mixer::decode(&text).unwrap()
}

#[test]
fn every_mixer_edit_tool_changes_the_saved_mixer() {
    let sandbox = Sandbox::new("audio-edits");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/audio.cyworld").unwrap();
    let asked = audio_runtime_double(&mut editor);

    // Created from nothing: Master only, and a second create is refused.
    let created = converse(
        &[
            INITIALIZE,
            &tool_call(2, "audio.mixer.create", &[]),
            &tool_call(3, "audio.mixer.create", &[]),
        ],
        &mut editor,
    );
    assert_eq!(result(&created, 1).get("isError"), &Json::Bool(false));
    assert_eq!(result(&created, 2).get("isError"), &Json::Bool(true));
    let names: Vec<String> = saved_mixer(&sandbox)
        .buses
        .iter()
        .map(|bus| bus.name.clone())
        .collect();
    assert_eq!(names, ["Master"]);

    let edited = converse(
        &[
            INITIALIZE,
            &tool_call(2, "audio.bus.add", &[("name", "Music")]),
            &tool_call(3, "audio.bus.add", &[("name", "Stems")]),
            &tool_call(4, "audio.bus.add", &[("name", "Spare")]),
            &tool_call(
                5,
                "audio.bus.route",
                &[("name", "Stems"), ("output", "Music")],
            ),
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"audio.bus.flag","arguments":{"name":"Music","flag":"mute","enabled":true}}}"#,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"audio.bus.effect.add","arguments":{"bus":"Music","kind":"gain","a":0.5,"b":0}}}"#,
            r#"{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"audio.bus.effect.add","arguments":{"bus":"Music","kind":"limiter","a":0.9,"b":0}}}"#,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"audio.bus.effect.set","arguments":{"bus":"Music","index":1,"a":0.7,"b":0,"bypass":true}}}"#,
            r#"{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"audio.bus.effect.remove","arguments":{"bus":"Music","index":0}}}"#,
            &tool_call(11, "audio.bus.remove", &[("name", "Spare")]),
            // Music still has Stems routed into it, so it stays.
            &tool_call(12, "audio.bus.remove", &[("name", "Music")]),
        ],
        &mut editor,
    );
    for index in 1..=10 {
        assert_eq!(
            result(&edited, index).get("isError"),
            &Json::Bool(false),
            "{}",
            tool_text(&edited, index)
        );
    }
    assert_eq!(result(&edited, 11).get("isError"), &Json::Bool(true));

    let mixer = saved_mixer(&sandbox);
    assert!(mixer.bus("Spare").is_none(), "audio.bus.remove removed it");
    let stems = mixer.bus("Stems").unwrap();
    assert_eq!(stems.output.as_deref(), Some("Music"), "audio.bus.route");
    let music = mixer.bus("Music").unwrap();
    assert!(music.mute, "audio.bus.flag");
    assert_eq!(music.effects.len(), 1, "audio.bus.effect.remove");
    let limiter = &music.effects[0];
    assert_eq!(limiter.kind, "limiter", "the first effect was removed");
    assert!((limiter.a - 0.7).abs() < 1e-6, "audio.bus.effect.set");
    assert!(limiter.bypass, "audio.bus.effect.set");

    // One undo takes back the last successful edit: Spare returns.
    let undone = converse(&[INITIALIZE, &tool_call(13, "edit.undo", &[])], &mut editor);
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    assert!(saved_mixer(&sandbox).bus("Spare").is_some());

    // The read tools report the file, and the engine-facing ones reach the engine.
    let on_disk = std::fs::read_to_string(sandbox.0.join("game/audio/mixer.cymixer")).unwrap();
    let sent = converse(
        &[
            INITIALIZE,
            &tool_call(14, "audio.mixer.read", &[]),
            &tool_call(15, "audio.mixer.apply", &[]),
            &tool_call(16, "audio.preview.stop", &[]),
        ],
        &mut editor,
    );
    assert_eq!(structured(&sent, 1, "source"), on_disk);
    assert_eq!(result(&sent, 2).get("isError"), &Json::Bool(false));
    assert_eq!(result(&sent, 3).get("isError"), &Json::Bool(false));
    settle_audio(&mut editor);
    assert_eq!(
        last_audio_payload(&asked, "audio.mixer.apply"),
        on_disk.into_bytes()
    );
    last_audio_payload(&asked, "audio.preview.stop");
}

#[test]
fn a_sources_range_is_an_undoable_mcp_edit_of_the_world() {
    use cy_editor_services::audio_commands::AudioSource;

    let sandbox = Sandbox::new("audio-range");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/audio.cyworld").unwrap();
    let _asked = audio_runtime_double(&mut editor);
    let created = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"audio.source.create","arguments":{"cue":"audio/cues/ping.cycue","at":[3,0,0],"min_distance":1,"max_distance":50,"attenuation":"inverse"}}}"#,
        ],
        &mut editor,
    );
    assert_eq!(
        result(&created, 1).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&created, 1)
    );
    let entity = structured(&created, 1, "entity");
    let node = cy_editor_core::ids::NodeId::from_u128(u128::from_str_radix(&entity, 16).unwrap());
    let source = |editor: &Editor| {
        let active = editor.workspace.active().unwrap();
        AudioSource::read(editor.documents.get(active).unwrap(), node).unwrap()
    };

    let ranged = converse(
        &[
            INITIALIZE,
            &format!(
                r#"{{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{{"name":"audio.source.range","arguments":{{"entity":"{entity}","min_distance":2,"max_distance":20,"attenuation":"linear"}}}}}}"#
            ),
            // An inverted range is refused and changes nothing.
            &format!(
                r#"{{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{{"name":"audio.source.range","arguments":{{"entity":"{entity}","min_distance":9,"max_distance":3}}}}}}"#
            ),
        ],
        &mut editor,
    );
    assert_eq!(
        result(&ranged, 1).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&ranged, 1)
    );
    assert_eq!(result(&ranged, 2).get("isError"), &Json::Bool(true));
    let shaped = source(&editor);
    assert_eq!(
        (
            shaped.min_distance,
            shaped.max_distance,
            shaped.attenuation.as_str()
        ),
        (2.0, 20.0, "linear")
    );

    let undone = converse(&[INITIALIZE, &tool_call(5, "edit.undo", &[])], &mut editor);
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let restored = source(&editor);
    assert_eq!(
        (
            restored.min_distance,
            restored.max_distance,
            restored.attenuation.as_str()
        ),
        (1.0, 50.0, "inverse")
    );
}

// --- Lighting authoring (`add-editor-lighting-tools`) --------------------------------------------

/// One `tools/call` with a raw JSON arguments object, for numbers and booleans.
fn call_json(id: u32, name: &str, arguments: &str) -> String {
    format!(
        r#"{{"jsonrpc":"2.0","id":{id},"method":"tools/call","params":{{"name":"{name}","arguments":{arguments}}}}}"#
    )
}

fn lighting_scene(editor: &Editor) -> cy_editor_services::lighting::LightingScene {
    cy_editor_services::lighting::LightingScene::read(
        editor
            .documents
            .get(editor.workspace.active().expect("a world is open"))
            .expect("the active world"),
    )
}

/// The lighting editor's panel and Inspector rows invoke these; an agent reaches the same edits
/// here, and undo takes them back in the same order.
#[test]
fn lighting_authoring_is_undoable_over_mcp_with_the_same_commands_as_the_panel() {
    use cy_editor_services::lighting::Mobility;

    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("game/worlds/lit.cyworld").unwrap();
    let created = converse(
        &[
            INITIALIZE,
            &call_json(2, "scene.create-light", r#"{"kind":"point"}"#),
            &call_json(
                3,
                "lighting.volume.create",
                r#"{"at":[1,2,3],"count_x":2,"count_y":2,"count_z":2}"#,
            ),
        ],
        &mut editor,
    );
    assert!(
        tool_text(&created, 1).contains("Created Point Light"),
        "{}",
        tool_text(&created, 1)
    );
    assert!(tool_text(&created, 2).contains("Created irradiance volume"));
    let scene = lighting_scene(&editor);
    let lamp = scene.lights[0].id.to_string();
    let volume = scene.volumes[0].id.to_string();
    assert!(
        scene.volumes[0]
            .origin
            .iter()
            .zip([1.0, 2.0, 3.0])
            .all(|(got, want)| (got - want).abs() < f32::EPSILON)
    );

    let edited = converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "lighting.light.set-mobility",
                &format!(r#"{{"entity":"{lamp}","mobility":"movable"}}"#),
            ),
            &call_json(
                3,
                "lighting.object.set-resolution",
                &format!(r#"{{"entity":"{lamp}","scale":2.5}}"#),
            ),
            &call_json(
                4,
                "lighting.volume.set",
                &format!(
                    r#"{{"volume":"{volume}","spacing":0.5,"count_x":3,"count_y":3,"count_z":3,"rays":16}}"#
                ),
            ),
            &call_json(
                5,
                "lighting.light.set-mobility",
                &format!(r#"{{"entity":"{lamp}","mobility":"fixed"}}"#),
            ),
        ],
        &mut editor,
    );
    assert_eq!(result(&edited, 4).get("isError"), &Json::Bool(true));
    assert!(tool_text(&edited, 4).contains("static, stationary, or movable"));
    let scene = lighting_scene(&editor);
    let lamp_node = scene.lights[0].id;
    assert_eq!(scene.mobility_of(lamp_node), Some(Mobility::Movable));
    assert!((scene.resolution_of(lamp_node) - 2.5).abs() < f32::EPSILON);
    assert_eq!(scene.volumes[0].counts, [3, 3, 3]);

    // Undos over the wire take the edits back, newest first.
    let undone = converse(
        &[
            INITIALIZE,
            &call_json(2, "edit.undo", "{}"),
            &call_json(3, "edit.undo", "{}"),
        ],
        &mut editor,
    );
    assert!(result(&undone, 2).get("isError") != &Json::Bool(true));
    let scene = lighting_scene(&editor);
    assert_eq!(scene.volumes[0].counts, [2, 2, 2]);
    assert!((scene.resolution_of(lamp_node) - 1.0).abs() < f32::EPSILON);
    assert_eq!(scene.mobility_of(lamp_node), Some(Mobility::Movable));
    converse(&[INITIALIZE, &call_json(2, "edit.undo", "{}")], &mut editor);
    assert_eq!(
        lighting_scene(&editor).mobility_of(lamp_node),
        Some(Mobility::Stationary)
    );
}

/// An agent writes the open world's description as the panel's bake does — what it authored over
/// the wire is what the file says — and only inside the directories its connection may touch.
#[test]
fn the_world_description_is_written_over_mcp_from_what_was_authored() {
    let root = std::env::temp_dir().join(format!(
        "cy-mcp-lighting-{}-{}",
        std::process::id(),
        std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .map_or(0, |elapsed| elapsed.as_nanos())
    ));
    std::fs::create_dir_all(&root).unwrap();
    std::fs::write(root.join("project.json"), "{}").unwrap();
    let mut editor = Editor::new(Actor::human("designer")).with_project(ProjectService::new(&root));
    let world = editor.documents.insert(cy_editor_documents::Document::new(
        "game/worlds/lit.cyworld",
    ));
    editor.workspace.opened(world);
    let replies = converse_with_external_effects(
        &[
            INITIALIZE,
            &call_json(2, "scene.create-light", r#"{"kind":"point","at":[0,2,0]}"#),
        ],
        &mut editor,
    );
    assert!(tool_text(&replies, 1).contains("Created Point Light"));
    let lamp = lighting_scene(&editor).lights[0].id.to_string();
    let replies = converse_with_external_effects(
        &[
            INITIALIZE,
            &call_json(
                2,
                "lighting.light.set-mobility",
                &format!(r#"{{"entity":"{lamp}","mobility":"static"}}"#),
            ),
            &call_json(
                3,
                "lighting.write-lightmap-description",
                r#"{"samples":16}"#,
            ),
        ],
        &mut editor,
    );
    let (written, is_error) = tool_reply(&replies, 2);
    assert!(!is_error, "{written}");
    assert!(written.contains("game/worlds/lit.cylightmap"), "{written}");
    let text = std::fs::read_to_string(root.join("game/worlds/lit.cylightmap")).unwrap();
    assert!(text.starts_with("cylightmap 1\n"), "{text}");
    assert!(text.contains("samples 16\n"), "{text}");
    assert!(text.contains("light point 0 2 0 "), "{text}");
    assert!(text.contains(" static id "), "{text}");

    // A world outside the connection's directory is not written.
    let elsewhere = editor.documents.insert(cy_editor_documents::Document::new(
        "other/worlds/lit.cyworld",
    ));
    editor.workspace.opened(elsewhere);
    let replies = converse_with_external_effects(
        &[
            INITIALIZE,
            &call_json(2, "lighting.write-lightmap-description", "{}"),
        ],
        &mut editor,
    );
    let (outside, is_error) = tool_reply(&replies, 1);
    assert!(
        is_error && outside.contains("does not include it"),
        "{outside}"
    );
    assert!(!root.join("other/worlds/lit.cylightmap").exists());
    std::fs::remove_dir_all(&root).ok();
}

// --- Gameplay graphs (#29, visual scripting) -------------------------------------------------------

const UNIT_GRAPH: &str = "game/scripts/unit_command.cyscript";

/// What the gameplay graph double was asked: every `script.*` operation with its payload.
#[derive(Default)]
struct ScriptAsked {
    requests: Vec<(String, Vec<u8>)>,
    plays: Vec<String>,
}

/// A runtime that answers `script.*` with the ENGINE'S OWN replies, byte for byte
/// (`cy_test_integration_editor_backend_script` writes them): its catalogue; for a compile, the
/// program when the source is the acceptance graph and the refusal on node 4 when the source names
/// the misspelled function; and Play's state after the unit arrived.
fn script_runtime_double(editor: &mut Editor) -> Arc<Mutex<ScriptAsked>> {
    let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
    let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
    let asked = Arc::new(Mutex::new(ScriptAsked::default()));
    let recorded = Arc::clone(&asked);
    let catalogue = engine_audio_fixture("script_catalogue_v1.wire");
    let compiled = engine_audio_fixture("script_compile_v1.wire");
    let refused = engine_audio_fixture("script_compile_error_v1.wire");
    let state = engine_audio_fixture("script_state_play_v1.wire");
    std::thread::spawn(move || {
        let (mut reader, mut writer) = (runtime_reader, runtime_writer);
        let _ = cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| {
            let mut asked = recorded.lock().unwrap();
            Some(match message {
                Message::ServiceRequest {
                    request,
                    operation,
                    payload,
                    ..
                } => {
                    let reply = match operation.as_str() {
                        "script.catalogue.get" => Some(catalogue.clone()),
                        "script.compile" => Some(
                            if String::from_utf8_lossy(&payload).contains("unit.mvoe_to") {
                                refused.clone()
                            } else {
                                compiled.clone()
                            },
                        ),
                        "script.event.raise" => {
                            let mut started = 1_u32.to_le_bytes().to_vec();
                            started.extend_from_slice(&state);
                            Some(started)
                        }
                        "script.state.get" => Some(state.clone()),
                        _ => None,
                    };
                    if operation.starts_with("script.") {
                        asked.requests.push((operation, payload));
                    }
                    let (kind, reply) = reply.map_or_else(
                        || {
                            let mut failure = Writer::new();
                            failure.u32(1);
                            failure.text("operation-unsupported");
                            failure.text("the gameplay graph double serves script.* only");
                            (ServiceEventKind::Failed, failure.finish())
                        },
                        |reply| (ServiceEventKind::Completed, reply),
                    );
                    vec![Message::ServiceEvent {
                        request,
                        kind,
                        schema_version: 1,
                        payload: reply,
                    }]
                }
                Message::Play {
                    request,
                    state,
                    mode,
                } => {
                    asked.plays.push(state.clone());
                    vec![Message::Playing {
                        request,
                        state,
                        mode,
                        detail: "1 entities; 1 graph instance(s)".into(),
                    }]
                }
                Message::Apply { request, .. } | Message::SyncWorld { request, .. } => {
                    vec![Message::Applied {
                        request,
                        frame: cy_editor_protocol::FrameId::from_raw(1),
                        observed: Vec::new(),
                    }]
                }
                _ => Vec::new(),
            })
        });
    });
    asked
}

/// Pump the editor until the double has answered everything the editor queued.
fn settle_script(editor: &mut Editor) {
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    loop {
        editor.pump();
        if !editor.backend.script.pending() && editor.backend.script.catalogue().is_some() {
            return;
        }
        assert!(
            std::time::Instant::now() < deadline,
            "the gameplay graph requests were never answered"
        );
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
}

fn last_script_payload(asked: &Arc<Mutex<ScriptAsked>>, operation: &str) -> Vec<u8> {
    let asked = asked.lock().unwrap();
    asked
        .requests
        .iter()
        .rev()
        .find(|(sent, _)| sent == operation)
        .unwrap_or_else(|| panic!("the engine was never sent {operation}"))
        .1
        .clone()
}

fn active_world(editor: &Editor) -> &cy_editor_documents::Document {
    editor
        .documents
        .get(editor.workspace.active().expect("a world is open"))
        .expect("the active world")
}

fn add_node(id: u32, node_type: &str, x: u32, y: u32) -> String {
    call_json(
        id,
        "script.node.add",
        &format!(r#"{{"reference":"{UNIT_GRAPH}","node_type":"{node_type}","x":{x},"y":{y}}}"#),
    )
}

fn wire(id: u32, from: u32, from_pin: &str, to: u32, to_pin: &str) -> String {
    call_json(
        id,
        "script.node.connect",
        &format!(
            r#"{{"reference":"{UNIT_GRAPH}","from":{from},"from_pin":"{from_pin}","to":{to},"to_pin":"{to_pin}"}}"#
        ),
    )
}

/// ISSUE #29's ACCEPTANCE, AS AN AGENT DRIVES IT: the unit-command graph authored call by call is
/// the engine's canonical text byte for byte; it compiles in the engine; it is attached to an entity
/// and run in Play by raising its event; and the engine's diagnostics name the node. Every edit
/// undoes, down to no file at all.
#[test]
fn a_gameplay_graph_is_authored_compiled_and_run_in_play_over_mcp_and_undoes() {
    let sandbox = Sandbox::new("gameplay-graph");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/units.cyworld").unwrap();
    let asked = script_runtime_double(&mut editor);

    author_unit_graph(&mut editor, &sandbox);
    compile_unit_graph(&mut editor, &asked);
    let node = attach_and_order(&mut editor, &asked);
    a_misspelling_is_named_on_its_node(&mut editor, &sandbox);
    undo_the_graph(&mut editor, &sandbox, node);
}

/// The acceptance graph, call by call, compared with the engine's fixture byte for byte.
fn author_unit_graph(editor: &mut Editor, sandbox: &Sandbox) {
    // Creating needs no vocabulary; the first canvas edit does, and asks for it rather than
    // guessing one.
    let early = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.graph.create", &[("reference", UNIT_GRAPH)]),
            &add_node(3, "script.query", 16, 110),
        ],
        editor,
    );
    assert_eq!(result(&early, 1).get("isError"), &Json::Bool(false));
    let (refusal, refused) = tool_reply(&early, 2);
    assert!(refused && refusal.contains("has not arrived"), "{refusal}");
    settle_script(editor);

    let authored = converse(
        &[
            INITIALIZE,
            &add_node(2, "script.query", 16, 110),
            &add_node(3, "script.query", 16, 200),
            &call_json(
                4,
                "script.node.property.set",
                &format!(
                    r#"{{"reference":"{UNIT_GRAPH}","node":3,"property":"query","value":"event.z"}}"#
                ),
            ),
            &add_node(5, "script.call", 230, 16),
            &add_node(6, "script.wait", 444, 16),
            &add_node(7, "script.emit_event", 444, 150),
            &wire(8, 1, "then", 4, "in"),
            &wire(9, 2, "value", 4, "arg0"),
            &wire(10, 3, "value", 4, "arg1"),
            &wire(11, 4, "then", 5, "in"),
            &wire(12, 5, "then", 6, "in"),
            // Refused by the canvas, as the panel refuses it: an execution pin into a number.
            &wire(13, 1, "then", 4, "arg1"),
        ],
        editor,
    );
    for index in 1..12 {
        let (text, is_error) = tool_reply(&authored, index);
        assert!(!is_error, "call {index}: {text}");
    }
    let (mismatch, refused) = tool_reply(&authored, 12);
    assert!(refused && mismatch.contains("exec"), "{mismatch}");
    // BYTE FOR BYTE the graph the engine's suites compile and run.
    assert_eq!(
        std::fs::read(sandbox.0.join(UNIT_GRAPH)).unwrap(),
        engine_audio_fixture("script_unit_command_v1.cyscript")
    );
}

/// The engine compiles exactly the authored text, and says so through `script.status`.
fn compile_unit_graph(editor: &mut Editor, asked: &Arc<Mutex<ScriptAsked>>) {
    // The engine compiles exactly that text.
    let compiled = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.graph.compile", &[("reference", UNIT_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(result(&compiled, 1).get("isError"), &Json::Bool(false));
    settle_script(editor);
    let payload = last_script_payload(asked, "script.compile");
    let mut reader = cy_editor_core::codec::Reader::new(&payload);
    assert_eq!(reader.u32().unwrap(), 1);
    assert_eq!(
        reader.text().unwrap().as_bytes(),
        engine_audio_fixture("script_unit_command_v1.cyscript")
    );
    let status = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.status", &[("reference", UNIT_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&status, 1, "compiled"), "true");
    assert_eq!(structured(&status, 1, "current"), "true");
    assert_eq!(structured(&status, 1, "diagnostics"), "0");
    assert_eq!(structured(&status, 1, "handlers"), "unit.command@node1");
}

/// A unit with the graph attached, Play, and the order raised on it. Answers the unit.
fn attach_and_order(
    editor: &mut Editor,
    asked: &Arc<Mutex<ScriptAsked>>,
) -> cy_editor_core::ids::NodeId {
    // A unit to run it, and the graph attached to it in the world's history.
    let unit = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"scene.create-entity","arguments":{}}}"#,
        ],
        editor,
    );
    let entity = structured(&unit, 1, "entity");
    let attached = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "script.graph.attach",
                &[("reference", UNIT_GRAPH), ("entity", &entity)],
            ),
        ],
        editor,
    );
    assert_eq!(
        result(&attached, 1).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&attached, 1)
    );
    let node = cy_editor_core::ids::NodeId::from_u128(u128::from_str_radix(&entity, 16).unwrap());
    assert_eq!(
        cy_editor_services::script_commands::attached_graph(active_world(editor), node).as_deref(),
        Some(UNIT_GRAPH)
    );

    // Play, and the order: the raise the engine's suite submits, for this entity.
    let played = converse(
        &[
            INITIALIZE,
            &tool_call(2, "play.enter", &[]),
            &call_json(
                3,
                "script.event.raise",
                &format!(r#"{{"entity":"{entity}","event":"unit.command","x":6,"y":0,"z":8}}"#),
            ),
        ],
        editor,
    );
    assert_eq!(
        result(&played, 2).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&played, 2)
    );
    settle_script(editor);
    assert_eq!(
        last_script_payload(asked, "script.event.raise"),
        cy_editor_services::script_graph::raise_payload(
            cy_editor_services::mirror::engine_identity(node),
            "unit.command",
            &[6.0, 0.0, 8.0]
        )
    );
    let running = converse(&[INITIALIZE, &tool_call(2, "script.status", &[])], editor);
    assert_eq!(structured(&running, 1, "playing"), "true");
    assert_eq!(structured(&running, 1, "started"), "1");
    assert_eq!(structured(&running, 1, "instances"), "1");
    assert!(structured(&running, 1, "cue.0").starts_with("unit.arrived tick="));

    node
}

/// A source the panel would never write, and the engine's diagnostic on its node.
fn a_misspelling_is_named_on_its_node(editor: &mut Editor, sandbox: &Sandbox) {
    // A source the editor's palette would never write — a hand edit, a merge — and the engine
    // names the node.
    let misspelled = String::from_utf8(engine_audio_fixture("script_unit_command_v1.cyscript"))
        .unwrap()
        .replace("unit.move_to", "unit.mvoe_to");
    std::fs::write(sandbox.0.join(UNIT_GRAPH), &misspelled).unwrap();
    converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.graph.compile", &[("reference", UNIT_GRAPH)]),
        ],
        editor,
    );
    settle_script(editor);
    let diagnosed = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.status", &[("reference", UNIT_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&diagnosed, 1, "compiled"), "false");
    let diagnostic = structured(&diagnosed, 1, "diagnostic.0");
    assert!(
        diagnostic.contains("node 4") && diagnostic.contains("script.external.unknown"),
        "{diagnostic}"
    );
    std::fs::write(
        sandbox.0.join(UNIT_GRAPH),
        engine_audio_fixture("script_unit_command_v1.cyscript"),
    )
    .unwrap();
}

/// Undo, one transaction at a time, down to no file at all.
fn undo_the_graph(editor: &mut Editor, sandbox: &Sandbox, node: cy_editor_core::ids::NodeId) {
    // Undo, one transaction at a time: the attach, then every graph edit, then the file itself.
    let undo = r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#;
    converse(&[INITIALIZE, undo], editor);
    assert!(
        cy_editor_services::script_commands::attached_graph(active_world(editor), node).is_none()
    );
    converse(&[INITIALIZE, undo], editor); // the entity
    converse(&[INITIALIZE, undo], editor); // the last wire
    let one_wire_fewer = std::fs::read_to_string(sandbox.0.join(UNIT_GRAPH)).unwrap();
    assert!(
        !one_wire_fewer.contains("link 5 \"then\" -> 6 \"in\""),
        "{one_wire_fewer}"
    );
    // Four wires, three nodes, the property, two nodes, and the creation.
    for _ in 0..11 {
        converse(&[INITIALIZE, undo], editor);
    }
    assert!(
        !sandbox.0.join(UNIT_GRAPH).exists(),
        "undoing the creation removes the graph"
    );
}

// --- The Play debugger and hot reload (#84) --------------------------------------------------------

const COUNTER_GRAPH: &str = "game/scripts/unit_counter.cyscript";

/// A Play runtime that answers the debugger and reload with the ENGINE'S OWN replies
/// (`cy_test_integration_editor_backend_script` writes them): Play paused at the counter graph's
/// write, with its variable and two watched pins; a reload staged at generation 2, or refused on
/// node 7 when the source changes the variable's type to `bool`; and Play's state, running the
/// unit-command graph.
fn debug_runtime_double(editor: &mut Editor) -> Arc<Mutex<ScriptAsked>> {
    let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
    let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
    let asked = Arc::new(Mutex::new(ScriptAsked::default()));
    let recorded = Arc::clone(&asked);
    let catalogue = engine_audio_fixture("script_catalogue_v1.wire");
    let compiled = engine_audio_fixture("script_compile_v1.wire");
    let state = engine_audio_fixture("script_state_play_v1.wire");
    let paused = engine_audio_fixture("script_debug_paused_v1.wire");
    let reloaded = engine_audio_fixture("script_reload_v1.wire");
    let refused = engine_audio_fixture("script_reload_refused_v1.wire");
    std::thread::spawn(move || {
        let (mut reader, mut writer) = (runtime_reader, runtime_writer);
        let _ = cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| {
            let mut asked = recorded.lock().unwrap();
            let Message::ServiceRequest {
                request,
                operation,
                payload,
                ..
            } = message
            else {
                return Some(Vec::new());
            };
            let reply = match operation.as_str() {
                "script.catalogue.get" => catalogue.clone(),
                "script.compile" => compiled.clone(),
                "script.state.get" => state.clone(),
                "script.debug.get" | "script.debug.breakpoint" | "script.debug.control" => {
                    paused.clone()
                }
                "script.reload" if String::from_utf8_lossy(&payload).contains("\"bool\"") => {
                    refused.clone()
                }
                _ => reloaded.clone(),
            };
            asked.requests.push((operation, payload));
            Some(vec![Message::ServiceEvent {
                request,
                kind: ServiceEventKind::Completed,
                schema_version: 1,
                payload: reply,
            }])
        });
    });
    asked
}

fn sent(asked: &Arc<Mutex<ScriptAsked>>, operation: &str) -> Vec<Vec<u8>> {
    asked
        .lock()
        .unwrap()
        .requests
        .iter()
        .filter(|(name, _)| name == operation)
        .map(|(_, payload)| payload.clone())
        .collect()
}

/// ISSUE #84 AS AN AGENT DRIVES IT: a breakpoint set before Play reaches the engine when Play
/// starts; the agent pauses, steps and continues, watches a pin and reads the paused entity's
/// variables; a graph reloads by hand, and by itself when an edit saves it during Play (and again
/// when the edit is undone); and a reload the engine refuses is reported on its node.
#[test]
fn a_gameplay_graph_is_debugged_and_reloaded_in_play_over_mcp() {
    let sandbox = Sandbox::new("gameplay-graph-debugger");
    std::fs::create_dir_all(sandbox.0.join("game/scripts")).unwrap();
    std::fs::write(
        sandbox.0.join(COUNTER_GRAPH),
        engine_audio_fixture("script_unit_counter_v1.cyscript"),
    )
    .unwrap();
    std::fs::write(
        sandbox.0.join(UNIT_GRAPH),
        engine_audio_fixture("script_unit_command_v1.cyscript"),
    )
    .unwrap();
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/units.cyworld").unwrap();
    let asked = debug_runtime_double(&mut editor);

    a_breakpoint_waits_for_play(&mut editor, &asked);
    a_watch_reads_the_paused_entity(&mut editor, &asked);
    controls_reach_the_engine_in_order(&mut editor, &asked);
    let counter_source = a_reload_by_hand_is_reported(&mut editor, &asked);
    saving_a_running_graph_reloads_it(&mut editor, &asked, &sandbox);
    a_refused_reload_names_its_node(&mut editor, &sandbox, &counter_source);
}

/// Before Play the breakpoint is the editor's; Play's first debug state sends it.
fn a_breakpoint_waits_for_play(editor: &mut Editor, asked: &Arc<Mutex<ScriptAsked>>) {
    use cy_editor_services::script_debug::{Breakpoint, breakpoint_payload};
    let counter = Breakpoint {
        graph: "unit_counter".into(),
        node: 11,
        entity: 0,
    };
    // Before Play the breakpoint is the editor's: nothing is sent.
    let early = converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "script.debug.breakpoint",
                &format!(r#"{{"reference":"{COUNTER_GRAPH}","node":11}}"#),
            ),
        ],
        editor,
    );
    let (text, refused) = tool_reply(&early, 1);
    assert!(
        !refused && text.contains("sent when Play runs it"),
        "{text}"
    );
    settle_script(editor);
    assert!(sent(asked, "script.debug.breakpoint").is_empty());

    // Play is seen running: the debugger's first state sends the breakpoint the editor kept.
    converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.refresh", &[]),
            &tool_call(3, "script.debug.refresh", &[]),
        ],
        editor,
    );
    settle_script(editor);
    assert_eq!(
        sent(asked, "script.debug.breakpoint"),
        vec![breakpoint_payload(&counter, true)]
    );
}

/// A watch, and the paused entity's state read through it.
fn a_watch_reads_the_paused_entity(editor: &mut Editor, asked: &Arc<Mutex<ScriptAsked>>) {
    use cy_editor_services::script_debug::{WatchList, debug_get_payload};
    // A watch, and the paused entity's state read through it.
    converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "script.debug.watch",
                &format!(r#"{{"reference":"{COUNTER_GRAPH}","node":10}}"#),
            ),
            &tool_call(3, "script.debug.refresh", &[]),
        ],
        editor,
    );
    settle_script(editor);
    assert_eq!(
        sent(asked, "script.debug.get").last(),
        Some(&debug_get_payload(&WatchList {
            entity: 0,
            graph: "unit_counter".into(),
            pins: vec![(10, "value".into())],
        }))
    );
    let status = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.debug.status", &[("reference", COUNTER_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&status, 1, "paused"), "true");
    assert!(structured(&status, 1, "paused_at").starts_with("unit_counter node 11 "));
    assert_eq!(structured(&status, 1, "variable.orders"), "0");
    assert_eq!(structured(&status, 1, "watch.10.value"), "1");
    assert!(structured(&status, 1, "trace").ends_with("unit_counter:11@0"));
}

/// Step into, step over, continue and pause, each the engine's control.
fn controls_reach_the_engine_in_order(editor: &mut Editor, asked: &Arc<Mutex<ScriptAsked>>) {
    use cy_editor_services::script_debug::{DebugAction, control_payload};
    // Step into, step over, continue and pause: each the engine's control, in that order.
    let controls = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.debug.step", &[("mode", "into")]),
            &tool_call(3, "script.debug.step", &[]),
            &tool_call(4, "script.debug.continue", &[]),
            &tool_call(5, "script.debug.pause", &[]),
            &tool_call(6, "script.debug.step", &[("mode", "out")]),
        ],
        editor,
    );
    let (refusal, refused) = tool_reply(&controls, 5);
    assert!(refused && refusal.contains("into"), "{refusal}");
    settle_script(editor);
    assert_eq!(
        sent(asked, "script.debug.control"),
        [
            DebugAction::StepInto,
            DebugAction::StepOver,
            DebugAction::Continue,
            DebugAction::Pause
        ]
        .map(control_payload)
    );
}

/// A reload by hand sends the saved text; answers that text.
fn a_reload_by_hand_is_reported(editor: &mut Editor, asked: &Arc<Mutex<ScriptAsked>>) -> String {
    use cy_editor_services::script_debug::reload_payload;
    // A reload by hand sends the saved text, and its answer is reported.
    let counter_source =
        String::from_utf8(engine_audio_fixture("script_unit_counter_v1.cyscript")).unwrap();
    converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.graph.reload", &[("reference", COUNTER_GRAPH)]),
        ],
        editor,
    );
    settle_script(editor);
    assert_eq!(
        sent(asked, "script.reload").last(),
        Some(&reload_payload(COUNTER_GRAPH, &counter_source))
    );
    let reloaded = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.debug.status", &[("reference", COUNTER_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&reloaded, 1, "reload_accepted"), "true");
    assert_eq!(structured(&reloaded, 1, "reload_generation"), "2");

    counter_source
}

/// Saving a graph Play runs reloads it, so does undoing the save, and other graphs are not sent.
fn saving_a_running_graph_reloads_it(
    editor: &mut Editor,
    asked: &Arc<Mutex<ScriptAsked>>,
    sandbox: &Sandbox,
) {
    use cy_editor_services::script_debug::reload_payload;
    // Saving a graph Play runs reloads it by itself, and so does undoing the save.
    let before = sent(asked, "script.reload").len();
    let moved = converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "script.node.move",
                &format!(r#"{{"reference":"{UNIT_GRAPH}","node":6,"x":500,"y":180}}"#),
            ),
        ],
        editor,
    );
    let (text, refused) = tool_reply(&moved, 1);
    assert!(!refused, "{text}");
    settle_script(editor);
    let edited = std::fs::read_to_string(sandbox.0.join(UNIT_GRAPH)).unwrap();
    let reloads = sent(asked, "script.reload");
    assert_eq!(reloads.len(), before + 1);
    assert_eq!(reloads.last(), Some(&reload_payload(UNIT_GRAPH, &edited)));
    converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#,
        ],
        editor,
    );
    settle_script(editor);
    let reloads = sent(asked, "script.reload");
    assert_eq!(reloads.len(), before + 2);
    assert_eq!(
        reloads.last(),
        Some(&reload_payload(
            UNIT_GRAPH,
            &String::from_utf8(engine_audio_fixture("script_unit_command_v1.cyscript")).unwrap()
        ))
    );
    // A graph Play does not run is not sent when it is saved.
    let quiet = sent(asked, "script.reload").len();
    converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "script.node.move",
                &format!(r#"{{"reference":"{COUNTER_GRAPH}","node":6,"x":500,"y":180}}"#),
            ),
        ],
        editor,
    );
    settle_script(editor);
    assert_eq!(sent(asked, "script.reload").len(), quiet);
}

/// A type change the engine refuses is reported on the variable's node.
fn a_refused_reload_names_its_node(editor: &mut Editor, sandbox: &Sandbox, counter_source: &str) {
    // A type change the engine refuses is reported on the variable's node.
    std::fs::write(
        sandbox.0.join(COUNTER_GRAPH),
        counter_source.replace(r#"= "int""#, r#"= "bool""#),
    )
    .unwrap();
    converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.graph.reload", &[("reference", COUNTER_GRAPH)]),
        ],
        editor,
    );
    settle_script(editor);
    let refusal = converse(
        &[
            INITIALIZE,
            &tool_call(2, "script.debug.status", &[("reference", COUNTER_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&refusal, 1, "reload_accepted"), "false");
    assert!(
        structured(&refusal, 1, "reload_diagnostic.0").starts_with("node 7 script.reload.type"),
        "{}",
        structured(&refusal, 1, "reload_diagnostic.0")
    );
}

// --- Animation (#29) -------------------------------------------------------------------------------

const ANIMATION_GRAPH: &str = "game/animation/locomotion.cyanimgraph";

/// What the animation double was asked: every `animation.*` operation with its payload.
#[derive(Default)]
struct AnimationAsked {
    requests: Vec<(String, Vec<u8>)>,
}

/// A runtime that answers `animation.*` with the ENGINE'S OWN replies, byte for byte
/// (`cy_test_integration_editor_backend_animation` writes them): its catalogue; for a compile, the
/// program, or the refusal on the transition when the source makes it a cut; the preview character
/// in the walk the acceptance request asks for; the stopped preview; the imported hero it plays;
/// and the hero's graph baked into its rig.
fn animation_runtime_double(editor: &mut Editor) -> Arc<Mutex<AnimationAsked>> {
    let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
    let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
    let asked = Arc::new(Mutex::new(AnimationAsked::default()));
    let recorded = Arc::clone(&asked);
    let catalogue = engine_audio_fixture("animation_catalogue_v1.wire");
    let compiled = engine_audio_fixture("animation_compile_v1.wire");
    let cut = engine_audio_fixture("animation_compile_cut_v1.wire");
    let previewed = engine_audio_fixture("animation_preview_state_v1.wire");
    let stopped = engine_audio_fixture("animation_preview_stopped_v1.wire");
    let character = engine_audio_fixture("animation_character_v1.wire");
    let baked = engine_audio_fixture("animation_bake_v1.wire");
    std::thread::spawn(move || {
        let (mut reader, mut writer) = (runtime_reader, runtime_writer);
        let _ = cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| {
            let Message::ServiceRequest {
                request,
                operation,
                payload,
                ..
            } = message
            else {
                return Some(Vec::new());
            };
            let reply = match operation.as_str() {
                "animation.catalogue.get" => Some(catalogue.clone()),
                "animation.compile" => Some(
                    if String::from_utf8_lossy(&payload)
                        .contains("\"duration\" : \"float\" = (0, 0, 0, 0, 0)")
                    {
                        cut.clone()
                    } else {
                        compiled.clone()
                    },
                ),
                "animation.preview.set" | "animation.preview.get" => Some(previewed.clone()),
                "animation.preview.stop" => Some(stopped.clone()),
                "animation.character.set" => Some(character.clone()),
                "animation.bake" => Some(baked.clone()),
                _ => None,
            };
            recorded
                .lock()
                .unwrap()
                .requests
                .push((operation.clone(), payload));
            let (kind, reply) = reply.map_or_else(
                || {
                    let mut failure = Writer::new();
                    failure.u32(1);
                    failure.text("operation-unsupported");
                    failure.text("the animation double serves animation.* only");
                    (ServiceEventKind::Failed, failure.finish())
                },
                |reply| (ServiceEventKind::Completed, reply),
            );
            Some(vec![Message::ServiceEvent {
                request,
                kind,
                schema_version: 1,
                payload: reply,
            }])
        });
    });
    asked
}

/// Pump the editor until the double has answered everything the editor queued.
fn settle_animation(editor: &mut Editor) {
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    loop {
        editor.pump();
        if !editor.backend.animation.pending() && editor.backend.animation.catalogue().is_some() {
            return;
        }
        assert!(
            std::time::Instant::now() < deadline,
            "the animation requests were never answered"
        );
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
}

fn last_animation_payload(asked: &Arc<Mutex<AnimationAsked>>, operation: &str) -> Vec<u8> {
    let asked = asked.lock().unwrap();
    asked
        .requests
        .iter()
        .rev()
        .find(|(sent, _)| sent == operation)
        .unwrap_or_else(|| panic!("the engine was never sent {operation}"))
        .1
        .clone()
}

fn animation_requests(asked: &Arc<Mutex<AnimationAsked>>, operation: &str) -> usize {
    let asked = asked.lock().unwrap();
    asked
        .requests
        .iter()
        .filter(|(sent, _)| sent == operation)
        .count()
}

fn pose_node(id: u32, node_type: &str, x: u32, y: u32) -> String {
    call_json(
        id,
        "animation.node.add",
        &format!(
            r#"{{"reference":"{ANIMATION_GRAPH}","node_type":"{node_type}","x":{x},"y":{y}}}"#
        ),
    )
}

fn pose_property(id: u32, node: u32, property: &str, value: &str) -> String {
    call_json(
        id,
        "animation.node.property.set",
        &format!(
            r#"{{"reference":"{ANIMATION_GRAPH}","node":{node},"property":"{property}","value":"{value}"}}"#
        ),
    )
}

fn pose_wire(id: u32, from: u32, from_pin: &str, to: u32, to_pin: &str) -> String {
    call_json(
        id,
        "animation.node.connect",
        &format!(
            r#"{{"reference":"{ANIMATION_GRAPH}","from":{from},"from_pin":"{from_pin}","to":{to},"to_pin":"{to_pin}"}}"#
        ),
    )
}

fn animation_file(sandbox: &Sandbox) -> String {
    std::fs::read_to_string(sandbox.0.join(ANIMATION_GRAPH)).unwrap()
}

/// ISSUE #29's ANIMATION ACCEPTANCE, AS AN AGENT DRIVES IT: the locomotion graph authored call by
/// call is the text the engine's suite compiles and previews, byte for byte, events on the timeline
/// included; it compiles in the engine; the preview the agent asks for is the request the engine's
/// suite evaluates against the runtime directly; an edited transition is previewed again from the
/// file; and every edit undoes, down to no file at all.
#[test]
fn an_animation_graph_is_authored_previewed_and_undone_over_mcp() {
    let sandbox = Sandbox::new("animation-graph");
    let mut editor =
        Editor::new(Actor::human("animator")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/units.cyworld").unwrap();
    let asked = animation_runtime_double(&mut editor);

    author_locomotion(&mut editor, &sandbox);
    compile_locomotion(&mut editor, &asked);
    preview_locomotion(&mut editor, &asked);
    edit_previewed_transition(&mut editor, &sandbox, &asked);
    undo_locomotion(&mut editor, &sandbox);
}

/// The acceptance graph, call by call, compared with the engine's fixture byte for byte.
fn author_locomotion(editor: &mut Editor, sandbox: &Sandbox) {
    // The first graph needs the vocabulary — its first clip is the character's — and asks for it.
    let early = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "animation.graph.create",
                &[("reference", ANIMATION_GRAPH)],
            ),
        ],
        editor,
    );
    let (refusal, refused) = tool_reply(&early, 1);
    assert!(refused && refusal.contains("has not arrived"), "{refusal}");
    settle_animation(editor);

    let event = |id: u32, command: &str, extra: &str| {
        call_json(
            id,
            command,
            &format!(r#"{{"reference":"{ANIMATION_GRAPH}","node":3,"event":"footstep",{extra}}}"#),
        )
    };
    let authored = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "animation.graph.create",
                &[("reference", ANIMATION_GRAPH)],
            ),
            &pose_property(3, 1, "duration", "2"),
            &pose_node(4, "pose.clip", 16, 160),
            &pose_property(5, 3, "clip", "walk"),
            &pose_node(6, "pose.state", 230, 160),
            &pose_property(7, 4, "name", "walk"),
            &pose_wire(8, 3, "pose", 4, "pose"),
            &pose_node(9, "pose.transition", 444, 16),
            &pose_property(10, 5, "condition", "moving"),
            &pose_node(11, "pose.transition", 444, 160),
            &pose_property(12, 6, "condition", "stopped"),
            &pose_wire(13, 2, "state", 5, "from"),
            &pose_wire(14, 4, "state", 5, "to"),
            &pose_wire(15, 4, "state", 6, "from"),
            &pose_wire(16, 2, "state", 6, "to"),
            // The timeline's three gestures: place, place, drag the later one to its time.
            &event(17, "animation.event.add", r#""time":0.25"#),
            &event(18, "animation.event.add", r#""time":0.7"#),
            &event(19, "animation.event.move", r#""from":0.7,"to":0.75"#),
            // Refused as the panel refuses them: a pose into a transition's state input, a clip
            // the character does not have, an event where one already is, an event on a state.
            &pose_wire(20, 1, "pose", 5, "from"),
            &pose_property(21, 3, "clip", "moonwalk"),
            &event(22, "animation.event.add", r#""time":0.75"#),
            &call_json(
                23,
                "animation.event.add",
                &format!(
                    r#"{{"reference":"{ANIMATION_GRAPH}","node":4,"event":"footstep","time":0.1}}"#
                ),
            ),
            // A drag from where no event is moves nothing, not the nearest one.
            &event(24, "animation.event.move", r#""from":0.5,"to":0.6"#),
        ],
        editor,
    );
    for index in 1..19 {
        let (text, is_error) = tool_reply(&authored, index);
        assert!(!is_error, "call {index}: {text}");
    }
    for index in 19..24 {
        let (text, is_error) = tool_reply(&authored, index);
        assert!(is_error, "call {index} was not refused: {text}");
    }
    // BYTE FOR BYTE the graph the engine's suite compiles and previews.
    assert_eq!(
        animation_file(sandbox).as_bytes(),
        engine_audio_fixture("animation_locomotion_v1.cyanimgraph")
    );
}

/// The engine compiles exactly the authored text, and says so through `animation.status`.
fn compile_locomotion(editor: &mut Editor, asked: &Arc<Mutex<AnimationAsked>>) {
    let compiled = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "animation.graph.compile",
                &[("reference", ANIMATION_GRAPH)],
            ),
        ],
        editor,
    );
    assert_eq!(result(&compiled, 1).get("isError"), &Json::Bool(false));
    settle_animation(editor);
    let payload = last_animation_payload(asked, "animation.compile");
    let mut reader = cy_editor_core::codec::Reader::new(&payload);
    assert_eq!(reader.u32().unwrap(), 1);
    assert_eq!(
        reader.text().unwrap().as_bytes(),
        engine_audio_fixture("animation_locomotion_v1.cyanimgraph")
    );
    let status = converse(
        &[
            INITIALIZE,
            &tool_call(2, "animation.status", &[("reference", ANIMATION_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&status, 1, "compiled"), "true");
    assert_eq!(structured(&status, 1, "current"), "true");
    assert_eq!(structured(&status, 1, "states"), "idle walk");
    assert_eq!(structured(&status, 1, "parameters"), "moving stopped");
    assert!(structured(&status, 1, "transition.0").contains("idle -> walk on moving"));
}

/// Scrub the state machine to 0.4 s and open its condition: the request is the one the engine's
/// suite previews, and the status is the engine's answer.
fn preview_locomotion(editor: &mut Editor, asked: &Arc<Mutex<AnimationAsked>>) {
    // Nothing is previewed yet, so there is nothing to set a parameter on.
    let early = converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "animation.preview.parameter",
                r#"{"name":"moving","value":1}"#,
            ),
        ],
        editor,
    );
    let (refusal, refused) = tool_reply(&early, 1);
    assert!(
        refused && refusal.contains("nothing is previewed"),
        "{refusal}"
    );

    let previewed = converse(
        &[
            INITIALIZE,
            &call_json(
                2,
                "animation.preview.scrub",
                &format!(r#"{{"reference":"{ANIMATION_GRAPH}","time":0.4,"node":0}}"#),
            ),
            &call_json(
                3,
                "animation.preview.parameter",
                r#"{"name":"moving","value":1}"#,
            ),
        ],
        editor,
    );
    for index in 1..3 {
        let (text, is_error) = tool_reply(&previewed, index);
        assert!(!is_error, "call {index}: {text}");
    }
    settle_animation(editor);
    assert_eq!(
        last_animation_payload(asked, "animation.preview.set"),
        engine_audio_fixture("animation_preview_request_v1.wire"),
        "the engine's suite previews this request and checks it against direct evaluation"
    );
    let status = converse(
        &[INITIALIZE, &tool_call(2, "animation.status", &[])],
        editor,
    );
    assert_eq!(structured(&status, 1, "previewing"), "true");
    assert_eq!(structured(&status, 1, "state"), "walk");
    assert_eq!(structured(&status, 1, "joints"), "12");
}

/// Lengthen the idle-to-walk blend on the canvas: the file is the engine's edited fixture, and the
/// preview is sent again from it, parameters and time kept; undoing sends the original again.
fn edit_previewed_transition(
    editor: &mut Editor,
    sandbox: &Sandbox,
    asked: &Arc<Mutex<AnimationAsked>>,
) {
    let before = animation_requests(asked, "animation.preview.set");
    let edited = converse(
        &[INITIALIZE, &pose_property(2, 5, "duration", "0.625")],
        editor,
    );
    let (text, is_error) = tool_reply(&edited, 1);
    assert!(!is_error, "{text}");
    assert_eq!(
        animation_file(sandbox).as_bytes(),
        engine_audio_fixture("animation_locomotion_edited_v1.cyanimgraph")
    );
    settle_animation(editor);
    assert_eq!(
        animation_requests(asked, "animation.preview.set"),
        before + 1
    );
    let resent = last_animation_payload(asked, "animation.preview.set");
    let edited_source = engine_audio_fixture("animation_locomotion_edited_v1.cyanimgraph");
    assert!(
        resent
            .windows(edited_source.len())
            .any(|window| window == edited_source),
        "the preview follows the edited file"
    );

    let undo = r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#;
    converse(&[INITIALIZE, undo], editor);
    settle_animation(editor);
    assert_eq!(
        last_animation_payload(asked, "animation.preview.set"),
        engine_audio_fixture("animation_preview_request_v1.wire"),
        "undoing the edit previews the original graph again"
    );
}

/// Undo, one transaction at a time, down to no file at all.
fn undo_locomotion(editor: &mut Editor, sandbox: &Sandbox) {
    let undo = r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#;
    converse(&[INITIALIZE, undo], editor);
    assert!(
        animation_file(sandbox).contains("footstep@0.25; footstep@0.699999988"),
        "undoing the drag puts the event back where it was"
    );
    converse(&[INITIALIZE, undo], editor);
    assert!(animation_file(sandbox).contains("\"footstep@0.25\""));
    // One event, four wires, two properties, two nodes, a property, a wire, a property, two nodes,
    // a property, and the creation.
    for _ in 0..16 {
        converse(&[INITIALIZE, undo], editor);
    }
    assert!(
        !sandbox.0.join(ANIMATION_GRAPH).exists(),
        "undoing the creation removes the graph"
    );
}

// --- A project's own character, and the bake that reaches the game (#112's gaps) -----------------

const HERO_GRAPH: &str = "game/animation/hero.cyanimgraph";

/// The hero as the importer leaves it in a project: its source and its import record, with the ids
/// the engine's suite gave the records it cooked.
fn import_hero(sandbox: &Sandbox) {
    let characters = sandbox.0.join("characters");
    std::fs::create_dir_all(&characters).unwrap();
    std::fs::write(characters.join("hero.fbx"), b"; FBX 7.4.0 project file\n").unwrap();
    std::fs::write(
        characters.join("hero.fbx.import"),
        "version = 1\nimporter = \"fbx\"\n\
         sub_asset.\"animation/hero\" = \"0000000000005e1e0000000000000002\"\n\
         sub_asset.\"mesh/Body\" = \"0000000000005e1e0000000000000003\"\n\
         sub_asset.\"skeleton/Hips\" = \"0000000000005e1e0000000000000001\"\n",
    )
    .unwrap();
    let graph = sandbox.0.join(HERO_GRAPH);
    std::fs::create_dir_all(graph.parent().unwrap()).unwrap();
    std::fs::write(
        &graph,
        engine_audio_fixture("animation_hero_v1.cyanimgraph"),
    )
    .unwrap();
}

/// #112's GAPS, AS AN AGENT DRIVES THEM: the project's imported hero is listed, chosen for a graph
/// as one undoable transaction, sent to the engine before the preview that plays on it — the very
/// request the engine's suite plays on the imported character — and the graph is baked: the
/// request is the one the engine's suite bakes, and the rig it answers is written where Play loads
/// it. Undoing the choice puts the mannequin back, and the mannequin cannot be baked.
#[test]
fn an_imported_character_is_chosen_previewed_baked_and_undone_over_mcp() {
    let sandbox = Sandbox::new("animation-character");
    import_hero(&sandbox);
    let mut editor =
        Editor::new(Actor::human("animator")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/units.cyworld").unwrap();
    let asked = animation_runtime_double(&mut editor);
    settle_animation_catalogue(&mut editor);

    list_hero(&mut editor);
    choose_hero(&mut editor, &sandbox, &asked);
    bake_hero(&mut editor, &sandbox, &asked);
    undo_hero(&mut editor, &sandbox, &asked);
}

/// The project's characters, as its import records say.
fn list_hero(editor: &mut Editor) {
    let listed = converse(
        &[INITIALIZE, &tool_call(2, "animation.character.list", &[])],
        editor,
    );
    assert_eq!(
        structured(&listed, 1, "character.0"),
        "characters/hero.fbx skeleton=0000000000005e1e0000000000000001 \
         mesh=0000000000005e1e0000000000000003"
    );
    assert_eq!(
        structured(&listed, 1, "clip.0"),
        "hero from characters/hero.fbx"
    );
}

/// Chosen as one transaction, sent before the preview that plays on it, once.
fn choose_hero(editor: &mut Editor, sandbox: &Sandbox, asked: &Arc<Mutex<AnimationAsked>>) {
    let chosen = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "animation.character.set",
                &[("reference", HERO_GRAPH), ("model", "characters/hero.fbx")],
            ),
            &call_json(
                3,
                "animation.preview.scrub",
                &format!(r#"{{"reference":"{HERO_GRAPH}","node":1,"time":0.5}}"#),
            ),
        ],
        editor,
    );
    assert!(!tool_reply(&chosen, 1).1, "{}", tool_reply(&chosen, 1).0);
    assert!(!tool_reply(&chosen, 2).1, "{}", tool_reply(&chosen, 2).0);
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/animation/hero.cyanimcharacter")).unwrap(),
        "cyanimcharacter 1\nmodel \"characters/hero.fbx\"\n"
    );
    settle_animation(editor);
    {
        let asked = asked.lock().unwrap();
        let order: Vec<&str> = asked
            .requests
            .iter()
            .map(|(operation, _)| operation.as_str())
            .filter(|operation| {
                matches!(
                    *operation,
                    "animation.character.set" | "animation.preview.set"
                )
            })
            .collect();
        assert_eq!(
            order,
            ["animation.character.set", "animation.preview.set"],
            "the character goes first, once"
        );
    }
    assert_eq!(
        last_animation_payload(asked, "animation.character.set"),
        engine_audio_fixture("animation_character_request_v1.wire")
    );
    let status = converse(
        &[
            INITIALIZE,
            &tool_call(2, "animation.status", &[("reference", HERO_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(
        structured(&status, 1, "character_model"),
        "characters/hero.fbx"
    );
    assert_eq!(structured(&status, 1, "character_clips"), "hero");
    assert_eq!(structured(&status, 1, "character_skinned"), "true");
}

/// The engine's request, the engine's files, written where Play loads them, the directory replaced
/// whole by a bake again.
fn bake_hero(editor: &mut Editor, sandbox: &Sandbox, asked: &Arc<Mutex<AnimationAsked>>) {
    let bake = || {
        [
            INITIALIZE.to_owned(),
            tool_call(2, "animation.bake", &[("reference", HERO_GRAPH)]),
        ]
    };
    let lines = bake();
    let baked = converse_with_external_effects(&[&lines[0], &lines[1]], editor);
    assert!(!tool_reply(&baked, 1).1, "{}", tool_reply(&baked, 1).0);
    assert_eq!(structured(&baked, 1, "rig"), "hero");
    settle_animation(editor);
    assert_eq!(
        last_animation_payload(asked, "animation.bake"),
        engine_audio_fixture("animation_bake_request_v1.wire")
    );
    let rig = sandbox.0.join(".cy/cooked/animation/hero");
    let manifest = std::fs::read_to_string(rig.join("rig.cyrig")).unwrap();
    assert!(
        manifest.contains("clip \"hero\" \"clips/0.cyasset\""),
        "{manifest}"
    );
    assert_eq!(
        &std::fs::read(rig.join("program.cyasset")).unwrap()[..6],
        b"CYCOOK"
    );
    assert!(rig.join("clips/0.cyasset").exists());
    let status = converse(
        &[
            INITIALIZE,
            &tool_call(2, "animation.status", &[("reference", HERO_GRAPH)]),
        ],
        editor,
    );
    assert_eq!(structured(&status, 1, "baked"), "true");

    std::fs::write(rig.join("clips/9.cyasset"), b"stale").unwrap();
    converse_with_external_effects(&[&lines[0], &lines[1]], editor);
    settle_animation(editor);
    assert!(!rig.join("clips/9.cyasset").exists());
}

/// Undo the choice: the file goes, and the preview goes back to the mannequin, which cannot be
/// baked; redo chooses the hero again.
fn undo_hero(editor: &mut Editor, sandbox: &Sandbox, asked: &Arc<Mutex<AnimationAsked>>) {
    let before = animation_requests(asked, "animation.character.set");
    let undo = r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"edit.undo","arguments":{}}}"#;
    converse(&[INITIALIZE, undo], editor);
    settle_animation(editor);
    assert!(
        !sandbox
            .0
            .join("game/animation/hero.cyanimcharacter")
            .exists()
    );
    assert_eq!(
        animation_requests(asked, "animation.character.set"),
        before + 1
    );
    let mut mannequin = Writer::new();
    mannequin.u32(1);
    for _ in 0..3 {
        mannequin.text("");
    }
    mannequin.u32(0);
    assert_eq!(
        last_animation_payload(asked, "animation.character.set"),
        mannequin.finish()
    );
    let refused = converse_with_external_effects(
        &[
            INITIALIZE,
            &tool_call(2, "animation.bake", &[("reference", HERO_GRAPH)]),
        ],
        editor,
    );
    let (why, failed) = tool_reply(&refused, 1);
    assert!(failed && why.contains("mannequin"), "{why}");
    let redo = r#"{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"edit.redo","arguments":{}}}"#;
    converse(&[INITIALIZE, redo], editor);
    assert!(
        sandbox
            .0
            .join("game/animation/hero.cyanimcharacter")
            .exists()
    );
    // Choosing the mannequin by name removes the file, as one transaction of its own.
    let mannequin = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "animation.character.set",
                &[("reference", HERO_GRAPH), ("model", "")],
            ),
        ],
        editor,
    );
    assert!(
        !tool_reply(&mannequin, 1).1,
        "{}",
        tool_reply(&mannequin, 1).0
    );
    assert!(
        !sandbox
            .0
            .join("game/animation/hero.cyanimcharacter")
            .exists()
    );
    converse(&[INITIALIZE, undo], editor);
    assert!(
        sandbox
            .0
            .join("game/animation/hero.cyanimcharacter")
            .exists()
    );
    // A model with no skeleton is refused before anything is written.
    let refused = converse(
        &[
            INITIALIZE,
            &tool_call(
                2,
                "animation.character.set",
                &[("reference", HERO_GRAPH), ("model", "props/crate.obj")],
            ),
        ],
        editor,
    );
    assert!(tool_reply(&refused, 1).1);
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join("game/animation/hero.cyanimcharacter")).unwrap(),
        "cyanimcharacter 1\nmodel \"characters/hero.fbx\"\n"
    );
}

/// Ask for the vocabulary and wait for it, as a panel opening does.
fn settle_animation_catalogue(editor: &mut Editor) {
    editor.backend.animation.want();
    settle_animation(editor);
}

/// Issue #35: every global illumination edit the lighting panel makes is an MCP tool that does the
/// same thing, undone by `edit.undo` over the wire; the report and the GI debug views are reads.
#[test]
fn the_global_illumination_tools_author_and_undo_over_the_wire() {
    use cy_editor_services::illumination::IlluminationScene;

    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/gi.cyworld").unwrap();
    let scene = |editor: &Editor| {
        IlluminationScene::read(
            editor
                .documents
                .get(editor.workspace.active().unwrap())
                .unwrap(),
        )
    };
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#,
            r#"{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"gi.settings.set","arguments":{"quality":"epic","tier":"software-only","hardware_ray_tracing":false,"budget_ms":2.0}}}"#,
            r#"{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"gi.volume.create","arguments":{"at":[1.5,0.5,0.0],"size":[2.0,2.0,2.0]}}}"#,
            r#"{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"gi.emission.set","arguments":{"material":"materials/lamp-glass","mode":"off"}}}"#,
            r#"{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"viewport.view-mode.gi-tier","arguments":{}}}"#,
            r#"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"gi.status","arguments":{}}}"#,
        ],
        &mut editor,
    );
    let tools = match result(&replies, 1).get("tools") {
        Json::Array(items) => items.clone(),
        other => panic!("tools is not an array: {other:?}"),
    };
    let described = |name: &str| {
        tools
            .iter()
            .find(|tool| tool.get("name").as_text() == Some(name))
            .and_then(|tool| tool.get("description").as_text())
            .unwrap_or_else(|| panic!("{name} is not a tool"))
            .to_string()
    };
    for authoring in [
        "gi.settings.set",
        "gi.volume.create",
        "gi.volume.set",
        "gi.object.set-class",
        "gi.emission.set",
    ] {
        assert!(described(authoring).contains("reversible"), "{authoring}");
    }
    for read in ["gi.report", "gi.status", "viewport.view-mode.gi-emissive"] {
        assert!(described(read).contains("Effect: read"), "{read}");
    }
    for index in 2..=6 {
        let (text, is_error) = tool_reply(&replies, index);
        assert!(!is_error, "reply {index}: {text}");
    }
    let (view, _) = tool_reply(&replies, 5);
    assert!(view.contains("GiTier"), "{view}");
    let authored = scene(&editor);
    assert_eq!(authored.settings.quality, "epic");
    assert!(!authored.settings.hardware_ray_tracing);
    assert_eq!(authored.volumes.len(), 1);
    assert_eq!(authored.emission_of("materials/lamp-glass"), "off");

    // The volume's overrides, over the wire, then everything undone the same way.
    let volume = authored.volumes[0].id.to_string();
    let (failed, text) = call_tool(
        &mut editor,
        8,
        "gi.volume.set",
        &[("volume", &volume), ("tier", "world-only")],
    );
    assert!(!failed, "{text}");
    let replies = converse(
        &[
            INITIALIZE,
            r#"{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"gi.volume.set","arguments":{"volume":"VOLUME","sets":96,"far_field":25.0}}}"#
                .replace("VOLUME", &volume)
                .as_str(),
        ],
        &mut editor,
    );
    let (text, is_error) = tool_reply(&replies, 1);
    assert!(!is_error, "{text}");
    assert_eq!(scene(&editor).volumes[0].sets, 96);
    assert_eq!(
        scene(&editor).volumes[0].far_field.to_bits(),
        25.0_f32.to_bits()
    );
    for id in 10..15 {
        let (failed, text) = call_tool(&mut editor, id, "edit.undo", &[]);
        assert!(!failed, "{text}");
    }
    let undone = scene(&editor);
    assert!(undone.volumes.is_empty());
    assert!(undone.emission.is_empty());
    assert!(undone.settings_node.is_none());
}

// --- UI layout (#29) -------------------------------------------------------------------------------

/// What the UI double was asked: every `ui.*` operation with its payload.
type UiAsked = Arc<Mutex<Vec<(String, Vec<u8>)>>>;

/// A runtime that answers `ui.*` with the ENGINE'S OWN replies, byte for byte:
/// `cy_test_integration_editor_backend_ui_layout`'s vocabulary and its 320x180 preview.
fn ui_runtime_double(editor: &mut Editor) -> UiAsked {
    let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
    let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
    editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
    let asked: UiAsked = Arc::new(Mutex::new(Vec::new()));
    let recorded = Arc::clone(&asked);
    let catalogue = engine_audio_fixture("ui_catalogue_v1.wire");
    let preview = engine_audio_fixture("ui_preview_reply_v1.wire");
    std::thread::spawn(move || {
        let (mut reader, mut writer) = (runtime_reader, runtime_writer);
        let _ = cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| {
            Some(match message {
                Message::ServiceRequest {
                    request,
                    operation,
                    payload,
                    ..
                } => {
                    let (kind, reply) = match operation.as_str() {
                        "ui.catalogue.get" => (ServiceEventKind::Completed, catalogue.clone()),
                        "ui.preview.render" => (ServiceEventKind::Completed, preview.clone()),
                        _ => {
                            let mut failure = Writer::new();
                            failure.u32(1);
                            failure.text("operation-unsupported");
                            failure.text("the UI double serves ui.* only");
                            (ServiceEventKind::Failed, failure.finish())
                        }
                    };
                    if operation.starts_with("ui.") {
                        recorded.lock().unwrap().push((operation, payload));
                    }
                    vec![Message::ServiceEvent {
                        request,
                        kind,
                        schema_version: 1,
                        payload: reply,
                    }]
                }
                Message::Apply { request, .. } | Message::SyncWorld { request, .. } => {
                    vec![Message::Applied {
                        request,
                        frame: cy_editor_protocol::FrameId::from_raw(1),
                        observed: Vec::new(),
                    }]
                }
                _ => Vec::new(),
            })
        });
    });
    asked
}

/// Pump the editor until the double has answered everything the editor asked.
fn settle_ui(editor: &mut Editor) {
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    loop {
        editor.pump();
        let requests = &editor.backend.ui_layout;
        if !requests.pending() && requests.catalogue().is_some() {
            return;
        }
        assert!(
            std::time::Instant::now() < deadline,
            "the UI requests were never answered"
        );
        std::thread::sleep(std::time::Duration::from_millis(1));
    }
}

fn ui_previews(asked: &UiAsked) -> Vec<Vec<u8>> {
    asked
        .lock()
        .unwrap()
        .iter()
        .filter(|(operation, _)| operation == "ui.preview.render")
        .map(|(_, payload)| payload.clone())
        .collect()
}

/// The `cyui` text a preview payload carries: its first text, after the format.
fn previewed_text(payload: &[u8]) -> String {
    let mut reader = cy_editor_core::codec::Reader::new(payload);
    assert_eq!(reader.u32().unwrap(), 1);
    reader.text().unwrap()
}

const UI_DOCUMENT: &str = "game/ui/menu.cyui";

#[test]
#[expect(
    clippy::too_many_lines,
    reason = "one conversation: create, add, lay out, bind, style, preview, then undo it all"
)]
fn a_ui_document_is_laid_out_previewed_and_undone_over_mcp() {
    let sandbox = Sandbox::new("ui-layout");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/menus.cyworld").unwrap();
    let asked = ui_runtime_double(&mut editor);
    // The vocabulary is asked for once something wants it; an agent's first preview does.
    editor.backend.ui_layout.want();
    settle_ui(&mut editor);

    let authored = converse(
        &[
            INITIALIZE,
            &tool_call(2, "ui.document.create", &[("reference", UI_DOCUMENT)]),
            &tool_call(
                3,
                "ui.widget.add",
                &[
                    ("reference", UI_DOCUMENT),
                    ("kind", "column"),
                    ("parent", "#root"),
                    ("id", "main"),
                ],
            ),
            &tool_call(
                4,
                "ui.widget.add",
                &[
                    ("reference", UI_DOCUMENT),
                    ("kind", "button"),
                    ("parent", "#main"),
                    ("id", "play"),
                    ("text", "Play"),
                ],
            ),
            &tool_call(
                5,
                "ui.widget.add",
                &[
                    ("reference", UI_DOCUMENT),
                    ("kind", "button"),
                    ("parent", "#main"),
                    ("id", "quit"),
                    ("text", "Quit"),
                ],
            ),
            &tool_call(
                6,
                "ui.widget.identity",
                &[
                    ("reference", UI_DOCUMENT),
                    ("widget", "#play"),
                    ("id", "play"),
                    ("classes", "primary wide"),
                ],
            ),
            r##"{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"ui.widget.layout","arguments":{"reference":"game/ui/menu.cyui","widget":"#main","anchor":[0.5,0.5,0.5,0.5],"offset":[-120,-60,120,60]}}}"##,
            &tool_call(
                8,
                "ui.widget.set",
                &[
                    ("reference", UI_DOCUMENT),
                    ("widget", "#main"),
                    ("key", "gap"),
                    ("value", "8"),
                ],
            ),
            &tool_call(
                9,
                "ui.widget.bind",
                &[
                    ("reference", UI_DOCUMENT),
                    ("widget", "#quit"),
                    ("name", "quit_label"),
                    ("mode", "one-way"),
                ],
            ),
            // Quit before Play: a reorder among the column's children.
            &tool_call(
                10,
                "ui.widget.move",
                &[
                    ("reference", UI_DOCUMENT),
                    ("widget", "#quit"),
                    ("parent", "#main"),
                    ("position", "0"),
                ],
            ),
            // A kind the engine's toolkit does not make is refused, naming the ones it does.
            &tool_call(
                11,
                "ui.widget.add",
                &[
                    ("reference", UI_DOCUMENT),
                    ("kind", "sliderr"),
                    ("parent", "#main"),
                ],
            ),
        ],
        &mut editor,
    );
    for index in 1..=9 {
        assert_eq!(
            result(&authored, index).get("isError"),
            &Json::Bool(false),
            "{}",
            tool_text(&authored, index)
        );
    }
    assert_eq!(result(&authored, 10).get("isError"), &Json::Bool(true));
    assert!(tool_text(&authored, 10).contains("slider"));
    let expected = "cyui 1\npanel #root anchor=[0, 0, 1, 1] offset=[0, 0, 0, 0]\n  column #main anchor=[0.5, 0.5, 0.5, 0.5] offset=[-120, -60, 120, 60] gap=8\n    button #quit text=\"Quit\" bind=quit_label\n    button #play .primary .wide text=\"Play\"\n";
    let on_disk = std::fs::read_to_string(sandbox.0.join(UI_DOCUMENT)).unwrap();
    assert_eq!(on_disk, expected);

    // A preview at a target, a DPI and a state: the engine is sent the document as saved, with
    // the state on the line of the widget it names.
    let previewed = converse(
        &[
            INITIALIZE,
            r##"{"jsonrpc":"2.0","id":12,"method":"tools/call","params":{"name":"ui.preview","arguments":{"reference":"game/ui/menu.cyui","size":[640,360],"dpi":2,"state":"hover","state_widget":"#play"}}}"##,
        ],
        &mut editor,
    );
    assert_eq!(
        result(&previewed, 1).get("isError"),
        &Json::Bool(false),
        "{}",
        tool_text(&previewed, 1)
    );
    settle_ui(&mut editor);
    let sent = ui_previews(&asked);
    let last = sent.last().expect("a preview was sent");
    assert_eq!(previewed_text(last), expected);
    let tail = &last[last.len() - 5..];
    assert_eq!(&tail[..4], &5_u32.to_le_bytes(), "button #play is line 5");
    assert_eq!(tail[4], 1, "hover");
    let status = converse(
        &[
            INITIALIZE,
            &tool_call(13, "ui.status", &[("reference", UI_DOCUMENT)]),
        ],
        &mut editor,
    );
    // The engine's own numbers, decoded from the reply its suite wrote.
    assert_eq!(structured(&status, 1, "image"), "320x180");
    assert_eq!(structured(&status, 1, "target"), "640x360");
    assert_eq!(structured(&status, 1, "state"), "hover");
    assert!(structured(&status, 1, "classes").contains("primary"));

    // Undo puts the file back one edit — Play before Quit again — and the canvas is drawn again
    // from it; redo restores the move.
    let before = ui_previews(&asked).len();
    let undone = converse(&[INITIALIZE, &tool_call(14, "edit.undo", &[])], &mut editor);
    assert_eq!(result(&undone, 1).get("isError"), &Json::Bool(false));
    let reverted = std::fs::read_to_string(sandbox.0.join(UI_DOCUMENT)).unwrap();
    assert!(
        reverted.find("#play").unwrap() < reverted.find("#quit").unwrap(),
        "{reverted}"
    );
    settle_ui(&mut editor);
    let after = ui_previews(&asked);
    assert!(after.len() > before, "the undo was not previewed");
    assert_eq!(previewed_text(after.last().unwrap()), reverted);
    let redone = converse(&[INITIALIZE, &tool_call(15, "edit.redo", &[])], &mut editor);
    assert_eq!(result(&redone, 1).get("isError"), &Json::Bool(false));
    assert_eq!(
        std::fs::read_to_string(sandbox.0.join(UI_DOCUMENT)).unwrap(),
        expected
    );
}

/// `samples/16-menus/project/ui/`: the menus sample's documents, sheet and themes.
fn menus_sample_ui() -> std::path::PathBuf {
    std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("../../../samples/16-menus/project/ui")
}

#[test]
fn the_menus_sample_is_authored_by_the_ui_layout_tools() {
    // The menus a game copies are MADE IN THE EDITOR: `session.jsonl` is the designer's session —
    // every widget placed, named, classed, laid out and bound through the UI layout tools — and
    // replaying it over MCP into an empty project writes exactly the committed documents. Write
    // them again after changing the session with `CY_MENUS_UPDATE=1`.
    let sandbox = Sandbox::new("menus-authoring");
    let mut editor =
        Editor::new(Actor::human("designer")).with_project(ProjectService::new(&sandbox.0));
    editor.open_document("worlds/menus.cyworld").unwrap();
    let session = std::fs::read_to_string(menus_sample_ui().join("session.jsonl")).unwrap();
    let calls: Vec<String> = session
        .lines()
        .filter(|line| !line.trim().is_empty())
        .enumerate()
        .map(|(index, call)| {
            format!(
                r#"{{"jsonrpc":"2.0","id":{},"method":"tools/call","params":{call}}}"#,
                index + 2
            )
        })
        .collect();
    // In connections of forty calls: a connection's budget is an agent's, not a session's.
    for (batch, chunk) in calls.chunks(40).enumerate() {
        let mut lines: Vec<&str> = vec![INITIALIZE];
        lines.extend(chunk.iter().map(String::as_str));
        let replies = converse_within(&lines, &mut editor, "ui/");
        assert_eq!(replies.len(), chunk.len() + 1);
        for index in 1..replies.len() {
            assert_eq!(
                result(&replies, index).get("isError"),
                &Json::Bool(false),
                "call {}: {}",
                batch * 40 + index,
                tool_text(&replies, index)
            );
        }
    }
    let update = std::env::var_os("CY_MENUS_UPDATE").is_some();
    let mut compared = 0;
    for relative in [
        "menus.cyss",
        "themes/high-contrast.cyss",
        "themes/ember.cyss",
        "main_menu.cyui",
        "settings.cyui",
        "pause.cyui",
        "inventory.cyui",
        "playing.cyui",
    ] {
        let made = std::fs::read_to_string(sandbox.0.join("ui").join(relative)).unwrap();
        let committed = menus_sample_ui().join(relative);
        if update {
            std::fs::create_dir_all(committed.parent().unwrap()).unwrap();
            std::fs::write(&committed, &made).unwrap();
        }
        assert_eq!(
            std::fs::read_to_string(&committed).unwrap_or_default(),
            made,
            "{relative} is not what the session authors"
        );
        compared += 1;
    }
    assert_eq!(compared, 8);
    // And the whole session is undoable, one call at a time: undo every edit and nothing is left.
    let undo: Vec<String> = (0..calls.len())
        .map(|index| tool_call(1000 + u32::try_from(index).unwrap(), "edit.undo", &[]))
        .collect();
    for chunk in undo.chunks(40) {
        let mut lines: Vec<&str> = vec![INITIALIZE];
        lines.extend(chunk.iter().map(String::as_str));
        let _ = converse_within(&lines, &mut editor, "ui/");
    }
    assert!(
        !sandbox.0.join("ui/main_menu.cyui").exists(),
        "undoing the session left a document behind"
    );
}

fn history_length(editor: &Editor) -> usize {
    let document = editor.workspace.active().unwrap();
    editor
        .documents
        .get(document)
        .unwrap()
        .history()
        .entries()
        .len()
}

#[test]
fn foliage_is_painted_as_one_undo_step_over_mcp() {
    let mut editor = Editor::new(Actor::human("designer"));
    editor.open_document("worlds/city.cyworld").unwrap();
    let (refused, created) = call_tool(&mut editor, 2, "terrain.create", &[]);
    assert!(!refused, "{created}");
    let terrain = created
        .lines()
        .find_map(|line| line.strip_prefix("terrain = "))
        .expect("the reply names the terrain");
    let before = history_length(&editor);
    let stroke = |plant| {
        [
            ("terrain", terrain),
            ("points", "0.2 0.2; 0.4 0.4"),
            ("plant", plant),
        ]
    };

    let (refused, text) = call_tool(&mut editor, 3, "foliage.brush.apply", &stroke("fir"));
    assert!(!refused, "{text}");
    assert_eq!(history_length(&editor), before + 1);

    let (refused, text) = call_tool(&mut editor, 4, "foliage.brush.apply", &stroke("baobab"));
    assert!(refused, "a species the engine lacks was painted: {text}");
    assert!(text.contains("fir"), "the refusal lists no species: {text}");
    assert_eq!(history_length(&editor), before + 1);

    let (refused, text) = call_tool(&mut editor, 5, "foliage.status", &[]);
    assert!(!refused, "{text}");
}
