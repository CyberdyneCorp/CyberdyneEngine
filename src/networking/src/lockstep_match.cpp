// SPDX-License-Identifier: MIT
// The online lockstep match: what every peer does — the frame log, the turn it issues, events, the
// retained trees, the latency measure — and the client's half. The host's half is
// lockstep_host.cpp. See lockstep_match.h.
#include <cy/networking/lockstep_match.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

#include "lockstep_match_internal.h"
#include "lockstep_wire.h"

namespace cy::net {

using match_wire::Reader;
using match_wire::Type;
using match_wire::Writer;

// --- Names ----------------------------------------------------------------------------------------

const char* match_role_name(MatchRole role) noexcept {
    switch (role) {
        case MatchRole::Offline:
            return "offline";
        case MatchRole::Host:
            return "host";
        case MatchRole::Client:
            return "client";
    }
    return "unknown";
}

const char* match_phase_name(MatchPhase phase) noexcept {
    switch (phase) {
        case MatchPhase::Idle:
            return "idle";
        case MatchPhase::Connecting:
            return "connecting";
        case MatchPhase::Lobby:
            return "lobby";
        case MatchPhase::Running:
            return "running";
        case MatchPhase::Paused:
            return "paused";
        case MatchPhase::Ended:
            return "ended";
    }
    return "unknown";
}

const char* slot_kind_name(SlotKind kind) noexcept {
    switch (kind) {
        case SlotKind::Open:
            return "open";
        case SlotKind::Human:
            return "human";
        case SlotKind::Ai:
            return "ai";
        case SlotKind::Closed:
            return "closed";
    }
    return "unknown";
}

const char* drop_policy_name(DropPolicy policy) noexcept {
    return policy == DropPolicy::Ai ? "ai" : "idle";
}

const char* match_end_name(MatchEnd end) noexcept {
    switch (end) {
        case MatchEnd::None:
            return "none";
        case MatchEnd::Left:
            return "left";
        case MatchEnd::HostLost:
            return "host lost";
        case MatchEnd::Full:
            return "full";
        case MatchEnd::Incompatible:
            return "incompatible";
        case MatchEnd::InProgress:
            return "in progress";
        case MatchEnd::Desync:
            return "desync";
        case MatchEnd::Dropped:
            return "dropped";
        case MatchEnd::Protocol:
            return "protocol";
    }
    return "unknown";
}

const char* match_event_name(MatchEventKind kind) noexcept {
    switch (kind) {
        case MatchEventKind::Drop:
            return "drop";
        case MatchEventKind::Rejoin:
            return "rejoin";
        case MatchEventKind::Pause:
            return "pause";
        case MatchEventKind::Resume:
            return "resume";
        case MatchEventKind::Delay:
            return "delay";
    }
    return "unknown";
}

usize format_desync(char* buffer, usize capacity, const DesyncReport& report) noexcept {
    if (buffer == nullptr || capacity == 0) {
        return 0;
    }
    int written = 0;
    if (!report.detected) {
        written = std::snprintf(buffer, capacity, "no divergence");
    } else if (!report.narrowed) {
        written = std::snprintf(buffer, capacity,
                                "slot %u diverged from slot %u at tick %llu, not narrowed",
                                report.slot, report.against,
                                static_cast<unsigned long long>(report.tick));
    } else {
        written = std::snprintf(
            buffer, capacity,
            "slot %u diverged from slot %u at tick %llu: entity %llu, %s (%llu).%s (%llu)%s "
            "%lld against %lld, after %u probes",
            report.slot, report.against, static_cast<unsigned long long>(report.tick),
            static_cast<unsigned long long>(report.field.entity), report.component_name,
            static_cast<unsigned long long>(report.field.component), report.field_name,
            static_cast<unsigned long long>(report.field.field),
            report.field.shape_mismatch ? " shape mismatch" : ":",
            static_cast<long long>(report.diverged_value),
            static_cast<long long>(report.agreed_value), report.probes);
    }
    if (written < 0) {
        return 0;
    }
    return std::min(static_cast<usize>(written), capacity - 1);
}

// --- Construction ---------------------------------------------------------------------------------

LockstepMatch::LockstepMatch(Allocator& allocator, Transport& transport,
                             const MatchConfig& config) noexcept
    : allocator_(allocator),
      transport_(transport),
      config_(config),
      log_(allocator),
      events_(allocator),
      outbox_(allocator),
      outstanding_(allocator),
      staged_(allocator),
      staged_events_(allocator),
      in_flight_(allocator),
      record_(allocator, replay::CompatibilityManifest{}),
      remotes_(allocator),
      pending_(allocator),
      rounds_(allocator),
      trees_(allocator),
      scratch_(allocator) {
    config_.retained_trees = std::max<u32>(config_.retained_trees, 1U);
}

LockstepMatch::~LockstepMatch() {
    if (phase_ != MatchPhase::Ended && phase_ != MatchPhase::Idle) {
        leave();
    }
    for (Retained* tree : trees_) {
        match_detail::unmake(allocator_, tree);
    }
    for (Remote* remote : remotes_) {
        match_detail::unmake(allocator_, remote);
    }
    match_detail::unmake(allocator_, probe_);
    match_detail::unmake(allocator_, frames_);
}

// --- Opening --------------------------------------------------------------------------------------

Status LockstepMatch::join(const char* address, u64 rejoin_token) noexcept {
    if (role_ != MatchRole::Offline) {
        return fail(ErrorCode::InvalidArgument, "net: this match is already open");
    }
    auto peer = transport_.connect(address);
    if (!peer) {
        return make_unexpected(peer.error());
    }
    host_peer_ = *peer;
    role_ = MatchRole::Client;
    phase_ = MatchPhase::Connecting;
    rejoin_request_ = rejoin_token;
    return ok();
}

Status LockstepMatch::set_ready(bool ready) noexcept {
    if (phase_ != MatchPhase::Lobby || local_slot_ == kNoSlot) {
        return fail(ErrorCode::Unavailable, "net: there is no lobby to be ready in");
    }
    if (role_ == MatchRole::Host) {
        slots_[local_slot_].ready = ready;
        broadcast_lobby();
        return ok();
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Ready));
    out.u8_(ready ? 1U : 0U);
    return send_to(host_peer_, match_channel::kControl, out.span());
}

