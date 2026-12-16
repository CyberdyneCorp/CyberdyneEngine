// SPDX-License-Identifier: MIT
// LifetimeTests.swift — `swift-scripting`'s "Memory and lifetime rules", from the Swift side.
//
// Two scenarios. A behaviour holds a HANDLE to another entity, and when that entity is destroyed
// under it, reading through the handle answers "not alive" and a thrown status, never freed memory.
// And a system that keeps a borrowed chunk view past the structural flush that moved its storage
// is caught at its next use: the view answers nil and the error names the system.
//
// The fake world below answers as the engine's does — `unit.abi`'s "a destroyed entity's component
// is NOT_FOUND, and a borrow of it is stale" proves the engine half against the real table: a
// destroyed entity is not alive, a component read on it is CY_RESULT_NOT_FOUND, and every
// structural change bumps `world_epoch`.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

private enum LifetimeWorld {
    nonisolated(unsafe) static let handle = OpaquePointer(bitPattern: 0xC0)!
    nonisolated(unsafe) static var alive: Set<CyEntity> = []
    nonisolated(unsafe) static var health: [CyEntity: Float] = [:]
    nonisolated(unsafe) static var epoch: UInt64 = 1
    nonisolated(unsafe) static var next: CyEntity = 1
    nonisolated(unsafe) static var errors: [String] = []

    static func reset() {
        alive = []
        health = [:]
        epoch = 1
        next = 1
        errors = []
    }
}

/// A turret that remembers the entity it aims at, by handle, and asks the world about it each tick.
@Behaviour
final class LifetimeTurret: Behaviour {
    var target = Entity(bits: 0)
    private(set) var lastHealth: Float?
    private(set) var targetAlive = false
    private(set) var lastFailure: CyberdyneError?

    override func onFixedUpdate(_ delta: Double) {
        guard let world else { return }
        targetAlive = world.isAlive(target)
        do {
            lastHealth = try world.float(target, ComponentType(id: 7), field: 0)
            lastFailure = nil
        } catch let error as CyberdyneError {
            lastHealth = nil
            lastFailure = error
        } catch {
            XCTFail("an unexpected error type: \(error)")
        }
    }
}

final class LifetimeTests: XCTestCase {
    override func setUp() {
        super.setUp()
        LifetimeWorld.reset()
        FakeEngine.install { table in
            table.engine_world = { _ in LifetimeWorld.handle }
            table.log = { _, severity, message in
                if severity == UInt32(CY_SEVERITY_ERROR.rawValue), let message {
                    LifetimeWorld.errors.append(String(cString: message))
                }
            }
            table.world_epoch = { _ in LifetimeWorld.epoch }
            table.world_create_entity = { _ in
                let entity = LifetimeWorld.next
                LifetimeWorld.next += 1
                LifetimeWorld.alive.insert(entity)
                LifetimeWorld.health[entity] = 40
                LifetimeWorld.epoch += 1
                return entity
            }
            table.world_destroy_entity = { _, entity in
                guard LifetimeWorld.alive.remove(entity) != nil else {
                    return FakeEngine.fail(CY_RESULT_NOT_FOUND, "no such entity")
                }
                LifetimeWorld.health[entity] = nil
                LifetimeWorld.epoch += 1
                return CY_RESULT_OK
            }
            table.world_entity_alive = { _, entity in LifetimeWorld.alive.contains(entity) }
            table.component_get_f32 = { _, entity, _, _, out in
                guard let value = LifetimeWorld.health[entity] else {
                    return FakeEngine.fail(
                        CY_RESULT_NOT_FOUND, "this entity does not have that component")
                }
                out!.pointee = value
                return CY_RESULT_OK
            }
        }
    }

    override func tearDown() {
        FakeEngine.uninstall()
        super.tearDown()
    }

    func testADestroyedTargetReadsAsGoneThroughTheHandleAndNeverTraps() throws {
        let world = try XCTUnwrap(Runtime.world)
        let turret = LifetimeTurret(entity: try world.makeEntity())
        turret.target = try world.makeEntity()

        try turret.onFixedUpdate(1.0 / 60.0)
        XCTAssertTrue(turret.targetAlive)
        XCTAssertEqual(turret.lastHealth, 40)

        // The handle keeps nothing alive: destroying the target is not refused because a behaviour
        // still names it, and the next read through the handle answers rather than reading freed
        // memory.
        try world.destroy(turret.target)
        try turret.onFixedUpdate(1.0 / 60.0)
        XCTAssertFalse(turret.targetAlive)
        XCTAssertNil(turret.lastHealth)
        guard case .status(let status, let message)? = turret.lastFailure else {
            return XCTFail("a read through a destroyed handle must throw a status")
        }
        XCTAssertEqual(status, .notFound)
        XCTAssertTrue(message.contains("does not have that component"), message)
        XCTAssertTrue(turret.isEnabled)

        // Destroying it again is an error, not a double free.
        XCTAssertThrowsError(try world.destroy(turret.target))
    }

    func testAChunkViewKeptPastAStructuralFlushIsCaughtAtItsNextUse() throws {
        let world = try XCTUnwrap(Runtime.world)
        var velocities = [Velocity(), Velocity()]
        let entities: [CyEntity] = [1, 2]
        let escapeGuard = EscapeGuard(systemName: "steer", epoch: { world.epoch() })
        var kept: ChunkView?
        entities.withUnsafeBufferPointer { entityBuffer in
            velocities.withUnsafeMutableBufferPointer { buffer in
                let view = ChunkView(
                    entities: entityBuffer,
                    bases: [Velocity.componentName: UnsafeMutableRawPointer(buffer.baseAddress!)],
                    strides: [Velocity.componentName: MemoryLayout<Velocity>.stride],
                    guardToken: escapeGuard)
                XCTAssertNotNil(view.array(Velocity.self), "inside its iteration a view reads")
                kept = view
            }
        }

        // Still inside the system's run, but a structural change happened: the storage the view
        // points into may have moved.
        _ = try world.makeEntity()
        XCTAssertNil(kept?.array(Velocity.self))
        XCTAssertEqual(LifetimeWorld.errors.count, 1)
        let reported = LifetimeWorld.errors.first ?? ""
        XCTAssertTrue(reported.contains("steer"), reported)
        XCTAssertTrue(reported.contains("structural change"), reported)

        // And once the run ends, the view is dead whatever the epoch says.
        escapeGuard.invalidate()
        XCTAssertNil(kept?.array(Velocity.self))
        XCTAssertTrue((LifetimeWorld.errors.last ?? "").contains("after its iteration ended"))
    }

    func testAViewWithNoStructuralChangeKeepsReading() throws {
        let world = try XCTUnwrap(Runtime.world)
        var velocities = [Velocity()]
        let entities: [CyEntity] = [1]
        let escapeGuard = EscapeGuard(systemName: "steer", epoch: { world.epoch() })
        entities.withUnsafeBufferPointer { entityBuffer in
            velocities.withUnsafeMutableBufferPointer { buffer in
                let view = ChunkView(
                    entities: entityBuffer,
                    bases: [Velocity.componentName: UnsafeMutableRawPointer(buffer.baseAddress!)],
                    strides: [Velocity.componentName: MemoryLayout<Velocity>.stride],
                    guardToken: escapeGuard)
                XCTAssertNotNil(view.array(Velocity.self))
                XCTAssertNotNil(view.array(Velocity.self))
            }
        }
        XCTAssertTrue(LifetimeWorld.errors.isEmpty)
    }
}
