// SPDX-License-Identifier: MIT
use std::path::Path;

use cy_editor_core::brush::{Brush, Sample};
use cy_editor_protocol::{Session, read_frame};

use super::*;
use crate::foliage::tests::Desk;
use crate::foliage::{FoliageLimits, FoliageOp};

const FIXTURE: &str = concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/tests/fixtures/foliage.request"
);

/// Four strokes: firs, shrubs on level ground only, grass, and an erase of everything at one end.
fn painted() -> Desk {
    let mut desk = Desk::new();
    let radius = ("radius", Value::Float(30.0));
    let level = ("max_slope", Value::Float(4.0));
    desk.apply("fir", std::slice::from_ref(&radius)).unwrap();
    desk.apply("shrub", &[radius.clone(), level]).unwrap();
    desk.apply("grass", std::slice::from_ref(&radius)).unwrap();
    let erase = ("tool", Value::Text("erase".into()));
    desk.apply("*", &[erase, ("radius", Value::Float(6.0))])
        .unwrap();
    desk
}

/// The engine's own test evaluates these bytes (`integration.editor_backend_foliage`), so the two
/// sides cannot come to disagree about the format. `CY_FOLIAGE_FIXTURE=write` writes them instead.
#[test]
fn the_request_is_the_one_the_engine_is_tested_with() {
    let desk = painted();
    let (request, bare) = request(desk.document(), desk.terrain, None, Plants::installed());
    let mut request = request.unwrap();
    assert!(!bare);
    // The terrain's identity is random; the engine's test calls its terrain 0x51.
    request[4..20].copy_from_slice(&0x51_u128.to_le_bytes());
    if std::env::var("CY_FOLIAGE_FIXTURE").as_deref() == Ok("write") {
        std::fs::write(Path::new(FIXTURE), &request).unwrap();
    }
    assert_eq!(std::fs::read(FIXTURE).expect("committed"), request);
}

#[test]
fn a_stroke_being_made_follows_the_recorded_ones_and_is_marked() {
    let desk = painted();
    let plants = Plants::installed();
    let resting = request(desk.document(), desk.terrain, None, plants)
        .0
        .unwrap();
    let live = LiveFoliage {
        terrain: desk.terrain,
        tool: FoliageTool {
            op: FoliageOp::Paint,
            plant: "fern".into(),
            limits: FoliageLimits::default(),
        },
        stroke: Stroke {
            brush: Brush::default(),
            samples: vec![Sample::new(0.5, 0.5, 1.0).unwrap()],
        },
    };
    let shown = request(desk.document(), desk.terrain, Some(&live), plants)
        .0
        .unwrap();
    // One record: the species, the operation, the state, seven numbers and one sample.
    let record = &shown[resting.len()..];
    assert_eq!(record.len(), 4 + 1 + 1 + 28 + 4 + 12);
    assert_eq!((record[0], record[4], record[5]), (3, 0, 2));
    let elsewhere = LiveFoliage {
        terrain: NodeId::from_u128(9),
        ..live
    };
    assert_eq!(
        request(desk.document(), desk.terrain, Some(&elsewhere), plants)
            .0
            .unwrap(),
        resting
    );
}

#[test]
fn a_species_this_installation_lacks_is_refused_and_not_skipped() {
    let desk = painted();
    let (request, _) = request(desk.document(), desk.terrain, None, &Plants::default());
    assert!(request.unwrap_err().to_string().contains("fir"));
}

fn reply(species: u32) -> Vec<u8> {
    let mut writer = Writer::new();
    writer.u32(FOLIAGE_FORMAT);
    writer.u64(6);
    writer.u64(2);
    writer.u32(11);
    writer.u32(species);
    for at in 0..species {
        for value in [100 + at, 3, 2, 1] {
            writer.u32(value);
        }
    }
    writer.finish()
}

#[test]
fn the_answer_is_read_and_reported_by_species() {
    let plants = Plants::installed();
    let evaluation = FoliageEvaluation::decode(&reply(5), 5).unwrap();
    let outcome = reported(&evaluation, plants);
    assert_eq!(outcome.values["fir_grown"], Value::Int(100));
    assert_eq!(outcome.values["grass_grown"], Value::Int(104));
    assert_eq!(outcome.values["fern_refused_by_slope"], Value::Int(3));
    assert_eq!(outcome.values["rebuilt_clusters"], Value::Int(11));
    assert!(FoliageEvaluation::decode(&reply(4), 5).is_err());
    assert!(FoliageEvaluation::decode(&reply(5)[..40], 5).is_err());
}

