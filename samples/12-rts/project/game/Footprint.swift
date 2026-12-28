// SPDX-License-Identifier: MIT
// Footprint.swift — the ground that a building, a mine or a pile of timber takes: a rectangle along the
// map's axes. Knows nothing of the engine but its vectors.

import CyberdyneKit

struct Footprint {
    let centre: Vec3
    /// Half its width, across x, and half its depth, along z.
    let half: Vec2

    /// Metres from `point` to it over the ground, 0 inside.
    func distance(to point: Vec3) -> Float {
        let x = max(abs(point.x - centre.x) - half.x, 0)
        let z = max(abs(point.z - centre.z) - half.y, 0)
        return (x * x + z * z).squareRoot()
    }

    /// Whether less than `gap` metres are between it and `other`, along both axes.
    func crowds(_ other: Footprint, gap: Float) -> Bool {
        abs(centre.x - other.centre.x) < half.x + other.half.x + gap
            && abs(centre.z - other.centre.z) < half.y + other.half.y + gap
    }

    /// The nearest place to `point` that is `margin` metres outside it.
    func edge(toward point: Vec3, margin: Float) -> Vec3 {
        let wide = half.x + margin
        let deep = half.y + margin
        let x = min(max(point.x - centre.x, -wide), wide)
        let z = min(max(point.z - centre.z, -deep), deep)
        // From inside, out through the nearest side.
        guard abs(x) < wide, abs(z) < deep else { return at(x, z) }
        return wide - abs(x) < deep - abs(z) ? at(x < 0 ? -wide : wide, z) : at(x, z < 0 ? -deep : deep)
    }

    /// The place `turn` of the way round it, from 0 to 1, that is `margin` metres outside it.
    func around(_ turn: Float, margin: Float) -> Vec3 {
        let wide = half.x + margin
        let deep = half.y + margin
        var along = (turn - turn.rounded(.down)) * 4 * (wide + deep)
        if along < 2 * wide { return at(along - wide, deep) }
        along -= 2 * wide
        if along < 2 * deep { return at(wide, deep - along) }
        along -= 2 * deep
        if along < 2 * wide { return at(wide - along, -deep) }
        return at(-wide, along - 2 * wide - deep)
    }

    /// Nine places over it: its middle, its corners and the middles of its sides.
    var samples: [Vec3] {
        [-half.x, 0, half.x].flatMap { x in [-half.y, 0, half.y].map { z in at(x, z) } }
    }

    private func at(_ x: Float, _ z: Float) -> Vec3 {
        Vec3(x: centre.x + x, y: centre.y, z: centre.z + z)
    }
}
