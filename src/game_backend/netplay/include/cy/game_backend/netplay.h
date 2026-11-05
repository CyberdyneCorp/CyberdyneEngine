// SPDX-License-Identifier: MIT
#pragma once
// cy/game_backend/netplay.h — online play for an action game: a listen server or a client over
// CyberNet's secure transport, with every player a character controller. Issue #82.
//
// ================================================================================================
// WHAT A SESSION DOES ON EACH END
// ================================================================================================
//
//   THE SERVER (a listen server: one of the players hosts)
//     every fixed tick: the inputs due at it are applied, each one fixed step of its player's
//       character — the host's own input as well, through the same door
//     the capsules are recorded (lag compensation's history) and every player's avatar component
//       written; every `snapshot_interval_ticks` a snapshot goes to each client
//     a shot is tested against the capsules AS THE SHOOTER SAW THEM: rewound to the two snapshots
//       its screen was blending between, by the same weight
//
//   A CLIENT
//     its own input is applied to its own character at once (prediction), kept, and sent labelled
//       with the server tick it should arrive for (`CommandClock`)
//     each snapshot names the last input the server applied for it and the state that produced;
//       the client compares, and on a difference restores that state and replays every later input
//       through the same step (`ClientPredictor`)
//     everyone else is drawn `interpolation_delay_ticks` behind the server, blended between the two
//       snapshots either side (`SnapshotInterpolator`), and a shot is tested against exactly that
//
// The character step is ONE function on both ends — `apply_input()`: the stance (a capsule rebuilt
// shorter or taller, taller only where it fits), then the controller's move. So a prediction that
// replays the inputs the server applied, from the state the server reported, arrives where the
// server did, to the bit, unless something the client could not know about intervened.
//
// ================================================================================================
// WHAT IS THE GAME'S
// ================================================================================================
//
// Whether a hit hurts, what a kill scores, where a dead player respawns: the game decides, on the
// server, and replicates the result in its own components (`declare_replicated`) or tells everyone
// with an event (`send_event`). The session moves capsules, tests rays, carries state and events.

#include <cy/abi/cy_abi.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/character_backend.h>
#include <cy/networking/crypto.h>
#include <cy/networking/datagram_socket.h>
#include <cy/networking/interpolation.h>
#include <cy/networking/predictor.h>
#include <cy/networking/secure_transport.h>
#include <cy/networking/session.h>
#include <cy/networking/world_replication.h>
#include <cy/servers/physics/server.h>

#include <memory>

