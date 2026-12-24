// SPDX-License-Identifier: MIT
use cy_editor_commands::Scope;
use cy_editor_core::Actor;
use cy_editor_core::codec::Reader;

use super::*;
use crate::Editor;
use crate::terrain::{TerrainSize, TerrainStack};

struct Desk {
    editor: Editor,
    registry: Registry,
    terrain: String,
}

impl Desk {
    fn new() -> Self {
        let mut editor = Editor::new(Actor::human("designer"));
        editor.open_document("worlds/terrain.cyworld").unwrap();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let mut desk = Self {
            editor,
            registry,
            terrain: String::new(),
        };
        desk.terrain = text(&desk.run("terrain.create", Arguments::new()), "terrain");
        desk
    }

    fn attempt(&mut self, id: &str, arguments: &Arguments) -> Result<Outcome> {
        self.registry
            .invoke(id, &Scope::unrestricted(), &mut self.editor, arguments)
    }

    #[expect(clippy::needless_pass_by_value, reason = "calls read as invocations")]
    fn run(&mut self, id: &str, arguments: Arguments) -> Outcome {
        self.attempt(id, &arguments)
            .unwrap_or_else(|problem| panic!("{id}: {problem}"))
    }

    fn on_terrain(&self) -> Arguments {
        Arguments::new().with("terrain", Value::Text(self.terrain.clone()))
    }

    fn set(&mut self, modifier: &str, parameter: &str, value: &str) -> Result<Outcome> {
        self.attempt(
            "terrain.modifier.set",
            &Arguments::new()
                .with("modifier", Value::Text(modifier.into()))
                .with("parameter", Value::Text(parameter.into()))
                .with("value", Value::Text(value.into())),
        )
    }

    fn stack(&self) -> TerrainStack {
        let document = self.editor.workspace.active().unwrap();
        TerrainStack::read(
            self.editor.documents.get(document).unwrap(),
            self.editor.edited_terrain().unwrap(),
        )
        .unwrap()
    }

    fn request(&self) -> Vec<u8> {
        self.editor.edited_terrain_request().unwrap().1.unwrap()
    }

    fn history(&self) -> usize {
        let document = self.editor.workspace.active().unwrap();
        let document = self.editor.documents.get(document).unwrap();
        document.history().entries().len()
    }
}

fn text(outcome: &Outcome, name: &str) -> String {
    outcome.values[name].as_text().unwrap().to_string()
}

/// Arguments that add one of `generator` with a value other than the default for every parameter.
fn arguments_for(desk: &Desk, generator: &Generator) -> Arguments {
    let mut arguments = desk.on_terrain();
    for parameter in generator.parameters {
        arguments = arguments.with(
            parameter.name,
            whole_or_float(
                parameter.slot,
                f64::midpoint(parameter.default, parameter.max).floor(),
            ),
        );
    }
    match generator.placement {
        Placement::Everywhere => arguments,
        Placement::Centre => arguments.with("at", Value::Text("0.25 0.75".into())),
        Placement::Path => arguments.with("points", Value::Text("0.1 0.2; 0.9 0.8".into())),
    }
}

#[test]
fn each_generator_is_one_transaction_and_undo_restores_the_engine_request_exactly() {
    for generator in &GENERATORS {
        let mut desk = Desk::new();
        let (before, entries) = (desk.request(), desk.history());
        let arguments = arguments_for(&desk, generator);
        desk.run(generator.command, arguments);
        assert_eq!(desk.history(), entries + 1, "{}", generator.kind);
        let added = desk.request();
        assert_ne!(added, before, "{} changes the stack", generator.kind);
        desk.run("edit.undo", Arguments::new());
        assert_eq!(
            desk.request(),
            before,
            "undo of {} is exact",
            generator.kind
        );
        desk.run("edit.redo", Arguments::new());
        assert_eq!(desk.request(), added, "redo of {} is exact", generator.kind);
    }
}

fn bits(values: &[f32]) -> Vec<u8> {
    values
        .iter()
        .flat_map(|value| value.to_le_bytes())
        .collect()
}

/// The bytes after the header, count, identity, kind, enabled and layer of a stack of one.
fn only_body(request: &[u8], kind: u8) -> Vec<u8> {
    let mut reader = Reader::new(request);
    assert_eq!(reader.u32().unwrap(), 2, "request format");
    let _terrain = reader.u128().unwrap();
    for _ in 0..3 {
        reader.u32().unwrap();
    }
    assert_eq!(reader.u32().unwrap(), 1, "one modifier");
    let _id = reader.u128().unwrap();
    assert_eq!(reader.u8().unwrap(), kind);
    assert_eq!(reader.u8().unwrap(), 1, "enabled");
    request[request.len() - reader.remaining() + 1..].to_vec()
}

