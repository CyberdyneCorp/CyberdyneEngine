// SPDX-License-Identifier: MIT
// Network.swift — online play for a Swift game, through ABI 1.19's `net_*`. Issue #82.
//
//     try Network.replicate(fighter, in: world, fields: [.init("health"), .init("kills")])  // onCreate
//     switch try Network.launchRequest() {                                                  // onReady
//     case .host(let port, let players): try Network.host(options(port: port, players))
//     case .join(let address, let key):  try Network.join(address, key: key, options())
//     case .offline: break
//     }
//     try Network.submit(Network.Input(velocity: wish * speed, aimOrigin: eye,              // a step
//                                      aimDirection: aim, fire: pulled))
//     let hit = try Network.hitscan(range: 120, filter: shots)                              // a step
//     for player in try Network.players where !player.isLocal { draw(player.position) }     // a frame
//
// WHAT THE ENGINE DOES. Every player is an engine character controller. Online, the game does not
// move its own character: it SUBMITS what the player wants each fixed step and the engine moves
// the character with it — at once on the host; on a client as a PREDICTION, reconciled against the
// server's state for the same input and replayed from it on a difference. Everyone else a client
// sees is drawn a delay behind the server, between two snapshots (`Player.position`). A shot is
// tested against the players AS THE SHOOTER SAW THEM: the server rewinds them to the shooter's
// view, so what hit on the shooter's screen hits on the server.
//
// WHAT IS THE GAME'S. Whether a hit hurts, what a kill scores, where a player respawns — decided on
// the server (`Network.status.isServer`) and carried in replicated component fields
// (`replicate(_:in:fields:)`, declared the same on every end before hosting or joining) or in
// events (`send`, `events(from:)`).
//
// PHASES. `replicate`, `host`, `join` and `leave` in `onCreate`/`onReady`; `submit`, `input(of:)`,
// `hitscan`, `respawn` and `setActive` in `onFixedUpdate`; the rest anywhere.

import CyberdyneABI
import CyberdyneCore

/// The engine's online session.
public enum Network {
    /// A player of the session: 1 is the host, up to 8.
    public struct PlayerID: Hashable, Sendable, CustomStringConvertible {
        /// The engine's number.
        public let raw: CyNetPlayer

        /// Wrap the engine's number.
        public init(raw: CyNetPlayer) {
            self.raw = raw
        }

        /// No player — and, as an event's recipient, every player.
        public static let none = PlayerID(raw: 0)

        /// "P1", "P2", …
        public var description: String { "P\(raw)" }
    }

    /// What the embedder was started to do.
    public enum Launch: Equatable, Sendable {
        /// Play offline.
        case offline
        /// Host a session on `port` (zero: the embedder's default) for up to `maxPlayers`.
        case host(port: UInt16, maxPlayers: Int)
        /// Join the session at `address`, whose public key is `key`.
        case join(address: String, key: [UInt8])
    }

    /// Who a replicated field reaches.
    public enum Audience: UInt32, Sendable {
        /// Every end.
        case everyone = 0
        /// Only the end whose player the entity is: its ammunition, its cooldowns.
        case owner = 1
        /// Every end but the owner's, which predicts it.
        case others = 2
    }

    /// One replicated field of a registered component.
    public struct ReplicatedField: Equatable, Sendable {
        /// The field's name, as the component declares it.
        public var name: String
        /// Who it reaches.
        public var audience: Audience

        /// A field sent to `audience`, everyone by default.
        public init(_ name: String, to audience: Audience = .everyone) {
            self.name = name
            self.audience = audience
        }
    }

