// SPDX-License-Identifier: MIT
// Motion.swift — what a unit is seen to do. It follows the rules and tells them nothing: whoever has a body says in
// every fixed step what they are at, and the motion goes on from there. tools/content/rts_units_motion.py makes the
// clips to fit: a blow falls at the start of its own, and a tool strikes in the middle.

import CyberdyneKit

/// The rigs, each of which is its model's name in characters/.
enum Rig: String {
    case swordsman
    case archer
    case worker
}

/// The states of their graphs. Not every rig has every one.
enum Act: String {
    case idle
    case guarding = "guard"
    case run
    case strike
    case dig
    case chop
    case hammer
    case fall
    case lying
}

/// What a unit that stands is at.
enum Doing {
    case nothing
    /// Before an enemy, and between two blows.
    case ready
    /// One stroke after another, as far apart as their motion is long. `begins` in the step in which one does.
    case strokes(Act, begins: Bool)
}

struct Motion {
    /// Seconds from one motion to the next, and to a stroke, which does not wait.
    private static let change: Float = 0.2
    private static let sudden: Float = 0.1

    private let animator: Animator
    private(set) var act = Act.idle

    /// Gives `entity` the motions of `rig`, or takes up the ones it has.
    init(of entity: Entity, as rig: Rig) throws {
        do {
            animator = try Animator.attach(to: entity, rig: rig.rawValue)
        } catch CyberdyneError.status(.alreadyExists, _) {
            animator = Animator(entity)
        }
    }

    /// A motion cannot be gone on with from its middle. One of strokes waits for the next of them.
    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&act)
        guard archive.isReading else { return }
        switch act {
        case .strike: act = .guarding
        case .dig, .chop, .hammer: act = .idle
        case .fall: act = .lying
        default: break
        }
        if act != .idle { try begin(act, over: 0) }
    }

    /// One fixed step.
    mutating func step(runs: Bool, _ doing: Doing) throws {
        if runs { return try hold(.run) }
        switch doing {
        case .nothing: try hold(.idle)
        case .ready: try hold(.guarding)
        case .strokes(let act, let begins):
            // One that is at it already goes on: its motion is as long as it is from one stroke to the next.
            guard act != self.act else { return }
            if begins { return try begin(act, over: Motion.sudden) }
            try hold(act == .strike ? .guarding : .idle)
        }
    }

    /// Goes on with it, or changes to it.
    private mutating func hold(_ next: Act) throws {
        if next != act { try begin(next, over: Motion.change) }
    }

    mutating func begin(_ next: Act, over seconds: Float) throws {
        act = next
        try animator.play(next.rawValue, crossfade: seconds)
    }
}
