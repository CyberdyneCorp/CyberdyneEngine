# Tasks

## 1. Measurement

- [x] 1.1 `integration.input_scale` times twelve rounds of thirty-two ticks and holds the fastest round's median to the unchanged 333 us budget; allocations are counted over every round.
- [x] 1.2 The printed figure names the round count and the slowest round's median.
- [x] 1.3 `src/servers/input/README.md` describes the measurement.
- [x] 1.4 The 333 us budget is asserted only where `CY_DEVELOPMENT` is undefined (`profile`, `release`); `debug` and `dev` still hold the allocation counts and print the figure with whether it was asserted.

## 2. Record

- [x] 2.1 Mutation proofs in `evidence/falsification-profile.txt`, made by `evidence/mutate.py`: an allocation per tick and two ticks held past the budget turn the `profile` case red in every run. `evidence/falsification-dev.txt` (`--profile dev`) shows the allocation still turns `dev` red while a tick held past the budget leaves it green.
- [x] 2.2 Repeat runs in `evidence/repeat-runs.txt`: main's case and this change's case alternated on one host, idle, loaded and pinned to a shared core.
