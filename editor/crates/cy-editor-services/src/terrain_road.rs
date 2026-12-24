// SPDX-License-Identifier: MIT
//! A road as an author edits it: the points it runs through, and what a pointer near it means.
//!
//! A road is one `road` modifier of the terrain's stack. [`RoadLine`] holds its points while they
//! are moved, added to and removed; a finished edit is one `terrain.modifier.set`, so it is one undo
//! step. Everything here works on positions and distances the caller measures, in the viewport's
//! pixels, so what a click means is tested without a window.
//!
//! The engine makes the road. The curve here is only the line drawn over the picture and the line a
//! click is measured against, and it follows the engine's (`src/terrain/include/cy/terrain/road.h`):
//! a cubic through the points whose direction at each runs along the chord between its neighbours.

use crate::terrain_generators::MAX_ROAD_POINTS;

/// The places on the curve between two points that are drawn and clicked.
pub const CURVE_STEPS: u16 = 8;
/// How near a point a press must be to take hold of it, in pixels.
pub const POINT_REACH: f32 = 10.0;
/// How near the road's line a press must be to put a point in it, in pixels.
pub const LINE_REACH: f32 = 8.0;
/// Two points nearer than this, as a fraction of the terrain, are one place.
const SAME_PLACE: f32 = 1e-5;

/// One place on a road's curve.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct CurvePoint {
    /// Across the terrain along x, from 0 to 1.
    pub x: f32,
    /// Across it along z.
    pub z: f32,
    /// The point it lies after: 0 between the first and the second.
    pub after: usize,
}

/// What a press near a road takes hold of.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Grip {
    /// The point with this place in the line.
    Point(usize),
    /// The line, between this point and the next.
    Line(usize),
}

/// The points a road runs through.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct RoadLine {
    points: Vec<(f32, f32)>,
}

impl RoadLine {
    /// A road through these points.
    #[must_use]
    pub const fn new(points: Vec<(f32, f32)>) -> Self {
        Self { points }
    }

    /// The points, in order.
    #[must_use]
    pub fn points(&self) -> &[(f32, f32)] {
        &self.points
    }

    /// The points as `terrain.road.add` and `terrain.modifier.set` take them, exactly.
    #[must_use]
    pub fn text(&self) -> String {
        self.points
            .iter()
            .map(|(x, z)| format!("{x} {z}"))
            .collect::<Vec<_>>()
            .join("; ")
    }

    /// Put point `at` somewhere else. Answers whether that changed anything.
    pub fn place(&mut self, at: usize, to: (f32, f32)) -> bool {
        match self.points.get_mut(at) {
            Some(point) if *point != to => {
                *point = to;
                true
            }
            _ => false,
        }
    }

    /// Put a point in the line after point `after`, and answer its place, or `None` when the road
    /// has all it can.
    pub fn insert(&mut self, after: usize, at: (f32, f32)) -> Option<usize> {
        let place = (after + 1).min(self.points.len());
        self.add(place, at)
    }

    /// Carry the road on to `to`: from its start when `from` is its first point, and from its end
    /// otherwise. Answers the new point's place, or `None` when the road has all it can.
    pub fn extend(&mut self, from: Option<usize>, to: (f32, f32)) -> Option<usize> {
        let place = if from == Some(0) {
            0
        } else {
            self.points.len()
        };
        self.add(place, to)
    }

    fn add(&mut self, place: usize, at: (f32, f32)) -> Option<usize> {
        if self.points.len() >= MAX_ROAD_POINTS {
            return None;
        }
        self.points.insert(place, at);
        Some(place)
    }

    /// Take point `at` out. A road keeps two, and answers `false` when it would not.
    pub fn remove(&mut self, at: usize) -> bool {
        if self.points.len() <= 2 || at >= self.points.len() {
            return false;
        }
        self.points.remove(at);
        true
    }

    /// Whether these points make a road: two or more, not all in one place.
    #[must_use]
    pub fn is_road(&self) -> bool {
        (2..=MAX_ROAD_POINTS).contains(&self.points.len())
            && self
                .points
                .iter()
                .any(|point| apart(*point, self.points[0]) > SAME_PLACE)
    }

