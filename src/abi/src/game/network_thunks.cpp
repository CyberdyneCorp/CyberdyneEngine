// SPDX-License-Identifier: MIT
// The online-play entries of ABI 1.19. Issue #82.
//
// Each thunk takes cy/abi/game/services.h's steps in order — engine, phase, backend, pointers,
// `struct_size`, the numbers, the resimulation drop — and only then asks the `NetworkBackend`.
//
// PHASES. Hosting, joining, leaving and declaring what replicates are session configuration
// (`[N]`: the scene tree's pump, `onReady`). The local player's input, the server's reading of
// another's, a shot and a teleport are simulation (`[F]`). Reading the status, the players and the
// events, and sending an event, answer anywhere. While CY_TIME_RESIMULATING is set the three
// writes — `submit`, `send`, `control` — answer OK and do nothing: a session is not rolled back,
// and a replayed tick must not send what the first pass sent.

#include <cy/abi/errors.h>
#include <cy/abi/game/network.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>

#include <cmath>

#include "thunks.h"

namespace cy::abi::game {
namespace {

/// Fields one `net_replicate` may name: a component's whole replicable set.
constexpr u32 kMaxReplicatedFields = 32;
/// Spawn points a session may be given.
constexpr u32 kMaxSpawns = 64;

[[nodiscard]] NetworkBackend* enter(CyEngine engine, u32 phases, const char* entry) noexcept {
    if (engine == nullptr) {
        (void)report(CY_RESULT_INVALID_ARGUMENT, "the engine is null");
        return nullptr;
    }
    if (require_phase(engine->game, phases, entry) != CY_RESULT_OK) {
        return nullptr;
    }
    if (engine->game.network == nullptr) {
        (void)report(CY_RESULT_UNAVAILABLE, "no network session is bound to this engine");
    }
    return engine->game.network;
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
    if (out == nullptr || agreed_size<T>(out->struct_size) == 0U) {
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

/// The sizing pattern of `world_chunks`: a null buffer only with zero capacity.
[[nodiscard]] bool listed(const void* out, u32 capacity, const uint32_t* out_count) noexcept {
    return out_count != nullptr && (out != nullptr || capacity == 0U);
}

[[nodiscard]] bool finite_all(const float* values, u32 count) noexcept {
    for (u32 index = 0; index < count; ++index) {
        if (!std::isfinite(values[index])) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool non_negative(float value) noexcept {
    return std::isfinite(value) && value >= 0.0F;
}

/// A session's numbers: finite and not negative, its spawns finite, its player count one a
/// session can hold.
[[nodiscard]] bool session_numbers(const CyNetSessionDesc& desc) noexcept {
    const float numbers[] = {desc.radius,
                             desc.height,
                             desc.min_height,
                             desc.eye_below_top,
                             desc.interpolation_delay,
                             desc.rewind_window};
    for (const float number : numbers) {
        if (!non_negative(number)) {
            return false;
        }
    }
    if (desc.max_players == 1U || desc.max_players > 8U || desc.spawn_count > kMaxSpawns) {
        return false;
    }
    return desc.spawn_count == 0U ||
           (desc.spawns != nullptr && finite_all(desc.spawns, desc.spawn_count * 3U));
}

[[nodiscard]] CyResult read_session(const CyNetSessionDesc* desc, const char* entry,
                                    CyNetSessionDesc& out) noexcept {
    if (desc == nullptr || !read_sized(*desc, out)) {
        return report(CY_RESULT_INVALID_ARGUMENT, entry);
    }
    if (!session_numbers(out)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "a session's sizes and times are finite and not negative, its players 2 to "
                      "8, and its spawns at most 64 finite points");
    }
    return CY_RESULT_OK;
}

}  // namespace

CyResult net_launch(CyEngine engine, CyNetLaunch* out_launch) {
    NetworkBackend* backend = enter(engine, kPhaseAny, "net_launch");
    if (backend == nullptr) {
        return last_error_code();
    }
    return answer(out_launch, "net_launch needs an output with a valid struct_size",
                  [&](CyNetLaunch& whole) noexcept { return backend->launch(whole); });
}

CyResult net_replicate(CyEngine engine, CyWorld world, CyComponentTypeId component,
                       const CyNetField* fields, uint32_t count) {
    NetworkBackend* backend = enter(engine, kPhaseNone, "net_replicate");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (world == nullptr || (fields == nullptr && count != 0U) || count > kMaxReplicatedFields) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "net_replicate needs a world, and at most 32 fields");
    }
    CyNetField whole[kMaxReplicatedFields] = {};
    for (u32 index = 0; index < count; ++index) {
        if (!read_sized(fields[index], whole[index]) || whole[index].name == nullptr ||
            whole[index].name[0] == '\0' || whole[index].audience > CY_NET_TO_OTHERS) {
            return report(CY_RESULT_INVALID_ARGUMENT,
                          "a replicated field has a name and a CY_NET_TO_* audience");
        }
    }
    return finish(backend->replicate(*world, component, Span<const CyNetField>(whole, count)));
}

CyResult net_host(CyEngine engine, const CyNetSessionDesc* desc) {
    NetworkBackend* backend = enter(engine, kPhaseNone, "net_host");
    if (backend == nullptr) {
        return last_error_code();
    }
    CyNetSessionDesc whole{};
    if (const CyResult read = read_session(desc, "net_host needs a session description", whole);
        read != CY_RESULT_OK) {
        return read;
    }
    return finish(backend->host(whole));
}

CyResult net_join(CyEngine engine, const CyNetSessionDesc* desc) {
    NetworkBackend* backend = enter(engine, kPhaseNone, "net_join");
    if (backend == nullptr) {
        return last_error_code();
    }
    CyNetSessionDesc whole{};
    if (const CyResult read = read_session(desc, "net_join needs a session description", whole);
        read != CY_RESULT_OK) {
        return read;
    }
    if (whole.address == nullptr || whole.address[0] == '\0') {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_join needs the server's address");
    }
    return finish(backend->join(whole));
}

CyResult net_leave(CyEngine engine) {
    NetworkBackend* backend = enter(engine, kPhaseNone, "net_leave");
    if (backend == nullptr) {
        return last_error_code();
    }
    return finish(backend->leave());
}

CyResult net_status(CyEngine engine, CyNetStatus* out_status) {
    NetworkBackend* backend = enter(engine, kPhaseAny, "net_status");
    if (backend == nullptr) {
        return last_error_code();
    }
    return answer(out_status, "net_status needs an output with a valid struct_size",
                  [&](CyNetStatus& whole) noexcept { return backend->status(whole); });
}

CyResult net_players(CyEngine engine, CyNetPlayerInfo* out_players, uint32_t capacity,
                     uint32_t* out_count) {
    NetworkBackend* backend = enter(engine, kPhaseAny, "net_players");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (!listed(out_players, capacity, out_count)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "net_players needs a count, and a buffer unless its capacity is zero");
    }
    u32 count = 0;
    const CyResult result = backend->players(Span<CyNetPlayerInfo>(out_players, capacity), count);
    if (result == CY_RESULT_OK) {
        *out_count = count;
    }
    return finish(result);
}

CyResult net_submit(CyEngine engine, const CyNetInput* input) {
    NetworkBackend* backend = enter(engine, kPhaseFixed, "net_submit");
    if (backend == nullptr) {
        return last_error_code();
    }
    CyNetInput whole{};
    if (input == nullptr || !read_sized(*input, whole)) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_submit needs an input");
    }
    const float numbers[] = {whole.velocity[0],     whole.velocity[1],      whole.jump_speed,
                             whole.height,          whole.aim_origin[0],    whole.aim_origin[1],
                             whole.aim_origin[2],   whole.aim_direction[0], whole.aim_direction[1],
                             whole.aim_direction[2]};
    if (!finite_all(numbers, sizeof(numbers) / sizeof(numbers[0])) || whole.jump_speed < 0.0F ||
        whole.height < 0.0F || whole.buttons > 0xFFU) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "an input's numbers are finite, its jump and height not negative, and its "
                      "buttons eight bits");
    }
    if (engine->game.clock.resimulating()) {
        return finish(CY_RESULT_OK);
    }
    return finish(backend->submit(whole));
}

