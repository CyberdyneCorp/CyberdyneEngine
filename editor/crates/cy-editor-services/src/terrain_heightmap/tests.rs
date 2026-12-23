// SPDX-License-Identifier: MIT
use std::sync::Arc;
use std::sync::atomic::{AtomicU8, Ordering};

use cy_editor_commands::{AssetImportOutcome, Scope};
use cy_editor_core::Actor;
use cy_editor_core::codec::Writer;
use cy_editor_protocol::{Message, RequestId, ServiceEventKind, Session, read_frame, write_frame};

use super::*;
use crate::Editor;
use crate::assets::{AssetImportService, ImportRunner};
use crate::project::ProjectService;
use crate::runtime::RuntimeSession;
use crate::terrain::TerrainStack;

const ASSET: &str = "3498862e345c8ae2046fd511c03c6259";

/// Writes what `cy_import_cli` writes for a height grid, without its samples. The content hash is
/// `mark` repeated, so a test can change the source.
struct FakeImporter {
    mark: Arc<AtomicU8>,
}

fn cooked(mark: u8, edge: u32, sample_metres: f32) -> Vec<u8> {
    let mut bytes = vec![0_u8; HEADER_BYTES];
    bytes[HASH_AT..HASH_AT + 32].fill(mark);
    let mut payload = Writer::new();
    let tiles = (edge - 1) / 64;
    for value in [1, edge, edge, 64, tiles, tiles] {
        payload.u32(value);
    }
    for value in [sample_metres, -10.0, 90.0] {
        payload.f32(value);
    }
    payload.u32(0);
    bytes.extend(payload.finish());
    bytes
}

impl ImportRunner for FakeImporter {
    fn run(&self, root: &Path, request: &AssetImportRequest) -> Result<AssetImportOutcome> {
        let option = |name: &str| request.options[name].clone();
        assert_eq!(option("resolution-x"), option("resolution-z"));
        assert_eq!(option("sample-format"), "u16-le");
        assert_eq!(option("height-min-metres"), "-10");
        assert_eq!(option("height-max-metres"), "90");
        let path = cooked_path(root, ASSET);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        let bytes = cooked(
            self.mark.load(Ordering::Relaxed),
            option("resolution-x").parse().unwrap(),
            option("sample-metres").parse().unwrap(),
        );
        std::fs::write(path, bytes).unwrap();
        Ok(AssetImportOutcome {
            id: ASSET.into(),
            source: request.source.clone(),
            importer: "heightfield".into(),
            ..AssetImportOutcome::default()
        })
    }

    fn extensions(&self) -> Vec<String> {
        vec![".r16".into(), ".raw".into()]
    }

    fn describe(&self) -> String {
        "a test importer".into()
    }
}

struct Desk {
    editor: Editor,
    registry: Registry,
    terrain: String,
    mark: Arc<AtomicU8>,
    root: PathBuf,
}

impl Drop for Desk {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.root);
    }
}

