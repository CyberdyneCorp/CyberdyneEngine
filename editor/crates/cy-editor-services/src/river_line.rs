// SPDX-License-Identifier: MIT
//! A river as an author edits it: the points it runs through, and what a pointer near it means.
//!
//! [`RiverLine`] holds the points of a `River` while they are moved, added to and removed. A finished
//! edit is one new `points` field, so it is one undo step. Everything here works on positions and
//! distances that the caller measures, so what a press means is tested without a window.
//!
//! The engine makes the course (`samples/05b-editor-window/runtime/authored_rivers.h`). The curve here
//! is only the line that is drawn over the picture and that a press is measured against, and it is the
//! engine's own: a Catmull-Rom spline through the points.

use cy_editor_core::problem::{Problem, Result};

/// The most points one river has: the engine reads no more.
pub const MAX_RIVER_POINTS: usize = 256;
/// The places on the curve between two points that are drawn and pressed.
pub const CURVE_STEPS: u16 = 8;
/// How near a point a press must be to take hold of it, in pixels.
pub const POINT_REACH: f32 = 10.0;
/// How near the river's line a press must be to put a point in it, in pixels.
pub const LINE_REACH: f32 = 8.0;
/// A new river's water is so far above the ground it is drawn on, in metres.
pub const LAID_ABOVE: f32 = 0.12;

/// One point of a river.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct RiverPoint {
    /// The middle of the water, in metres; its height is the water's level.
    pub at: [f32; 3],
    /// Metres across.
    pub width: f32,
    /// Metres of water in the middle.
    pub depth: f32,
    /// Metres a second, on the level.
    pub speed: f32,
}

impl RiverPoint {
    /// A stream's point at a place.
    #[must_use]
    pub const fn stream(at: [f32; 3]) -> Self {
        Self {
            at,
            width: 6.0,
            depth: 1.0,
            speed: 1.2,
        }
    }

    /// Whether the engine takes these numbers as they are.
    #[must_use]
    pub fn is_valid(&self) -> bool {
        self.at.iter().all(|metres| metres.abs() <= 1.0e6)
            && (0.2..=2000.0).contains(&self.width)
            && (0.05..=200.0).contains(&self.depth)
            && (0.0..=20.0).contains(&self.speed)
    }

    fn numbers(&self) -> [f32; 6] {
        let [x, y, z] = self.at;
        [x, y, z, self.width, self.depth, self.speed]
    }
}

/// One place on a river's curve.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct CurvePoint {
    /// The middle of the water there.
    pub at: [f32; 3],
    /// Metres across.
    pub width: f32,
    /// Metres of water in the middle.
    pub depth: f32,
    /// The point it lies after: 0 between the first and the second.
    pub after: usize,
}

/// What a press near a river takes hold of.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Grip {
    /// The point with this place in the line.
    Point(usize),
    /// The line, between this point and the next.
    Line(usize),
}

/// The points a river runs through, from its head down.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct RiverLine {
    points: Vec<RiverPoint>,
}

impl RiverLine {
    /// A river through these points.
    #[must_use]
    pub const fn new(points: Vec<RiverPoint>) -> Self {
        Self { points }
    }

    /// The points that a `River`'s `points` field lists.
    pub fn parse(text: &str) -> Result<Self> {
        let refuse = |detail: String| {
            Problem::new("read a river's points", detail).with_remedy(
                "write each point as \"x y z width depth speed\", in metres and metres a second, \
                 with semicolons between them",
            )
        };
        let mut points = Vec::new();
        for (index, written) in text
            .split(';')
            .map(str::trim)
            .filter(|point| !point.is_empty())
            .enumerate()
        {
            let numbers: Vec<f32> = written
                .split([' ', ','])
                .filter(|word| !word.is_empty())
                .filter_map(|word| word.parse().ok())
                .collect();
            let [x, y, z, width, depth, speed] = numbers[..] else {
                return Err(refuse(format!("point {} is not six numbers", index + 1)));
            };
            let point = RiverPoint {
                at: [x, y, z],
                width,
                depth,
                speed,
            };
            if !point.is_valid() {
                return Err(refuse(format!(
                    "point {}: a width is 0.2 to 2000, a depth 0.05 to 200 and a speed 0 to 20",
                    index + 1
                )));
            }
            points.push(point);
        }
        if !(2..=MAX_RIVER_POINTS).contains(&points.len()) {
            return Err(refuse(format!(
                "it has {} points and a river has 2 to {MAX_RIVER_POINTS}",
                points.len()
            )));
        }
        Ok(Self { points })
    }