Status LockstepMatch::request_pause(bool paused) noexcept {
    if (phase_ != MatchPhase::Running && phase_ != MatchPhase::Paused) {
        return fail(ErrorCode::Unavailable, "net: only a running match pauses");
    }
    if (role_ == MatchRole::Host) {
        on_pause(local_slot_, paused);
        return ok();
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::PauseRequest));
    out.u8_(paused ? 1U : 0U);
    return send_to(host_peer_, match_channel::kControl, out.span());
}

void LockstepMatch::leave() noexcept {
    if (role_ == MatchRole::Client && host_peer_.valid()) {
        transport_.disconnect(host_peer_);
    }
    for (const Remote* remote : remotes_) {
        transport_.disconnect(remote->peer);
    }
    end(MatchEnd::Left);
}

void LockstepMatch::end(MatchEnd why) noexcept {
    if (phase_ == MatchPhase::Ended) {
        return;
    }
    phase_ = MatchPhase::Ended;
    end_ = why;
}

// --- The loop -------------------------------------------------------------------------------------

void LockstepMatch::update(u64 now_us) noexcept {
    now_us_ = now_us;
    transport_.advance_us(now_us);
    note_traffic();
    poll_connections();
    receive_all();
    if (role_ == MatchRole::Host && (phase_ == MatchPhase::Running || phase_ == MatchPhase::Paused)) {
        issue_turn(false);
        adapt_delay();
        close_ready_ticks();
        send_frames();
    } else if (role_ == MatchRole::Client &&
               (phase_ == MatchPhase::Running || phase_ == MatchPhase::Paused)) {
        issue_turn(false);
    }
    transport_.advance_us(now_us);
}

