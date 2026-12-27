// SPDX-License-Identifier: MIT
//! Where an object below another stands.
//!
//! A document stores an object's transform **under its parent**, as the engine's scene tree does. The
//! cursor's ray, a gizmo's axes and the snapping grid are the world's. This is the way between the two,
//! once, for whatever in the editor needs a point of the world: a drag, a lightmap's description, the
//! terrain under the cursor.
//!
//! The arithmetic is `cy::Transform`'s: turns and scales are composed apart. A product of matrices says
//! something else under a parent stretched along one axis: it skews a child that is turned, and the
//! engine draws and simulates none that is skewed.

use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_documents::Document;

use crate::gizmo::{Transform3, TransformBinding};
use crate::math::{Quat, Vec3};

/// A 3x4 affine transform, row-major.
pub type Affine = [[f32; 4]; 3];

/// What `transform` does to a point, as one affine transform: `T * R * S`.
#[must_use]
pub fn affine(transform: &Transform3) -> Affine {
    let [x, y, z, w] = transform.rotation.to_array();
    let scale = transform.scale.to_array();
    let rows = [
        [
            1.0 - 2.0 * (y * y + z * z),
            2.0 * (x * y - z * w),
            2.0 * (x * z + y * w),
        ],
        [
            2.0 * (x * y + z * w),
            1.0 - 2.0 * (x * x + z * z),
            2.0 * (y * z - x * w),
        ],
        [
            2.0 * (x * z - y * w),
            2.0 * (y * z + x * w),
            1.0 - 2.0 * (x * x + y * y),
        ],
    ];
    let offset = transform.translation.to_array();
    std::array::from_fn(|row| {
        std::array::from_fn(|column| match column {
            3 => offset[row],
            _ => rows[row][column] * scale[column],
        })
    })
}

/// `inner`, which is placed under `outer`, placed where `outer` is.
#[must_use]
pub fn carry(outer: &Transform3, inner: &Transform3) -> Transform3 {
    let [x, y, z] = inner.translation.to_array();
    Transform3 {
        translation: Vec3::from_array(
            affine(outer).map(|row| row[0] * x + row[1] * y + row[2] * z + row[3]),
        ),
        rotation: outer.rotation.after(inner.rotation),
        scale: outer.scale.component_mul(inner.scale),
    }
}

/// A move in the world, as the change of a translation stored under `above`.
///
/// Nothing moves along an axis `above` flattens to nothing: every translation along it is the same
/// place.
#[must_use]
pub fn move_under(above: &Transform3, by: Vec3) -> Vec3 {
    let along = above.rotation.inverse().rotate(by).to_array();
    let scale = above.scale.to_array();
    Vec3::from_array(std::array::from_fn(|axis| {
        if scale[axis] == 0.0 {
            0.0
        } else {
            along[axis] / scale[axis]
        }
    }))
}

/// A node's own transform under its parent: identity where it says nothing.
fn stored(document: &Document, binding: TransformBinding, node: NodeId) -> Transform3 {
    let content = document.content();
    let field = |field| content.field(node, binding.component, field);
    let vec3 = |id| field(id).and_then(Value::as_vec3).map(Vec3::from_array);
    let unsaid = Transform3::default();
    Transform3 {
        translation: vec3(binding.translation).unwrap_or(unsaid.translation),
        rotation: match field(binding.rotation) {
            Some(Value::Quat(lanes)) => Quat::from_array(*lanes),
            _ => unsaid.rotation,
        },
        scale: vec3(binding.scale).unwrap_or(unsaid.scale),
    }
}

/// The objects `node` is below, nearest first.
#[must_use]
pub fn ancestors(document: &Document, node: NodeId) -> Vec<NodeId> {
    let above = |node| document.content().node(node).and_then(|state| state.parent);
    let mut chain = Vec::new();
    let mut next = above(node);
    while let Some(parent) = next {
        // A document that was made into a ring by hand is read once round.
        if parent == node || chain.contains(&parent) {
            break;
        }
        chain.push(parent);
        next = above(parent);
    }
    chain
}

/// Where a node stands in the world: its own transform under every ancestor's.
#[must_use]
pub fn world(document: &Document, binding: TransformBinding, node: NodeId) -> Transform3 {
    let own = stored(document, binding, node);
    match above(document, binding, node) {
        Some(parent) => carry(&parent, &own),
        None => own,
    }
}

/// Where what a node is stored under stands in the world, or `None` for one with no parent.
#[must_use]
pub fn above(document: &Document, binding: TransformBinding, node: NodeId) -> Option<Transform3> {
    ancestors(document, node)
        .into_iter()
        .rev()
        .map(|node| stored(document, binding, node))
        .reduce(|outer, inner| carry(&outer, &inner))
}
