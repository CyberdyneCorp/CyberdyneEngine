# foliage — delta

## ADDED Requirements

### Requirement: Device grass is the processor's grass
The device's expansion of a grass patch SHALL produce the blades the processor's expansion produces
for the same patch, budget, view and interaction field, within a stated tolerance.

Blades thinned by distance SHALL shrink before they are removed.

#### Scenario: Blade for blade
- **WHEN** a field is expanded by the compute pass and by the processor for one view
- **THEN** every blade of one SHALL be a blade of the other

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