    /// How a session is hosted or joined. Zero is the engine's default for every number; both
    /// ends must agree on the capsule.
    public struct SessionOptions: Equatable, Sendable {
        /// The local player's entity, which the engine now moves.
        public var avatar: Entity
        /// Hosting: 2 to 8.
        public var maxPlayers: Int
        /// Every player's capsule radius, metres.
        public var radius: Float
        /// Its standing height, both caps included.
        public var height: Float
        /// The shortest a crouch may make it.
        public var minHeight: Float
        /// How far below the capsule's top a shot may start.
        public var eyeBelowTop: Float
        /// The capsules' collision layer.
        public var layer: UInt32
        /// The layers they collide with; zero is all.
        public var mask: UInt32
        /// Seconds a client draws the other players behind the server; zero is 0.1.
        public var interpolationDelay: Float
        /// Seconds the server rewinds a shot at most; zero is 1.
        public var rewindWindow: Float
        /// Hosting: where players stand, by player number round the list.
        public var spawns: [Vec3]
        /// Hosting: the UDP port; zero is the embedder's.
        public var port: UInt16

        /// Options for `avatar`, every number the engine's default.
        public init(
            avatar: Entity, maxPlayers: Int = 8, radius: Float = 0, height: Float = 0,
            minHeight: Float = 0, eyeBelowTop: Float = 0, layer: UInt32 = 0, mask: UInt32 = 0,
            interpolationDelay: Float = 0, rewindWindow: Float = 0, spawns: [Vec3] = [],
            port: UInt16 = 0
        ) {
            self.avatar = avatar
            self.maxPlayers = maxPlayers
            self.radius = radius
            self.height = height
            self.minHeight = minHeight
            self.eyeBelowTop = eyeBelowTop
            self.layer = layer
            self.mask = mask
            self.interpolationDelay = interpolationDelay
            self.rewindWindow = rewindWindow
            self.spawns = spawns
            self.port = port
        }
    }

    /// Which end this is.
    public enum Role: Equatable, Sendable {
        case offline, server, client
    }

    /// Where the session is.
    public enum Phase: Equatable, Sendable {
        case offline, connecting, joining, connected, refused, disconnected
    }

    /// Why a join was refused.
    public enum Refusal: Equatable, Sendable {
        case none, full, build, components, platform, other
    }

    /// The session, and what it has cost.
    public struct Status: Equatable, Sendable {
        /// Which end this is.
        public var role: Role
        /// Where the session is.
        public var phase: Phase
        /// This end's own player.
        public var localPlayer: PlayerID
        /// Players in the session.
        public var players: Int
        /// A client's round trip to the server, milliseconds.
        public var roundTripMs: Int
        /// The loss it measured, per mille.
        public var lossPerMille: Int
        /// Why a join was refused, once it was.
        public var refusal: Refusal
        /// The server's tick, as heard here.
        public var tick: UInt64
        /// Wire bytes received, every link of this end.
        public var bytesIn: UInt64
        /// Wire bytes sent.
        public var bytesOut: UInt64
        /// A client's inputs predicted.
        public var predicted: UInt64
        /// The predictions the server corrected.
        public var corrected: UInt64
        /// The inputs those corrections replayed.
        public var replayed: UInt64
        /// Shots from a view older than the server rewinds.
        public var shotsRefused: UInt64
        /// Hosting: the public key a joining player needs.
        public var serverKey: [UInt8]

        /// Online at all.
        public var isOnline: Bool { role != .offline }
        /// The end that decides: the host.
        public var isServer: Bool { role == .server }
        /// Playing: hosting, or joined and placed.
        public var isPlaying: Bool { phase == .connected }

        static let offline = Status(
            role: .offline, phase: .offline, localPlayer: .none, players: 0, roundTripMs: 0,
            lossPerMille: 0, refusal: .none, tick: 0, bytesIn: 0, bytesOut: 0, predicted: 0,
            corrected: 0, replayed: 0, shotsRefused: 0, serverKey: [])
    }

