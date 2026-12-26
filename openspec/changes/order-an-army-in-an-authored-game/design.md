# Design

## One flow field for a group, and a place for each

A selection is sent as one call. The adapter builds one field from the target over the whole mesh, gives every
member a place on a spiral of spots round the target, and steers each by the field until it can see its
place. The members are matched to places in the order they stand, so that they cross little.

- **A field's cell is walkable when its centre is on the mesh.** The older rule, any polygon in the cell,
  joins the two sides of a thin wall.
- **A member's step is held to the field** (`group_step`). Avoidance pushes sideways, and pushed soldiers
  into walls that the field goes round.
- **A member looks at its place from four places away.** When somebody stands there it goes straight to the nearest
  free one, instead of finding out by pushing. Places in the order's own sequence keep the group in shape while it
  walks; giving all of them only on arrival, the middle or the far side first, was tried and was slower. It looks
  again on getting there, as somebody may have stopped in it since.
- **One that keeps less than 15% of its pace for a second, behind somebody who stands, takes the nearest free
  place**, four times at most, and then stands. Behind those who walk it is in a queue, and waits. A creep of
  centimetres once counted as getting nearer, and the last of two hundred took 40 s.
- **Everybody's walk ends.** After four seconds without getting nearer a member may stand within the group's reach,
  and farther out when nobody who walks could still make room for it. So the first of those who walk can always end
  its walk, and then the next. One that is inside another when it wants to stand tries four places more. To touch
  is not to be inside: a crowd at rest leaves its members a centimetre either side of their two radii, and that
  centimetre once decided between four places and 32, a second each.

Not done: two groups crossing, or a group joining another that stands where it is sent, are only avoided
locally.

## A frame picks, a fixed step orders

The pointer, the camera and the picture belong to a frame. An order changes the game, so the Commander keeps
it and gives it in the next fixed step. This is what makes a recorded hand play the same game twice, and Play
the same as the package.

## Units are nodes, and are moved without a body

Each soldier is a node with a behaviour. The agent carries it along the mesh. A character controller for each
would give collision with loose bodies, which this game has none of, and two hundred more bodies to step.

## The pictures were read back

The viewport's frame ends by copying the picture to the host, which is what sends it to the editor. A packaged game
presents the texture and never looked at the copy. `AuthoredFrame::keep_pixels(false)` leaves it out. The
frame still waits for the device before it returns; see the register.

## Steps are obstacles

The engine's voxeliser keeps one floor for each column, the topmost with headroom. For a column through a wall
that is the wall's top, so nothing told the erosion that the ground beside it ends. Both sides of a step
higher than the agent climbs now count as beside an obstacle. A slope within the agent's limit is not a step,
whatever the size of the cells. Recast's own back end filters ledges already and has not changed.
