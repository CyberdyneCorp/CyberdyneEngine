// SPDX-License-Identifier: MIT
use cy_editor_core::Actor;
use cy_editor_core::value::{Value, ValueKind};
use cy_editor_viewport::math::Quat;

use super::*;
use crate::terrain_engine::tests::reply;

/// 32 quads of 4 metres.
const EDGE: u32 = 33;

/// The stored value for a height in metres.
#[expect(
    clippy::cast_possible_truncation,
    clippy::cast_sign_loss,
    reason = "a height inside the range the engine quantises over"
)]
fn stored(metres: f32) -> u16 {
    ((metres + 512.0) / 2048.0 * 65535.0).round() as u16
}

/// A terrain whose heights are `height(x, z)` in metres, with these quads cut away.
fn evaluation(height: impl Fn(f32, f32) -> f32, holes: &[usize]) -> TerrainEvaluation {
    let mut evaluation = TerrainEvaluation::decode(&reply(EDGE, &[], 0, holes)).unwrap();
    for z in 0..EDGE {
        for x in 0..EDGE {
            let metres = |sample: u32| f32::from(u16::try_from(sample).unwrap()) * 4.0;
            evaluation.heights[(z * EDGE + x) as usize] = stored(height(metres(x), metres(z)));
        }
    }
    evaluation
}

/// A world with one node to stand the terrain on. The surface reads nothing else of the document.
fn terrain_document() -> (Document, NodeId) {
    let mut document = Document::new("worlds/terrain.cyworld");
    let terrain = document
        .with_transaction("Create terrain", Actor::human("designer"), |document| {
            document.create_node(None)
        })
        .unwrap();
    (document, terrain)
}

fn down(x: f32, z: f32) -> Ray {
    Ray {
        origin: Vec3::new(x, 500.0, z),
        direction: Vec3::new(0.0, -1.0, 0.0),
    }
}

fn toward(from: Vec3, to: Vec3) -> Ray {
    Ray {
        origin: from,
        direction: (to - from).normalized_or(Vec3::X),
    }
}

/// A hill of 40 m in the middle, sloping to nothing 40 m out.
fn hill(x: f32, z: f32) -> f32 {
    (40.0 - (x - 64.0).hypot(z - 64.0)).max(0.0)
}

#[test]
fn a_ray_meets_the_raised_ground_and_not_the_plane_beneath_it() {
    let (document, terrain) = terrain_document();
    let raised = evaluation(hill, &[]);
    let surface = TerrainSurface::new(&document, terrain, &raised).unwrap();
    let ray = toward(Vec3::new(-20.0, 30.0, 64.0), Vec3::new(64.0, 10.0, 64.0));
    let hit = surface.hit(ray, Holes::Open).unwrap();
    // The plane under the hill is met beyond the whole terrain; the slope is met near x = 40.
    assert!(
        (hit.point.y - hill(hit.point.x, 64.0)).abs() < 0.5,
        "{hit:?}"
    );
    assert!((25.0..45.0).contains(&hit.point.x), "{hit:?}");
    assert!((hit.x - hit.point.x / 128.0).abs() < 1e-4);
    assert!((hit.z - 0.5).abs() < 1e-3);
    assert!(ray.at(hit.distance).nearly_equals(hit.point, 1e-3));
}

#[test]
fn every_ray_that_reaches_the_terrain_meets_it_and_one_past_the_edge_does_not() {
    let (document, terrain) = terrain_document();
    let raised = evaluation(hill, &[]);
    let surface = TerrainSurface::new(&document, terrain, &raised).unwrap();
    // Corners, edges, sample lines and quad diagonals are where a lattice walk drops a ray.
    for x in [0.0, 4.0, 5.3, 62.0, 64.0, 127.9, 128.0] {
        for z in [0.0, 4.0, 66.0, 101.7, 128.0] {
            let above = surface.hit(down(x, z), Holes::Open);
            let ground = surface.ground(x, z).unwrap();
            let met = above.unwrap_or_else(|| panic!("({x}, {z}) from above"));
            assert!((met.point.y - ground.y).abs() < 0.01, "({x}, {z}): {met:?}");
            let camera = Vec3::new(64.0, 90.0, 200.0);
            let distance = (ground - camera).length();
            // A ray aimed exactly at the rim may round to either side of it.
            let inside = (0.0..128.0).contains(&(x - 0.01)) && (0.0..127.9).contains(&(z - 0.01));
            if inside && surface.sees(toward(camera, ground), distance) {
                let oblique = surface.hit(toward(camera, ground), Holes::Open);
                let met = oblique.unwrap_or_else(|| panic!("({x}, {z}) obliquely"));
                assert!((met.distance - distance).abs() < 0.2, "({x}, {z}): {met:?}");
            }
        }
    }
    for (x, z) in [(-0.1, 64.0), (128.1, 64.0), (64.0, -3.0), (64.0, 140.0)] {
        assert_eq!(surface.hit(down(x, z), Holes::Open), None, "({x}, {z})");
        assert_eq!(surface.ground(x, z), None);
    }
    let sky = toward(Vec3::new(64.0, 90.0, 64.0), Vec3::new(64.0, 120.0, 0.0));
    assert_eq!(surface.hit(sky, Holes::Open), None);
}

