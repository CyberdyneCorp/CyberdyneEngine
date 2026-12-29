// SPDX-License-Identifier: MIT
// PlayTests.swift — the `Play` facade through `FakeEngine`. ABI 1.27.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

private enum Asked {
    nonisolated(unsafe) static var requests: [UInt32] = []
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
}