void LockstepMatch::poll_connections() noexcept {
    ConnectionEvent event;
    while (transport_.poll_event(event)) {
        if (event.kind == ConnectionEvent::Kind::Disconnected) {
            on_disconnected(event.peer, event.reason);
            continue;
        }
        if (role_ == MatchRole::Client && event.peer == host_peer_) {
            send_hello();
        } else if (role_ == MatchRole::Host && remote_for(event.peer) == nullptr) {
            auto* remote = match_detail::make<Remote>(allocator_);
            if (remote == nullptr || !remotes_.push_back(remote)) {
                match_detail::unmake(allocator_, remote);
                transport_.disconnect(event.peer);
                continue;
            }
            remote->peer = event.peer;
        }
    }
}

void LockstepMatch::receive_all() noexcept {
    Datagram datagram;
    while (transport_.receive(datagram)) {
        dispatch(datagram.peer, datagram.channel, datagram.bytes);
    }
}

void LockstepMatch::dispatch(PeerId peer, ChannelId channel, Span<const u8> bytes) noexcept {
    (void)channel;
    if (bytes.empty()) {
        ++counters_.messages_malformed;
        return;
    }
    const u8 type = bytes[0];
    const Span<const u8> body = bytes.subspan(1);
    if (role_ == MatchRole::Client) {
        if (peer == host_peer_) {
            client_message(type, body);
        }
        return;
    }
    if (Remote* remote = remote_for(peer); remote != nullptr) {
        host_message(*remote, type, body);
    }
}

Status LockstepMatch::send_to(PeerId peer, ChannelId channel, Span<const u8> bytes) noexcept {
    return transport_.send(peer, channel, DeliveryMode::ReliableOrdered, bytes);
}

void LockstepMatch::broadcast(ChannelId channel, Span<const u8> bytes) noexcept {
    for (const Remote* remote : remotes_) {
        if (remote->slot != kNoSlot) {
            (void)send_to(remote->peer, channel, bytes);
        }
    }
}

// --- Running --------------------------------------------------------------------------------------

Status LockstepMatch::begin_running(const MatchSettings& settings) noexcept {
    settings_ = settings;
    replay::LockstepConfiguration frames;
    frames.input_delay_ticks = std::clamp(delay_ == 0 ? settings.min_delay_ticks : delay_,
                                          settings.min_delay_ticks, settings.max_delay_ticks);
    frames.hash_exchange_interval = settings.hash_interval;
    frames.late_policy = settings.drop_policy == DropPolicy::Ai
                             ? replay::LatePolicy::SubstituteAgent
                             : replay::LatePolicy::RemoveParticipant;
    frames.desync_policy = settings.desync_policy;
    match_detail::unmake(allocator_, frames_);
    frames_ = match_detail::make<replay::LockstepSession>(allocator_, allocator_, record_, frames);
    if (frames_ == nullptr) {
        return fail(ErrorCode::OutOfMemory, "net: the match's frame record");
    }
    delay_ = frames.input_delay_ticks;
    // Nobody can issue for a tick before the first delay has passed: every participant has, in
    // effect, already declared those ticks empty — and the frame record is told so, or it would
    // find every participant late at tick zero.
    for (u32 index = 0; index < settings.slot_count; ++index) {
        if (slots_[index].kind == SlotKind::Human || slots_[index].kind == SlotKind::Ai) {
            if (Status added = frames_->add_participant(index + 1U); !added) {
                return added;
            }
            frames_->arrived(index + 1U, delay_ - 1U);
        }
    }
    through_ = delay_ - 1U;
    issued_any_ = true;
    for (u32 index = 0; index < kMaxMatchSlots; ++index) {
        slot_through_[index] = delay_ - 1U;
        blocked_since_us_[index] = 0;
    }
    phase_ = MatchPhase::Running;
    return ok();
}

u32 LockstepMatch::input_delay() const noexcept {
    if (frames_ == nullptr) {
        return delay_;
    }
    return frames_->input_delay(sim_next_);
}

u64 LockstepMatch::issue_tick() const noexcept {
    return sim_next_ + input_delay();
}

