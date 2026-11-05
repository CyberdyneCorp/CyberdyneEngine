// SPDX-License-Identifier: MIT
// The online lockstep entries of ABI 1.19 (issue #82, online lockstep).
//
// What a game reads — the match's status, a slot, the divergence report, who owns a unit — answers
// anywhere (`[N F U]`): a fixed step that gives orders asks who may give them. What a person asks
// for — ready, start, pause, leave — is a frame's (`[N U]`): a click, never a tick, and the match
// decides the tick it takes effect at for every peer.

#include <cy/abi/errors.h>
#include <cy/abi/game/net_match.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>

#include "thunks.h"

namespace cy::abi::game {
namespace {

constexpr u32 kAskPhases = kPhaseNone | kPhaseFrame;

[[nodiscard]] NetMatchBackend* enter(CyEngine engine, u32 phases, const char* entry) noexcept {
    if (engine == nullptr) {
        (void)report(CY_RESULT_INVALID_ARGUMENT, "the engine is null");
        return nullptr;
    }
    if (require_phase(engine->game, phases, entry) != CY_RESULT_OK) {
        return nullptr;
    }
    if (engine->game.net_match == nullptr) {
        (void)report(CY_RESULT_UNAVAILABLE, "no online match is bound to this engine");
    }
    return engine->game.net_match;
}

[[nodiscard]] CyResult finish(CyResult result) noexcept {
    if (result == CY_RESULT_OK) {
        clear_last_error();
    }
    return result;
}

/// Ask the backend for a whole struct and write the caller's prefix of it.
template <class T, class Fn>
[[nodiscard]] CyResult answer(T* out, const char* malformed, Fn&& ask) noexcept {
    if (agreed_size<T>(out->struct_size) == 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT, malformed);
    }
    T whole{};
    whole.struct_size = static_cast<u32>(sizeof(T));
    if (const CyResult result = ask(whole); result != CY_RESULT_OK) {
        return result;
    }
    (void)write_sized(*out, whole);
    clear_last_error();
    return CY_RESULT_OK;
}

}  // namespace

CyResult net_match_status(CyEngine engine, CyNetMatchStatus* out_status) {
    NetMatchBackend* backend = enter(engine, kPhaseAny, "net_match_status");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (out_status == nullptr) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_match_status needs an output");
    }
    return answer(out_status, "the status has a malformed struct_size",
                  [&](CyNetMatchStatus& whole) noexcept { return backend->status(whole); });
}

CyResult net_match_slot(CyEngine engine, uint32_t index, CyNetMatchSlot* out_slot) {
    NetMatchBackend* backend = enter(engine, kPhaseAny, "net_match_slot");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (out_slot == nullptr) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_match_slot needs an output");
    }
    return answer(out_slot, "the slot has a malformed struct_size",
                  [&](CyNetMatchSlot& whole) noexcept { return backend->slot(index, whole); });
}

CyResult net_match_set_ready(CyEngine engine, uint32_t ready) {
    NetMatchBackend* backend = enter(engine, kAskPhases, "net_match_set_ready");
    if (backend == nullptr) {
        return last_error_code();
    }
    return finish(backend->set_ready(ready != 0U));
}

CyResult net_match_start(CyEngine engine) {
    NetMatchBackend* backend = enter(engine, kAskPhases, "net_match_start");
    if (backend == nullptr) {
        return last_error_code();
    }
    return finish(backend->start());
}

CyResult net_match_pause(CyEngine engine, uint32_t paused) {
    NetMatchBackend* backend = enter(engine, kAskPhases, "net_match_pause");
    if (backend == nullptr) {
        return last_error_code();
    }
    return finish(backend->pause(paused != 0U));
}

CyResult net_match_desync(CyEngine engine, CyNetDesyncReport* out_report) {
    NetMatchBackend* backend = enter(engine, kPhaseAny, "net_match_desync");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (out_report == nullptr) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_match_desync needs an output");
    }
    return answer(out_report, "the report has a malformed struct_size",
                  [&](CyNetDesyncReport& whole) noexcept { return backend->desync(whole); });
}

CyResult net_match_unit_owner(CyEngine engine, uint32_t unit, uint32_t* out_slot) {
    NetMatchBackend* backend = enter(engine, kPhaseAny, "net_match_unit_owner");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (out_slot == nullptr) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_match_unit_owner needs an output");
    }
    u32 slot = CY_NET_NO_SLOT;
    const CyResult result = backend->unit_owner(unit, slot);
    if (result == CY_RESULT_OK) {
        *out_slot = slot;
    }
    return finish(result);
}

CyResult net_match_leave(CyEngine engine) {
    NetMatchBackend* backend = enter(engine, kAskPhases, "net_match_leave");
    if (backend == nullptr) {
        return last_error_code();
    }
    return finish(backend->leave());
}

}  // namespace cy::abi::game
