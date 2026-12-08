// SPDX-License-Identifier: MIT
// NetMatch.swift — a lockstep game played online: the lobby, the match's state, who owns which
// unit, the pause, and the divergence report. ABI 1.19, issue #82.
//
//     guard let match = try NetMatch.status else { return }        // nil: the game is offline
//     if match.phase == .lobby { try NetMatch.setReady(true) }     // a frame
//     if match.canStart { try NetMatch.start() }                   // the host, a frame
//     let mine = try NetMatch.owner(of: unit) == match.localSlot   // anywhere: a step that orders
//     try NetMatch.pause(true)                                     // a frame: every peer stops
//     if let report = try NetMatch.desync { ... }                  // the field that diverged
//
// WHAT CHANGES FOR A GAME, AND WHAT DOES NOT. A game gives its orders exactly as it does offline —
// `Lockstep.order` — and the engine sends each to the host, which runs it on every peer a turn
// delay later; an order for a unit another slot owns throws `.permissionDenied`. Everything a step
// reads — units, combatants, events — is the same session on every peer. What a game reads here is
// presentation: whose army is the player's, the banner while the match is paused, the lobby's
// slots, the delay a click will wait.
//
// OFFLINE IS NOT AN ERROR. `status` is `nil` when the host bound no match, so a game written for
// both reads it once and branches; every other call throws `.unavailable` offline.

import CyberdyneABI
import CyberdyneCore

/// The online match the host runs or joined, through ABI 1.19's `net_match_*`.
public enum NetMatch {
    /// No slot: the status of a side that holds none, a pause nobody asked for.
    public static let noSlot: UInt32 = CY_NET_NO_SLOT

    /// Where the match is.
    public struct Status: Equatable, Sendable {
        /// Host, client, or offline.
        public var role: NetMatchRole
        /// Connecting, the lobby, running, paused or ended.
        public var phase: NetMatchPhase
        /// Why it ended, once `phase` is `.ended`.
        public var end: NetMatchEnd
        /// This side's slot and the team it plays.
        public var localSlot: UInt32
        /// The team this side plays.
        public var localTeam: UInt32
        /// The match's slots, every kind counted.
        public var slotCount: UInt32
        /// A command given now runs this many ticks later, on every peer.
        public var inputDelayTicks: UInt32
        /// A client's round trip to its host; the host's worst.
        public var roundTripMs: UInt32
        /// The slot that paused the match, or `NetMatch.noSlot`.
        public var pausedBy: UInt32
        /// Ticks a second the match runs at.
        public var tickRate: UInt32
        /// The next tick this side runs, and the first tick not yet closed.
        public var tick: UInt64
        /// The first tick not yet closed: a tick before it may run here.
        public var frontier: UInt64
        /// The seed every peer's session was started with.
        public var seed: UInt64
        /// What this side's transport moved.
        public var bytesIn: UInt64
        /// What this side's transport sent.
        public var bytesOut: UInt64
        /// A local command's wait from its submission to its tick.
        public var meanLatencyMs: Float
        /// The longest a local command waited.
        public var worstLatencyMs: Float
        /// A divergence was detected.
        public var desynced: Bool
        /// And narrowed to a field.
        public var narrowed: Bool
        /// The host: every seat is filled and ready.
        public var canStart: Bool

        /// This side runs the match.
        public var isHost: Bool { role == .host }
        /// Every peer is held at one tick.
        public var isPaused: Bool { phase == .paused }

        init(_ raw: CyNetMatchStatus) {
            role = NetMatchRole(rawValue: raw.role) ?? .offline
            phase = NetMatchPhase(rawValue: raw.phase) ?? .idle
            end = NetMatchEnd(rawValue: raw.end) ?? .none
            localSlot = raw.local_slot
            localTeam = raw.local_team
            slotCount = raw.slot_count
            inputDelayTicks = raw.input_delay_ticks
            roundTripMs = raw.round_trip_ms
            pausedBy = raw.paused_by
            tickRate = raw.tick_rate
            tick = raw.tick
            frontier = raw.frontier
            seed = raw.seed
            bytesIn = raw.bytes_in
            bytesOut = raw.bytes_out
            meanLatencyMs = raw.mean_latency_ms
            worstLatencyMs = raw.worst_latency_ms
            desynced = raw.flags & CY_NET_MATCH_DESYNC != 0
            narrowed = raw.flags & CY_NET_MATCH_NARROWED != 0
            canStart = raw.flags & CY_NET_MATCH_CAN_START != 0
        }
    }

    /// One slot of the lobby and the match.
    public struct Slot: Equatable, Sendable {
        /// Open, a person's, the host's AI, or closed.
        public var kind: NetSlotKind
        /// The team the slot plays.
        public var team: UInt32
        /// Ready in the lobby.
        public var ready: Bool
        /// A person is in it now.
        public var connected: Bool
        /// Dropped, and not back.
        public var dropped: Bool
        /// The host's game plays it: an AI seat, or a dropped player's army under the AI rule.
        public var playedByHost: Bool
        /// This side's.
        public var local: Bool
        /// The host's measurement of the slot's round trip.
        public var roundTripMs: UInt32
        /// What the lobby calls the player.
        public var name: String