Status LockstepMatch::submit(Span<const u8> command) noexcept {
    if (local_slot_ == kNoSlot) {
        return fail(ErrorCode::Unavailable, "net: this side holds no slot");
    }
    if (phase_ != MatchPhase::Running && phase_ != MatchPhase::Paused) {
        return fail(ErrorCode::Unavailable, "net: commands are for a running match");
    }
    if (!local_active_) {
        return fail(ErrorCode::Unavailable, "net: this side was dropped and has not rejoined");
    }
    if (command.empty() || command.size() > kMaxMatchCommandBytes) {
        return fail(ErrorCode::InvalidArgument, "net: a command is 1 to 64 bytes");
    }
    MatchCommand entry;
    entry.slot = local_slot_;
    entry.size = static_cast<u8>(command.size());
    std::memcpy(entry.bytes, command.data(), command.size());
    ++counters_.commands_submitted;
    return outbox_.push_back(entry);
}

void LockstepMatch::issue_turn(bool force) noexcept {
    if (local_slot_ == kNoSlot || !local_active_) {
        return;
    }
    const u64 target = issue_tick();
    // The issue tick never goes back: a tick already declared complete gets no command, so a
    // shrinking delay holds commands here until the issue tick passes it.
    const bool advances = target > through_;
    const u64 interval = settings_.send_interval_ticks;
    const bool due = advances && (force || !outbox_.empty() || target >= through_ + interval);
    if (due) {
        for (MatchCommand& command : outbox_) {
            command.tick = target;
            if (command.slot == local_slot_) {
                (void)in_flight_.push_back(Submitted{target, sim_next_});
            }
        }
        if (role_ == MatchRole::Host) {
            host_issue(target);
            return;
        }
        for (const MatchCommand& command : outbox_) {
            (void)outstanding_.push_back(command);
        }
        outbox_.clear();
        through_ = target;
    }
    if (role_ == MatchRole::Client && (due || now_us_ - last_turn_us_ >= resend_us())) {
        send_turn();
    }
}

u64 LockstepMatch::resend_us() const noexcept {
    // Twice the send interval: a turn or a frames message lost is covered by the next one.
    const u64 rate = std::max<u32>(settings_.tick_rate, 1U);
    return (2U * settings_.send_interval_ticks * 1'000'000U) / rate;
}

void LockstepMatch::send_turn() noexcept {
    // Every command the host has not closed, every time: a turn lost is repeated by the next one
    // rather than retransmitted after a timeout, so a lost datagram costs the frontier nothing.
    usize kept = 0;
    for (usize index = 0; index < outstanding_.size(); ++index) {
        if (outstanding_[index].tick >= closed_end_) {
            outstanding_[kept++] = outstanding_[index];
        }
    }
    while (outstanding_.size() > kept) {
        outstanding_.pop_back();
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Turn));
    out.u64_(through_);
    out.u64_(closed_end_);
    out.u32_(static_cast<u32>(events_.size()));
    const usize count = std::min<usize>(outstanding_.size(), match_wire::kMaxEntries);
    out.u16_(static_cast<u16>(count));
    for (usize index = 0; index < count; ++index) {
        match_wire::write_command(out, outstanding_[index], false);
    }
    if (out.ok() && transport_
                        .send(host_peer_, match_channel::kTurns, DeliveryMode::Unreliable,
                              out.span())
                        .has_value()) {
        ++counters_.turns_sent;
        last_turn_us_ = now_us_;
    }
}

Status LockstepMatch::append_closed(Span<const MatchCommand> commands, u64 closed_end) noexcept {
    u64 previous = 0;
    for (const MatchCommand& command : commands) {
        if (command.tick < previous || command.tick >= closed_end) {
            return fail(ErrorCode::InvalidArgument,
                        "net: a frame's commands are in tick order, inside its range");
        }
        previous = command.tick;
        // A range repeated from before this side's frontier: those ticks are already here.
        if (command.tick < closed_end_) {
            continue;
        }
        if (Status pushed = log_.push_back(command); !pushed) {
            return pushed;
        }
    }
    closed_end_ = std::max(closed_end_, closed_end);
    return ok();
}

