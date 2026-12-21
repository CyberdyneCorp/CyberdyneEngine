# Proposal: integration.input_scale's frame budget is the fastest round's median

## Why

`integration.input_scale`'s full-tilt case holds the median tick of eight players at full tilt to
2% of a 60 Hz frame, 333 us. It took one median over 300 consecutive ticks, and it failed on the
hosted Windows runner on two pull requests that changed nothing in input: 333.2 us on #212 (CI job
157100175790, worst tick 399.3 us) and 371.0 us on #210 (CI job 157132661338, worst 589.9 us). The
suite is already `RUN_SERIAL`, so no other suite shared the machine; the worst ticks sit close to
the median, so this was not a few preempted ticks either. The host itself ran slow for the stretch
of the run, and a median over one stretch cannot tell that from slower code.

The same case reproduces it locally on a loaded host: with another tree compiling on the same
machine, the case failed 5 times in 200 runs, with medians from 127 to 420 us. The same binary
measures about 100 us on the same machine idle.

## What Changes

- `measure()` times twelve rounds of thirty-two ticks, one median a round, and the figure the budget
  holds is the fastest round's median. Contention only makes a round slower, so a slow stretch must
  cover every round to reach the figure, while a regression slows every round and still fails. It
  is `integration.reflect_scaling`'s `best_of_paired()` approach (short chunks, the fastest kept)
  applied to one path. That helper times two paths against each other and lives in that test's
  file, so it is not reused here.
- The printed line adds the slowest round's median, so a noisy host shows in a failure's log.
- The allocation counters cover every timed tick, as before. The 333 us budget, the sanitizer
  allowance and the population are unchanged.

## Impact

- `testing-and-quality`: Test taxonomy. A timed figure held to an absolute budget is the fastest of
  short rounds.
- Tests only. No engine code changes.
