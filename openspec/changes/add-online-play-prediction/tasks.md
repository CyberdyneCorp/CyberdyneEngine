# Tasks — online play

## 1. Networking

- [x] 1.1 `ClientPredictor`: predict, reconcile (matched, correct, forced, resynchronise), reset
- [x] 1.2 `ServerClock`, `SnapshotInterpolator` (angles, snap channels, bounded extrapolation), `CommandClock`
- [x] 1.3 Capsule proxies, `blend_proxy`, `rewind_between`, `raycast_proxies`; the proxy-ring stride fix with its regression case
- [x] 1.4 Sequenced redundant inputs; per-stream ordering; events; `poll`/`flush`; the snapshot hook
- [x] 1.5 `DynamicComponent`, binding by name, adoption of the local avatar

## 2. The session

- [x] 2.1 `NetplaySession`: host, join, players, the shared character step, the per-player queue
- [x] 2.2 Reconciliation of the local character, blended corrections, interpolation of the others
- [x] 2.3 Lag-compensated hitscan, its allowance, the origin check; events; control
- [x] 2.4 Suites under the simulated network at 100 and 200 ms; eight players measured

## 3. ABI 1.19 and Swift

- [x] 3.1 `net_*` entries, thunks, `NetplayAdapter`; the baseline, the Swift overlay and the Rust SDK regenerated
- [x] 3.2 CyberdyneKit `Network` and `NetworkTests`; the ABI end to end through the table

## 4. The sample

- [x] 4.1 `--host` / `--join`, windowed and headless; the deathmatch in Swift; the HUD
- [x] 4.2 `integration.first_person_online`; `just capture-play-online`; stills and the film
- [x] 4.3 Guides, READMEs, requirements coverage, mutations in evidence/falsification.txt