namespace cy::netplay {

/// The most players one session holds, the listen server's own included.
inline constexpr u32 kMaxPlayers = 8;
/// The networked prefab every avatar spawns as.
inline constexpr u32 kAvatarPrefab = 0x4156'4154U;  // "AVAT"
/// The command types a client sends: its input for one fixed step, and a game event.
inline constexpr u32 kInputCommand = 0x4E49'4E50U;  // "NINP"
inline constexpr u32 kEventCommand = 0x4E45'564EU;  // "NEVN"
/// Floats an event carries.
inline constexpr u32 kEventValues = 8;
/// The avatar component's registered name.
inline constexpr const char* kAvatarComponent = "cy.netplay.Avatar";

/// Every player's capsule.
struct AvatarShape {
    f32 radius = 0.3F;
    /// Standing height, total; a crouch asks for less through `NetInput::height`.
    f32 height = 1.8F;
    /// The shortest capsule an input may ask for.
    f32 minimum_height = 0.8F;
    /// The eye, below the capsule's top. Where the server expects a shot to start.
    f32 eye_below_top = 0.15F;
    /// The layer the capsules are on and the layers they collide with.
    u32 layer = 3;
    u32 mask = 0x7;
    /// Whether a capsule pushes the dynamic bodies it walks into. Off: a crate one end's player
    /// pushed and another end's did not is a world two predictions disagree about.
    bool push_bodies = false;
};

/// How a session runs. Both ends must agree on the tick, the shape and the replicated components;
/// the compatibility scope at the join refuses a client that does not.
struct NetplayConfig {
    u32 tick_rate_hz = 60;
    u32 snapshot_interval_ticks = 2;
    u32 max_players = kMaxPlayers;
    /// Ticks behind the server a client draws everyone else. 6 at 60 Hz is 100 ms.
    f64 interpolation_delay_ticks = 6.0;
    /// How far back the server rewinds a shot, in ticks: a second at 60 Hz. A shot from a view
    /// older than this, or older than its shooter's round trip and the delay can explain, hits
    /// nobody.
    u32 rewind_window_ticks = 60;
    /// Snapshot bytes per client per snapshot. Generous on purpose: lag compensation needs the
    /// client's frame for a tick to be the server's state at it, so nothing may be deferred.
    u32 budget_bytes_per_snapshot = 16 * 1024;
    AvatarShape avatar{};
    /// Where players spawn, by player id round the list.
    Vec3 spawns[kMaxPlayers] = {};
    u32 spawn_count = 0;
    /// The compatibility scope's build identity.
    u64 build_id = 1;
    const char* platform = "host";
    const char* architecture = "host";
};

/// Which end a session is.
enum class NetRole : u8 {
    Offline = 0,
    Server,
    Client,
};

/// Where a session is.
enum class NetPhase : u8 {
    Offline = 0,
    /// A client's handshake.
    Connecting,
    /// Connected; the join is out.
    Joining,
    /// Playing: a server hosting, a client joined.
    Connected,
    Refused,
    Disconnected,
};

[[nodiscard]] const char* net_phase_name(NetPhase phase) noexcept;

/// Bits of `NetInput::buttons` the session itself reads. The rest are the game's.
namespace buttons {
inline constexpr u32 kFire = 0x1U;
}  // namespace buttons

/// One fixed step of one player's intent.
struct NetInput {
    /// Metres a second across the ground, world space.
    f32 velocity_x = 0.0F;
    f32 velocity_z = 0.0F;
    /// Above zero: jump this step at that speed.
    f32 jump_speed = 0.0F;
    /// The capsule height wanted (a crouch); zero keeps the current one.
    f32 height = 0.0F;
    /// Where a shot this step starts, and which way it goes (radians: yaw about +Y from -Z, pitch
    /// up). Angles rather than a vector so both ends rebuild the one direction from the same bits.
    Vec3 aim_origin{0.0F, 0.0F, 0.0F};
    f32 aim_yaw = 0.0F;
    f32 aim_pitch = 0.0F;
    u32 buttons = 0;

