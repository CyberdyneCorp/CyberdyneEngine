# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world carries its navigation
Packaging a world made in the editor SHALL carry the baked mesh of each of its navigation worlds, and
SHALL refuse, naming the navigation world, one that was never baked, is stale, is missing or is damaged.

#### Scenario: A world changed after its bake
- **WHEN** a wall inside a navigation surface is moved, and the world is packaged without another bake
- **THEN** packaging SHALL be refused, naming the navigation world and that its mesh is stale

#### Scenario: A damaged mesh in an installed game
- **WHEN** a packaged world's mesh is altered or removed
- **THEN** the game SHALL say which file before it opens a window
