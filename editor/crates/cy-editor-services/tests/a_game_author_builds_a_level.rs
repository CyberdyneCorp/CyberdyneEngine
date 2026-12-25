// SPDX-License-Identifier: MIT
//! A game author builds a level from nothing, through commands alone, and plays it.
//!
//! This is the loop a game needs from the editor, in the order a person does it: open a project,
//! create entities, give them components — including a `ScriptBehaviour` naming a Swift
//! `@Behaviour`, which no dedicated command attaches — set their fields, undo and redo, delete,
//! save, reopen byte-for-byte, and press play on what was authored. Every step goes through the
//! command registry, the one path the shell, the palette and an agent share.
//!
//! --- THE GAP THIS PINS ----------------------------------------------------------------------------
//!
//! Before `scene.add-component`, `scene.remove-component` and `scene.set-field` an entity could only
//! receive the components a dedicated command knew (a body, a collider, a light, a camera, a mesh).
//! Nothing could attach a behaviour, so no level authored in the editor could run game code.

#![cfg(unix)]

use std::os::unix::net::UnixListener;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

use cy_editor_commands::context::Outcome;
use cy_editor_commands::registry::{Arguments, Registry};
use cy_editor_commands::scope::Scope;
use cy_editor_core::Actor;
use cy_editor_core::ids::{DocumentId, NodeId};
use cy_editor_core::problem::Result;
use cy_editor_core::value::Value;
use cy_editor_protocol::Message;
use cy_editor_services::editor::Editor;
use cy_editor_services::project::ProjectService;
use cy_editor_services::{RuntimeSession, Template, builtin, worldfile};

const WORLD: &str = "worlds/main.cyworld";

struct Sandbox(PathBuf);

impl Sandbox {
    fn new(name: &str) -> Self {
        let unique = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .map_or(0, |elapsed| elapsed.as_nanos());
        let path = std::env::temp_dir()
            // The name is in the PARENT, which `Drop` removes: two sandboxes made in the same
            // clock tick (macOS reads the clock in microseconds, and the cases run in parallel)
            // would otherwise share it, and the first to finish would delete the other's project.
            .join(format!(
                "cy-game-author-{}-{name}-{unique}",
                std::process::id()
            ))
            .join(name);
        std::fs::create_dir_all(&path).expect("a writable temporary directory");
        Self(path)
    }

    fn path(&self) -> &Path {
        &self.0
    }
}

impl Drop for Sandbox {
    fn drop(&mut self) {
        if let Some(parent) = self.0.parent() {
            let _ = std::fs::remove_dir_all(parent);
        }
    }
}

/// The editor a person has open, with the registry every surface shares.
struct Session {
    editor: Editor,
    registry: Registry,
}

impl Session {
    fn on(project: &Path) -> Self {
        let mut registry = Registry::new();
        builtin::register(&mut registry).expect("the built-in commands satisfy their metadata");
        Self {
            editor: Editor::new(Actor::human("game author"))
                .with_project(ProjectService::new(project)),
            registry,
        }
    }

    fn run(&mut self, command: &str, arguments: &[(&str, &str)]) -> Result<Outcome> {
        let arguments = arguments
            .iter()
            .fold(Arguments::new(), |built, (name, value)| {
                built.with(*name, Value::Text((*value).to_string()))
            });
        self.editor
            .invoke(&self.registry, command, &Scope::unrestricted(), &arguments)
    }

    fn ok(&mut self, command: &str, arguments: &[(&str, &str)]) -> Outcome {
        self.run(command, arguments)
            .unwrap_or_else(|problem| panic!("{command} was refused: {problem:?}"))
    }

    fn create(&mut self, name: &str) -> String {
        let entity = self
            .ok("scene.create-entity", &[])
            .values
            .get("entity")
            .and_then(Value::as_text)
            .expect("create-entity names what it made")
            .to_string();
        self.ok(
            "scene.rename-entity",
            &[("entity", &entity), ("name", name)],
        );
        entity
    }

