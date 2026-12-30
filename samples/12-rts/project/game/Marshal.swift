// SPDX-License-Identifier: MIT
// Marshal.swift — the opponent's army: it musters before the keep, sees off who comes near, goes out when it is
// large enough, and comes back when it meets more than it can take.

import CyberdyneKit

struct Marshal {
    enum Posture: Int {
        case muster
        case defend
        case attack
        case retreat
    }

    /// One of the army, where it stands, and whether it has nothing to do.
    private struct Man {
        let entity: Entity
        let place: Vec3
        let isIdle: Bool
    }

    /// Metres round a building in which an enemy is one to see off, and round the first of an attack in which
    /// both sides are counted.
    private static let threat: Float = 24
    private static let field: Float = 18
    /// Metres before the keep that the army musters at, and from there that count as being there.
    private static let front: Float = 17
    private static let camp: Float = 14
    /// Metres before the keep that they stand together at, and how many times their number makes them do so.
    private static let shelter: Float = 7
    private static let odds: Float = 1.5
    /// Metres that a goal has to move before anybody is sent there again.
    private static let drift: Float = 5
    /// Fixed steps after which a retreat is over, whoever is home.
    private static let regrouping = 900

    private let realm: Realm
    private let extent: Float
    private(set) var posture = Posture.muster
    /// Those out on an attack, and what everyone was last told. Only looked up in, never gone through.
    private var out: Set<Entity> = []
    private var goals: [Entity: Vec3] = [:]
    private var since = 0
    /// Attacks that failed: the next is larger.
    private var lessons = 0
    private var scout: Entity?
    private var scouted = 0
    /// Where a scout has been sent already.
    private var tried: [Int] = []

