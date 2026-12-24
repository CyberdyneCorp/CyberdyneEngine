# foliage — delta

## ADDED Requirements

### Requirement: Device grass is the processor's grass
The device's expansion of a grass patch SHALL produce the blades the processor's expansion produces
for the same patch, budget, view and interaction field, within a stated tolerance.

Blades thinned by distance SHALL shrink before they are removed.

Every blade the depth prepass draws SHALL be shaded by the opaque pass: the two SHALL compute the same
position for it.

#### Scenario: Blade for blade
- **WHEN** a field is expanded by the compute pass and by the processor for one view
- **THEN** every blade of one SHALL be a blade of the other

#### Scenario: Walking through a meadow
- **WHEN** the camera moves through tall grass
- **THEN** no pixel a blade covers SHALL keep the frame's clear colour

#### Scenario: The ceiling holds
- **WHEN** a view asks for more blades than the budget's ceiling
- **THEN** the farthest patches SHALL be dropped, no more than the ceiling SHALL be drawn, and the
  report SHALL count the patches dropped

### Requirement: Grass grows where the ground allows it
Grass laid from painted layers SHALL grow only where a layer that carries it is painted, and SHALL
NOT grow over holes, below the water level or past the greatest slope. The cells refused SHALL be
counted by reason.

#### Scenario: A road through a meadow
- **WHEN** a road is painted across grass
- **THEN** no blade SHALL stand on the road

### Requirement: Grass reports the path it takes
A renderer of grass SHALL offer quality tiers and an off switch. On a device that cannot expand
grass it SHALL draw none, SHALL NOT fail the frame, and SHALL report why.

#### Scenario: A device without compute shaders
- **WHEN** grass is asked for on a device with no compute shaders
- **THEN** the tier SHALL be off, with the reason, and the rest of the frame SHALL be drawn

## MODIFIED Requirements

### Requirement: Wind response
Foliage SHALL deform in response to the **wind field** (see `environment-fields`), with response
detail scaled by distance and importance.

Near foliage SHALL support **hierarchical response** — trunk, branch, twig, and leaf motion at
different amplitudes and frequencies — and distant foliage SHALL receive a simple sway.

Wind response SHALL be evaluated on the GPU as part of geometry processing, and SHALL NOT require
per-instance CPU work.

Wind response SHALL be consistent with other consumers of the wind field, so trees, particles, and
water agree.

The wind's speed and direction SHALL set how far a plant bends and which way, and SHALL NOT change how
fast it sways, so that a wind that varies leaves the sway's phase continuous however long the world
has run. Motion vectors SHALL use the previous frame's wind and time.

#### Scenario: A gusting wind after ten minutes
- **WHEN** the wind's speed has been varying for ten minutes
- **THEN** a plant SHALL sway at the rate it swayed at in the first seconds

#### Scenario: A gust crosses a forest
- **WHEN** a gust moves across a treeline
- **THEN** the response SHALL travel with it, because all instances sample the same field

#### Scenario: Distant foliage costs less
- **WHEN** foliage is far away
- **THEN** it SHALL receive simplified wind response rather than full hierarchical deformation
