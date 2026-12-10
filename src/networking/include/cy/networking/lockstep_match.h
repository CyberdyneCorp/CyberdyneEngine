// SPDX-License-Identifier: MIT
#pragma once
// An online lockstep match: a lobby, commands relayed through a host, a turn delay that follows the
// round trip, state hashes compared and a divergence narrowed to a field, dropped and returning
// players, a pause, and the match's command log. Issue #82, online lockstep.
//
// ================================================================================================
// THE SHAPE: A RELAY, NOT A MESH
// ================================================================================================
//
//   client ── Turn{through, commands} ──▶ HOST ── Frames{closed ticks: commands, events} ──▶ every
//   client ◀── Probe / Desync ────────── HOST ◀── Hash{tick, root} ──────────────────────── client
//
// Every peer sends its commands to the host; the host CLOSES a tick once every participant has said
// it will send nothing more for it, and broadcasts the closed tick — its commands in (slot, order)
// order, and its events — to everyone, itself included. A peer simulates a tick only once it holds
// that tick closed. So the order every peer executes is the host's order, and there is one
// authority for everything a mesh would have to agree about: when a silent player is dropped, when
// a returning one is back, when the match pauses, when the turn delay changes. Each of those is an
// EVENT in the frame stream at a tick, and every peer meets it at the same tick.
//
// The cost of the relay is latency: a client's command crosses twice. The turn delay pays for it.
//
// ================================================================================================
// THE TURN DELAY IS A SCHEDULE, AND THE HOST KEEPS IT
// ================================================================================================
//
// A command issued at local tick `n` is for tick `n + delay`. The host measures every client's
// round trip and jitter and keeps the delay at what the slowest needs — the round trip, twice the
// jitter, both sides' send intervals and a margin — between the settings' bounds. A change is
// scheduled at a future tick in `replay::LockstepSession`, the one place input delay lives, and
// travels as a `Delay` event; a peer's issue tick never moves backwards, so a shrinking delay is
// absorbed rather than leaving a tick a peer already declared complete with a command in it.
//
// ================================================================================================
// A SILENT PLAYER STALLS THE OTHERS FOR AT MOST `drop_after_ms`
// ================================================================================================
//
// A tick cannot close without every participant, so a player who stops sending stops the match. The
// host times only the participants that are BLOCKING the next tick — a player waiting for that tick
// like everyone else is not late — and a blocker silent for `drop_after_ms` is expelled through
// `replay::LockstepSession::expel()`, which records the decision. Its slot's later commands are
// refused. `DropPolicy::Idle` leaves its units standing; `DropPolicy::Ai` hands its slot to the
// host's game, which submits for it (`submit_as`). A dropped player that comes back with its token
// is sent the whole frame log, re-simulates to the frontier, and is a participant again from a
// `Rejoin` event's tick.
//
// ================================================================================================
// DIVERGENCE IS DETECTED BY HASHES AND NARROWED BY A DESCENT
// ================================================================================================
//
// Every `hash_interval` ticks each peer publishes its state's root hash and keeps its full tree
// (`RecordedStateTree`). The host groups the roots it has for a tick; a peer outside the largest
// group — or the host itself, when every client agrees with every other and not with it — has
// diverged. The host then walks the diverging peer's tree from the root by probes, one node's
// children at a time (lockstep_tree.h), to the field that differs, and broadcasts the report: the
// tick, the slot, the path, the names, both hashes and both values.
//
// ================================================================================================
// WHAT THIS FILE IS NOT
// ================================================================================================
//
// **No simulation.** A command is bytes the application's simulation understands; a hash is a
// number it computed; a tree is one it built. `cy::game_backend`'s online lockstep driver joins
// this to the RTS's fixed-point session, and a test joins it to a toy one.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/determinism/validator.h>
#include <cy/core/memory/array.h>
#include <cy/networking/crypto.h>
#include <cy/networking/lockstep_tree.h>
#include <cy/networking/mode.h>
#include <cy/networking/transport.h>
#include <cy/replay/lockstep.h>
#include <cy/replay/log.h>

