// SPDX-License-Identifier: MIT
//! The terrain brush in the 3D view, driven by a pointer over the engine's committed surface.
//!
//! The interaction model and the ray against the ground have suites of their own. What is checked
//! here is the assembly: the toggle command reaches the pointer, a drag lands on the evaluated
//! ground, the engine is shown the stroke while the document is not, and one drag is one undo step.
//! The road and river tools and the foliage brush share the pointer, the ground and the assembly, so they are
//! checked here too.

use cy_editor_commands::{Arguments, Registry, Scope};
use cy_editor_core::Actor;
use cy_editor_core::brush::Stroke;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_documents::selection::Selection;
use cy_editor_interface::SpecialisedEditors;
use cy_editor_interface::panels::{PanelKey, PanelTitles};
use cy_editor_interface::shell::Shell;
use cy_editor_interface::thumbnails::Thumbnails;
use cy_editor_protocol::{Message, ServiceEventKind, Session, read_frame, write_frame};
use cy_editor_services::Editor;
use cy_editor_services::foliage::{FoliageOp, FoliageStack};
use cy_editor_services::river_line::{LAID_ABOVE, RiverLine, RiverPoint};
use cy_editor_services::runtime::RuntimeSession;
use cy_editor_services::scene_river::rivers;
use cy_editor_services::terrain::TerrainStack;
use cy_editor_services::terrain_engine::LiveEdit;
use cy_editor_services::terrain_surface::{Holes, SurfaceHit, TerrainSurface};
use cy_editor_shell::panels::{Inputs, Intent, Panels};
use cy_editor_shell::viewport_link::ViewportLink;
use cy_editor_viewmodels::{
    AssetBrowserViewModel, DiffViewModel, HierarchyViewModel, HistoryViewModel, MergeViewModel,
    SettingsViewModel, SourceControlViewModel, SourceWorkspaceViewModel,
};
use cy_editor_viewport::math::{Quat, Vec3};
use egui_dock::TabViewer;

const GROUND: &str = concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/tests/fixtures/terrain-tools.reply"
);
const WINDOW: egui::Vec2 = egui::vec2(1600.0, 900.0);
/// The middle of the window, and a point a hand's width from it. Both look down at the ground.
const MIDDLE: egui::Pos2 = egui::pos2(800.0, 450.0);
const BESIDE: egui::Pos2 = egui::pos2(960.0, 480.0);

struct Harness {
    editor: Editor,
    registry: Registry,
    scope: Scope,
    shell: Shell,
    specialised: SpecialisedEditors,
    hierarchy: HierarchyViewModel,
    history: HistoryViewModel,
    settings: SettingsViewModel,
    source_control: SourceControlViewModel,
    asset_browser: AssetBrowserViewModel,
    source_workspace: SourceWorkspaceViewModel,
    diff: DiffViewModel,
    merge: MergeViewModel,
    thumbnails: Thumbnails,
    titles: PanelTitles,
    link: ViewportLink,
    inputs: Inputs,
    ctx: egui::Context,
    engine: (std::io::PipeReader, std::io::PipeWriter),
}

impl Harness {
    /// A terrain with one material layer, evaluated by the engine, under a camera 60 m up that
    /// looks down at its middle, with the brush switched on in the viewport.
    fn new() -> Self {
        let mut registry = Registry::new();
        cy_editor_services::builtin::register(&mut registry).expect("the built-in commands");
        let shell = Shell::new(&registry).expect("a shell");
        let (editor_reader, runtime_writer) = std::io::pipe().expect("a pipe");
        let (runtime_reader, editor_writer) = std::io::pipe().expect("a pipe");
        let mut harness = Self {
            editor: Editor::new(Actor::human("designer")),
            registry,
            scope: Scope::unrestricted(),
            shell,
            specialised: SpecialisedEditors::new().expect("specialised editors"),
            hierarchy: HierarchyViewModel::new(),
            history: HistoryViewModel::new(),
            settings: SettingsViewModel::new(),
            source_control: SourceControlViewModel::new(),
            asset_browser: AssetBrowserViewModel::new(),
            source_workspace: SourceWorkspaceViewModel::new(),
            diff: DiffViewModel::new(),
            merge: MergeViewModel::new(),
            thumbnails: Thumbnails::new(16),
            titles: PanelTitles::new(),
            link: ViewportLink::idle(),
            inputs: Inputs::default(),
            ctx: egui::Context::default(),
            engine: (runtime_reader, runtime_writer),
        };
        harness
            .editor
            .open_document("worlds/terrain.cyworld")
            .expect("a world");
        harness.invoke("terrain.create", &Arguments::new());
        let terrain = harness.terrain().to_string();
        harness.invoke(
            "terrain.layer.add",
            &Arguments::new()
                .with("terrain", Value::Text(terrain))
                .with("name", Value::Text("Rock".into()))
                .with("material", Value::Text("materials/rock.cymat".into())),
        );
        harness.editor.runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
        harness.answer();
        let camera = &mut harness.editor.viewports.focused_mut().state.camera;
        camera.position = Vec3::new(64.0, 60.0, 124.0);
        camera.rotation = Quat::from_axis_angle(Vec3::X, -std::f32::consts::FRAC_PI_4);
        harness.invoke("viewport.toggle-terrain-brush", &Arguments::new());
        harness.frame(vec![moved(MIDDLE)]);
        harness.frame(Vec::new());
        harness
    }

