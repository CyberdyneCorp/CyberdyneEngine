# terrain Spec Delta

## ADDED Requirements

### Requirement: Neighbourhood modifiers agree across tiles
A modifier that reads its neighbours, such as erosion or a smooth brush, SHALL evaluate each pass
from the pass before it alone, and SHALL change nothing outside its declared bounds and reach. The
halo a tile is evaluated with SHALL be the sum of the passes of the neighbourhood modifiers that
reach it, bounded by a declared cap, so that adjacent tiles agree on their shared boundary.

#### Scenario: Stacked erosion leaves no seam
- **WHEN** two adjacent tiles are evaluated separately from a stack holding two erosion modifiers
- **THEN** every sample on their shared edge SHALL be identical

### Requirement: Imported heightmap modifiers
The modifier stack SHALL accept an imported height grid as a modifier that replaces the surface
beneath it. A grid SHALL be square and a whole number of engine tiles, and SHALL be refused
otherwise. A tile's derivation key SHALL include the grid's content.

#### Scenario: Samples land exactly
- **WHEN** a grid is evaluated over a region with as many samples as the grid
- **THEN** each region sample SHALL be the grid's sample, to the region's height quantisation
