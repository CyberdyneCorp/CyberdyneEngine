# Proposal: integration.input_scale's frame budget is the fastest round's median, asserted where it is claimed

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

The fastest-round measurement then showed what was left: on the hosted Windows runner in the `dev`
profile (MSVC, assertions on) a full-tilt tick costs about 335 us in every one of the twelve rounds
(CI job 157347552415: fastest round 334.5 us, slowest 351.2 us). That is not noise, it is the cost
of the code in a build with assertions. The 333 us figure is a claim about a shipped game, and the
case asserted it in `dev`, which is not that build.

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
- The 333 us budget is asserted in `profile` and `release`, the builds without `CY_DEVELOPMENT`
  (cmake/profiles.cmake's existing switch for assertions), which CI's `profiles` job runs. `debug`
  and `dev` still run the case, still fail on any allocation, and print the figure with a line saying
  the budget was reported only. Before this change it was gated on `CY_UNOPTIMISED`, so `dev` was
  held to it.
- Making the tick itself cheaper, so that `dev` has margin too, is a separate engine change with its
  own proof that trigger behaviour is unchanged.

## Impact

- `testing-and-quality`: a timed figure held to an absolute budget is the fastest of short rounds,
  and is asserted only in the build the budget is claimed for.
- `input-and-actions`: Input performance gains a scenario that states the 333 us figure and the
  builds it is measured in.
- Tests only. No engine code changes.
