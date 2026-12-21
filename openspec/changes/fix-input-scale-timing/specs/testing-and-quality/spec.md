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
