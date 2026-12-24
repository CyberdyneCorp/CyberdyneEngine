## ADDED Requirements

### Requirement: Ground beside water is wet
Layered terrain drawn at a tier with wet shores SHALL darken and smooth the ground beside water, over a
band that follows the water's height. The band's upper edge SHALL be irregular and SHALL NOT show a
line. Ground at the water's height SHALL be fully wet wherever it is along the shore. Terrain with no
water beside it SHALL be drawn as it was.

Where water is drawn as an opaque surface, the ground below its height SHALL take on that surface's look
with depth, and SHALL match it where the two meet.

The effect SHALL NOT change a height, a walkable cell or anything else a game decides by.

#### Scenario: Ground going up from a lake
- **WHEN** ground rises from a lake's edge
- **THEN** it SHALL dry steadily with height and reach its dry colour

#### Scenario: Under an opaque lake
- **WHEN** the ground passes below the lake's height
- **THEN** its colour and roughness SHALL reach the lake's before the lake's surface covers it

#### Scenario: A tier without it
- **WHEN** the ground is drawn at the Low tier or from the bake
- **THEN** it SHALL be drawn as it was, and the lake SHALL be drawn at its own height
