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
    /// Those that nothing is left of. They are off the map, and who worked at one or knew of it may not have looked again.
    nonisolated(unsafe) private static var spent: [Source] = []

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
        lie(at: try Placement(entity, in: world).position())
        Source.all.append(self)
        Session.enter(self)
    }

    /// What is left in mind of `entity`, which had `goods` and lay at `centre`.
    private convenience init(spent entity: Entity, of goods: Goods, at centre: Vec3) {
        self.init(entity: entity)
        (kind, amount) = (goods.rawValue, 0)
        lie(at: centre)
    }

    private func lie(at centre: Vec3) {
        ground = Footprint(
            centre: centre, half: goods == .gold ? Vec2(x: 1.7, y: 1.7) : Vec2(x: 1.8, y: 1.3))
    }

    override func onDestroy() throws {
        Session.leave(self)
        Source.all.removeAll { $0 === self }
        if amount == 0 { Source.spent.append(self) }
    }

    func keep(in archive: inout Archive) throws {
        try archive.keep(&taken)
        guard taken.count == Source.seats else { throw Archive.Spoilt() }
    }

    static func keepOrder(in archive: inout Archive) throws {
        let known = all
        try archive.keep(&all, among: known)
        guard Set(known.map(\.entity)).subtracting(Session.leaving) == Set(all.map(\.entity)) else {
            throw Archive.Spoilt()
        }
        try archive.keep(&spent, blank: Source(entity: .null)) {
            var (entity, kind, centre) = ($1.entity, $1.goods, $1.ground.centre)
            try $0.keep(&entity)
            try $0.keep(&kind)
            try $0.keep(&centre)
            if $0.isReading { $1 = Source(spent: entity, of: kind, at: centre) }
        }
    }

    /// Everyone whom somebody may still have in mind.
    static var everKnown: [Source] { all + spent }

    /// The world is over.
    static func forget() { spent = [] }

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
