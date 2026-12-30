// SPDX-License-Identifier: MIT
// Realm.swift — what one side has: its stock, its units, its buildings, and what it was last told.
// Everyone reports here for themselves, those the map was made with and those made since.

import CyberdyneKit

/// What is gathered.
enum Goods: String, CaseIterable {
    case gold
    case wood
}

/// So much gold and so much wood: a stock, or a price.
struct Stock: Equatable {
    var gold = 0
    var wood = 0

    subscript(_ goods: Goods) -> Int {
        get { goods == .gold ? gold : wood }
        set {
            switch goods {
            case .gold: gold = newValue
            case .wood: wood = newValue
            }
        }
    }

    /// The first of the goods there is too little of for `price`.
    func lacks(for price: Stock) -> Goods? {
        Goods.allCases.first { self[$0] < price[$0] }
    }

    /// As it is read: "100 gold, 50 wood".
    var words: String {
        Goods.allCases.filter { self[$0] > 0 }.map { "\(self[$0]) \($0.rawValue)" }.joined(separator: ", ")
    }
}

extension Archive {
    mutating func keep(_ stock: inout Stock) throws {
        try keep(&stock.gold)
        try keep(&stock.wood)
    }
}

final class Realm {
    let side: Int
    /// The most units a side has, those in training counted.
    static let limit = 300

    private(set) var stock = Stock(gold: 300, wood: 300) { didSet { counted?(stock) } }
    /// What its workers brought home, and what it paid, since the start.
    private(set) var gathered = Stock()
    private(set) var spent = Stock()
    /// How many units its buildings trained.
    var trained = 0
    /// Told of the stock whenever it changes.
    var counted: ((Stock) -> Void)?
    /// And of where one of its own was hurt.
    var wounded: ((Vec3) -> Void)?
    /// In the order they came, which is the same in every run.
    private(set) var soldiers: [Entity] = []
    private(set) var workers: [Worker] = []
    private(set) var buildings: [Building] = []
    /// How many units and buildings it has lost in battle.
    private(set) var fallen = 0
    private var workersByEntity: [Entity: Worker] = [:]
    /// What its units and buildings are copies of, by the pattern's name.
    private var patterns: [String: Prefab] = [:]
    /// What the player was last told, and how many times that was.
    private(set) var word = ""
    private(set) var told = 0

    // The simulation is one thread's, and so is this.
    nonisolated(unsafe) private static var sides: [Int: Realm] = [:]

    private init(_ side: Int) { self.side = side }

    static func of(_ side: Int) -> Realm {
        if let known = sides[side] { return known }
        let made = Realm(side)
        sides[side] = made
        return made
    }

    /// The team that `side` is in the fog of war, whose teams begin at one.
    static func team(_ side: Int) -> UInt32 { UInt32(side) + 1 }

    /// The colour of its health bars, red, green and blue.
    static func colour(of side: Int) -> UInt32 { side == 0 ? 0x3C96FF : 0xF03C28 }

    /// What `side`'s own of something is called on the map.
    static func name(_ thing: String, of side: Int) -> String { side == 0 ? thing : "Red \(thing)" }

    /// Every building of every side, for what may not stand in one.
    static var everyBuilding: [Building] {
        sides.keys.sorted().flatMap { sides[$0]?.buildings ?? [] }
    }

    /// The sides that are not `side`.
    static func enemies(of side: Int) -> [Realm] {
        sides.keys.sorted().filter { $0 != side }.compactMap { sides[$0] }
    }

    /// Everyone of every side.
    static var everyone: [Entity] {
        sides.keys.sorted().flatMap { sides[$0]?.units ?? [] }
    }

    /// Forgets every side: the game is over, and another may start in the same process.
    static func disband() {
        sides = [:]
    }

    var units: [Entity] { soldiers + workers.map(\.entity) }
    var population: Int { soldiers.count + workers.count }
    /// Units paid for that are not there yet.
    var expected: Int { buildings.reduce(0) { $0 + $1.queued } }

    /// Whether it is still in the match: it has a building that trains somebody.
    var stands: Bool { buildings.contains { $0.isDone && !$0.plan.trains.isEmpty } }

