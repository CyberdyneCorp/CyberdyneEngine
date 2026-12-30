// SPDX-License-Identifier: MIT
// Worker.swift — one who gathers and builds. Told once, it goes on by itself: to the source, back with
// the load to the nearest place that stores it, and to the source again until there is none left near.

import CyberdyneKit

@Behaviour(name: "Worker", schema: 1)
final class Worker: Behaviour, Keeper {
    @Export(range: 0...12) var speed: Float = 4.5
    /// Whose it is.
    @Export(range: 0...7) var side: Int = 0
    /// What it can take. It does not fight.
    @Export(range: 1...10000) var health: Int = 30
    /// What it has on its back, and how much it has brought home of either.
    @Export var gold: Int = 0
    @Export var wood: Int = 0
    @Export var banked: Int = 0

    @Node("Gold") var goldLoad: Entity?
    @Node("Wood") var woodLoad: Entity?

    private enum Task {
        case none
        /// Gathers these goods: from the source it has a seat at, or else from the next one near `point`.
        case gather(Goods, near: Vec3)
        /// Builds that, from its own place round it: so far of the way, from 0 to 1.
        case build(Entity, place: Float)
        /// Banks what it carries.
        case bring
    }

    /// The most it carries, and the fixed steps it takes to gather it.
    static let most = 10
    static let labour = 150
    /// Metres from which it works at a source or a building, and hands its load over.
    private static let reach: Float = 1.7
    private static let handing: Float = 2.2
    /// And from its own place there.
    private static let near: Float = 0.6
    /// Metres it sees over the ground round it.
    private static let eyes: Int32 = 9
    /// Metres it looks around for the next source when its own is worked out.
    private static let sight: Float = 40
    /// Fixed steps from one stroke of its pick, axe or hammer to the next.
    private static let stroke = 50
    /// Fixed steps after which one who should be there and is not is sent again.
    private static let patience = 90

    private var gait: Gait?
    private var wounds = Wounds()
    private var task = Task.none
    private var place: (source: Source, seat: Int)?
    private var worked = 0
    /// What it was seen at in this step.
    private var doing = Doing.nothing
    /// Where it was last sent, and the fixed steps since.
    private var goal: Vec3?
    private var walked = 0
    private var tries = 0

    var isIdle: Bool {
        if case .none = task { return true }
        return false
    }

    /// What it gathers, and where; and what it builds.
    var gathers: Goods? {
        if case .gather(let goods, _) = task { return goods }
        return nil
    }
    var source: Source? { place?.source }
    var builds: Entity? {
        if case .build(let site, _) = task { return site }
        return nil
    }

    override func onReady() throws {
        gait = try Gait(entity, as: .worker, in: world, speed: speed)
        try Combatant(entity).arm(.init(side: UInt32(side), health: UInt32(health)))
        try FogOfWar.setVision(
            .init(team: Realm.team(side), revealRadius: Fixed(Worker.eyes)), of: entity)
        Realm.of(side).enlist(self)
        Session.enter(self)
    }

    override func onDestroy() throws {
        Session.leave(self)
        rise()
        Realm.of(side).dismiss(self)
    }

    func keep(in archive: inout Archive) throws {
        try gait?.keep(in: &archive)
        try wounds.keep(in: &archive)
        try keepTask(in: &archive)
        var (source, seat) = (place?.source, place?.seat ?? 0)
        try archive.keep(&source, among: Source.everKnown)
        try archive.keep(&seat)
        if archive.isReading { place = source.map { ($0, seat) } }
        try archive.keep(&worked)
        try archive.keep(&goal)
        try archive.keep(&walked)
        try archive.keep(&tries)
    }

    private func keepTask(in archive: inout Archive) throws {
        var (kind, goods, point, site, part) = (0, Goods.gold, Vec3(), Entity.null, Float(0))
        switch task {
        case .none: break
        case .gather(let wanted, let near): (kind, goods, point) = (1, wanted, near)
        case .build(let entity, let place): (kind, site, part) = (2, entity, place)
        case .bring: kind = 3
        }
        try archive.keep(&kind)
        try archive.keep(&goods)
        try archive.keep(&point)
        try archive.keep(&site)
        try archive.keep(&part)
        guard archive.isReading else { return }
        switch kind {
        case 0: task = .none
        case 1: task = .gather(goods, near: point)
        case 2: task = .build(site, place: part)
        case 3: task = .bring
        default: throw Archive.Spoilt()
        }
    }

    // --- Orders ----------------------------------------------------------------------------------

    /// Drops what it was at. The Commander sends it wherever it goes next.
    func stand() throws {
        try begin(.none)
    }

    /// One at work passes through others, or the first army that stood across the way to the mine would stop
    /// it: whoever walks a path of their own avoids others, and does not go round a crowd of them.
    private func begin(_ next: Task) throws {
        rise()
        goal = nil
        let wasIdle = isIdle
        task = next
        if isIdle != wasIdle { try gait?.mind(others: isIdle) }
    }

    func gather(at source: Source) throws {
        try begin(.gather(source.goods, near: source.ground.centre))
        if let seat = source.sit(near: position) { place = (source, seat) }
    }

