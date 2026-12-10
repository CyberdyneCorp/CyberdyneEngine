# Tasks — online play for the RTS

## 1. The match

- [x] 1.1 `lockstep_tree.h`: `RecordedStateTree`, `probe_children`, `probe_compare`, the descent in `compare()`'s order
- [x] 1.2 `lockstep_match.h`: the lobby (slots, names, ready, start), the compatibility scope and content, refusals by name
- [x] 1.3 The relay: turns, closing ticks in (slot, arrival) order, frames, events at ticks
- [x] 1.4 Unreliable redundant turns and frames with acknowledgements
- [x] 1.5 The turn delay from the round trip; the issue tick never goes back; pacing and catch-up
- [x] 1.6 Drops of the blocking participant (`replay::LockstepSession::expel()`), idle or AI; rejoin with a token; a host that leaves
- [x] 1.7 The pause at one tick; hash rounds by majority; the descent over the wire; the report
- [x] 1.8 The host's command filter; malformed messages counted and dropped whole

## 2. The RTS session online

- [x] 2.1 `LockstepSession::describe_state`, `inject_fault`
- [x] 2.2 `OnlineLockstep`: orders on the wire, dealing units to slots, feed and after_tick, the ABI backend
- [x] 2.3 `LockstepAdapter::set_order_sink`

## 3. ABI 1.20 and Swift

- [x] 3.1 `net_match_*`, the structs and enums, the thunks; baseline, overlay and SDK regenerated
- [x] 3.2 CyberdyneKit's `NetMatch`

## 4. The sample

- [x] 4.1 `--host`, `--join`, `--key-file`, `--ready`, `--start`, `--drop-ai`, `--inject-desync`, `--ticks`, `--paced`
- [x] 4.2 The side, the lobby, the acknowledged order, the match's pause and banners, the side's fog
- [x] 4.3 `just capture-rts-online`

## 5. Evidence

- [x] 5.1 integration.networking_lockstep, integration and determinism game_backend_net_lockstep, integration.rts_api_online, unit.abi's 1.20 cases, the Swift overlay's NetMatchTests
- [x] 5.2 `cy_net_lockstep_bench`: bandwidth per peer and turn latency
- [x] 5.3 Mutations in evidence/falsification.txt, each red
