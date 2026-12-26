// SPDX-License-Identifier: MIT
// Soldier.swift — one of the army: an agent of the crowd that jogs, facing where it goes, while it
// moves. Where to is the Commander's to say, to all it sends at once.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

@Behaviour(name: "Soldier", schema: 1)
final class Soldier: Behaviour {
    @Export(range: 0...12) var speed: Float = 4

    /// Metres a second from which it jogs, and the seconds between standing and jogging.
    private static let stirring: Float = 0.5
    private static let change: Float = 0.2
    /// Fixed steps without a stride that are standing.
    private static let standing = 6
    /// Metres from the ground to the node, which is the middle of the model.
    private static let middle: Float = 0.9
    /// Radians a second it turns by at most.
    private static let turning: Float = 8

    private var last = Vec3()
    private var heading: Float = 0
    private var jogs = false
    private var still = 0
    private var animator: Animator?

    override func onReady() throws {
        let place = try Placement(entity, in: world)
        last = try place.position()
        if let ground = try Ground.under(last) {
            last = Vec3(x: ground.x, y: ground.y + Soldier.middle, z: ground.z)
            try place.setPosition(last)
        }
        animator = try Animator.attach(to: entity, rig: "soldier")
        try NavAgent(entity).configure(
            NavAgent.Parameters(
                radius: 0.4, height: 1.8, maxSpeed: speed, maxAcceleration: 20,
                arrivalDistance: 0.3))
    }

    override func onFixedUpdate(_ delta: Double) throws {
        let step = Float(delta)
        let place = try Placement(entity, in: world)
        let here = try place.position()
        let moved = Vec3(x: here.x - last.x, y: 0, z: here.z - last.z)
        last = here
        try stride(sqrtf(moved.x * moved.x + moved.z * moved.z) / step)
        guard jogs, moved.x != 0 || moved.z != 0 else { return }
        // The model faces -Z.
        let off = remainderf(atan2f(-moved.x, -moved.z) - heading, 2 * .pi)
        heading += min(max(off, -Soldier.turning * step), Soldier.turning * step)
        try place.setHeading(heading)
    }

    /// Jogs while it moves, and stands otherwise.
    private func stride(_ pace: Float) throws {
        still = pace > Soldier.stirring ? 0 : still + 1
        guard jogs ? still == Soldier.standing : still == 0 else { return }
        jogs.toggle()
        try animator?.play(jogs ? "jog" : "idle", crossfade: Soldier.change)
    }
}