    /// A player as this end knows it.
    public struct Player: Equatable, Sendable {
        /// Its number in the session.
        public var id: PlayerID
        /// Its avatar here: the game's own entity for the local player.
        public var entity: Entity
        /// This end's own player.
        public var isLocal: Bool
        /// It moves and can be hit.
        public var isActive: Bool
        /// The capsule's centre as this end draws it.
        public var position: Vec3
        /// Its aim: radians about +Y from -Z.
        public var yaw: Float
        /// And up.
        public var pitch: Float
        /// Its capsule's height.
        public var height: Float
    }

    /// One fixed step of the local player's intent.
    public struct Input: Equatable, Sendable {
        /// Metres a second across the ground: x and z.
        public var velocity: Vec2
        /// Above zero: jump this step, when standing.
        public var jumpSpeed: Float
        /// The capsule wanted, a crouch; zero keeps the current one.
        public var height: Float
        /// Where this step's shot starts: the eye the last frame drew.
        public var aimOrigin: Vec3
        /// Which way it goes: the aim the last frame drew.
        public var aimDirection: Vec3
        /// The trigger, which `hitscan` tests.
        public var fire: Bool
        /// Seven buttons of the game's own, bits 1 to 7.
        public var buttons: UInt8
        /// Read back with `input(of:)`: the input's number.
        public var sequence: UInt32
        /// And the server tick it was issued for.
        public var tick: UInt64

        /// An input; nothing pressed by default.
        public init(
            velocity: Vec2 = Vec2(), jumpSpeed: Float = 0, height: Float = 0,
            aimOrigin: Vec3 = Vec3(), aimDirection: Vec3 = Vec3(x: 0, y: 0, z: -1),
            fire: Bool = false, buttons: UInt8 = 0
        ) {
            self.velocity = velocity
            self.jumpSpeed = jumpSpeed
            self.height = height
            self.aimOrigin = aimOrigin
            self.aimDirection = aimDirection
            self.fire = fire
            self.buttons = buttons
            self.sequence = 0
            self.tick = 0
        }

        var abi: CyNetInput {
            var raw = CyNetInput()
            raw.struct_size = UInt32(MemoryLayout<CyNetInput>.size)
            raw.buttons = (UInt32(buttons) << 1) & 0xFE | (fire ? CY_NET_BUTTON_FIRE : 0)
            raw.velocity = velocity.tuple
            raw.jump_speed = jumpSpeed
            raw.height = height
            raw.aim_origin = aimOrigin.tuple
            raw.aim_direction = aimDirection.tuple
            return raw
        }

        init(_ raw: CyNetInput) {
            self.init(
                velocity: Vec2(raw.velocity), jumpSpeed: raw.jump_speed, height: raw.height,
                aimOrigin: Vec3(raw.aim_origin), aimDirection: Vec3(raw.aim_direction),
                fire: raw.buttons & CY_NET_BUTTON_FIRE != 0,
                buttons: UInt8((raw.buttons >> 1) & 0x7F))
            sequence = raw.sequence
            tick = raw.tick
        }
    }

    /// What a shot met.
    public struct Hit: Equatable, Sendable {
        /// What was met first.
        public enum Kind: Equatable, Sendable {
            case nothing, world, player
        }
        /// What was met first.
        public var kind: Kind
        /// `.player`: who.
        public var player: PlayerID
        /// The player's entity, or the world body's.
        public var entity: Entity
        /// Where, world space.
        public var point: Vec3
        /// Out of the surface there.
        public var normal: Vec3
        /// Metres along the shot.
        public var distance: Float
        /// The server would not rewind as far as the shooter's view: nobody was hit.
        public var refused: Bool
    }

    /// An event: a message beside the replicated state, reliable and in order.
    public struct Event: Equatable, Sendable {
        /// The game's.
        public var type: UInt32
        /// Who sent it.
        public var from: PlayerID
        /// One player, or `.none` for everyone.
        public var to: PlayerID
        /// Eight numbers.
        public var values: [Float]
        /// From 1, in the order this end received them.
        public var number: UInt64
        /// The server tick it was sent at.
        public var tick: UInt64
    }

