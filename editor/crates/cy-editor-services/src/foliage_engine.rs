// SPDX-License-Identifier: MIT
//! The engine's answer to the foliage painted on the edited terrain.
//!
//! [`FoliageEngine::maintain`] sends the ordered strokes as `foliage.evaluate` when they change, and
//! again when the ground under them does. The engine has by then stood the plants on that ground
//! itself; what is asked for is the count of what grew. The payload formats are the engine's, stated
//! once in `src/editor_backend/include/cy/editor/foliage_service.h`.

use cy_editor_commands::Outcome;
use cy_editor_core::brush::Stroke;
use cy_editor_core::codec::{Reader, Writer};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;
use cy_editor_documents::Document;
use cy_editor_protocol::{Message, RequestId, ServiceEventKind};

use crate::foliage::{FoliageStack, FoliageTool};
use crate::foliage_plants::{EVERY_PLANT, Plants};
use crate::runtime::RuntimeSession;
use crate::terrain_engine::failure;

/// The service operation, and the format of its request and its reply.
pub const FOLIAGE_EVALUATE_OPERATION: &str = "foliage.evaluate";
/// See [`FOLIAGE_EVALUATE_OPERATION`].
pub const FOLIAGE_FORMAT: u32 = 1;
const SERVICE_SCHEMA_VERSION: u32 = 1;
const EVERY_SPECIES: u32 = u32::MAX;
/// The enabled byte of a stroke the document does not hold yet.
const IN_PROGRESS: u8 = 2;

/// A foliage gesture in progress.
#[derive(Clone, PartialEq, Debug)]
pub struct LiveFoliage {
    /// The terrain root under the brush.
    pub terrain: NodeId,
    /// What it paints or erases.
    pub tool: FoliageTool,
    /// What has been drawn so far.
    pub stroke: Stroke,
}

/// Strokes to be placed on a ground, and whether there are any.
#[derive(Clone, PartialEq, Debug)]
pub struct WantedFoliage {
    /// The terrain root they grow on.
    pub terrain: NodeId,
    /// The evaluation of the ground they were last asked about ([`crate::terrain_engine`]).
    pub ground: u64,
    /// The request, or why the strokes cannot be sent.
    pub request: Result<Vec<u8>>,
    /// Whether the terrain has no stroke.
    pub bare: bool,
}

/// The `foliage.evaluate` request for a terrain's strokes, with the one being made after them.
///
/// A species that is not listed is refused rather than skipped: leaving its strokes out would show
/// less than the document holds.
pub fn request(
    document: &Document,
    terrain: NodeId,
    live: Option<&LiveFoliage>,
    plants: &Plants,
) -> (Result<Vec<u8>>, bool) {
    let stack = FoliageStack::read(document, terrain);
    let live = live.filter(|live| live.terrain == terrain);
    let bare = stack.strokes.is_empty() && live.is_none();
    (encode(terrain, &stack, live, plants), bare)
}

fn encode(
    terrain: NodeId,
    stack: &FoliageStack,
    live: Option<&LiveFoliage>,
    plants: &Plants,
) -> Result<Vec<u8>> {
    let mut writer = Writer::new();
    writer.u32(FOLIAGE_FORMAT);
    writer.u128(terrain.as_u128());
    writer.u64(u64::try_from(stack.seed).unwrap_or(0));
    writer.u32(count(plants.all().len()));
    for plant in plants.all() {
        writer.text(&plant.key);
        writer.u8(u8::from(plant.grass));
        for number in [plant.spacing, plant.scale[0], plant.scale[1], plant.lean] {
            writer.f32(number);
        }
    }
    writer.u32(count(stack.strokes.len() + usize::from(live.is_some())));
    for recorded in &stack.strokes {
        let stroke = Stroke::decode(&recorded.stroke)?;
        let enabled = u8::from(recorded.enabled);
        encode_stroke(&mut writer, &recorded.tool, enabled, &stroke, plants)?;
    }
    if let Some(live) = live {
        encode_stroke(&mut writer, &live.tool, IN_PROGRESS, &live.stroke, plants)?;
    }
    Ok(writer.finish())
}

