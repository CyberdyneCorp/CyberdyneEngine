// SPDX-License-Identifier: MIT
// `play_request` of ABI 1.27 against a fake backend: every phase, what is no request, and a host
// that has none. What a host does about one is integration.authored_play's.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/play_request.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

namespace {

using cy::u32;

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

/// Starts over and does not end, as the editor's Play.
class FakeRequests final : public cy::abi::game::PlayRequestBackend {
public:
    u32 restarts = 0;

    CyResult request(CyPlayRequest what) noexcept override {
        if (what == CY_PLAY_REQUEST_QUIT) {
            return cy::abi::report(CY_RESULT_UNAVAILABLE, "not here");
        }
        ++restarts;
        return CY_RESULT_OK;
    }
};

CY_TEST_CASE("play_request: any phase may ask, and the host may refuse") {
    cy::abi::Host host(cy::system_allocator(cy::MemoryDomain::Scripting));
    FakeRequests requests;
    CY_CHECK_EQ(table().play_request(nullptr, CY_PLAY_REQUEST_RESTART), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().play_request(&host, CY_PLAY_REQUEST_RESTART),
                CY_RESULT_UNAVAILABLE);
    host.game.requests = &requests;
    for (const CyPhase phase : {CY_PHASE_NONE, CY_PHASE_FIXED_UPDATE, CY_PHASE_FRAME_UPDATE}) {
        const cy::abi::game::PhaseScope scope(host.game.clock, phase);
        CY_CHECK_EQ(table().play_request(&host, CY_PLAY_REQUEST_RESTART), CY_RESULT_OK);
    }
    CY_CHECK_EQ(requests.restarts, 3U);
    CY_CHECK_EQ(table().play_request(&host, 2U), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().play_request(&host, CY_PLAY_REQUEST_QUIT), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(requests.restarts, 3U);
    cy::abi::clear_last_error();
}

}  // namespace
