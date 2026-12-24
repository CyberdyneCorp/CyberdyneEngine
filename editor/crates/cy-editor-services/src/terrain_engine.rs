// SPDX-License-Identifier: MIT
//! The engine's answer to the terrain the editor authors.
//!
//! The editor is a client of the engine's terrain module: it records strokes as modifiers
//! ([`crate::terrain`]) and never computes a height. After every change to the edited terrain's
//! stack — a stroke, an undo, a redo, an enable, a reorder — [`TerrainEngine::maintain`] sends the
//! whole ordered stack as `terrain.evaluate` and keeps the reply: the heights, texels and holes the
//! engine evaluated, what its meshing and collision left open, and the regions whose navigation the
//! engine has flagged stale. Undo therefore needs no inverse on the wire: the document's history
//! restores the stack and the same stack evaluates to the same bytes.
//!
//! A stack that stands on an imported heightmap names it by content. [`TerrainEngine::supply`]
//! gives the engine the cooked file with `terrain.heightmap.put` before the first evaluation that
//! needs it, once per connection.
//!
//! The payload formats are the engine's, stated once in `src/editor_backend/include/cy/editor/
//! terrain_service.h`.

use std::path::Path;
use std::time::SystemTime;

use cy_editor_commands::Outcome;
use cy_editor_core::brush::Stroke;
use cy_editor_core::codec::{Reader, Writer};
use cy_editor_core::ids::NodeId;
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;
use cy_editor_documents::Document;
use cy_editor_protocol::{Message, RequestId, ServiceEventKind};

use crate::runtime::RuntimeSession;
use crate::terrain::{TOOLS, TerrainModifier, TerrainStack};
pub use crate::terrain_evaluation::{StaleRegion, TERRAIN_REPLY_FORMAT, TerrainEvaluation};
use crate::terrain_heightmap::{CookedHeightmap, HEIGHTMAP, HeightmapReference, cooked_path};

/// The service operation and the format of its request and reply.
pub const TERRAIN_EVALUATE_OPERATION: &str = "terrain.evaluate";
/// The request format this editor writes. Format 1 carried brush strokes only.
pub const TERRAIN_REQUEST_FORMAT: u32 = 2;
/// The format written while a stroke is being drawn, which adds [`IN_PROGRESS`].
pub const TERRAIN_LIVE_REQUEST_FORMAT: u32 = 3;
/// The format either is sent in once there is an evaluation to change: the generation held follows
/// the format, and the engine answers with the tiles that changed since.
pub const TERRAIN_CHANGES_REQUEST_FORMAT: u32 = 4;
/// The enabled byte of a stroke the document does not hold yet.
const IN_PROGRESS: u8 = 2;
/// The operation that gives the engine a cooked heightmap, and its format.
pub const TERRAIN_HEIGHTMAP_OPERATION: &str = "terrain.heightmap.put";
/// See [`TERRAIN_HEIGHTMAP_OPERATION`].
pub const TERRAIN_HEIGHTMAP_FORMAT: u32 = 1;
/// The unedited ground's height, in metres.
pub const TERRAIN_BASE_HEIGHT: f32 = 0.0;
const SERVICE_SCHEMA_VERSION: u32 = 1;

/// The `terrain.evaluate` request for one terrain root's current stack, or `None` when the node
/// is not a terrain.
///
/// Every modifier travels, disabled ones included, in stack order; a paint stroke names its layer
/// by order (the first layer is 1, 0 the unpainted base). A stroke whose payload no longer decodes
/// is refused rather than skipped, because skipping it would show ground the document does not
/// describe.
pub fn evaluation_request(document: &Document, terrain: NodeId) -> Option<Result<Vec<u8>>> {
    request_with(document, terrain, None)
}

