# Online play for the RTS: a lockstep match over the secure transport

## Why

Issue #82's core (#157) gave the engine an encrypted, authenticated UDP transport, replication from
an ECS world and a dedicated server — the snapshot-authoritative half of multiplayer. The RTS
(`samples/13-rts-api`) already plays a fixed-point lockstep battle whose digest agrees on four CI
legs (#115), and a person can play it in a window (#150), but only against the machine's own
opponent. A lockstep game sends orders, not state, and nothing in the tree carried a lockstep
session's orders between machines: `replay::LockstepSession` has frames, input delay, late-policy
decisions and hash exchange, and no transport drives it. The owner asked for online multiplayer
(option 3); this change is the RTS's half of it.

## What changes

- **`cy::net::LockstepMatch`** (`src/networking`): a lobby (host, join, slots of a team each,
  names, ready, start with the settings, seed and content every peer checks); a RELAY topology —
  every peer sends its turn to the host, the host closes each tick once every participant declared
  it and broadcasts it, so one authority orders every command and decides every drop, return,
  pause and delay change, each an event at a tick; turns and frames sent unreliably and
  redundantly, each carrying everything the other side has not acknowledged; a turn delay kept at
  what the slowest round trip needs, scheduled through `replay::LockstepSession`; a participant
  blocking the frontier dropped after `drop_after_ms` (idle, or played by the host's AI); a dropped
  player's return with its token, the whole frame log re-simulated; a pause every peer meets at one
  tick; periodic state hashes judged by majority and a DESCENT over the wire that narrows a
  divergence to an entity and field, with both values; a host filter that refuses a command for
  another slot's units; the match's command log.
- **`RecordedStateTree`, `probe_children`, `probe_compare`** (`lockstep_tree.h`): a hierarchical hash
  that keeps its leaves' values, and the descent `localise()` does, split between two machines.
- **`replay::LockstepSession::expel()`**: one participant's missed deadline decided and recorded
  alone, for a relay that waits on the participant blocking the next tick and no other.
- **`cy::game_backend::OnlineLockstep`** (`src/game_backend/net_lockstep`, behind `CY_NETWORKING`):
  the RTS's `LockstepSession` driven by the match — orders encoded and submitted, closed ticks
  recorded before each tick, the state described as a tree (`LockstepSession::describe_state`) and
  published, units dealt to slots — and the backend of ABI 1.19. `LockstepAdapter::set_order_sink`
  sends `lockstep_order` to it. `LockstepSession::inject_fault` takes health from one unit on one
  peer: the divergence the tests and the demonstration narrow.
- **ABI 1.19**: `net_match_status`, `net_match_slot`, `net_match_set_ready`, `net_match_start`,
  `net_match_pause`, `net_match_desync`, `net_match_unit_owner`, `net_match_leave`, with
  `CyNetMatchStatus`, `CyNetMatchSlot`, `CyNetDesyncReport` and four enums; the Swift overlay and
  the Rust SDK regenerated; CyberdyneKit's `NetMatch`.
- **The RTS online**: `--play --host` / `--join <address>` (`host/online.*`), the lobby, the
  player's SIDE (red for a joiner; a half of a side in a 2v2), the map drawn under the side's fog,
  the order acknowledged on the ground at once, the match's pause, banners for a pause, a drop and
  a desync; `--record` writes the online match's log, which `--replay` reproduces;
  `just capture-rts-online` films two windows playing one match.
- **Tests and numbers**: `integration.networking_lockstep` (a toy simulation: lobby, refusals,
  2 and 4 peers at 150 ms with loss, the descent against `localise()`, drops, rejoin, AI seats,
  pause, delay changes, malformed input), `integration`/`determinism.game_backend_net_lockstep`
  (the RTS's battle: 1v1 and 2v2 at 150 ms with loss equal to the offline digest, a divergence
  narrowed to `combat.health`, a drop bound, the replay), `integration.rts_api_online` (two
  processes over the loopback), `cy_net_lockstep_bench` (bandwidth per peer and turn latency).

## What this is not

- **No host migration.** The host is the match's authority; when it leaves, its clients run the
  ticks it closed and the match ends `HostLost`.
- **No resynchronisation online.** A divergence is detected, narrowed and reported; the policy is
  to continue or to end the match. The RTS has no state snapshot to send, and re-simulating the
  log on the diverged machine reproduces a deterministic divergence rather than curing it.
- **Not cross-platform.** The RTS session is integer arithmetic and its digest agrees across the
  four CI legs, but `networking-and-replication` declines cross-platform lockstep, so a match
  refuses a peer of another platform, architecture or build at join time.
- **No NAT traversal, matchmaking or lobby browser.** A joiner is given the host's address and key.
