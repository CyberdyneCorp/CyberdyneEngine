// SPDX-License-Identifier: MIT
// Guard.swift — stands until the relic is moved, then finds its way to whoever moved it. It is posed by the
// rig that characters/guard.cyanimgraph bakes.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

@Behaviour(name: "Guard", schema: 1)
final class Guard: Behaviour {
    @Export(range: 0...12) var speed: Float = 4
    /// How near counts as caught, in metres.
    @Export(range: 0.5...5) var reach: Float = 1.2
    /// What the world shows of it: whether it caught the player, and the metres it walked to.
    @Export var caught: Bool = false
    @Export var walked: Float = 0

    @Node("../Player") var player: Entity?
    @Node("../Relic") var relic: Entity?

    /// Ticks between two looks at where the player is now.
    private static let glance = 20
    /// Metres a second from which it jogs, and the seconds between standing and jogging.
    private static let stirring: Float = 0.5
    private static let change: Float = 0.2
    /// Ticks without a step that are standing. Each new path costs it one, in the middle of its run.
    private static let standing = 6
    /// Radians a second it turns by at most.
    private static let turning: Float = 8

    private var relicAt = Vec3()
    private var last = Vec3()
    private var ticks = 0
    private var heading: Float = 0
    private var jogs = false
    private var still = 0
    private var animator: Animator?
    private var agent: NavAgent { NavAgent(entity) }
    private var character: CharacterController { CharacterController(entity) }

    override func onReady() throws {
        guard player != nil, let relic else { throw YardError.nothingToGuard }
        relicAt = try Placement(relic, in: world).position()
        let placed = try Placement(entity, in: world)
        last = try placed.position()
        heading = try placed.heading()
        animator = try Animator.attach(to: entity, rig: "guard")
        try CharacterController.create(
            on: entity,
            CharacterController.Description(
                radius: 0.35, height: 1.8, stepOffset: 0.35, start: Pose(position: last)))
        try agent.configure(
            NavAgent.Parameters(
                radius: 0.4, height: 1.8, maxSpeed: speed, maxAcceleration: 20,
                arrivalDistance: 0.3))
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard let player, let relic else { return }
        let here = try character.state.position
        let moved = Vec3(x: here.x - last.x, y: 0, z: here.z - last.z)
        let distance = Guard.level(here, last).squareRoot()
        walked += distance
        last = here
        try show(moved, at: distance / Float(delta), for: Float(delta))
        let target = try Placement(player, in: world).position()
        let near = Guard.level(here, target) < reach * reach
        if try !caught && Guard.level(Placement(relic, in: world).position(), relicAt) > 0.01 {
            try near ? stop() : chase(target)
        }
        // On its way the agent moves the character. Standing, nothing does, and it would hang in the
        // air over a slope it had stopped on.
        let status = try agent.state.status
        if status != .following && status != .computing {
            try character.move(velocity: Vec3())
        }
    }

    /// Jogs, facing where it goes, while it moves; stands otherwise.
    private func show(_ moved: Vec3, at pace: Float, for step: Float) throws {
        still = pace > Guard.stirring ? 0 : still + 1
        if jogs ? still == Guard.standing : still == 0 {
            jogs.toggle()
            try animator?.play(jogs ? "jog" : "idle", crossfade: Guard.change)
        }
        guard jogs else { return }
        // The model faces -Z, as the player's camera does at a heading of zero.
        let off = remainderf(atan2f(-moved.x, -moved.z) - heading, 2 * .pi)
        heading += min(max(off, -Guard.turning * step), Guard.turning * step)
        try Placement(entity, in: world).setTurn(
            sine: sinf(heading * 0.5), cosine: cosf(heading * 0.5))
    }

    private func chase(_ target: Vec3) throws {
        if ticks % Guard.glance == 0 {
            try agent.move(to: target)
        }
        ticks += 1
    }

    private func stop() throws {
        caught = true
        try agent.stop()
    }

    /// The square of the distance between two places, seen from above.
    private static func level(_ one: Vec3, _ other: Vec3) -> Float {
        let x = one.x - other.x
        let z = one.z - other.z
        return x * x + z * z
    }
}
