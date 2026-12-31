// SPDX-License-Identifier: MIT
// Building.swift — one building: the labour it still takes to stand, and then whom it trains.

import CyberdyneKit

/// Who a building trains.
enum Trade: Int, CaseIterable {
    case worker
    case soldier
    case archer

    var name: String {
        switch self {
        case .worker: return "worker"
        case .soldier: return "soldier"
        case .archer: return "archer"
        }
    }
    /// What it looks like.
    var rig: Rig { self == .worker ? .worker : self == .archer ? .archer : .swordsman }
    /// With its article.
    var one: String { (self == .archer ? "an " : "a ") + name }
    /// What the node of the map that they are copies of is called; `Realm.name` has whose.
    var pattern: String { name.prefix(1).uppercased() + name.dropFirst() }
}

/// What it takes to train one, in goods and in fixed steps.
struct Course: Equatable {
    var trade: Trade
    var price: Stock
    var time: Int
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
    /// Metres from its node to its top. The node of a keep and of a tower is in the middle.
    var top: Float {
        switch self {
        case .keep: return 3.2
        case .tower: return 3.8
        case .barracks, .storehouse: return height
        }
    }
    /// Fixed steps one worker takes to build it.
    var labour: Int { self == .barracks ? 2400 : 1500 }
    var stores: Bool { self == .keep || self == .storehouse }
    var trains: [Trade] {
        switch self {
        case .keep: return [.worker]
        case .barracks: return [.soldier, .archer]
        case .storehouse, .tower: return []
        }
    }
}

@Behaviour(name: "Building", schema: 1)
final class Building: Behaviour, Keeper {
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
    /// Metres a second its arrows fly, how high of how far, and the metres above its node they leave from.
    @Export(range: 0...100) var arrowSpeed: Float = 16
    @Export(range: 0...2) var arrowArc: Float = 0.4
    @Export(range: 0...30) var bows: Float = 3.2

    /// What a worker or a soldier takes, whichever it trains, and what an archer does. Times are in fixed
    /// steps.
    @Export(range: 0...10000) var unitGold: Int = 60
    @Export(range: 0...10000) var unitWood: Int = 20
    @Export(range: 1...100000) var unitTime: Int = 240
    @Export(range: 0...10000) var archerGold: Int = 40
    @Export(range: 0...10000) var archerWood: Int = 50
    @Export(range: 1...100000) var archerTime: Int = 280

    /// The most it trains one after another.
    static let queue = 8
    /// The most who are of use at a site at once.
    private static let hands = 6
    /// Of its health, what a building has when its first stone is laid.
    private static let least: Float = 0.1
    /// Metres it sees over the ground round it.
    private static let sight: Int32 = 14

    /// What rises, and what stands round it meanwhile. The one on the map has neither.
    private var shell: Entity?
    private var scaffold: Entity?

    private(set) var plan = Plan.keep
    private(set) var ground = Footprint(centre: Vec3(), half: Vec2())
    /// Where those trained go.
    private(set) var rally = Vec3()
    private var helping = 0
    private var wounds = Wounds()
    private var training = 0
    /// Those who wait, the first of them in training.
    private var waiting: [Trade] = []
    /// Who came out in the last step.
    private var leaving: Entity?

    /// The one on the map has nothing to build; the ones a player puts up have a shell to raise.
    var isDone: Bool { shell == nil || built >= plan.labour }
    var progress: Float { isDone ? 1 : Float(built) / Float(plan.labour) }
    /// How far the first in the queue is.
    var schooling: Float { waiting.first.map { Float(training) / Float(course(of: $0).time) } ?? 0 }
    /// Whom it trains, and for how much.
    var courses: [Course] { plan.trains.map(course) }
    /// What is seen of it, to outline.
    var look: Entity { shell ?? entity }

    override func onReady() throws {
        plan = Plan(rawValue: kind) ?? .keep
        shell = SceneTree.find("Shell", from: entity)
        scaffold = SceneTree.find("Scaffold", from: entity)
        ground = Footprint(centre: try Placement(entity, in: world).position(), half: plan.half)
        let away: Float = side == 0 ? 100 : -100
        rally = ground.edge(toward: Vec3(x: ground.centre.x, y: 0, z: ground.centre.z + away), margin: 4)
        try raise()
        try arm()
        try FogOfWar.setVision(
            .init(team: Realm.team(side), revealRadius: Fixed(Building.sight), leavesGhost: true), of: entity)
        Realm.of(side).enlist(self)
        Session.enter(self)
    }