fn encode_stroke(
    writer: &mut Writer,
    tool: &FoliageTool,
    enabled: u8,
    stroke: &Stroke,
    plants: &Plants,
) -> Result<()> {
    let species = if tool.plant == EVERY_PLANT {
        EVERY_SPECIES
    } else {
        plants.check(&tool.plant)?;
        plants.position(&tool.plant).map_or(EVERY_SPECIES, count)
    };
    writer.u32(species);
    writer.u8(tool.op as u8);
    writer.u8(enabled);
    let (brush, limits) = (stroke.brush, tool.limits);
    for number in [
        brush.radius,
        brush.falloff,
        brush.strength,
        limits.slope[0],
        limits.slope[1],
        limits.height[0],
        limits.height[1],
    ] {
        writer.f32(number);
    }
    writer.u32(count(stroke.samples.len()));
    for sample in &stroke.samples {
        writer.f32(sample.x);
        writer.f32(sample.y);
        writer.f32(sample.pressure);
    }
    Ok(())
}

fn count(length: usize) -> u32 {
    u32::try_from(length).unwrap_or(u32::MAX)
}

/// What came of one species' strokes. Plants, or square metres of a grass.
#[derive(Clone, Copy, PartialEq, Eq, Debug, Default)]
pub struct Grown {
    /// How many stand.
    pub grown: u32,
    /// How many the slope limits refused.
    pub refused_by_slope: u32,
    /// How many the height limits refused.
    pub refused_by_height: u32,
    /// How many had no ground: past the edge, or over a hole.
    pub refused_by_ground: u32,
}

/// The engine's answer.
#[derive(Clone, PartialEq, Eq, Debug)]
pub struct FoliageEvaluation {
    /// Counts the engine's placements.
    pub generation: u64,
    /// The clusters this one placed again.
    pub rebuilt_clusters: u32,
    /// What grew, in the list's order.
    pub species: Vec<Grown>,
}

impl FoliageEvaluation {
    /// Read a reply for `expected` species.
    pub fn decode(payload: &[u8], expected: usize) -> Result<Self> {
        let refuse = |detail: String| Problem::new("read the engine's foliage", detail);
        let mut reader = Reader::new(payload);
        let format = reader.u32()?;
        if format != FOLIAGE_FORMAT {
            return Err(refuse(format!("reply format {format} is unsupported")));
        }
        let generation = reader.u64()?;
        let _terrain_generation = reader.u64()?;
        let rebuilt_clusters = reader.u32()?;
        let species = reader.u32()?;
        if species != count(expected) {
            return Err(refuse(format!(
                "{species} species were answered, not {expected}"
            )));
        }
        let species = (0..species)
            .map(|_| {
                Ok(Grown {
                    grown: reader.u32()?,
                    refused_by_slope: reader.u32()?,
                    refused_by_height: reader.u32()?,
                    refused_by_ground: reader.u32()?,
                })
            })
            .collect::<Result<_>>()?;
        Ok(Self {
            generation,
            rebuilt_clusters,
            species,
        })
    }
}

/// The editor's side of `foliage.evaluate`: one request in flight, what was last sent, and the last
/// answer.
#[derive(Default)]
pub struct FoliageEngine {
    request: Option<RequestId>,
    /// The ground and the request last sent.
    sent: Option<(u64, Vec<u8>)>,
    terrain: Option<NodeId>,
    evaluation: Option<FoliageEvaluation>,
    problem: Option<String>,
    live: Option<LiveFoliage>,
}

impl FoliageEngine {
    /// An engine view that has evaluated nothing.
    #[must_use]
    pub fn new() -> Self {
        Self::default()
    }

    /// Show a stroke that is being made after the document's, or only the document's with `None`.
    pub fn draw(&mut self, stroke: Option<LiveFoliage>) {
        self.live = stroke;
    }

    /// The stroke being made.
    #[must_use]
    pub const fn drawing(&self) -> Option<&LiveFoliage> {
        self.live.as_ref()
    }

    /// Send `wanted` when it differs from what the engine last received and nothing is in flight.
    /// A terrain nothing was ever painted on is not asked about.
    pub fn maintain(
        &mut self,
        runtime: &RuntimeSession,
        wanted: Option<WantedFoliage>,
    ) -> Option<Problem> {
        if !runtime.is_connected() {
            self.request = None;
            self.sent = None;
            return None;
        }
        let wanted = wanted?;
        if self.sent.is_none() && wanted.bare {
            self.evaluation = None;
            self.problem = None;
            return None;
        }
        let payload = match wanted.request {
            Ok(payload) => payload,
            Err(problem) => {
                self.problem = Some(problem.to_string());
                return None;
            }
        };
        let current =
            |(ground, sent): &(u64, Vec<u8>)| *ground == wanted.ground && *sent == payload;
        if self.request.is_some() || self.sent.as_ref().is_some_and(current) {
            return None;
        }
        let sent = runtime.service_request(
            SERVICE_SCHEMA_VERSION,
            FOLIAGE_EVALUATE_OPERATION,
            payload.clone(),
        );
        match sent {
            Ok(request) => {
                self.request = Some(request);
                self.sent = Some((wanted.ground, payload));
                if self.terrain != Some(wanted.terrain) {
                    self.evaluation = None;
                }
                self.terrain = Some(wanted.terrain);
                None
            }
            Err(problem) => Some(problem),
        }
    }

