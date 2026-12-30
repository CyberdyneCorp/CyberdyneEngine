// SPDX-License-Identifier: MIT
// Opponent.swift — a player who is not a person. It gives the orders that a person can, through the same
// `Quartermaster`, knows what its side has seen (`Sightings`), and thinks as well as its `Temper` lets it.
//
// A thought is a round of small steps, one in each fixed step, so that no frame pays for all of it. All of it
// follows from the state, the step and the seed: the same match is played the same way every time.

import CyberdyneKit

@Behaviour(name: "Opponent", schema: 1)
final class Opponent: Behaviour, Keeper {
    @Export(range: 16...512) var extent: Float = 96
    /// Whom it plays, which of the map's tempers it has, and what its chance follows from.
    @Export(range: 0...7) var side: Int = 1
    @Export(range: 0...2) var level: Int = 1
    @Export(range: 0...1_000_000) var seed: Int = 1
    /// What the world shows of it: its thoughts, its orders, one number that follows from every one of them
    /// and from when it was given, and what its army is at.
    @Export var thoughts: Int = 0
    @Export var orders: Int = 0
    @Export var trace: Int = 0
    @Export var posture: Int = 0
    /// The step in which it first saw the enemy, and how many of their units and buildings it knows of now.
    @Export var met: Int = 0
    @Export var known: Int = 0
    /// Its side.
    @Export var gold: Int = 0
    @Export var wood: Int = 0
    @Export var goldGathered: Int = 0
    @Export var woodGathered: Int = 0
    @Export var workers: Int = 0
    @Export var soldiers: Int = 0
    @Export var trained: Int = 0
    @Export var lost: Int = 0

    /// What a thought consists of, in its order.
    private enum Stage {
        case look(Int)
        case work, train, build, scout, army
    }
    private static let stages: [Stage] =
        (0..<Sightings.shares).map { .look($0) } + [.work, .train, .build, .scout, .army]

    nonisolated(unsafe) private(set) static var all: [Opponent] = []

    private var realm = Realm.of(1)
    private var quartermaster: Quartermaster?
    private var sightings = Sightings(of: 1)
    private var steward: Steward?
    private var marshal: Marshal?
    private var dice = Dice(seed: 1)
    private var now = 0
    /// The step in which this thought began.
    private var began = 0
    private var hash: UInt64 = 0xCBF2_9CE4_8422_2325

    override func onReady() throws {
        realm = Realm.of(side)
        quartermaster = try Quartermaster(realm, extent: extent, spacing: 1.3, beside: entity)
        sightings = Sightings(of: side)
        steward = Steward(realm, extent: extent)
        marshal = Marshal(realm, extent: extent)
        dice = Dice(seed: seed)
        // The others see it after they are ready, and two opponents think in different steps.
        began = 2 + side * Opponent.stages.count
        Opponent.all.append(self)
        Session.enter(self)
    }

    override func onDestroy() throws {
        Session.leave(self)
        Opponent.all.removeAll { $0 === self }
    }

    func keep(in archive: inout Archive) throws {
        try quartermaster?.keep(in: &archive)
        try sightings.keep(in: &archive)
        try steward?.keep(in: &archive)
        try marshal?.keep(in: &archive)
        try dice.keep(in: &archive)
        try archive.keep(&now)
        try archive.keep(&began)
        try archive.keep(&hash)
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        now += 1
        report()
        guard !Match.isOver, Temper.all.indices.contains(level) else { return }
        try quartermaster?.follow()
        let step = now - began
        if step >= 0, step < Opponent.stages.count {
            try give(try take(Opponent.stages[step], Temper.all[level]))
        } else if steward?.isSearching == true {
            try give(try steward?.seek(Temper.all[level], sightings, at: now) ?? [])
        }
        if step >= max(Temper.all[level].pause, Opponent.stages.count) - 1 {
            began = now + 1
            thoughts += 1
        }
    }

    private func take(_ stage: Stage, _ temper: Temper) throws -> [Order] {
        switch stage {
        case .look(let share):
            try sightings.look(share, at: now)
            return []
        case .work: return steward?.work(sightings) ?? []
        case .train: return steward?.train(temper, sightings) ?? []
        case .build: return steward?.plan(temper, sightings, &dice, at: now) ?? []
        case .scout: return try marshal?.look(temper, sightings, &dice, at: now) ?? []
        case .army: return try marshal?.think(temper, sightings, &dice, at: now) ?? []
        }
    }

    private func give(_ given: [Order]) throws {
        for order in given {
            note(order)
            _ = try quartermaster?.carry(out: order)
        }
    }

    // --- What the world shows --------------------------------------------------------------------

    /// Entities are other numbers in another match, so an order is known by what it is, how many it is to and
    /// where it points.
    private func note(_ order: Order) {
        orders += 1
        mix(now)
        switch order {
        case .command(let units, let what):
            mix(1, units.count)
            switch what {
            case .move(let point): mix(1, point)
            case .attackMove(let point): mix(2, point)
            case .attack: mix(3)
            case .stop: mix(4)
            case .hold: mix(5)
            }
        case .gather(let workers, let source): mix(2 + workers.count, source.ground.centre)
        case .help(let workers, let building): mix(20 + workers.count, building.ground.centre)
        case .rally(let building, let point):
            mix(40, building.ground.centre)
            mix(41, point)
        case .train(let building, let trade): mix(50 + (Trade.allCases.firstIndex(of: trade) ?? 0), building.ground.centre)
        case .found(let site, let workers): mix(70 + workers.count, site.ground.centre)
        }
        trace = Int(hash >> 2)
    }

    private func mix(_ number: Int, _ other: Int = 0) {
        for value in [number, other] {
            hash = (hash ^ UInt64(bitPattern: Int64(value))) &* 0x0000_0100_0000_01B3
        }
    }

    /// To the centimetre.
    private func mix(_ number: Int, _ point: Vec3) {
        mix(number, Int((point.x * 100).rounded()))
        mix(Int((point.z * 100).rounded()))
    }

    private func report() {
        posture = marshal?.posture.rawValue ?? 0
        met = sightings.met
        known = sightings.units.count + sightings.posts.count
        gold = realm.stock.gold
        wood = realm.stock.wood
        goldGathered = realm.gathered.gold
        woodGathered = realm.gathered.wood
        workers = realm.workers.count
        soldiers = realm.soldiers.count
        trained = realm.trained
        lost = realm.fallen
    }
}