namespace cy::net {

/// The channels a match uses. Fixed, so peers cannot disagree about them.
namespace match_channel {
/// Reliable and ordered: the lobby, the start, a rejoin's catch-up, pause requests and refusals.
inline constexpr ChannelId kControl = 0;
/// UNRELIABLE: turns (client to host) and frames (host to client). Each repeats everything the
/// other side has not acknowledged, so a lost datagram is covered by the next one a send interval
/// later instead of by a retransmission a timeout later, and no lost datagram holds the ones
/// behind it the way an ordered reliable channel would.
inline constexpr ChannelId kTurns = 1;
/// Reliable and ordered: hashes, probes, their answers and the desync report.
inline constexpr ChannelId kHashes = 2;
}  // namespace match_channel

/// The most slots a match has: four players a side.
inline constexpr u32 kMaxMatchSlots = 8;
/// A command is a simulation's order, not a payload: 64 bytes is three of the RTS's.
inline constexpr u32 kMaxMatchCommandBytes = 64;
/// A player's name, NUL included, and the width of a report's names.
inline constexpr u32 kMaxPlayerName = 24;
/// A map's name in the settings, NUL included.
inline constexpr u32 kMaxMapName = 32;
/// A field of no slot: an event that names none, a report with no counterpart.
inline constexpr u8 kNoSlot = 0xFF;

/// Which side of a match this is.
enum class MatchRole : u8 { Offline = 0, Host, Client };
const char* match_role_name(MatchRole role) noexcept;

/// Where a match is.
enum class MatchPhase : u8 {
    Idle = 0,
    /// A client waiting for the handshake and the host's welcome.
    Connecting,
    /// Slots, names, ready flags; the host may start.
    Lobby,
    Running,
    /// A `Pause` event was met and no `Resume` yet: no tick closes.
    Paused,
    Ended,
};
const char* match_phase_name(MatchPhase phase) noexcept;

/// What a slot holds. The host's settings declare the slots; a joining player takes the first open.
enum class SlotKind : u8 {
    Open = 0,
    /// A person, at the host or a client.
    Human,
    /// The host's game plays it from the start.
    Ai,
    Closed,
};
const char* slot_kind_name(SlotKind kind) noexcept;

/// What happens to a dropped player's slot.
enum class DropPolicy : u8 {
    /// Its units stand where they are: no more commands (`LatePolicy::RemoveParticipant`).
    Idle = 0,
    /// The host's game plays it (`LatePolicy::SubstituteAgent`).
    Ai,
};
const char* drop_policy_name(DropPolicy policy) noexcept;

/// Why a match ended, or why a join was refused.
enum class MatchEnd : u8 {
    None = 0,
    /// This side left.
    Left,
    /// The host went away. There is no host migration: the authority for every tick is gone.
    HostLost,
    /// The lobby had no open slot.
    Full,
    /// The joining build differs from the host's: platform, architecture, build or content.
    Incompatible,
    /// The match is running and the joiner holds no dropped slot's token.
    InProgress,
    /// The peers diverged and the settings say to end.
    Desync,
    /// This side was expelled: it stopped sending for longer than the host waits.
    Dropped,
    /// The host's settings, a message or a command this side cannot read.
    Protocol,
};
const char* match_end_name(MatchEnd end) noexcept;

/// One slot as the host's settings declare it.
struct MatchSlotSpec {
    SlotKind kind = SlotKind::Open;
    /// The simulation's team: which units the slot may order is the application's rule over it.
    u8 team = 0;
};

/// What every peer runs. The host's are the match's; a client receives them in `Start`.
struct MatchSettings {
    /// The simulation's seed and content: a client whose content hash differs is refused.
    u64 seed = 0;
    u64 content_hash = 0;
    char map[kMaxMapName] = {};
    u32 slot_count = 2;
    MatchSlotSpec slots[kMaxMatchSlots] = {{SlotKind::Human, 1}, {SlotKind::Open, 2}};

    u32 tick_rate = 60;
    /// A peer sends its turn, and the host its closed frames, at most this often.
    u32 send_interval_ticks = 2;
    /// The turn delay's bounds and the margin above what the slowest round trip needs.
    u32 min_delay_ticks = 4;
    u32 max_delay_ticks = 45;
    u32 delay_margin_ticks = 2;
    /// Exchange a state hash every this many ticks.
    u32 hash_interval = 30;
    /// How long a blocking participant may be silent before it is dropped.
    u32 drop_after_ms = 1500;
    /// A returning player becomes a participant this many ticks past the frontier.
    u32 rejoin_lead_ticks = 120;
    DropPolicy drop_policy = DropPolicy::Idle;
    /// `Continue` reports and plays on; `Disconnect` ends the match for everyone.
    replay::DesyncPolicy desync_policy = replay::DesyncPolicy::Continue;
};

/// One slot as every peer sees it.
struct MatchSlot {
    SlotKind kind = SlotKind::Open;
    u8 team = 0;
    bool ready = false;
    /// A person is in it now (the host's own slot always).
    bool connected = false;
    /// It was dropped and has not come back.
    bool dropped = false;
    /// The host's game submits for it: an AI slot, or a dropped slot under `DropPolicy::Ai`.
    bool ai = false;
    char name[kMaxPlayerName] = {};
    /// The host's measurement of the slot's round trip; zero for the host.
    u32 round_trip_ms = 0;
};

/// One command of a closed tick.
struct MatchCommand {
    u64 tick = 0;
    u8 slot = 0;
    u8 size = 0;
    u8 bytes[kMaxMatchCommandBytes] = {};