    fn document(&self) -> &cy_editor_documents::Document {
        let id: DocumentId = self.editor.workspace.active().expect("a world is open");
        self.editor.documents.get(id).expect("the open world")
    }

    /// A field of a component, read by the names the schema gives them.
    fn field(&self, entity: &str, component: &str, field: &str) -> Option<Value> {
        let document = self.document();
        let node = NodeId::from_u128(u128::from_str_radix(entity, 16).expect("an identity"));
        let definition = document.schema().type_named(component)?;
        let field = definition.field_named(field)?.id;
        document
            .content()
            .field(node, definition.id, field)
            .cloned()
    }

    fn has(&self, entity: &str, component: &str) -> bool {
        let document = self.document();
        let node = NodeId::from_u128(u128::from_str_radix(entity, 16).expect("an identity"));
        document
            .schema()
            .type_named(component)
            .is_some_and(|definition| document.content().has_component(node, definition.id))
    }
}

fn new_project(sandbox: &Sandbox) {
    Template::named("empty")
        .expect("the empty template")
        .create(sandbox.path())
        .expect("a new project");
}

#[test]
fn a_component_the_schema_declares_is_added_set_removed_and_each_step_undoes() {
    let sandbox = Sandbox::new("components");
    new_project(&sandbox);
    let mut session = Session::on(sandbox.path());
    session
        .editor
        .open_document(WORLD)
        .expect("the world opens");
    let player = session.create("Player");
    // The inspector's Add Component list: what the schema declares and the entity lacks, and the
    // engine-contract behaviour component the template's world does not declare yet.
    let node = NodeId::from_u128(u128::from_str_radix(&player, 16).expect("an identity"));
    let addable = cy_editor_services::components::addable_components(session.document(), node);
    assert!(
        addable.contains(&"ScriptBehaviour".to_string()),
        "{addable:?}"
    );
    assert!(!addable.contains(&"Transform".to_string()), "{addable:?}");

    // ADD: a behaviour, which the template's world did not declare until now.
    session.ok(
        "scene.add-component",
        &[("entity", &player), ("component", "ScriptBehaviour")],
    );
    assert_eq!(
        session.field(&player, "ScriptBehaviour", "class"),
        Some(Value::Text(String::new())),
        "a new component starts at each field's zero value"
    );
    let refused = session
        .run(
            "scene.add-component",
            &[("entity", &player), ("component", "ScriptBehaviour")],
        )
        .expect_err("a second copy of a component is refused");
    assert!(refused.to_string().contains("already has it"), "{refused}");

    // SET: text read against the field's declared kind.
    session.ok(
        "scene.set-field",
        &[
            ("entity", &player),
            ("component", "ScriptBehaviour"),
            ("field", "class"),
            ("value", "PlayerController"),
        ],
    );
    // A created entity already has a Transform, so it is set rather than added.
    let refused = session
        .run(
            "scene.add-component",
            &[("entity", &player), ("component", "Transform")],
        )
        .expect_err("the entity already has a Transform");
    assert!(refused.to_string().contains("scene.set-field"), "{refused}");
    session.ok(
        "scene.set-field",
        &[
            ("entity", &player),
            ("component", "Transform"),
            ("field", "translation"),
            ("value", "1, 2, -3"),
        ],
    );
    assert_eq!(
        session.field(&player, "Transform", "translation"),
        Some(Value::Vec3([1.0, 2.0, -3.0]))
    );
    let refused = session
        .run(
            "scene.set-field",
            &[
                ("entity", &player),
                ("component", "Transform"),
                ("field", "translation"),
                ("value", "up"),
            ],
        )
        .expect_err("a value of the wrong shape is refused");
    assert!(refused.to_string().contains("three numbers"), "{refused}");

    // UNDO AND REDO of a set restore exactly the value it replaced.
    session.ok("edit.undo", &[]);
    assert_eq!(
        session.field(&player, "Transform", "translation"),
        Some(Value::Vec3([0.0, 0.0, 0.0]))
    );
    session.ok("edit.redo", &[]);
    assert_eq!(
        session.field(&player, "Transform", "translation"),
        Some(Value::Vec3([1.0, 2.0, -3.0]))
    );

    // REMOVE, and undo brings the component back with the values it had.
    session.ok(
        "scene.remove-component",
        &[("entity", &player), ("component", "ScriptBehaviour")],
    );
    assert!(!session.has(&player, "ScriptBehaviour"));
    session.ok("edit.undo", &[]);
    assert_eq!(
        session.field(&player, "ScriptBehaviour", "class"),
        Some(Value::Text("PlayerController".into()))
    );

    // An unknown component names what the schema does declare.
    let refused = session
        .run(
            "scene.add-component",
            &[("entity", &player), ("component", "Jetpack")],
        )
        .expect_err("a component the schema does not declare is refused");
    assert!(refused.to_string().contains("Transform"), "{refused}");
}