struct Wire {
    runtime: RuntimeSession,
    sent: std::io::PipeReader,
    _answers: std::io::PipeWriter,
}

impl Wire {
    fn new() -> Self {
        let (editor_reader, answers) = std::io::pipe().unwrap();
        let (sent, editor_writer) = std::io::pipe().unwrap();
        Self {
            runtime: RuntimeSession::over(Session::over(editor_reader, editor_writer)),
            sent,
            _answers: answers,
        }
    }

    /// Answer the request sent last.
    fn answer(&mut self, engine: &mut FoliageEngine) -> Vec<u8> {
        assert!(
            engine.pending(),
            "nothing was sent, and reading it would wait for ever"
        );
        let frame = read_frame(&mut self.sent).unwrap().unwrap();
        let Message::ServiceRequest {
            request,
            operation,
            payload,
            ..
        } = Message::decode(&frame).unwrap()
        else {
            panic!("a service request");
        };
        assert_eq!(operation, FOLIAGE_EVALUATE_OPERATION);
        let answered = engine.accept(&Message::ServiceEvent {
            request,
            kind: ServiceEventKind::Completed,
            schema_version: SERVICE_SCHEMA_VERSION,
            payload: reply(5),
        });
        assert!(answered.is_none(), "{answered:?}");
        payload
    }
}

fn wanted(ground: u64, byte: u8, bare: bool) -> WantedFoliage {
    WantedFoliage {
        terrain: NodeId::from_u128(0x51),
        ground,
        request: Ok(vec![byte]),
        bare,
    }
}

#[test]
fn strokes_are_sent_when_they_or_their_ground_change_and_one_at_a_time() {
    let mut wire = Wire::new();
    let mut engine = FoliageEngine::new();
    assert!(
        engine
            .maintain(&wire.runtime, Some(wanted(1, 0, true)))
            .is_none()
    );
    assert!(
        !engine.pending(),
        "a terrain with no strokes is not asked about"
    );

    engine.maintain(&wire.runtime, Some(wanted(1, 1, false)));
    assert!(engine.pending());
    engine.maintain(&wire.runtime, Some(wanted(1, 2, false)));
    assert_eq!(wire.answer(&mut engine), [1], "the newer strokes waited");
    engine.maintain(&wire.runtime, Some(wanted(1, 2, false)));
    assert_eq!(wire.answer(&mut engine), [2]);
    engine.maintain(&wire.runtime, Some(wanted(1, 2, false)));
    assert!(
        !engine.pending(),
        "the same strokes on the same ground are not resent"
    );
    engine.maintain(&wire.runtime, Some(wanted(2, 2, false)));
    assert_eq!(wire.answer(&mut engine), [2], "a sculpt asks again");
    // Undoing the last stroke has to reach the engine, or its plants would stay.
    engine.maintain(&wire.runtime, Some(wanted(2, 0, true)));
    assert_eq!(wire.answer(&mut engine), [0]);
    assert!(engine.grown(NodeId::from_u128(0x51)).is_some());
    assert!(engine.grown(NodeId::from_u128(0x52)).is_none());
}

#[test]
fn a_refusal_is_reported_and_not_repeated() {
    let mut wire = Wire::new();
    let mut engine = FoliageEngine::new();
    engine.maintain(&wire.runtime, Some(wanted(1, 1, false)));
    let frame = read_frame(&mut wire.sent).unwrap().unwrap();
    let Message::ServiceRequest { request, .. } = Message::decode(&frame).unwrap() else {
        panic!("a service request");
    };
    let mut why = Writer::new();
    why.u32(1);
    why.text("foliage.evaluate");
    why.text("a stroke is truncated");
    let refused = engine.accept(&Message::ServiceEvent {
        request,
        kind: ServiceEventKind::Failed,
        schema_version: SERVICE_SCHEMA_VERSION,
        payload: why.finish(),
    });
    assert!(
        refused
            .unwrap()
            .to_string()
            .contains("a stroke is truncated")
    );
    engine.maintain(&wire.runtime, Some(wanted(1, 1, false)));
    assert!(!engine.pending());
    assert!(engine.status().values.contains_key("problem"));
}