    [[nodiscard]] Span<const u8> payload() const noexcept { return {bytes, size}; }
};

/// What the host decided at a tick.
enum class MatchEventKind : u8 {
    /// `slot` was dropped before this tick: none of its commands from here on.
    Drop = 0,
    /// `slot` is a participant again from this tick.
    Rejoin,
    /// No tick from this one closes until a `Resume`; `slot` asked.
    Pause,
    /// Ticks close again from this one; `slot` asked.
    Resume,
    /// The turn delay is `value` ticks from this tick.
    Delay,
};
const char* match_event_name(MatchEventKind kind) noexcept;

/// One decision of the host's, met by every peer at its tick.
struct MatchEvent {
    u64 tick = 0;
    MatchEventKind kind = MatchEventKind::Drop;
    u8 slot = kNoSlot;
    u32 value = 0;
};

/// The divergence, as far as the descent went.
struct DesyncReport {
    bool detected = false;
    /// The descent reached a field, or a child one side lacks.
    bool narrowed = false;
    u64 tick = 0;
    /// The slot whose state differs from the majority's, and the one it was compared with.
    u8 slot = kNoSlot;
    u8 against = kNoSlot;
    /// The path the descent took, root first, with the names this side's tree gives its nodes, and
    /// the entity, component and field it named (`determinism::localise()`'s shape).
    determinism::FieldDivergence field;
    char component_name[kMaxPlayerName] = {};
    char field_name[kMaxPlayerName] = {};
    /// The hashes and, at a field, the values: `slot`'s and `against`'s.
    u64 diverged_hash = 0;
    u64 agreed_hash = 0;
    bool has_values = false;
    i64 diverged_value = 0;
    i64 agreed_value = 0;
    /// Probe round trips the descent took.
    u32 probes = 0;
};

/// One line a person reads, into `buffer`. Returns the bytes written.
usize format_desync(char* buffer, usize capacity, const DesyncReport& report) noexcept;

/// What a match measured, for the report and the tests.
struct MatchCounters {
    u64 turns_sent = 0;
    u64 frames_sent = 0;
    u64 commands_submitted = 0;
    u64 commands_refused = 0;
    u64 messages_malformed = 0;
    u64 hashes_compared = 0;
    u64 probes_sent = 0;
    u64 delay_changes = 0;
    u64 drops = 0;
    u64 rejoins = 0;
    /// The longest the frontier waited on a blocking participant, milliseconds.
    u32 longest_block_ms = 0;
};

/// The host's game, asked whether `slot` may give this command: the application's ownership rule
/// (the RTS: does the order address only the slot's units). Null admits everything.
using MatchCommandFilter = bool (*)(void* user, u8 slot, Span<const u8> command) noexcept;

/// The configuration a match is opened with.
struct MatchConfig {
    /// Every peer's build and content identity, as `join_verdict()` compares them under Lockstep.
    CompatibilityScope scope;
    /// The content this side plays — the map's package hash. A client whose content differs from
    /// the host's `MatchSettings::content_hash` is refused `Incompatible`.
    u64 content_hash = 0;
    char name[kMaxPlayerName] = {};
    MatchCommandFilter filter = nullptr;
    void* filter_user = nullptr;
    /// Trees kept for the descent: this many most recent exchanges.
    u32 retained_trees = 8;
    /// Where the host's rejoin tokens come from: the operating system's unless a test says.
    crypto::EntropySource entropy = crypto::system_entropy();
};

/// One side of an online lockstep match: the host or a client. See the header.
class LockstepMatch {
public:
    LockstepMatch(Allocator& allocator, Transport& transport, const MatchConfig& config) noexcept;
    ~LockstepMatch();

    LockstepMatch(const LockstepMatch&) = delete;
    LockstepMatch& operator=(const LockstepMatch&) = delete;