u32 LockstepMatch::ticks_to_run(u64 next) const noexcept {
    // A match that ended still runs the ticks it closed: a host that quit after closing them left
    // every client a battle to finish, exactly as it would have.
    if (next >= closed_end_) {
        return 0;
    }
    const u64 behind = closed_end_ - next;
    // A peer in step runs about one turn delay behind the frontier: the frontier is where every
    // participant's issue tick has reached. Within that and what jitter and the send intervals
    // add, one tick a frame. Further behind — a rejoin's re-simulation, a stall just ended — catch
    // up a quarter of the excess a frame, so the gap closes geometrically without one frame doing
    // all of it, and a peer never runs ahead of real time because it is merely at the delay.
    const u64 slack = input_delay() + (2U * settings_.send_interval_ticks) + 4U;
    if (behind <= slack) {
        return 1;
    }
    return static_cast<u32>(std::min<u64>(1U + ((behind - slack) / 4U), 240U));
}

Span<const MatchCommand> LockstepMatch::commands_at(u64 tick) const noexcept {
    if (tick >= closed_end_) {
        return {};
    }
    const MatchCommand* first =
        std::lower_bound(log_.begin(), log_.end(), tick,
                         [](const MatchCommand& command, u64 wanted) noexcept {
                             return command.tick < wanted;
                         });
    const MatchCommand* last = first;
    while (last != log_.end() && last->tick == tick) {
        ++last;
    }
    return {first, static_cast<usize>(last - first)};
}

Span<const MatchEvent> LockstepMatch::events_at(u64 tick) const noexcept {
    // Events are few and kept in the order they were scheduled, which is not tick order (a delay
    // change is announced before a rejoin further out): the ones for `tick` are contiguous only by
    // accident, so the caller is handed the whole list's matching run when there is one.
    if (tick >= closed_end_) {
        return {};
    }
    usize first = 0;
    while (first < events_.size() && events_[first].tick != tick) {
        ++first;
    }
    usize last = first;
    while (last < events_.size() && events_[last].tick == tick) {
        ++last;
    }
    return {events_.data() + first, last - first};
}

void LockstepMatch::simulated(u64 tick) noexcept {
    sim_next_ = std::max(sim_next_, tick + 1U);
    note_latency(tick);
    for (; events_applied_ < events_.size(); ++events_applied_) {
        if (events_[events_applied_].tick > sim_next_) {
            break;
        }
        apply_event(events_[events_applied_]);
    }
}

void LockstepMatch::note_latency(u64 tick) noexcept {
    usize kept = 0;
    for (usize index = 0; index < in_flight_.size(); ++index) {
        const Submitted entry = in_flight_[index];
        if (entry.tick > tick) {
            in_flight_[kept++] = entry;
            continue;
        }
        const u64 waited = entry.tick - entry.at_tick;
        latency_sum_ += waited;
        ++latency_count_;
        latency_worst_ = std::max(latency_worst_, waited);
    }
    while (in_flight_.size() > kept) {
        in_flight_.pop_back();
    }
}

f64 LockstepMatch::mean_command_latency_ticks() const noexcept {
    return latency_count_ == 0
               ? 0.0
               : static_cast<f64>(latency_sum_) / static_cast<f64>(latency_count_);
}

void LockstepMatch::apply_event(const MatchEvent& event) noexcept {
    switch (event.kind) {
        case MatchEventKind::Pause:
            paused_ = true;
            paused_by_ = event.slot;
            if (phase_ == MatchPhase::Running) {
                phase_ = MatchPhase::Paused;
            }
            break;
        case MatchEventKind::Resume:
            paused_ = false;
            paused_by_ = kNoSlot;
            if (phase_ == MatchPhase::Paused) {
                phase_ = MatchPhase::Running;
            }
            break;
        case MatchEventKind::Drop:
            if (event.slot < kMaxMatchSlots) {
                slots_[event.slot].dropped = true;
                slots_[event.slot].connected = false;
                slots_[event.slot].ai = settings_.drop_policy == DropPolicy::Ai;
            }
            break;
        case MatchEventKind::Rejoin:
            if (event.slot < kMaxMatchSlots) {
                slots_[event.slot].dropped = false;
                slots_[event.slot].connected = true;
                slots_[event.slot].ai = false;
            }
            break;
        case MatchEventKind::Delay:
            break;
    }
}

