# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world carries its project's input
A package of a world whose project declares input actions SHALL carry them cooked, and not as text. The game
SHALL check them before it starts and refuse a missing or altered file by name.

#### Scenario: Altered after packaging
- **WHEN** the packaged input is altered or removed
- **THEN** the game SHALL name it and SHALL NOT start
