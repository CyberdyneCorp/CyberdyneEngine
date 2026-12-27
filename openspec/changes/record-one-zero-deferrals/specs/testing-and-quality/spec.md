# testing-and-quality

## ADDED Requirements

### Requirement: Perceptual image comparison
Golden-image comparison SHALL use a perceptual difference metric, one that weighs a difference by how
visible it is, with a per-test tolerance in that metric's own units.

#### Scenario: A difference nobody can see
- **WHEN** two images differ by more than a channel's rounding in places where the difference is not
  visible
- **THEN** the comparison SHALL pass, and SHALL report the difference it measured

#### Scenario: A small difference that is visible
- **WHEN** an edge moves by a pixel, or a flat area gains banding
- **THEN** the comparison SHALL fail, although no channel differs by much

### Requirement: Scheduled benchmark runs
Benchmarks SHALL run nightly on stable hardware and record results over time, so that a regression is
placed between two commits rather than only noticed.

#### Scenario: A regression between two nights
- **WHEN** ECS iteration throughput drops more than the threshold between two scheduled runs
- **THEN** the later run SHALL fail with the commit range and a history chart

## MODIFIED Requirements

### Requirement: Golden-image rendering tests
Rendering correctness SHALL be verified by rendering fixed scenes with a fixed camera and
deterministic settings, and comparing against committed reference images within a stated tolerance.
What the tolerance measures is a difference per channel; `Perceptual image comparison` replaces it.

Scenes using temporally converging illumination SHALL be captured in **converged mode** (see
`rendering-global-illumination`), so a temporally accumulated result is reproducible rather than
dependent on the number of frames rendered. A test SHALL fail if convergence is not reached within
its frame cap, rather than capturing a partially converged image.

Tests SHALL run against every enabled RHI backend, and SHALL record which backend produced a
failure. **The reference set SHALL be shared across backends rather than committed per backend**: a
per-backend reference makes each backend its own truth, and no divergence could then be detected.

Every result SHALL record **which device produced it** — hardware, virtualised, or a software adapter
— because a comparison against a reference photographed on hardware means something different in each
case.

Where no available machine can present a device for an enabled backend, the suite's result for that
backend SHALL be reported as **not evaluated**, with the reason, and SHALL NOT be reported as a pass.
A rendering claim resting on a machine that cannot render is the failure mode this rule exists to
prevent.

The suite SHALL additionally support **reference comparison** against the offline path tracer for
a set of illumination scenes, reporting error rather than asserting pixel equality, so a
regression in the real-time approximation is measurable.

Reference images SHALL be regenerated only through a deliberate, reviewed step, and the diff SHALL
be inspectable in review.

#### Scenario: Unintended visual change
- **WHEN** a change alters shading in an unrelated area
- **THEN** the affected golden tests SHALL fail with a visual diff attached to the CI result

#### Scenario: Intended visual change
- **WHEN** a change deliberately improves output
- **THEN** references SHALL be regenerated in the same pull request, with the before-and-after
  images reviewed

#### Scenario: Backend divergence
- **WHEN** Vulkan and Metal produce results differing beyond tolerance
- **THEN** the test SHALL fail identifying both, since backend parity is a requirement

#### Scenario: Unconverged capture fails rather than flakes
- **WHEN** a GI scene does not converge within its frame cap
- **THEN** the test SHALL fail with that reason, rather than capturing an unstable image and
  failing intermittently

#### Scenario: Approximation error is tracked
- **WHEN** the real-time illumination result is compared against the path-traced reference
- **THEN** the error SHALL be reported and regressions in it SHALL be visible in review

#### Scenario: A backend with no device is not a pass
- **WHEN** an enabled backend has no machine able to present a device
- **THEN** its golden results SHALL be reported as not evaluated with the reason, and the milestone
  record SHALL carry that rather than a green result

#### Scenario: The device is named in the result
- **WHEN** a golden comparison completes
- **THEN** the result SHALL name the backend and the device class that produced it

### Requirement: Performance benchmarks
The engine SHALL maintain benchmarks covering: ECS iteration and structural change throughput,
job system scheduling overhead, culling throughput, draw submission and render graph compilation,
physics step time at defined body counts, asset load and cook time, Swift call overhead across
the ABI, and **gameplay framework overhead** against the targets it declares.

The suite SHALL include **acceptance scenarios** exercising the architecture rather than a
favourable case:

| Scenario | Exercises |
|---|---|
| **Strategy stress** | 8 participants, 4 teams, 100 000 units with 20 000 moving, 5 000 agent groups, 1 000 structures, hundreds of commands per frame, world streaming, network authority, and replay recording |
| **Control handover** | 4-player networked co-operative play: a player enters and exits a vehicle, an AI takes it, a second player operates the turret, prediction and control transfer, a spectator observes, and a replay reconstructs it |
| **Headless server** | A dedicated server with no renderer, GPU, audio, or interface, running 100 000 entities with AI, commands, and physics at a fixed simulation rate |

The strategy scenario SHALL be treated as the primary architectural test, since a single-character
scenario does not distinguish a data-oriented gameplay framework from an object-oriented one.

A benchmark run SHALL fail when a metric regresses beyond a per-benchmark threshold. Running them on a
schedule and keeping their history is `Scheduled benchmark runs`.

Each benchmark SHALL declare what it measures and what a regression would mean, so a failure is
actionable rather than mysterious.

#### Scenario: Regression detected
- **WHEN** ECS iteration throughput drops more than the threshold
- **THEN** the run SHALL fail naming the benchmark, the metric and the threshold it passed

#### Scenario: Intentional trade-off
- **WHEN** a change trades throughput for a correctness fix
- **THEN** the threshold SHALL be updated in the same change with a recorded justification

#### Scenario: The architecture is tested, not a demo
- **WHEN** gameplay framework performance is assessed
- **THEN** the strategy stress scenario SHALL be the reference, and framework overhead SHALL be
  reported as a fraction of simulation time

#### Scenario: Headless is verified continuously
- **WHEN** the headless scenario runs
- **THEN** it SHALL execute with no rendering, audio, or interface code linked, and a dependency on
  any of them SHALL fail the build