/// [`evaluation_request`] with the edit being made: a stroke on top of the stack, or a road where it
/// has been dragged to. The author sees the ground change under the pointer, and the document holds
/// no part of it.
pub(crate) fn request_with(
    document: &Document,
    terrain: NodeId,
    live: Option<&LiveEdit>,
) -> Option<Result<Vec<u8>>> {
    let stack = TerrainStack::read(document, terrain)?;
    let live = live.filter(|live| live.terrain() == terrain);
    Some(encode_request(terrain, &stack, live))
}

/// A brush gesture in progress.
#[derive(Clone, PartialEq, Debug)]
pub struct LiveStroke {
    /// The terrain root under the brush.
    pub terrain: NodeId,
    /// The tool, one of [`TOOLS`].
    pub tool: String,
    /// The layer a paint stroke paints.
    pub layer: Option<NodeId>,
    /// What has been drawn so far.
    pub stroke: Stroke,
}

/// A road whose points are being moved. The engine is shown it where it stands in the stack, with
/// these points in place of the recorded ones.
#[derive(Clone, PartialEq, Debug)]
pub struct LiveRoad {
    /// The terrain root the road is on.
    pub terrain: NodeId,
    /// The road's modifier.
    pub modifier: NodeId,
    /// Its points as they are now, each from 0 to 1 across the terrain.
    pub points: Vec<(f32, f32)>,
}

/// An edit the author is in the middle of.
#[derive(Clone, PartialEq, Debug)]
pub enum LiveEdit {
    /// A brush stroke.
    Stroke(LiveStroke),
    /// A road being moved.
    Road(LiveRoad),
}

impl LiveEdit {
    /// The terrain root it is made on.
    #[must_use]
    pub const fn terrain(&self) -> NodeId {
        match self {
            Self::Stroke(stroke) => stroke.terrain,
            Self::Road(road) => road.terrain,
        }
    }
}

/// `stack`, asking for what changed since `held` instead of for everything.
fn since(stack: &[u8], held: u64) -> Vec<u8> {
    let (_, modifiers) = stack.split_at(size_of::<u32>());
    let mut writer = Writer::new();
    writer.u32(TERRAIN_CHANGES_REQUEST_FORMAT);
    writer.u64(held);
    let mut request = writer.finish();
    request.extend_from_slice(modifiers);
    request
}

fn encode_request(
    terrain: NodeId,
    stack: &TerrainStack,
    live: Option<&LiveEdit>,
) -> Result<Vec<u8>> {
    let (stroke, road) = match live {
        Some(LiveEdit::Stroke(stroke)) => (Some(stroke), None),
        Some(LiveEdit::Road(road)) => (None, Some(road)),
        None => (None, None),
    };
    let mut writer = Writer::new();
    writer.u32(if live.is_some() {
        TERRAIN_LIVE_REQUEST_FORMAT
    } else {
        TERRAIN_REQUEST_FORMAT
    });
    writer.u128(terrain.as_u128());
    // A recorded size outside the engine's range is sent as recorded, and the engine refuses it.
    writer.u32(u32::try_from(stack.size.tiles).unwrap_or(u32::MAX));
    writer.f32(stack.size.extent);
    writer.f32(TERRAIN_BASE_HEIGHT);
    writer.u32(count(stack.modifiers.len() + usize::from(stroke.is_some())));
    for modifier in &stack.modifiers {
        let layer = layer_order(stack, modifier.layer);
        let moved = road.filter(|road| road.modifier == modifier.id && modifier.enabled);
        let (kind, body) = encode_modifier(modifier, moved.map(|road| road.points.as_slice()))?;
        writer.u128(modifier.id.as_u128());
        writer.u8(kind);
        writer.u8(if moved.is_some() {
            IN_PROGRESS
        } else {
            u8::from(modifier.enabled)
        });
        writer.u8(layer);
        for byte in body {
            writer.u8(byte);
        }
    }
    if let Some(stroke) = stroke {
        writer.u128(0);
        writer.u8(0);
        writer.u8(IN_PROGRESS);
        writer.u8(layer_order(stack, stroke.layer));
        encode_stroke(&mut writer, brush_op(&stroke.tool)?, &stroke.stroke);
    }
    Ok(writer.finish())
}