impl Desk {
    fn new(name: &str) -> Self {
        let root = std::env::temp_dir().join(format!("cy-heightmap-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        let mark = Arc::new(AtomicU8::new(7));
        let mut editor =
            Editor::new(Actor::human("designer")).with_project(ProjectService::new(&root));
        editor.imports = AssetImportService::new(&root).with_runner(Arc::new(FakeImporter {
            mark: Arc::clone(&mark),
        }));
        editor.open_document("worlds/terrain.cyworld").unwrap();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let mut desk = Self {
            editor,
            registry,
            terrain: String::new(),
            mark,
            root,
        };
        desk.terrain = desk
            .run("terrain.create", &Arguments::new())
            .unwrap()
            .values["terrain"]
            .as_text()
            .unwrap()
            .to_string();
        desk
    }

    fn run(&mut self, id: &str, arguments: &Arguments) -> Result<Outcome> {
        self.registry
            .invoke(id, &Scope::unrestricted(), &mut self.editor, arguments)
    }

    fn described(&self) -> Arguments {
        Arguments::new()
            .with("terrain", Value::Text(self.terrain.clone()))
            .with("source", Value::Text("terrain/island.r16".into()))
            .with("resolution", Value::Int(257))
            .with("sample-format", Value::Text("u16-le".into()))
            .with("sample-metres", Value::Float(2.0))
            .with("height-min", Value::Float(-10.0))
            .with("height-max", Value::Float(90.0))
    }

    fn import(&mut self) {
        let arguments = self.described();
        self.run("terrain.heightmap.import", &arguments).unwrap();
    }

    fn raise(&mut self) {
        let arguments = Arguments::new()
            .with("terrain", Value::Text(self.terrain.clone()))
            .with("tool", Value::Text("raise".into()))
            .with("points", Value::Text("0.5 0.5".into()));
        self.run("terrain.brush.apply", &arguments).unwrap();
    }

    fn stack(&self) -> TerrainStack {
        let document = self.editor.workspace.active().unwrap();
        TerrainStack::read(
            self.editor.documents.get(document).unwrap(),
            self.editor.edited_terrain().unwrap(),
        )
        .unwrap()
    }

    fn kinds(&self) -> Vec<String> {
        let stack = self.stack();
        stack.modifiers.into_iter().map(|each| each.kind).collect()
    }
}

#[test]
fn an_import_lies_beneath_the_stack_and_sizes_the_terrain_in_one_transaction() {
    let mut desk = Desk::new("beneath");
    desk.raise();
    let before = desk.stack();
    desk.import();
    let stack = desk.stack();
    assert_eq!(desk.kinds(), ["heightmap", "raise"]);
    assert_eq!((stack.size.extent, stack.size.tiles), (512.0, 4));
    assert_eq!(
        stack.heightmap(),
        Some(&HeightmapReference {
            asset: ASSET.into(),
            content: [7; 32]
        })
    );
    // The engine is told the content hash, right after the common fields of the first modifier.
    let request = desk.editor.edited_terrain_request().unwrap().1.unwrap();
    let body = 4 + 16 + 12 + 4 + 16 + 3;
    assert_eq!(request[body - 3], 5);
    assert_eq!(request[body..body + 32], [7; 32]);

    desk.run("edit.undo", &Arguments::new()).unwrap();
    assert_eq!(desk.stack(), before);
    desk.run("edit.redo", &Arguments::new()).unwrap();
    assert_eq!(desk.stack(), stack);
}

/// The file is the engine importer's own output: `integration.editor_backend_terrain` holds the
/// committed copy to it, so the header offsets read here cannot drift from the ones written.
#[test]
fn the_headers_of_a_real_cooked_heightmap_are_read() {
    let bytes = include_bytes!("../../tests/fixtures/terrain-heightmap.cyasset");
    let cooked = CookedHeightmap::read(bytes).unwrap();
    assert_eq!(cooked.edge, 65);
    let stated = [cooked.sample_metres, cooked.height_min, cooked.height_max];
    assert_eq!(
        stated.map(f32::to_bits),
        [2.0_f32, -20.0, 80.0].map(f32::to_bits)
    );
    assert_eq!(cooked.content[..], bytes[16..48]);
    assert!(cooked.content.iter().any(|byte| *byte != 0));
    for short in [0, 20, 79, 100] {
        assert!(CookedHeightmap::read(&bytes[..short]).is_err());
    }
}

#[test]
fn importing_again_replaces_the_grid_and_keeps_the_modifiers() {
    let mut desk = Desk::new("again");
    desk.import();
    desk.raise();
    desk.mark.store(9, Ordering::Relaxed);
    desk.import();
    assert_eq!(desk.kinds(), ["heightmap", "raise"]);
    assert_eq!(desk.stack().heightmap().unwrap().content, [9; 32]);
}

#[test]
fn a_grid_a_terrain_cannot_hold_is_refused_before_the_importer_runs() {
    let mut desk = Desk::new("refused");
    let cases = [
        ("source", Value::Text(String::new()), "source"),
        ("source", Value::Text("a/rock.png".into()), "extension"),
        ("resolution", Value::Int(256), "tiles"),
        ("resolution", Value::Int(1), "tiles"),
        ("resolution", Value::Int(1089), "tiles"),
        ("sample-format", Value::Text("u8".into()), "sample format"),
        ("sample-metres", Value::Float(0.0), "spacing"),
        ("sample-metres", Value::Float(1000.0), "extent"),
        ("height-min", Value::Float(-600.0), "range"),
        ("height-max", Value::Float(-10.0), "range"),
    ];
    for (name, value, says) in cases {
        let arguments = desk.described().with(name, value);
        let refused = desk
            .run("terrain.heightmap.import", &arguments)
            .unwrap_err();
        assert!(refused.to_string().contains(says), "{name}: {refused}");
    }
    let arguments = desk
        .described()
        .with("terrain", Value::Text("1".repeat(32)));
    assert!(desk.run("terrain.heightmap.import", &arguments).is_err());
    assert!(!cooked_path(&desk.root, ASSET).exists());
    assert!(desk.kinds().is_empty());
}

/// The runtime's end of the connection.
struct Runtime {
    requests: std::sync::mpsc::Receiver<(RequestId, String, Vec<u8>)>,
    replies: std::io::PipeWriter,
}

impl Runtime {
    fn attach(editor: &mut Editor) -> Self {
        let (editor_reader, replies) = std::io::pipe().unwrap();
        let (mut reader, editor_writer) = std::io::pipe().unwrap();
        editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
        let (sender, requests) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            while let Ok(Some(frame)) = read_frame(&mut reader) {
                if let Ok(Message::ServiceRequest {
                    request,
                    operation,
                    payload,
                    ..
                }) = Message::decode(&frame)
                    && operation.starts_with("terrain.")
                    && sender.send((request, operation, payload)).is_err()
                {
                    return;
                }
            }
        });
        Self { requests, replies }
    }

