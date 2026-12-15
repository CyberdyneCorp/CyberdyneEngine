# Design — M12, The Game

## The defect register

Every defect the slice finds is repaired in a change carrying a **regression test** that fails
without the repair. This table is the register the gate reads: a defect row with no named test is
the state `m12:defects-carry-their-regression-test` refuses.

**A defect found in a row recorded Complete is a finding about the ladder**, not only about the
code — the `Tier when found` column is there so that stays visible rather than being absorbed into
a fix.

| ID | Defect | Row | Tier when found | regression test |
|---|---|---|---|---|
| — | *(the register starts empty and the criterion fails until the slice has found something — a slice that found nothing did not exercise anything)* | — | — | — |

## Why the register is a table and not prose

The gate counts rows and counts tests, and requires the two to be equal. A paragraph saying "we
fixed several issues" is the shape this ladder has refused eleven times: a claim no machine can
check. The register is deliberately mechanical.

## Reuse the playable Swift skirmish before adding a new one

The repository already has a playable Swift skirmish in
[`samples/13-rts-api`](../../../samples/13-rts-api/README.md). It has command-log replay,
a two-process loopback match, side-specific fog, and victory/defeat logic. These are useful
starting points, not acceptance evidence for the M12 workload. Reuse its Swift behaviours,
input fixtures and online harness; do not build a second lobby, command log or camera for M12.
The proposed `samples/12-rts` artefact must remain independently identifiable and runnable,
even where it shares code with the existing sample.

| Existing evidence | What it does not establish |
|---|---|
| `integration.rts_api_play` runs scripted SDL input headless and checks replay determinism | Both terminal outcomes for the M12 map, or a match that exercises the economy |
| `integration.rts_api_online` runs a host and joiner as separate processes, compares digests and replays the joiner's command log | Determinism for the same M12 scenario at the target unit count, or a live match across two architectures |
| `smoke.rts_api_play` exercises a complete skirmish on a graphics device and measures frame time | The budget with 200 moving units; a skipped device test is not evidence |
| Navigation and physics sweeps exercise a 20,000-agent flow-field workload and the fixed-step Physics stage separately | Both behaviours together, under the M12 game workload |

## What the slice is scoped to exercise

A capability is not accepted here merely because a component test passed or an existing demo
looks similar. The slice must exercise these behaviours together on one map:

| Clause | Row it drives | Evidence the M12 slice still owes |
|---|---|---|
| 200 units ordered across one map | `navigation` | Verify the units consume a shared flow field in the running game; do not substitute 200 independent path queries |
| Units drawn at unit count | Culling and virtual geometry | Record draw counts, frame cost, preset, hardware and build alongside the 200-unit scene; compare the frame result to the 16.7 ms budget |
| Fog of war, economy and victory rule | `gameplay-framework` | Exercise earned and spent resources, observe distinct visibility for each side, and reach both win and loss from a new game using scripted inputs |
| Two clients, one seed | `simulation-and-determinism` | Compare canonical tick digests for two processes playing the same M12 scenario; preserve the command log, test a changed command separately, and record the architectures actually run |
| Physics under load | `physics` | Prove the fixed-step path stays deterministic under the game workload rather than citing the isolated Physics-stage test |

Start with the headless scenario and its resource/terminal-state assertions, then reuse the
loopback harness for the same scenario. Add the device frame budget after the gameplay workload
is stable. Do not tick an M12 gate from this inventory; M11.e is the entry gate and the new
tests and measured artefacts are the exit evidence.
