// SPDX-License-Identifier: MIT
// Source.swift — a vein of gold or a pile of timber: so much of it, and gone with the last of it.

import CyberdyneKit

@Behaviour(name: "Source", schema: 1)
final class Source: Behaviour, Keeper {
    /// What there is: "gold" or "wood".
    @Export var kind: String = "gold"
    /// How much is left.
    @Export(range: 0...100_000) var amount: Int = 1000

    /// How many may work at one at a time: more would stand in each other's way.
    static let seats = 12

    /// Every one there is, in the order of the map.
    nonisolated(unsafe) private(set) static var all: [Source] = []

    private(set) var ground = Footprint(centre: Vec3(), half: Vec2())
    private var taken = [Bool](repeating: false, count: Source.seats)

    var goods: Goods { Goods(rawValue: kind) ?? .gold }

    /// What is left in all of them.
    static var left: Stock {
        all.reduce(into: Stock()) { $0[$1.goods] += $1.amount }
    }

    static func at(_ entity: Entity) -> Source? { all.first { $0.entity == entity } }

    /// Whether `side` has ever seen its place. What was seen of it stays in the picture, and so does that it is
    /// gone.
    func isKnown(to side: Int) throws -> Bool {
        try FogOfWar.cell(team: Realm.team(side), at: ground.centre.onMap) != .unexplored
    }

    /// The nearest to `point` within `reach` metres that `side` knows, with something of `goods` and a free
    /// seat.
    static func nearest(_ goods: Goods, to point: Vec3, within reach: Float, for side: Int) throws -> Source? {
        try all.filter {
            try $0.goods == goods && $0.amount > 0 && $0.taken.contains(false)
                && $0.ground.distance(to: point) <= reach && $0.isKnown(to: side)
        }
        .min { $0.ground.distance(to: point) < $1.ground.distance(to: point) }
    }

    override func onReady() throws {
        let place = try Placement(entity, in: world)
        let centre = try place.position()
        ground = Footprint(
            centre: centre, half: goods == .gold ? Vec2(x: 1.7, y: 1.7) : Vec2(x: 1.8, y: 1.3))
        Source.all.append(self)
        Session.enter(self)
    }

    override func onDestroy() throws {
        Session.leave(self)
        Source.all.removeAll { $0 === self }
    }

    func keep(in archive: inout Archive) throws {
        try archive.keep(&taken)
        guard taken.count == Source.seats else { throw Archive.Spoilt() }
    }

    static func keepOrder(in archive: inout Archive) throws {
        let known = all
        try archive.keep(&all, among: known)
        guard all.count == known.count else { throw Archive.Spoilt() }
    }

    /// The free seat nearest to `point`, now taken.
    func sit(near point: Vec3) -> Int? {
        func far(_ seat: Int) -> Float {
            let place = self.seat(seat)
            return (place.x - point.x) * (place.x - point.x) + (place.z - point.z) * (place.z - point.z)
        }
        let free = taken.indices.filter { !taken[$0] }.min { far($0) < far($1) }
        if let free { taken[free] = true }
        return free
    }

    func leave(_ seat: Int) { taken[seat] = false }

    /// Where who has `seat` stands.
    func seat(_ seat: Int) -> Vec3 {
        ground.around((Float(seat) + 0.5) / Float(Source.seats), margin: 1.2)
    }

    /// Up to `most` of what there is, and the source gone with the last of it.
    func take(_ most: Int) throws -> Int {
        let given = min(most, amount)
        amount -= given
        if amount == 0, given > 0 { try Spawn.destroy(entity) }
        return given
    }
}
