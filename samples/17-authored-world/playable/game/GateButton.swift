// SPDX-License-Identifier: MIT
// GateButton.swift — a post that opens the gate when something heavy enough is pushed against it.

import CyberdyneKit

@Behaviour(name: "GateButton", schema: 1)
final class GateButton: Behaviour {
    /// How high the gate rises, and how fast.
    @Export(range: 0...10) var lift: Float = 2
    @Export(range: 0.1...5) var liftSpeed: Float = 1
    /// What the world shows of it: how often it was struck, and how far the gate is up.
    @Export var strikes: Int = 0
    @Export var opened: Float = 0

    @Node("../Gate") var gate: Entity?

    /// The hoist, for as long as the gate moves.
    private var hoist: Voice?

    override func onReady() throws {
        guard gate != nil else { throw YardError.noGate }
    }

    override func onCollisionEnter(_ collision: Collision) throws {
        strikes += 1
        try Audio.play(Audio.cue("button"), attachedTo: entity)
        if strikes == 1, let gate {
            hoist = try Audio.play(Audio.cue("gate"), attachedTo: gate)
        }
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard strikes > 0, let gate else { return }
        // The gate is a kinematic body, so it is moved by its velocity: the solver carries it there and
        // pushes what is in its way. The last step is only as long as what is left.
        let step = min(liftSpeed * Float(delta), lift - opened)
        try RigidBody(gate).setVelocity(
            linear: Vec3(x: 0, y: step / Float(delta), z: 0))
        opened += step
        if opened >= lift, let moving = hoist {
            try moving.stop(fadeOut: 0.25)
            hoist = nil
        }
    }
}

enum YardError: Error {
    case noGate
    case nothingToGuard
}
