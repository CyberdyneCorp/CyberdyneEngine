// SPDX-License-Identifier: MIT
// The thunks of ABI 1.28's `play_state_*`. Openspec change `menu-and-saves`.

#include <cy/abi/errors.h>
#include <cy/abi/game/play_state.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>

#include "thunks.h"

namespace cy::abi::game {
namespace {

/// The backend, or null and `refused` saying why.
[[nodiscard]] PlayStateBackend* state_of(CyEngine engine, u32 phases, const char* entry,
                                         CyResult& refused) noexcept {
    if (engine == nullptr) {
        refused = report(CY_RESULT_INVALID_ARGUMENT, "engine is null");
        return nullptr;
    }
    refused = require_phase(engine->game, phases, entry);
    if (refused != CY_RESULT_OK) {
        return nullptr;
    }
    if (engine->game.state == nullptr) {
        refused = report(CY_RESULT_UNAVAILABLE, "play_state: this host does not keep its world");
    }
    return engine->game.state;
}

}  // namespace

CyResult play_state_save(CyEngine engine, void* buffer, uint64_t capacity, uint64_t* out_size) {
    CyResult answer = CY_RESULT_OK;
    PlayStateBackend* const state = state_of(engine, kPhaseFrame, "play_state_save", answer);
    if (state == nullptr) {
        return answer;
    }
    if (out_size == nullptr || (buffer == nullptr && capacity != 0U)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "play_state_save: a size output, and a buffer for its capacity");
    }
    const Span<u8> out(static_cast<u8*>(buffer), static_cast<usize>(capacity));
    u64 size = 0;
    answer = state->save(buffer == nullptr ? Span<u8>() : out, size);
    if (answer == CY_RESULT_OK || answer == CY_RESULT_BUFFER_TOO_SMALL) {
        *out_size = size;
    }
    if (answer == CY_RESULT_OK) {
        clear_last_error();
    }
    return answer;
}

CyResult play_state_restore(CyEngine engine, const void* bytes, uint64_t size) {
    CyResult answer = CY_RESULT_OK;
    PlayStateBackend* const state = state_of(engine, kPhaseFixed, "play_state_restore", answer);
    if (state == nullptr) {
        return answer;
    }
    if (bytes == nullptr || size == 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT, "play_state_restore: there is no state");
    }
    answer = state->restore({static_cast<const u8*>(bytes), static_cast<usize>(size)});
    if (answer == CY_RESULT_OK) {
        clear_last_error();
    }
    return answer;
}

}  // namespace cy::abi::game
