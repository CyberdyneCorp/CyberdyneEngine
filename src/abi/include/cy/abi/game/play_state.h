// SPDX-License-Identifier: MIT
// cy/abi/game/play_state.h — the backend behind ABI 1.28's `play_state_save` and
// `play_state_restore`. Openspec change `menu-and-saves`.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

namespace cy::abi::game {

/// The simulation as bytes. Called on the game thread.
class PlayStateBackend {
public:
    virtual ~PlayStateBackend() = default;

    /// The state between two steps, and its size in `size`. An empty `out` takes it down now and
    /// asks the size; the next call copies what was taken down then.
    [[nodiscard]] virtual CyResult save(Span<u8> out, u64& size) noexcept = 0;
    /// `bytes` is not kept past the call.
    [[nodiscard]] virtual CyResult restore(Span<const u8> bytes) noexcept = 0;
};

}  // namespace cy::abi::game
