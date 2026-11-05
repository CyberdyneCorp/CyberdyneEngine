# Online play: prediction, interpolation, lag compensation and the Swift API

## Why

Issue #82's core merged with a secure transport, replication from the world and the hosts — and a
client that shows the server's state as it arrives. An action game cannot be played that way: the
local player answers a round trip late, everyone else stutters with the snapshots, and a shot that
hit on the shooter's screen misses on the server. `prediction.h`'s policy pieces — the ledger, the
smoother, the proxy history — were each tested alone and never joined. And a Swift game had no way
to host, join or play. The owner chose online multiplayer as the program's track; this change is
its second half, made playable in `samples/15-first-person`.

## What changes

- **`net::ClientPredictor`**: every input applied at once and kept with the state it produced,
  keyed by sequence; the server's state for an acknowledged sequence compared, and on a difference
  restored and every later input replayed through the same step; a teleport forced through.
- **`net::ServerClock`, `net::SnapshotInterpolator`, `net::CommandClock`**: the server's tick as
  heard here, slewed so it never jumps; remote entities drawn a configurable delay behind it,
  blended between the two frames either side, extrapolated a bounded time, snapped across a
  teleport; inputs labelled to arrive before their tick.
- **Lag compensation over capsules**: `CollisionProxy::half_height`, `blend_proxy()` in integers,
  `ProxyHistory::rewind_between()` to a client's exact view, `raycast_proxies()`.
- **Sequenced, redundant inputs**: `ClientHost::submit_input` on an unreliable inputs channel, sent
  again until acknowledged; `ServerHost` drops repeats, counts the missed, and keeps the stream
  ordered apart from the reliable commands. Server-to-client **events**, `ServerHost::poll`/`flush`
  for a host whose own loop ticks, a snapshot hook on `ClientHost`, adoption of the local avatar in
  `ReplicaWorld`, components bound by name (`DynamicComponent`).
- **`cy::netplay::NetplaySession`** (`src/game_backend/netplay/`): a listen server or a client in
  which every player is a character controller moved by one step on both ends; the host's rules
  read applied inputs and shoot lag compensated; the client predicts, reconciles, blends its
  corrections, interpolates everyone else and tests its own shots at its own view.
- **ABI 1.19** (`net_*`) and **CyberdyneKit's `Network`**: launch request, replication declaration,
  host, join, leave, status, players, submit, applied input, hitscan, events, control.
- **`samples/15-first-person` online**: `--host` and `--join`, windowed (`--play`) or headless; a
  deathmatch of two to eight in Swift (`game/Online.swift`); `integration.first_person_online`;
  `just capture-play-online`.
- **Fix**: `ProxyHistory::record()` addressed a slot by the current tick's proxy count, so a tick
  with more proxies than the ones before it overwrote their records.

## What this is not

- Not prediction of other players or of physics props; not player-against-player collision.
- Not hit boxes finer than a capsule, not projectiles, not matchmaking or NAT traversal.
- Not declarative RPCs generated from Swift declarations: events carry a type and eight numbers.