    /// Whether somebody fights for it, or could if it gathered all of `left`. A purse too large does no harm here,
    /// one too small would end a match that is not over.
    func canFight(gathering left: Stock) -> Bool {
        let schools = buildings.filter { $0.plan == .barracks }
        if !soldiers.isEmpty || schools.contains(where: { $0.queued > 0 }) { return true }
        var purse = stock
        for goods in Goods.allCases {
            purse[goods] += workers.reduce(gathers ? left[goods] : 0) { $0 + $1.load[goods] }
        }
        let prices = schools.isEmpty ? [Plan.barracks.price] : schools.flatMap(\.courses).map(\.price)
        return prices.contains { purse.lacks(for: $0) == nil }
    }

    /// Whether it has a worker, or can have one.
    private var gathers: Bool {
        !workers.isEmpty
            || buildings.contains {
                $0.plan == .keep && ($0.queued > 0 || $0.courses.contains { stock.lacks(for: $0.price) == nil })
            }
    }

    /// What to copy for one more `thing`, looked for beside `entity` on the map. Found once: who it is a copy
    /// of may be a unit, and that one may fall.
    func pattern(of thing: String, beside entity: Entity) throws -> Prefab? {
        if let known = patterns[thing] { return known }
        guard let node = SceneTree.find("../\(Realm.name(thing, of: side))", from: entity) else { return nil }
        let found = try Spawn.copy(of: node)
        patterns[thing] = found
        return found
    }

    /// Its lists are of the same units and buildings again when a match is gone on with, in the order they had.
    func keep(in archive: inout Archive) throws {
        try archive.keep(&stock)
        try archive.keep(&gathered)
        try archive.keep(&spent)
        try archive.keep(&trained)
        let (soldiers, workers, buildings) = (self.soldiers, self.workers, self.buildings)
        try archive.keep(&self.soldiers)
        try archive.keep(&self.workers, among: workers)
        try archive.keep(&self.buildings, among: buildings)
        let leaving = Session.leaving
        guard Set(soldiers).subtracting(leaving) == Set(self.soldiers),
            Set(workers.map(\.entity)).subtracting(leaving) == Set(self.workers.map(\.entity)),
            Set(buildings.map(\.entity)).subtracting(leaving) == Set(self.buildings.map(\.entity))
        else { throw Archive.Spoilt() }
        try archive.keep(&fallen)
        try archive.keep(&word)
        try archive.keep(&told)
    }

    func enlist(_ soldier: Entity) { soldiers.append(soldier) }
    func dismiss(_ soldier: Entity) { soldiers.removeAll { $0 == soldier } }
    func enlist(_ worker: Worker) {
        workers.append(worker)
        workersByEntity[worker.entity] = worker
    }
    func dismiss(_ worker: Worker) {
        workers.removeAll { $0 === worker }
        workersByEntity[worker.entity] = nil
    }
    func enlist(_ building: Building) { buildings.append(building) }
    func dismiss(_ building: Building) { buildings.removeAll { $0 === building } }

    // Who falls is out of its lists at once, so that nobody is asked for who is not there.
    func bury(_ soldier: Entity) {
        dismiss(soldier)
        fallen += 1
    }
    func bury(_ worker: Worker) {
        dismiss(worker)
        fallen += 1
    }
    func bury(_ building: Building) {
        dismiss(building)
        fallen += 1
        say("\(building.plan.name) destroyed")
    }

    func worker(_ entity: Entity) -> Worker? { workersByEntity[entity] }
    func building(_ entity: Entity) -> Building? { buildings.first { $0.entity == entity } }
    /// The one that `hit` is on: its roof may be a node of its own.
    func building(under hit: Physics.Hit) -> Building? {
        building(hit.entity) ?? buildings.first { $0.ground.distance(to: hit.point) == 0 }
    }

    /// The nearest place to bank what is carried at `point`.
    func store(near point: Vec3) -> Building? {
        buildings.filter { $0.isDone && $0.plan.stores }
            .min { $0.ground.distance(to: point) < $1.ground.distance(to: point) }
    }

    /// Puts what a worker brought into the stock.
    func bank(_ load: Stock) {
        for goods in Goods.allCases {
            stock[goods] += load[goods]
            gathered[goods] += load[goods]
        }
    }

    func say(_ word: String) {
        self.word = word
        told += 1
    }

    /// Takes `price` from the stock, or says what is lacking for `what` and takes nothing.
    func pay(_ price: Stock, for what: String) -> Bool {
        if let lack = stock.lacks(for: price) {
            say("Not enough \(lack.rawValue) for \(what): it takes \(price[lack]), and there is \(stock[lack])")
            return false
        }
        for goods in Goods.allCases {
            stock[goods] -= price[goods]
            spent[goods] += price[goods]
        }
        return true
    }
}