    fn invoke(&mut self, id: &str, arguments: &Arguments) {
        self.editor
            .invoke(&self.registry, id, &self.scope, arguments)
            .unwrap_or_else(|problem| panic!("{id}: {problem}"));
    }

    fn terrain(&self) -> NodeId {
        self.editor.edited_terrain().expect("a terrain")
    }

    fn stack(&self) -> TerrainStack {
        let document = self.editor.workspace.active().expect("a world");
        let document = self.editor.documents.get(document).expect("a world");
        TerrainStack::read(document, self.terrain()).expect("a terrain")
    }

    /// The request the editor would send now.
    fn request(&self) -> Vec<u8> {
        self.editor
            .edited_terrain_request()
            .expect("a terrain")
            .1
            .expect("a request")
    }

    /// Answer the evaluation the editor sends next with the committed ground, and return it.
    fn answer(&mut self) -> Vec<u8> {
        self.editor.pump();
        let (request, sent) = loop {
            let frame = read_frame(&mut self.engine.0)
                .expect("a frame")
                .expect("a frame");
            if let Message::ServiceRequest {
                request,
                operation,
                payload,
                ..
            } = Message::decode(&frame).expect("a message")
                && operation == "terrain.evaluate"
            {
                break (request, payload);
            }
        };
        let reply = Message::ServiceEvent {
            request,
            kind: ServiceEventKind::Completed,
            schema_version: 1,
            payload: std::fs::read(GROUND).expect("the engine reply is committed"),
        };
        write_frame(&mut self.engine.1, &reply.encode()).expect("the reply is written");
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while self.editor.terrain.pending() && std::time::Instant::now() < deadline {
            self.editor.pump();
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        assert!(self.editor.terrain.evaluation().is_some(), "it arrives");
        sent
    }

    /// Where a window position meets the ground, by the surface's own suite's rules.
    fn ground(&self, position: egui::Pos2) -> Option<SurfaceHit> {
        let document = self.editor.workspace.active()?;
        let surface = TerrainSurface::new(
            self.editor.documents.get(document)?,
            self.terrain(),
            self.editor.terrain.evaluation()?,
        )?;
        let view = self.editor.viewports.focused().interaction_view();
        // The panel centres the picture in the window, inside the same margin on every side.
        let corner =
            (WINDOW - egui::vec2(points(view.viewport.width), points(view.viewport.height))) * 0.5;
        let pixel = position - corner;
        surface.hit(view.ray_through_pixel(pixel.x, pixel.y), Holes::Open)
    }

    fn frame(&mut self, events: Vec<egui::Event>) -> Vec<Intent> {
        self.focused_frame(events, true)
    }

    fn focused_frame(&mut self, events: Vec<egui::Event>, focused: bool) -> Vec<Intent> {
        let raw = egui::RawInput {
            screen_rect: Some(egui::Rect::from_min_size(egui::Pos2::ZERO, WINDOW)),
            events,
            focused,
            ..Default::default()
        };
        let mut intents = Vec::new();
        let ctx = self.ctx.clone();
        let mut output = ctx.run_ui(raw, |ui| {
            egui::CentralPanel::default().show(ui, |ui| {
                let mut panels = Panels {
                    editor: &mut self.editor,
                    registry: &self.registry,
                    scope: &self.scope,
                    shell: &mut self.shell,
                    specialised: &mut self.specialised,
                    saved_vfx_document_reference: None,
                    saved_vfx_module_reference: None,
                    hierarchy: &mut self.hierarchy,
                    history: &mut self.history,
                    settings: &mut self.settings,
                    source_control: &mut self.source_control,
                    asset_browser: &mut self.asset_browser,
                    source_workspace: &mut self.source_workspace,
                    agent: None,
                    diff: &mut self.diff,
                    merge: &mut self.merge,
                    thumbnails: &mut self.thumbnails,
                    link: &mut self.link,
                    titles: &self.titles,
                    inputs: &mut self.inputs,
                    intents: &mut intents,
                    tab_rects: Vec::new(),
                    panel_rects: Vec::new(),
                };
                let mut key = PanelKey::new("viewport").expect("the viewport panel");
                panels.ui(ui, &mut key);
            });
        });
        output.textures_delta.clear();
        intents
    }

    /// Press, cross and release, and what the panel asked for over the whole gesture.
    fn drag(&mut self, from: egui::Pos2, to: egui::Pos2) -> Vec<Intent> {
        let mut intents = self.frame(vec![moved(from)]);
        for events in [
            vec![button(from, true)],
            vec![moved(to)],
            vec![button(to, false)],
        ] {
            intents.extend(self.frame(events));
        }
        intents
    }

    fn painted(&self) -> FoliageStack {
        let document = self.editor.workspace.active().expect("a world");
        let document = self.editor.documents.get(document).expect("a world");
        FoliageStack::read(document, self.terrain())
    }

    /// The next service request the editor sends, whichever it is.
    fn sent(&mut self) -> (String, Vec<u8>) {
        self.editor.pump();
        loop {
            let frame = read_frame(&mut self.engine.0)
                .expect("a frame")
                .expect("a frame");
            if let Message::ServiceRequest {
                operation, payload, ..
            } = Message::decode(&frame).expect("a message")
            {
                return (operation, payload);
            }
        }
    }

    /// Apply the one `terrain.stroke.commit` among `intents`, as the window does after the frame.
    fn commit(&mut self, intents: Vec<Intent>) -> Arguments {
        self.commit_as("terrain.stroke.commit", intents)
    }

    fn commit_as(&mut self, wanted: &str, intents: Vec<Intent>) -> Arguments {
        let [Intent::Invoke(command, arguments)]: [Intent; 1] =
            intents.try_into().expect("one drag is one command")
        else {
            panic!("a stroke is a command");
        };
        assert_eq!(command, wanted);
        self.invoke(&command, &arguments);
        arguments
    }
}

fn points(pixels: u32) -> f32 {
    f32::from(u16::try_from(pixels).expect("a window's size"))
}

fn moved(position: egui::Pos2) -> egui::Event {
    egui::Event::PointerMoved(position)
}

fn button(position: egui::Pos2, pressed: bool) -> egui::Event {
    egui::Event::PointerButton {
        pos: position,
        button: egui::PointerButton::Primary,
        pressed,
        modifiers: egui::Modifiers::NONE,
    }
}

fn drawn(arguments: &Arguments) -> Stroke {
    match arguments.get("stroke") {
        Some(Value::Bytes(bytes)) => Stroke::decode(bytes).expect("a stroke"),
        other => panic!("expected a stroke, got {other:?}"),
    }
}

#[test]
fn one_drag_on_the_ground_is_one_stroke_where_the_cursor_was_and_one_undo() {
    let mut harness = Harness::new();
    let (before, from, to) = (
        harness.request(),
        harness.ground(MIDDLE).expect("ground under the middle"),
        harness.ground(BESIDE).expect("ground beside it"),
    );
    let intents = harness.drag(MIDDLE, BESIDE);
    assert!(
        harness.stack().modifiers.is_empty(),
        "nothing is recorded early"
    );
    let stroke = drawn(&harness.commit(intents));

    let (first, last) = (stroke.samples[0], stroke.samples[stroke.samples.len() - 1]);
    for (sample, hit) in [(first, from), (last, to)] {
        assert!(
            (sample.x - hit.x).abs() < 0.003 && (sample.y - hit.z).abs() < 0.003,
            "{sample:?} is not where the cursor met the ground, {hit:?}"
        );
    }
    assert!(stroke.samples.len() > 3, "a fast drag leaves a trail");

    assert_eq!(harness.stack().modifiers.len(), 1);
    assert_ne!(harness.request(), before);
    harness.invoke("edit.undo", &Arguments::new());
    assert_eq!(
        harness.request(),
        before,
        "one undo takes the whole drag back"
    );
}

#[test]
fn the_engine_is_shown_the_stroke_while_the_document_is_not() {
    let mut harness = Harness::new();
    let resting = harness.request();
    harness.frame(vec![button(MIDDLE, true)]);
    let live = harness.answer();
    assert_eq!(
        live[0], 4,
        "a live stroke asks only for what it changed, in request format 4"
    );
    assert!(live.len() > resting.len());
    assert!(harness.stack().modifiers.is_empty());
    harness.frame(vec![moved(BESIDE)]);
    assert!(harness.answer().len() > live.len(), "the stroke grows");

    // Escape puts the ground back and records nothing, and the release after it is nobody's.
    let escape = egui::Event::Key {
        key: egui::Key::Escape,
        physical_key: None,
        pressed: true,
        repeat: false,
        modifiers: egui::Modifiers::NONE,
    };
    assert!(harness.frame(vec![escape]).is_empty());
    assert_eq!(harness.request(), resting);
    assert!(harness.frame(vec![button(BESIDE, false)]).is_empty());
}

#[test]
fn every_tool_strokes_and_only_paint_names_a_layer() {
    let mut harness = Harness::new();
    let layer = harness.stack().layers[0].id.to_string();
    for tool in cy_editor_services::terrain::TOOLS {
        harness.inputs.terrain_tool = tool.into();
        let intents = harness.drag(MIDDLE, BESIDE);
        let arguments = harness.commit(intents);
        assert_eq!(arguments.text("tool"), Some(tool));
        assert_eq!(
            arguments.text("layer"),
            (tool == "paint").then_some(layer.as_str())
        );
    }
    assert_eq!(harness.stack().modifiers.len(), 6);
}

#[test]
fn a_press_on_the_sky_strokes_nothing_even_if_it_is_dragged_onto_the_ground() {
    let mut harness = Harness::new();
    let camera = &mut harness.editor.viewports.focused_mut().state.camera;
    camera.position = Vec3::new(64.0, 20.0, 200.0);
    camera.rotation = Quat::from_axis_angle(Vec3::X, -0.1);
    let (sky, ground) = (egui::pos2(800.0, 120.0), egui::pos2(800.0, 560.0));
    harness.frame(vec![moved(sky)]);
    assert!(harness.ground(sky).is_none() && harness.ground(ground).is_some());
    assert!(harness.drag(sky, ground).is_empty());
    // Off the ground and back is still one stroke.
    let mut intents = harness.frame(vec![moved(ground)]);
    for events in [
        vec![button(ground, true)],
        vec![moved(sky)],
        vec![moved(ground + egui::vec2(120.0, 0.0))],
        vec![button(ground, false)],
    ] {
        intents.extend(harness.frame(events));
    }
    harness.commit(intents);
}

#[test]
fn a_stroke_across_a_hole_does_not_break() {
    let mut harness = Harness::new();
    let evaluation = harness.editor.terrain.evaluation().expect("a surface");
    let quads = evaluation.edge - 1;
    let hole = evaluation.holes.iter().position(|cut| *cut != 0);
    let hole = u32::try_from(hole.expect("the fixture has a hole cut in it")).unwrap();
    let across = |quad: u32| (points(quad) + 0.5) / points(quads) * evaluation.extent;
    let (x, z) = (across(hole % quads), across(hole / quads));

    // Straight above it, with the hole in the middle of the picture.
    let camera = &mut harness.editor.viewports.focused_mut().state.camera;
    camera.position = Vec3::new(x, 40.0, z);
    camera.rotation = Quat::from_axis_angle(Vec3::X, -std::f32::consts::FRAC_PI_2);
    let (from, to) = (
        MIDDLE - egui::vec2(300.0, 0.0),
        MIDDLE + egui::vec2(300.0, 0.0),
    );
    harness.frame(vec![moved(from)]);
    assert!(
        harness.ground(MIDDLE).is_none(),
        "the ray goes through the hole"
    );
    let mut intents = harness.frame(vec![button(from, true)]);
    for at in [from, MIDDLE, to] {
        intents.extend(harness.frame(vec![moved(at)]));
    }
    intents.extend(harness.frame(vec![button(to, false)]));
    let stroke = drawn(&harness.commit(intents));
    for pair in stroke.samples.windows(2) {
        let gap = (pair[1].x - pair[0].x).hypot(pair[1].y - pair[0].y) * 128.0;
        assert!(gap < stroke.brush.radius * 0.6, "a gap of {gap} m");
    }
}

#[test]
fn losing_the_window_keeps_what_was_drawn_once() {
    let mut harness = Harness::new();
    harness.frame(vec![button(MIDDLE, true)]);
    harness.frame(vec![moved(BESIDE)]);
    let intents = harness.focused_frame(vec![egui::Event::WindowFocused(false)], false);
    harness.commit(intents);
    assert!(harness.editor.terrain.drawing().is_none());
    assert!(harness.frame(vec![button(BESIDE, false)]).is_empty());
    assert_eq!(harness.stack().modifiers.len(), 1);
}

#[test]
fn a_control_floating_over_the_picture_is_not_ground() {
    let mut harness = Harness::new();
    // The Editor/Game switch in the top-left corner, with ground behind it.
    let control = egui::pos2(45.0, 28.0);
    harness.editor.viewports.focused_mut().state.camera.rotation =
        Quat::from_axis_angle(Vec3::X, -std::f32::consts::FRAC_PI_2);
    harness.editor.viewports.focused_mut().state.camera.position = Vec3::new(64.0, 40.0, 64.0);
    harness.frame(vec![moved(control)]);
    assert!(harness.ground(control).is_some());
    assert!(
        harness
            .drag(control, control + egui::vec2(2.0, 0.0))
            .is_empty()
    );
}

#[test]
fn the_camera_still_turns_and_putting_the_brush_down_stops_it_stroking() {
    let mut harness = Harness::new();
    let camera = |harness: &Harness| harness.editor.viewports.focused().state.camera.position;
    let before = camera(&harness);
    let middle = |position, pressed| egui::Event::PointerButton {
        pos: position,
        button: egui::PointerButton::Middle,
        pressed,
        modifiers: egui::Modifiers::NONE,
    };
    harness.frame(vec![middle(MIDDLE, true)]);
    harness.frame(vec![moved(BESIDE)]);
    harness.frame(vec![middle(BESIDE, false)]);
    assert_ne!(camera(&harness), before);
    assert!(harness.stack().modifiers.is_empty());

    harness.invoke("viewport.toggle-terrain-brush", &Arguments::new());
    assert!(harness.drag(MIDDLE, BESIDE).is_empty());
    assert!(harness.stack().modifiers.is_empty());
}

/// A third place on the ground, to the other side of the middle.
const ASIDE: egui::Pos2 = egui::pos2(620.0, 560.0);

fn key(key: egui::Key) -> egui::Event {
    egui::Event::Key {
        key,
        physical_key: None,
        pressed: true,
        repeat: false,
        modifiers: egui::Modifiers::NONE,
    }
}

impl Harness {
    fn with_the_road_tool() -> Self {
        let mut harness = Self::new();
        harness.inputs.terrain_road.active = true;
        harness
    }

