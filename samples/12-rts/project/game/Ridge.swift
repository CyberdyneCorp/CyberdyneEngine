// SPDX-License-Identifier: MIT
// Ridge.swift — the behaviours of worlds/ridge.cyworld, and what they share.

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

    /// Turned `heading` radians about the vertical.
    func setHeading(_ heading: Float) throws {
        try world.setFloat(0, entity, component, field: 0)
        try world.setFloat(sinf(heading * 0.5), entity, component, field: 1)
        try world.setFloat(0, entity, component, field: 2)
        try world.setFloat(cosf(heading * 0.5), entity, component, field: 3)
    }
}

/// The ground, which is whatever stands still.
enum Ground {
    private static let still = Physics.Filter(options: [.skipDynamic, .skipKinematic])

    /// Where `ray` meets it, and whose it is there.
    static func met(by ray: Ray) throws -> Physics.Hit? {
        try Physics.raycast(ray, filter: still)
    }

    static func hit(by ray: Ray) throws -> Vec3? {
        try met(by: ray)?.point
    }

    /// Whether anything that stands still reaches into the box round `centre`.
    static func isTaken(_ centre: Vec3, half: Vec3) throws -> Bool {
        try !Physics.overlap(.box(halfExtents: half), at: Pose(position: centre), filter: still).isEmpty
    }

    /// Its surface straight under or over `point`.
    static func under(_ point: Vec3) throws -> Vec3? {
        let above = Vec3(x: point.x, y: point.y + 50, z: point.z)
        return try hit(by: Ray(origin: above, direction: Vec3(x: 0, y: -1, z: 0), maxDistance: 100))
    }
}

/// Places round a point, each a little further out than the one before and none near another.
enum Spread {
    static func place(_ index: Int, round point: Vec3, spacing: Float) -> Vec3 {
        let turn = Float(index) * 2.399963
        let out = spacing * Float(index).squareRoot()
        return Vec3(x: point.x + cosf(turn) * out, y: point.y, z: point.z + sinf(turn) * out)
    }
}

@GameModule
enum RidgeGame: GameModule {
    static let behaviours: [any BehaviourClass.Type] = [
        Commander.self, Soldier.self, Worker.self, Source.self, Building.self,
    ]
}
