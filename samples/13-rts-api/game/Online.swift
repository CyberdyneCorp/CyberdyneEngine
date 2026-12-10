// SPDX-License-Identifier: MIT
// Online.swift — the skirmish played online: who the player is, the lobby, and what the screen
// says about the match. Issue #82, ABI 1.20.
//
// Offline the player is blue and commands blue's whole army. Online (`--host`, `--join`) the match
// says which slot this machine holds (`NetMatch.status`), and the engine which units that slot may
// order (`NetMatch.owner(of:)`): in a 1v1 the host plays blue and the joiner red, in a 2v2 each
// player half of a side. Everything the skirmish picks, boxes, orders and judges is from that
// SIDE's point of view; the battle itself is the one session every peer runs.
//
// THE ORDERS DO NOT CHANGE. A right click is still `Lockstep.order` from the fixed step after it;
// online the engine sends it to the host and every peer runs it a turn delay later. To hide that
// delay the click is ACKNOWLEDGED at once — a spark on the ground where it points and the order's
// click — so the player's hand gets its answer in the frame it moved, and the units follow when the
// tick comes.

import CyberdyneKit

/// The player's side of the battle.
struct Side: Equatable {
    /// The army this side fights for.
    var team: UInt32 = Battle.blue
    /// The match's slot, `NetMatch.noSlot` offline.
    var slot: UInt32 = NetMatch.noSlot
    var online = false
    /// The battle's units, by their index in `Battle.units`, this side may order.
    var owned: Set<Int> = []

    var enemy: UInt32 { team == Battle.blue ? Battle.red : Battle.blue }

    /// Offline: blue, all of blue's army.
    static func offline(_ battle: Battle) -> Side {
        var side = Side()
        side.owned = Set(battle.kinds.indices.filter { battle.kinds[$0].team == Battle.blue })
        return side
    }

    /// Online: the slot the match gave, and the units the engine dealt it.
    static func online(_ match: NetMatch.Status, _ battle: Battle) throws -> Side {
        var side = Side()
        side.online = true
        side.slot = match.localSlot
        side.team = match.localTeam
        for (index, unit) in battle.units.enumerated()
        where try NetMatch.owner(of: unit) == match.localSlot {
            side.owned.insert(index)
        }
        return side
    }

    func owns(_ trooper: Trooper) -> Bool { owned.contains(trooper.index) }
    func isEnemy(_ trooper: Trooper) -> Bool { trooper.team != team }
}

/// What the match says on screen: the lobby, the pause, a dropped player, a divergence.
struct MatchScreen {
    /// The lobby dialog's text: a line a slot.
    static func lobby(_ match: NetMatch.Status, _ slots: [NetMatch.Slot]) -> String {
        var lines: [String] = []
        for (index, slot) in slots.enumerated() {
            let side = slot.team == Battle.blue ? "Blue" : "Red"
            let who: String
            switch slot.kind {
            case .open: who = "(open)"
            case .ai: who = "AI"
            case .closed: who = "(closed)"
            case .human: who = slot.name.isEmpty ? "Player \(index + 1)" : slot.name
            }
            let mark = slot.local ? " (you)" : ""
            let ready = slot.kind == .human ? (slot.ready ? "  ready" : "  not ready") : ""
            lines.append("\(side): \(who)\(mark)\(ready)")
        }
        switch match.phase {
        case .connecting:
            lines.append("Connecting to the host...")
        case .lobby where match.isHost:
            lines.append(match.canStart ? "Enter starts the battle" : "Waiting for every player")
        case .lobby:
            lines.append("R: ready")
        default:
            break
        }
        return lines.joined(separator: "\n")
    }

    /// The banner for a running match, or nil when it has nothing to say.
    static func banner(_ match: NetMatch.Status, _ slots: [NetMatch.Slot]) -> String? {
        if let report = try? NetMatch.desync {
            let what =
                report.narrowed
                ? "unit \(report.entity) \(report.componentName).\(report.fieldName)" : "the state"
            return "Desync at tick \(report.tick): \(what)"
        }
        if match.isPaused {
            let who =
                match.pausedBy < slots.count ? slots[Int(match.pausedBy)].name : "a player"
            return "Paused by \(who) (P resumes)"
        }
        if match.phase == .ended {
            return match.end == .hostLost ? "The host left" : "The match ended"
        }
        if let gone = slots.first(where: { $0.dropped }) {
            return gone.playedByHost
                ? "\(gone.name) dropped: the host's AI plays on" : "\(gone.name) dropped"
        }
        if match.frontier <= match.tick {
            return "Waiting for the other players..."
        }
        return nil
    }
}
