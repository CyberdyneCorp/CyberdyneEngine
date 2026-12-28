# testing-and-quality Spec Delta

## ADDED Requirements

### Requirement: The strategy game's sums are checked
The strategy game's economy SHALL be played by a recorded hand in a smoke test that adds up what was gathered, carried,
paid and left, and requires the sums to agree exactly.

#### Scenario: Something is paid twice
- **WHEN** a price is taken from the stock twice for one building
- **THEN** the smoke SHALL fail and name the goods that do not add up
