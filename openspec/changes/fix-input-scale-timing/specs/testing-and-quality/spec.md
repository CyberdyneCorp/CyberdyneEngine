# testing-and-quality Spec Delta

## ADDED Requirements

### Requirement: An absolute timing budget is held by the fastest of short rounds
A test that holds a figure measured on the wall clock or the CPU clock to an absolute budget SHALL
measure it over several short rounds and SHALL hold the fastest round's figure to the budget. One
figure over one stretch of the run SHALL NOT be the measurement, because a shared host that runs slow
for the stretch is then indistinguishable from slower code. The budget SHALL NOT be raised to absorb
host noise.

#### Scenario: A shared host slows down mid-run
- **WHEN** a timed case runs on a hosted runner that is slow for part of the run
- **THEN** the rounds outside the slow part SHALL decide the figure, and the case SHALL pass when the
  code is as fast as before

#### Scenario: The code gets slower
- **WHEN** a change makes every timed operation cost more than the budget
- **THEN** every round SHALL exceed it and the case SHALL fail

### Requirement: An absolute timing budget is asserted in the build it is claimed for
A test that holds a figure to an absolute timing budget SHALL state which build the budget is
claimed for, and SHALL assert it only in that build. A budget that is a claim about a shipped game
SHALL be asserted in the shipping-optimised profiles, `profile` and `release`, where `CY_DEVELOPMENT`
and its assertions are compiled out. In every other build the test SHALL still run, SHALL still
assert every structural claim beside the figure (allocation counts, evaluation counts), and SHALL
print the figure and whether it was asserted. The budget SHALL NOT be raised so that it also holds
in a build it was not claimed for.

#### Scenario: The development profile is slower than the claim
- **WHEN** `integration.input_scale` runs in `dev`, whose assertions put a full-tilt tick at about
  335 us on the hosted Windows runner against the 333 us budget
- **THEN** the case SHALL print the figure and that the budget was reported only, SHALL still fail
  on any allocation, and SHALL NOT fail on the figure

#### Scenario: The shipping-optimised build gets slower
- **WHEN** a change makes a full-tilt tick exceed 333 us in `profile` or `release`
- **THEN** `integration.input_scale` SHALL fail there