    // --- Opening ---------------------------------------------------------------------------------

    /// Open a lobby with these settings; this side takes the first Human slot.
    [[nodiscard]] Status host(const MatchSettings& settings) noexcept;
    /// Connect to a host at `address` and join its lobby, or — with the token a slot was given —
    /// take that slot back in a running match.
    [[nodiscard]] Status join(const char* address, u64 rejoin_token = 0) noexcept;
    /// A client still connected after the host dropped it: ask for its slot back.
    [[nodiscard]] Status rejoin() noexcept;

    /// The host's command filter, when it is made after the match (the RTS's needs the session).
    void set_filter(MatchCommandFilter filter, void* user) noexcept {
        config_.filter = filter;
        config_.filter_user = user;
    }

    // --- The lobby -------------------------------------------------------------------------------

    [[nodiscard]] Status set_ready(bool ready) noexcept;
    /// Host: every Human slot filled and ready — start. Unavailable otherwise, naming why.
    [[nodiscard]] Status start() noexcept;
    /// Host: whether `start()` would start.
    [[nodiscard]] bool can_start() const noexcept;

    // --- The loop --------------------------------------------------------------------------------

    /// The network: receive, handshake, lobby, turns, frames, drops, the delay, hashes, probes and
    /// the flush. Call once a frame, before the simulation's ticks.
    void update(u64 now_us) noexcept;

    /// This side's commands, for the next tick it issues for.
    [[nodiscard]] Status submit(Span<const u8> command) noexcept;
    /// Host: commands for an AI-played slot. PermissionDenied for a slot a person holds.
    [[nodiscard]] Status submit_as(u8 slot, Span<const u8> command) noexcept;

    /// Whether `tick` is closed here.
    [[nodiscard]] bool ready(u64 tick) const noexcept { return tick < closed_end_; }
    /// How many ticks to run this frame with `next` the next to run: one, a few more when far
    /// behind the frontier, none when `next` is not closed.
    [[nodiscard]] u32 ticks_to_run(u64 next) const noexcept;
    /// `tick`'s commands and events, in the order every peer applies them. Empty when not closed.
    [[nodiscard]] Span<const MatchCommand> commands_at(u64 tick) const noexcept;
    [[nodiscard]] Span<const MatchEvent> events_at(u64 tick) const noexcept;
    /// The application ran `tick`: it is what the next commands are issued after.
    void simulated(u64 tick) noexcept;
    [[nodiscard]] bool hash_due(u64 tick) const noexcept;
    /// The tree to build the state after `tick` into: one of the match's own, which it keeps for
    /// the descent. Cleared. Then `publish_hash(tick)`: its root hash is what is compared.
    [[nodiscard]] RecordedStateTree& begin_hash(u64 tick) noexcept;
    [[nodiscard]] Status publish_hash(u64 tick) noexcept;

    /// Ask the host to pause (true) or resume. Every peer meets the event at the same tick.
    [[nodiscard]] Status request_pause(bool paused) noexcept;
    /// Leave: goodbye to the transport. The match ends `Left` here.
    void leave() noexcept;

    // --- What it says ----------------------------------------------------------------------------

    [[nodiscard]] MatchRole role() const noexcept { return role_; }
    [[nodiscard]] MatchPhase phase() const noexcept { return phase_; }
    [[nodiscard]] MatchEnd end_reason() const noexcept { return end_; }
    [[nodiscard]] u8 local_slot() const noexcept { return local_slot_; }
    [[nodiscard]] u64 rejoin_token() const noexcept { return token_; }
    /// A client's connection to its host.
    [[nodiscard]] PeerId host_peer() const noexcept { return host_peer_; }
    [[nodiscard]] const MatchSettings& settings() const noexcept { return settings_; }
    [[nodiscard]] const MatchSlot& slot(u32 index) const noexcept { return slots_[index]; }
    /// The first tick not yet closed.
    [[nodiscard]] u64 frontier() const noexcept { return closed_end_; }
    /// The turn delay in force for commands issued now.
    [[nodiscard]] u32 input_delay() const noexcept;
    /// The worst round trip the host measured, and this side's own to the host.
    [[nodiscard]] u32 round_trip_ms() const noexcept;
    /// The slot that paused the match, or `kNoSlot`.
    [[nodiscard]] u8 paused_by() const noexcept { return paused_by_; }
    [[nodiscard]] const DesyncReport& desync() const noexcept { return desync_; }
    [[nodiscard]] const MatchCounters& counters() const noexcept { return counters_; }
    /// Every closed tick's commands, in tick order: the match's command log.
    [[nodiscard]] Span<const MatchCommand> log() const noexcept { return log_.span(); }
    [[nodiscard]] Span<const MatchEvent> events() const noexcept { return events_.span(); }
    /// The deadline decisions and delay schedule, as `replay::LockstepSession` recorded them.
    [[nodiscard]] const replay::LockstepSession& frames() const noexcept { return *frames_; }
    /// Bytes this side's transport moved to and from its peers (the host: all of them).
    [[nodiscard]] u64 bytes_out() const noexcept;
    [[nodiscard]] u64 bytes_in() const noexcept;
    /// Ticks one of this side's commands waited between being submitted and running here: the
    /// mean and the worst over the match, in ticks.
    [[nodiscard]] f64 mean_command_latency_ticks() const noexcept;
    [[nodiscard]] u64 worst_command_latency_ticks() const noexcept { return latency_worst_; }

private:
    struct Remote;
    struct HashRound;
    struct Retained;
    struct Probe;

