// SPDX-License-Identifier: MIT
// Online.swift — the arena played online: a deathmatch of two to eight, through ABI 1.19's
// `Network`. The rules are the game's, and they run where the authority is — on the host:
//
//   each fixed step  every player's input the server applied last tick: a trigger pulled is a shot,
//                    tested against the players AS THAT PLAYER SAW THEM (`Network.hitscan(for:)`,
//                    lag compensated); a hit costs 25 health; at none the victim is down — out of
//                    play (`Network.setActive`), a death for it and a kill for the shooter, all in
//                    the replicated `Fighter` — and everyone is told (`Network.send`); three seconds
//                    later it stands at the next spawn, whole (`Network.respawn`)
//
// Every end reads the scores from the `Fighter` on each player's entity — replicated — and the kill
// feed from the events. What a player does with the mouse and the keys is Player.swift's; online it
// SUBMITS that intent and the engine moves the character (predicted on a client, reconciled with
// the server).

import CyberdyneKit

/// A player's standing in the match: replicated from the host to everyone.
@Component
struct Fighter {
    var health: Float = 100
    var kills: Float = 0
    var deaths: Float = 0
    /// 1 in play, 0 down.
    var alive: Float = 1
}

/// The match's rules and its event numbers.
enum Deathmatch {
    static let damage: Float = 25
    static let respawnSeconds: Float = 3
    /// `values`: the killer, the victim.
    static let killEvent: UInt32 = 1
    /// To the shooter: `values`: the victim, 1 for the shot that put it down.
    static let hitEvent: UInt32 = 2
    /// Where players stand, the host first: the open floor round the arena (host/arena.h).
    static let spawns: [Vec3] = [
        Vec3(x: 5, y: 0, z: 10), Vec3(x: -5, y: 0, z: 10), Vec3(x: 10, y: 0, z: -11),
        Vec3(x: -10, y: 0, z: -10), Vec3(x: 0, y: 0, z: -11), Vec3(x: 11, y: 0, z: 5),
        Vec3(x: -11, y: 0, z: 7), Vec3(x: 0, y: 0, z: 2),
    ]
}

/// The online half of the game. Offline, it is inert: `isOnline` is false and nothing is called.
final class OnlineMatch {
    private(set) var isOnline = false
    private let world: World
    private let fighter: ComponentType
    private let fields = FighterFields()
    /// Seconds until each downed player stands again, the server's.
    private var downFor: [Network.PlayerID: Float] = [:]
    private var respawns: Int = 0
    private var nextEvent: UInt64 = 1
    /// What the HUD shows: the last few kills, newest last.
    private(set) var feed: [String] = []
    /// A hit the server confirmed for this end's own shot: the HUD's marker.
    private(set) var confirmed: [(kill: Bool, at: UInt64)] = []

    init(world: World) throws {
        self.world = world
        fighter = try Components.register(Fighter.self, in: world)
        // WHAT TRAVELS: the standing, to everyone. Declared on every end, before hosting or
        // joining; an end that declared otherwise is refused at the join, by name.
        try? Network.replicate(
            fighter, in: world,
            fields: [.init("health"), .init("kills"), .init("deaths"), .init("alive")])
    }

    /// Host or join, as the embedder was started to. Offline when it was started for neither.
    func start(avatar: Entity, shape: Shape) throws {
        let request = (try? Network.launchRequest()) ?? .offline
        var options = Network.SessionOptions(
            avatar: avatar, radius: shape.radius, height: shape.standHeight,
            minHeight: shape.crouchHeight, eyeBelowTop: shape.eyeBelowTop, layer: Layers.player,
            mask: Layers.solid, interpolationDelay: 0.1, spawns: Deathmatch.spawns)
        switch request {
        case .offline:
            return
        case .host(let port, let players):
            options.port = port
            options.maxPlayers = players == 0 ? 8 : players
            try Network.host(options)
        case .join(let address, let key):
            try Network.join(address, key: key, options)
        }
        isOnline = true
    }

    /// The capsule every player is.
    struct Shape {
        var radius: Float
        var standHeight: Float
        var crouchHeight: Float
        var eyeBelowTop: Float
    }

    // --- The host's rules ----------------------------------------------------------------------

