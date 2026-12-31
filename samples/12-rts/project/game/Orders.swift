// SPDX-License-Identifier: MIT
// Orders.swift — what a player may ask of a side, and how each is done. A player decides in a frame, and
// the game changes in a fixed step, so an order is kept from the one to the other. Whoever plays a side,
// a person or not, plays it with these.

import CyberdyneKit

enum Order {
    /// These units go somewhere, attack somebody, stand or hold.
    case command([Entity], Combatant.Order)
    /// These workers gather there.
    case gather([Worker], Source)
    /// These workers build it, or bring it what they carry.
    case help([Worker], Building)
    /// Who that building trains goes there.
    case rally(Building, Vec3)
    /// That building trains one more of those.
    case train(Building, Trade)
    /// These workers put that building up.
    case found(Site, [Worker])
}

/// An order as it is kept from the frame it was given in, when a match is saved before the step that does it.
struct OrderNote {
    private enum Kind: Int {
        case move, attackMove, attack, stop, hold, gather, help, rally, train, found
    }

    private var kind = Kind.stop
    private var units: [Entity] = []
    /// The enemy, the source or the building.
    private var whom = Entity.null
    private var point = Vec3()
    private var trade = Trade.worker
    private var plan = Plan.barracks

    init() {}

    init(_ order: Order) {
        switch order {
        case .command(let units, let what):
            self.units = units
            switch what {
            case .move(let point): (kind, self.point) = (.move, point)
            case .attackMove(let point): (kind, self.point) = (.attackMove, point)
            case .attack(let enemy): (kind, whom) = (.attack, enemy)
            case .stop: kind = .stop
            case .hold: kind = .hold
            }
        case .gather(let workers, let source): (kind, units, whom) = (.gather, workers.map(\.entity), source.entity)
        case .help(let workers, let building): (kind, units, whom) = (.help, workers.map(\.entity), building.entity)
        case .rally(let building, let point): (kind, whom, self.point) = (.rally, building.entity, point)
        case .train(let building, let trade): (kind, whom, self.trade) = (.train, building.entity, trade)
        case .found(let site, let workers):
            (kind, units, plan, point) = (.found, workers.map(\.entity), site.plan, site.ground.centre)
        }
    }

    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&kind)
        try archive.keep(&units)
        try archive.keep(&whom)
        try archive.keep(&point)
        try archive.keep(&trade)
        try archive.keep(&plan)
    }

    /// The order it is of, given to `realm`; none when there is nobody or nothing left that it is about.
    func order(to realm: Realm) -> Order? {
        let workers = units.compactMap { realm.worker($0) }
        let building = realm.building(whom)
        switch kind {
        case .move: return .command(units, .move(to: point))
        case .attackMove: return .command(units, .attackMove(to: point))
        case .attack: return .command(units, .attack(whom))
        case .stop: return .command(units, .stop)
        case .hold: return .command(units, .hold)
        case .gather: return Source.at(whom).map { .gather(workers, $0) }
        case .help: return building.map { .help(workers, $0) }
        case .rally: return building.map { .rally($0, point) }
        case .train: return building.map { .train($0, trade) }
        case .found: return .found(Site(plan, on: Footprint(centre: point, half: plan.half)), workers)
        }
    }
}

