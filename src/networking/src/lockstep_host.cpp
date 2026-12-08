// SPDX-License-Identifier: MIT
// The online lockstep match's host: the lobby, the turns it collects, the ticks it closes, the
// drops, rejoins, pauses and delay changes it decides, and the hash rounds and the descent. See
// lockstep_match.h.
#include <algorithm>
#include <cstdio>
#include <cstring>

#include "lockstep_match_internal.h"
#include "lockstep_wire.h"

namespace cy::net {

using match_wire::Reader;
using match_wire::Type;
using match_wire::Writer;

namespace {

/// Rounds kept waiting for their last hash, and how long one waits before it is judged on what
/// came.
constexpr usize kMostRounds = 32;
constexpr u64 kRoundPatienceUs = 2'000'000;
/// How often the delay is reconsidered, and how many quarter-seconds a lower one must hold.
constexpr u64 kAdaptEveryUs = 250'000;
constexpr u32 kLowerAfterVotes = 4;
/// Commands one frames message carries, and ticks one update closes at most.
constexpr usize kCommandsPerFrames = 512;
constexpr u32 kMostClosedPerUpdate = 600;

[[nodiscard]] bool plays(SlotKind kind) noexcept {
    return kind == SlotKind::Human || kind == SlotKind::Ai;
}

/// Keep the commands `keep` admits, in their order.
template <class Keep>
void compact(Array<MatchCommand>& commands, Keep&& keep) noexcept {
    usize kept = 0;
    for (usize index = 0; index < commands.size(); ++index) {
        if (keep(commands[index])) {
            commands[kept++] = commands[index];
        }
    }
    while (commands.size() > kept) {
        commands.pop_back();
    }
}

}  // namespace

// --- Opening
// --------------------------------------------------------------------------------------

namespace {

[[nodiscard]] bool runnable(const MatchSettings& settings) noexcept {
    return settings.slot_count != 0 && settings.slot_count <= kMaxMatchSlots &&
           settings.tick_rate != 0 && settings.send_interval_ticks != 0 &&
           settings.min_delay_ticks != 0 && settings.min_delay_ticks <= settings.max_delay_ticks;
}

[[nodiscard]] u8 first_human(const MatchSettings& settings) noexcept {
    for (u32 index = 0; index < settings.slot_count; ++index) {
        if (settings.slots[index].kind == SlotKind::Human) {
            return static_cast<u8>(index);
        }
    }
    return kNoSlot;
}

/// Slot `index` as the lobby opens: an AI seat filled and ready, a Human seat other than the
/// host's open for a joiner, a slot past the count closed.
[[nodiscard]] MatchSlot opening_slot(const MatchSettings& settings, u32 index, u8 own) noexcept {
    MatchSlot slot;
    if (index >= settings.slot_count) {
        slot.kind = SlotKind::Closed;
        return slot;
    }
    slot.kind = settings.slots[index].kind;
    slot.team = settings.slots[index].team;
    if (slot.kind == SlotKind::Ai) {
        slot.ai = true;
        slot.ready = true;
        slot.connected = true;
        std::snprintf(slot.name, kMaxPlayerName, "AI %u", index + 1U);
    }
    if (slot.kind == SlotKind::Human && index != own) {
        slot.kind = SlotKind::Open;
    }
    return slot;
}

}  // namespace

Status LockstepMatch::host(const MatchSettings& settings) noexcept {
    if (role_ != MatchRole::Offline) {
        return fail(ErrorCode::InvalidArgument, "net: this match is already open");
    }
    if (!runnable(settings)) {
        return fail(ErrorCode::InvalidArgument, "net: the match settings cannot run");
    }
    const u8 own = first_human(settings);
    if (own == kNoSlot) {
        return fail(ErrorCode::InvalidArgument, "net: the host plays a Human slot; there is none");
    }
    settings_ = settings;
    for (u32 index = 0; index < kMaxMatchSlots; ++index) {
        slots_[index] = opening_slot(settings, index, own);
        u64 token = 0;
        while (token == 0) {
            config_.entropy(reinterpret_cast<u8*>(&token), sizeof(token));
        }
        tokens_[index] = token;
    }
    local_slot_ = own;
    token_ = tokens_[own];
    slots_[own].connected = true;
    slots_[own].ready = true;
    std::snprintf(slots_[own].name, kMaxPlayerName, "%s", config_.name);
    role_ = MatchRole::Host;
    phase_ = MatchPhase::Lobby;
    return ok();
}

bool LockstepMatch::can_start() const noexcept {
    if (role_ != MatchRole::Host || phase_ != MatchPhase::Lobby) {
        return false;
    }
    for (u32 index = 0; index < settings_.slot_count; ++index) {
        const MatchSlot& slot = slots_[index];
        if (slot.kind == SlotKind::Open) {
            return false;
        }
        if (slot.kind == SlotKind::Human && (!slot.connected || !slot.ready)) {
            return false;
        }
    }
    return true;
}

Status LockstepMatch::start() noexcept {
    if (!can_start()) {
        return fail(ErrorCode::Unavailable,
                    "net: a match starts from a lobby whose every seat is filled and ready");
    }
    delay_ = needed_delay();
    if (Status running = begin_running(settings_); !running) {
        return running;
    }
    for (u32 index = 0; index < kMaxMatchSlots; ++index) {
        seats_[index] = Seat::Absent;
        if (index < settings_.slot_count && plays(slots_[index].kind)) {
            seats_[index] = slots_[index].kind == SlotKind::Ai ? Seat::AiPlayed : Seat::Active;
        }
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Start));
    match_wire::write_settings(out, settings_);
    match_wire::write_slots(out, slots_, settings_.slot_count);
    out.u32_(delay_);
    broadcast(match_channel::kControl, out.span());
    return ok();
}