#[test]
fn the_wire_records_are_the_ones_the_engine_reads() {
    // Offsets and kinds are stated in src/editor_backend/include/cy/editor/terrain_service.h.
    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("amplitude", Value::Float(3.0))
        .with("period", Value::Float(20.0))
        .with("octaves", Value::Int(5))
        .with("seed", Value::Int(77));
    desk.run("terrain.noise.add", arguments);
    let mut noise = 77_u64.to_le_bytes().to_vec();
    noise.extend(bits(&[3.0, 20.0]));
    noise.extend(5_u32.to_le_bytes());
    assert_eq!(only_body(&desk.request(), 1), noise);

    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("strength", Value::Float(0.25))
        .with("passes", Value::Int(9));
    desk.run("terrain.erosion.add", arguments);
    let mut erosion = bits(&[0.25]);
    erosion.extend(9_u32.to_le_bytes());
    assert_eq!(only_body(&desk.request(), 2), erosion);

    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("at", Value::Text("0.25 0.75".into()))
        .with("radius", Value::Float(6.0))
        .with("amplitude", Value::Float(2.5));
    desk.run("terrain.crater.add", arguments);
    assert_eq!(only_body(&desk.request(), 3), bits(&[0.25, 0.75, 6.0, 2.5]));
    assert_eq!(desk.stack().modifiers[0].name, "Mound");

    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("points", Value::Text("0 0.5; 1 0.5".into()))
        .with("width", Value::Float(5.0))
        .with("falloff", Value::Float(2.5))
        .with("height", Value::Text("-3.5".into()));
    desk.run("terrain.road.add", arguments);
    let mut road = bits(&[5.0, 2.5]);
    road.push(1);
    road.extend(bits(&[-3.5]));
    road.extend(2_u32.to_le_bytes());
    road.extend(bits(&[0.0, 0.5, 1.0, 0.5]));
    assert_eq!(only_body(&desk.request(), 6), road);
}

/// A road as an editor without a falloff recorded it: the component has no such field.
fn road_recorded_without_a_falloff(desk: &mut Desk) -> NodeId {
    let id = desk.editor.workspace.active().unwrap();
    let terrain = desk.editor.edited_terrain().unwrap();
    let document = desk.editor.documents.get_mut(id).unwrap();
    let bindings = Bindings::declare(document.schema_mut());
    let component = bindings.modifier.component;
    let mut old = |name, kind| field(document.schema_mut(), component, name, kind, "");
    let extra = vec![
        (old("size", ValueKind::Float), Value::Float(5.0)),
        (old("has_height", ValueKind::Bool), Value::Bool(false)),
        (old("height", ValueKind::Float), Value::Float(0.0)),
    ];
    let points = [(0.0, 0.5), (1.0, 0.5)].map(|(x, z)| Sample::new(x, z, 1.0).unwrap());
    document
        .with_transaction("old road", Actor::system("test"), |document| {
            let new = NewModifier {
                kind: "road",
                name: "Road".into(),
                layer: None,
                brush: Brush::default(),
                stroke: encode_positions(points.to_vec()),
                extra,
            };
            add_modifier(document, bindings, terrain, 0, new)
        })
        .unwrap()
}

#[test]
fn a_road_recorded_without_a_falloff_keeps_its_ground_until_it_is_given_one() {
    let mut desk = Desk::new();
    let road = road_recorded_without_a_falloff(&mut desk).to_string();
    let mut sent = bits(&[5.0]);
    sent.push(0);
    sent.extend(bits(&[0.0]));
    sent.extend(2_u32.to_le_bytes());
    sent.extend(bits(&[0.0, 0.5, 1.0, 0.5]));
    assert_eq!(only_body(&desk.request(), 4), sent);
    // Other edits, one of which declares every field, leave it the road it was.
    desk.set(&road, "width", "7").unwrap();
    sent[..4].copy_from_slice(&7.0_f32.to_le_bytes());
    assert_eq!(only_body(&desk.request(), 4), sent);
    assert_eq!(desk.stack().modifiers[0].numbers.falloff, None);
    desk.set(&road, "falloff", "3").unwrap();
    let body = only_body(&desk.request(), 6);
    assert_eq!(body[..8], bits(&[7.0, 3.0]));
    desk.run("edit.undo", Arguments::new());
    assert_eq!(only_body(&desk.request(), 4), sent);
}

