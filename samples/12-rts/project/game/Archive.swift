// SPDX-License-Identifier: MIT
// Archive.swift — a match as bytes, written and read by the same lines: whoever has something to be kept has one
// `keep`, which writes what it has into an archive that writes, and has what was written after one that reads.
// Asks the engine for nothing.

import CyberdyneKit

struct Archive {
    /// What was read is not what is written: the file is of another making, however whole it is.
    struct Spoilt: Error {}

    private(set) var bytes: [UInt8]
    let isReading: Bool
    private var place = 0

    /// One that writes.
    init() {
        bytes = []
        isReading = false
    }

    /// One that reads `bytes`.
    init(reading bytes: [UInt8]) {
        self.bytes = bytes
        isReading = true
    }

    /// Whether all of it has been read.
    var isSpent: Bool { place == bytes.count }

    // --- Numbers ---------------------------------------------------------------------------------

    /// The lowest byte first, on every machine.
    private mutating func number(_ value: UInt64, _ size: Int) throws -> UInt64 {
        guard isReading else {
            for byte in 0..<size {
                bytes.append(UInt8(truncatingIfNeeded: value >> UInt64(8 * byte)))
            }
            return value
        }
        guard bytes.count - place >= size else { throw Spoilt() }
        defer { place += size }
        return (0..<size).reduce(0) { $0 | UInt64(bytes[place + $1]) << UInt64(8 * $1) }
    }

    mutating func keep(_ value: inout UInt64) throws { value = try number(value, 8) }
    mutating func keep(_ value: inout Int) throws {
        value = Int(Int64(bitPattern: try number(UInt64(bitPattern: Int64(value)), 8)))
    }
    mutating func keep(_ value: inout UInt32) throws {
        value = UInt32(truncatingIfNeeded: try number(UInt64(value), 4))
    }
    mutating func keep(_ value: inout Float) throws {
        value = Float(
            bitPattern: UInt32(truncatingIfNeeded: try number(UInt64(value.bitPattern), 4)))
    }
    mutating func keep(_ value: inout Double) throws {
        value = Double(bitPattern: try number(value.bitPattern, 8))
    }
    mutating func keep(_ value: inout Bool) throws { value = try number(value ? 1 : 0, 1) != 0 }

    // --- What is made of them --------------------------------------------------------------------

    mutating func keep(_ value: inout Vec3) throws {
        try keep(&value.x)
        try keep(&value.y)
        try keep(&value.z)
    }

    /// Everybody has the number again that they had, when a match is gone on with.
    mutating func keep(_ value: inout Entity) throws { try keep(&value.bits) }

    mutating func keep(_ value: inout String) throws {
        var text = Array(value.utf8)
        try keep(&text)
        value = String(decoding: text, as: UTF8.self)
    }

    mutating func keep(_ value: inout [UInt8]) throws {
        var count = value.count
        try keep(&count)
        guard isReading else {
            bytes += value
            return
        }
        guard count >= 0, count <= bytes.count - place else { throw Spoilt() }
        value = Array(bytes[place..<(place + count)])
        place += count
    }

    /// One of a kind's few, by its raw value.
    mutating func keep<Kind: RawRepresentable>(_ value: inout Kind) throws
    where Kind.RawValue == Int {
        var raw = value.rawValue
        try keep(&raw)
        guard let kind = Kind(rawValue: raw) else { throw Spoilt() }
        value = kind
    }
    mutating func keep<Kind: RawRepresentable>(_ value: inout Kind) throws
    where Kind.RawValue == String {
        var raw = value.rawValue
        try keep(&raw)
        guard let kind = Kind(rawValue: raw) else { throw Spoilt() }
        value = kind
    }

    /// What may be missing; `blank` is what it is read into.
    mutating func keep<Value>(
        _ value: inout Value?, blank: Value, _ each: (inout Archive, inout Value) throws -> Void
    ) throws {
        var isThere = value != nil
        try keep(&isThere)
        guard isThere else {
            value = nil
            return
        }
        var one = value ?? blank
        try each(&self, &one)
        value = one
    }

    /// Any number of them, in their order.
    mutating func keep<Value>(
        _ values: inout [Value], blank: Value, _ each: (inout Archive, inout Value) throws -> Void
    ) throws {
        var count = values.count
        try keep(&count)
        if isReading {
            // Each takes a byte at least, so a count that is nonsense asks for no memory.
            guard count >= 0, count <= bytes.count - place else { throw Spoilt() }
            values = [Value](repeating: blank, count: count)
        }
        for index in values.indices { try each(&self, &values[index]) }
    }

    mutating func keep(_ values: inout [Entity]) throws {
        try keep(&values, blank: .null) { try $0.keep(&$1) }
    }
    mutating func keep(_ values: inout [Int]) throws {
        try keep(&values, blank: 0) { try $0.keep(&$1) }
    }
    mutating func keep(_ values: inout [Bool]) throws {
        try keep(&values, blank: false) { try $0.keep(&$1) }
    }
    mutating func keep(_ value: inout Entity?) throws {
        try keep(&value, blank: .null) { try $0.keep(&$1) }
    }
    mutating func keep(_ value: inout Vec3?) throws {
        try keep(&value, blank: Vec3()) { try $0.keep(&$1) }
    }
    mutating func keep(_ value: inout UInt32?) throws {
        try keep(&value, blank: 0) { try $0.keep(&$1) }
    }
    mutating func keep(_ value: inout Int?) throws {
        try keep(&value, blank: 0) { try $0.keep(&$1) }
    }

    /// What a dictionary has, by the order of its keys' numbers: its own differs from run to run.
    mutating func keep<Value>(
        _ values: inout [Entity: Value], blank: Value,
        _ each: (inout Archive, inout Value) throws -> Void
    ) throws {
        var pairs = values.sorted { $0.key.bits < $1.key.bits }.map {
            (who: $0.key, what: $0.value)
        }
        try keep(&pairs, blank: (.null, blank)) { archive, pair in
            try archive.keep(&pair.who)
            try each(&archive, &pair.what)
        }
        if isReading { values = Dictionary(pairs.map { ($0.who, $0.what) }) { first, _ in first } }
    }

    // --- Who is known by a behaviour -------------------------------------------------------------

    /// One of `all`, known by its entity.
    mutating func keep<One: Behaviour>(_ one: inout One, among all: [One]) throws {
        var entity = one.entity
        try keep(&entity)
        guard isReading else { return }
        guard let found = all.first(where: { $0.entity == entity }) else { throw Spoilt() }
        one = found
    }

    mutating func keep<One: Behaviour>(_ one: inout One?, among all: [One]) throws {
        var entity = one?.entity
        try keep(&entity)
        guard isReading else { return }
        one = try entity.map { entity in
            guard let found = all.first(where: { $0.entity == entity }) else { throw Spoilt() }
            return found
        }
    }

    mutating func keep<One: Behaviour>(_ those: inout [One], among all: [One]) throws {
        var entities = those.map(\.entity)
        try keep(&entities)
        guard isReading else { return }
        let known = Dictionary(all.map { ($0.entity, $0) }) { first, _ in first }
        those = try entities.map {
            guard let found = known[$0] else { throw Spoilt() }
            return found
        }
    }
}
