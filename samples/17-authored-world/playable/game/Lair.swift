// SPDX-License-Identifier: MIT
// Lair.swift — a volume with nothing to see in it: whoever plays and comes in carries the relic off.

import CyberdyneKit

@Behaviour(name: "Lair", schema: 1)
final class Lair: Behaviour {
    /// How far above the player's middle the relic is carried.
    @Export(range: 0...5) var carried: Float = 1.5
    /// What the world shows of it: how often the player came in and went out.
    @Export var entered: Int = 0
    @Export var left: Int = 0

    @Node("../Player") var player: Entity?
    @Node("../Relic") var relic: Entity?

    override func onTriggerEnter(_ collision: Collision) throws {
        entered += collision.other == player ? 1 : 0
    }

    override func onTriggerExit(_ collision: Collision) throws {
        left += collision.other == player ? 1 : 0
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard entered > 0, let player, let relic else { return }
        var place = try Placement(player, in: world).position()
        place.y += carried
        try Placement(relic, in: world).setPosition(place)
    }
}