#[test]
fn a_road_being_moved_is_sent_where_it_stands_and_the_document_is_not_changed() {
    use crate::terrain_engine::{LiveEdit, LiveRoad};

    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("points", Value::Text("0 0.5; 1 0.5".into()));
    let road = text(&desk.run("terrain.road.add", arguments), "modifier");
    let arguments = desk.on_terrain().with("at", Value::Text("0.5 0.5".into()));
    desk.run("terrain.crater.add", arguments);
    let (resting, entries) = (desk.request(), desk.history());

    let points = vec![(0.0, 0.5), (0.25, 0.75), (1.0, 0.5)];
    let edit = LiveEdit::Road(LiveRoad {
        terrain: desk.editor.edited_terrain().unwrap(),
        modifier: desk.stack().modifiers[0].id,
        points: points.clone(),
    });
    desk.editor.terrain.draw(Some(edit));
    let moving = desk.request();
    assert_eq!(
        moving.len(),
        resting.len() + 8,
        "one more point and no more"
    );
    assert_eq!(moving[..4], 3_u32.to_le_bytes(), "a format with live edits");
    // Header, then the road's identity and kind, then its state; the crater after it is as it was.
    assert_eq!((moving[36 + 16], moving[36 + 17]), (6, 2));
    let crater = 19 + 16;
    assert_eq!(
        moving[moving.len() - crater..],
        resting[resting.len() - crater..]
    );
    assert_eq!(desk.history(), entries);

    // Recorded, it is the same stack without the state.
    desk.editor.terrain.draw(None);
    assert_eq!(desk.request(), resting);
    let line = crate::terrain_road::RoadLine::new(points);
    desk.set(&road, "points", &line.text()).unwrap();
    let mut recorded = desk.request();
    recorded[0] = 3;
    recorded[36 + 17] = 2;
    assert_eq!(recorded, moving);
}

#[test]
fn every_parameter_is_edited_in_place_as_one_undoable_transaction() {
    for generator in &GENERATORS {
        let mut desk = Desk::new();
        let arguments = arguments_for(&desk, generator);
        let modifier = text(&desk.run(generator.command, arguments), "modifier");
        let mut names: Vec<(&str, String)> = generator
            .parameters
            .iter()
            .map(|parameter| (parameter.name, parameter.max.to_string()))
            .collect();
        match generator.placement {
            Placement::Everywhere => {}
            Placement::Centre => names.push(("at", "0.5 0.5".into())),
            Placement::Path => {
                names.push(("points", "0.5 0.1; 0.5 0.9".into()));
                names.push(("height", "12".into()));
                let arguments = desk
                    .on_terrain()
                    .with("name", Value::Text("Gravel".into()))
                    .with("material", Value::Text("materials/gravel.cymat".into()));
                let layer = text(&desk.run("terrain.layer.add", arguments), "layer");
                names.push(("layer", layer));
            }
        }
        for (name, value) in names {
            let (before, entries) = (desk.request(), desk.history());
            desk.set(&modifier, name, &value)
                .unwrap_or_else(|problem| panic!("{} {name}: {problem}", generator.kind));
            assert_eq!(desk.history(), entries + 1);
            assert_ne!(desk.request(), before, "{} {name}", generator.kind);
            desk.run("edit.undo", Arguments::new());
            assert_eq!(desk.request(), before, "undo of {} {name}", generator.kind);
            desk.run("edit.redo", Arguments::new());
        }
    }
}