/// Two entities running the same behaviour, `Jumper`.
fn two_jumpers(session: &mut Session) -> (String, String) {
    let hero = session.create("Hero");
    let extra = session.create("Extra");
    for entity in [&hero, &extra] {
        session.ok(
            "scene.add-component",
            &[("entity", entity), ("component", "ScriptBehaviour")],
        );
        session.ok(
            "scene.set-field",
            &[
                ("entity", entity),
                ("component", "ScriptBehaviour"),
                ("field", "class"),
                ("value", "Jumper"),
            ],
        );
    }
    (hero, extra)
}

/// A second editor opening the saved world finds the overrides on the entity they were authored on.
fn reopened_with_overrides(sandbox: &Sandbox, hero: &str, extra: &str) {
    let text = std::fs::read_to_string(sandbox.path().join(WORLD)).expect("the saved world");
    assert!(text.contains("\"lives\""), "{text}");
    let mut second = Session::on(sandbox.path());
    second
        .editor
        .open_document(WORLD)
        .expect("the world reopens");
    assert_eq!(
        second.field(hero, "ScriptBehaviour", "lives"),
        Some(Value::Int(7))
    );
    assert_eq!(
        second.field(hero, "ScriptBehaviour", "jumpVelocity"),
        Some(Value::Float(12.5))
    );
    assert_eq!(second.field(extra, "ScriptBehaviour", "lives"), None);
}

