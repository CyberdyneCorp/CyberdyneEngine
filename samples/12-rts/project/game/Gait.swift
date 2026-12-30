// SPDX-License-Identifier: MIT
// Gait.swift — the body of whoever walks: an agent of the crowd that jogs, facing where it goes, while
// it moves, and stands otherwise. Whose it is and where it goes are not its business.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

struct Gait {
    /// Metres from the ground to the node, which is the middle of the model.
    static let middle: Float = 0.9
    /// Metres a second from which it jogs, and the seconds between standing and jogging.
    private static let stirring: Float = 0.5
    private static let change: Float = 0.2
    /// Fixed steps without a stride that are standing.
    private static let standing = 6
    /// Radians a second it turns by at most.
    private static let turning: Float = 8

    private let entity: Entity
    private let speed: Float
    private let place: Placement
    private let animator: Animator
    private var last: Vec3
    private var heading: Float = 0
    private var jogs = false
    private var still = 0

    /// Puts `entity` on the ground under it, and makes it an agent of `speed` metres a second.
    init(_ entity: Entity, in world: World?, speed: Float) throws {
        self.entity = entity
        self.speed = speed
        place = try Placement(entity, in: world)
        last = try place.position()
        if let ground = try Ground.under(last) {
            last = Vec3(x: ground.x, y: ground.y + Gait.middle, z: ground.z)
            try place.setPosition(last)
        }
        animator = try Animator.attach(to: entity, rig: "soldier")
        try mind(others: true)
    }

    /// Where it is going is the engine's to know.
    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&last)
        try archive.keep(&heading)
        try archive.keep(&jogs)
        try archive.keep(&still)
        if archive.isReading, jogs { try animator.play("jog") }
    }

    /// Whether it steps aside for others, or passes through them.
    func mind(others: Bool) throws {
        try NavAgent(entity).configure(
            NavAgent.Parameters(
                radius: 0.4, height: 1.8, maxSpeed: speed, maxAcceleration: 20,
                arrivalDistance: 0.3, priority: others ? 0 : NavAgent.Parameters.unyielding))
    }

    /// Where it stood at the last step.
    var position: Vec3 { last }

    /// One fixed step. One that stands turns to `point`, when there is one.
    mutating func step(_ delta: Double, facing point: Vec3? = nil) throws {
        let step = Float(delta)
        let here = try place.position()
        var toward = Vec3(x: here.x - last.x, y: 0, z: here.z - last.z)
        last = here
        try stride(sqrtf(toward.x * toward.x + toward.z * toward.z) / step)
        if !jogs {
            guard let point else { return }
            toward = Vec3(x: point.x - here.x, y: 0, z: point.z - here.z)
        }
        guard toward.x != 0 || toward.z != 0 else { return }
        // The model faces -Z.
        let off = remainderf(atan2f(-toward.x, -toward.z) - heading, 2 * .pi)
        guard abs(off) > 0.001 else { return }
        heading += min(max(off, -Gait.turning * step), Gait.turning * step)
        try place.setHeading(heading)
    }

    /// Jogs while it moves, and stands otherwise.
    private mutating func stride(_ pace: Float) throws {
        still = pace > Gait.stirring ? 0 : still + 1
        guard jogs ? still == Gait.standing : still == 0 else { return }
        jogs.toggle()
        try animator.play(jogs ? "jog" : "idle", crossfade: Gait.change)
    }
}