#[test]
fn a_value_the_engine_would_refuse_is_refused_before_anything_is_recorded() {
    for generator in &GENERATORS {
        let mut desk = Desk::new();
        let arguments = arguments_for(&desk, generator);
        let modifier = text(&desk.run(generator.command, arguments.clone()), "modifier");
        let entries = desk.history();
        for parameter in generator.parameters {
            for outside in [parameter.min - 1.0, parameter.max * 1.01 + 1.0] {
                let bad = arguments
                    .clone()
                    .with(parameter.name, whole_or_float(parameter.slot, outside));
                let refused = desk.attempt(generator.command, &bad).unwrap_err();
                assert!(refused.to_string().contains(parameter.name), "{refused}");
                assert!(
                    desk.set(&modifier, parameter.name, &outside.to_string())
                        .is_err()
                );
            }
        }
        assert!(desk.set(&modifier, "colour", "1").is_err());
        assert!(
            desk.set(&modifier, generator.parameters[0].name, "tall")
                .is_err()
        );
        assert_eq!(desk.history(), entries, "nothing refused was recorded");
    }
    let mut desk = Desk::new();
    for (command, name, value) in [
        ("terrain.crater.add", "at", "0.1 0.1; 0.2 0.2"),
        ("terrain.crater.add", "at", "1.5 0.1"),
        ("terrain.road.add", "points", "0.5 0.5"),
        ("terrain.road.add", "points", "0.5 0.5; 0.5 0.5"),
    ] {
        let arguments = desk.on_terrain().with(name, Value::Text(value.into()));
        assert!(desk.attempt(command, &arguments).is_err(), "{value}");
    }
    let tall = desk
        .on_terrain()
        .with("points", Value::Text("0 0; 1 1".into()))
        .with("height", Value::Text("1600".into()));
    assert!(desk.attempt("terrain.road.add", &tall).is_err());
}

#[test]
fn an_unchosen_seed_is_picked_once_and_kept() {
    let mut desk = Desk::new();
    let arguments = desk.on_terrain();
    let first = text(
        &desk.run("terrain.noise.add", arguments.clone()),
        "modifier",
    );
    desk.run("terrain.noise.add", arguments);
    let seeds: Vec<i64> = desk
        .stack()
        .modifiers
        .iter()
        .map(|modifier| modifier.numbers.seed)
        .collect();
    assert!(seeds.iter().all(|seed| *seed > 0), "{seeds:?}");
    assert_ne!(seeds[0], seeds[1], "two noises are two sets of hills");
    let arguments = Arguments::new()
        .with("modifier", Value::Text(first.clone()))
        .with("order", Value::Int(1));
    desk.run("terrain.modifier.move", arguments);
    assert_eq!(desk.stack().modifiers[1].numbers.seed, seeds[0]);
    // Zero asks for other hills, and asks again for others still.
    desk.set(&first, "seed", "0").unwrap();
    let again = desk.stack().modifiers[1].numbers.seed;
    desk.set(&first, "seed", "0").unwrap();
    let once_more = desk.stack().modifiers[1].numbers.seed;
    assert!(again != seeds[0] && once_more != again && once_more > 0);
}

#[test]
fn a_stroke_has_no_parameter_to_set() {
    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("tool", Value::Text("raise".into()))
        .with("points", Value::Text("0.5 0.5".into()));
    let stroke = text(&desk.run("terrain.brush.apply", arguments), "modifier");
    let refused = desk.set(&stroke, "amplitude", "3").unwrap_err();
    assert!(refused.to_string().contains("raise"), "{refused}");
}

#[test]
fn a_road_is_surfaced_with_its_own_terrains_layer_only() {
    let mut desk = Desk::new();
    let layer_of = |desk: &mut Desk| {
        let arguments = desk
            .on_terrain()
            .with("name", Value::Text("Gravel".into()))
            .with("material", Value::Text("materials/gravel.cymat".into()));
        text(&desk.run("terrain.layer.add", arguments), "layer")
    };
    let mine = layer_of(&mut desk);
    let first = desk.terrain.clone();
    desk.terrain = text(&desk.run("terrain.create", Arguments::new()), "terrain");
    let other = layer_of(&mut desk);
    desk.terrain.clone_from(&first);
    let road = |desk: &Desk, layer: &str| {
        desk.on_terrain()
            .with("points", Value::Text("0 0; 1 1".into()))
            .with("layer", Value::Text(layer.into()))
    };
    let arguments = road(&desk, &other);
    assert!(desk.attempt("terrain.road.add", &arguments).is_err());
    let arguments = road(&desk, &mine);
    let road = text(&desk.run("terrain.road.add", arguments), "modifier");
    let named = |desk: &Desk| {
        let id = desk.editor.workspace.active().unwrap();
        let document = desk.editor.documents.get(id).unwrap();
        let roots = document.content().roots().to_vec();
        let mut stacks = roots.iter().filter(|root| root.to_string() == first);
        let stack = TerrainStack::read(document, *stacks.next().unwrap()).unwrap();
        stack.modifiers[0].layer.map(|id| id.to_string())
    };
    assert_eq!(named(&desk), Some(mine.clone()));
    assert!(desk.set(&road, "layer", &other).is_err());
    assert_eq!(named(&desk), Some(mine));
    // None is the unpainted ground.
    desk.set(&road, "layer", "").unwrap();
    assert_eq!(named(&desk), None);
}