    /// Take the engine's answer to the request in flight. Anything else is not this service's.
    pub fn accept(&mut self, message: &Message) -> Option<Problem> {
        let Message::ServiceEvent {
            request,
            kind,
            schema_version,
            payload,
        } = message
        else {
            return None;
        };
        if self.request != Some(*request) {
            return None;
        }
        let result = match kind {
            ServiceEventKind::Accepted | ServiceEventKind::Progress => return None,
            ServiceEventKind::Completed if *schema_version == SERVICE_SCHEMA_VERSION => {
                FoliageEvaluation::decode(payload, Plants::installed().all().len())
            }
            ServiceEventKind::Completed => Err(Problem::new(
                "read the engine's foliage",
                format!("schema {schema_version} is unsupported"),
            )),
            ServiceEventKind::Failed => Err(failure("place the foliage", payload)),
            ServiceEventKind::Cancelled => Err(Problem::new(
                "place the foliage",
                "the engine cancelled the evaluation",
            )),
        };
        self.request = None;
        match result {
            Ok(evaluation) => {
                self.evaluation = Some(evaluation);
                self.problem = None;
                None
            }
            Err(problem) => {
                // Refused strokes are not resent until they or the ground change.
                self.problem = Some(problem.to_string());
                Some(problem)
            }
        }
    }

    /// Whether an evaluation is in flight.
    #[must_use]
    pub const fn pending(&self) -> bool {
        self.request.is_some()
    }

    /// Why the current strokes are not shown, when they are not.
    #[must_use]
    pub fn problem(&self) -> Option<&str> {
        self.problem.as_deref()
    }

    /// What grew on `terrain`, in the list's order, when the engine has answered for it.
    #[must_use]
    pub fn grown(&self, terrain: NodeId) -> Option<&FoliageEvaluation> {
        self.evaluation
            .as_ref()
            .filter(|_| self.terrain == Some(terrain))
    }

    /// The `foliage.status` answer.
    #[must_use]
    pub fn status(&self) -> Outcome {
        let mut outcome = match &self.evaluation {
            Some(evaluation) => reported(evaluation, Plants::installed()),
            None => Outcome::new("No foliage has been placed by the engine")
                .with("evaluated", Value::Bool(false)),
        };
        outcome = outcome.with("pending", Value::Bool(self.pending()));
        if let Some(terrain) = self.terrain {
            outcome = outcome.with("terrain", Value::Text(terrain.to_string()));
        }
        if let Some(problem) = &self.problem {
            outcome = outcome.with("problem", Value::Text(problem.clone()));
        }
        outcome
    }
}

/// An evaluation as a command answers it: four numbers a species, under its key.
fn reported(evaluation: &FoliageEvaluation, plants: &Plants) -> Outcome {
    let grown: Vec<String> = plants
        .all()
        .iter()
        .zip(&evaluation.species)
        .map(|(plant, counts)| format!("{} {}", counts.grown, plant.key))
        .collect();
    let mut outcome = Outcome::new(format!("Painted foliage: {}", grown.join(", ")))
        .with("evaluated", Value::Bool(true))
        .with("generation", Value::Text(evaluation.generation.to_string()))
        .with(
            "rebuilt_clusters",
            Value::Int(i64::from(evaluation.rebuilt_clusters)),
        );
    for (plant, counts) in plants.all().iter().zip(&evaluation.species) {
        for (what, value) in [
            ("grown", counts.grown),
            ("refused_by_slope", counts.refused_by_slope),
            ("refused_by_height", counts.refused_by_height),
            ("refused_by_ground", counts.refused_by_ground),
        ] {
            outcome = outcome.with(
                format!("{}_{what}", plant.key),
                Value::Int(i64::from(value)),
            );
        }
    }
    outcome
}

#[cfg(test)]
mod tests;