    /// Run the one command a gesture gave, let the tool see the result, and return its name.
    fn apply(&mut self, intents: Vec<Intent>) -> String {
        let [Intent::Invoke(command, arguments)]: [Intent; 1] =
            intents.try_into().expect("one gesture is one command")
        else {
            panic!("a road is edited by commands");
        };
        self.invoke(&command, &arguments);
        self.frame(Vec::new());
        command
    }

    fn click(&mut self, at: egui::Pos2) -> Vec<Intent> {
        self.drag(at, at)
    }

    /// The points of the `at`th modifier, which is a road.
    fn road(&self, at: usize) -> Vec<(f32, f32)> {
        self.stack().modifiers[at].road_points().expect("a road")
    }

    /// Two clicks, which make a road from the middle to beside it.
    fn first_road(&mut self) {
        assert!(self.click(MIDDLE).is_empty(), "one point is no road");
        let made = self.click(BESIDE);
        assert_eq!(self.apply(made), "terrain.road.add");
    }

    fn assert_at(&self, point: (f32, f32), place: egui::Pos2) {
        let hit = self.ground(place).expect("ground");
        assert!(
            (point.0 - hit.x).abs() < 0.003 && (point.1 - hit.z).abs() < 0.003,
            "{point:?} is not where the pointer was, {hit:?}"
        );
    }