    // --- Configuration -------------------------------------------------------------------------

    /// What the embedder was started to do: its command line's `--host` or `--join`.
    public static func launchRequest() throws -> Launch {
        let engine = try GameServices.engine()
        var raw = CyNetLaunch()
        raw.struct_size = UInt32(MemoryLayout<CyNetLaunch>.size)
        try engine.netLaunch(into: &raw)
        switch raw.request {
        case CY_NET_LAUNCH_HOST:
            return .host(port: raw.port, maxPlayers: Int(raw.max_players))
        case CY_NET_LAUNCH_JOIN:
            let address = withUnsafeBytes(of: raw.address) { bytes in
                String(decoding: bytes.prefix(while: { $0 != 0 }), as: UTF8.self)
            }
            return .join(address: address, key: withUnsafeBytes(of: raw.server_key) { Array($0) })
        default:
            return .offline
        }
    }

    /// Replicate `fields` of `component`. Before hosting or joining, the same on every end.
    public static func replicate(
        _ component: ComponentType, in world: World, fields: [ReplicatedField]
    ) throws {
        let engine = try GameServices.engine()
        let names = fields.map { Array($0.name.utf8CString) }
        try names.withUnsafeBufferPointers { pointers in
            var raw = zip(fields, pointers).map { field, name in
                CyNetField(
                    struct_size: UInt32(MemoryLayout<CyNetField>.size),
                    audience: field.audience.rawValue, name: name)
            }
            try engine.netReplicate(
                world: world.raw, component: component.id, fields: &raw,
                count: UInt32(raw.count))
        }
    }

    /// Host a session.
    public static func host(_ options: SessionOptions) throws {
        let engine = try GameServices.engine()
        try session(options, address: nil, key: []) { try engine.netHost(desc: $0) }
    }

    /// Join the session at `address`, whose public key is `key`.
    public static func join(_ address: String, key: [UInt8], _ options: SessionOptions) throws {
        let engine = try GameServices.engine()
        try session(options, address: address, key: key) { try engine.netJoin(desc: $0) }
    }

    /// Leave the session; offline play continues where the local player stood.
    public static func leave() throws {
        try GameServices.engine().netLeave()
    }

    // --- Reading -------------------------------------------------------------------------------

    /// Where the session is. Offline with no session bound.
    public static var status: Status {
        get throws {
            let engine = try GameServices.engine()
            var raw = CyNetStatus()
            raw.struct_size = UInt32(MemoryLayout<CyNetStatus>.size)
            do {
                try engine.netStatus(into: &raw)
            } catch CyberdyneError.status(.unavailable, _) {
                return .offline
            }
            return Status(raw)
        }
    }

    /// Every player, by number: where this end draws each.
    public static var players: [Player] {
        get throws {
            let engine = try GameServices.engine()
            var count: UInt32 = 0
            try engine.netPlayers(into: nil, capacity: 0, count: &count)
            guard count > 0 else { return [] }
            var raw = [CyNetPlayerInfo](repeating: CyNetPlayerInfo(), count: Int(count))
            try raw.withUnsafeMutableBufferPointer { buffer in
                try engine.netPlayers(into: buffer.baseAddress, capacity: count, count: &count)
            }
            return raw.prefix(Int(count)).map(Player.init)
        }
    }

    /// The server: the input it applied for `player` at its last tick, or nil when none was.
    public static func input(of player: PlayerID) throws -> Input? {
        let engine = try GameServices.engine()
        var raw = CyNetInput()
        raw.struct_size = UInt32(MemoryLayout<CyNetInput>.size)
        do {
            try engine.netInput(player: player.raw, into: &raw)
        } catch CyberdyneError.status(.notFound, _) {
            return nil
        }
        return Input(raw)
    }