#[test]
fn a_ray_passes_through_a_hole_to_what_is_behind_it() {
    let (document, terrain) = terrain_document();
    // A wall across x = 40, with the quads in front of the camera cut out of it at z = 64.
    let wall = |x: f32, _z: f32| if (39.0..41.0).contains(&x) { 30.0 } else { 0.0 };
    let quad = |x: usize, z: usize| z * 32 + x;
    let holes = [quad(9, 15), quad(10, 15), quad(9, 16), quad(10, 16)];
    let (whole, cut) = (evaluation(wall, &[]), evaluation(wall, &holes));
    let ray = toward(Vec3::new(10.0, 20.0, 64.5), Vec3::new(80.0, 0.0, 64.5));

    let solid = TerrainSurface::new(&document, terrain, &whole).unwrap();
    let on_wall = solid.hit(ray, Holes::Open).unwrap();
    assert!((36.0..44.0).contains(&on_wall.point.x), "{on_wall:?}");

    let open = TerrainSurface::new(&document, terrain, &cut).unwrap();
    let behind = open.hit(ray, Holes::Open).unwrap();
    assert!((behind.point.x - 80.0).abs() < 0.5, "{behind:?}");
    assert_eq!(open.hit(ray, Holes::Filled), Some(on_wall));
    assert_eq!(open.hit(down(38.0, 62.0), Holes::Open), None);
}

#[test]
fn the_ground_behind_a_hill_is_not_seen() {
    let (document, terrain) = terrain_document();
    let raised = evaluation(hill, &[]);
    let surface = TerrainSurface::new(&document, terrain, &raised).unwrap();
    let camera = Vec3::new(0.0, 15.0, 64.0);
    let sees = |x: f32| {
        let ground = surface.ground(x, 64.0).unwrap();
        surface.sees(toward(camera, ground), (ground - camera).length())
    };
    assert!(sees(20.0) && sees(40.0));
    assert!(!sees(110.0));
}

#[test]
fn a_terrain_that_is_moved_turned_and_scaled_is_met_where_it_stands() {
    let (mut document, terrain) = terrain_document();
    let component = document.schema_mut().declare_type("Transform", false);
    let mut field = |name, kind| {
        document
            .schema_mut()
            .declare_field(component, name, kind, "")
            .unwrap()
    };
    let translation = field("translation", ValueKind::Vec3);
    let rotation = field("rotation", ValueKind::Quat);
    let scale = field("scale", ValueKind::Vec3);
    let turn = Quat::from_axis_angle(Vec3::Y, 0.6);
    document
        .with_transaction("Place", Actor::human("designer"), |document| {
            document.add_component(
                terrain,
                component,
                vec![
                    (translation, Value::Vec3([300.0, 7.0, -50.0])),
                    (rotation, Value::Quat(turn.to_array())),
                    (scale, Value::Vec3([2.0, 0.5, 2.0])),
                ],
            )
        })
        .unwrap();
    let raised = evaluation(hill, &[]);
    let surface = TerrainSurface::new(&document, terrain, &raised).unwrap();
    let expected = turn.rotate(Vec3::new(2.0 * 40.0, 0.5 * hill(40.0, 64.0), 2.0 * 64.0))
        + Vec3::new(300.0, 7.0, -50.0);
    let hit = surface
        .hit(down(expected.x, expected.z), Holes::Open)
        .unwrap();
    assert!((hit.x - 40.0 / 128.0).abs() < 1e-3, "{hit:?}");
    assert!((hit.z - 0.5).abs() < 1e-3, "{hit:?}");
    assert!(hit.point.nearly_equals(expected, 0.1), "{hit:?}");
    assert!(
        surface
            .ground(40.0, 64.0)
            .unwrap()
            .nearly_equals(expected, 0.1)
    );
}
