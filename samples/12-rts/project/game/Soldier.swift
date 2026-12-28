// SPDX-License-Identifier: MIT
// Soldier.swift — one of the army. Where to is the Commander's to say, to all it sends at once.

import CyberdyneKit

@Behaviour(name: "Soldier", schema: 1)
final class Soldier: Behaviour {
    @Export(range: 0...12) var speed: Float = 4
    /// Whose it is.
    @Export(range: 0...7) var side: Int = 0

    private var gait: Gait?

    override func onReady() throws {
        gait = try Gait(entity, in: world, speed: speed)
        Realm.of(side).enlist(entity)
    }

    override func onFixedUpdate(_ delta: Double) throws {
        try gait?.step(delta)
    }

    override func onDestroy() throws {
        Realm.of(side).dismiss(entity)
    }
}