/// A layer as the wire names it: its place in the stack from 1, or 0 for the unpainted base.
fn layer_order(stack: &TerrainStack, layer: Option<NodeId>) -> u8 {
    layer
        .and_then(|layer| stack.layers.iter().position(|known| known.id == layer))
        .map_or(0, |order| u8::try_from(order + 1).unwrap_or(u8::MAX))
}

fn brush_op(tool: &str) -> Result<usize> {
    TOOLS
        .iter()
        .position(|known| *known == tool)
        .ok_or_else(|| {
            Problem::new(
                "send the terrain to the engine",
                format!("{tool:?} is not a terrain brush"),
            )
        })
}

fn count(length: usize) -> u32 {
    u32::try_from(length).unwrap_or(u32::MAX)
}

/// One modifier's wire kind and the bytes that follow the common fields. `moved` stands in for a
/// road's recorded points.
fn encode_modifier(
    modifier: &TerrainModifier,
    moved: Option<&[(f32, f32)]>,
) -> Result<(u8, Vec<u8>)> {
    let refuse = |detail: String| Problem::new("send the terrain to the engine", detail);
    let mut writer = Writer::new();
    let numbers = &modifier.numbers;
    let iterations = u32::try_from(numbers.iterations).unwrap_or(u32::MAX);
    let kind = match modifier.kind.as_str() {
        "noise" => {
            writer.u64(u64::try_from(numbers.seed).unwrap_or(0));
            writer.f32(numbers.amplitude);
            writer.f32(numbers.size);
            writer.u32(iterations);
            1
        }
        "erosion" => {
            writer.f32(numbers.amplitude);
            writer.u32(iterations);
            2
        }
        "crater" => {
            let stroke = Stroke::decode(&modifier.stroke)?;
            let centre = stroke
                .samples
                .first()
                .ok_or_else(|| refuse(format!("crater {} has no centre", modifier.id)))?;
            writer.f32(centre.x);
            writer.f32(centre.y);
            writer.f32(numbers.size);
            writer.f32(numbers.amplitude);
            3
        }
        "road" => {
            let recorded;
            let points = if let Some(points) = moved {
                points
            } else {
                recorded = modifier.road_points()?;
                &recorded
            };
            writer.f32(numbers.size);
            if let Some(falloff) = numbers.falloff {
                writer.f32(falloff);
            }
            writer.u8(u8::from(numbers.height.is_some()));
            writer.f32(numbers.height.unwrap_or(0.0));
            writer.u32(count(points.len()));
            for (x, z) in points {
                writer.f32(*x);
                writer.f32(*z);
            }
            if numbers.falloff.is_some() { 6 } else { 4 }
        }
        HEIGHTMAP => {
            let named = modifier
                .heightmap
                .as_ref()
                .ok_or_else(|| refuse(format!("heightmap {} names no asset", modifier.id)))?;
            for byte in named.content {
                writer.u8(byte);
            }
            5
        }
        tool => {
            let op = TOOLS
                .iter()
                .position(|known| *known == tool)
                .ok_or_else(|| {
                    refuse(format!(
                        "modifier {} has unknown kind {tool:?}",
                        modifier.id
                    ))
                })?;
            encode_stroke(&mut writer, op, &Stroke::decode(&modifier.stroke)?);
            0
        }
    };
    Ok((kind, writer.finish()))
}

fn encode_stroke(writer: &mut Writer, op: usize, stroke: &Stroke) {
    writer.u8(u8::try_from(op).unwrap_or(u8::MAX));
    writer.f32(stroke.brush.radius);
    writer.f32(stroke.brush.strength);
    writer.f32(stroke.brush.falloff);
    writer.u32(count(stroke.samples.len()));
    for sample in &stroke.samples {
        writer.f32(sample.x);
        writer.f32(sample.y);
        writer.f32(sample.pressure);
    }
}

