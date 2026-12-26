## ADDED Requirements

### Requirement: A stored placement is under its parent
The `Transform` a world document stores for a node SHALL be the node's own, under its parent, while the
world is edited, while it is played and in a package. The engine SHALL offer one way to ask a world
document where a node stands in the world, and it SHALL compose a node's parents as transform propagation
does, so that the two agree exactly. A node with no `Transform` SHALL stand where its parent does, and a
node whose parent has been deleted SHALL stand by itself.

Whatever needs a place in the world — drawing, lights, cameras, effects, sounds, terrain, navigation and
overlays — SHALL use that composition, and SHALL NOT take the stored placement for it.

#### Scenario: A turned child of a stretched parent
- **WHEN** a parent is stretched along one axis and its child is turned
- **THEN** the document's answer SHALL equal the scene tree's `WorldTransform`, without skew

#### Scenario: Below another object in the edit view
- **WHEN** an effect, a sound source, a light or a terrain is below an object that is moved and turned
- **THEN** it SHALL be shown, heard or baked where the scene tree would put it
