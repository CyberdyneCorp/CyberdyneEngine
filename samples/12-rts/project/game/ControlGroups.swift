// SPDX-License-Identifier: MIT
// ControlGroups.swift — the units kept under a number, so that one key picks them again. One may be in
// several. Asks the engine for nothing.

import CyberdyneKit

struct ControlGroups {
    /// What a number asks for.
    enum Wish {
        /// The units selected are its group from now on, or join it.
        case set
        case add
        /// Its units are selected.
        case recall
    }

    enum Answer: Equatable {
        case select([Entity])
        /// Its number was pressed twice, so the camera goes there as well.
        case visit([Entity])
        case nothing(String)
    }

    static let count = 9
    /// Seconds within which a second press of the same number is one of two.
    private static let twice = 0.4

    private var members = [[Entity]](repeating: [], count: ControlGroups.count)
    private var last: (group: Int, at: Double)?
    private var now = 0.0

    /// How many each has.
    var sizes: [Int] { members.map(\.count) }

    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&members, blank: []) { try $0.keep(&$1) }
        guard members.count == ControlGroups.count else { throw Archive.Spoilt() }
    }

    mutating func advance(_ delta: Double) { now += delta }

    /// Lets go of those that are not to be kept.
    mutating func keep(_ wanted: (Entity) -> Bool) {
        for group in members.indices { members[group].removeAll { !wanted($0) } }
    }

    /// The number of `group`, which counts from 0, was pressed while `chosen` were selected.
    mutating func press(_ group: Int, _ wish: Wish, with chosen: [Entity]) -> Answer? {
        guard wish == .recall else {
            last = nil
            guard !chosen.isEmpty else { return .nothing("Select units to make them group \(group + 1)") }
            let before = wish == .add ? members[group] : []
            let already = Set(before)
            members[group] = before + chosen.filter { !already.contains($0) }
            return nil
        }
        let units = members[group]
        guard !units.isEmpty else {
            return .nothing("Nobody is in group \(group + 1): Ctrl and \(group + 1) makes one")
        }
        defer { last = (group, now) }
        if let last, last.group == group, now - last.at <= ControlGroups.twice { return .visit(units) }
        return .select(units)
    }
}
