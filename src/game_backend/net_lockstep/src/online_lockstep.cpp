// SPDX-License-Identifier: MIT
#include <cy/abi/errors.h>
#include <cy/game_backend/online_lockstep.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cy::game_backend {

namespace {

[[nodiscard]] CyResult refuse(ErrorCode code, const char* message) noexcept {
    return abi::report(Error{code, message});
}

[[nodiscard]] CyResult from_status(const Status& status) noexcept {
    return status ? CY_RESULT_OK : abi::report(status.error());
}

void put(u8* out, u64 value, u32 bytes) noexcept {
    for (u32 index = 0; index < bytes; ++index) {
        out[index] = static_cast<u8>((value >> (index * 8U)) & 0xFFU);
    }
}

[[nodiscard]] u64 get(const u8* in, u32 bytes) noexcept {
    u64 value = 0;
    for (u32 index = 0; index < bytes; ++index) {
        value |= static_cast<u64>(in[index]) << (index * 8U);
    }
    return value;
}

[[nodiscard]] f32 ticks_to_ms(f64 ticks, u32 rate) noexcept {
    return rate == 0 ? 0.0F : static_cast<f32>(ticks * 1000.0 / static_cast<f64>(rate));
}

}  // namespace

// --- The order on the wire
// ------------------------------------------------------------------------

u32 encode_order(const LockstepOrderPayload& order,
                 u8 (&out)[net::kMaxMatchCommandBytes]) noexcept {
    out[0] = static_cast<u8>(order.kind);
    put(out + 1, order.group, 4);
    put(out + 5, static_cast<u64>(order.target_x), 8);
    put(out + 13, static_cast<u64>(order.target_z), 8);
    return kOrderBytes;
}

bool decode_order(Span<const u8> bytes, LockstepOrderPayload& out) noexcept {
    if (bytes.size() != kOrderBytes || bytes[0] > static_cast<u8>(LockstepOrderKind::Attack)) {
        return false;
    }
    out.kind = bytes[0];
    out.group = static_cast<u32>(get(bytes.data() + 1, 4));
    out.target_x = static_cast<i64>(get(bytes.data() + 5, 8));
    out.target_z = static_cast<i64>(get(bytes.data() + 13, 8));
    return true;
}

// --- The tree
// -------------------------------------------------------------------------------------

Status StateTreeWriter::begin(LockstepStateLevel level, u64 id, const char* name) noexcept {
    return tree_->begin(static_cast<determinism::HashLevel>(level), id, name);
}

Status StateTreeWriter::field(u64 id, const char* name, i64 value) noexcept {
    return tree_->field(id, name, value);
}

Status StateTreeWriter::end() noexcept {
    return tree_->end();
}

// --- Dealing the units
// ----------------------------------------------------------------------------

OnlineLockstep::OnlineLockstep(Allocator& allocator, LockstepSession& session,
                               net::LockstepMatch& match) noexcept
    : session_(&session), match_(&match), unit_owner_(allocator), group_owner_(allocator) {}

u8 OnlineLockstep::team_of(u8 slot) const noexcept {
    if (slot >= match_->settings().slot_count) {
        return 0;
    }
    return match_->settings().slots[slot].team;
}

namespace {

/// The slots that play `team`, in slot order. Open seats count: a joiner fills them.
[[nodiscard]] u32 team_slots(const net::MatchSettings& settings, u32 team,
                             u8 (&out)[net::kMaxMatchSlots]) noexcept {
    u32 count = 0;
    for (u32 slot = 0; slot < settings.slot_count; ++slot) {
        const net::SlotKind kind = settings.slots[slot].kind;
        const bool plays = kind == net::SlotKind::Human || kind == net::SlotKind::Ai ||
                           kind == net::SlotKind::Open;
        if (plays && settings.slots[slot].team == team) {
            out[count++] = static_cast<u8>(slot);
        }
    }
    return count;
}

}  // namespace

u8 OnlineLockstep::deal_unit(u32 unit, u32 (&dealt)[256]) const noexcept {
    const auto fighter = session_->combatant(unit);
    if (!fighter || !fighter->armed) {
        return net::kNoSlot;
    }
    u8 slots[net::kMaxMatchSlots] = {};
    const u32 count = team_slots(match_->settings(), fighter->team, slots);
    if (count == 0) {
        return net::kNoSlot;
    }
    // A team's units are dealt to its slots in enlistment order, one each in turn.
    const u32 team = fighter->team & 0xFFU;
    return slots[dealt[team]++ % count];
}

