// SPDX-License-Identifier: MIT
// Selection.swift — which units a click or a box on the screen picks.

import CyberdyneKit

struct Selection {
    /// A unit the camera sees, where on the screen, and whether it is a soldier.
    struct Candidate {
        let entity: Entity
        let at: Vec2
        let fights: Bool
    }

    /// A click this close to a unit picks it, and a drag longer than this is a box: pixels.
    static let reach: Float = 24
    static let slack: Float = 6

    private(set) var chosen: [Entity] = []
    /// The box being dragged, once the press has moved far enough to be one.
    private(set) var box: UIRect?
    /// Where the button went down, while it is held.
    private var anchor: Vec2?

    var isPicking: Bool { anchor != nil }

    mutating func replace(with units: [Entity]) {
        chosen = units
    }

    mutating func keep(in archive: inout Archive) throws { try archive.keep(&chosen) }

    /// Lets go of those that are not to be kept.
    mutating func keep(_ wanted: (Entity) -> Bool) {
        chosen.removeAll { !wanted($0) }
    }

    mutating func press(at point: Vec2) {
        anchor = point
        box = nil
    }

    mutating func drag(to point: Vec2) {
        guard let anchor else { return }
        let width = abs(point.x - anchor.x)
        let height = abs(point.y - anchor.y)
        guard box != nil || max(width, height) > Selection.slack else { return }
        box = UIRect(
            x: min(anchor.x, point.x), y: min(anchor.y, point.y), width: width, height: height)
    }

    /// A box picks every soldier in it, or the workers when there is none, and a click the nearest unit
    /// or nobody. When `adding`, they join those
    /// already chosen, and a click on one of those lets it go.
    mutating func release(at point: Vec2, over candidates: [Candidate], adding: Bool) {
        defer {
            anchor = nil
            box = nil
        }
        let picked: [Entity]
        if let box {
            let within = candidates.filter { box.contains($0.at) }
            let soldiers = within.filter(\.fights)
            picked = (soldiers.isEmpty ? within : soldiers).map(\.entity)
        } else {
            picked = Selection.nearest(to: point, in: candidates).map { [$0] } ?? []
        }
        guard adding else {
            chosen = picked
            return
        }
        if box == nil, let one = picked.first, let place = chosen.firstIndex(of: one) {
            chosen.remove(at: place)
        } else {
            let already = Set(chosen)
            chosen += picked.filter { !already.contains($0) }
        }
    }

    /// The one nearest to `point`, when it is near enough to be meant.
    static func nearest(to point: Vec2, in candidates: [Candidate]) -> Entity? {
        func squared(_ one: Candidate) -> Float {
            let x = one.at.x - point.x
            let y = one.at.y - point.y
            return x * x + y * y
        }
        guard let best = candidates.min(by: { squared($0) < squared($1) }),
            squared(best) <= reach * reach
        else { return nil }
        return best.entity
    }
}