Status LockstepMatch::rejoin() noexcept {
    if (role_ != MatchRole::Client || local_active_ || token_ == 0) {
        return fail(ErrorCode::Unavailable, "net: only a dropped client asks for its slot back");
    }
    rejoin_request_ = token_;
    send_hello();
    return ok();
}

Status LockstepMatch::submit_as(u8 slot, Span<const u8> command) noexcept {
    if (role_ != MatchRole::Host || slot >= settings_.slot_count ||
        seats_[slot] != Seat::AiPlayed) {
        return fail(ErrorCode::PermissionDenied, "net: the host submits only for a slot it plays");
    }
    if (command.empty() || command.size() > kMaxMatchCommandBytes) {
        return fail(ErrorCode::InvalidArgument, "net: a command is 1 to 64 bytes");
    }
    MatchCommand entry;
    entry.slot = slot;
    entry.size = static_cast<u8>(command.size());
    std::memcpy(entry.bytes, command.data(), command.size());
    return outbox_.push_back(entry);
}

// --- Messages
// -------------------------------------------------------------------------------------

LockstepMatch::Remote* LockstepMatch::remote_for(PeerId peer) noexcept {
    for (Remote* remote : remotes_) {
        if (remote->peer == peer) {
            return remote;
        }
    }
    return nullptr;
}

LockstepMatch::Remote* LockstepMatch::remote_of_slot(u8 slot) noexcept {
    for (Remote* remote : remotes_) {
        if (remote->slot == slot) {
            return remote;
        }
    }
    return nullptr;
}

void LockstepMatch::host_message(Remote& remote, u8 type, Span<const u8> body) noexcept {
    switch (static_cast<Type>(type)) {
        case Type::Hello:
            on_hello(remote, body);
            return;
        case Type::Ready:
            on_ready(remote, body);
            return;
        case Type::Turn:
            on_turn(remote, body);
            return;
        case Type::Hash:
            on_hash(remote, body);
            return;
        case Type::ProbeReply:
            on_probe_reply(remote, body);
            return;
        case Type::PauseRequest: {
            Reader in(body);
            const bool paused = in.u8_() != 0;
            if (in.done() && remote.slot != kNoSlot) {
                on_pause(remote.slot, paused);
            } else {
                ++counters_.messages_malformed;
            }
            return;
        }
        default:
            ++counters_.messages_malformed;
            return;
    }
}

void LockstepMatch::refuse(PeerId peer, MatchEnd why) noexcept {
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Refused));
    out.u8_(static_cast<u8>(why));
    (void)send_to(peer, match_channel::kControl, out.span());
}

void LockstepMatch::on_hello(Remote& remote, Span<const u8> body) noexcept {
    Reader in(body);
    match_wire::Hello hello;
    if (!match_wire::read_hello(in, hello)) {
        ++counters_.messages_malformed;
        refuse(remote.peer, MatchEnd::Protocol);
        return;
    }
    CompatibilityScope candidate;
    candidate.platform = hello.platform;
    candidate.architecture = hello.architecture;
    candidate.build_id = hello.build_id;
    candidate.schema_set_hash = hello.schema_set_hash;
    candidate.profile = static_cast<determinism::DeterminismProfile>(hello.profile);
    if (hello.version != match_wire::kVersion ||
        join_verdict(NetworkMode::Lockstep, config_.scope, candidate) != JoinRefusal::None ||
        hello.content_hash != settings_.content_hash) {
        refuse(remote.peer, MatchEnd::Incompatible);
        return;
    }
    if (phase_ == MatchPhase::Lobby) {
        admit_new(remote, hello.name);
        return;
    }
    for (u8 slot = 0; slot < static_cast<u8>(settings_.slot_count); ++slot) {
        if (hello.rejoin_token == tokens_[slot] && slot != local_slot_ &&
            (seats_[slot] == Seat::Out || seats_[slot] == Seat::AiPlayed) &&
            slots_[slot].kind == SlotKind::Human) {
            admit_rejoin(remote, slot, remote.slot != slot);
            return;
        }
    }
    refuse(remote.peer, MatchEnd::InProgress);
}