    // --- The session's, filled when the input is submitted ------------------------------------
    u32 sequence = 0;
    /// The server tick the input was issued for.
    u64 tick = 0;
    /// What the issuing player's screen was blending between when it was issued.
    u64 view_from = 0;
    u64 view_to = 0;
    u32 view_alpha_q16 = 0;
};

/// The direction an aim's angles name: `aim_yaw` about +Y from -Z, `aim_pitch` up.
[[nodiscard]] Vec3 aim_direction(f32 yaw, f32 pitch) noexcept;
/// The angles of a direction, as `NetInput` carries them.
void aim_angles(Vec3 direction, f32& yaw, f32& pitch) noexcept;

/// Encode an input as a command payload, and back. `decode_input` refuses a payload of the wrong
/// size or a non-finite number.
[[nodiscard]] u16 encode_input(const NetInput& input,
                               u8 (&out)[net::kMaxNetCommandPayload]) noexcept;
[[nodiscard]] bool decode_input(const net::NetCommand& command, NetInput& out) noexcept;
/// A view's weight as the wire carries it: in 1/16384ths, at most four. What a client tests its
/// own shot with, so its view and the server's are the same bits.
[[nodiscard]] u32 quantise_view_alpha(u32 alpha_q16) noexcept;

/// The avatar component: what every player's entity carries, written by the server each tick.
struct Avatar {
    u32 player = 0;
    /// `kAvatarActive`.
    u32 flags = 0;
    /// The capsule's centre.
    f32 position[3] = {0.0F, 0.0F, 0.0F};
    f32 yaw = 0.0F;
    f32 pitch = 0.0F;
    f32 height = 0.0F;
    /// Counts the server's teleports, so a client snaps rather than blends across one.
    u32 teleports = 0;
    // --- To the owner only: what its prediction is reconciled against --------------------------
    f32 velocity[3] = {0.0F, 0.0F, 0.0F};
    u32 ground = 0;
    /// The last input of the owner's the server applied.
    u32 sequence = 0;
};
inline constexpr u32 kAvatarActive = 0x1U;

/// A player as this end knows it.
struct NetPlayer {
    u32 id = 0;
    /// The entity its avatar is on, here. The local player's is the game's own entity.
    ecs::Entity entity;
    bool local = false;
    bool active = true;
    net::NetworkId net_id;
};

/// What a remote player looks like this frame: interpolated on a client, current on the server.
struct DrawnAvatar {
    u32 player = 0;
    Vec3 position{0.0F, 0.0F, 0.0F};
    f32 yaw = 0.0F;
    f32 pitch = 0.0F;
    f32 height = 0.0F;
    bool active = true;
};

/// An application event: an RPC-style message beside the replicated state.
struct NetEvent {
    /// Numbered from 1 in the order this end received them.
    u64 number = 0;
    u32 type = 0;
    /// The player who sent it; the server's events say the host.
    u32 from = 0;
    /// The player it is for, or zero for everyone.
    u32 to = 0;
    f32 values[kEventValues] = {};
    u64 tick = 0;
};

/// Decode an event as the server sends it. False for the wrong size or a non-finite value.
[[nodiscard]] bool decode_event(Span<const u8> bytes, NetEvent& out) noexcept;

/// What a lag-compensated ray met.
struct ShotResult {
    enum class Kind : u8 { Miss = 0, World, Player };
    Kind kind = Kind::Miss;
    u32 player = 0;
    ecs::Entity entity;
    /// The physics hit's entity bits for a world hit.
    u64 body_entity = 0;
    Vec3 point{0.0F, 0.0F, 0.0F};
    Vec3 normal{0.0F, 1.0F, 0.0F};
    f32 distance = 0.0F;
    /// The server refused to rewind as far as the shooter's view: the shot hit nobody.
    bool refused = false;
    /// The view the players were tested at.
    u64 view_from = 0;
    u64 view_to = 0;
    u32 view_alpha_q16 = 0;
};

/// A session's counters: the HUD's diagnostics and the tests' evidence.
struct NetStats {
    u64 tick = 0;
    u32 players = 0;
    /// The sequence of the newest input this end submitted for its own player.
    u64 newest_input = 0;
    u32 round_trip_ms = 0;
    u32 loss_per_mille = 0;
    u64 bytes_in = 0;
    u64 bytes_out = 0;
    u64 snapshots = 0;
    net::PredictorReport prediction{};
    /// Frames the interpolator held, and frames it had to carry past the newest.
    u32 interpolation_frames = 0;
    u64 extrapolated_frames = 0;
    u64 shots_tested = 0;
    u64 shots_refused = 0;
    u64 inputs_applied = 0;
    /// Inputs that arrived after the tick they were for and were applied late.
    u64 inputs_late = 0;
    /// The server: inputs no message carrying them arrived, every copy lost — a client predicted
    /// each, and the server never applied it.
    u64 inputs_missed = 0;
};

/// The world the session runs in: the game's entities, its physics and its characters.
struct NetplayWorld {
    ecs::World* world = nullptr;
    physics::PhysicsServer* physics = nullptr;
    physics::WorldHandle physics_world;
    game_backend::CharacterAdapter* characters = nullptr;
};

/// A listen server or a client — see the header comment.
class NetplaySession {
public:
    NetplaySession(Allocator& allocator, const NetplayWorld& world,
                   const NetplayConfig& config) noexcept;
    ~NetplaySession();

