// SPDX-License-Identifier: MIT
//! Where a ray meets the edited terrain, on the surface the engine evaluated.
//!
//! The editor computes no height here. [`TerrainSurface`] stands on the lattice the engine answered
//! `terrain.evaluate` with, cut into the two triangles per quad its mesher emits, and placed where
//! the terrain root stands in the world. So the point under the cursor is the point on the picture,
//! on a slope and at the terrain's edge as well as on flat ground.
//!
//! The brush is aimed here rather than with a runtime pick because a pick is a round trip and a
//! stroke needs an answer for every pointer move. A pick also names an entity, and a stroke needs a
//! position.

use cy_editor_core::ids::NodeId;
use cy_editor_documents::Document;
use cy_editor_viewport::gizmo::TransformBinding;
use cy_editor_viewport::hierarchy::Affine;
use cy_editor_viewport::math::{Ray, Vec3};

use crate::lightmap_description::world;
use crate::terrain_engine::TerrainEvaluation;

/// What a ray does at a quad the author cut away.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Holes {
    /// It passes through, as it does in the picture.
    Open,
    /// It lands on the ground that was there. A stroke that is cutting a hole follows the ground it
    /// started on; otherwise the hole opening under the cursor would lift the brush off it.
    Filled,
}

/// Where a ray met the surface.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct SurfaceHit {
    /// Across the terrain along x, from 0 to 1: a stroke sample's first coordinate.
    pub x: f32,
    /// Across it along z: the second.
    pub z: f32,
    /// The position in the world.
    pub point: Vec3,
    /// How far along the ray, in world units.
    pub distance: f32,
}

/// The evaluated terrain, standing where its root stands in the world.
pub struct TerrainSurface<'a> {
    evaluation: &'a TerrainEvaluation,
    placement: Affine,
    inverse: [[f64; 3]; 3],
}

type Wide = [f64; 3];

impl<'a> TerrainSurface<'a> {
    /// `None` when the root is scaled flat: nothing can be aimed at then.
    #[must_use]
    pub fn new(
        document: &Document,
        terrain: NodeId,
        evaluation: &'a TerrainEvaluation,
    ) -> Option<Self> {
        let binding = TransformBinding::of_schema(document.schema());
        let placement = world(document, binding, terrain);
        Some(Self {
            evaluation,
            placement,
            inverse: inverse(&placement)?,
        })
    }

    /// The first place `ray` meets the surface.
    #[must_use]
    pub fn hit(&self, ray: Ray, holes: Holes) -> Option<SurfaceHit> {
        let origin = widen(ray.origin);
        let from = std::array::from_fn(|row| origin[row] - f64::from(self.placement[row][3]));
        // An affine map keeps the parameter along a line, so a distance in the terrain's own space
        // is a distance in the world.
        let local = LocalRay {
            origin: apply(&self.inverse, from),
            direction: apply(&self.inverse, widen(ray.direction)),
        };
        let distance = self.march(&local, holes)?;
        let at = local.at(distance);
        let extent = f64::from(self.evaluation.extent);
        Some(SurfaceHit {
            x: narrow((at[0] / extent).clamp(0.0, 1.0)),
            z: narrow((at[2] / extent).clamp(0.0, 1.0)),
            point: ray.at(narrow(distance)),
            distance: narrow(distance),
        })
    }

    /// The world position of the ground at `(x, z)` metres from the terrain's corner, or `None`
    /// beyond its edge.
    #[must_use]
    pub fn ground(&self, x: f32, z: f32) -> Option<Vec3> {
        let extent = self.evaluation.extent;
        if !(0.0..=extent).contains(&x) || !(0.0..=extent).contains(&z) {
            return None;
        }
        let spacing = self.spacing();
        let quad = |metres: f32| {
            let last = self.quads() - 1;
            let along = f64::from(metres) / spacing;
            let index = cell(along).clamp(0, last);
            (index, along - wide_index(index))
        };
        let ((i, u), (j, v)) = (quad(x), quad(z));
        let [low, across, down, far] = self.corners(i, j).map(|corner| corner[1]);
        // The quad's diagonal runs from its +x corner to its +z corner, as the mesher cuts it.
        let height = if u + v <= 1.0 {
            low + (across - low) * u + (down - low) * v
        } else {
            far + (down - far) * (1.0 - u) + (across - far) * (1.0 - v)
        };
        Some(self.to_world([f64::from(x), height, f64::from(z)]))
    }