    init(_ realm: Realm, extent: Float) {
        self.realm = realm
        self.extent = extent
    }

    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&posture)
        var out = self.out.sorted { $0.bits < $1.bits }
        try archive.keep(&out)
        self.out = Set(out)
        try archive.keep(&goals, blank: Vec3()) { try $0.keep(&$1) }
        try archive.keep(&since)
        try archive.keep(&lessons)
        try archive.keep(&scout)
        try archive.keep(&scouted)
        try archive.keep(&tried)
    }

    private var home: Vec3 {
        let keep = realm.buildings.first { $0.plan == .keep } ?? realm.buildings.first
        return keep?.ground.centre ?? Vec3(x: extent / 2, y: 0, z: extent / 2)
    }
    private var camp: Vec3 { home.toward(Vec3(x: extent / 2, y: 0, z: extent / 2), Marshal.front) }

    /// Where the keep and its towers stand round.
    private var wall: Vec3 { home.toward(Vec3(x: extent / 2, y: 0, z: extent / 2), Marshal.shelter) }

    private mutating func turn(to next: Posture, at now: Int) {
        guard posture != next else { return }
        posture = next
        since = now
    }

    // --- A thought -------------------------------------------------------------------------------

    mutating func think(_ temper: Temper, _ known: Sightings, _ dice: inout Dice, at now: Int) throws -> [Order] {
        let world = Runtime.world
        let men = try realm.soldiers.filter { $0 != scout }.map { one in
            Man(
                entity: one, place: try Placement(one, in: world).position(),
                isIdle: (try? Combatant(one).state.stance) == .idle)
        }
        let gone = men.filter { out.contains($0.entity) }
        let here = men.filter { !out.contains($0.entity) }
        if gone.isEmpty {
            out = []
            // Nobody came back to be told to: that attack failed too.
            if posture == .attack {
                lessons += 1
                turn(to: .muster, at: now)
            }
        }
        let attack = try gone.isEmpty
            ? sally(here, temper, known, &dice, at: now) : press(gone, here, temper, known, &dice, at: now)
        return rally() + attack + guardHome(here.filter { !out.contains($0.entity) }, known, at: now)
    }

    /// Whom the barracks train gather at the camp.
    private func rally() -> [Order] {
        let camp = self.camp
        return realm.buildings
            .filter { $0.plan == .barracks && $0.isDone && $0.rally.away(from: camp) > 1 }
            .map { .rally($0, camp) }
    }

    /// Those at home see off whoever comes near, and wait at the camp otherwise.
    private mutating func guardHome(_ men: [Man], _ known: Sightings, at now: Int) -> [Order] {
        let near = known.units.filter { enemy in
            now - enemy.tick <= Sightings.fresh
                && realm.buildings.contains { $0.ground.distance(to: enemy.place) <= Marshal.threat }
        }
        // Who fights before who does not, and then the nearest to the keep.
        let home = self.home
        let first = near.enumerated().min {
            (($0.element.fights ? 0 : 1), $0.element.place.away(from: home), $0.offset)
                < (($1.element.fights ? 0 : 1), $1.element.place.away(from: home), $1.offset)
        }
        guard let enemy = first?.element else {
            if posture == .defend { turn(to: .muster, at: now) }
            return send(men, to: camp) { .attackMove(to: $0) }
        }
        if out.isEmpty, posture != .retreat { turn(to: .defend, at: now) }
        // One by one they would fall one by one: against many they stand together, where the towers shoot.
        let theirs = known.strength(round: enemy.place, within: Marshal.field, at: now)
        let few = Float(theirs) > Marshal.odds * Float(men.count)
        return send(men, to: few ? wall : enemy.place) { .attackMove(to: $0) }
    }

    /// Goes out, when it is large enough or has waited long enough, and knows where to: with half
    /// of what it wants once its patience is over, and with whom it has after that time again. Two that waited for
    /// an army that nothing is left to pay for would wait for ever.
    private mutating func sally(
        _ men: [Man], _ temper: Temper, _ known: Sightings, _ dice: inout Dice, at now: Int
    ) throws -> [Order] {
        let camp = self.camp
        let ready = men.filter { $0.place.away(from: camp) <= Marshal.camp }.count
        if posture == .retreat {
            guard ready * 4 >= men.count * 3 || now - since > Marshal.regrouping else { return [] }
            turn(to: .muster, at: now)
        }
        guard posture == .muster else { return [] }
        let wanted = min(temper.army + lessons * temper.army / 3, Realm.limit / 2)
        let full = realm.population >= Realm.limit
        let waited = now - since
        let tired = waited > temper.patience && ready * 2 >= wanted || waited > 2 * temper.patience && ready > 0
        guard ready >= wanted || full || tired else { return [] }
        guard let place = try target(from: camp, known, &dice) else { return [] }
        turn(to: .attack, at: now)
        out = Set(men.map(\.entity))
        return send(men, to: place) { .attackMove(to: $0) }
    }

    /// An attack goes on to the next building, is joined by those who came since, or turns back.
    private mutating func press(
        _ men: [Man], _ others: [Man], _ temper: Temper, _ known: Sightings, _ dice: inout Dice, at now: Int
    ) throws -> [Order] {
        guard let one = men.first else { return [] }
        guard let place = try target(from: one.place, known, &dice) else { return [] }
        let head = men.enumerated().min {
            ($0.element.place.away(from: place), $0.offset) < ($1.element.place.away(from: place), $1.offset)
        }?.element ?? one
        let ours = men.filter { $0.place.away(from: head.place) <= Marshal.field }.count
        let theirs = known.strength(round: head.place, within: Marshal.field, at: now)
        if theirs >= 4, Float(theirs) > temper.nerve * Float(ours) {
            lessons += 1
            out = []
            turn(to: .retreat, at: now)
            return send(men, to: camp) { .move(to: $0) }
        }
        var going = men
        if others.count >= max(6, temper.army / 3) {
            out.formUnion(others.map(\.entity))
            going += others
        }
        return send(going, to: place) { .attackMove(to: $0) }
    }

    /// The nearest building it knows of, from its near side; or while it knows none, a place it has not seen.
    private mutating func target(from point: Vec3, _ known: Sightings, _ dice: inout Dice) throws -> Vec3? {
        let nearest = known.posts.enumerated().min {
            ($0.element.ground.distance(to: point), $0.offset) < ($1.element.ground.distance(to: point), $1.offset)
        }
        if let post = nearest?.element { return post.ground.edge(toward: point, margin: 2) }
        return try unseen(&dice)
    }

    /// Tells those of `men` who were told something else, or who stopped short of it.
    private mutating func send(_ men: [Man], to place: Vec3, _ how: (Vec3) -> Combatant.Order) -> [Order] {
        // As wide as they stand when they are there.
        let crowd = 3 + 1.3 * Float(men.count).squareRoot()
        let sent = men.filter { man in
            guard let goal = goals[man.entity], goal.away(from: place) <= Marshal.drift else { return true }
            return man.isIdle && man.place.away(from: place) > crowd
        }
        guard !sent.isEmpty else { return [] }
        sent.forEach { goals[$0.entity] = place }
        return [.command(sent.map(\.entity), how(place))]
    }

    // --- Scouts ----------------------------------------------------------------------------------

    /// One who goes to see what is there, until it has seen the enemy's base; and again after a while.
    mutating func look(_ temper: Temper, _ known: Sightings, _ dice: inout Dice, at now: Int) throws -> [Order] {
        if let one = scout, !realm.soldiers.contains(one) { scout = nil }
        if let one = scout {
            guard try [.idle, nil].contains(Combatant(one).state.stance) else { return [] }
            guard known.posts.isEmpty else {
                scout = nil
                return []
            }
        } else {
            guard scouted == 0 || now - scouted > temper.scouting,
                let one = realm.soldiers.first(where: { !out.contains($0) })
            else { return [] }
            scout = one
            scouted = now
        }
        guard let one = scout, let place = try unseen(&dice) else { return [] }
        goals[one] = place
        return [.command([one], .move(to: place))]
    }

    /// The middle of a part of the map that its side has not seen: rather a far one, as nobody makes camp beside
    /// another. When all have been tried, any.
    private mutating func unseen(_ dice: inout Dice) throws -> Vec3? {
        let across = 8
        let size = extent / Float(across)
        let team = Realm.team(realm.side)
        let home = self.home
        var best: (cell: Int, place: Vec3, worth: Float)?
        for cell in 0..<(across * across) where !tried.contains(cell) {
            let flat = Vec3(
                x: (Float(cell % across) + 0.5) * size, y: 0, z: (Float(cell / across) + 0.5) * size)
            guard try FogOfWar.cell(team: team, at: flat.onMap) == .unexplored else { continue }
            let worth = flat.away(from: home) + Float(dice.roll(24))
            if worth > best?.worth ?? -1 { best = (cell, flat, worth) }
        }
        guard let best else {
            tried = []
            let cell = dice.roll(across * across)
            return try Ground.under(
                Vec3(x: (Float(cell % across) + 0.5) * size, y: 0, z: (Float(cell / across) + 0.5) * size))
        }
        tried.append(best.cell)
        return try Ground.under(best.place)
    }
}