    /// The events numbered `first` and after.
    public static func events(from first: UInt64) throws -> [Event] {
        let engine = try GameServices.engine()
        var count: UInt32 = 0
        try engine.netEvents(first: first, into: nil, capacity: 0, count: &count)
        guard count > 0 else { return [] }
        var raw = [CyNetEvent](repeating: CyNetEvent(), count: Int(count))
        try raw.withUnsafeMutableBufferPointer { buffer in
            try engine.netEvents(
                first: first, into: buffer.baseAddress, capacity: count, count: &count)
        }
        return raw.prefix(Int(count)).map(Event.init)
    }

    // --- Writing -------------------------------------------------------------------------------

    /// The local player's intent for this fixed step.
    public static func submit(_ input: Input) throws {
        let engine = try GameServices.engine()
        var raw = input.abi
        try engine.netSubmit(input: &raw)
    }

    /// A shot along `player`'s last input's aim — the local player's by default — tested against
    /// the players as that player saw them, and against the world through `filter`.
    public static func hitscan(
        for player: PlayerID = .none, range: Float, filter: Physics.Filter
    ) throws -> Hit {
        let engine = try GameServices.engine()
        var shot = CyNetShot()
        shot.struct_size = UInt32(MemoryLayout<CyNetShot>.size)
        shot.player = player.raw
        shot.range = range
        shot.layer = filter.layer
        shot.mask = filter.mask
        var raw = CyNetHit()
        raw.struct_size = UInt32(MemoryLayout<CyNetHit>.size)
        try engine.netHitscan(shot: &shot, into: &raw)
        return Hit(raw)
    }

    /// Send an event of `type` with up to eight `values`: from a client to the server, from the
    /// server to `to` or, by default, to everyone.
    public static func send(_ type: UInt32, to: PlayerID = .none, values: [Float] = []) throws {
        let engine = try GameServices.engine()
        var raw = CyNetEvent()
        raw.struct_size = UInt32(MemoryLayout<CyNetEvent>.size)
        raw.type = type
        raw.to = to.raw
        withUnsafeMutableBytes(of: &raw.values) { bytes in
            let floats = bytes.bindMemory(to: Float.self)
            for (index, value) in values.prefix(8).enumerated() {
                floats[index] = value
            }
        }
        try engine.netSend(event: &raw)
    }

    /// The server: stand `player` at `feet`, active again — a respawn.
    public static func respawn(_ player: PlayerID, at feet: Vec3) throws {
        try control(player, flags: CY_NET_CONTROL_TELEPORT, feet: feet)
    }

    /// The server: whether `player` moves and can be hit.
    public static func setActive(_ player: PlayerID, _ active: Bool) throws {
        try control(player, flags: active ? 0 : CY_NET_CONTROL_INACTIVE, feet: Vec3())
    }

    // --- Below the surface ---------------------------------------------------------------------

    private static func control(_ player: PlayerID, flags: UInt32, feet: Vec3) throws {
        let engine = try GameServices.engine()
        var raw = CyNetControl()
        raw.struct_size = UInt32(MemoryLayout<CyNetControl>.size)
        raw.flags = flags
        raw.feet = feet.tuple
        try engine.netControl(player: player.raw, control: &raw)
    }

    private static func session(
        _ options: SessionOptions, address: String?, key: [UInt8],
        _ call: (UnsafePointer<CyNetSessionDesc>) throws -> Void
    ) throws {
        let spawns = options.spawns.flatMap { [$0.x, $0.y, $0.z] }
        let text = Array((address ?? "").utf8CString)
        try spawns.withUnsafeBufferPointer { spawnBuffer in
            try text.withUnsafeBufferPointer { addressBuffer in
                var raw = CyNetSessionDesc()
                raw.struct_size = UInt32(MemoryLayout<CyNetSessionDesc>.size)
                raw.max_players = UInt32(options.maxPlayers)
                raw.avatar = options.avatar.bits
                raw.radius = options.radius
                raw.height = options.height
                raw.min_height = options.minHeight
                raw.eye_below_top = options.eyeBelowTop
                raw.layer = options.layer
                raw.mask = options.mask
                raw.interpolation_delay = options.interpolationDelay
                raw.rewind_window = options.rewindWindow
                raw.spawns = spawns.isEmpty ? nil : spawnBuffer.baseAddress
                raw.spawn_count = UInt32(options.spawns.count)
                raw.port = options.port
                raw.address = address == nil ? nil : addressBuffer.baseAddress
                withUnsafeMutableBytes(of: &raw.server_key) { bytes in
                    for (index, byte) in key.prefix(32).enumerated() {
                        bytes[index] = byte
                    }
                }
                try call(&raw)
            }
        }
    }
}