void LockstepMatch::admit_new(Remote& remote, const char* name) noexcept {
    if (remote.slot != kNoSlot) {
        return;
    }
    u8 open = kNoSlot;
    for (u8 slot = 0; slot < static_cast<u8>(settings_.slot_count) && open == kNoSlot; ++slot) {
        if (slots_[slot].kind == SlotKind::Open) {
            open = slot;
        }
    }
    if (open == kNoSlot) {
        refuse(remote.peer, MatchEnd::Full);
        return;
    }
    remote.slot = open;
    MatchSlot& slot = slots_[open];
    slot.kind = SlotKind::Human;
    slot.connected = true;
    slot.ready = false;
    std::snprintf(slot.name, kMaxPlayerName, "%s", name);
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Welcome));
    out.u8_(open);
    out.u64_(tokens_[open]);
    (void)send_to(remote.peer, match_channel::kControl, out.span());
    broadcast_lobby();
}

void LockstepMatch::on_ready(Remote& remote, Span<const u8> body) noexcept {
    Reader in(body);
    const bool ready = in.u8_() != 0;
    if (!in.done() || remote.slot == kNoSlot || phase_ != MatchPhase::Lobby) {
        ++counters_.messages_malformed;
        return;
    }
    slots_[remote.slot].ready = ready;
    broadcast_lobby();
}

void LockstepMatch::broadcast_lobby() noexcept {
    if (role_ != MatchRole::Host || phase_ != MatchPhase::Lobby) {
        return;
    }
    for (const Remote* remote : remotes_) {
        if (remote->slot != kNoSlot) {
            slots_[remote->slot].round_trip_ms =
                transport_.stats(remote->peer).round_trip_us / 1000U;
        }
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Lobby));
    match_wire::write_settings(out, settings_);
    match_wire::write_slots(out, slots_, settings_.slot_count);
    broadcast(match_channel::kControl, out.span());
}

// --- Turns
// ----------------------------------------------------------------------------------------

void LockstepMatch::on_turn(Remote& remote, Span<const u8> body) noexcept {
    const u8 slot = remote.slot;
    if (slot == kNoSlot || (phase_ != MatchPhase::Running && phase_ != MatchPhase::Paused)) {
        // A turn is unreliable: one that crosses the start, or follows a refusal, is not an error.
        return;
    }
    Reader in(body);
    const u64 through = in.u64_();
    const u64 frames_ack = in.u64_();
    const u32 events_ack = in.u32_();
    const u32 count = in.count(match_wire::kMaxEntries);
    staged_.clear();
    for (u32 index = 0; index < count && in.ok(); ++index) {
        MatchCommand command;
        if (match_wire::read_command(in, command, false)) {
            command.slot = slot;
            (void)staged_.push_back(command);
        }
    }
    // A peer declares at most the window ahead of the frontier: a turn reaching further would let
    // one client hold commands for the whole match in the host's queue.
    const u64 window = horizon();
    if (!in.done() || frames_ack > closed_end_ || events_ack > events_.size() ||
        through > closed_end_ + window) {
        ++counters_.messages_malformed;
        return;
    }
    remote.ack_end = std::max(remote.ack_end, frames_ack);
    remote.ack_events = std::max<usize>(remote.ack_events, events_ack);
    // A turn repeats what the last one said: only what lies past the slot's declared tick is new.
    const bool expected = seats_[slot] == Seat::Active || rejoin_at_[slot] != 0;
    if (expected && through > slot_through_[slot]) {
        take_turn(slot, through);
    }
}

void LockstepMatch::take_turn(u8 slot, u64 through) noexcept {
    const u64 previous = slot_through_[slot];
    for (const MatchCommand& command : staged_) {
        if (command.tick <= previous) {
            continue;
        }
        const bool timely = command.tick <= through && command.tick >= closed_end_ &&
                            (rejoin_at_[slot] == 0 || command.tick >= rejoin_at_[slot]);
        const bool allowed = config_.filter == nullptr ||
                             config_.filter(config_.filter_user, slot, command.payload());
        if (!timely || !allowed) {
            ++counters_.commands_refused;
            continue;
        }
        (void)queue_command(slot, command.tick, command.payload());
    }
    advance_through(slot, through);
}