CyResult net_input(CyEngine engine, CyNetPlayer player, CyNetInput* out_input) {
    NetworkBackend* backend = enter(engine, kPhaseFixed, "net_input");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (player == 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_input names a player");
    }
    return answer(out_input, "net_input needs an output with a valid struct_size",
                  [&](CyNetInput& whole) noexcept { return backend->input(player, whole); });
}

CyResult net_hitscan(CyEngine engine, const CyNetShot* shot, CyNetHit* out_hit) {
    NetworkBackend* backend = enter(engine, kPhaseFixed, "net_hitscan");
    if (backend == nullptr) {
        return last_error_code();
    }
    CyNetShot whole{};
    if (shot == nullptr || !read_sized(*shot, whole)) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_hitscan needs a shot");
    }
    if (!std::isfinite(whole.range) || whole.range <= 0.0F || whole.layer > 31U) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "a shot's range is finite and positive, and its layer 0 to 31");
    }
    return answer(out_hit, "net_hitscan needs an output with a valid struct_size",
                  [&](CyNetHit& hit) noexcept { return backend->hitscan(whole, hit); });
}

CyResult net_send(CyEngine engine, const CyNetEvent* event) {
    NetworkBackend* backend = enter(engine, kPhaseAny, "net_send");
    if (backend == nullptr) {
        return last_error_code();
    }
    CyNetEvent whole{};
    if (event == nullptr || !read_sized(*event, whole)) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_send needs an event");
    }
    if (!finite_all(whole.values, 8)) {
        return report(CY_RESULT_INVALID_ARGUMENT, "an event's values are finite");
    }
    if (engine->game.clock.resimulating()) {
        return finish(CY_RESULT_OK);
    }
    return finish(backend->send(whole));
}

CyResult net_events(CyEngine engine, uint64_t first, CyNetEvent* out_events, uint32_t capacity,
                    uint32_t* out_count) {
    NetworkBackend* backend = enter(engine, kPhaseAny, "net_events");
    if (backend == nullptr) {
        return last_error_code();
    }
    if (!listed(out_events, capacity, out_count)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "net_events needs a count, and a buffer unless its capacity is zero");
    }
    u32 count = 0;
    const CyResult result = backend->events(first, Span<CyNetEvent>(out_events, capacity), count);
    if (result == CY_RESULT_OK) {
        *out_count = count;
    }
    return finish(result);
}

CyResult net_control(CyEngine engine, CyNetPlayer player, const CyNetControl* control) {
    NetworkBackend* backend = enter(engine, kPhaseFixed, "net_control");
    if (backend == nullptr) {
        return last_error_code();
    }
    CyNetControl whole{};
    if (player == 0U || control == nullptr || !read_sized(*control, whole)) {
        return report(CY_RESULT_INVALID_ARGUMENT, "net_control names a player and a control");
    }
    if (!finite_all(whole.feet, 3) ||
        (whole.flags & ~(CY_NET_CONTROL_TELEPORT | CY_NET_CONTROL_INACTIVE)) != 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "a control's feet are finite and its flags CY_NET_CONTROL_*");
    }
    if (engine->game.clock.resimulating()) {
        return finish(CY_RESULT_OK);
    }
    return finish(backend->control(player, whole));
}

}  // namespace cy::abi::game
