// SPDX-License-Identifier: MIT
use cy_editor_commands::Scope;
use cy_editor_core::Actor;
use cy_editor_core::brush::Sample;

use super::*;
use crate::Editor;

pub(crate) struct Desk {
    pub(crate) editor: Editor,
    registry: Registry,
    pub(crate) terrain: NodeId,
}

impl Desk {
    /// A world with one terrain.
    pub(crate) fn new() -> Self {
        let mut editor = Editor::new(Actor::human("designer"));
        editor.open_document("worlds/wood.cyworld").unwrap();
        let mut registry = Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let mut desk = Self {
            editor,
            registry,
            terrain: NodeId::from_u128(0),
        };
        desk.invoke("terrain.create", Arguments::new()).unwrap();
        desk.terrain = desk.editor.edited_terrain().unwrap();
        desk
    }

    #[allow(
        clippy::needless_pass_by_value,
        reason = "test calls build their arguments in place"
    )]
    pub(crate) fn invoke(&mut self, id: &str, arguments: Arguments) -> Result<Outcome> {
        self.registry
            .invoke(id, &Scope::unrestricted(), &mut self.editor, &arguments)
    }

    pub(crate) fn apply(&mut self, plant: &str, more: &[(&str, Value)]) -> Result<Outcome> {
        let mut arguments = Arguments::new()
            .with("terrain", Value::Text(self.terrain.to_string()))
            .with("plant", Value::Text(plant.into()))
            .with("points", Value::Text("0.4 0.5; 0.6 0.5".into()));
        for (name, value) in more {
            arguments = arguments.with(*name, value.clone());
        }
        self.invoke("foliage.brush.apply", arguments)
    }

    pub(crate) fn document(&self) -> &Document {
        let id = self.editor.workspace.active().unwrap();
        self.editor.documents.get(id).unwrap()
    }

    fn stack(&self) -> FoliageStack {
        FoliageStack::read(self.document(), self.terrain)
    }
}

#[test]
fn a_gesture_is_one_stroke_one_transaction_and_one_undo() {
    let mut desk = Desk::new();
    let before = desk.document().history().entries().len();
    let tool = FoliageTool {
        op: FoliageOp::Paint,
        plant: "fir".into(),
        limits: FoliageLimits {
            slope: [0.0, 35.0],
            height: [-5.0, 60.0],
        },
    };
    let stroke = Stroke {
        brush: Brush {
            strength: 0.25,
            ..Brush::default()
        },
        samples: vec![Sample::new(0.5, 0.25, 1.0).unwrap()],
    };
    let arguments = stroke_arguments(desk.terrain, &tool, &stroke);
    desk.invoke("foliage.stroke.commit", arguments).unwrap();
    assert_eq!(desk.document().history().entries().len(), before + 1);
    let stack = desk.stack();
    assert_eq!((stack.seed, stack.strokes.len()), (DEFAULT_SEED, 1));
    assert_eq!(stack.strokes[0].tool, tool);
    assert_eq!(stack.strokes[0].name, "Paint fir");
    assert_eq!(Stroke::decode(&stack.strokes[0].stroke).unwrap(), stroke);
    desk.invoke("edit.undo", Arguments::new()).unwrap();
    assert!(desk.stack().strokes.is_empty());
}

#[test]
fn strokes_and_their_seed_survive_save_and_reload() {
    let mut desk = Desk::new();
    desk.apply("fir", &[("max_slope", Value::Float(30.0))])
        .unwrap();
    desk.apply("*", &[("tool", Value::Text("erase".into()))])
        .unwrap();
    let seed = Arguments::new()
        .with("terrain", Value::Text(desk.terrain.to_string()))
        .with("seed", Value::Int(77));
    desk.invoke("foliage.seed.set", seed).unwrap();
    let world = crate::worldfile::write_world(desk.document());
    let mut reopened = Document::new("worlds/wood.cyworld");
    crate::worldfile::load(&world, &mut reopened, Actor::system("reload")).unwrap();
    let stack = FoliageStack::read(&reopened, reopened.content().roots()[0]);
    assert_eq!(stack, desk.stack());
    assert_eq!((stack.seed, stack.strokes.len()), (77, 2));
}

#[test]
fn a_stroke_goes_last_even_after_an_earlier_one_was_deleted() {
    let mut desk = Desk::new();
    for plant in ["fir", "shrub", "fern"] {
        desk.apply(plant, &[]).unwrap();
    }
    let first = desk.stack().strokes[0].id;
    let id = desk.editor.workspace.active().unwrap();
    desk.editor
        .documents
        .get_mut(id)
        .unwrap()
        .with_transaction("Delete", Actor::human("designer"), |document| {
            document.delete_node(first)
        })
        .unwrap();
    desk.apply("grass", &[]).unwrap();
    let plants: Vec<String> = desk
        .stack()
        .strokes
        .into_iter()
        .map(|stroke| stroke.tool.plant)
        .collect();
    assert_eq!(plants, ["shrub", "fern", "grass"]);
    let orders: Vec<i64> = read_strokes(desk.document(), desk.terrain)
        .into_iter()
        .map(|(order, _)| order)
        .collect();
    assert_eq!(orders, [1, 2, 3], "no two strokes share a place");
}

#[test]
fn a_stroke_is_switched_off_and_kept() {
    let mut desk = Desk::new();
    desk.apply("fern", &[]).unwrap();
    let stroke = desk.stack().strokes[0].id;
    let off = Arguments::new()
        .with("stroke", Value::Text(stroke.to_string()))
        .with("enabled", Value::Bool(false));
    desk.invoke("foliage.stroke.set-enabled", off).unwrap();
    assert!(!desk.stack().strokes[0].enabled);
    let not_a_stroke = Arguments::new()
        .with("stroke", Value::Text(desk.terrain.to_string()))
        .with("enabled", Value::Bool(false));
    assert!(
        desk.invoke("foliage.stroke.set-enabled", not_a_stroke)
            .is_err()
    );
}

#[test]
fn what_cannot_be_painted_is_refused_and_records_nothing() {
    let mut desk = Desk::new();
    let before = crate::worldfile::write_world(desk.document());
    for (plant, argument, value, said) in [
        (
            "palm",
            "density",
            Value::Float(1.0),
            "use one of fir, broadleaf",
        ),
        ("*", "density", Value::Float(1.0), "name the species"),
        ("fir", "density", Value::Float(1.5), "not between 0 and 1"),
        (
            "fir",
            "density",
            Value::Float(f32::NAN),
            "not between 0 and 1",
        ),
        ("fir", "min_slope", Value::Float(95.0), "between 0 and 90"),
        (
            "fir",
            "min_height",
            Value::Float(f32::NAN),
            "height must be",
        ),
        (
            "fir",
            "tool",
            Value::Text("scatter".into()),
            "paint or erase",
        ),
    ] {
        let refusal = desk
            .apply(plant, &[(argument, value)])
            .unwrap_err()
            .to_string();
        assert!(refusal.contains(said), "{refusal}");
    }
    let crossed = [
        ("min_slope", Value::Float(40.0)),
        ("max_slope", Value::Float(20.0)),
    ];
    let refusal = desk.apply("fir", &crossed).unwrap_err().to_string();
    assert!(refusal.contains("least slope, 40"), "{refusal}");
    assert_eq!(crate::worldfile::write_world(desk.document()), before);
}