    fn undo_gives_back(&mut self, before: &[u8]) {
        self.invoke("edit.undo", &Arguments::new());
        assert_eq!(self.request(), before, "one gesture is one undo");
        self.invoke("edit.redo", &Arguments::new());
        self.frame(Vec::new());
    }
}

#[test]
fn a_road_is_placed_and_carried_on_by_clicks() {
    let mut harness = Harness::with_the_road_tool();
    let empty = harness.request();
    harness.first_road();
    harness.undo_gives_back(&empty);
    let road = harness.road(0);
    assert_eq!(road.len(), 2);
    harness.assert_at(road[0], MIDDLE);
    harness.assert_at(road[1], BESIDE);
    assert!(harness.stack().modifiers[0].numbers.falloff.is_some());

    let before = harness.request();
    let next = harness.click(egui::pos2(1100.0, 400.0));
    assert_eq!(harness.apply(next), "terrain.modifier.set");
    assert_eq!(harness.stack().modifiers.len(), 1, "the same road");
    harness.assert_at(harness.road(0)[2], egui::pos2(1100.0, 400.0));
    harness.undo_gives_back(&before);

    // From its first point, it is carried on from that end.
    assert!(harness.click(MIDDLE).is_empty(), "choosing is not an edit");
    let next = harness.click(ASIDE);
    harness.apply(next);
    harness.assert_at(harness.road(0)[0], ASIDE);
    assert_eq!(harness.road(0).len(), 4);
}

#[test]
fn dragging_a_point_shows_the_engine_the_road_and_records_it_once() {
    let mut harness = Harness::with_the_road_tool();
    harness.first_road();
    let (resting, before) = (harness.request(), harness.road(0));
    harness.frame(vec![moved(BESIDE)]);
    harness.frame(vec![button(BESIDE, true)]);
    assert!(
        harness.editor.terrain.drawing().is_none(),
        "nothing moved yet"
    );
    assert!(harness.frame(vec![moved(ASIDE)]).is_empty());
    let Some(LiveEdit::Road(live)) = harness.editor.terrain.drawing() else {
        panic!("the engine is shown the road");
    };
    assert_eq!((live.points.len(), live.points[0]), (2, before[0]));
    assert_ne!(live.points[1], before[1]);
    assert_eq!(harness.road(0), before, "the document waits");

    let done = harness.frame(vec![button(ASIDE, false)]);
    assert!(harness.editor.terrain.drawing().is_none());
    harness.apply(done);
    harness.assert_at(harness.road(0)[1], ASIDE);
    assert_eq!(harness.road(0)[0], before[0]);
    harness.undo_gives_back(&resting);

    // Escape puts it back where it was, and the release after it records nothing.
    let resting = harness.request();
    harness.frame(vec![button(ASIDE, true)]);
    harness.frame(vec![moved(BESIDE)]);
    assert_ne!(harness.request(), resting);
    assert!(harness.frame(vec![key(egui::Key::Escape)]).is_empty());
    assert_eq!(harness.request(), resting);
    assert!(harness.frame(vec![button(BESIDE, false)]).is_empty());
}

#[test]
fn a_point_is_put_in_the_line_and_taken_out_again() {
    let mut harness = Harness::with_the_road_tool();
    harness.first_road();
    let (resting, ends) = (harness.request(), harness.road(0));
    let between = MIDDLE + (BESIDE - MIDDLE) * 0.5;
    let put = harness.drag(between, ASIDE);
    harness.apply(put);
    let road = harness.road(0);
    assert_eq!((road.len(), road[0], road[2]), (3, ends[0], ends[1]));
    harness.assert_at(road[1], ASIDE);
    harness.undo_gives_back(&resting);
    // Undo and redo leave the choice of a point to the next press.
    assert!(harness.click(ASIDE).is_empty());
    let with_it = harness.request();
    let taken = harness.frame(vec![key(egui::Key::Delete)]);
    harness.apply(taken);
    assert_eq!(harness.road(0), ends);
    harness.undo_gives_back(&with_it);
    // Two points are kept, and the author is told why.
    harness.click(MIDDLE);
    assert!(harness.frame(vec![key(egui::Key::Delete)]).is_empty());
    assert!(harness.inputs.terrain_problem.is_some());
    assert_eq!(harness.road(0), ends);
}

#[test]
fn letting_go_of_a_road_begins_another_and_a_click_on_one_takes_it_up_again() {
    let mut harness = Harness::with_the_road_tool();
    harness.first_road();
    let first = harness.stack().modifiers[0].id;
    assert_eq!(harness.inputs.terrain_author.shown(), Some(first));
    harness.frame(vec![key(egui::Key::Escape)]);
    assert_eq!(harness.inputs.terrain_author.shown(), None);
    let (from, to) = (egui::pos2(500.0, 300.0), egui::pos2(560.0, 700.0));
    assert!(harness.click(from).is_empty());
    let made = harness.click(to);
    assert_eq!(harness.apply(made), "terrain.road.add");
    let second = harness.stack().modifiers[1].id;
    assert_eq!(harness.inputs.terrain_author.shown(), Some(second));
    // The first road's line only chooses it: nobody means to bend a road they were not editing.
    let line = MIDDLE + (BESIDE - MIDDLE) * 0.5;
    assert!(harness.drag(line, ASIDE).is_empty());
    assert_eq!(harness.inputs.terrain_author.shown(), Some(first));
    assert_eq!(harness.road(0).len(), 2);
}

#[test]
fn a_road_taken_away_while_it_is_dragged_ends_the_drag() {
    let mut harness = Harness::with_the_road_tool();
    let empty = harness.request();
    harness.first_road();
    harness.frame(vec![button(BESIDE, true)]);
    harness.frame(vec![moved(ASIDE)]);
    harness.invoke("edit.undo", &Arguments::new());
    harness.frame(Vec::new());
    assert!(harness.editor.terrain.drawing().is_none());
    assert_eq!(harness.request(), empty);
    assert!(harness.frame(vec![button(ASIDE, false)]).is_empty());
}

#[test]
fn a_drag_with_the_foliage_brush_paints_plants_and_leaves_the_ground_alone() {
    let mut harness = Harness::new();
    let ground = harness.request();
    let foliage = &mut harness.inputs.terrain_foliage;
    foliage.active = true;
    foliage.plant = "shrub".into();
    foliage.density = 0.75;
    foliage.slope = Some([0.0, 30.0]);
    let from = harness.ground(MIDDLE).expect("ground under the middle");
    let intents = harness.drag(MIDDLE, BESIDE);
    assert!(
        harness.painted().strokes.is_empty(),
        "nothing is recorded early"
    );
    let stroke = drawn(&harness.commit_as("foliage.stroke.commit", intents));
    assert!((stroke.samples[0].x - from.x).abs() < 0.003);
    assert!((stroke.samples[0].y - from.z).abs() < 0.003);
    assert!((stroke.brush.strength - 0.75).abs() < 1e-6, "the density");

    let painted = harness.painted();
    assert_eq!(painted.strokes.len(), 1, "one drag is one stroke");
    let tool = &painted.strokes[0].tool;
    assert_eq!((tool.op, tool.plant.as_str()), (FoliageOp::Paint, "shrub"));
    assert!((tool.limits.slope[1] - 30.0).abs() < 1e-6);
    assert_eq!(
        harness.request(),
        ground,
        "the ground's own stack is as it was"
    );
    harness.invoke("edit.undo", &Arguments::new());
    assert!(
        harness.painted().strokes.is_empty(),
        "one undo takes it back"
    );
}

#[test]
fn the_engine_is_shown_plants_while_they_are_painted_and_not_when_it_is_cancelled() {
    let mut harness = Harness::new();
    harness.inputs.terrain_foliage.active = true;
    harness.frame(vec![button(MIDDLE, true)]);
    let live = harness
        .editor
        .foliage
        .drawing()
        .expect("a stroke in progress");
    assert_eq!(live.tool.plant, "fir");
    assert!(
        harness.editor.terrain.drawing().is_none(),
        "the ground is not sculpted"
    );
    let (operation, _) = harness.sent();
    assert_eq!(
        operation, "foliage.evaluate",
        "it is sent before the release"
    );

    let intents = harness.frame(vec![egui::Event::Key {
        key: egui::Key::Escape,
        physical_key: None,
        pressed: true,
        repeat: false,
        modifiers: egui::Modifiers::NONE,
    }]);
    assert!(intents.is_empty(), "a cancelled stroke records nothing");
    assert!(harness.editor.foliage.drawing().is_none());
    assert!(harness.painted().strokes.is_empty());
}

impl Harness {
    fn with_the_river_tool() -> Self {
        let mut harness = Self::new();
        harness.inputs.terrain_river.active = true;
        harness
    }