/// A cooked heightmap that could not be given to the engine, and the file as it was then. It is
/// tried again when the file changes, which importing the source again does.
#[derive(Clone, PartialEq, Eq)]
struct Unsupplied {
    content: [u8; 32],
    modified: Option<SystemTime>,
}

/// The editor's side of `terrain.evaluate`: one request in flight, the last stack sent, and the
/// last answer.
#[derive(Default)]
pub struct TerrainEngine {
    request: Option<RequestId>,
    sent: Option<Vec<u8>>,
    terrain: Option<NodeId>,
    evaluation: Option<TerrainEvaluation>,
    /// The generation of `evaluation` in the connected engine's own count, or `None` when another
    /// session made it.
    held_generation: Option<u64>,
    /// Counts the answers taken, over every session.
    revision: u64,
    problem: Option<String>,
    /// The heightmap in flight, when the request is a `terrain.heightmap.put`.
    supplying: Option<Unsupplied>,
    /// The heightmaps the engine said it holds.
    held: Vec<[u8; 32]>,
    unsupplied: Option<Unsupplied>,
    /// The edit being made, evaluated with the document's stack.
    live: Option<LiveEdit>,
}

impl TerrainEngine {
    /// An engine view that has evaluated nothing.
    #[must_use]
    pub fn new() -> Self {
        Self::default()
    }

    /// Show an edit that is being made with the document's stack, or only the stack with `None`.
    pub fn draw(&mut self, edit: Option<LiveEdit>) {
        self.live = edit;
    }

    /// The edit being made.
    #[must_use]
    pub const fn drawing(&self) -> Option<&LiveEdit> {
        self.live.as_ref()
    }

    /// Give the engine the heightmap the edited stack stands on, unless it holds it already.
    /// Answers whether the stack may be evaluated: not while the grid is in flight, and not when
    /// the cooked file is missing or is no longer the one the document records, which
    /// [`Self::problem`] then explains.
    pub fn supply(
        &mut self,
        runtime: &RuntimeSession,
        root: &Path,
        wanted: Option<&HeightmapReference>,
    ) -> bool {
        let needed = wanted
            .filter(|_| runtime.is_connected())
            .filter(|wanted| !self.held.contains(&wanted.content));
        let Some(wanted) = needed else {
            // Undoing the import, or going back to a grid the engine holds, settles the problem.
            if self.unsupplied.take().is_some() {
                self.problem = None;
            }
            return true;
        };
        if self.request.is_some() {
            return false;
        }
        let path = cooked_path(root, &wanted.asset);
        let attempt = Unsupplied {
            content: wanted.content,
            modified: std::fs::metadata(&path)
                .and_then(|file| file.modified())
                .ok(),
        };
        if self.unsupplied.as_ref() == Some(&attempt) {
            return false;
        }
        let sent = read_supply(&path, wanted).and_then(|payload| {
            runtime.service_request(SERVICE_SCHEMA_VERSION, TERRAIN_HEIGHTMAP_OPERATION, payload)
        });
        match sent {
            Ok(request) => {
                self.request = Some(request);
                self.supplying = Some(attempt);
                self.unsupplied = None;
                self.problem = None;
            }
            Err(problem) => {
                self.problem = Some(problem.to_string());
                self.unsupplied = Some(attempt);
            }
        }
        false
    }

