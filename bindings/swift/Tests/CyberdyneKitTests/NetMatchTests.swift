// SPDX-License-Identifier: MIT
// NetMatchTests.swift — ABI 1.19's online match through the `NetMatch` facade and `FakeEngine`.
// Issue #82, online lockstep.
//
// Each case checks that a facade call reaches its entry, converts the answer, and that the two
// absences a game branches on — no match bound, no divergence — come back as nil, not as errors.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

private enum SeenMatch {
    nonisolated(unsafe) static var ready: UInt32 = 99
    nonisolated(unsafe) static var paused: UInt32 = 99
    nonisolated(unsafe) static var starts = 0
    nonisolated(unsafe) static var diverged = false
}

/// Copy `text` into a C character array the importer gave as a tuple.
private func fill<T>(_ tuple: inout T, _ text: String) {
    withUnsafeMutableBytes(of: &tuple) { bytes in
        let utf8 = Array(text.utf8.prefix(bytes.count - 1))
        bytes.copyBytes(from: utf8)
        bytes[utf8.count] = 0
    }
}

final class NetMatchTests: XCTestCase {
    override func setUp() {
        super.setUp()
        SeenMatch.ready = 99
        SeenMatch.paused = 99
        SeenMatch.starts = 0
        SeenMatch.diverged = false
        FakeEngine.install { table in
            table.net_match_status = { _, status in
                status?.pointee.role = NetMatchRole.client.rawValue
                status?.pointee.phase = NetMatchPhase.paused.rawValue
                status?.pointee.local_slot = 1
                status?.pointee.local_team = 2
                status?.pointee.slot_count = 2
                status?.pointee.input_delay_ticks = 18
                status?.pointee.paused_by = 0
                status?.pointee.flags = CY_NET_MATCH_CAN_START
                status?.pointee.mean_latency_ms = 300
                return CY_RESULT_OK
            }
            table.net_match_slot = { _, index, slot in
                guard index < 2 else { return FakeEngine.fail(CY_RESULT_OUT_OF_RANGE, "no slot") }
                slot?.pointee.kind = NetSlotKind.human.rawValue
                slot?.pointee.team = index + 1
                slot?.pointee.flags = CY_NET_SLOT_READY | (index == 1 ? CY_NET_SLOT_LOCAL : 0)
                if var raw = slot?.pointee {
                    fill(&raw.name, index == 0 ? "host" : "guest")
                    slot?.pointee = raw
                }
                return CY_RESULT_OK
            }
            table.net_match_set_ready = { _, ready in
                SeenMatch.ready = ready
                return CY_RESULT_OK
            }
            table.net_match_start = { _ in
                SeenMatch.starts += 1
                return CY_RESULT_OK
            }
            table.net_match_pause = { _, paused in
                SeenMatch.paused = paused
                return CY_RESULT_OK
            }
            table.net_match_desync = { _, report in
                guard SeenMatch.diverged else {
                    return FakeEngine.fail(CY_RESULT_NOT_FOUND, "no divergence")
                }
                guard var raw = report?.pointee else { return CY_RESULT_INVALID_ARGUMENT }
                raw.flags = CY_NET_MATCH_DESYNC | CY_NET_MATCH_NARROWED | CY_NET_DESYNC_VALUES
                raw.slot = 1
                raw.entity = 7
                raw.diverged_value = 99
                raw.agreed_value = 100
                fill(&raw.component_name, "combat")
                fill(&raw.field_name, "health")
                report?.pointee = raw
                return CY_RESULT_OK
            }
            table.net_match_unit_owner = { _, unit, slot in
                slot?.pointee = unit % 2
                return CY_RESULT_OK
            }
        }
    }

    override func tearDown() {
        FakeEngine.uninstall()
        super.tearDown()
    }

    func testStatusReadsTheMatch() throws {
        let match = try XCTUnwrap(try NetMatch.status)
        XCTAssertEqual(match.role, .client)
        XCTAssertTrue(match.isPaused)
        XCTAssertEqual(match.localTeam, 2)
        XCTAssertEqual(match.inputDelayTicks, 18)
        XCTAssertEqual(match.pausedBy, 0)
        XCTAssertTrue(match.canStart)
        XCTAssertFalse(match.desynced)
    }

    func testSlotsCarryTheirNames() throws {
        let slots = try NetMatch.slots()
        XCTAssertEqual(slots.count, 2)
        XCTAssertEqual(slots[0].name, "host")
        XCTAssertEqual(slots[1].name, "guest")
        XCTAssertTrue(slots[1].local)
        XCTAssertTrue(slots[0].ready)
        XCTAssertThrowsError(try NetMatch.slot(2))
    }

    func testRequestsReachTheirEntries() throws {
        try NetMatch.setReady(true)
        XCTAssertEqual(SeenMatch.ready, 1)
        try NetMatch.pause(false)
        XCTAssertEqual(SeenMatch.paused, 0)
        try NetMatch.start()
        XCTAssertEqual(SeenMatch.starts, 1)
        XCTAssertEqual(try NetMatch.owner(of: 5), 1)
    }

    func testTheReportIsNilUntilThereIsOne() throws {
        XCTAssertNil(try NetMatch.desync)
        SeenMatch.diverged = true
        let report = try XCTUnwrap(try NetMatch.desync)
        XCTAssertEqual(report.entity, 7)
        XCTAssertEqual(report.componentName, "combat")
        XCTAssertEqual(report.fieldName, "health")
        XCTAssertEqual(report.divergedValue, 99)
        XCTAssertEqual(report.agreedValue, 100)
        XCTAssertTrue(report.narrowed)
    }

    func testOfflineIsNilNotAnError() throws {
        FakeEngine.install { table in
            table.net_match_status = { _, _ in
                FakeEngine.fail(CY_RESULT_UNAVAILABLE, "no online match is bound")
            }
        }
        XCTAssertNil(try NetMatch.status)
        XCTAssertEqual(try NetMatch.slots(), [])
    }
}