    /// One fixed step of the rules: what the last tick's inputs fired, and who stands again.
    func referee(step: Float, range: Float) throws {
        let players = try Network.players
        for player in players where !world.has(fighter, on: player.entity) {
            try world.add(Fighter(), as: fighter, to: player.entity)
        }
        for player in players {
            guard try alive(player.entity), let input = try Network.input(of: player.id),
                input.fire
            else { continue }
            let hit = try Network.hitscan(
                for: player.id, range: range, filter: Layers.shot.ignoring(player.entity))
            guard hit.kind == .player, let victim = players.first(where: { $0.id == hit.player })
            else { continue }
            try land(on: victim, from: player)
        }
        try standUp(players, step: step)
    }

    private func land(on victim: Network.Player, from shooter: Network.Player) throws {
        guard try alive(victim.entity) else { return }
        let health =
            try world.float(victim.entity, fighter, field: fields.health) - Deathmatch.damage
        try world.setFloat(max(health, 0), victim.entity, fighter, field: fields.health)
        let down = health <= 0
        try Network.send(
            Deathmatch.hitEvent, to: shooter.id,
            values: [Float(victim.id.raw), down ? 1 : 0])
        guard down else { return }
        try world.setFloat(0, victim.entity, fighter, field: fields.alive)
        try add(1, to: fields.deaths, of: victim.entity)
        try add(1, to: fields.kills, of: shooter.entity)
        try Network.setActive(victim.id, false)
        downFor[victim.id] = Deathmatch.respawnSeconds
        try Network.send(
            Deathmatch.killEvent, values: [Float(shooter.id.raw), Float(victim.id.raw)])
    }

    private func standUp(_ players: [Network.Player], step: Float) throws {
        for (id, seconds) in downFor {
            let left = seconds - step
            guard left <= 0 else {
                downFor[id] = left
                continue
            }
            downFor[id] = nil
            guard let player = players.first(where: { $0.id == id }) else { continue }
            // THE NEXT SPAWN round the list, so a player killed twice does not stand where it
            // fell, and the host's own spawn is not handed out until everyone else's has been.
            respawns += 1
            let spawn = Deathmatch.spawns[(Int(id.raw) + respawns) % Deathmatch.spawns.count]
            try world.setFloat(Fighter().health, player.entity, fighter, field: fields.health)
            try world.setFloat(1, player.entity, fighter, field: fields.alive)
            try Network.respawn(id, at: spawn)
        }
    }

    private func add(_ amount: Float, to field: UInt32, of entity: Entity) throws {
        try world.setFloat(
            try world.float(entity, fighter, field: field) + amount, entity, fighter,
            field: field)
    }

    // --- Every end -----------------------------------------------------------------------------

    /// Whether the player on `entity` is in play. True until the host says otherwise.
    func alive(_ entity: Entity) throws -> Bool {
        guard world.has(fighter, on: entity) else { return true }
        return try world.float(entity, fighter, field: fields.alive) > 0
    }

    func health(_ entity: Entity) throws -> Float {
        guard world.has(fighter, on: entity) else { return Fighter().health }
        return try world.float(entity, fighter, field: fields.health)
    }

    /// The scoreboard: every player's kills and deaths, best first.
    func board() throws -> [(player: Network.Player, kills: Int, deaths: Int)] {
        try Network.players.map { player in
            guard world.has(fighter, on: player.entity) else { return (player, 0, 0) }
            return (
                player, Int(try world.float(player.entity, fighter, field: fields.kills)),
                Int(try world.float(player.entity, fighter, field: fields.deaths))
            )
        }.sorted {
            $0.kills != $1.kills ? $0.kills > $1.kills : $0.player.id.raw < $1.player.id.raw
        }
    }

    /// What the events since the last frame said: the kill feed, and the hits this end landed.
    func hear(localPlayer: Network.PlayerID) throws {
        for event in try Network.events(from: nextEvent) {
            nextEvent = event.number + 1
            let who = Network.PlayerID(raw: UInt32(event.values[0]))
            let whom = Network.PlayerID(raw: UInt32(event.values[1]))
            switch event.type {
            case Deathmatch.killEvent:
                feed.append("\(who) got \(whom)")
                if feed.count > 4 { feed.removeFirst() }
            case Deathmatch.hitEvent where event.to == localPlayer || event.to == .none:
                confirmed.append((kill: event.values[1] > 0, at: event.number))
            default:
                break
            }
        }
    }

    /// The confirmed hits, taken once.
    func takeConfirmed() -> [(kill: Bool, at: UInt64)] {
        defer { confirmed.removeAll() }
        return confirmed
    }
}

/// `Fighter`'s field indices, resolved by name once.
private struct FighterFields {
    let health = Fighter.field("health")
    let kills = Fighter.field("kills")
    let deaths = Fighter.field("deaths")
    let alive = Fighter.field("alive")
}