// --- Hashes ---------------------------------------------------------------------------------------

bool LockstepMatch::hash_due(u64 tick) const noexcept {
    return settings_.hash_interval != 0 && tick % settings_.hash_interval == 0 &&
           (phase_ == MatchPhase::Running || phase_ == MatchPhase::Paused);
}

RecordedStateTree& LockstepMatch::begin_hash(u64 tick) noexcept {
    if (trees_.size() < config_.retained_trees) {
        auto* made = match_detail::make<Retained>(allocator_, allocator_);
        if (made != nullptr && trees_.push_back(made)) {
            next_tree_ = static_cast<u32>(trees_.size() - 1U);
        } else {
            match_detail::unmake(allocator_, made);
        }
    } else {
        next_tree_ = (next_tree_ + 1U) % static_cast<u32>(trees_.size());
    }
    Retained& slot = *trees_[next_tree_];
    slot.tree.clear();
    slot.tick = tick;
    slot.valid = false;
    return slot.tree;
}

Status LockstepMatch::publish_hash(u64 tick) noexcept {
    if (trees_.empty() || trees_[next_tree_]->tick != tick) {
        return fail(ErrorCode::InvalidArgument, "net: publish the tick begin_hash was given");
    }
    Retained& slot = *trees_[next_tree_];
    slot.valid = true;
    const u64 root = slot.tree.root_hash();
    if (role_ == MatchRole::Host) {
        record_hash(local_slot_, tick, root);
        return ok();
    }
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::Hash));
    out.u64_(tick);
    out.u64_(root);
    return send_to(host_peer_, match_channel::kHashes, out.span());
}

const LockstepMatch::Retained* LockstepMatch::retained(u64 tick) const noexcept {
    for (const Retained* tree : trees_) {
        if (tree->valid && tree->tick == tick) {
            return tree;
        }
    }
    return nullptr;
}

// --- Measurements ---------------------------------------------------------------------------------

void LockstepMatch::note_traffic() noexcept {
    if (role_ == MatchRole::Client) {
        const ConnectionStats stats = transport_.stats(host_peer_);
        retired_in_ = std::max(retired_in_, stats.bytes_in);
        retired_out_ = std::max(retired_out_, stats.bytes_out);
        return;
    }
    for (Remote* remote : remotes_) {
        const ConnectionStats stats = transport_.stats(remote->peer);
        remote->bytes_in = std::max(remote->bytes_in, stats.bytes_in);
        remote->bytes_out = std::max(remote->bytes_out, stats.bytes_out);
    }
}

u64 LockstepMatch::bytes_out() const noexcept {
    u64 total = retired_out_;
    if (role_ == MatchRole::Client) {
        return std::max(total, transport_.stats(host_peer_).bytes_out);
    }
    for (const Remote* remote : remotes_) {
        total += std::max(remote->bytes_out, transport_.stats(remote->peer).bytes_out);
    }
    return total;
}

u64 LockstepMatch::bytes_in() const noexcept {
    u64 total = retired_in_;
    if (role_ == MatchRole::Client) {
        return std::max(total, transport_.stats(host_peer_).bytes_in);
    }
    for (const Remote* remote : remotes_) {
        total += std::max(remote->bytes_in, transport_.stats(remote->peer).bytes_in);
    }
    return total;
}

u32 LockstepMatch::round_trip_ms() const noexcept {
    if (role_ == MatchRole::Client) {
        return transport_.stats(host_peer_).round_trip_us / 1000U;
    }
    u32 worst = 0;
    for (const Remote* remote : remotes_) {
        worst = std::max(worst, transport_.stats(remote->peer).round_trip_us / 1000U);
    }
    return worst;
}

// --- The client -----------------------------------------------------------------------------------