        init(_ raw: CyNetMatchSlot) {
            kind = NetSlotKind(rawValue: raw.kind) ?? .closed
            team = raw.team
            ready = raw.flags & CY_NET_SLOT_READY != 0
            connected = raw.flags & CY_NET_SLOT_CONNECTED != 0
            dropped = raw.flags & CY_NET_SLOT_DROPPED != 0
            playedByHost = raw.flags & CY_NET_SLOT_PLAYED_BY_HOST != 0
            local = raw.flags & CY_NET_SLOT_LOCAL != 0
            roundTripMs = raw.round_trip_ms
            name = string(fromTuple: raw.name)
        }
    }

    /// The divergence, narrowed as far as the host's descent went.
    public struct Desync: Equatable, Sendable {
        /// The slot whose state left the majority's, and the slot it was compared with.
        public var slot: UInt32
        /// The slot of the majority it was compared with.
        public var against: UInt32
        /// The exchange tick the divergence was found at.
        public var tick: UInt64
        /// The session's own identifiers and names for what differs.
        public var entity: UInt64
        /// The component's identifier in the session's tree.
        public var component: UInt64
        /// The field's identifier.
        public var field: UInt64
        /// The component's name, as the session spells it.
        public var componentName: String
        /// The field's name.
        public var fieldName: String
        /// The descent reached a field, or a child one side lacks.
        public var narrowed: Bool
        /// The two trees differ in shape: a child one side lacks.
        public var shapeMismatch: Bool
        /// Both peers' values of the field, when known.
        public var divergedValue: Int64?
        /// The majority's value of the field.
        public var agreedValue: Int64?
        /// Round trips the descent took.
        public var probes: UInt32

        init(_ raw: CyNetDesyncReport) {
            slot = raw.slot
            against = raw.against
            tick = raw.tick
            entity = raw.entity
            component = raw.component
            field = raw.field
            componentName = string(fromTuple: raw.component_name)
            fieldName = string(fromTuple: raw.field_name)
            narrowed = raw.flags & CY_NET_MATCH_NARROWED != 0
            shapeMismatch = raw.flags & CY_NET_DESYNC_SHAPE != 0
            let known = raw.flags & CY_NET_DESYNC_VALUES != 0
            divergedValue = known ? raw.diverged_value : nil
            agreedValue = known ? raw.agreed_value : nil
            probes = raw.probes
        }
    }

    /// The match, or `nil` when the game is played offline.
    public static var status: Status? {
        get throws {
            let engine = try GameServices.engine()
            var raw = CyNetMatchStatus()
            raw.struct_size = UInt32(MemoryLayout<CyNetMatchStatus>.size)
            do {
                try engine.netMatchStatus(into: &raw)
            } catch CyberdyneError.status(.unavailable, _) {
                return nil
            }
            return Status(raw)
        }
    }

    /// Slot `index`.
    public static func slot(_ index: UInt32) throws -> Slot {
        let engine = try GameServices.engine()
        var raw = CyNetMatchSlot()
        raw.struct_size = UInt32(MemoryLayout<CyNetMatchSlot>.size)
        try engine.netMatchSlot(index: index, into: &raw)
        return Slot(raw)
    }

    /// Every slot.
    public static func slots() throws -> [Slot] {
        guard let match = try status else { return [] }
        return try (0..<match.slotCount).map { try slot($0) }
    }

    /// This side's ready flag in the lobby. A frame's.
    public static func setReady(_ ready: Bool) throws {
        try GameServices.engine().netMatchSetReady(ready: ready ? 1 : 0)
    }

    /// The host: start the match once every seat is filled and ready. A frame's.
    public static func start() throws {
        try GameServices.engine().netMatchStart()
    }

    /// Ask the host to pause or resume; every peer meets it at one tick. A frame's.
    public static func pause(_ paused: Bool) throws {
        try GameServices.engine().netMatchPause(paused: paused ? 1 : 0)
    }

    /// The divergence report, or `nil` while the peers agree.
    public static var desync: Desync? {
        get throws {
            let engine = try GameServices.engine()
            var raw = CyNetDesyncReport()
            raw.struct_size = UInt32(MemoryLayout<CyNetDesyncReport>.size)
            do {
                try engine.netMatchDesync(into: &raw)
            } catch CyberdyneError.status(.notFound, _) {
                return nil
            }
            return Desync(raw)
        }
    }

    /// The slot that may order lockstep unit `unit`; `NetMatch.noSlot` for an unarmed one.
    public static func owner(of unit: UInt32) throws -> UInt32 {
        let engine = try GameServices.engine()
        var slot: UInt32 = CY_NET_NO_SLOT
        try engine.netMatchUnitOwner(unit: unit, into: &slot)
        return slot
    }

    /// Leave the match. A frame's.
    public static func leave() throws {
        try GameServices.engine().netMatchLeave()
    }
}