Status OnlineLockstep::deal() noexcept {
    unit_owner_.clear();
    group_owner_.clear();
    u32 dealt[256] = {};
    for (u32 unit = 0; unit < session_->units(); ++unit) {
        const u8 owner = deal_unit(unit, dealt);
        if (Status pushed = unit_owner_.push_back(owner); !pushed) {
            return pushed;
        }
        const u32 group = session_->unit(unit)->group;
        while (group_owner_.size() <= group) {
            if (Status grown = group_owner_.push_back(net::kNoSlot); !grown) {
                return grown;
            }
        }
        // A group is its first unit's: the RTS gives every unit a group of its own online.
        if (group_owner_[group] == net::kNoSlot) {
            group_owner_[group] = owner;
        }
    }
    dealt_ = true;
    return ok();
}

u8 OnlineLockstep::owner_of_unit(u32 unit) const noexcept {
    return unit < unit_owner_.size() ? unit_owner_[unit] : net::kNoSlot;
}

u8 OnlineLockstep::owner_of_group(u32 group) const noexcept {
    return group < group_owner_.size() ? group_owner_[group] : net::kNoSlot;
}

bool OnlineLockstep::may_order(u8 slot, const LockstepOrderPayload& order) const noexcept {
    return slot != net::kNoSlot && owner_of_group(order.group) == slot;
}

bool OnlineLockstep::host_filter(void* self, u8 slot, Span<const u8> command) noexcept {
    const auto* online = static_cast<const OnlineLockstep*>(self);
    LockstepOrderPayload order;
    return online != nullptr && decode_order(command, order) && online->may_order(slot, order);
}

// --- Orders
// ---------------------------------------------------------------------------------------

CyResult OnlineLockstep::order(const LockstepOrderPayload& order) noexcept {
    if (!dealt_) {
        return refuse(ErrorCode::Unavailable, "online lockstep: the units are not dealt yet");
    }
    const u8 owner = owner_of_group(order.group);
    u8 bytes[net::kMaxMatchCommandBytes] = {};
    const u32 size = encode_order(order, bytes);
    Status submitted =
        fail(ErrorCode::PermissionDenied, "online lockstep: that unit is another slot's to order");
    if (owner == match_->local_slot()) {
        submitted = match_->submit({bytes, size});
    } else if (owner != net::kNoSlot && match_->role() == net::MatchRole::Host &&
               match_->slot(owner).ai) {
        // The host's game plays this slot: its AI's orders go in under the slot they are for.
        submitted = match_->submit_as(owner, {bytes, size});
        played_for_ += submitted ? 1U : 0U;
    }
    if (!submitted) {
        ++refused_;
        return from_status(submitted);
    }
    ++submitted_;
    return CY_RESULT_OK;
}

// --- One tick
// -------------------------------------------------------------------------------------

u32 OnlineLockstep::ticks_due() const noexcept {
    return match_->ticks_to_run(session_->tick());
}

Status OnlineLockstep::feed() noexcept {
    const u64 tick = session_->tick();
    if (!match_->ready(tick)) {
        return fail(ErrorCode::Unavailable, "online lockstep: the next tick is not closed");
    }
    for (const net::MatchCommand& command : match_->commands_at(tick)) {
        LockstepOrderPayload order;
        // The host filtered every command it closed; a peer applies what the host closed, so a
        // command it cannot read is a corrupt frame, and is skipped the same way on every peer.
        if (!decode_order(command.payload(), order) || !session_->has_group(order.group)) {
            continue;
        }
        if (Status recorded = session_->record(order); !recorded) {
            return recorded;
        }
        ++recorded_;
    }
    return ok();
}

Status OnlineLockstep::after_tick() noexcept {
    const u64 tick = session_->tick() - 1U;
    match_->simulated(tick);
    if (!match_->hash_due(tick)) {
        return ok();
    }
    net::RecordedStateTree& tree = match_->begin_hash(tick);
    StateTreeWriter writer(tree);
    if (Status described = session_->describe_state(writer); !described) {
        return described;
    }
    return match_->publish_hash(tick);
}

// --- ABI 1.19
// -------------------------------------------------------------------------------------

