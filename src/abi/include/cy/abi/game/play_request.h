// SPDX-License-Identifier: MIT
// cy/abi/game/play_request.h — the backend behind ABI 1.27's `play_request`. Openspec change
// `play-against-an-opponent`.
//
// A request is only noted here: whoever runs the frames takes it once the frame is done.

#pragma once

#include <cy/abi/cy_abi.h>

namespace cy::abi::game {

/// What a game asks of its host. Called on the game thread.
class PlayRequestBackend {
public:
    virtual ~PlayRequestBackend() = default;

    /// `what` is one of the enumeration. UNAVAILABLE for one that this host does not do.
    [[nodiscard]] virtual CyResult request(CyPlayRequest what) noexcept = 0;
};

}  // namespace cy::abi::game