    /// The road's curve, from its first point to its last.
    #[must_use]
    pub fn curve(&self) -> Vec<CurvePoint> {
        let mut curve = Vec::new();
        for after in 0..self.points.len().saturating_sub(1) {
            let (a, b) = (self.points[after], self.points[after + 1]);
            let length = apart(a, b);
            let (leaving, arriving) = (self.direction(after), self.direction(after + 1));
            for step in 0..CURVE_STEPS {
                let t = f32::from(step) / f32::from(CURVE_STEPS);
                curve.push(CurvePoint {
                    x: hermite(a.0, leaving.0 * length, b.0, arriving.0 * length, t),
                    z: hermite(a.1, leaving.1 * length, b.1, arriving.1 * length, t),
                    after,
                });
            }
        }
        if let Some(last) = self.points.last() {
            curve.push(CurvePoint {
                x: last.0,
                z: last.1,
                after: self.points.len().saturating_sub(2),
            });
        }
        curve
    }

    /// The curve's direction at a point.
    fn direction(&self, at: usize) -> (f32, f32) {
        let here = self.points[at];
        let before = self.points[at.saturating_sub(1)];
        let after = self.points[(at + 1).min(self.points.len() - 1)];
        let walked = apart(before, here) + apart(here, after);
        if walked <= 0.0 {
            return (0.0, 0.0);
        }
        ((after.0 - before.0) / walked, (after.1 - before.1) / walked)
    }

    /// What a press at `pointer` takes hold of. `pixel` answers where a place on the terrain is
    /// drawn, or `None` where it is not in view. A point comes before the line it is on.
    #[must_use]
    pub fn grip(
        &self,
        pointer: (f32, f32),
        pixel: impl Fn(f32, f32) -> Option<(f32, f32)>,
    ) -> Option<Grip> {
        let nearest = self
            .points
            .iter()
            .enumerate()
            .filter_map(|(at, (x, z))| Some((at, apart(pixel(*x, *z)?, pointer))))
            .min_by(|a, b| a.1.total_cmp(&b.1));
        if let Some((at, distance)) = nearest
            && distance <= POINT_REACH
        {
            return Some(Grip::Point(at));
        }
        let drawn: Vec<(usize, Option<(f32, f32)>)> = self
            .curve()
            .into_iter()
            .map(|on| (on.after, pixel(on.x, on.z)))
            .collect();
        drawn
            .windows(2)
            .filter_map(|pair| {
                let distance = beside(pointer, pair[0].1?, pair[1].1?);
                (distance <= LINE_REACH).then_some((pair[0].0, distance))
            })
            .min_by(|a, b| a.1.total_cmp(&b.1))
            .map(|(after, _)| Grip::Line(after))
    }
}

fn hermite(from: f32, leaving: f32, to: f32, arriving: f32, t: f32) -> f32 {
    let (t2, t3) = (t * t, t * t * t);
    (2.0 * t3 - 3.0 * t2 + 1.0) * from
        + (t3 - 2.0 * t2 + t) * leaving
        + (3.0 * t2 - 2.0 * t3) * to
        + (t3 - t2) * arriving
}

fn apart(a: (f32, f32), b: (f32, f32)) -> f32 {
    (b.0 - a.0).hypot(b.1 - a.1)
}