#[test]
fn an_export_override_is_per_entity_range_checked_saved_reopened_and_undone() {
    let sandbox = Sandbox::new("exports");
    new_project(&sandbox);
    let mut session = Session::on(sandbox.path());
    session
        .editor
        .open_document(WORLD)
        .expect("the world opens");
    let (hero, extra) = two_jumpers(&mut session);

    // OVERRIDE on one entity, with the kind and range `script.behaviour.exports` reported.
    let lives = [
        ("entity", hero.as_str()),
        ("export", "lives"),
        ("kind", "i64"),
        ("range", "1..9"),
    ];
    let refused = session
        .run(
            "script.set-export",
            &[&lives[..], &[("value", "12")]].concat(),
        )
        .expect_err("a value outside the declared range is refused");
    assert!(refused.to_string().contains("1..9"), "{refused}");
    assert_eq!(session.field(&hero, "ScriptBehaviour", "lives"), None);
    session.ok(
        "script.set-export",
        &[&lives[..], &[("value", "5")]].concat(),
    );
    session.ok(
        "script.set-export",
        &[
            ("entity", &hero),
            ("export", "jumpVelocity"),
            ("kind", "f32"),
            ("range", "0..20"),
            ("value", "12.5"),
        ],
    );
    assert_eq!(
        session.field(&hero, "ScriptBehaviour", "lives"),
        Some(Value::Int(5))
    );
    assert_eq!(
        session.field(&hero, "ScriptBehaviour", "jumpVelocity"),
        Some(Value::Float(12.5))
    );
    assert_eq!(
        session.field(&extra, "ScriptBehaviour", "lives"),
        None,
        "the other instance keeps the behaviour's default"
    );
    assert_eq!(
        session.field(&hero, "ScriptBehaviour", "class"),
        Some(Value::Text("Jumper".into())),
        "adding an override keeps the component's other fields"
    );
    // A second write sets the field in place; another kind for the same export is refused.
    session.ok(
        "script.set-export",
        &[&lives[..], &[("value", "7")]].concat(),
    );
    let refused = session
        .run(
            "script.set-export",
            &[
                ("entity", &extra),
                ("export", "lives"),
                ("kind", "string"),
                ("value", "many"),
            ],
        )
        .expect_err("an export stored as one kind is not overridden as another");
    assert!(refused.to_string().contains("Int"), "{refused}");

    // SAVE AND REOPEN: the overrides are the world's.
    session.ok("file.save", &[]);
    reopened_with_overrides(&sandbox, &hero, &extra);

    // CLEAR, and undo puts the override back exactly.
    session.ok(
        "script.clear-export",
        &[("entity", &hero), ("export", "lives")],
    );
    assert_eq!(session.field(&hero, "ScriptBehaviour", "lives"), None);
    session.ok("edit.undo", &[]);
    assert_eq!(
        session.field(&hero, "ScriptBehaviour", "lives"),
        Some(Value::Int(7))
    );
    // Undoing the first override of an export takes the field off the component again.
    session.ok("edit.undo", &[]);
    session.ok("edit.undo", &[]);
    assert_eq!(
        session.field(&hero, "ScriptBehaviour", "lives"),
        Some(Value::Int(5))
    );
    session.ok("edit.undo", &[]);
    assert_eq!(
        session.field(&hero, "ScriptBehaviour", "jumpVelocity"),
        None
    );
    session.ok("edit.undo", &[]);
    assert_eq!(session.field(&hero, "ScriptBehaviour", "lives"), None);
}

/// An override declares its field on `ScriptBehaviour` for the whole world. A behaviour attached
/// afterwards must not be given it: Play would refuse a class with no such export, and quietly zero
/// one that has it.
#[test]
fn a_behaviour_added_after_an_override_keeps_its_own_defaults() {
    let sandbox = Sandbox::new("late-behaviour");
    new_project(&sandbox);
    let mut session = Session::on(sandbox.path());
    session
        .editor
        .open_document(WORLD)
        .expect("the world opens");
    let (hero, extra) = two_jumpers(&mut session);
    session.ok(
        "script.set-export",
        &[
            ("entity", &hero),
            ("export", "lives"),
            ("kind", "i64"),
            ("value", "5"),
        ],
    );
    let script = [("entity", extra.as_str()), ("component", "ScriptBehaviour")];
    session.ok("scene.remove-component", &script);
    session.ok("scene.add-component", &script);

    assert_eq!(session.field(&extra, "ScriptBehaviour", "lives"), None);
    assert_eq!(
        session.field(&extra, "ScriptBehaviour", "class"),
        Some(Value::Text(String::new()))
    );
}