#[test]
fn a_terrain_is_resized_undoably_and_one_without_a_size_keeps_the_old_default() {
    let mut desk = Desk::new();
    let size_sent = |desk: &Desk| {
        let request = desk.request();
        let mut reader = Reader::new(&request[20..]);
        (reader.u32().unwrap(), reader.f32().unwrap())
    };
    assert_eq!(size_sent(&desk), (2, 128.0));
    let resize = |desk: &Desk, extent: f32, tiles: i64| {
        desk.on_terrain()
            .with("extent", Value::Float(extent))
            .with("tiles", Value::Int(tiles))
    };
    let arguments = resize(&desk, 1024.0, 16);
    desk.run("terrain.resize", arguments);
    assert_eq!(size_sent(&desk), (16, 1024.0));
    desk.run("edit.undo", Arguments::new());
    assert_eq!(size_sent(&desk), (2, 128.0));
    for (extent, tiles) in [
        (0.0, 2),
        (f32::NAN, 2),
        (70000.0, 2),
        (128.0, 0),
        (128.0, 17),
    ] {
        let arguments = resize(&desk, extent, tiles);
        assert!(desk.attempt("terrain.resize", &arguments).is_err());
    }

    let sized = Arguments::new()
        .with("extent", Value::Float(256.0))
        .with("tiles", Value::Int(4));
    desk.run("terrain.create", sized);
    assert_eq!(size_sent(&desk), (4, 256.0));

    // A document written before the size was authored: the component has neither field.
    let mut old = Document::new("worlds/old.cyworld");
    let bindings = Bindings::declare(old.schema_mut());
    let root = old
        .with_transaction("old", Actor::system("test"), |document| {
            let root = document.create_node(None)?;
            document.add_component(
                root,
                bindings.terrain.component,
                vec![(bindings.terrain.source, Value::Text(String::new()))],
            )?;
            Ok(root)
        })
        .unwrap();
    let stack = TerrainStack::read(&old, root).unwrap();
    assert_eq!(
        stack.size,
        TerrainSize {
            extent: 128.0,
            tiles: 2
        }
    );
    let small = TerrainSize::checked(64.0, 1).unwrap();
    let source = Value::Text("terrain/island.r16".into());
    old.with_transaction("source", Actor::system("test"), |document| {
        let terrain = bindings.terrain;
        document.set_field(root, terrain.component, terrain.source, source.clone())
    })
    .unwrap();
    old.with_transaction("size", Actor::system("test"), |document| {
        small.record(document, root)
    })
    .unwrap();
    assert_eq!(TerrainStack::read(&old, root).unwrap().size, small);
    assert_eq!(
        crate::terrain::named_field(&old, root, "TerrainAuthoring", "source"),
        Some(&source),
        "resizing keeps the rest of the component"
    );
    old.undo().unwrap();
    assert_eq!(TerrainStack::read(&old, root).unwrap(), stack);
}

#[test]
fn size_and_generators_survive_world_save_and_reload() {
    let mut desk = Desk::new();
    let arguments = desk
        .on_terrain()
        .with("extent", Value::Float(300.0))
        .with("tiles", Value::Int(3));
    desk.run("terrain.resize", arguments);
    for generator in &GENERATORS {
        let arguments = arguments_for(&desk, generator);
        desk.run(generator.command, arguments);
    }
    let document = desk.editor.workspace.active().unwrap();
    let world = crate::worldfile::write_world(desk.editor.documents.get(document).unwrap());
    let mut reopened = Document::new("worlds/terrain.cyworld");
    crate::worldfile::load(&world, &mut reopened, Actor::system("reload")).unwrap();
    let stack = TerrainStack::read(&reopened, reopened.content().roots()[0]).unwrap();
    let written = desk.stack();
    assert_eq!(stack.size, written.size);
    let numbers = |stack: &TerrainStack| -> Vec<(String, Numbers, Vec<u8>)> {
        stack
            .modifiers
            .iter()
            .map(|modifier| {
                (
                    modifier.kind.clone(),
                    modifier.numbers.clone(),
                    modifier.stroke.clone(),
                )
            })
            .collect()
    };
    assert_eq!(numbers(&stack), numbers(&written));
}