Status LockstepMatch::queue_command(u8 slot, u64 tick, Span<const u8> command) noexcept {
    MatchCommand entry;
    entry.tick = tick;
    entry.slot = slot;
    entry.size = static_cast<u8>(command.size());
    std::memcpy(entry.bytes, command.data(), command.size());
    return pending_.push_back(entry);
}

void LockstepMatch::advance_through(u8 slot, u64 through) noexcept {
    if (through <= slot_through_[slot]) {
        return;
    }
    slot_through_[slot] = through;
    if (frames_ != nullptr) {
        frames_->arrived(slot + 1U, through);
    }
}

void LockstepMatch::host_issue(u64 target) noexcept {
    for (const MatchCommand& command : outbox_) {
        const u8 slot = command.slot;
        const bool own = slot == local_slot_;
        const bool played =
            seats_[slot] == Seat::AiPlayed && (rejoin_at_[slot] == 0 || target < rejoin_at_[slot]);
        if (!own && !played) {
            ++counters_.commands_refused;
            continue;
        }
        (void)queue_command(slot, target, command.payload());
    }
    outbox_.clear();
    through_ = target;
    advance_through(local_slot_, target);
    // The slots the host's game plays are complete as far as the host is.
    for (u8 slot = 0; slot < static_cast<u8>(settings_.slot_count); ++slot) {
        if (seats_[slot] != Seat::AiPlayed) {
            continue;
        }
        const u64 cap = rejoin_at_[slot] == 0 ? target : std::min(target, rejoin_at_[slot] - 1U);
        advance_through(slot, cap);
    }
}

// --- Closing ticks
// --------------------------------------------------------------------------------

bool LockstepMatch::blocks(u8 slot, u64 tick) const noexcept {
    const bool returning = rejoin_at_[slot] != 0 && tick >= rejoin_at_[slot];
    const bool waited_on =
        seats_[slot] == Seat::Active || seats_[slot] == Seat::AiPlayed || returning;
    return waited_on && slot_through_[slot] < tick;
}

bool LockstepMatch::tick_closable(u64 tick) noexcept {
    if (pausing_ && tick >= pause_at_) {
        return false;
    }
    bool blocked = false;
    for (u8 slot = 0; slot < static_cast<u8>(settings_.slot_count); ++slot) {
        if (!blocks(slot, tick)) {
            blocked_since_us_[slot] = 0;
            continue;
        }
        if (blocked_since_us_[slot] == 0) {
            blocked_since_us_[slot] = now_us_;
        }
        const u64 waited_ms = (now_us_ - blocked_since_us_[slot]) / 1000U;
        counters_.longest_block_ms =
            std::max(counters_.longest_block_ms, static_cast<u32>(waited_ms));
        // Only the participant the frontier waits on is timed, and only it is dropped.
        if (waited_ms >= settings_.drop_after_ms && slot != local_slot_) {
            drop_slot(slot, tick);
            blocked_since_us_[slot] = 0;
            blocked = blocked || blocks(slot, tick);
            continue;
        }
        blocked = true;
    }
    return !blocked;
}

void LockstepMatch::close_ready_ticks() noexcept {
    for (u32 closed = 0; closed < kMostClosedPerUpdate && tick_closable(closed_end_); ++closed) {
        if (Status done = close_tick(closed_end_); !done) {
            return;
        }
    }
}

Status LockstepMatch::close_tick(u64 tick) noexcept {
    for (const MatchEvent& event : events_) {
        if (event.tick == tick) {
            apply_closing_event(event);
        }
    }
    auto frame = frames_->close_frame(tick, determinism::Epoch{});
    if (!frame) {
        return make_unexpected(frame.error());
    }
    if (Status logged = log_tick(tick); !logged) {
        return logged;
    }
    compact(pending_,
            [tick](const MatchCommand& command) noexcept { return command.tick != tick; });
    closed_end_ = tick + 1U;
    return ok();
}

Status LockstepMatch::log_tick(u64 tick) noexcept {
    // The tick's commands, slot by slot, each slot's in the order they were queued.
    for (u8 slot = 0; slot < static_cast<u8>(settings_.slot_count); ++slot) {
        for (const MatchCommand& command : pending_) {
            if (command.tick != tick || command.slot != slot) {
                continue;
            }
            if (Status pushed = log_.push_back(command); !pushed) {
                return pushed;
            }
        }
    }
    return ok();
}

