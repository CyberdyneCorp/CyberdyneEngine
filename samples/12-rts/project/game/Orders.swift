// SPDX-License-Identifier: MIT
// Orders.swift — what a player may ask of a side, and how each is done. A player decides in a frame, and
// the game changes in a fixed step, so an order is kept from the one to the other. Whoever plays a side,
// a person or not, plays it with these.

import CyberdyneKit

enum Order {
    /// These units go to that place.
    case march([Entity], Vec3)
    /// These workers gather there.
    case gather([Worker], Source)
    /// These workers build it, or bring it what they carry.
    case help([Worker], Building)
    /// Who that building trains goes there.
    case rally(Building, Vec3)
    /// That building trains one more.
    case train(Building)
    /// These workers put that building up.
    case found(Site, [Worker])
}

struct Quartermaster {
    let realm: Realm
    /// The map's edge in metres, and those between two units where they are sent.
    let extent: Float
    let spacing: Float
    /// What each building a player may put up is a copy of.
    private let patterns: [Plan: Prefab]

    init(_ realm: Realm, extent: Float, spacing: Float, beside entity: Entity) throws {
        self.realm = realm
        self.extent = extent
        self.spacing = spacing
        var patterns: [Plan: Prefab] = [:]
        for plan in [Plan.barracks, .storehouse] {
            guard let pattern = SceneTree.find("../\(plan.name)", from: entity) else { continue }
            patterns[plan] = try Spawn.copy(of: pattern)
        }
        self.patterns = patterns
    }

    /// Does it, and whether it was done. What could not be is said.
    func carry(out order: Order) throws -> Bool {
        switch order {
        case .march(let units, let point): try march(units, to: point)
        case .gather(let workers, let source): try workers.forEach { try $0.gather(at: source) }
        case .help(let workers, let building):
            if building.isDone {
                try workers.forEach { try $0.unload() }
            } else {
                try build(building.entity, workers)
            }
        case .rally(let building, let point): building.gather(at: point)
        case .train(let building): return train(building)
        case .found(let site, let workers): return try found(site, workers)
        }
        return true
    }

    private func march(_ units: [Entity], to point: Vec3) throws {
        try units.forEach { try realm.worker($0)?.stand() }
        try NavAgent.move(units.map { NavAgent($0) }, to: point, spacing: spacing)
    }

    private func train(_ building: Building) -> Bool {
        guard building.isDone, let trade = building.plan.trains else { return false }
        guard building.queued < Building.queue else {
            realm.say("No more than \(Building.queue) wait in one building")
            return false
        }
        guard realm.population + realm.expected < Realm.limit else {
            realm.say("No more than \(Realm.limit) units")
            return false
        }
        guard realm.pay(trade.price, for: "a \(trade.name)") else { return false }
        building.enrol()
        return true
    }

    private func found(_ site: Site, _ workers: [Worker]) throws -> Bool {
        if let refusal = try site.refusal(on: extent) {
            realm.say(refusal)
            return false
        }
        guard let pattern = patterns[site.plan], realm.pay(site.plan.price, for: "a \(site.plan.name)") else {
            return false
        }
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
