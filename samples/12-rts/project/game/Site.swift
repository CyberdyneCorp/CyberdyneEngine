// SPDX-License-Identifier: MIT
// Site.swift — where a building may stand, and the picture of it there before it does.

import CyberdyneKit

/// A building a player thinks of, at a place on the ground.
struct Site {
    let plan: Plan
    let ground: Footprint

    /// Metres between a building and what stands beside it, so that two can pass there.
    private static let lane: Float = 2.4
    /// Metres from the lowest to the highest ground under one, whose foundation goes down as far.
    private static let slope: Float = 1.2
    /// Metres it keeps from the map's edge.
    private static let margin: Float = 3

    /// One that was thought of before, where it was.
    init(_ plan: Plan, on ground: Footprint) {
        self.plan = plan
        self.ground = ground
    }

    /// On a grid of half a metre, so that buildings line up.
    init?(_ plan: Plan, at point: Vec3) throws {
        func snapped(_ lane: Float) -> Float { (lane * 2).rounded() / 2 }
        let place = Vec3(x: snapped(point.x), y: point.y, z: snapped(point.z))
        guard let floor = try Ground.under(place) else { return nil }
        self.plan = plan
        ground = Footprint(centre: floor, half: plan.half)
    }

    /// Why `side` may not build it there, or nil where it may. Out of its sight it may not, whatever is there:
    /// another answer would tell who hides under the fog.
    func refusal(on extent: Float, for side: Int) throws -> String? {
        let centre = ground.centre
        let reach = max(ground.half.x, ground.half.y) + Site.margin
        guard min(centre.x, centre.z) >= reach, max(centre.x, centre.z) <= extent - reach else {
            return "Too near the edge of the map"
        }
        guard try ground.samples.allSatisfy({ try FogOfWar.isVisible(team: Realm.team(side), at: $0.onMap) })
        else { return "Out of sight" }
        if Source.all.contains(where: { $0.ground.crowds(ground, gap: Site.lane) }) {
            return "Too near \(Goods.allCases.map(\.rawValue).joined(separator: " or ")) to gather"
        }
        if Realm.everyBuilding.contains(where: { $0.ground.crowds(ground, gap: Site.lane) }) {
            return "Too near another building"
        }
        let heights = try ground.samples.compactMap { try Ground.under($0)?.y }
        guard heights.count == ground.samples.count, let low = heights.min(), let high = heights.max(),
            high - low <= Site.slope
        else { return "The ground is too steep" }
        let clear = Vec3(x: centre.x, y: high + 1.8, z: centre.z)
        if try Ground.isTaken(clear, half: Vec3(x: ground.half.x + 0.5, y: 1.5, z: ground.half.y + 0.5)) {
            return "Something stands there"
        }
        let world = Runtime.world
        let trodden = try Realm.everyone.contains {
            ground.distance(to: try Placement($0, in: world).position()) < 0.6
        }
        return trodden ? "Units stand there" : nil
    }
}

/// The two pictures of each building on the map, a green one and a red one, of which one is shown.
struct SitePictures {
    private struct Pair {
        let root: Entity
        let allowed: Entity
        let refused: Entity
    }

    private var pairs: [Plan: Pair] = [:]
    private var shown: Entity?

    /// The picture that is shown is shown again, for this to take away.
    mutating func keep(in archive: inout Archive) throws { try archive.keep(&shown) }

    init(beside entity: Entity) {
        for plan in [Plan.barracks, .storehouse] {
            guard let root = SceneTree.find("../\(plan.name) Plan", from: entity),
                let allowed = SceneTree.find("Allowed", from: root),
                let refused = SceneTree.find("Refused", from: root)
            else { continue }
            pairs[plan] = Pair(root: root, allowed: allowed, refused: refused)
        }
    }

    /// Shows `site` in green or in red, or nothing. In a fixed step, as it writes the world.
    mutating func show(_ site: Site?, allowed: Bool) throws {
        let pair = site.flatMap { pairs[$0.plan] }
        if let site, let pair {
            try Placement(pair.root, in: Runtime.world).setPosition(site.ground.centre)
        }
        let wanted = pair.map { allowed ? $0.allowed : $0.refused }
        guard wanted != shown else { return }
        if let shown { try SceneTree.setVisible(shown, false) }
        if let wanted { try SceneTree.setVisible(wanted, true) }
        shown = wanted
    }
}
