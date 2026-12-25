// SPDX-License-Identifier: MIT
// Walker.swift — the player: a character that walks where the camera looks, and the camera behind it.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

@Behaviour(name: "Walker", schema: 1)
final class Walker: Behaviour {
    @Export(range: 0...12) var speed: Float = 3
    @Export(range: 1...4) var sprint: Float = 1.8
    @Export(range: 0...12) var jumpSpeed: Float = 4.5
    @Export(range: 0.5...3) var height: Float = 1.8
    /// Metres the camera stays behind; 0 looks through the player's eyes.
    @Export(range: 0...20) var cameraDistance: Float = 5
    /// Which way the player starts facing, radians about +Y; 0 looks along -Z.
    @Export var heading: Float = 0
    @Export(range: 0...0.02) var radiansPerPixel: Float = 0.0025

    /// Metres between footfalls.
    @Export(range: 0.2...3) var stride: Float = 0.9

    private var pitch: Float = -0.25
    private var walked: Float = 0
    private var character: CharacterController { CharacterController(entity) }

    // The exports have their authored values from here on; `onCreate` runs before they are applied.
    override func onReady() throws {
        try CharacterController.create(
            on: entity,
            CharacterController.Description(
                radius: 0.35, height: height, stepOffset: 0.35,
                start: Pose(position: try Placement(entity, in: world).position())))
    }

    override func onFixedUpdate(_ delta: Double) throws {
        let step = Float(delta)
        let stick = try Input.action("look").axis2
        let mouse = try Input.action("pointer").axis2
        heading -= stick.x * 2.2 * step + mouse.x * radiansPerPixel
        pitch = min(max(pitch + stick.y * 1.6 * step + mouse.y * radiansPerPixel, -1.3), 0.9)

        let move = try Input.action("move").axis2
        let pace = speed * (try Input.action("sprint").pressed ? sprint : 1)
        let sine = sinf(heading)
        let cosine = cosf(heading)
        let velocity = Vec3(
            x: (cosine * move.x - sine * move.y) * pace, y: 0,
            z: (-sine * move.x - cosine * move.y) * pace)
        try stepSounds(after: pace * sqrtf(move.x * move.x + move.y * move.y) * step)
        let jumps = try Input.action("jump").pressCount > 0 && character.state.isGrounded
        try character.move(velocity: velocity, jump: jumps ? jumpSpeed : nil)
        try Placement(entity, in: world).setTurn(
            sine: sinf(heading * 0.5), cosine: cosf(heading * 0.5))
    }

    /// A footfall every `stride` metres on the ground, where the feet are.
    private func stepSounds(after distance: Float) throws {
        let state = try character.state
        guard state.isGrounded, distance > 0 else { return }
        walked += distance
        guard walked >= stride else { return }
        walked = 0
        var feet = state.position
        feet.y -= height * 0.5
        try Audio.play("step", at: feet)
    }

    override func onUpdate(_ delta: Double) throws {
        var eye = try character.state.position
        eye.y += height * 0.4
        try Camera.active()?.setTarget(
            CameraTarget(
                focus: .position(eye), yaw: heading, pitch: pitch, distance: cameraDistance))
    }
}