    fn rivers(&self) -> Vec<Vec<RiverPoint>> {
        let document = self.editor.workspace.active().expect("a world");
        let document = self.editor.documents.get(document).expect("a world");
        rivers(document)
            .iter()
            .map(|river| river.line.points().to_vec())
            .collect()
    }

    /// Two clicks, which make a river from the middle to beside it.
    fn first_river(&mut self) {
        assert!(self.click(MIDDLE).is_empty(), "one point is no river");
        let made = self.click(BESIDE);
        assert_eq!(self.apply(made), "scene.create-river");
    }

    /// The river's point is where the pointer met the ground, and so high above it.
    fn assert_laid(&self, point: RiverPoint, place: egui::Pos2, above: f32) {
        let hit = self.ground(place).expect("ground").point;
        let off = [
            point.at[0] - hit.x,
            point.at[1] - hit.y - above,
            point.at[2] - hit.z,
        ];
        assert!(
            off.iter().all(|metres| metres.abs() < 0.3),
            "{off:?} from where the pointer was"
        );
    }

    fn undo_takes_back(&mut self, before: &[Vec<RiverPoint>]) {
        let after = self.rivers();
        assert_ne!(after, before);
        self.invoke("edit.undo", &Arguments::new());
        assert_eq!(self.rivers(), before, "one gesture is one undo");
        self.invoke("edit.redo", &Arguments::new());
        assert_eq!(self.rivers(), after);
        self.frame(Vec::new());
    }