struct Quartermaster {
    let realm: Realm
    /// The map's edge in metres, and those between two units where they are sent.
    let extent: Float
    let spacing: Float
    /// Whoever plays the side, whose brothers on the map are its patterns.
    private let player: Entity
    /// Those sent at a unit, and where their side last saw it.
    private var chases: [(units: [Entity], enemy: Entity, seen: Vec3)] = []

    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&chases, blank: ([], .null, Vec3())) {
            try $0.keep(&$1.units)
            try $0.keep(&$1.enemy)
            try $0.keep(&$1.seen)
        }
    }

    init(_ realm: Realm, extent: Float, spacing: Float, beside entity: Entity) throws {
        self.realm = realm
        self.extent = extent
        self.spacing = spacing
        player = entity
        // Now, while everybody is there to be copied.
        for thing in [Plan.barracks, .storehouse].map(\.name) + Trade.allCases.map(\.pattern) {
            _ = try realm.pattern(of: thing, beside: entity)
        }
    }

    /// Does it, and whether it was done. What could not be is said.
    mutating func carry(out order: Order) throws -> Bool {
        switch order {
        case .command(let units, let what): return try command(units, what)
        case .gather(let workers, let source): try there(workers).forEach { try $0.gather(at: source) }
        case .help(let workers, let building):
            if building.isDone {
                try there(workers).forEach { try $0.unload() }
            } else {
                try build(building.entity, there(workers))
            }
        case .rally(let building, let point): building.gather(at: point)
        case .train(let building, let trade): return train(trade, at: building)
        case .found(let site, let workers): return try found(site, there(workers))
        }
        return true
    }

    // Who was there when the player decided may have fallen before this step.

    private func there(_ workers: [Worker]) -> [Worker] {
        workers.filter { realm.worker($0.entity) === $0 }
    }

    private mutating func command(_ units: [Entity], _ order: Combatant.Order) throws -> Bool {
        if case .attack(let enemy) = order, (try? Combatant(enemy).state.isAlive) != true { return false }
        let living = Set(realm.units)
        let units = units.filter { living.contains($0) }
        release(units)
        if case .attack(let enemy) = order {
            chases.append((units, enemy, try Placement(enemy, in: Runtime.world).position()))
        }
        try units.forEach { try realm.worker($0)?.stand() }
        try Combatant.order(units.map { Combatant($0) }, order, spacing: spacing)
        return true
    }

    /// These have another order now.
    private mutating func release(_ units: [Entity]) {
        guard !chases.isEmpty else { return }
        let others = Set(units)
        for index in chases.indices {
            chases[index].units.removeAll { others.contains($0) }
        }
        chases.removeAll { $0.units.isEmpty }
    }

    /// Each fixed step. An order to attack somebody follows them wherever they go. Once their side sees them no
    /// longer, those sent go on to where it last did and fight whom they meet, or they would show the way to
    /// who is hidden.
    mutating func follow() throws {
        guard !chases.isEmpty else { return }
        var lost: [Int] = []
        for (index, chase) in chases.enumerated() {
            guard (try? Combatant(chase.enemy).state.isAlive) == true else {
                chases[index].units = []
                continue
            }
            if try FogOfWar.sight(team: Realm.team(realm.side), of: chase.enemy) == .hidden {
                lost.append(index)
            } else {
                chases[index].seen = try Placement(chase.enemy, in: Runtime.world).position()
            }
        }
        for chase in lost.map({ chases[$0] }) {
            _ = try command(chase.units, .attackMove(to: chase.seen))
        }
        chases.removeAll { $0.units.isEmpty }
    }

    private func train(_ trade: Trade, at building: Building) -> Bool {
        guard realm.building(building.entity) != nil, building.isDone,
            let course = building.courses.first(where: { $0.trade == trade })
        else { return false }
        guard building.queued < Building.queue else {
            realm.say("No more than \(Building.queue) wait in one building")
            return false
        }
        guard realm.population + realm.expected < Realm.limit else {
            realm.say("No more than \(Realm.limit) units")
            return false
        }
        guard realm.pay(course.price, for: trade.one) else { return false }
        building.enrol(trade)
        return true
    }

    private func found(_ site: Site, _ workers: [Worker]) throws -> Bool {
        if let refusal = try site.refusal(on: extent, for: realm.side) {
            realm.say(refusal)
            return false
        }
        guard let pattern = try realm.pattern(of: site.plan.name, beside: player),
            realm.pay(site.plan.price, for: "a \(site.plan.name)")
        else { return false }
        let building = try pattern.instantiate(at: Pose(position: site.ground.centre))
        try SceneTree.setEnabled(building, true)
        try SceneTree.setVisible(building, true)
        try build(building, workers)
        return true
    }

    /// Each from a place of their own round it.
    private func build(_ building: Entity, _ workers: [Worker]) throws {
        for (index, worker) in workers.enumerated() {
            try worker.build(building, from: (Float(index) + 0.5) / Float(workers.count))
        }
    }
}