    NetplaySession(const NetplaySession&) = delete;
    NetplaySession& operator=(const NetplaySession&) = delete;

    /// Replicate `component`'s fields named by `replicate()` on it. Before `host` or `join`, and
    /// the same on both ends: the set's identity is in the compatibility scope. Borrowed.
    [[nodiscard]] Status declare_replicated(const net::DynamicComponent& component) noexcept;

    /// Host on `socket` as the server, with `secret` its static key; the local player's avatar is
    /// `local`, an entity of the game's. `entropy` is the operating system's in a game and seeded
    /// in a test.
    [[nodiscard]] Status host(net::DatagramSocket& socket, const net::crypto::Key& secret,
                              ecs::Entity local, net::crypto::EntropySource entropy,
                              u64 now_us) noexcept;
    /// Join the server at `address`, whose public key is `server_public`; the local player's
    /// avatar is `local`.
    [[nodiscard]] Status join(net::DatagramSocket& socket, const char* address,
                              const net::crypto::Key& server_public, ecs::Entity local,
                              net::crypto::EntropySource entropy, u64 now_us) noexcept;
    void leave() noexcept;

    /// Submit the local player's input for this fixed step: applied to its character now (the
    /// server's own, or the client's prediction) and, on a client, sent.
    [[nodiscard]] Status submit(const NetInput& input) noexcept;

    /// One fixed tick of the session, after the game's: a server applies what is due and sends,
    /// a client hears snapshots, reconciles and sends.
    [[nodiscard]] Status tick(u64 now_us) noexcept;
    /// One presented frame: a client places everyone else at the moment it draws.
    void frame(u64 now_us) noexcept;

    /// A ray along `player`'s last input's aim, `range` metres, against the capsules as that
    /// player saw them and the world through `filter`. The local player on a client; anyone on
    /// the server.
    [[nodiscard]] Expected<ShotResult, Error> hitscan(u32 player, f32 range,
                                                      const physics::QueryFilter& filter) noexcept;

    /// Send an event: from a client to the server, or from the server to `to` (zero: everyone,
    /// itself included).
    [[nodiscard]] Status send_event(u32 type, u32 to, const f32 (&values)[kEventValues]) noexcept;
    /// The events numbered `first` and after, appended to `out`.
    [[nodiscard]] Status events(u64 first, Array<NetEvent>& out) const noexcept;
    [[nodiscard]] u64 newest_event() const noexcept { return event_count_; }

    /// The server: move `player` to `feet` (a respawn), and set whether it is active — moves and
    /// can be hit. A teleport is a snap on every screen, never a blend.
    [[nodiscard]] Status control_player(u32 id, const Vec3* feet, bool active) noexcept;

