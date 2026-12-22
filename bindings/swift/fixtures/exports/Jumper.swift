// SPDX-License-Identifier: MIT
// The Swift side of ABI 1.22's two suites over a REAL module:
//
//   integration.editor_backend_behaviour  built as a shared library, the editor lists this class's
//                                         exports and an authored override reaches the instance
//   integration.swift_static              built as a static archive, linked into the test
//                                         executable and brought up with no library opened
//
// `bounces` counts fixed steps, so a suite can see the behaviour ran after it was configured.
import CyberdyneKit

@Behaviour(name: "Jumper", schema: 1)
final class Jumper: Behaviour {
    @Export(range: 0...20) var jumpVelocity: Float = 8
    @Export(range: 1...9) var lives: Int = 3
    @Export var title: String = "rookie"
    @Export var bounces: Int = 0

    override func onFixedUpdate(_ delta: Double) throws {
        bounces += 1
    }
}

@GameModule
enum ExportsFixture: GameModule {
    static let behaviours: [any BehaviourClass.Type] = [Jumper.self]
}