#[test]
fn a_level_built_by_commands_saves_reopens_byte_for_byte_and_plays() {
    let sandbox = Sandbox::new("level");
    new_project(&sandbox);
    let (socket, heard, server) = runtime_double();
    let mut session = Session::on(sandbox.path());
    session.editor.runtime = RuntimeSession::connect_hosted(&socket).expect("a runtime");
    session
        .editor
        .open_document(WORLD)
        .expect("the world opens");

    let player = session.create("Player");
    session.ok(
        "scene.add-component",
        &[("entity", &player), ("component", "ScriptBehaviour")],
    );
    for (component, field, value) in [
        ("Transform", "translation", "0 1 0"),
        ("ScriptBehaviour", "class", "PlayerController"),
    ] {
        session.ok(
            "scene.set-field",
            &[
                ("entity", &player),
                ("component", component),
                ("field", field),
                ("value", value),
            ],
        );
    }
    // A second entity, deleted, undone and deleted again: what is saved is the final state.
    let crate_entity = session.create("Crate");
    session.ok("scene.delete-entity", &[("entity", &crate_entity)]);
    session.ok("edit.undo", &[]);
    assert_eq!(session.document().content().node_count(), 2);
    session.ok("scene.delete-entity", &[("entity", &crate_entity)]);
    assert_eq!(session.document().content().node_count(), 1);

    // The runtime is told what the editor holds every frame: here, the unsaved level as a whole,
    // because the runtime has never seen this document and its file on disk is stale.
    session.editor.pump();

    // SAVE, then a second editor opens it and writes the very same bytes.
    session.ok("file.save", &[]);
    let saved = std::fs::read(sandbox.path().join(WORLD)).expect("the saved world");
    let text = String::from_utf8(saved.clone()).expect("a world is text");
    assert!(text.contains("runtime \"ScriptBehaviour\""), "{text}");
    assert!(text.contains("\"PlayerController\""), "{text}");
    let mut second = Session::on(sandbox.path());
    second
        .editor
        .open_document(WORLD)
        .expect("the world reopens");
    assert_eq!(
        worldfile::write_world(second.document()).into_bytes(),
        saved,
        "reopening and writing again changes no byte"
    );
    assert!(!second.document().is_dirty());
    assert_eq!(
        second.field(&player, "ScriptBehaviour", "class"),
        Some(Value::Text("PlayerController".into())),
        "identities survive the round trip"
    );

    // PLAY what was authored: the runtime holds this world and is asked to simulate it.
    let summary = session.ok("play.enter", &[]).summary;
    assert!(summary.contains("PLAYING"), "{summary}");
    let deadline = Instant::now() + Duration::from_secs(2);
    while heard.lock().unwrap().len() < 2 && Instant::now() < deadline {
        std::thread::sleep(Duration::from_millis(5));
    }
    let heard = heard.lock().unwrap().clone();
    assert_eq!(heard.len(), 2, "{heard:?}");
    assert_eq!(
        heard[0].as_bytes(),
        saved.as_slice(),
        "the runtime simulates exactly the world that was saved"
    );
    assert_eq!(heard[1], "play playing");

    drop(session);
    drop(server);
    let _ = std::fs::remove_file(socket);
}

/// A runtime that records the world it was given and the play it was asked for.
fn runtime_double() -> (
    PathBuf,
    Arc<Mutex<Vec<String>>>,
    std::thread::JoinHandle<()>,
) {
    // Not inside the project: a socket path is limited to 104 bytes on macOS, and the sandbox's own
    // path is already most of that.
    let path = std::env::temp_dir().join(format!("cy-ga-{}.sock", std::process::id()));
    let _ = std::fs::remove_file(&path);
    let listener = UnixListener::bind(&path).expect("a listening socket");
    let heard = Arc::new(Mutex::new(Vec::new()));
    let record = Arc::clone(&heard);
    let handle = std::thread::spawn(move || {
        let Ok((stream, _)) = listener.accept() else {
            return;
        };
        let mut reader = stream.try_clone().expect("a reader");
        let mut writer = stream;
        let _ =
            cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| match message {
                Message::Hello { .. } => Some(vec![Message::Welcome {
                    abi_major: 1,
                    abi_minor: 1,
                    runtime: "game author double".into(),
                }]),
                Message::SyncWorld { request, world } => {
                    let text = String::from_utf8(world).expect("the authored world is text");
                    record.lock().expect("the record").push(text);
                    Some(vec![Message::Applied {
                        request,
                        frame: cy_editor_protocol::FrameId::from_raw(1),
                        observed: Vec::new(),
                    }])
                }
                Message::Play {
                    request,
                    state,
                    mode,
                } => {
                    record
                        .lock()
                        .expect("the record")
                        .push(format!("play {state}"));
                    Some(vec![Message::Playing {
                        request,
                        state,
                        mode,
                        detail: "1 entity".into(),
                    }])
                }
                _ => Some(Vec::new()),
            });
    });
    (path, heard, handle)
}