    /// The points as the field has them, exactly.
    #[must_use]
    pub fn text(&self) -> String {
        let written = |point: &RiverPoint| point.numbers().map(|number| number.to_string());
        self.points
            .iter()
            .map(|point| written(point).join(" "))
            .collect::<Vec<_>>()
            .join("; ")
    }

    /// The points, in order.
    #[must_use]
    pub fn points(&self) -> &[RiverPoint] {
        &self.points
    }

    /// Change a point. Answers whether that changed anything.
    pub fn set(&mut self, index: usize, to: RiverPoint) -> bool {
        match self.points.get_mut(index) {
            Some(point) if *point != to && to.is_valid() => {
                *point = to;
                true
            }
            _ => false,
        }
    }

    /// Put a point in the line after point `after`, as wide, deep and fast as the river is there, and
    /// answer its place, or `None` when the river has all it can.
    pub fn insert(&mut self, after: usize, at: [f32; 3]) -> Option<usize> {
        let (before, next) = (*self.points.get(after)?, *self.points.get(after + 1)?);
        let middle = |a: f32, b: f32| f32::midpoint(a, b);
        self.add(
            after + 1,
            RiverPoint {
                at,
                width: middle(before.width, next.width),
                depth: middle(before.depth, next.depth),
                speed: middle(before.speed, next.speed),
            },
        )
    }

    /// Carry the river on to `at`, like the point it goes on from: its first when `from` is that, and
    /// its last otherwise. Answers the new point's place, or `None` when the river has all it can.
    pub fn extend(&mut self, from: Option<usize>, at: [f32; 3]) -> Option<usize> {
        let (place, like) = if from == Some(0) {
            (0, *self.points.first()?)
        } else {
            (self.points.len(), *self.points.last()?)
        };
        self.add(place, RiverPoint { at, ..like })
    }

    fn add(&mut self, place: usize, point: RiverPoint) -> Option<usize> {
        if self.points.len() >= MAX_RIVER_POINTS {
            return None;
        }
        self.points.insert(place, point);
        Some(place)
    }

    /// Take a point out. A river keeps two, and answers `false` when it would not.
    pub fn remove(&mut self, index: usize) -> bool {
        if self.points.len() <= 2 || index >= self.points.len() {
            return false;
        }
        self.points.remove(index);
        true
    }

    /// The river's curve, from its first point to its last.
    #[must_use]
    pub fn curve(&self) -> Vec<CurvePoint> {
        let mut curve = Vec::new();
        let last = self.points.len().saturating_sub(1);
        for after in 0..last {
            let near = [
                self.points[after.saturating_sub(1)].at,
                self.points[after].at,
                self.points[after + 1].at,
                self.points[(after + 2).min(last)].at,
            ];
            let (from, to) = (self.points[after], self.points[after + 1]);
            for step in 0..CURVE_STEPS {
                let t = f32::from(step) / f32::from(CURVE_STEPS);
                curve.push(CurvePoint {
                    at: std::array::from_fn(|axis| through(near.map(|point| point[axis]), t)),
                    width: from.width + (to.width - from.width) * t,
                    depth: from.depth + (to.depth - from.depth) * t,
                    after,
                });
            }
        }
        if let Some(end) = self.points.last() {
            curve.push(CurvePoint {
                at: end.at,
                width: end.width,
                depth: end.depth,
                after: last.saturating_sub(1),
            });
        }
        curve
    }

