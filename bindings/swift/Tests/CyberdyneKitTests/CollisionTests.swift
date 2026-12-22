// SPDX-License-Identifier: MIT
// CollisionTests.swift — ABI 1.21's `collision` slot through `FakeEngine`: a contact delivered to
// the vtable reaches the callback its phase and trigger flag name, converted field by field.
//
// The engine's half — the physics bridge's channel, one record per contact, both entities' views
// of it, and a system reading the same record in the same tick — is
// integration.game_backend_collisions.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

/// A crate that records the solved contacts it starts and the trigger volumes it leaves.
@Behaviour
final class CrateProbe: Behaviour {
    var entered: [Collision] = []
    var leftTriggers: [Collision] = []
    var throwOnEnter = false

    override func onCollisionEnter(_ collision: Collision) throws {
        entered.append(collision)
        if throwOnEnter {
            throw CrateError.refused
        }
    }

    override func onTriggerExit(_ collision: Collision) throws {
        leftTriggers.append(collision)
    }
}

private enum CrateError: Error { case refused }

/// No collision callback at all.
@Behaviour
final class Bystander: Behaviour {
    override func onFixedUpdate(_ delta: Double) throws {}
}

private enum Registered {
    nonisolated(unsafe) static var vtable = CyBehaviourVTable()
}

final class CollisionTests: XCTestCase {
    override func setUp() {
        super.setUp()
        FakeEngine.install { table in
            table.register_behaviour = { _, _, vtable in
                Registered.vtable = vtable?.pointee ?? CyBehaviourVTable()
                return OpaquePointer(bitPattern: 0xC0)
            }
        }
    }

    override func tearDown() {
        FakeEngine.uninstall()
        super.tearDown()
    }

    private func create(
        _ type: any BehaviourClass.Type, entity: CyEntity
    ) throws -> (
        CyBehaviourVTable, CyInstance
    ) {
        try Behaviours.register(type)
        let vtable = Registered.vtable
        let raw = try XCTUnwrap(vtable.create?(FakeEngine.handle, entity, vtable.user_data))
        return (vtable, raw)
    }

    private func contact(_ phase: CyCollisionPhase, trigger: Bool = false) -> CyCollisionEvent {
        var event = CyCollisionEvent()
        event.struct_size = UInt32(MemoryLayout<CyCollisionEvent>.size)
        event.phase = UInt32(phase.rawValue)
        event.entity = 7
        event.other = 9
        event.trigger = trigger ? 1 : 0
        event.point_count = 2
        event.point = (1, 0.5, -2)
        event.normal = (0, 1, 0)
        event.impulse = 4.25
        return event
    }

    func testAContactReachesTheCallbackItsPhaseAndTriggerFlagName() throws {
        let (vtable, raw) = try create(CrateProbe.self, entity: 7)
        let crate = try XCTUnwrap(
            Unmanaged<Behaviour>.fromOpaque(UnsafeRawPointer(raw)).takeUnretainedValue()
                as? CrateProbe)
        XCTAssertNotNil(vtable.collision, "a class with a collision callback takes the slot")
        XCTAssertEqual(
            CrateProbe.behaviourCallbacks.intersection(.collisions),
            [.collisionEnter, .triggerExit])

        var enter = contact(CY_COLLISION_ENTER)
        vtable.collision?(raw, &enter, vtable.user_data)
        XCTAssertEqual(
            crate.entered,
            [
                Collision(
                    phase: .enter, entity: Entity(bits: 7), other: Entity(bits: 9),
                    point: Vec3(x: 1, y: 0.5, z: -2), normal: Vec3(x: 0, y: 1, z: 0),
                    impulse: 4.25, pointCount: 2)
            ])

        // A stay and a solved exit name callbacks the class did not write; a trigger's exit does.
        var stay = contact(CY_COLLISION_STAY)
        vtable.collision?(raw, &stay, vtable.user_data)
        var leave = contact(CY_COLLISION_EXIT, trigger: true)
        vtable.collision?(raw, &leave, vtable.user_data)
        XCTAssertEqual(crate.entered.count, 1)
        XCTAssertEqual(crate.leftTriggers.map(\.isTrigger), [true])
        XCTAssertEqual(crate.leftTriggers.map(\.phase), [.exit])

        // An unknown phase, from a newer engine, is ignored rather than misread.
        var unknown = contact(CY_COLLISION_ENTER)
        unknown.phase = 99
        vtable.collision?(raw, &unknown, vtable.user_data)
        XCTAssertEqual(crate.entered.count, 1)

        // A throw disables the behaviour, which then takes nothing more.
        crate.throwOnEnter = true
        vtable.collision?(raw, &enter, vtable.user_data)
        XCTAssertFalse(crate.isEnabled)
        vtable.collision?(raw, &enter, vtable.user_data)
        XCTAssertEqual(crate.entered.count, 2)
        vtable.destroy?(raw, vtable.user_data)
    }

    func testAClassWithNoCollisionCallbackRegistersNoSlot() throws {
        let (vtable, raw) = try create(Bystander.self, entity: 3)
        XCTAssertNil(vtable.collision, "a contact of this entity costs no call")
        vtable.destroy?(raw, vtable.user_data)
    }
}
