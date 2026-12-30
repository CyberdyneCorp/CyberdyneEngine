// SPDX-License-Identifier: MIT
// Sightings.swift — what a side knows of the other. Nothing else in the opponent asks about who is not its own,
// and here each is asked about in the fog first: of who is hidden, not even the place is read.

import CyberdyneKit

struct Sightings {
    /// A unit, where it was last seen and when.
    struct Unit {
        let entity: Entity
        let fights: Bool
        var place: Vec3
        var tick: Int
    }
    struct Post {
        let entity: Entity
        let plan: Plan
        let ground: Footprint
    }

    /// One look takes so many steps, each over its share of the units.
    static let shares = 4
    /// Fixed steps that a unit out of sight is remembered for, and those in which it counts as still there.
    private static let memory = 1200
    static let fresh = 150

    private let side: Int
    private var seen: [Entity: Unit] = [:]
    /// In the order they were first seen, which is the same in every run; a dictionary's is not.
    private var order: [Entity] = []
    private(set) var posts: [Post] = []
    private(set) var sources: [Source] = []
    /// Whether there is more of `goods` to be had.
    func has(_ goods: Goods) -> Bool { sources.contains { $0.goods == goods && $0.amount > 0 } }
    /// The step in which it first saw anybody or anything of the enemy's.
    private(set) var met = 0

    init(of side: Int) { self.side = side }

    mutating func keep(in archive: inout Archive) throws {
        var known = units
        try archive.keep(&known, blank: Unit(entity: .null, fights: false, place: Vec3(), tick: 0)) {
            var (entity, fights) = ($1.entity, $1.fights)
            try $0.keep(&entity)
            try $0.keep(&fights)
            try $0.keep(&$1.place)
            try $0.keep(&$1.tick)
            $1 = Unit(entity: entity, fights: fights, place: $1.place, tick: $1.tick)
        }
        if archive.isReading {
            order = known.map(\.entity)
            seen = Dictionary(known.map { ($0.entity, $0) }) { first, _ in first }
        }
        let nowhere = Footprint(centre: Vec3(), half: Vec2())
        try archive.keep(&posts, blank: Post(entity: .null, plan: .keep, ground: nowhere)) {
            var (entity, plan, centre) = ($1.entity, $1.plan, $1.ground.centre)
            try $0.keep(&entity)
            try $0.keep(&plan)
            try $0.keep(&centre)
            $1 = Post(entity: entity, plan: plan, ground: Footprint(centre: centre, half: plan.half))
        }
        try archive.keep(&sources, among: Source.everKnown)
        try archive.keep(&met)
    }

    var units: [Unit] { order.compactMap { seen[$0] } }

    /// The `share`th part of a look, in the step `now`.
    mutating func look(_ share: Int, at now: Int) throws {
        let team = Realm.team(side)
        for enemy in Realm.enemies(of: side) {
            for (index, entity) in enemy.units.enumerated() where index % Sightings.shares == share {
                guard try FogOfWar.sight(team: team, of: entity) == .visible else { continue }
                let place = try Placement(entity, in: Runtime.world).position()
                note(entity, at: place, fights: enemy.worker(entity) == nil, now)
            }
        }
        guard share == Sightings.shares - 1 else { return }
        try survey(team, now)
        try forget(team, now)
    }

    private mutating func note(_ entity: Entity, at place: Vec3, fights: Bool, _ now: Int) {
        if seen[entity] == nil { order.append(entity) }
        seen[entity] = Unit(entity: entity, fights: fights, place: place, tick: now)
        if met == 0 { met = now }
    }

    /// The buildings, and what there is to gather.
    private mutating func survey(_ team: UInt32, _ now: Int) throws {
        for enemy in Realm.enemies(of: side) {
            for building in enemy.buildings where !posts.contains(where: { $0.entity == building.entity }) {
                guard try FogOfWar.sight(team: team, of: building.entity) == .visible else { continue }
                posts.append(Post(entity: building.entity, plan: building.plan, ground: building.ground))
                if met == 0 { met = now }
            }
        }
        sources = try Source.all.filter { try $0.isKnown(to: side) }
    }

    /// Lets go of who is not where they were, and of what has not been seen for long. Whether a building still
    /// stands is asked only where one can see that it does not.
    private mutating func forget(_ team: UInt32, _ now: Int) throws {
        let gone = try order.filter { entity in
            guard let unit = seen[entity] else { return true }
            if now - unit.tick < 2 * Sightings.shares { return false }
            return try now - unit.tick > Sightings.memory
                || FogOfWar.isVisible(team: team, at: unit.place.onMap)
        }
        if !gone.isEmpty {
            gone.forEach { seen[$0] = nil }
            order.removeAll { seen[$0] == nil }
        }
        let standing = Realm.enemies(of: side)
        posts = try posts.filter { post in
            try !FogOfWar.isVisible(team: team, at: post.ground.centre.onMap)
                || standing.contains { $0.building(post.entity) != nil }
        }
    }

    /// How strong the enemy is round `point`, in units: a tower shoots as four of them, and from behind walls.
    func strength(round point: Vec3, within reach: Float, at now: Int) -> Int {
        let units = self.units.filter {
            $0.fights && now - $0.tick <= Sightings.fresh && $0.place.away(from: point) <= reach
        }
        let towers = posts.filter { $0.plan == .tower && $0.ground.distance(to: point) <= reach }
        return units.count + 4 * towers.count
    }
}