extension Network.Status {
    init(_ raw: CyNetStatus) {
        role =
            raw.role == CY_NET_ROLE_SERVER
            ? .server : raw.role == CY_NET_ROLE_CLIENT ? .client : .offline
        let phases: [Network.Phase] = [
            .offline, .connecting, .joining, .connected, .refused, .disconnected,
        ]
        phase = Int(raw.phase) < phases.count ? phases[Int(raw.phase)] : .offline
        let refusals: [Network.Refusal] = [.none, .full, .build, .components, .platform, .other]
        refusal = Int(raw.refusal) < refusals.count ? refusals[Int(raw.refusal)] : .other
        localPlayer = Network.PlayerID(raw: raw.local_player)
        players = Int(raw.players)
        roundTripMs = Int(raw.round_trip_ms)
        lossPerMille = Int(raw.loss_per_mille)
        tick = raw.tick
        bytesIn = raw.bytes_in
        bytesOut = raw.bytes_out
        predicted = raw.predicted
        corrected = raw.corrected
        replayed = raw.replayed
        shotsRefused = raw.shots_refused
        let key = withUnsafeBytes(of: raw.server_key) { Array($0) }
        serverKey = role == .server ? key : []
    }
}

extension Network.Player {
    init(_ raw: CyNetPlayerInfo) {
        id = Network.PlayerID(raw: raw.player)
        entity = Entity(bits: raw.entity)
        isLocal = raw.flags & CY_NET_PLAYER_LOCAL != 0
        isActive = raw.flags & CY_NET_PLAYER_ACTIVE != 0
        position = Vec3(raw.position)
        yaw = raw.yaw
        pitch = raw.pitch
        height = raw.height
    }
}

extension Network.Hit {
    init(_ raw: CyNetHit) {
        kind =
            raw.kind == CY_NET_HIT_PLAYER
            ? .player : raw.kind == CY_NET_HIT_WORLD ? .world : .nothing
        player = Network.PlayerID(raw: raw.player)
        entity = Entity(bits: raw.entity)
        point = Vec3(raw.point)
        normal = Vec3(raw.normal)
        distance = raw.distance
        refused = raw.flags & CY_NET_HIT_REFUSED != 0
    }
}

extension Network.Event {
    init(_ raw: CyNetEvent) {
        type = raw.type
        from = Network.PlayerID(raw: raw.from)
        to = Network.PlayerID(raw: raw.to)
        values = withUnsafeBytes(of: raw.values) { Array($0.bindMemory(to: Float.self)) }
        number = raw.number
        tick = raw.tick
    }
}

extension Array where Element == [CChar] {
    /// Every element's storage pinned at once, for a C array of `const char*`.
    fileprivate func withUnsafeBufferPointers<R>(
        _ body: ([UnsafePointer<CChar>]) throws -> R
    ) throws -> R {
        func pin(_ index: Int, _ pinned: [UnsafePointer<CChar>]) throws -> R {
            guard index < count else { return try body(pinned) }
            return try self[index].withUnsafeBufferPointer { buffer in
                try pin(index + 1, pinned + [buffer.baseAddress!])
            }
        }
        return try pin(0, [])
    }
}
