// SPDX-License-Identifier: MIT
// ExportDescriptionTests.swift — ABI 1.22 through `FakeEngine`: a `@Behaviour` describes each of
// its `@Export`s to the engine — name, kind, range — when it registers, and reads and writes one
// by index through `get_export` and `set_export`.
//
// The engine's half — the copy kept at registration, the list an editor reads, the conversion and
// the range refusal before the module is called — is unit.abi_static; the whole path over a real
// Swift module is integration.editor_backend_behaviour.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

@Behaviour
final class Jumper: Behaviour {
    @Export(range: 0...20) var jumpVelocity: Float = 8
    @Export var lives: Int = 3
    @Export var title: String = "rookie"
    @Export var tint: Vec3 = Vec3(x: 1, y: 0.5, z: 0)
}

@Behaviour
final class Silent: Behaviour {
    override func onFixedUpdate(_ delta: Double) throws {}
}

private enum Described {
    nonisolated(unsafe) static var vtable = CyBehaviourVTable()
    /// The descriptions as the engine would keep them: copied during the call, names retained.
    nonisolated(unsafe) static var exports:
        [(
            name: String, type: UInt32, flags: UInt32,
            range: ClosedRange<Double>
        )] = []
    nonisolated(unsafe) static var liveStrings = 0
}

final class ExportDescriptionTests: XCTestCase {
    override func setUp() {
        super.setUp()
        FakeEngine.install { table in
            table.register_behaviour = { _, _, vtable in
                let given = vtable?.pointee ?? CyBehaviourVTable()
                Described.vtable = given
                Described.exports = (0..<Int(given.export_count)).map { index in
                    let desc = given.exports[index]
                    return (
                        String(cString: desc.name), desc.type, desc.flags,
                        desc.range_min...max(desc.range_min, desc.range_max)
                    )
                }
                return OpaquePointer(bitPattern: 0xD0)
            }
            table.var_make_string = { _, utf8, length in
                var variable = CyVar()
                variable.type = VarType.string.rawValue
                variable.flags = CY_VAR_FLAG_OWNED
                variable.length = length
                let copy = UnsafeMutablePointer<CChar>.allocate(capacity: Int(length))
                copy.initialize(from: utf8!, count: Int(length))
                variable.payload.as_bytes = UnsafeRawPointer(copy)
                Described.liveStrings += 1
                return variable
            }
            table.var_release = { variable in
                guard let variable, variable.pointee.flags & CY_VAR_FLAG_OWNED != 0 else { return }
                UnsafeMutableRawPointer(mutating: variable.pointee.payload.as_bytes)?.deallocate()
                variable.pointee = CyVar()
                Described.liveStrings -= 1
            }
        }
    }

    override func tearDown() {
        FakeEngine.uninstall()
        super.tearDown()
    }

    func testEachExportIsDescribedWithItsKindAndRange() throws {
        try Behaviours.register(Jumper.self)
        XCTAssertEqual(Described.exports.map(\.name), ["jumpVelocity", "lives", "title", "tint"])
        XCTAssertEqual(
            Described.exports.map(\.type),
            [VarType.f32, .i64, .string, .vec3].map(\.rawValue))
        XCTAssertEqual(Described.exports[0].flags, ExportFlags.range.rawValue)
        XCTAssertEqual(Described.exports[0].range, 0...20)
        XCTAssertEqual(Described.exports[1].flags, 0, "an export with no range declares none")
        XCTAssertNotNil(Described.vtable.get_export)
        XCTAssertNotNil(Described.vtable.set_export)
    }

    func testABehaviourWithNoExportsDescribesNone() throws {
        try Behaviours.register(Silent.self)
        XCTAssertEqual(Described.vtable.export_count, 0)
        XCTAssertNil(Described.vtable.exports)
        XCTAssertNil(Described.vtable.get_export)
        XCTAssertNil(Described.vtable.set_export)
    }

    func testAnExportIsReadAndWrittenByIndexPerInstance() throws {
        try Behaviours.register(Jumper.self)
        let vtable = Described.vtable
        let first = try XCTUnwrap(vtable.create?(FakeEngine.handle, 1, vtable.user_data))
        let second = try XCTUnwrap(vtable.create?(FakeEngine.handle, 2, vtable.user_data))
        defer {
            vtable.destroy?(first, vtable.user_data)
            vtable.destroy?(second, vtable.user_data)
        }

        var velocity = Value.f32(12.5).inlineCyVar
        XCTAssertEqual(vtable.set_export?(first, 0, &velocity, vtable.user_data), 0)
        var read = CyVar()
        XCTAssertEqual(vtable.get_export?(first, 0, &read, vtable.user_data), 0)
        XCTAssertEqual(Value(reading: read), .f32(12.5))
        XCTAssertEqual(vtable.get_export?(second, 0, &read, vtable.user_data), 0)
        XCTAssertEqual(Value(reading: read), .f32(8), "the other instance keeps its default")

        // A string is handed back owned, and the caller's release balances it.
        XCTAssertEqual(vtable.get_export?(first, 2, &read, vtable.user_data), 0)
        XCTAssertEqual(Value(reading: read), .string("rookie"))
        XCTAssertEqual(Described.liveStrings, 1)
        FakeEngine.table.pointee.var_release(&read)
        XCTAssertEqual(Described.liveStrings, 0)

        // Another kind is refused, not reinterpreted; an index past the list is refused.
        var wrong = Value.string("high").inlineCyVar
        wrong.type = VarType.bool.rawValue
        XCTAssertEqual(
            vtable.set_export?(first, 0, &wrong, vtable.user_data),
            CY_RESULT_INVALID_ARGUMENT.rawValue32)
        XCTAssertEqual(
            vtable.get_export?(first, 9, &read, vtable.user_data),
            CY_RESULT_INVALID_ARGUMENT.rawValue32)
        XCTAssertEqual(vtable.get_export?(first, 0, &read, vtable.user_data), 0)
        XCTAssertEqual(Value(reading: read), .f32(12.5))
    }
}