void LockstepMatch::apply_closing_event(const MatchEvent& event) noexcept {
    if (event.kind != MatchEventKind::Rejoin || event.slot >= kMaxMatchSlots) {
        return;
    }
    const u8 slot = event.slot;
    if (seats_[slot] == Seat::Out && frames_ != nullptr) {
        (void)frames_->add_participant(slot + 1U);
        frames_->arrived(slot + 1U, slot_through_[slot]);
    }
    seats_[slot] = Seat::Active;
    rejoin_at_[slot] = 0;
    ++counters_.rejoins;
}

void LockstepMatch::drop_slot(u8 slot, u64 tick) noexcept {
    // Already out, or played by the host, and not on its way back: nothing to drop. A player on
    // its way back that does not arrive is dropped again.
    const bool returning = rejoin_at_[slot] != 0;
    const bool out = seats_[slot] == Seat::Out || seats_[slot] == Seat::AiPlayed;
    if (slots_[slot].kind == SlotKind::Ai || (out && !returning)) {
        return;
    }
    if (frames_ != nullptr) {
        (void)frames_->expel(slot + 1U, tick, determinism::Epoch{});
    }
    // Its commands from the tick it was dropped at are refused, whenever they were sent.
    compact(pending_, [slot, tick](const MatchCommand& command) noexcept {
        return command.slot != slot || command.tick < tick;
    });
    rejoin_at_[slot] = 0;
    if (settings_.drop_policy == DropPolicy::Ai) {
        seats_[slot] = Seat::AiPlayed;
        slot_through_[slot] = std::max(slot_through_[slot], tick - 1U);
        advance_through(slot, through_);
    } else {
        seats_[slot] = Seat::Out;
    }
    ++counters_.drops;
    schedule_event(MatchEventKind::Drop, slot, 0, tick);
}

void LockstepMatch::admit_rejoin(Remote& remote, u8 slot, bool catch_up) noexcept {
    if (Remote* previous = remote_of_slot(slot); previous != nullptr && previous != &remote) {
        previous->slot = kNoSlot;
    }
    remote.slot = slot;
    const u64 at = closed_end_ + settings_.rejoin_lead_ticks;
    rejoin_at_[slot] = at;
    slot_through_[slot] = std::max(slot_through_[slot], at - 1U);
    blocked_since_us_[slot] = 0;
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Welcome));
    out.u8_(slot);
    out.u64_(tokens_[slot]);
    (void)send_to(remote.peer, match_channel::kControl, out.span());
    if (catch_up) {
        (void)send_catch_up(remote);
    }
    schedule_event(MatchEventKind::Rejoin, slot, 0, at);
}

Status LockstepMatch::send_catch_up(Remote& remote) noexcept {
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Start));
    match_wire::write_settings(out, settings_);
    match_wire::write_slots(out, slots_, settings_.slot_count);
    out.u32_(frames_->configuration().input_delay_ticks);
    if (Status sent = send_to(remote.peer, match_channel::kControl, out.span()); !sent) {
        return sent;
    }
    // Every tick closed so far and every event, reliably and in order after the start; the
    // unreliable frames carry on from there once the peer says what it holds.
    remote.ack_end = 0;
    remote.ack_events = 0;
    remote.sent_end = closed_end_;
    remote.sent_events = events_.size();
    remote.last_frames_us = now_us_;
    return send_frame_range(remote.peer, 0, closed_end_, 0, true);
}

Status LockstepMatch::send_frame_range(PeerId peer, u64 from, u64 to, usize first_event,
                                       bool reliable) noexcept {
    const MatchCommand* const first = log_.data();
    const MatchCommand* const last = log_.data() + log_.size();
    const auto by_tick = [](const MatchCommand& command, u64 wanted) noexcept {
        return command.tick < wanted;
    };
    const MatchCommand* begin = std::lower_bound(first, last, from, by_tick);
    const MatchCommand* stop = std::lower_bound(begin, last, to, by_tick);
    usize event = first_event;
    do {
        const usize count = std::min<usize>(static_cast<usize>(stop - begin), kCommandsPerFrames);
        // A chunk that does not reach `to` closes only through its last command's tick.
        const u64 opens = from;
        const u64 closes = begin + count == stop ? to : (begin + count)->tick;
        const usize events = std::min<usize>(events_.size() - event, match_wire::kMaxEntries);
        Writer out(scratch_);
        out.u8_(static_cast<u8>(Type::Frames));
        out.u64_(opens);
        out.u64_(closes);
        out.u16_(static_cast<u16>(count));
        for (usize index = 0; index < count; ++index) {
            match_wire::write_command(out, begin[index], true);
        }
        out.u32_(static_cast<u32>(event));
        out.u16_(static_cast<u16>(events));
        for (usize index = 0; index < events; ++index) {
            match_wire::write_event(out, events_[event + index]);
        }
        if (!out.ok()) {
            return fail(ErrorCode::OutOfMemory, "net: writing a frames message");
        }
        const Status sent = reliable ? send_to(peer, match_channel::kControl, out.span())
                                     : transport_.send(peer, match_channel::kTurns,
                                                       DeliveryMode::Unreliable, out.span());
        if (!sent) {
            return sent;
        }
        ++counters_.frames_sent;
        begin += count;
        event += events;
        from = closes;
        // Unreliable, one message a call: what it could not carry goes in the next.
    } while (reliable && begin != stop);
    return ok();
}