    func unload() throws {
        try begin(.bring)
    }

    func build(_ site: Entity, from place: Float) throws {
        try begin(.build(site, place: place))
    }

    // --- Work ------------------------------------------------------------------------------------

    var position: Vec3 { gait?.position ?? Vec3() }
    var load: Stock { Stock(gold: gold, wood: wood) }
    var carries: Bool { load != Stock() }

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        let state = try Combatant(entity).state
        wounds.feel(state, of: entity, at: position, side: side)
        guard state.isAlive else {
            Soundscape.hear(.fall, at: position, of: side)
            Realm.of(side).bury(self)
            if let gait { try Fallen.leave(.worker, of: side, at: gait.pose, beside: entity) }
            try Spawn.destroy(entity)
            return
        }
        doing = .nothing
        let facing = try work()
        try gait?.step(delta, facing: facing, doing)
    }

    /// One step of its task, and what it faces while it stands at it.
    private func work() throws -> Vec3? {
        switch task {
        case .none: return nil
        case .build(let site, let place): return try build(at: site, from: place)
        case .gather(let wanted, let near):
            return carries ? try bring() : try dig(wanted, near)
        case .bring:
            guard carries else {
                try halt()
                return nil
            }
            return try bring()
        }
    }

    private func dig(_ wanted: Goods, _ near: Vec3) throws -> Vec3? {
        if let place, place.source.amount == 0 { rise() }
        if place == nil {
            guard let next = try Source.nearest(wanted, to: near, within: Worker.sight, for: side),
                let seat = next.sit(near: position)
            else {
                try halt()
                return nil
            }
            place = (next, seat)
            goal = nil
        }
        guard let place else { return nil }
        let source = place.source
        let seat = source.seat(place.seat + tries)
        guard try arrive(at: source.ground, within: Worker.reach, by: seat) else { return nil }
        worked += 1
        strike(wanted == .gold ? .dig : .chop, wanted == .gold ? .dig : .chop)
        if worked >= Worker.labour {
            worked = 0
            tries = 0
            var taken = Stock()
            taken[wanted] = try source.take(Worker.most)
            try carry(taken)
            goal = nil
        }
        return source.ground.centre
    }

    private func bring() throws -> Vec3? {
        let realm = Realm.of(side)
        guard let store = realm.store(near: position) else {
            try halt()
            return nil
        }
        let door = store.ground.edge(toward: place?.source.ground.centre ?? position, margin: 1.4)
        let way = tries == 0 ? door : store.ground.around(Float(tries) * 0.29, margin: 1.4)
        if store.ground.distance(to: position) <= Worker.handing {
            realm.bank(load)
            banked += load.gold + load.wood
            try carry(Stock())
            tries = 0
            goal = nil
        } else {
            _ = try arrive(at: store.ground, within: 0, by: way)
        }
        return nil
    }

    private func build(at entity: Entity, from place: Float) throws -> Vec3? {
        guard let site = Realm.of(side).building(entity) else {
            // One just placed reports in the next step; one that never does is gone.
            walked += 1
            if walked > Worker.patience { try stand() }
            return nil
        }
        guard !site.isDone else {
            try halt()
            return nil
        }
        let way = site.ground.around(place + Float(tries) * 0.29, margin: 1.2)
        guard try arrive(at: site.ground, within: Worker.reach, by: way) else { return nil }
        site.labour()
        worked += 1
        strike(.hammer, .hammer)
        return site.ground.centre
    }

    /// Once in every few steps of its work, and heard as the tool comes down: in the middle.
    private func strike(_ act: Act, _ noise: Noise) {
        doing = .strokes(act, begins: worked % Worker.stroke == 1)
        if worked % Worker.stroke == Worker.stroke / 2 { Soundscape.hear(noise, at: position, of: side) }
    }

    /// Whether it stands at `way`, or as near to it as it gets, within `reach` of `ground`. Sends it there
    /// when it does not.
    private func arrive(at ground: Footprint, within reach: Float, by way: Vec3) throws -> Bool {
        let away = Footprint(centre: way, half: Vec2()).distance(to: position)
        if away <= Worker.near, ground.distance(to: position) <= reach {
            if goal != nil { try NavAgent(entity).stop() }
            goal = nil
            return true
        }
        guard goal != nil else {
            goal = way
            walked = 0
            try NavAgent(entity).move(to: way)
            return false
        }
        walked += 1
        guard walked % Worker.patience == 0, try NavAgent(entity).state.status != .following else {
            return false
        }
        // No way leads there, so by another place.
        tries += 1
        goal = nil
        return false
    }

    private func carry(_ load: Stock) throws {
        gold = load.gold
        wood = load.wood
        if let goldLoad { try SceneTree.setVisible(goldLoad, gold > 0) }
        if let woodLoad { try SceneTree.setVisible(woodLoad, wood > 0) }
    }

    /// Nothing left to do.
    private func halt() throws {
        try stand()
        try NavAgent(entity).stop()
    }

    /// Gives its seat up.
    private func rise() {
        if let place { place.source.leave(place.seat) }
        place = nil
        worked = 0
        tries = 0
        walked = 0
    }
}
