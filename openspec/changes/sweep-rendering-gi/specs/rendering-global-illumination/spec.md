## MODIFIED Requirements

### Requirement: Convergence and capture
The system SHALL expose a **convergence metric** per region: how far the current illumination
state is from its converged value.

A **converged mode** SHALL be provided: the scheduler is forced to full update rates and frames are
advanced until the convergence metric falls below a threshold or a frame cap is reached, after
which the result is stable and reproducible.

Converged mode SHALL be used by golden-image tests, cinematic capture, and reference comparison,
so temporal convergence does not make rendering tests unreliable.

Convergence SHALL be queryable at runtime, so "this lighting change has not finished converging"
is a reportable state rather than a suspected one.

#### Scenario: Reproducible test capture
- **WHEN** a golden-image test renders a GI scene
- **THEN** converged mode SHALL be used, and repeated runs SHALL produce the same image

#### Scenario: Convergence is observable
- **WHEN** a light changes and the image is still settling
- **THEN** the convergence metric SHALL report the affected regions as unconverged

#### Scenario: Converged mode is not budgeted
- **WHEN** converged mode advances a frame whose probe-update budget is smaller than the probe queue
- **THEN** every queued probe SHALL be updated in that frame