void LockstepMatch::send_frames() noexcept {
    const u64 interval = settings_.send_interval_ticks;
    for (Remote* remote : remotes_) {
        if (remote->slot == kNoSlot) {
            continue;
        }
        const bool unacked = remote->ack_end < closed_end_ || remote->ack_events < events_.size();
        if (!unacked) {
            continue;
        }
        const bool fresh =
            closed_end_ >= remote->sent_end + interval || events_.size() > remote->sent_events;
        if (!fresh && now_us_ - remote->last_frames_us < resend_us()) {
            continue;
        }
        // Everything the peer has not acknowledged: a lost frames message is repeated by the
        // next, never waited for.
        (void)send_frame_range(remote->peer, remote->ack_end, closed_end_, remote->ack_events,
                               false);
        remote->sent_end = closed_end_;
        remote->sent_events = events_.size();
        remote->last_frames_us = now_us_;
    }
}

void LockstepMatch::schedule_event(MatchEventKind kind, u8 slot, u32 value, u64 tick) noexcept {
    MatchEvent event;
    event.tick = tick;
    event.kind = kind;
    event.slot = slot;
    event.value = value;
    (void)events_.push_back(event);
    if (kind == MatchEventKind::Delay && frames_ != nullptr) {
        (void)frames_->schedule_input_delay(value, tick, tick - 1U);
    }
}

void LockstepMatch::on_pause(u8 slot, bool paused) noexcept {
    if (paused == pausing_ || (phase_ != MatchPhase::Running && phase_ != MatchPhase::Paused)) {
        return;
    }
    pausing_ = paused;
    pause_at_ = closed_end_;
    schedule_event(paused ? MatchEventKind::Pause : MatchEventKind::Resume, slot, 0, closed_end_);
}

// --- The delay
// ------------------------------------------------------------------------------------

u64 LockstepMatch::horizon() const noexcept {
    // Twice the longest delay, both send intervals and a returning player's lead: more than any
    // honest peer is ever ahead — a returning one declares the ticks before its return at once.
    return (2ULL * settings_.max_delay_ticks) + (4ULL * settings_.send_interval_ticks) +
           settings_.rejoin_lead_ticks;
}

