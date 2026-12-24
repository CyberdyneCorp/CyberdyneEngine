# rendering-forward-clustered — delta

## ADDED Requirements

### Requirement: A surface's screen draw and its shadow draw can differ
A surface SHALL be able to add flags to its instance's, and take flags from them, for its own draw
alone. A draw marked shadow-only SHALL be drawn into the sun's shadow map and into no other pass, and a
draw that does not cast SHALL be left out of the shadow map.

#### Scenario: A plant's shadow cast by a coarser level
- **WHEN** a plant submits one draw that does not cast and one that is shadow-only
- **THEN** the screen SHALL show the first alone, and the shadow map SHALL hold the second alone
