// SPDX-License-Identifier: MIT
// CombatTests.swift — `Combatant` through `FakeEngine`: what the facade sends, and what it makes of the
// answer. Who fights whom is the engine's, and is proven in C++.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

/// What the fake entries saw, since a C function pointer cannot capture.
private enum Seen {
    nonisolated(unsafe) static var spec = CyCombatSpec()
    nonisolated(unsafe) static var orders: [CyCombatOrder] = []
    nonisolated(unsafe) static var units: [CyEntity] = []
    nonisolated(unsafe) static var shown: (UInt32, UInt32) = (0, 0)

    static func reset() {
        spec = CyCombatSpec()
        orders = []
        units = []
    }
}

final class CombatTests: XCTestCase {
    override func setUp() {
        super.setUp()
        Seen.reset()
    }

    override func tearDown() {
        FakeEngine.uninstall()
        super.tearDown()
    }

    private func installArm() {
        FakeEngine.install { table in
            table.combat_arm = { _, entity, spec in
                Seen.spec = spec!.pointee
                return entity == 7
                    ? CY_RESULT_OK
                    : FakeEngine.fail(CY_RESULT_NOT_FOUND, "a unit has to be an agent")
            }
        }
    }

    func testArmingAUnitSendsItsNumbers() throws {
        installArm()
        try Combatant(Entity(bits: 7)).arm(
            .init(side: 1, health: 60, armour: 2, damage: 12, cooldown: 0.5, range: 0.75, sight: 9))
        XCTAssertEqual(Seen.spec.struct_size, UInt32(MemoryLayout<CyCombatSpec>.size))
        XCTAssertEqual(Seen.spec.flags, 0)
        XCTAssertEqual(Seen.spec.side, 1)
        XCTAssertEqual(Seen.spec.health, 60)
        XCTAssertEqual(Seen.spec.armour, 2)
        XCTAssertEqual(Seen.spec.damage, 12)
        XCTAssertEqual(Seen.spec.cooldown, 0.5)
        XCTAssertEqual(Seen.spec.range, 0.75)
        XCTAssertEqual(Seen.spec.sight, 9)
        XCTAssertThrowsError(try Combatant(Entity(bits: 8)).arm(.init(side: 0, health: 1))) {
            guard case CyberdyneError.status(.notFound, _) = $0 else { return XCTFail("\($0)") }
        }
    }

    func testAStructureSendsItsExtents() throws {
        installArm()
        try Combatant(Entity(bits: 7)).arm(
            .init(side: 0, health: 900, structure: Vec2(x: 4, y: 3.5)))
        XCTAssertEqual(Seen.spec.flags, CY_COMBAT_STRUCTURE)
        XCTAssertEqual(Seen.spec.half_extents.0, 4)
        XCTAssertEqual(Seen.spec.half_extents.1, 3.5)
        XCTAssertEqual(Seen.spec.damage, 0)
    }

    func testAProjectileSendsHowItFliesAndWhatItLooksLike() throws {
        installArm()
        let arrow = Combatant.Projectile(speed: 14, arc: 0.6, rise: 1.4, look: Entity(bits: 21))
        try Combatant(Entity(bits: 7)).arm(
            .init(side: 0, health: 40, height: 2.5, projectile: arrow))
        XCTAssertEqual(Seen.spec.height, 2.5)
        XCTAssertEqual(Seen.spec.projectile_speed, 14)
        XCTAssertEqual(Seen.spec.projectile_arc, 0.6)
        XCTAssertEqual(Seen.spec.projectile_rise, 1.4)
        XCTAssertEqual(Seen.spec.projectile, 21)
        try Combatant(Entity(bits: 7)).arm(.init(side: 0, health: 40))
        XCTAssertEqual(Seen.spec.height, 0)
        XCTAssertEqual(Seen.spec.projectile_speed, 0)
        XCTAssertEqual(Seen.spec.projectile, 0)
    }

    func testHealthIsGivenAndASideIsShown() throws {
        FakeEngine.install { table in
            table.combat_set_health = { _, entity, health in
                Seen.units = [entity, CyEntity(health)]
                return CY_RESULT_OK
            }
            table.combat_show_side = { _, side, colour in
                Seen.shown = (side, colour)
                return CY_RESULT_OK
            }
        }
        try Combatant(Entity(bits: 7)).setHealth(12)
        XCTAssertEqual(Seen.units, [7, 12])
        try Combatant.showHealth(ofSide: 1, colour: 0xF0_3C28)
        XCTAssertEqual(Seen.shown.0, 1)
        XCTAssertEqual(Seen.shown.1, 0xF0_3C28)
    }

    func testEveryOrderSaysWhatItIsAndWhere() throws {
        FakeEngine.install { table in
            table.combat_order = { _, entities, count, order in
                Seen.units = Array(UnsafeBufferPointer(start: entities, count: Int(count)))
                Seen.orders.append(order!.pointee)
                return CY_RESULT_OK
            }
        }
        let army = [Combatant(Entity(bits: 3)), Combatant(Entity(bits: 5))]
        let there = Vec3(x: 1, y: 2, z: 3)
        let orders: [Combatant.Order] = [
            .move(to: there), .stop, .attackMove(to: there), .attack(Entity(bits: 9)), .hold,
        ]
        for order in orders { try Combatant.order(army, order, spacing: 1.3) }
        XCTAssertEqual(Seen.units, [3, 5])
        // In the order that the ABI numbers them.
        XCTAssertEqual(Seen.orders.map(\.kind), [0, 1, 2, 3, 4])
        XCTAssertEqual(Seen.orders.map(\.target), [0, 0, 0, 9, 0])
        XCTAssertEqual(Vec3(Seen.orders[0].point), there)
        XCTAssertEqual(Vec3(Seen.orders[2].point), there)
        XCTAssertTrue(
            Seen.orders.allSatisfy {
                $0.spacing == 1.3 && $0.struct_size == UInt32(MemoryLayout<CyCombatOrder>.size)
            })
    }

    func testAStateIsReadWhole() throws {
        FakeEngine.install { table in
            table.combat_state = { _, entity, state in
                guard state!.pointee.struct_size == UInt32(MemoryLayout<CyCombatState>.size) else {
                    return CY_RESULT_INVALID_ARGUMENT
                }
                guard entity == 7 else {
                    state!.pointee.max_health = 60
                    return CY_RESULT_OK
                }
                state!.pointee.flags = CY_COMBAT_ALIVE | CY_COMBAT_ENGAGED | CY_COMBAT_STRUCK
                state!.pointee.side = 1
                state!.pointee.stance = CombatStance.attackMove.rawValue
                state!.pointee.health = 12
                state!.pointee.max_health = 60
                state!.pointee.cooldown = 4
                state!.pointee.kills = 2
                state!.pointee.target = 9
                return CY_RESULT_OK
            }
        }
        let state = try Combatant(Entity(bits: 7)).state
        XCTAssertTrue(state.isAlive && state.isEngaged && state.struck)
        XCTAssertFalse(state.isChasing)
        XCTAssertEqual(state.side, 1)
        XCTAssertEqual(state.stance, .attackMove)
        XCTAssertEqual(state.health, 12)
        XCTAssertEqual(state.maxHealth, 60)
        XCTAssertEqual(state.cooldown, 4)
        XCTAssertEqual(state.kills, 2)
        XCTAssertEqual(state.target, Entity(bits: 9))

        let dead = try Combatant(Entity(bits: 8)).state
        XCTAssertFalse(dead.isAlive)
        XCTAssertNil(dead.target)
        XCTAssertEqual(dead.maxHealth, 60)
    }
}
