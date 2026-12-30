// SPDX-License-Identifier: MIT
// Session.swift — what the world was started for: the menu, a new match, or one that was saved. A world is one of
// them from its first step to its last. Whoever wants another says so here and has the world start over, as what a
// module keeps in statics outlives that.
//
// A saved match is gone on with in two steps, in which nobody does anything else. In the first the engine has
// everybody there again, under the numbers they had. In the second they are ready and take back what they knew, and
// at its end the engine puts everything it knows over that. The third is the step after the saved one.
//
// Whoever was gone at the end of the saved step is there in the second one still, as the engine undoes and does again
// whole steps, and has nothing to be reminded of.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

/// Whoever knows something that decides the match and is not in its exports.
protocol Keeper: Behaviour {
    /// Writes it, or has it again; see `Archive`.
    func keep(in archive: inout Archive) throws
}

enum Session {
    enum Beginning {
        case menu
        /// Against an opponent as good as was asked for, or as the map has it.
        case match(level: Int?)
        case save(SaveFile, name: String)
    }

    /// A saved match on its way back.
    private struct Return {
        let file: SaveFile
        let name: String
        /// The step in which the engine was asked.
        var asked: UInt64?
        /// Whether everybody was reminded.
        var isKnown = false
        /// Whom the save does not know. By the next step they have to be gone.
        var leaving: Set<Entity> = []
    }

    /// Set to `match`, the game begins with a match and not with its menu.
    private static let variable = "CY_RTS_START"

    // The simulation is one thread's, and so is this.
    nonisolated(unsafe) private static var next: Beginning?
    nonisolated(unsafe) private static var isOpen = false
    nonisolated(unsafe) private static var back: Return?
    nonisolated(unsafe) private static var keepers: [Entity: any Keeper] = [:]
    /// Whether the map has one. An author's own need not.
    nonisolated(unsafe) private(set) static var hasMenu = false
    /// Whether this world is what is behind the menu.
    nonisolated(unsafe) private(set) static var isMenu = false
    /// The level that was asked for with this match.
    nonisolated(unsafe) private(set) static var level: Int?
    /// Whether another world is about to begin.
    static var isEnding: Bool { next != nil }
    /// Why the last match could not be gone on with, for the menu to say.
    nonisolated(unsafe) static var word: String?

    /// Whether a saved match is on its way back, and not to be looked at yet.
    static var isReturning: Bool { back != nil }
    /// Who is there still and was gone when the match was saved.
    static var leaving: Set<Entity> { back?.leaving ?? [] }

    // --- Which it is -----------------------------------------------------------------------------

    /// Asked by whoever needs to know as they are ready, each in their turn. A map without a menu is a match.
    static func open(beside entity: Entity) {
        guard !isOpen else { return }
        isOpen = true
        hasMenu = SceneTree.find("../Menu", from: entity) != nil
        let isMatch =
            getenv(variable).map { String(cString: $0) } == "match"
            || !hasMenu
        switch next ?? (isMatch ? .match(level: nil) : .menu) {
        case .menu: isMenu = hasMenu
        case .match(let level): self.level = level
        case .save(let file, let name): back = Return(file: file, name: name)
        }
        next = nil
    }

    /// The world is over: said by everybody who opens it, as a map need not have them all.
    static func close() {
        if let back, next == nil {
            // The engine gave it up at the end of the second step, and had the world start over.
            word = "\(back.name) \(SaveFile.Refusal.damaged.words)"
            next = .menu
        }
        (isOpen, hasMenu, isMenu, level, back) = (false, false, false, nil, nil)
        Source.forget()
    }

    /// Has the world start over as `beginning`. Where it cannot, nothing has changed.
    static func begin(_ beginning: Beginning) throws {
        try Play.restart()
        next = beginning
    }

    // --- Who has something to remember -----------------------------------------------------------

    static func enter(_ one: any Keeper) { keepers[one.entity] = one }
    static func leave(_ one: any Keeper) {
        if keepers[one.entity] === one { keepers[one.entity] = nil }
    }

    /// Whether whoever asks has a fixed step now. Not behind the menu, where the map stands still, nor while a match
    /// is on its way back.
    static func runs() throws -> Bool {
        // Nor in what is left of a world that is about to start over.
        if isMenu || next != nil { return false }
        guard let back else { return true }
        let step = try Time.now.tick
        guard let asked = back.asked else {
            self.back?.asked = step
            try ask(back)
            return false
        }
        if step == asked { return false }
        guard step == asked + 1 else {
            guard back.leaving.isDisjoint(with: keepers.keys) else {
                try giveUp(.damaged)
                return false
            }
            self.back = nil
            return true
        }
        if !back.isKnown {
            self.back?.isKnown = true
            do {
                try remind(from: back.file.game)
            } catch is Archive.Spoilt {
                try giveUp(.damaged)
            }
        }
        return false
    }

    private static func ask(_ back: Return) throws {
        do {
            try Play.goOn(from: back.file.engine)
        } catch CyberdyneError.status(let code, _) {
            try giveUp(code == .versionMismatch ? .engine : code == .notFound ? .map : .damaged)
        }
    }

    /// Back to the menu, which says why. This world stays covered until it is gone.
    private static func giveUp(_ refusal: SaveFile.Refusal) throws {
        word = back.map { "\($0.name) \(refusal.words)" }
        try begin(.menu)
    }

    /// Everybody has what they knew, those too who have no step of their own.
    private static func remind(from bytes: [UInt8]) throws {
        var archive = Archive(reading: bytes)
        var parts: [Entity: [UInt8]] = [:]
        try archive.keep(&parts, blank: []) { try $0.keep(&$1) }
        guard Set(parts.keys).isSubset(of: keepers.keys) else { throw Archive.Spoilt() }
        back?.leaving = Set(keepers.keys).subtracting(parts.keys)
        try keepShared(in: &archive)
        guard archive.isSpent else { throw Archive.Spoilt() }
        for (entity, bytes) in parts {
            var own = Archive(reading: bytes)
            try keepers[entity]?.keep(in: &own)
            guard own.isSpent else { throw Archive.Spoilt() }
        }
    }

    // --- A match as a file -----------------------------------------------------------------------

    /// The match as it stands between two steps, asked in a frame.
    static func file(_ head: SaveFile.Head) throws -> SaveFile {
        let engine = try Play.state()
        var archive = Archive()
        var parts = try keepers.mapValues { one in
            var own = Archive()
            try one.keep(in: &own)
            return own.bytes
        }
        try archive.keep(&parts, blank: []) { try $0.keep(&$1) }
        try keepShared(in: &archive)
        return SaveFile(head: head, game: archive.bytes, engine: engine)
    }

    private static func keepShared(in archive: inout Archive) throws {
        try Source.keepOrder(in: &archive)
        for side in 0..<2 { try Realm.of(side).keep(in: &archive) }
    }
}
