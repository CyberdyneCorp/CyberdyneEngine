# Tasks

## 1. Measurement

- [x] 1.1 `integration.input_scale` times twelve rounds of thirty-two ticks and holds the fastest round's median to the unchanged 333 us budget; allocations are counted over every round.
- [x] 1.2 The printed figure names the round count and the slowest round's median.
- [x] 1.3 `src/servers/input/README.md` describes the measurement.

## 2. Record

- [x] 2.1 Mutation proofs in `evidence/falsification.txt`, made by `evidence/mutate.py`: two slowdowns from the resolve path, an allocation per tick, and a tick held past the budget turn the case red in every run.
- [x] 2.2 Repeat runs in `evidence/repeat-runs.txt`: main's case and this change's case alternated on one host, idle, loaded and pinned to a shared core.
