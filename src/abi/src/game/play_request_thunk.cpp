// SPDX-License-Identifier: MIT
// The thunk of ABI 1.27's `play_request`. Openspec change `play-against-an-opponent`.

#include <cy/abi/errors.h>
#include <cy/abi/game/play_request.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>

#include "thunks.h"

namespace cy::abi::game {

CyResult play_request(CyEngine engine, uint32_t request) {
    if (engine == nullptr) {
        return report(CY_RESULT_INVALID_ARGUMENT, "engine is null");
    }
    if (const CyResult phase = require_phase(engine->game, kPhaseAny, "play_request");
        phase != CY_RESULT_OK) {
        return phase;
    }
    if (request > CY_PLAY_REQUEST_QUIT) {
        return report(CY_RESULT_INVALID_ARGUMENT, "play_request: there is no such request");
    }
    if (engine->game.requests == nullptr) {
        return report(CY_RESULT_UNAVAILABLE, "play_request: this host plays its world once");
    }
    const CyResult asked = engine->game.requests->request(static_cast<CyPlayRequest>(request));
    if (asked == CY_RESULT_OK) {
        clear_last_error();
    }
    return asked;
}

}  // namespace cy::abi::game