    /// What a press at `pointer` takes hold of. `pixel` answers where a place in the world is drawn,
    /// or `None` where it is not in view. A point comes before the line it is on.
    #[must_use]
    pub fn grip(
        &self,
        pointer: (f32, f32),
        pixel: impl Fn([f32; 3]) -> Option<(f32, f32)>,
    ) -> Option<Grip> {
        let nearest = self
            .points
            .iter()
            .enumerate()
            .filter_map(|(index, point)| Some((index, apart(pixel(point.at)?, pointer))))
            .min_by(|a, b| a.1.total_cmp(&b.1));
        if let Some((index, distance)) = nearest
            && distance <= POINT_REACH
        {
            return Some(Grip::Point(index));
        }
        let drawn: Vec<(usize, Option<(f32, f32)>)> = self
            .curve()
            .into_iter()
            .map(|on| (on.after, pixel(on.at)))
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

/// Catmull-Rom between the second and the third of four numbers.
fn through([a, b, c, d]: [f32; 4], t: f32) -> f32 {
    let (t2, t3) = (t * t, t * t * t);
    0.5 * (2.0 * b
        + (c - a) * t
        + (2.0 * a - 5.0 * b + 4.0 * c - d) * t2
        + (3.0 * b - a - 3.0 * c + d) * t3)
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

    fn bend() -> RiverLine {
        RiverLine::parse("10 5 50 4 1 1; 50 4 50 8 2 2; 50 3 90 6 1 1").unwrap()
    }

    /// Drawn from above, ten pixels to a metre.
    #[expect(clippy::unnecessary_wraps, reason = "what `grip` asks for")]
    fn above([x, _, z]: [f32; 3]) -> Option<(f32, f32)> {
        Some((x * 10.0, z * 10.0))
    }

    #[test]
    fn the_text_gives_back_the_same_points() {
        let river = bend();
        assert_eq!(RiverLine::parse(&river.text()).unwrap(), river);
        assert_eq!(river.text(), "10 5 50 4 1 1; 50 4 50 8 2 2; 50 3 90 6 1 1");
        let fine = RiverPoint::stream([0.123_456_79, 1.0 / 3.0, -7.5e5]);
        let fine = RiverLine::new(vec![fine, fine]);
        assert_eq!(RiverLine::parse(&fine.text()).unwrap(), fine);
    }

    #[test]
    fn a_text_that_is_no_river_is_refused() {
        for bad in [
            "",
            "1 2 3 4 1 1",
            "1 2 3 4 1; 5 6 7 4 1 1",
            "1 2 3 4 1 1; 5 6 7 4 1 one",
            "1 2 3 0 1 1; 5 6 7 4 1 1",
            "1 2 3 4 0 1; 5 6 7 4 1 1",
            "1 2 3 4 1 -1; 5 6 7 4 1 1",
            "1 nan 3 4 1 1; 5 6 7 4 1 1",
        ] {
            assert!(RiverLine::parse(bad).is_err(), "{bad:?} must be refused");
        }
        let many = vec!["1 2 3 4 1 1"; MAX_RIVER_POINTS + 1].join(";");
        assert!(RiverLine::parse(&many).is_err());
    }

    #[test]
    fn a_press_takes_the_point_before_the_line_and_the_line_before_the_ground() {
        let river = bend();
        assert_eq!(river.grip((104.0, 505.0), above), Some(Grip::Point(0)));
        assert_eq!(river.grip((497.0, 893.0), above), Some(Grip::Point(2)));
        let on = above(river.curve()[usize::from(CURVE_STEPS) + 4].at).unwrap();
        assert_eq!(river.grip((on.0 + 5.0, on.1), above), Some(Grip::Line(1)));
        assert_eq!(river.grip((on.0 + 40.0, on.1), above), None);
        assert_eq!(river.grip((104.0, 505.0), |_| None), None);
    }

    #[test]
    fn a_new_point_is_like_the_river_where_it_is_put() {
        let mut river = bend();
        assert_eq!(river.insert(0, [30.0, 4.5, 50.0]), Some(1));
        let put = river.points()[1];
        assert_eq!((put.width, put.depth, put.speed), (6.0, 1.5, 1.5));
        assert_eq!(river.extend(Some(1), [50.0, 2.0, 120.0]), Some(4));
        assert!((river.points()[4].width - 6.0).abs() < 1e-6);
        assert_eq!(river.extend(Some(0), [0.0, 6.0, 50.0]), Some(0));
        assert!((river.points()[0].width - 4.0).abs() < 1e-6);
        assert_eq!(river.insert(5, [0.0; 3]), None);
        let mut full = RiverLine::new(vec![RiverPoint::stream([0.0; 3]); MAX_RIVER_POINTS]);
        assert_eq!(full.insert(0, [0.0; 3]), None);
        assert_eq!(full.extend(None, [0.0; 3]), None);
    }

    #[test]
    fn a_river_keeps_two_points_and_takes_no_number_that_is_none() {
        let mut river = bend();
        assert!(!river.remove(3));
        assert!(river.remove(1));
        assert!(!river.remove(0));
        let mut point = river.points()[0];
        assert!(!river.set(0, point), "it is that already");
        point.width = 0.0;
        assert!(!river.set(0, point));
        point.width = 9.0;
        assert!(river.set(0, point));
        assert!(!river.set(7, point));
    }

    #[test]
    fn the_curve_passes_through_the_points_and_is_straight_between_two() {
        let river = bend();
        let curve = river.curve();
        assert_eq!(curve.len(), 2 * usize::from(CURVE_STEPS) + 1);
        for (index, point) in river.points().iter().enumerate() {
            let on = curve[index * usize::from(CURVE_STEPS)];
            assert_eq!((on.at, on.width), (point.at, point.width));
        }
        // Halfway along the first part, from river.cpp's own cubic.
        let half = curve[4];
        assert!((half.at[0] - 30.0).abs() < 1e-4 && (half.at[2] - 47.5).abs() < 1e-4);
        assert!(RiverLine::default().curve().is_empty());
    }
}