    func keep(in archive: inout Archive) throws {
        try archive.keep(&rally)
        try archive.keep(&helping)
        try wounds.keep(in: &archive)
        try archive.keep(&training)
        try archive.keep(&waiting, blank: .worker) { try $0.keep(&$1) }
        try archive.keep(&leaving)
    }

    private func arm() throws {
        let arrow = SceneTree.find("../Arrow", from: entity)
        let shot = Combatant.Projectile(speed: arrowSpeed, arc: arrowArc, rise: bows, look: arrow)
        try Combatant(entity).arm(
            .init(
                side: UInt32(side), health: UInt32(health), armour: UInt32(armour), damage: UInt32(damage),
                cooldown: cooldown, range: range, structure: plan.half, height: plan.top,
                projectile: damage > 0 ? shot : nil))
        if !isDone { try Combatant(entity).setHealth(sound(at: built)) }
    }

    /// The health of one that nobody hurt, when `labour` of its labour is done.
    private func sound(at labour: Int) -> UInt32 {
        let done = Float(labour) / Float(plan.labour)
        return UInt32(max(Float(health) * (Building.least + (1 - Building.least) * done), 1))
    }

    private func course(of trade: Trade) -> Course {
        trade == .archer
            ? Course(trade: trade, price: Stock(gold: archerGold, wood: archerWood), time: archerTime)
            : Course(trade: trade, price: Stock(gold: unitGold, wood: unitWood), time: unitTime)
    }

    override func onDestroy() throws {
        Session.leave(self)
        Realm.of(side).dismiss(self)
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        let state = try Combatant(entity).state
        Soundscape.strike(state, shooting: true, at: ground.centre, of: side)
        wounds.feel(state, of: entity, at: ground.centre, side: side)
        guard state.isAlive else {
            Soundscape.hear(.raze, at: ground.centre, of: side)
            // And its obstacle with it: the way is open.
            Realm.of(side).bury(self)
            try Spawn.destroy(entity)
            return
        }
        if helping > 0 { try build(from: state.health) }
        try seeOff()
        guard let trade = waiting.first else { return }
        training += 1
        if training >= course(of: trade).time {
            training = 0
            waiting.removeFirst()
            queued = waiting.count
            try send(trade)
        }
    }

    /// What was done to it in this step. It is that much sounder, and no harm it took is mended.
    private func build(from health: UInt32) throws {
        let before = sound(at: built)
        built = min(built + min(helping, Building.hands), plan.labour)
        helping = 0
        try Combatant(entity).setHealth(health + sound(at: built) - before)
        try raise()
        guard isDone else { return }
        Realm.of(side).say("\(plan.name) finished")
        Soundscape.hear(.finished, at: ground.centre, of: side)
    }

    /// A fixed step of one worker's labour.
    func labour() { helping += 1 }

    /// One more in the queue, paid for by who asked.
    func enrol(_ trade: Trade) {
        waiting.append(trade)
        queued = waiting.count
    }

    func gather(at point: Vec3) { rally = point }

    /// The shell as far out of the ground as it is built, and no scaffold round one that is done.
    private func raise() throws {
        guard let shell, let scaffold else { return }
        let sunk = (progress - 1) * plan.height
        try Placement(shell, in: world).setPosition(Vec3(x: 0, y: sunk, z: 0))
        try SceneTree.setVisible(scaffold, !isDone)
    }

    /// Who is trained steps out on the side of the rally point.
    private func send(_ trade: Trade) throws {
        let realm = Realm.of(side)
        guard let pattern = try realm.pattern(of: trade.pattern, beside: entity) else { return }
        let door = ground.edge(toward: rally, margin: 1.5)
        let floor = try Ground.under(door) ?? door
        let one = try pattern.instantiate(
            at: Pose(position: Vec3(x: floor.x, y: floor.y + Gait.middle, z: floor.z)))
        // The pattern may be one that is there only to be copied.
        try SceneTree.setEnabled(one, true)
        try SceneTree.setVisible(one, true)
        leaving = one
        trained += 1
        realm.trained += 1
        Soundscape.hear(.trained, at: floor, of: side)
    }

    /// Whoever came out in the last step is armed now, and goes to a place of their own by the rally point,
    /// fighting whom they meet: each a little further round it than the one before.
    private func seeOff() throws {
        guard let one = leaving else { return }
        leaving = nil
        let place = Spread.place(trained % 40, round: rally, spacing: 1.3, mirrored: side == 1)
        try Combatant.order([Combatant(one)], .attackMove(to: place))
    }
}