u32 LockstepMatch::needed_delay() const noexcept {
    u64 worst_us = 0;
    for (const Remote* remote : remotes_) {
        if (remote->slot == kNoSlot || seats_[remote->slot] == Seat::Out) {
            continue;
        }
        const ConnectionStats stats = transport_.stats(remote->peer);
        worst_us = std::max<u64>(worst_us, static_cast<u64>(stats.round_trip_us) +
                                               (2U * static_cast<u64>(stats.jitter_us)));
    }
    const u64 rate = settings_.tick_rate;
    const u64 round_trip = ((worst_us * rate) + 999'999U) / 1'000'000U;
    const u64 wanted =
        round_trip + (2ULL * settings_.send_interval_ticks) + settings_.delay_margin_ticks;
    return static_cast<u32>(
        std::clamp<u64>(wanted, settings_.min_delay_ticks, settings_.max_delay_ticks));
}

void LockstepMatch::adapt_delay() noexcept {
    if (now_us_ - last_adapt_us_ < kAdaptEveryUs) {
        return;
    }
    last_adapt_us_ = now_us_;
    const u32 needed = needed_delay();
    bool change = needed > delay_;
    if (needed + 2U <= delay_) {
        lower_votes_ += 1;
        change = lower_votes_ >= kLowerAfterVotes;
    } else {
        lower_votes_ = 0;
    }
    if (!change) {
        return;
    }
    lower_votes_ = 0;
    delay_ = needed;
    ++counters_.delay_changes;
    schedule_event(MatchEventKind::Delay, kNoSlot, needed, closed_end_ + 1U);
}

// --- Hashes and the descent
// -----------------------------------------------------------------------

void LockstepMatch::on_hash(Remote& remote, Span<const u8> body) noexcept {
    Reader in(body);
    const u64 tick = in.u64_();
    const u64 hash = in.u64_();
    // Only an exchange tick that has closed: a hash for any other could only evict real rounds.
    const bool exchange = settings_.hash_interval != 0 && tick % settings_.hash_interval == 0;
    if (!in.done() || remote.slot == kNoSlot || !exchange || tick >= closed_end_) {
        ++counters_.messages_malformed;
        return;
    }
    record_hash(remote.slot, tick, hash);
}

LockstepMatch::HashRound* LockstepMatch::round_for(u64 tick) noexcept {
    for (HashRound& round : rounds_) {
        if (round.tick == tick) {
            return &round;
        }
    }
    if (rounds_.size() >= kMostRounds) {
        rounds_.erase(0);
    }
    HashRound round;
    round.tick = tick;
    round.opened_us = now_us_;
    if (!rounds_.push_back(round)) {
        return nullptr;
    }
    return &rounds_.back();
}

void LockstepMatch::record_hash(u8 slot, u64 tick, u64 hash) noexcept {
    HashRound* round = round_for(tick);
    if (round == nullptr || round->judged) {
        return;
    }
    round->hashes[slot] = hash;
    round->reported |= 1U << slot;
    ++counters_.hashes_compared;
    // Who reports: the host, and every person whose seat the frontier waits on at that tick.
    u32 expected = 1U << local_slot_;
    for (const Remote* remote : remotes_) {
        if (remote->slot != kNoSlot && seats_[remote->slot] == Seat::Active) {
            expected |= 1U << remote->slot;
        }
    }
    const bool complete = (round->reported & expected) == expected;
    const bool stale = now_us_ - round->opened_us > kRoundPatienceUs;
    if ((round->reported & (1U << local_slot_)) != 0 && (complete || stale)) {
        judge_round(*round);
    }
}

namespace {

[[nodiscard]] bool reported(u32 mask, u8 slot) noexcept {
    return (mask & (1U << slot)) != 0;
}

/// The hash the most slots reported; a tie goes to the host's.
[[nodiscard]] u64 majority(const u64 (&hashes)[kMaxMatchSlots], u32 mask, u8 host) noexcept {
    u64 agreed = hashes[host];
    u32 best = 0;
    for (u8 slot = 0; slot < kMaxMatchSlots; ++slot) {
        if (!reported(mask, slot)) {
            continue;
        }
        u32 votes = 0;
        for (u8 other = 0; other < kMaxMatchSlots; ++other) {
            votes += reported(mask, other) && hashes[other] == hashes[slot] ? 1U : 0U;
        }
        const bool host_side = hashes[slot] == hashes[host];
        if (votes > best || (votes == best && host_side)) {
            best = votes;
            agreed = hashes[slot];
        }
    }
    return agreed;
}

}  // namespace

void LockstepMatch::judge_round(HashRound& round) noexcept {
    round.judged = true;
    if (desync_.detected) {
        return;
    }
    const u64 agreed = majority(round.hashes, round.reported, local_slot_);
    // The first slot off the majority, and one of it to compare with — the host when it is.
    u8 diverged = kNoSlot;
    u8 against = round.hashes[local_slot_] == agreed ? local_slot_ : kNoSlot;
    for (u8 slot = 0; slot < kMaxMatchSlots; ++slot) {
        if (!reported(round.reported, slot)) {
            continue;
        }
        const bool agrees = round.hashes[slot] == agreed;
        diverged = !agrees && diverged == kNoSlot ? slot : diverged;
        against = agrees && against == kNoSlot ? slot : against;
    }
    if (diverged != kNoSlot) {
        begin_probe(round, diverged, against);
    }
}

void LockstepMatch::begin_probe(const HashRound& round, u8 diverged, u8 against) noexcept {
    desync_ = DesyncReport{};
    desync_.detected = true;
    desync_.tick = round.tick;
    desync_.slot = diverged;
    desync_.against = against;
    const u8 remote = diverged == local_slot_ ? against : diverged;
    const Retained* own = retained(round.tick);
    if (own == nullptr || own->tree.tree().node_count() == 0 || remote_of_slot(remote) == nullptr) {
        finish_probe(false);
        return;
    }
    match_detail::unmake(allocator_, probe_);
    probe_ = match_detail::make<Probe>(allocator_);
    if (probe_ == nullptr) {
        finish_probe(false);
        return;
    }
    probe_->id = next_probe_id_++;
    probe_->tick = round.tick;
    probe_->remote = remote;
    probe_->diverged = diverged;
    probe_->against = against;
    probe_->field.diverged = true;
    const determinism::HashNode& root = own->tree.tree().node(0);
    determinism::Divergence& path = probe_->field.path;
    path.diverged = true;
    path.levels[0] = root.level;
    path.ids[0] = root.id;
    path.names[0] = root.name;
    path.left = root.hash;
    path.right = round.hashes[remote];
    path.depth = 1;
    send_probe();
}

void LockstepMatch::send_probe() noexcept {
    Remote* remote = remote_of_slot(probe_->remote);
    if (remote == nullptr) {
        finish_probe(false);
        return;
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Probe));
    out.u32_(probe_->id);
    out.u64_(probe_->tick);
    match_wire::write_path(out, probe_->path);
    ++probe_->probes;
    ++counters_.probes_sent;
    (void)send_to(remote->peer, match_channel::kHashes, out.span());
}