    [[nodiscard]] NetRole role() const noexcept { return role_; }
    [[nodiscard]] NetPhase phase() const noexcept;
    [[nodiscard]] u32 local_player() const noexcept { return local_player_; }
    [[nodiscard]] Span<const NetPlayer> players() const noexcept { return players_.span(); }
    [[nodiscard]] const NetPlayer* player(u32 id) const noexcept;
    /// The input the server applied for `player` at its last tick, merged when two landed at once:
    /// the newest aim and view, every button any of them held. False when none was applied.
    [[nodiscard]] bool applied_input(u32 player, NetInput& out) const noexcept;
    /// Remote players as drawn this frame, appended to `out`.
    [[nodiscard]] Status drawn(Array<DrawnAvatar>& out) const noexcept;
    [[nodiscard]] NetStats stats() const noexcept;
    /// The server's state of every replicated entity, as `replicated_digest` folds it.
    [[nodiscard]] u64 digest() const noexcept;
    [[nodiscard]] const net::SchemaSet& schemas() const noexcept { return schemas_; }
    [[nodiscard]] const net::ServerInputLog* input_log() const noexcept;
    /// The refusal a refused client was given.
    [[nodiscard]] net::AdmissionRejection refusal() const noexcept;
    [[nodiscard]] ecs::ComponentTypeId avatar_component() const noexcept { return avatar_; }
    [[nodiscard]] const NetplayConfig& config() const noexcept { return config_; }
    /// The view a client's next input and its own hitscan carry.
    [[nodiscard]] const net::InterpolationView& view() const noexcept { return view_; }
    /// Where a client DRAWS its own player relative to where its character is: a correction the
    /// server made, blended away over a fifth of a second so it is not a snap. The character itself
    /// was corrected at once. Zero on the server, and after a teleport.
    [[nodiscard]] Vec3 local_correction() const noexcept;

private:
    /// The host's own player, as a peer the transport never hands out.
    static constexpr u32 kHostSlot = 0x00FF'FFFFU;
    /// Snapshots a client keeps capsules for: more than any view it draws reaches back.
    static constexpr u32 kClientHistory = 128;
    /// Events kept for the game to read.
    static constexpr u32 kEventsKept = 256;
    /// Metres a shot's claimed origin may sit from where the server has the shooter's eyes.
    static constexpr f32 kOriginTolerance = 1.5F;
    /// The margin a client's input labels lead by (`CommandClock`), and the slack a rewind's
    /// allowance adds for the estimates it is built from, in ticks.
    static constexpr f64 kInputMarginTicks = 2.0;
    static constexpr f64 kRewindSlackTicks = 6.0;

    [[nodiscard]] Status prepare(net::DatagramSocket& socket,
                                 const net::SecureConfig& secure) noexcept;
    [[nodiscard]] Status register_avatar() noexcept;
    [[nodiscard]] Status build_schemas() noexcept;
    [[nodiscard]] Vec3 plausible_origin(const NetPlayer& shooter, Vec3 claimed) const noexcept;
    [[nodiscard]] Status broadcast(const NetEvent& event) noexcept;
    [[nodiscard]] net::CompatibilityScope scope() const noexcept;

    // The server.
    static void on_peer(void* user, net::PeerId peer, bool joined) noexcept;
    static void on_simulate(void* user, ecs::World& world, u64 tick,
                            Span<const net::AppliedCommand> commands) noexcept;
    void admit(net::PeerId peer) noexcept;
    void release(net::PeerId peer) noexcept;
    [[nodiscard]] Status spawn_avatar(NetPlayer& player, net::PeerId owner) noexcept;
    void simulate(u64 tick, Span<const net::AppliedCommand> commands) noexcept;
    void apply_command(const net::AppliedCommand& command, u64 tick) noexcept;
    void apply_queued(NetPlayer& player) noexcept;
    void step_player(NetPlayer& player, NetInput input) noexcept;
    void publish_avatars() noexcept;
    void record_proxies(u64 tick) noexcept;
    [[nodiscard]] u32 rewind_allowance(u32 player) const noexcept;

    // The client.
    static void on_snapshot(void* user, u64 server_tick, u64 now_us) noexcept;
    static ecs::Entity on_adopt(void* user, const net::SpawnEvent& spawn) noexcept;
    void heard(u64 server_tick, u64 now_us) noexcept;
    void refresh_players() noexcept;
    void reconcile_local(const Avatar& avatar) noexcept;
    [[nodiscard]] Status ensure_local_character(const Avatar& avatar) noexcept;
    void take_events() noexcept;
    void push_event(const NetEvent& event) noexcept;