/// How far a pixel is from the straight line between two others.
fn beside(at: (f32, f32), a: (f32, f32), b: (f32, f32)) -> f32 {
    let (dx, dy) = (b.0 - a.0, b.1 - a.1);
    let length = dx * dx + dy * dy;
    let along = if length > 0.0 {
        (((at.0 - a.0) * dx + (at.1 - a.1) * dy) / length).clamp(0.0, 1.0)
    } else {
        0.0
    };
    apart(at, (a.0 + dx * along, a.1 + dy * along))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn bend() -> RoadLine {
        RoadLine::new(vec![(0.1, 0.5), (0.5, 0.5), (0.5, 0.9)])
    }

    /// The terrain drawn from above, a thousand pixels across.
    const fn above(x: f32, z: f32) -> (f32, f32) {
        (x * 1000.0, z * 1000.0)
    }

    #[test]
    fn a_press_takes_the_point_before_the_line_and_the_line_before_the_ground() {
        let road = bend();
        assert_eq!(
            road.grip((104.0, 505.0), |x, z| Some(above(x, z))),
            Some(Grip::Point(0))
        );
        assert_eq!(
            road.grip((497.0, 893.0), |x, z| Some(above(x, z))),
            Some(Grip::Point(2))
        );
        let on = road.curve()[usize::from(CURVE_STEPS) + 4];
        let pixel = above(on.x, on.z);
        assert_eq!(
            road.grip((pixel.0 + 5.0, pixel.1), |x, z| Some(above(x, z))),
            Some(Grip::Line(1))
        );
        assert_eq!(
            road.grip((pixel.0 + 40.0, pixel.1), |x, z| Some(above(x, z))),
            None
        );
        // What is out of view cannot be taken hold of.
        assert_eq!(road.grip((104.0, 505.0), |_, _| None), None);
    }

    #[test]
    fn a_point_goes_where_the_line_was_pressed_and_the_road_goes_on_from_either_end() {
        let mut road = bend();
        assert_eq!(road.insert(1, (0.55, 0.7)), Some(2));
        assert_eq!(road.points()[2], (0.55, 0.7));
        assert_eq!(road.points()[3], (0.5, 0.9));
        assert_eq!(road.extend(Some(1), (0.6, 0.95)), Some(4));
        assert_eq!(road.extend(Some(0), (0.0, 0.4)), Some(0));
        assert_eq!(road.points()[0], (0.0, 0.4));
        assert_eq!(road.points().len(), 6);
        assert!(road.place(0, (0.0, 0.3)));
        assert!(!road.place(0, (0.0, 0.3)), "it is there already");
        assert!(!road.place(9, (0.0, 0.3)));
    }

    #[test]
    fn a_road_keeps_two_points_and_takes_no_more_than_the_engine_does() {
        let mut road = bend();
        assert!(!road.remove(3));
        assert!(road.remove(1));
        assert_eq!(road.points(), [(0.1, 0.5), (0.5, 0.9)]);
        assert!(!road.remove(0));
        assert!(road.is_road());
        assert!(!RoadLine::new(vec![(0.5, 0.5), (0.5, 0.5)]).is_road());
        assert!(!RoadLine::new(vec![(0.5, 0.5)]).is_road());
        let mut full = RoadLine::new(vec![(0.5, 0.5); MAX_ROAD_POINTS]);
        assert_eq!(full.insert(0, (0.1, 0.1)), None);
        assert_eq!(full.extend(None, (0.1, 0.1)), None);
    }

    #[test]
    fn the_curve_passes_through_the_points_and_is_straight_between_two() {
        let road = bend();
        let curve = road.curve();
        assert_eq!(curve.len(), 2 * usize::from(CURVE_STEPS) + 1);
        for (at, point) in road.points().iter().enumerate() {
            let on = curve[at * usize::from(CURVE_STEPS)];
            assert_eq!((on.x, on.z), *point);
        }
        // Where the engine puts it: halfway along the first part of this bend, from road.cpp's
        // own cubic. The direction at the bend is half of each side's.
        let half = curve[4];
        assert!((half.x - (0.3 + 0.4 * (1.0 - 0.5) / 8.0)).abs() < 1e-6);
        assert!((half.z - (0.5 - 0.4 * 0.5 / 8.0)).abs() < 1e-6);
        for on in RoadLine::new(vec![(0.0, 0.0), (0.5, 1.0)]).curve() {
            assert!((on.z - 2.0 * on.x).abs() < 1e-6);
        }
        assert!(RoadLine::default().curve().is_empty());
    }

    #[test]
    fn the_text_gives_back_the_same_points() {
        let road = RoadLine::new(vec![(0.123_456_79, 1.0 / 3.0), (0.0, 1.0)]);
        let parsed = crate::terrain::parse_points(&road.text()).unwrap();
        let again: Vec<(f32, f32)> = parsed.iter().map(|at| (at.x, at.y)).collect();
        assert_eq!(again, road.points());
    }
}