void LockstepMatch::push_step(const ProbePath& path, u64 local_hash, u64 remote_hash) noexcept {
    const Retained* own = retained(probe_->tick);
    determinism::Divergence& descent = probe_->field.path;
    if (own == nullptr || descent.depth >= determinism::kHashDepth || path.depth == 0) {
        return;
    }
    const u32 node = find_node(own->tree.tree(), path);
    const determinism::HashNode& entry = own->tree.tree().node(node);
    descent.levels[descent.depth] = entry.level;
    descent.ids[descent.depth] = entry.id;
    descent.names[descent.depth] = entry.name;
    descent.left = local_hash;
    descent.right = remote_hash;
    ++descent.depth;
}

void LockstepMatch::on_probe_reply(Remote& remote, Span<const u8> body) noexcept {
    Reader in(body);
    const u32 id = in.u32_();
    const u64 tick = in.u64_();
    const bool found = in.u8_() != 0;
    const u32 count = in.count(match_wire::kMaxEntries);
    Array<ProbeChild> children(allocator_);
    for (u32 index = 0; index < count && in.ok(); ++index) {
        ProbeChild child;
        if (match_wire::read_child(in, child)) {
            (void)children.push_back(child);
        }
    }
    if (!in.done()) {
        ++counters_.messages_malformed;
        return;
    }
    if (probe_ == nullptr || probe_->id != id || probe_->tick != tick ||
        remote.slot != probe_->remote) {
        return;
    }
    const Retained* own = retained(tick);
    if (!found || own == nullptr) {
        finish_probe(false);
        return;
    }
    const ProbeDecision decision = probe_compare(own->tree, probe_->path, children.span());
    switch (decision.step) {
        case ProbeStep::Descend:
            push_step(decision.next, decision.local_hash, decision.remote_hash);
            probe_->path = decision.next;
            send_probe();
            return;
        case ProbeStep::Leaf:
            if (decision.has_values) {
                push_step(decision.next, decision.local_hash, decision.remote_hash);
                desync_.has_values = true;
                desync_.agreed_value = decision.local_value;
                desync_.diverged_value = decision.remote_value;
            }
            finish_probe(true);
            return;
        case ProbeStep::ShapeMismatch:
            probe_->field.path.shape_mismatch = true;
            probe_->field.path.missing_identified = decision.missing_identified;
            probe_->field.path.missing_level = decision.missing_level;
            probe_->field.path.missing_id = decision.missing_id;
            probe_->field.path.missing_name = decision.missing_name;
            finish_probe(true);
            return;
    }
}

void LockstepMatch::finish_probe(bool narrowed) noexcept {
    desync_.narrowed = narrowed;
    if (probe_ != nullptr) {
        determinism::FieldDivergence& field = probe_->field;
        field.shape_mismatch = field.path.shape_mismatch;
        field.depth = field.path.depth;
        field.left = field.path.left;
        field.right = field.path.right;
        name_divergence(field);
        desync_.field = field;
        desync_.probes = probe_->probes;
        std::snprintf(desync_.component_name, kMaxPlayerName, "%s", field.component_name);
        std::snprintf(desync_.field_name, kMaxPlayerName, "%s", field.field_name);
        // `field` compares the host's tree (left) with the remote's (right); the report says which
        // side is the diverged one.
        const bool host_diverged = probe_->diverged == local_slot_;
        desync_.diverged_hash = host_diverged ? field.left : field.right;
        desync_.agreed_hash = host_diverged ? field.right : field.left;
        if (desync_.has_values && host_diverged) {
            std::swap(desync_.diverged_value, desync_.agreed_value);
        }
        match_detail::unmake(allocator_, probe_);
        probe_ = nullptr;
    }
    Writer out(scratch_);
    match_wire::write_report(out, desync_);
    broadcast(match_channel::kHashes, out.span());
    if (settings_.desync_policy == replay::DesyncPolicy::Disconnect) {
        end(MatchEnd::Desync);
    }
}

}  // namespace cy::net