    // Both.
    [[nodiscard]] NetPlayer* find_player(u32 id) noexcept;
    [[nodiscard]] NetPlayer* find_peer(net::PeerId peer) noexcept;
    /// The avatar component of `entity`, to write: the world is borrowed, not this session's state.
    [[nodiscard]] Avatar* writable_avatar(ecs::Entity entity) const noexcept;
    [[nodiscard]] const Avatar* avatar_of(ecs::Entity entity) const noexcept;
    [[nodiscard]] Status apply_input(ecs::Entity entity, const NetInput& input) noexcept;
    [[nodiscard]] Status stance(ecs::Entity entity, f32 wanted) noexcept;
    [[nodiscard]] Status make_character(ecs::Entity entity, Vec3 centre, f32 height) const noexcept;
    [[nodiscard]] Vec3 spawn_for(u32 player) const noexcept;

    // The prediction model's four callbacks, over the local character.
    static void model_step(void* user, const void* input) noexcept;
    static void model_capture(void* user, void* state) noexcept;
    static void model_restore(void* user, const void* state) noexcept;
    static u64 model_error(void* user, const void* a, const void* b) noexcept;

    Allocator* allocator_;
    NetplayWorld world_;
    NetplayConfig config_;
    NetRole role_ = NetRole::Offline;
    net::SchemaSet schemas_;
    net::DynamicComponent avatar_type_;
    ecs::ComponentTypeId avatar_ = ecs::kInvalidComponent;
    bool schemas_built_ = false;

    std::unique_ptr<net::SecureTransport> transport_;
    std::unique_ptr<net::WorldReplicator> replicator_;
    std::unique_ptr<net::ServerHost> server_;
    std::unique_ptr<net::ReplicaWorld> replica_;
    std::unique_ptr<net::ClientHost> client_;

    Array<NetPlayer> players_;
    /// Per player id: the server's record of what it applied last tick.
    /// Inputs a player may have waiting; more than `kBacklog` and two are applied a tick.
    static constexpr u32 kInputQueue = 16;
    static constexpr u32 kBacklog = 2;
    struct Applied {
        net::PeerId peer;
        NetInput input;
        bool this_tick = false;
        u32 sequence = 0;
        u32 teleports = 0;
        /// Inputs due and not yet applied, oldest first: ONE A TICK, so a player whose inputs
        /// arrive bunched still moves one step a tick on everyone's screen.
        NetInput queue[kInputQueue];
        u32 queued = 0;
    };
    Applied applied_[kMaxPlayers + 1] = {};
    u32 local_player_ = 0;
    ecs::Entity local_entity_;
    net::PeerId host_peer_;

    // The client's machinery.
    std::unique_ptr<net::ClientPredictor> predictor_;
    net::ServerClock clock_;
    net::CommandClock commands_{static_cast<u32>(kInputMarginTicks)};
    std::unique_ptr<net::SnapshotInterpolator> interpolator_;
    net::InterpolationView view_{};
    u32 local_sequence_ = 0;
    u32 seen_teleports_ = 0;
    /// The visual correction: what was blended, and over how many of this end's own fixed ticks
    /// — a fifth of a second — counted by `local_ticks_`.
    static constexpr u32 kSmoothingTicks = 12;
    u64 local_ticks_ = 0;
    Vec3 correction_{0.0F, 0.0F, 0.0F};
    net::CorrectionSmoother smoother_;
    bool local_ready_ = false;
    NetInput last_submitted_{};
    bool submitted_ = false;

    // Lag compensation's history: every tick on the server, every snapshot on a client.
    std::unique_ptr<net::ProxyHistory> history_;
    /// A client's newest snapshot with capsules recorded.
    u64 history_newest_ = 0;
    u64 tick_ = 0;
    u64 now_us_ = 0;

    // Events.
    Array<NetEvent> events_;
    u64 event_count_ = 0;
    Array<u8> scratch_;
    Array<net::CollisionProxy> proxies_;
    Array<const net::DynamicComponent*> declared_;

    NetStats stats_{};
};

}  // namespace cy::netplay