    /// Send `wanted` — the edited terrain's current request — when it differs from what the engine
    /// last received and nothing is in flight. One request at a time: a stack that changes while
    /// the engine evaluates is sent when the answer arrives, so a burst of edits costs one
    /// evaluation per round trip rather than one per edit.
    pub fn maintain(
        &mut self,
        runtime: &RuntimeSession,
        wanted: Option<(NodeId, Result<Vec<u8>>)>,
    ) -> Option<Problem> {
        if !runtime.is_connected() {
            self.request = None;
            self.sent = None;
            self.held_generation = None;
            self.supplying = None;
            self.held.clear();
            self.unsupplied = None;
            return None;
        }
        let (terrain, payload) = wanted?;
        let payload = match payload {
            Ok(payload) => payload,
            Err(problem) => {
                self.problem = Some(problem.to_string());
                return None;
            }
        };
        if self.request.is_some() || self.sent.as_deref() == Some(payload.as_slice()) {
            return None;
        }
        if self.terrain != Some(terrain) {
            self.held_generation = None;
        }
        let request = self
            .held_generation
            .map_or_else(|| payload.clone(), |held| since(&payload, held));
        match runtime.service_request(SERVICE_SCHEMA_VERSION, TERRAIN_EVALUATE_OPERATION, request) {
            Ok(request) => {
                self.request = Some(request);
                self.sent = Some(payload);
                if self.terrain != Some(terrain) {
                    self.evaluation = None;
                }
                self.terrain = Some(terrain);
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
        if self.supplying.is_some() {
            return self.accept_supply(*kind, payload);
        }
        let result = match kind {
            ServiceEventKind::Accepted | ServiceEventKind::Progress => return None,
            ServiceEventKind::Completed if *schema_version == SERVICE_SCHEMA_VERSION => {
                self.take_evaluation(payload)
            }
            ServiceEventKind::Completed => Err(Problem::new(
                "read the engine's terrain",
                format!("schema {schema_version} is unsupported"),
            )),
            ServiceEventKind::Failed => Err(failure("evaluate the terrain", payload)),
            ServiceEventKind::Cancelled => Err(Problem::new(
                "evaluate the terrain",
                "the engine cancelled the evaluation",
            )),
        };
        self.request = None;
        match result {
            Ok(()) => {
                self.problem = None;
                None
            }
            Err(problem) => {
                // A refused stack is not resent until it changes; the refusal says why.
                self.problem = Some(problem.to_string());
                Some(problem)
            }
        }
    }

    /// Take an evaluation: all of it, or the tiles that changed in the one held.
    fn take_evaluation(&mut self, payload: &[u8]) -> Result<()> {
        // An answer that cannot be read leaves nothing for the next one to change.
        self.held_generation = None;
        let revision = self.revision + 1;
        let evaluation = TerrainEvaluation::take(self.evaluation.as_mut(), payload, revision)?;
        if let Some(whole) = evaluation {
            self.evaluation = Some(whole);
        }
        self.revision = revision;
        self.held_generation = self.evaluation.as_ref().map(|held| held.generation);
        Ok(())
    }

    /// Take the engine's answer to a heightmap it was given.
    fn accept_supply(&mut self, kind: ServiceEventKind, payload: &[u8]) -> Option<Problem> {
        let held = match kind {
            ServiceEventKind::Accepted | ServiceEventKind::Progress => return None,
            ServiceEventKind::Completed => decode_held(payload),
            ServiceEventKind::Failed => Err(failure("evaluate the terrain", payload)),
            ServiceEventKind::Cancelled => Err(Problem::new(
                "give the engine a heightmap",
                "the engine cancelled it",
            )),
        };
        self.request = None;
        let supplied = self.supplying.take();
        match held {
            Ok(held) => {
                self.held = held;
                None
            }
            Err(problem) => {
                self.problem = Some(problem.to_string());
                self.unsupplied = supplied;
                Some(problem)
            }
        }
    }

    /// The engine's last evaluation of the edited terrain.
    #[must_use]
    pub fn evaluation(&self) -> Option<&TerrainEvaluation> {
        self.evaluation.as_ref()
    }

    /// Navigation was rebaked, and the engine consumed the regions its terrain flagged stale with
    /// it: the navmesh's one stale flag is cleared here too, so `terrain.status` and the Navigation
    /// panel agree without waiting for the next evaluation.
    pub fn navigation_rebaked(&mut self) {
        if let Some(evaluation) = self.evaluation.as_mut() {
            evaluation.stale.clear();
        }
    }

    /// Regions whose navigation the engine last flagged stale; empty before any evaluation.
    #[must_use]
    pub fn stale_navigation(&self) -> &[StaleRegion] {
        self.evaluation
            .as_ref()
            .map_or(&[], |evaluation| evaluation.stale.as_slice())
    }

    /// The terrain root the evaluation belongs to.
    #[must_use]
    pub const fn terrain(&self) -> Option<NodeId> {
        self.terrain
    }

    /// Whether an evaluation is in flight.
    #[must_use]
    pub const fn pending(&self) -> bool {
        self.request.is_some()
    }

    /// The last refusal, if the engine refused the current stack.
    #[must_use]
    pub fn problem(&self) -> Option<&str> {
        self.problem.as_deref()
    }

    /// Whether the evaluation shown is of the stack the document now holds.
    #[must_use]
    pub fn is_current(&self, wanted: Option<&[u8]>) -> bool {
        self.request.is_none() && self.evaluation.is_some() && self.sent.as_deref() == wanted
    }

    /// The `terrain.status` answer.
    #[must_use]
    pub fn status(&self) -> Outcome {
        let mut outcome = match &self.evaluation {
            Some(evaluation) => Outcome::new(format!(
                "Engine terrain generation {}: {} triangles, {} holes, navigation stale in {} regions",
                evaluation.generation,
                evaluation.rendered_triangles,
                evaluation.hole_count(),
                evaluation.stale.len()
            ))
            .with("evaluated", Value::Bool(true))
            .with("generation", Value::Text(evaluation.generation.to_string()))
            .with("edge", Value::Int(i64::from(evaluation.edge)))
            .with("extent", Value::Float(evaluation.extent))
            .with(
                "heights_digest",
                Value::Text(format!("{:016x}", evaluation.heights_digest())),
            )
            .with(
                "weights_digest",
                Value::Text(format!("{:016x}", evaluation.weights_digest())),
            )
            .with(
                "rendered_triangles",
                Value::Int(i64::from(evaluation.rendered_triangles)),
            )
            .with(
                "rendered_hole_quads",
                Value::Int(i64::from(evaluation.rendered_hole_quads)),
            )
            .with(
                "collision_holes",
                Value::Int(i64::from(evaluation.collision_holes)),
            )
            .with(
                "navigation_stale",
                Value::Bool(!evaluation.stale.is_empty()),
            )
            .with(
                "navigation_stale_regions",
                Value::Text(
                    evaluation
                        .stale
                        .iter()
                        .map(|region| {
                            format!(
                                "{} {} {} {}",
                                region.min_x, region.min_z, region.max_x, region.max_z
                            )
                        })
                        .collect::<Vec<_>>()
                        .join("; "),
                ),
            ),
            None => Outcome::new("No terrain has been evaluated by the engine")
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

/// The `terrain.heightmap.put` payload for a cooked file, checked to be the one the document names.
pub(crate) fn read_supply(path: &Path, wanted: &HeightmapReference) -> Result<Vec<u8>> {
    let refuse = |detail: String| {
        Problem::new("give the engine the terrain's heightmap", detail)
            .with_remedy("import the heightmap again")
    };
    let bytes = std::fs::read(path)
        .map_err(|error| refuse(format!("{} could not be read: {error}", path.display())))?;
    if CookedHeightmap::read(&bytes)?.content != wanted.content {
        return Err(refuse(format!(
            "{} has changed since the terrain was authored on it",
            path.display()
        )));
    }
    let mut payload = TERRAIN_HEIGHTMAP_FORMAT.to_le_bytes().to_vec();
    payload.extend_from_slice(&bytes);
    Ok(payload)
}

/// The content hashes the engine holds after a `terrain.heightmap.put`.
fn decode_held(payload: &[u8]) -> Result<Vec<[u8; 32]>> {
    let mut reader = Reader::new(payload);
    let format = reader.u32()?;
    let count = reader.u32()?;
    if format != TERRAIN_HEIGHTMAP_FORMAT || count > 64 {
        return Err(Problem::new(
            "read the engine's heightmaps",
            format!("reply format {format} with {count} heightmaps is unsupported"),
        ));
    }
    let mut held = Vec::new();
    for _ in 0..count {
        let mut content = [0_u8; 32];
        for byte in &mut content {
            *byte = reader.u8()?;
        }
        held.push(content);
    }
    Ok(held)
}

/// The engine's failure diagnostic: a count, then a code and a message per entry.
pub(crate) fn failure(action: &str, payload: &[u8]) -> Problem {
    let mut reader = Reader::new(payload);
    let decoded = (|| -> Result<(String, String)> {
        let _count = reader.u32()?;
        Ok((reader.text()?, reader.text()?))
    })();
    match decoded {
        Ok((code, message)) => Problem::new(action, format!("{code}: {message}")),
        Err(_) => Problem::new(action, "the engine returned an unreadable failure"),
    }
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;

    /// An engine reply with `stale` regions, for the suites that drive the terrain's engine side.
    pub(crate) fn reply(edge: u32, stale: &[[f32; 4]], height: u16, holes: &[usize]) -> Vec<u8> {
        let mut writer = Writer::new();
        writer.u32(TERRAIN_REPLY_FORMAT);
        writer.u64(3);
        writer.u32(edge);
        writer.f32(128.0);
        writer.f32(-512.0);
        writer.f32(1536.0);
        writer.u32(100);
        writer.u32(u32::try_from(holes.len()).unwrap());
        writer.u32(7);
        writer.u32(u32::try_from(stale.len()).unwrap());
        for region in stale {
            for value in region {
                writer.f32(*value);
            }
        }
        for _ in 0..edge * edge {
            writer.u8((height & 0xFF) as u8);
            writer.u8((height >> 8) as u8);
        }
        let quads = ((edge - 1) * (edge - 1)) as usize;
        for _ in 0..quads {
            for byte in [0_u8, 0, 0, 0, 255, 0, 0, 0] {
                writer.u8(byte);
            }
        }
        for quad in 0..quads {
            writer.u8(u8::from(holes.contains(&quad)));
        }
        writer.finish()
    }

    #[test]
    fn a_navigation_rebake_clears_the_stale_regions_status_reports() {
        let mut engine = TerrainEngine::new();
        engine.navigation_rebaked();
        assert!(
            engine.stale_navigation().is_empty(),
            "nothing evaluated yet"
        );
        engine.evaluation =
            Some(TerrainEvaluation::decode(&reply(3, &[[1.0, 2.0, 3.0, 4.0]], 0, &[])).unwrap());
        assert_eq!(engine.stale_navigation().len(), 1);
        assert_eq!(
            engine.status().values["navigation_stale"],
            Value::Bool(true)
        );
        engine.navigation_rebaked();
        assert!(engine.stale_navigation().is_empty());
        assert_eq!(
            engine.status().values["navigation_stale"],
            Value::Bool(false)
        );
        assert!(
            engine.evaluation().is_some(),
            "only the stale flag is consumed"
        );
    }

    #[test]
    fn changes_are_asked_for_only_of_the_session_and_answer_that_are_held() {
        let mut engine = TerrainEngine::new();
        engine.take_evaluation(&reply(3, &[], 7, &[])).unwrap();
        assert_eq!(engine.held_generation, Some(3));
        // An answer that cannot be read may have been the one the next would change.
        assert!(engine.take_evaluation(&[9]).is_err());
        assert_eq!(engine.held_generation, None);
        assert!(engine.evaluation().is_some(), "what is drawn stays");
        engine.take_evaluation(&reply(3, &[], 7, &[])).unwrap();
        assert_eq!(engine.evaluation().unwrap().revision, 2);
        // Another connection counts its generations from one again.
        engine.maintain(&RuntimeSession::default(), None);
        assert_eq!(engine.held_generation, None);
        assert!(engine.evaluation().is_some());
    }

    #[test]
    fn an_engine_failure_names_its_code() {
        let mut writer = Writer::new();
        writer.u32(1);
        writer.text("terrain.evaluate");
        writer.text("a dab lies outside the region");
        let problem = failure("evaluate the terrain", &writer.finish());
        assert!(problem.to_string().contains("terrain.evaluate: a dab lies"));
    }

    #[test]
    fn each_changed_stack_is_sent_once_and_never_while_one_is_in_flight() {
        use cy_editor_protocol::{Session, read_frame};

        let (editor_reader, _runtime_writer) = std::io::pipe().unwrap();
        let (mut runtime_reader, editor_writer) = std::io::pipe().unwrap();
        let runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
        let terrain = NodeId::from_u128(0x29);
        let mut engine = TerrainEngine::new();
        let sent = |reader: &mut std::io::PipeReader| match Message::decode(
            &read_frame(reader).unwrap().unwrap(),
        )
        .unwrap()
        {
            Message::ServiceRequest {
                request,
                operation,
                payload,
                ..
            } => {
                assert_eq!(operation, TERRAIN_EVALUATE_OPERATION);
                (request, payload)
            }
            other => panic!("expected a terrain request, got {other:?}"),
        };

        let (one, two) = (vec![2, 0, 0, 0, 1], vec![2, 0, 0, 0, 2]);
        assert!(
            engine
                .maintain(&runtime, Some((terrain, Ok(one.clone()))))
                .is_none()
        );
        let (first, payload) = sent(&mut runtime_reader);
        assert_eq!(
            payload, one,
            "nothing is held yet, so everything is asked for"
        );
        assert!(engine.pending());
        // A newer stack waits for the answer rather than queueing a second evaluation.
        assert!(
            engine
                .maintain(&runtime, Some((terrain, Ok(two.clone()))))
                .is_none()
        );
        assert!(
            engine
                .accept(&Message::ServiceEvent {
                    request: first,
                    kind: ServiceEventKind::Completed,
                    schema_version: SERVICE_SCHEMA_VERSION,
                    payload: tests::reply(3, &[], 7, &[]),
                })
                .is_none()
        );
        assert!(!engine.pending());
        assert!(engine.is_current(Some(&one)));
        assert!(!engine.is_current(Some(&two)));
        // The same stack again is not resent; the changed one now is.
        assert!(
            engine
                .maintain(&runtime, Some((terrain, Ok(one.clone()))))
                .is_none()
        );
        assert!(!engine.pending());
        assert!(
            engine
                .maintain(&runtime, Some((terrain, Ok(two.clone()))))
                .is_none()
        );
        let (second, payload) = sent(&mut runtime_reader);
        assert_eq!(
            payload,
            [4, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 2],
            "the same stack, and the generation its answer may change"
        );

        // A refusal is kept for the panel and the stale evaluation stays visible.
        let mut failure = Writer::new();
        failure.u32(1);
        failure.text("terrain.evaluate");
        failure.text("a dab lies outside the region");
        assert!(
            engine
                .accept(&Message::ServiceEvent {
                    request: second,
                    kind: ServiceEventKind::Failed,
                    schema_version: SERVICE_SCHEMA_VERSION,
                    payload: failure.finish(),
                })
                .is_some()
        );
        assert!(engine.problem().unwrap().contains("outside the region"));
        assert!(engine.evaluation().is_some());
        assert_eq!(
            engine.status().values["evaluated"],
            Value::Bool(true),
            "the last good evaluation is still reported"
        );
    }
}
