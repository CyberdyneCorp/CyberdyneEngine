// SPDX-License-Identifier: MIT
// Saves.swift — the places a match can be saved in, and what is in each. The files are the player's, where the
// packaged game keeps them; the editor's Play has nowhere to.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

enum Saves {
    struct Slot: Equatable {
        let name: String
        let file: String
    }

    enum Content: Equatable {
        case empty
        case match(SaveFile.Head)
        case refused(SaveFile.Refusal)

        var head: SaveFile.Head? {
            if case .match(let head) = self { return head }
            return nil
        }
    }

    /// Written by the game, now and then and when the player leaves a match.
    static let auto = Slot(name: "Autosave", file: "autosave.cyridge")
    /// Written by the player.
    static let own = (1...4).map { Slot(name: "Slot \($0)", file: "slot-\($0).cyridge") }
    static let all = [auto] + own

    /// Whether there is anywhere to save.
    static var areKept: Bool { (try? UserData.read(auto.file, first: 1)) != nil || isEmpty(auto) }

    private static func isEmpty(_ slot: Slot) -> Bool {
        do { return try UserData.read(slot.file, first: 1) == nil } catch { return false }
    }

    /// What is in `slot`, by the head of its file.
    static func look(at slot: Slot) throws -> Content {
        guard let (head, size) = try UserData.read(slot.file, first: SaveFile.headSize) else {
            return .empty
        }
        do {
            return .match(try SaveFile.head(from: head, size: size))
        } catch let refusal as SaveFile.Refusal {
            return .refused(refusal)
        }
    }

    /// The save that was made last.
    static func latest() throws -> (slot: Slot, head: SaveFile.Head)? {
        try all.compactMap { slot in try look(at: slot).head.map { (slot: slot, head: $0) } }
            .max { $0.head.date < $1.head.date }
    }

    static func read(_ slot: Slot) throws -> SaveFile? {
        try UserData.read(slot.file).map { try SaveFile(from: $0) }
    }

    /// In the place of what was there, which stays when this is cut short.
    static func write(_ file: SaveFile, to slot: Slot) throws {
        try UserData.write(slot.file, bytes: try file.bytes())
    }

    // --- In words --------------------------------------------------------------------------------

    /// "29 Dec 2026 21:03   Hard   12 min 30 s"
    static func words(for head: SaveFile.Head) -> String {
        let level = Temper.names.indices.contains(head.level) ? Temper.names[head.level] : "?"
        return "\(date(head.date))   \(level)   \(head.seconds / 60) min \(head.seconds % 60) s"
    }

    static var now: Int { Int(time(nil)) }

    /// By the player's own clock.
    private static func date(_ seconds: Int) -> String {
        var (moment, parts) = (time_t(seconds), tm())
        #if canImport(ucrt)
        guard localtime_s(&parts, &moment) == 0 else { return "?" }
        #else
        guard localtime_r(&moment, &parts) != nil else { return "?" }
        #endif
        let months = [
            "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
        ]
        guard months.indices.contains(Int(parts.tm_mon)) else { return "?" }
        func two(_ number: Int32) -> String { number < 10 ? "0\(number)" : "\(number)" }
        return "\(parts.tm_mday) \(months[Int(parts.tm_mon)]) \(Int(parts.tm_year) + 1900) "
            + "\(two(parts.tm_hour)):\(two(parts.tm_min))"
    }
}