    /// Where a point of a river is drawn, in the window.
    fn drawn_at(&self, point: RiverPoint) -> egui::Pos2 {
        let view = self.editor.viewports.focused().interaction_view();
        let corner =
            (WINDOW - egui::vec2(points(view.viewport.width), points(view.viewport.height))) * 0.5;
        let [x, y, z] = point.at;
        let (x, y) = view.pixel_of(Vec3::new(x, y, z)).expect("in view");
        egui::pos2(x, y) + corner
    }
}

#[test]
fn a_river_is_drawn_on_the_ground_and_carried_on_by_clicks() {
    let mut harness = Harness::with_the_river_tool();
    harness.first_river();
    harness.undo_takes_back(&[]);
    let first = harness.rivers().remove(0);
    assert_eq!(first.len(), 2);
    harness.assert_laid(first[0], MIDDLE, LAID_ABOVE);
    harness.assert_laid(first[1], BESIDE, LAID_ABOVE);
    assert!(
        harness.stack().modifiers.is_empty(),
        "it is no part of the terrain"
    );

    let before = harness.rivers();
    let further = egui::pos2(1100.0, 400.0);
    let next = harness.click(further);
    assert_eq!(harness.apply(next), "scene.set-field");
    let on = harness.rivers();
    assert_eq!((on.len(), on[0].len()), (1, 3), "the same river");
    harness.assert_laid(on[0][2], further, LAID_ABOVE);
    harness.undo_takes_back(&before);

    // From its head, it is carried on from that end.
    let head = harness.drawn_at(on[0][0]);
    assert!(harness.click(head).is_empty(), "choosing is not an edit");
    let next = harness.click(ASIDE);
    harness.apply(next);
    assert_eq!(harness.rivers()[0][1..], on[0][..]);
}

#[test]
fn a_dragged_point_keeps_its_height_above_the_ground_and_its_numbers() {
    let mut harness = Harness::with_the_river_tool();
    harness.first_river();
    // As if it stood two metres deep on ground that nobody carved.
    let mut points = harness.rivers().remove(0);
    points[1].at[1] += 2.0 - LAID_ABOVE;
    points[1].width = 11.0;
    let river = harness
        .editor
        .selection
        .get()
        .nodes()
        .next()
        .expect("it is selected");
    harness.invoke(
        "scene.set-field",
        &Arguments::new()
            .with("entity", Value::Text(river.to_string()))
            .with("component", Value::Text("River".into()))
            .with("field", Value::Text("points".into()))
            .with("value", Value::Text(RiverLine::new(points.clone()).text())),
    );
    harness.frame(Vec::new());

    let before = harness.rivers();
    let at = harness.drawn_at(points[1]);
    harness.frame(vec![moved(at)]);
    harness.frame(vec![button(at, true)]);
    assert!(harness.frame(vec![moved(ASIDE)]).is_empty());
    assert_eq!(harness.rivers(), before, "the document waits");
    let done = harness.frame(vec![button(ASIDE, false)]);
    harness.apply(done);
    let after = harness.rivers().remove(0);
    harness.assert_laid(after[1], ASIDE, 2.0);
    assert_eq!((after[1].width, after[0]), (11.0, before[0][0]));
    harness.undo_takes_back(&before);

    // Escape puts it back, and the release after it records nothing.
    let before = harness.rivers();
    let at = harness.drawn_at(after[1]);
    harness.frame(vec![moved(at)]);
    harness.frame(vec![button(at, true)]);
    harness.frame(vec![moved(BESIDE)]);
    assert!(harness.frame(vec![key(egui::Key::Escape)]).is_empty());
    assert!(harness.frame(vec![button(BESIDE, false)]).is_empty());
    assert_eq!(harness.rivers(), before);
}

#[test]
fn a_river_gets_and_loses_points_and_keeps_two() {
    let mut harness = Harness::with_the_river_tool();
    harness.first_river();
    let ends = harness.rivers();
    let (from, to) = (harness.drawn_at(ends[0][0]), harness.drawn_at(ends[0][1]));
    let put = harness.drag(from + (to - from) * 0.5, ASIDE);
    harness.apply(put);
    let with_it = harness.rivers();
    assert_eq!(with_it[0].len(), 3);
    harness.assert_laid(with_it[0][1], ASIDE, LAID_ABOVE);
    harness.undo_takes_back(&ends);
    let at = harness.drawn_at(with_it[0][1]);
    assert!(harness.click(at).is_empty());
    let taken = harness.frame(vec![key(egui::Key::Delete)]);
    harness.apply(taken);
    assert_eq!(harness.rivers(), ends);

    harness.click(from);
    assert!(harness.frame(vec![key(egui::Key::Delete)]).is_empty());
    assert!(harness.inputs.terrain_problem.is_some());
    assert_eq!(harness.rivers(), ends);
}

#[test]
fn letting_go_of_a_river_begins_another_and_a_click_or_the_selection_takes_one_up() {
    let mut harness = Harness::with_the_river_tool();
    harness.first_river();
    let first = harness.inputs.terrain_river.edited().expect("it is edited");
    let ends = harness.rivers().remove(0);
    harness.frame(vec![key(egui::Key::Escape)]);
    assert_eq!(harness.inputs.terrain_river.edited(), None);
    assert!(harness.click(egui::pos2(500.0, 300.0)).is_empty());
    let made = harness.click(egui::pos2(560.0, 700.0));
    assert_eq!(harness.apply(made), "scene.create-river");
    let second = harness.inputs.terrain_river.edited().expect("it is edited");
    assert_ne!(first, second);
    // The first one's line only chooses it.
    let (from, to) = (harness.drawn_at(ends[0]), harness.drawn_at(ends[1]));
    assert!(harness.drag(from + (to - from) * 0.5, ASIDE).is_empty());
    assert_eq!(harness.inputs.terrain_river.edited(), Some(first));
    for river in [first, second] {
        let mut selection = Selection::new();
        selection.add_node(river);
        harness.editor.selection.set(selection);
        harness.frame(Vec::new());
        assert_eq!(harness.inputs.terrain_river.edited(), Some(river));
    }
}

#[test]
fn a_river_taken_away_while_it_is_dragged_ends_the_drag() {
    let mut harness = Harness::with_the_river_tool();
    harness.first_river();
    let at = harness.drawn_at(harness.rivers()[0][1]);
    harness.frame(vec![moved(at)]);
    harness.frame(vec![button(at, true)]);
    harness.frame(vec![moved(ASIDE)]);
    harness.invoke("edit.undo", &Arguments::new());
    harness.frame(Vec::new());
    assert!(harness.frame(vec![button(ASIDE, false)]).is_empty());
    assert!(harness.rivers().is_empty());
}