    /// Whether the ground at `point` can be seen from the start of `ray`, which aims at it.
    #[must_use]
    pub fn sees(&self, ray: Ray, distance: f32) -> bool {
        let slack = distance * 0.002 + 0.02;
        self.hit(ray, Holes::Open)
            .is_none_or(|hit| hit.distance >= distance - slack)
    }

    /// The ground under or over a point of the world. `None` past the edge.
    #[must_use]
    pub fn under(&self, point: Vec3) -> Option<Vec3> {
        let [x, z] = level_inverse(&self.placement)?(point.to_array());
        self.ground(x, z)
    }

    /// Metres across the terrain, which the brush's radius is measured against.
    #[must_use]
    pub const fn extent(&self) -> f32 {
        self.evaluation.extent
    }

    fn quads(&self) -> i64 {
        i64::from(self.evaluation.edge) - 1
    }

    fn spacing(&self) -> f64 {
        f64::from(self.evaluation.extent) / wide_index(self.quads())
    }

    fn to_world(&self, local: Wide) -> Vec3 {
        Vec3::from_array(self.placement.map(|row| {
            narrow(
                f64::from(row[0]) * local[0]
                    + f64::from(row[1]) * local[1]
                    + f64::from(row[2]) * local[2]
                    + f64::from(row[3]),
            )
        }))
    }

    /// Walk the quads the ray crosses, nearest first, and stop at the first triangle it meets.
    fn march(&self, ray: &LocalRay, holes: Holes) -> Option<f64> {
        let extent = f64::from(self.evaluation.extent);
        let (enter, leave) = ray.span(extent)?;
        let (spacing, last) = (self.spacing(), self.quads() - 1);
        let start = ray.at(enter);
        let mut walk = [0, 2].map(|axis| Walk::new(start[axis], ray, axis, enter, spacing, last));
        loop {
            let [x, z] = [walk[0].index, walk[1].index];
            if !(0..=last).contains(&x) || !(0..=last).contains(&z) {
                return None;
            }
            if let Some(distance) = self.quad_hit(ray, x, z, holes) {
                return Some(distance);
            }
            let axis = usize::from(walk[1].next < walk[0].next);
            // A ray straight down crosses no line at all, so it never leaves its one quad.
            if walk[axis].next > leave || walk[axis].next.is_infinite() {
                return None;
            }
            walk[axis].advance();
        }
    }

    fn quad_hit(&self, ray: &LocalRay, i: i64, j: i64, holes: Holes) -> Option<f64> {
        let at = usize::try_from(j * self.quads() + i).ok()?;
        if holes == Holes::Open && self.evaluation.holes[at] != 0 {
            return None;
        }
        let [low, across, down, far] = self.corners(i, j);
        [[low, down, across], [across, down, far]]
            .into_iter()
            .filter_map(|triangle| ray.meets(triangle))
            .min_by(f64::total_cmp)
    }

    /// A quad's corners in the terrain's own metres: its first, the next along x, the next along z,
    /// and the one opposite.
    fn corners(&self, i: i64, j: i64) -> [Wide; 4] {
        let spacing = self.spacing();
        [(i, j), (i + 1, j), (i, j + 1), (i + 1, j + 1)].map(|(i, j)| {
            let (x, z) = (u32::try_from(i).unwrap_or(0), u32::try_from(j).unwrap_or(0));
            [
                wide_index(i) * spacing,
                f64::from(self.evaluation.height(x, z)),
                wide_index(j) * spacing,
            ]
        })
    }
}

/// One axis of the walk across the lattice.
struct Walk {
    index: i64,
    step: i64,
    /// The ray parameter at which it crosses into the next quad on this axis.
    next: f64,
    stride: f64,
}

impl Walk {
    fn new(start: f64, ray: &LocalRay, axis: usize, enter: f64, spacing: f64, last: i64) -> Self {
        // Clamped because a ray entering at the far edge starts exactly on the last line.
        let index = cell(start / spacing).clamp(0, last);
        let direction = ray.direction[axis];
        if direction == 0.0 {
            return Self {
                index,
                step: 0,
                next: f64::INFINITY,
                stride: f64::INFINITY,
            };
        }
        let forward = direction > 0.0;
        let line = wide_index(index + i64::from(forward)) * spacing;
        Self {
            index,
            step: if forward { 1 } else { -1 },
            next: enter + ((line - start) / direction).max(0.0),
            stride: spacing / direction.abs(),
        }
    }

