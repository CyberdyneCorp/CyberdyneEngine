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

/// A node's place, by the engine's reflected `LocalTransform`: rotation x, y, z, w, then translation.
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

    func position() throws -> Vec3 {
        Vec3(
            x: try world.float(entity, component, field: 4),
            y: try world.float(entity, component, field: 5),
            z: try world.float(entity, component, field: 6))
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
