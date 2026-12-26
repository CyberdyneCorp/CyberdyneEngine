// SPDX-License-Identifier: MIT
// Guard.swift — stands until the relic is moved, then finds its way to whoever moved it.

import CyberdyneKit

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

    private var relicAt = Vec3()
    private var last = Vec3()
    private var ticks = 0
    private var agent: NavAgent { NavAgent(entity) }
    private var character: CharacterController { CharacterController(entity) }

    override func onReady() throws {
        guard player != nil, let relic else { throw YardError.nothingToGuard }
        relicAt = try Placement(relic, in: world).position()
        last = try Placement(entity, in: world).position()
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
        walked += Guard.level(here, last).squareRoot()
        last = here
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
