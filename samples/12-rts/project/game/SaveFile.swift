// SPDX-License-Identifier: MIT
// SaveFile.swift — a saved match as a file: what a list shows of it before it is read, and what is in it. Whatever
// is not whole, not ours or not of this version is refused here, before anything of a match is touched.
//
//     "CYRIDGE\0"  version  date  level  seconds  size of the rest  its sum  the sum of the head
//     the game's own part, and then the engine's
//
// Every number has eight bytes, the lowest first. Asks the engine for nothing.

import CyberdyneKit

struct SaveFile {
    /// What a list shows of a save.
    struct Head: Equatable {
        /// Seconds since 1970, by the machine's clock.
        var date = 0
        var level = 0
        /// How long was played.
        var seconds = 0
    }

    enum Refusal: Error, Equatable {
        case foreign
        case newer
        case older
        case damaged
        /// The engine that wrote it was another, or the map has been changed since.
        case engine
        case map

        /// Goes on from the save's name.
        var words: String {
            switch self {
            case .foreign: return "is not a save of this game"
            case .newer: return "was made by a newer version of the game"
            case .older: return "was made by an older version of the game"
            case .damaged: return "is damaged"
            case .engine: return "was made by another version of the game"
            case .map: return "is not of this map"
            }
        }
    }

    let head: Head
    /// What the behaviours know, and the state that the engine gave.
    let game: [UInt8]
    let engine: [UInt8]

    /// Another whenever any `keep` writes something else.
    static let version = 1
    private static let magic: [UInt8] = Array("CYRIDGE\0".utf8)
    static let headSize = magic.count + 7 * 8

    // --- Writing ---------------------------------------------------------------------------------

    func bytes() throws -> [UInt8] {
        var rest = Archive()
        var (game, engine) = (self.game, self.engine)
        try rest.keep(&game)
        try rest.keep(&engine)
        var fields = [
            SaveFile.version, head.date, head.level, head.seconds, rest.bytes.count,
            SaveFile.sum(of: rest.bytes),
        ]
        var front = Archive()
        for index in fields.indices { try front.keep(&fields[index]) }
        var sum = SaveFile.sum(of: front.bytes)
        try front.keep(&sum)
        return SaveFile.magic + front.bytes + rest.bytes
    }

    init(head: Head, game: [UInt8], engine: [UInt8]) {
        (self.head, self.game, self.engine) = (head, game, engine)
    }

    // --- Reading ---------------------------------------------------------------------------------

    /// What the first `headSize` bytes of a file of `size` bytes say.
    static func head(from bytes: [UInt8], size: Int) throws -> Head {
        try front(from: bytes, size: size).head
    }

    init(from bytes: [UInt8]) throws {
        let front = try SaveFile.front(from: bytes, size: bytes.count)
        let rest = Array(bytes[SaveFile.headSize...])
        guard SaveFile.sum(of: rest) == front.sum else { throw Refusal.damaged }
        var archive = Archive(reading: rest)
        var (game, engine): ([UInt8], [UInt8]) = ([], [])
        do {
            try archive.keep(&game)
            try archive.keep(&engine)
        } catch { throw Refusal.damaged }
        guard archive.isSpent else { throw Refusal.damaged }
        self.init(head: front.head, game: game, engine: engine)
    }

    private static func front(from bytes: [UInt8], size: Int) throws -> (head: Head, sum: Int) {
        // So short a file may be the start of one of ours, and an empty one is what a full disk leaves.
        guard magic.starts(with: bytes.prefix(magic.count)) else { throw Refusal.foreign }
        guard bytes.count >= headSize else { throw Refusal.damaged }
        var archive = Archive(reading: Array(bytes[magic.count..<headSize]))
        var fields = [Int](repeating: 0, count: 7)
        for index in fields.indices { try archive.keep(&fields[index]) }
        // The version comes first in every version, and says nothing when the head was changed.
        guard fields[6] == sum(of: Array(bytes[magic.count..<(headSize - 8)])) else {
            // One of another version may have another head, so its sum is no use.
            if fields[0] > version, fields[0] < 1000 { throw Refusal.newer }
            throw Refusal.damaged
        }
        guard fields[0] <= version else { throw Refusal.newer }
        guard fields[0] == version else { throw Refusal.older }
        guard fields[4] == size - headSize else { throw Refusal.damaged }
        return (Head(date: fields[1], level: fields[2], seconds: fields[3]), fields[5])
    }

    /// FNV-1a over eight bytes at a time, and over the length: any change of one of them is another sum.
    private static func sum(of bytes: [UInt8]) -> Int {
        var hash: UInt64 = 0xCBF2_9CE4_8422_2325 ^ UInt64(bytes.count)
        func mix(_ word: UInt64) {
            hash = (hash ^ word) &* 0x0000_0100_0000_01B3
            hash ^= hash >> 29
        }
        bytes.withUnsafeBytes { raw in
            let whole = raw.count / 8
            for index in 0..<whole {
                mix(
                    UInt64(
                        littleEndian: raw.loadUnaligned(fromByteOffset: 8 * index, as: UInt64.self))
                )
            }
            for index in (8 * whole)..<raw.count { mix(UInt64(raw[index])) }
        }
        return Int(bitPattern: UInt(truncatingIfNeeded: hash))
    }
}
