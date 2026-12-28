// SPDX-License-Identifier: MIT
// Building.swift — one building: the labour it still takes to stand, and then what it trains.

import CyberdyneKit

/// Who a building trains.
enum Trade {
    case soldier
    case worker

    var name: String { self == .soldier ? "soldier" : "worker" }
    var price: Stock { self == .soldier ? Stock(gold: 60, wood: 20) : Stock(gold: 50) }
    /// Fixed steps in training.
    var time: Int { self == .soldier ? 240 : 300 }
    /// The node of the map that they are copies of.
    var pattern: String { self == .soldier ? "../Soldier" : "../Worker" }
}

/// A kind of building.
enum Plan: String {
    case keep
    case barracks
    case storehouse
    case tower

    var name: String {
        switch self {
        case .keep: return "Keep"
        case .barracks: return "Barracks"
        case .storehouse: return "Storehouse"
        case .tower: return "Tower"
        }
    }
    var price: Stock { self == .barracks ? Stock(gold: 100, wood: 150) : Stock(wood: 100) }
    /// Half its width and half its depth, and how high it is.
    var half: Vec2 {
        switch self {
        case .keep: return Vec2(x: 4, y: 3.5)
        case .barracks: return Vec2(x: 4.2, y: 3.4)
        case .storehouse: return Vec2(x: 3.2, y: 2.7)
        case .tower: return Vec2(x: 1.3, y: 1.3)
        }
    }
    var height: Float { self == .barracks ? 6.4 : 5 }
    /// Fixed steps one worker takes to build it.
    var labour: Int { self == .barracks ? 2400 : 1500 }
    var stores: Bool { self == .keep || self == .storehouse }
    var trains: Trade? {
        switch self {
        case .keep: return .worker
        case .barracks: return .soldier
        case .storehouse, .tower: return nil
        }
    }
}

@Behaviour(name: "Building", schema: 1)
final class Building: Behaviour {
    /// Which `Plan`.
    @Export var kind: String = "keep"
    /// Whose it is.
    @Export(range: 0...7) var side: Int = 0
    /// The labour put into it, those it trains and has yet to train, and those trained.
    @Export var built: Int = 0
    @Export var queued: Int = 0
    @Export var trained: Int = 0

    /// What it can take, and what its walls take off every hit.
    @Export(range: 1...100000) var health: Int = 600
    @Export(range: 0...100) var armour: Int = 5
    /// What it deals, the seconds between two shots, and the metres it reaches. Most have no bows.
    @Export(range: 0...1000) var damage: Int = 0
    @Export(range: 0...30) var cooldown: Float = 1.5
    @Export(range: 0...60) var range: Float = 0

    /// The most it trains one after another.
    static let queue = 8
    /// The most who are of use at a site at once.
    private static let hands = 6

    /// What rises, and what stands round it meanwhile. The one on the map has neither.
    private var shell: Entity?
    private var scaffold: Entity?

    private(set) var plan = Plan.keep
    private(set) var ground = Footprint(centre: Vec3(), half: Vec2())
    /// Where those trained go.
    private(set) var rally = Vec3()
    private var helping = 0
    private var training = 0
    private var pattern: Prefab?
    /// Who came out in the last step.
    private var leaving: Entity?

    /// The one on the map has nothing to build; the ones a player puts up have a shell to raise.
    var isDone: Bool { shell == nil || built >= plan.labour }
    var progress: Float { isDone ? 1 : Float(built) / Float(plan.labour) }
    /// How far the first in the queue is.
    var schooling: Float { Float(training) / Float(plan.trains?.time ?? 1) }
    /// What is seen of it, to outline.
    var look: Entity { shell ?? entity }

    override func onReady() throws {
        plan = Plan(rawValue: kind) ?? .keep
        shell = SceneTree.find("Shell", from: entity)
        scaffold = SceneTree.find("Scaffold", from: entity)
        ground = Footprint(centre: try Placement(entity, in: world).position(), half: plan.half)
        rally = ground.edge(toward: Vec3(x: ground.centre.x, y: 0, z: ground.centre.z + 100), margin: 4)
        if let trade = plan.trains, let one = SceneTree.find(trade.pattern, from: entity) {
            pattern = try Spawn.copy(of: one)
        }
        try raise()
        try Combatant(entity).arm(
            .init(
                side: UInt32(side), health: UInt32(health), armour: UInt32(armour), damage: UInt32(damage),
                cooldown: cooldown, range: range, structure: plan.half))
        Realm.of(side).enlist(self)
    }

    override func onDestroy() throws {
        Realm.of(side).dismiss(self)
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Combatant(entity).state.isAlive else {
            // And its obstacle with it: the way is open.
            Realm.of(side).bury(self)
            try Spawn.destroy(entity)
            return
        }
        if helping > 0 {
            built = min(built + min(helping, Building.hands), plan.labour)
            helping = 0
            try raise()
            if isDone { Realm.of(side).say("\(plan.name) finished") }
        }
        try seeOff()
        guard queued > 0, let trade = plan.trains else { return }
        training += 1
        if training >= trade.time {
            training = 0
            queued -= 1
            try send()
        }
    }

    /// A fixed step of one worker's labour.
    func labour() { helping += 1 }

    /// One more in the queue, paid for by who asked.
    func enrol() { queued += 1 }

    func gather(at point: Vec3) { rally = point }

    /// The shell as far out of the ground as it is built, and no scaffold round one that is done.
    private func raise() throws {
        guard let shell, let scaffold else { return }
        let sunk = (progress - 1) * plan.height
        try Placement(shell, in: world).setPosition(Vec3(x: 0, y: sunk, z: 0))
        try SceneTree.setVisible(scaffold, !isDone)
    }

    /// Who is trained steps out on the side of the rally point.
    private func send() throws {
        guard let pattern else { return }
        let door = ground.edge(toward: rally, margin: 1.5)
        let floor = try Ground.under(door) ?? door
        leaving = try pattern.instantiate(
            at: Pose(position: Vec3(x: floor.x, y: floor.y + Gait.middle, z: floor.z)))
        trained += 1
    }

    /// Whoever came out in the last step is armed now, and goes to a place of their own by the rally point,
    /// fighting whom they meet: each a little further round it than the one before.
    private func seeOff() throws {
        guard let one = leaving else { return }
        leaving = nil
        let place = Spread.place(trained % 40, round: rally, spacing: 1.3)
        try Combatant.order([Combatant(one)], .attackMove(to: place))
    }
}