void LockstepMatch::send_hello() noexcept {
    match_wire::Hello hello;
    std::snprintf(hello.platform, sizeof(hello.platform), "%s", config_.scope.platform);
    std::snprintf(hello.architecture, sizeof(hello.architecture), "%s",
                  config_.scope.architecture);
    hello.build_id = config_.scope.build_id;
    hello.schema_set_hash = config_.scope.schema_set_hash;
    hello.profile = static_cast<u8>(config_.scope.profile);
    hello.content_hash = config_.content_hash;
    std::snprintf(hello.name, sizeof(hello.name), "%s", config_.name);
    hello.rejoin_token = rejoin_request_;
    Writer out(scratch_);
    match_wire::write_hello(out, hello);
    (void)send_to(host_peer_, match_channel::kControl, out.span());
}

void LockstepMatch::client_message(u8 type, Span<const u8> body) noexcept {
    switch (static_cast<Type>(type)) {
        case Type::Welcome:
            on_welcome(body);
            return;
        case Type::Lobby:
            on_lobby(body);
            return;
        case Type::Start:
            on_start(body);
            return;
        case Type::Frames:
            on_frames(body);
            return;
        case Type::Probe:
            on_probe(body);
            return;
        case Type::Desync:
            on_desync(body);
            return;
        case Type::Refused:
            on_refused(body);
            return;
        default:
            ++counters_.messages_malformed;
            return;
    }
}

void LockstepMatch::on_welcome(Span<const u8> body) noexcept {
    Reader in(body);
    const u8 slot = in.u8_();
    const u64 token = in.u64_();
    if (!in.done() || slot >= kMaxMatchSlots) {
        ++counters_.messages_malformed;
        return;
    }
    local_slot_ = slot;
    token_ = token;
    if (phase_ == MatchPhase::Connecting) {
        phase_ = MatchPhase::Lobby;
    }
}

void LockstepMatch::on_lobby(Span<const u8> body) noexcept {
    Reader in(body);
    MatchSettings settings;
    if (!match_wire::read_settings(in, settings) ||
        !match_wire::read_slots(in, slots_, settings.slot_count) || !in.done()) {
        ++counters_.messages_malformed;
        return;
    }
    settings_ = settings;
}

void LockstepMatch::on_start(Span<const u8> body) noexcept {
    Reader in(body);
    MatchSettings settings;
    if (!match_wire::read_settings(in, settings) ||
        !match_wire::read_slots(in, slots_, settings.slot_count)) {
        ++counters_.messages_malformed;
        return;
    }
    const u32 delay = in.u32_();
    if (!in.done() || delay == 0) {
        ++counters_.messages_malformed;
        return;
    }
    delay_ = delay;
    if (Status running = begin_running(settings); !running) {
        end(MatchEnd::Protocol);
        return;
    }
    // A player coming back issues nothing until the host's `Rejoin` names the tick it may.
    local_active_ = rejoin_request_ == 0;
}

void LockstepMatch::on_frames(Span<const u8> body) noexcept {
    Reader in(body);
    const u64 first_tick = in.u64_();
    const u64 closed_end = in.u64_();
    staged_.clear();
    staged_events_.clear();
    const u32 commands = in.count(match_wire::kMaxEntries);
    for (u32 index = 0; index < commands && in.ok(); ++index) {
        MatchCommand command;
        if (match_wire::read_command(in, command, true)) {
            (void)staged_.push_back(command);
        }
    }
    const u32 first_event = in.u32_();
    const u32 events = in.count(match_wire::kMaxEntries);
    for (u32 index = 0; index < events && in.ok(); ++index) {
        MatchEvent event;
        if (match_wire::read_event(in, event)) {
            (void)staged_events_.push_back(event);
        }
    }
    if (!in.done() || first_tick > closed_end) {
        ++counters_.messages_malformed;
        return;
    }
    // Before the start it belongs to (a frames message is not ordered with the reliable stream),
    // or covering only what is already here: nothing to take. The next one repeats it.
    if (frames_ == nullptr) {
        return;
    }
    take_events(first_event);
    if (first_tick > closed_end_ || closed_end <= closed_end_) {
        return;
    }
    if (Status appended = append_closed(staged_.span(), closed_end); !appended) {
        ++counters_.messages_malformed;
        end(MatchEnd::Protocol);
    }
}

