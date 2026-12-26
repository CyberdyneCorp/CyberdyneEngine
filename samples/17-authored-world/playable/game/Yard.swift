// SPDX-License-Identifier: MIT
// Yard.swift — the behaviours of worlds/yard.cyworld, and what they share.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

/// What moves a node: its place under its parent, by the engine's reflected `LocalTransform`, which is
/// rotation x, y, z, w, then translation. Where it is in the world is `SceneTree.pose(of:)`.
struct Placement {
    private let world: World
    private let entity: Entity
    private let component: ComponentType

    init(_ entity: Entity, in world: World?) throws {
        guard let world else { throw CyberdyneError.invalidHandle }
        self.world = world
        self.entity = entity
        component = world.find(component: "cy::scene::LocalTransform")
    }

    func setPosition(_ position: Vec3) throws {
        try world.setFloat(position.x, entity, component, field: 4)
        try world.setFloat(position.y, entity, component, field: 5)
        try world.setFloat(position.z, entity, component, field: 6)
    }

    /// How far it is turned about the vertical, in radians, when it is turned about nothing else.
    func heading() throws -> Float {
        2 * atan2f(
            try world.float(entity, component, field: 1),
            try world.float(entity, component, field: 3))
    }

    /// Turned about the vertical: `sine` and `cosine` are of half the angle.
    func setTurn(sine: Float, cosine: Float) throws {
        try world.setFloat(0, entity, component, field: 0)
        try world.setFloat(sine, entity, component, field: 1)
        try world.setFloat(0, entity, component, field: 2)
        try world.setFloat(cosine, entity, component, field: 3)
    }
}

@GameModule
enum YardGame: GameModule {
    static let behaviours: [any BehaviourClass.Type] = [
        Walker.self, GateButton.self, Beacon.self, Lair.self, Guard.self,
    ]
}
