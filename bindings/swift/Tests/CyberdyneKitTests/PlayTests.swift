// SPDX-License-Identifier: MIT
// PlayTests.swift — the `Play` facade through `FakeEngine`. ABI 1.27 and 1.28.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

private enum Asked {
    nonisolated(unsafe) static var requests: [UInt32] = []
    nonisolated(unsafe) static var restored: [UInt8] = []
}

final class PlayTests: XCTestCase {
    func testEachRequestReachesTheHostAndItsRefusalTheGame() throws {
        Asked.requests = []
        // The editor's Play: it starts over, and its author ends it.
        FakeEngine.install { table in
            table.play_request = { _, request in
                Asked.requests.append(request)
                return request == UInt32(CY_PLAY_REQUEST_QUIT.rawValue)
                    ? FakeEngine.fail(CY_RESULT_UNAVAILABLE, "its author ends it") : CY_RESULT_OK
            }
        }
        try Play.restart()
        XCTAssertThrowsError(try Play.quit()) { error in
            guard case CyberdyneError.status(.unavailable, _) = error else {
                return XCTFail("\(error)")
            }
        }
        XCTAssertEqual(
            Asked.requests,
            [UInt32(CY_PLAY_REQUEST_RESTART.rawValue), UInt32(CY_PLAY_REQUEST_QUIT.rawValue)])
    }

    func testAStateIsAskedItsSizeThenItsBytes() throws {
        FakeEngine.install { table in
            table.play_state_save = { _, buffer, capacity, size in
                size?.pointee = 3
                guard let buffer else { return CY_RESULT_OK }
                buffer.copyMemory(from: [7, 8, 9] as [UInt8], byteCount: Int(capacity))
                return CY_RESULT_OK
            }
        }
        XCTAssertEqual(try Play.state(), [7, 8, 9])
    }

    func testAStateIsGoneOnFromAndARefusalIsTheGames() throws {
        Asked.restored = []
        FakeEngine.install { table in
            table.play_state_restore = { _, bytes, size in
                Asked.restored = Array(UnsafeRawBufferPointer(start: bytes, count: Int(size)))
                return Asked.restored.first == 7
                    ? CY_RESULT_OK : FakeEngine.fail(CY_RESULT_VERSION_MISMATCH, "another version")
            }
        }
        try Play.goOn(from: [7, 8])
        XCTAssertEqual(Asked.restored, [7, 8])
        XCTAssertThrowsError(try Play.goOn(from: [1])) { error in
            guard case CyberdyneError.status(.versionMismatch, _) = error else {
                return XCTFail("\(error)")
            }
        }
    }
}
