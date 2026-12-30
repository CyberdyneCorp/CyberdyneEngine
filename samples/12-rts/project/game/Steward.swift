// SPDX-License-Identifier: MIT
// Steward.swift — the opponent's economy: who gathers what, whom to train, and what to build where.

import CyberdyneKit

struct Steward {
    /// A building it has the money for, and the places it tries one after another.
    private struct Search {
        var plan: Plan
        var round: Vec3
        var tried = 0
    }

    /// Metres a source may be from the nearest store before one is built beside it.
    private static let haul: Float = 13
    /// Metres between two places it tries, and how many it does.
    private static let step: Float = 2.1
    private static let tries = 100
    /// Fixed steps before it looks again for a place for what it found none for, and how much further out.
    private static let rest = 600
    private static let further: Float = 5
    /// Metres that a way of the workers stays wide on either side.
    private static let lane: Float = 1.5
    /// What it keeps in hand before one more barracks.
    private static let cushion = 60

    private let realm: Realm
    private let extent: Float
    private var search: Search?
    /// When it last found no place for one of these, and how many times it has.
    private var barred: [Plan: (at: Int, times: Int)] = [:]
    private var drilled = 0
    private var archers = 0

    init(_ realm: Realm, extent: Float) {
        self.realm = realm
        self.extent = extent
    }

    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&search, blank: Search(plan: .barracks, round: Vec3())) {
            try $0.keep(&$1.plan)
            try $0.keep(&$1.round)
            try $0.keep(&$1.tried)
        }
        // A dictionary has no order of its own.
        var bars = [Plan.barracks, .storehouse].compactMap { plan in
            barred[plan].map { (plan: plan, at: $0.at, times: $0.times) }
        }
        try archive.keep(&bars, blank: (.barracks, 0, 0)) {
            try $0.keep(&$1.plan)
            try $0.keep(&$1.at)
            try $0.keep(&$1.times)
        }
        if archive.isReading {
            barred = Dictionary(bars.map { ($0.plan, (at: $0.at, times: $0.times)) }) { first, _ in first }
        }
        try archive.keep(&drilled)
        try archive.keep(&archers)
    }

    private var keep: Building? { realm.buildings.first { $0.plan == .keep } }
    /// Barracks and storehouses, those being built counted.
    private func count(_ plan: Plan) -> Int { realm.buildings.filter { $0.plan == plan }.count }

    // --- Who gathers -----------------------------------------------------------------------------

    /// Work for whoever has none, and one a time from what there is plenty of to what is short.
    func work(_ known: Sightings) -> [Order] {
        var gold = realm.workers.filter { $0.gathers == .gold }.count
        var wood = realm.workers.filter { $0.gathers == .wood }.count
        let share = goldShare
        var orders: [Order] = []
        for worker in realm.workers where worker.isIdle {
            let wanted: Goods = Float(gold) < share * Float(gold + wood + 1) ? .gold : .wood
            guard let source = source(of: wanted, known) ?? source(of: wanted == .gold ? .wood : .gold, known)
            else { continue }
            orders.append(.gather([worker], source))
            if source.goods == .gold { gold += 1 } else { wood += 1 }
        }
        let off = Float(gold) - share * Float(gold + wood)
        guard orders.isEmpty, abs(off) >= 2, let source = source(of: off > 0 ? .wood : .gold, known),
            let one = realm.workers.first(where: { $0.gathers == (off > 0 ? .gold : .wood) && !$0.carries })
        else { return orders }
        return [.gather([one], source)]
    }

    /// How many of those who gather should be at the gold: a soldier takes more of it, a barracks more wood.
    private var goldShare: Float {
        if realm.stock.gold > 2 * realm.stock.wood + 200 { return 0.35 }
        if realm.stock.wood > 2 * realm.stock.gold + 200 { return 0.75 }
        return count(.barracks) == 0 ? 0.45 : 0.58
    }

    /// The known one nearest to a store, unless all its places are taken by its own.
    private func source(of goods: Goods, _ known: Sightings) -> Source? {
        known.sources
            .filter { one in
                one.goods == goods && one.amount > 0
                    && realm.workers.filter { $0.source === one }.count < Source.seats
            }
            .min { haul(from: $0) < haul(from: $1) }
    }

    private func haul(from source: Source) -> Float {
        realm.store(near: source.ground.centre)?.ground.distance(to: source.ground.centre) ?? 0
    }

    // --- Whom to train ---------------------------------------------------------------------------

    /// One more in each building that has room for one and a price it can pay.
    mutating func train(_ temper: Temper, _ known: Sightings) -> [Order] {
        // The first barracks comes before anybody but the first few workers.
        let saved = count(.barracks) == 0 && realm.workers.count >= 10 ? Plan.barracks.price : Stock()
        var left = realm.stock
        var orders: [Order] = []
        guard realm.population + realm.expected < Realm.limit else { return [] }
        for building in realm.buildings where building.isDone && !building.courses.isEmpty {
            guard let wanted = next(in: building, temper, known),
                let course = course(wanted, in: building, for: left, known),
                Goods.allCases.allSatisfy({ left[$0] >= course.price[$0] + saved[$0] })
            else { continue }
            let trade = course.trade
            Goods.allCases.forEach { left[$0] -= course.price[$0] }
            orders.append(.train(building, trade))
            guard trade != .worker else { continue }
            drilled += 1
            if trade == .archer { archers += 1 }
        }
        return orders
    }

    /// What one of `wanted` takes, or somebody else whom `purse` can pay where nothing brings what is lacking.
    private func course(_ wanted: Trade, in building: Building, for purse: Stock, _ known: Sightings) -> Course? {
        let first = building.courses.first { $0.trade == wanted }
        guard let lack = first.flatMap({ purse.lacks(for: $0.price) }), !known.has(lack) else { return first }
        return building.courses.first { purse.lacks(for: $0.price) == nil } ?? first
    }

    private func next(in building: Building, _ temper: Temper, _ known: Sightings) -> Trade? {
        if building.plan == .keep {
            guard Goods.allCases.contains(where: known.has) else { return nil }
            return building.queued < 2 && realm.workers.count + building.queued < temper.workers ? .worker : nil
        }
        guard building.queued < temper.queue else { return nil }
        return Float(archers) < temper.archers * Float(drilled + 1) - 0.5 ? .archer : .soldier
    }

    // --- What to build ---------------------------------------------------------------------------

    var isSearching: Bool { search != nil }

    /// Hands for a site that has lost its own, or a search for a place for what it wants and can pay.
    mutating func plan(_ temper: Temper, _ known: Sightings, _ dice: inout Dice, at now: Int) -> [Order] {
        if let site = realm.buildings.first(where: { !$0.isDone }) {
            guard !realm.workers.contains(where: { $0.builds == site.entity }) else { return [] }
            return [.help(hands(temper, near: site.ground.centre), site)]
        }
        guard search == nil, let (plan, round) = wish(temper, known, at: now), realm.stock.lacks(for: plan.price) == nil else { return [] }
        search = Search(plan: plan, round: round, tried: dice.roll(8))
        return []
    }

    private func wish(_ temper: Temper, _ known: Sightings, at now: Int) -> (Plan, Vec3)? {
        guard let home = keep ?? realm.buildings.first else { return nil }
        func isBarred(_ plan: Plan) -> Bool { barred[plan].map { now - $0.at < Steward.rest } ?? false }
        let middle = Vec3(x: extent / 2, y: 0, z: extent / 2)
        let out = 13 + Steward.further * Float((barred[.barracks]?.times ?? 0) % 4)
        let front = home.ground.centre.toward(middle, out)
        let have = count(.barracks)
        if have == 0 { return isBarred(.barracks) ? nil : (.barracks, front) }
        // A second storehouse is worth less than a second barracks.
        let hauls = count(.storehouse) == 0 || have >= min(temper.barracks, 2)
        if hauls, !isBarred(.storehouse),
            let far = realm.workers.compactMap(\.source).first(where: { haul(from: $0) > Steward.haul })
        {
            return (.storehouse, far.ground.centre.toward(home.ground.centre, 7))
        }
        let rich = Goods.allCases.allSatisfy {
            realm.stock[$0] >= Plan.barracks.price[$0] + Steward.cushion
        }
        return have < temper.barracks && rich && !isBarred(.barracks) ? (.barracks, front) : nil
    }

    /// Tries the next place. A step's work, as each asks for the ground under nine points.
    mutating func seek(_ temper: Temper, _ known: Sightings, at now: Int) throws -> [Order] {
        guard let this = search else { return [] }
        search?.tried += 1
        if this.tried >= Steward.tries {
            search = nil
            barred[this.plan] = (now, (barred[this.plan]?.times ?? 0) + 1)
        }
        let place = Spread.place(this.tried, round: this.round, spacing: Steward.step, mirrored: realm.side == 1)
        guard min(place.x, place.z) > 0, max(place.x, place.z) < extent, let site = try Site(this.plan, at: place),
            !blocks(site, known), try site.refusal(on: extent, for: realm.side) == nil
        else { return [] }
        search = nil
        return [.found(site, hands(temper, near: site.ground.centre))]
    }

    /// Whether it would stand across the way between a store and a source by it.
    private func blocks(_ site: Site, _ known: Sightings) -> Bool {
        known.sources.contains { source in
            guard let store = realm.store(near: source.ground.centre), haul(from: source) < 40 else { return false }
            let from = store.ground.centre
            let far = from.away(from: source.ground.centre)
            return stride(from: 0, through: far, by: 1).contains {
                site.ground.distance(to: from.toward(source.ground.centre, $0)) < Steward.lane
            }
        }
    }

    /// The nearest who have nothing on their backs, or else whoever there is.
    private func hands(_ temper: Temper, near point: Vec3) -> [Worker] {
        let free = realm.workers.filter { !$0.carries && $0.builds == nil }
        let nearest = (free.isEmpty ? realm.workers : free).enumerated()
            .map { (index: $0.offset, worker: $0.element, far: $0.element.position.away(from: point)) }
            .sorted { ($0.far, $0.index) < ($1.far, $1.index) }
        return nearest.prefix(temper.builders).map(\.worker)
    }
}