CyResult OnlineLockstep::status(CyNetMatchStatus& out) const noexcept {
    const net::LockstepMatch& match = *match_;
    out.role = static_cast<u32>(match.role());
    out.phase = static_cast<u32>(match.phase());
    out.end = static_cast<u32>(match.end_reason());
    const net::DesyncReport& report = match.desync();
    out.flags = (report.detected ? CY_NET_MATCH_DESYNC : 0U) |
                (report.narrowed ? CY_NET_MATCH_NARROWED : 0U) |
                (match.can_start() ? CY_NET_MATCH_CAN_START : 0U);
    const u8 local = match.local_slot();
    out.local_slot = local == net::kNoSlot ? CY_NET_NO_SLOT : local;
    out.local_team = local == net::kNoSlot ? 0U : team_of(local);
    out.slot_count = match.settings().slot_count;
    out.input_delay_ticks = match.input_delay();
    out.round_trip_ms = match.round_trip_ms();
    out.paused_by = match.paused_by() == net::kNoSlot ? CY_NET_NO_SLOT : match.paused_by();
    out.tick_rate = match.settings().tick_rate;
    out.tick = session_->tick();
    out.frontier = match.frontier();
    out.seed = match.settings().seed;
    out.bytes_in = match.bytes_in();
    out.bytes_out = match.bytes_out();
    out.mean_latency_ms = ticks_to_ms(match.mean_command_latency_ticks(), out.tick_rate);
    out.worst_latency_ms =
        ticks_to_ms(static_cast<f64>(match.worst_command_latency_ticks()), out.tick_rate);
    return CY_RESULT_OK;
}

CyResult OnlineLockstep::slot(u32 index, CyNetMatchSlot& out) const noexcept {
    if (index >= match_->settings().slot_count) {
        return refuse(ErrorCode::OutOfRange, "online lockstep: no slot at that index");
    }
    const net::MatchSlot& slot = match_->slot(index);
    out.kind = static_cast<u32>(slot.kind);
    out.team = slot.team;
    out.flags =
        (slot.ready ? CY_NET_SLOT_READY : 0U) | (slot.connected ? CY_NET_SLOT_CONNECTED : 0U) |
        (slot.dropped ? CY_NET_SLOT_DROPPED : 0U) | (slot.ai ? CY_NET_SLOT_PLAYED_BY_HOST : 0U) |
        (index == match_->local_slot() ? CY_NET_SLOT_LOCAL : 0U);
    out.round_trip_ms = slot.round_trip_ms;
    std::snprintf(out.name, sizeof(out.name), "%s", slot.name);
    return CY_RESULT_OK;
}

CyResult OnlineLockstep::set_ready(bool ready) noexcept {
    return from_status(match_->set_ready(ready));
}

CyResult OnlineLockstep::start() noexcept {
    if (match_->role() != net::MatchRole::Host) {
        return refuse(ErrorCode::PermissionDenied, "online lockstep: only the host starts");
    }
    return from_status(match_->start());
}

CyResult OnlineLockstep::pause(bool paused) noexcept {
    return from_status(match_->request_pause(paused));
}

CyResult OnlineLockstep::desync(CyNetDesyncReport& out) const noexcept {
    const net::DesyncReport& report = match_->desync();
    if (!report.detected) {
        return refuse(ErrorCode::NotFound, "online lockstep: no divergence was detected");
    }
    out.flags = CY_NET_MATCH_DESYNC | (report.narrowed ? CY_NET_MATCH_NARROWED : 0U) |
                (report.field.shape_mismatch ? CY_NET_DESYNC_SHAPE : 0U) |
                (report.has_values ? CY_NET_DESYNC_VALUES : 0U);
    out.slot = report.slot;
    out.against = report.against;
    out.tick = report.tick;
    out.entity = report.field.entity;
    out.component = report.field.component;
    out.field = report.field.field;
    out.diverged_value = report.diverged_value;
    out.agreed_value = report.agreed_value;
    out.diverged_hash = report.diverged_hash;
    out.agreed_hash = report.agreed_hash;
    out.probes = report.probes;
    std::snprintf(out.component_name, sizeof(out.component_name), "%s", report.component_name);
    std::snprintf(out.field_name, sizeof(out.field_name), "%s", report.field_name);
    return CY_RESULT_OK;
}

CyResult OnlineLockstep::unit_owner(u32 unit, u32& out_slot) const noexcept {
    if (unit >= session_->units()) {
        return refuse(ErrorCode::NotFound, "online lockstep: no unit was enlisted at that index");
    }
    const u8 owner = owner_of_unit(unit);
    out_slot = owner == net::kNoSlot ? CY_NET_NO_SLOT : owner;
    return CY_RESULT_OK;
}

CyResult OnlineLockstep::leave() noexcept {
    match_->leave();
    return CY_RESULT_OK;
}

}  // namespace cy::game_backend
