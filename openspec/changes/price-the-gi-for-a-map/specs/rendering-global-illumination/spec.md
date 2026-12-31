## ADDED Requirements

### Requirement: The cost of a card lookup follows the nearest cards
A lookup of the lit card at a hit SHALL read the cards that a cell lists from the nearest outwards and SHALL stop at the first
that cannot be the answer, nor can any after it. It SHALL name the card that a search of every card within the radius
names, on the host and on every device tier.

#### Scenario: Small meshes stand close
- **WHEN** cells list hundreds of cards each, and cells share a bucket of the grid
- **THEN** every lookup SHALL name the card the host's snapshot names
- **AND** it SHALL read less than half of what the cell lists

#### Scenario: Cards come, go and move
- **WHEN** the grid is updated for the cards that changed
- **THEN** it SHALL be, buffer for buffer, the grid built anew

### Requirement: A world chooses the resolution its GI is resolved at
The settings of a world's GI SHALL include whether its screen resolve runs on half the picture's resolution each way, off
unless the world says otherwise. On, the first frame SHALL already be so, and the budget's levers SHALL NOT make the grid
finer than that. The change SHALL be applied in place while the world runs. A game that sets its GI's other settings SHALL
leave this one as the world has it.

#### Scenario: A world asks for half resolution
- **WHEN** a world's `GiSettings` has `half_resolution` true
- **THEN** the device resolve SHALL run on a quarter of the pixels, published at every pixel of the frame

#### Scenario: A world says nothing
- **WHEN** a world's `GiSettings` has no such field
- **THEN** the resolve SHALL run at every pixel, as it did
