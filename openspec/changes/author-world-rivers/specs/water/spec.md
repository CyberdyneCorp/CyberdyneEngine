## ADDED Requirements

### Requirement: Rivers of an authored world

A world made in the editor SHALL be able to carry any number of rivers, each a line of points with a level, a width, a depth and a speed,
drawn alike in the viewport, in Play and in a packaged game. Its water SHALL run along the line, SHALL NOT rise along it, and SHALL run
faster where the river is narrower, shallower or steeper. It SHALL be white in rapids and along its banks. A world without one, or with none
in the picture, SHALL be drawn byte for byte as without the feature.

#### Scenario: A point on a bump

- **WHEN** a point of a river stands higher than the one before it
- **THEN** the water's level SHALL NOT rise there

#### Scenario: A narrow place

- **WHEN** a river between two points is narrower than they are
- **THEN** its water SHALL run faster there

#### Scenario: A river under the ground

- **WHEN** a river lies below the ground everywhere
- **THEN** the picture SHALL be byte for byte the one without the river

### Requirement: A river joins the water it meets

Where a river is over a lake it SHALL have the lake's level and fade into it, and it SHALL come out of a lake at the lake's level. It SHALL
end in the ocean where the sea is above its bed.

#### Scenario: Into a lake

- **WHEN** a river's last points are in a lake
- **THEN** its surface SHALL be at the lake's level there and SHALL fade out before its end

### Requirement: Rivers are drawn on the ground

The editor SHALL let a river's points be dragged along the terrain, inserted, extended and removed in the viewport, each as one step to
undo, and SHALL cut its bed out of the terrain on request. The same SHALL be reachable by commands.

#### Scenario: Dragging a point

- **WHEN** a point is dragged over a slope and let go
- **THEN** it SHALL keep its height above the ground, and one undo SHALL put it back