void LockstepMatch::take_events(u32 first_event) noexcept {
    // The events past the ones already here, in the order the host scheduled them.
    if (first_event > events_.size()) {
        return;
    }
    const usize skip = events_.size() - first_event;
    for (usize index = skip; index < staged_events_.size(); ++index) {
        const MatchEvent& event = staged_events_[index];
        (void)events_.push_back(event);
        if (event.kind == MatchEventKind::Delay && frames_ != nullptr && event.tick > 0) {
            (void)frames_->schedule_input_delay(event.value, event.tick, event.tick - 1U);
        }
        // This side's own drop and return, in the order the host announced them: whether it
        // issues turns is that order's, not the re-simulation's of events long past.
        if (event.slot != local_slot_) {
            continue;
        }
        if (event.kind == MatchEventKind::Drop) {
            local_active_ = false;
        } else if (event.kind == MatchEventKind::Rejoin) {
            local_active_ = true;
            through_ = std::max<u64>(through_, event.tick - 1U);
        }
    }
}

void LockstepMatch::on_probe(Span<const u8> body) noexcept {
    Reader in(body);
    const u32 id = in.u32_();
    const u64 tick = in.u64_();
    ProbePath path;
    if (!match_wire::read_path(in, path) || !in.done()) {
        ++counters_.messages_malformed;
        return;
    }
    Array<ProbeChild> children(allocator_);
    const Retained* tree = retained(tick);
    const bool found = tree != nullptr && probe_children(tree->tree, path, children).has_value();
    Writer out(scratch_);
    out.u8_(static_cast<u8>(Type::ProbeReply));
    out.u32_(id);
    out.u64_(tick);
    out.u8_(found ? 1U : 0U);
    out.u16_(static_cast<u16>(found ? std::min<usize>(children.size(), match_wire::kMaxEntries)
                                    : 0U));
    for (usize index = 0; found && index < children.size() && index < match_wire::kMaxEntries;
         ++index) {
        match_wire::write_child(out, children[index]);
    }
    (void)send_to(host_peer_, match_channel::kHashes, out.span());
}

void LockstepMatch::on_desync(Span<const u8> body) noexcept {
    Reader in(body);
    DesyncReport report;
    if (!match_wire::read_report(in, report)) {
        ++counters_.messages_malformed;
        return;
    }
    desync_ = report;
    if (settings_.desync_policy == replay::DesyncPolicy::Disconnect) {
        end(MatchEnd::Desync);
    }
}

void LockstepMatch::on_refused(Span<const u8> body) noexcept {
    Reader in(body);
    const MatchEnd why = in.enumerator(MatchEnd::Protocol);
    end(in.done() ? why : MatchEnd::Protocol);
}

void LockstepMatch::on_disconnected(PeerId peer, DisconnectReason reason) noexcept {
    (void)reason;
    if (role_ == MatchRole::Client) {
        if (peer == host_peer_) {
            end(end_ == MatchEnd::None && phase_ != MatchPhase::Ended ? MatchEnd::HostLost : end_);
        }
        return;
    }
    Remote* remote = remote_for(peer);
    if (remote == nullptr) {
        return;
    }
    const u8 slot = remote->slot;
    retired_in_ += remote->bytes_in;
    retired_out_ += remote->bytes_out;
    for (usize index = 0; index < remotes_.size(); ++index) {
        if (remotes_[index] == remote) {
            remotes_.erase(index);
            break;
        }
    }
    match_detail::unmake(allocator_, remote);
    if (slot == kNoSlot) {
        return;
    }
    if (phase_ == MatchPhase::Lobby) {
        slots_[slot] = MatchSlot{};
        slots_[slot].kind = SlotKind::Open;
        slots_[slot].team = settings_.slots[slot].team;
        broadcast_lobby();
        return;
    }
    if (phase_ == MatchPhase::Running || phase_ == MatchPhase::Paused) {
        // A goodbye is a drop now, not after the deadline: nobody waits for a player who said so.
        if (!slots_[slot].dropped) {
            drop_slot(slot, closed_end_);
        }
    }
}

}  // namespace cy::net
