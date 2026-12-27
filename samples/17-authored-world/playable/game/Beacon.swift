// SPDX-License-Identifier: MIT
// Beacon.swift — turns in place, and hurries while the player is near.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

@Behaviour(name: "Beacon", schema: 1)
final class Beacon: Behaviour {
    @Export(range: 0...360) var degreesPerSecond: Float = 45
    @Export(range: 0...50) var reach: Float = 4

    @Node("../Player") var player: Entity?

    private var angle: Float = 0

    override func onFixedUpdate(_ delta: Double) throws {
        let here = try Placement(entity, in: world)
        var rate = degreesPerSecond
        if let player {
            let from = try SceneTree.pose(of: entity).position
            let to = try SceneTree.pose(of: player).position
            let x = to.x - from.x
            let z = to.z - from.z
            rate *= x * x + z * z < reach * reach ? 4 : 1
        }
        angle = fmodf(angle + rate * Float(delta), 360)
        let half = angle * .pi / 360
        try here.setTurn(sine: sinf(half), cosine: cosf(half))
    }
}