    fn advance(&mut self) {
        self.index += self.step;
        self.next += self.stride;
    }
}

/// The ray in the terrain's own metres. Its direction is not unit length when the root is scaled.
struct LocalRay {
    origin: Wide,
    direction: Wide,
}

impl LocalRay {
    fn at(&self, distance: f64) -> Wide {
        std::array::from_fn(|lane| self.origin[lane] + self.direction[lane] * distance)
    }

    /// Where the ray enters and leaves the terrain's square, seen from above.
    fn span(&self, extent: f64) -> Option<(f64, f64)> {
        let (mut enter, mut leave) = (0.0_f64, f64::INFINITY);
        for axis in [0, 2] {
            let (origin, direction) = (self.origin[axis], self.direction[axis]);
            if direction == 0.0 {
                if !(0.0..=extent).contains(&origin) {
                    return None;
                }
                continue;
            }
            let (a, b) = (-origin / direction, (extent - origin) / direction);
            enter = enter.max(a.min(b));
            leave = leave.min(a.max(b));
        }
        (enter <= leave).then_some((enter, leave))
    }

    /// Möller–Trumbore, from either side. The tolerance closes the seam between two triangles.
    fn meets(&self, [a, b, c]: [Wide; 3]) -> Option<f64> {
        const SEAM: f64 = 1e-9;
        let (first, second) = (minus(b, a), minus(c, a));
        let across = cross(self.direction, second);
        let determinant = dot(first, across);
        if determinant == 0.0 {
            return None;
        }
        let from = minus(self.origin, a);
        let u = dot(from, across) / determinant;
        let turned = cross(from, first);
        let v = dot(self.direction, turned) / determinant;
        let distance = dot(second, turned) / determinant;
        (u >= -SEAM && v >= -SEAM && u + v <= 1.0 + SEAM && distance >= 0.0).then_some(distance)
    }
}

fn dot(a: Wide, b: Wide) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

fn cross(a: Wide, b: Wide) -> Wide {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

fn minus(a: Wide, b: Wide) -> Wide {
    std::array::from_fn(|lane| a[lane] - b[lane])
}

fn apply(matrix: &[Wide; 3], vector: Wide) -> Wide {
    matrix.map(|row| dot(row, vector))
}

/// Where a point of the world is on a terrain that stands at `placement`: metres from its corner along
/// its x and its z. `None` when the terrain is scaled flat.
pub(crate) fn level_inverse(placement: &Affine) -> Option<impl Fn([f32; 3]) -> [f32; 2] + use<>> {
    let inverse = inverse(placement)?;
    let corner = placement.map(|row| f64::from(row[3]));
    Some(move |at: [f32; 3]| {
        let from = std::array::from_fn(|axis| f64::from(at[axis]) - corner[axis]);
        let [x, _, z] = apply(&inverse, from);
        [narrow(x), narrow(z)]
    })
}

fn inverse(placement: &Affine) -> Option<[Wide; 3]> {
    let rows = placement.map(|row| [row[0], row[1], row[2]].map(f64::from));
    let cofactors = [
        cross(rows[1], rows[2]),
        cross(rows[2], rows[0]),
        cross(rows[0], rows[1]),
    ];
    let determinant = dot(rows[0], cofactors[0]);
    (determinant.abs() > 1e-12).then(|| {
        std::array::from_fn(|row| {
            std::array::from_fn(|column| cofactors[column][row] / determinant)
        })
    })
}

fn widen(vector: Vec3) -> Wide {
    vector.to_array().map(f64::from)
}

#[expect(
    clippy::cast_possible_truncation,
    reason = "positions are worked out in f64 and handed back in the viewport's f32"
)]
fn narrow(value: f64) -> f32 {
    value as f32
}

#[expect(
    clippy::cast_possible_truncation,
    reason = "a lattice has at most 1024 quads, and `as` saturates beyond it"
)]
fn cell(value: f64) -> i64 {
    value.floor() as i64
}

#[expect(
    clippy::cast_precision_loss,
    reason = "a lattice has at most 1024 quads"
)]
fn wide_index(index: i64) -> f64 {
    index as f64
}

#[cfg(test)]
mod tests;