    fn next(&self, editor: &mut Editor) -> (RequestId, String, Vec<u8>) {
        for _ in 0..500 {
            editor.pump();
            if let Ok(request) = self
                .requests
                .recv_timeout(std::time::Duration::from_millis(10))
            {
                return request;
            }
        }
        panic!("the editor sent nothing within five seconds");
    }

    /// Nothing more is sent, over several pumps.
    fn is_quiet(&self, editor: &mut Editor) -> bool {
        (0..5).all(|_| {
            editor.pump();
            self.requests
                .recv_timeout(std::time::Duration::from_millis(10))
                .is_err()
        })
    }

    fn answer(&mut self, request: RequestId, kind: ServiceEventKind, payload: Vec<u8>) {
        let event = Message::ServiceEvent {
            request,
            kind,
            schema_version: 1,
            payload,
        };
        write_frame(&mut self.replies, &event.encode()).unwrap();
    }
}

fn holding(content: &[[u8; 32]]) -> Vec<u8> {
    let mut writer = Writer::new();
    writer.u32(1);
    writer.u32(u32::try_from(content.len()).unwrap());
    for byte in content.iter().flatten() {
        writer.u8(*byte);
    }
    writer.finish()
}

#[test]
fn the_engine_is_given_the_grid_once_before_the_stack_that_names_it() {
    let mut desk = Desk::new("supply");
    desk.import();
    let mut runtime = Runtime::attach(&mut desk.editor);
    let (request, operation, payload) = runtime.next(&mut desk.editor);
    assert_eq!(operation, "terrain.heightmap.put");
    assert_eq!(payload[..4], 1_u32.to_le_bytes());
    assert_eq!(payload[4..], cooked(7, 257, 2.0));
    assert!(runtime.is_quiet(&mut desk.editor), "the stack waits for it");
    runtime.answer(request, ServiceEventKind::Completed, holding(&[[7; 32]]));
    let (request, operation, _) = runtime.next(&mut desk.editor);
    assert_eq!(operation, "terrain.evaluate");
    runtime.answer(
        request,
        ServiceEventKind::Completed,
        crate::terrain_engine::tests::reply(3, &[], 0, &[]),
    );
    desk.raise();
    let (_, operation, _) = runtime.next(&mut desk.editor);
    assert_eq!(operation, "terrain.evaluate", "the grid is not sent again");

    // Another connection is another engine, which holds nothing.
    desk.editor.runtime = RuntimeSession::default();
    desk.editor.pump();
    let runtime = Runtime::attach(&mut desk.editor);
    assert_eq!(runtime.next(&mut desk.editor).1, "terrain.heightmap.put");
}

#[test]
fn a_missing_or_changed_cooked_file_is_explained_and_importing_again_recovers() {
    let mut desk = Desk::new("missing");
    desk.import();
    let path = cooked_path(&desk.root, ASSET);
    std::fs::remove_file(&path).unwrap();
    let runtime = Runtime::attach(&mut desk.editor);
    assert!(
        runtime.is_quiet(&mut desk.editor),
        "no stack it cannot stand on"
    );
    let problem = desk.editor.terrain.problem().unwrap().to_string();
    assert!(problem.contains("import the heightmap again"), "{problem}");

    std::fs::write(&path, cooked(8, 257, 2.0)).unwrap();
    assert!(runtime.is_quiet(&mut desk.editor));
    let problem = desk.editor.terrain.problem().unwrap().to_string();
    assert!(problem.contains("has changed"), "{problem}");

    // Undoing the import settles it without the file.
    desk.run("edit.undo", &Arguments::new()).unwrap();
    assert_eq!(runtime.next(&mut desk.editor).1, "terrain.evaluate");
    assert_eq!(desk.editor.terrain.problem(), None);
}

#[test]
fn a_grid_the_engine_refuses_is_not_sent_again_until_its_file_changes() {
    let mut desk = Desk::new("refusal");
    desk.import();
    let mut runtime = Runtime::attach(&mut desk.editor);
    let (request, ..) = runtime.next(&mut desk.editor);
    let mut failure = Writer::new();
    failure.u32(1);
    failure.text("terrain.heightmap.put");
    failure.text("the samples do not match the recorded hash");
    runtime.answer(request, ServiceEventKind::Failed, failure.finish());
    assert!(runtime.is_quiet(&mut desk.editor));
    let problem = desk.editor.terrain.problem().unwrap().to_string();
    assert!(problem.contains("recorded hash"), "{problem}");

    let later = std::time::SystemTime::now() + std::time::Duration::from_mins(1);
    let file = std::fs::File::options()
        .write(true)
        .open(cooked_path(&desk.root, ASSET))
        .unwrap();
    file.set_modified(later).unwrap();
    assert_eq!(runtime.next(&mut desk.editor).1, "terrain.heightmap.put");
}