    // Common (lockstep_match.cpp).
    void receive_all() noexcept;
    void dispatch(PeerId peer, ChannelId channel, Span<const u8> bytes) noexcept;
    void poll_connections() noexcept;
    void on_disconnected(PeerId peer, DisconnectReason reason) noexcept;
    void forget_remote(Remote* remote) noexcept;
    void vacate(u8 slot) noexcept;
    [[nodiscard]] Status send_to(PeerId peer, ChannelId channel, Span<const u8> bytes) noexcept;
    void broadcast(ChannelId channel, Span<const u8> bytes) noexcept;
    void end(MatchEnd why) noexcept;
    [[nodiscard]] Status begin_running(const MatchSettings& settings) noexcept;
    [[nodiscard]] Status append_closed(Span<const MatchCommand> commands, u64 closed_end) noexcept;
    void take_events(u32 first_event) noexcept;
    void send_turn() noexcept;
    [[nodiscard]] u64 resend_us() const noexcept;
    void apply_event(const MatchEvent& event) noexcept;
    void issue_turn(bool force) noexcept;
    void host_issue(u64 target) noexcept;
    void stamp_outbox(u64 target) noexcept;
    [[nodiscard]] u64 issue_tick() const noexcept;
    void note_latency(u64 tick) noexcept;
    [[nodiscard]] const Retained* retained(u64 tick) const noexcept;

    // Client (lockstep_client.cpp).
    void client_message(u8 type, Span<const u8> body) noexcept;
    void on_welcome(Span<const u8> body) noexcept;
    void on_lobby(Span<const u8> body) noexcept;
    void on_start(Span<const u8> body) noexcept;
    void on_frames(Span<const u8> body) noexcept;
    void on_probe(Span<const u8> body) noexcept;
    void on_desync(Span<const u8> body) noexcept;
    void on_refused(Span<const u8> body) noexcept;
    void send_hello() noexcept;

    // Host (lockstep_host.cpp).
    void host_message(Remote& remote, u8 type, Span<const u8> body) noexcept;
    void on_hello(Remote& remote, Span<const u8> body) noexcept;
    void on_turn(Remote& remote, Span<const u8> body) noexcept;
    void take_turn(u8 slot, u64 through) noexcept;
    void on_hash(Remote& remote, Span<const u8> body) noexcept;
    void on_probe_reply(Remote& remote, Span<const u8> body) noexcept;
    void on_ready(Remote& remote, Span<const u8> body) noexcept;
    void on_pause(u8 slot, bool paused) noexcept;
    void admit_rejoin(Remote& remote, u8 slot, bool catch_up) noexcept;
    void admit_new(Remote& remote, const char* name) noexcept;
    void refuse(PeerId peer, MatchEnd why) noexcept;
    void broadcast_lobby() noexcept;
    [[nodiscard]] Status send_catch_up(Remote& remote) noexcept;
    [[nodiscard]] Status send_frame_range(PeerId peer, u64 from, u64 to, usize first_event,
                                          bool reliable) noexcept;
    [[nodiscard]] Status queue_command(u8 slot, u64 tick, Span<const u8> command) noexcept;
    void advance_through(u8 slot, u64 through) noexcept;
    void close_ready_ticks() noexcept;
    [[nodiscard]] bool tick_closable(u64 tick) noexcept;
    void drop_slot(u8 slot, u64 tick) noexcept;
    [[nodiscard]] Status close_tick(u64 tick) noexcept;
    [[nodiscard]] Status log_tick(u64 tick) noexcept;
    void schedule_event(MatchEventKind kind, u8 slot, u32 value, u64 tick) noexcept;
    void send_frames() noexcept;
    void adapt_delay() noexcept;
    [[nodiscard]] u32 needed_delay() const noexcept;
    /// How far past the frontier a peer may declare its turn complete.
    [[nodiscard]] u64 horizon() const noexcept;
    [[nodiscard]] HashRound* round_for(u64 tick) noexcept;
    void record_hash(u8 slot, u64 tick, u64 hash) noexcept;
    void judge_round(HashRound& round) noexcept;
    void begin_probe(const HashRound& round, u8 diverged, u8 against) noexcept;
    void push_step(const ProbePath& path, u64 local_hash, u64 remote_hash) noexcept;
    void finish_probe(bool narrowed) noexcept;
    void send_probe() noexcept;
    void apply_closing_event(const MatchEvent& event) noexcept;
    [[nodiscard]] bool blocks(u8 slot, u64 tick) const noexcept;
    [[nodiscard]] Remote* remote_for(PeerId peer) noexcept;
    [[nodiscard]] Remote* remote_of_slot(u8 slot) noexcept;

