// SPDX-License-Identifier: MIT
// Temper.swift — how well and how often an opponent decides, in numbers that the map gives. It has no rule in
// it: whoever plays with it has the same purse, the same prices and the same eyes as anybody.

import CyberdyneKit

@Behaviour(name: "Temper", schema: 1)
final class Temper: Behaviour {
    /// Fixed steps from one thought to the next.
    @Export(range: 12...3600) var pause: Int = 60
    /// How many workers it wants, how many of them put up a building, and how many barracks it wants.
    @Export(range: 1...200) var workers: Int = 20
    @Export(range: 1...12) var builders: Int = 3
    @Export(range: 1...12) var barracks: Int = 2
    /// How many it has wait in one building, and how many of its army are archers, from 0 to 1.
    @Export(range: 1...8) var queue: Int = 2
    @Export(range: 0...1) var archers: Float = 0.35
    /// The army it attacks with, and the fixed steps after which it goes with half of that.
    @Export(range: 1...300) var army: Int = 24
    @Export(range: 60...100_000) var patience: Int = 5400
    /// How many times stronger than those it sent an enemy may be before it calls them back.
    @Export(range: 0.1...20) var nerve: Float = 1.8
    /// Fixed steps from one scout to the next.
    @Export(range: 60...100_000) var scouting: Int = 1800

    static let names = ["Easy", "Normal", "Hard"]
    /// From the easiest to the hardest, as they are on the map.
    nonisolated(unsafe) private(set) static var all: [Temper] = []

    override func onReady() throws { Temper.all.append(self) }
    override func onDestroy() throws { Temper.all.removeAll { $0 === self } }
}

/// Chance that is the same in every run: numbers that follow from a seed (SplitMix64).
struct Dice {
    private var state: UInt64

    init(seed: Int) { state = UInt64(bitPattern: Int64(seed)) &* 0x9E37_79B9_7F4A_7C15 }

    private mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var mixed = state
        mixed = (mixed ^ (mixed >> 30)) &* 0xBF58_476D_1CE4_E5B9
        mixed = (mixed ^ (mixed >> 27)) &* 0x94D0_49BB_1331_11EB
        return mixed ^ (mixed >> 31)
    }

    mutating func keep(in archive: inout Archive) throws { try archive.keep(&state) }

    /// From 0 to `sides` less one.
    mutating func roll(_ sides: Int) -> Int { Int(next() % UInt64(max(sides, 1))) }
}