    Allocator& allocator_;
    Transport& transport_;
    MatchConfig config_;
    MatchRole role_ = MatchRole::Offline;
    MatchPhase phase_ = MatchPhase::Idle;
    MatchEnd end_ = MatchEnd::None;
    MatchSettings settings_;
    MatchSlot slots_[kMaxMatchSlots];
    u64 tokens_[kMaxMatchSlots] = {};
    u8 local_slot_ = kNoSlot;
    u64 token_ = 0;
    u64 rejoin_request_ = 0;
    PeerId host_peer_;
    u64 now_us_ = 0;

    // The frame log every peer holds.
    Array<MatchCommand> log_;
    Array<MatchEvent> events_;
    u64 closed_end_ = 0;
    /// The events applied so far, by index into `events_`.
    usize events_applied_ = 0;
    u8 paused_by_ = kNoSlot;
    bool paused_ = false;
    u64 pause_at_ = 0;

    // This side's turn: commands not yet given a tick, and a client's issued but not yet closed.
    Array<MatchCommand> outbox_;
    Array<MatchCommand> outstanding_;
    u64 sim_next_ = 0;
    u64 through_ = 0;
    bool issued_any_ = false;
    /// This side issues turns: false between its own `Drop` and `Rejoin` as the frames announce
    /// them, whatever the re-simulation of old events says about its slot.
    bool local_active_ = true;
    Array<MatchCommand> staged_;
    Array<MatchEvent> staged_events_;
    u64 last_turn_us_ = 0;
    struct Submitted {
        u64 tick = 0;
        u64 at_tick = 0;
    };
    Array<Submitted> in_flight_;
    u64 latency_sum_ = 0;
    u64 latency_count_ = 0;
    u64 latency_worst_ = 0;

    // The record of frames and the delay schedule.
    replay::RecordLog record_;
    replay::LockstepSession* frames_ = nullptr;

    // Host.
    Array<Remote*> remotes_;
    Array<MatchCommand> pending_;
    u64 slot_through_[kMaxMatchSlots] = {};
    u64 blocked_since_us_[kMaxMatchSlots] = {};
    u64 rejoin_at_[kMaxMatchSlots] = {};
    /// The host's own view of each slot at the frontier, which the closing decision reads: the
    /// slots' presentation flags follow the simulation instead (`MatchSlot::dropped`).
    enum class Seat : u8 { Absent = 0, Active, AiPlayed, Out };
    Seat seats_[kMaxMatchSlots] = {};
    bool pausing_ = false;
    u32 next_probe_id_ = 1;
    u64 last_adapt_us_ = 0;
    u32 lower_votes_ = 0;
    u32 delay_ = 0;
    Array<HashRound> rounds_;
    Probe* probe_ = nullptr;

    // Every peer's retained trees, a ring.
    Array<Retained*> trees_;
    u32 next_tree_ = 0;

    /// Traffic of links already closed, and a client's as of its last update.
    u64 retired_in_ = 0;
    u64 retired_out_ = 0;
    void note_traffic() noexcept;

    DesyncReport desync_;
    MatchCounters counters_;
    Array<u8> scratch_;
};

}  // namespace cy::net
