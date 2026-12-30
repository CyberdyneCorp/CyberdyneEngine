# Design

## The animation follows the game

The rules know nothing of the motions. In every fixed step a unit says what it is at (`Doing`: nothing, ready, or strokes of some
act, with whether one begins in this step), and `Motion` changes the animator's state when that is another than the one
it is in. Nothing reads the animator, so a clip can decide nothing.

**A blow falls at the start of its clip.** The engine decides on a blow and deals it in one tick, and says afterwards
that it has; nothing says one tick ahead that it will. A clip with the blow in its middle would show it late. So the clip of a stroke
begins as the sword comes down or the arrow leaves, goes on with the follow-through and ends with the arm drawn
back for the next. It is exactly as long as the time between two blows, so whoever goes on fighting goes round in it and
stays in step. The game is told of a blow in the step after it, and shows it there: 17 ms.

**A tool strikes in the middle.** The game knows when work begins, so a worker's stroke has its whole swing. Its length divides the
150 steps that a load takes, so the load is there when a stroke is over.

**Whoever strikes stands.** Who is told to strike may still be coming to a stand, or be pushed. From the start of a
stroke the legs do not go back to running for 12 steps, and after that only from 2 m/s.

## A body is a node of its own

Whoever falls is out of the world in the step in which they always were: the crowd, the fight, the selection and the count
of units do not change. What lies there is a copy of a pattern of the map (`Fallen Soldier`), which has a model, a side
and no agent, no arms and no sight. It is under the fog like the living, goes down in 0.9 s, lies until 4 s, sinks into the
ground and is gone after 5. It is in a save, and comes back lying.

## A save of any step

The engine goes back to a saved step by making the world anew, doing again what was made and unmade before the last step, telling
everybody that they are ready, and only then doing the last step's own. The game reminds everybody in between. So whoever fell in the last
step is there still, and the save knows nothing of them. `Session` used to refuse that as damage. Now those whom the save does
not know are set aside: they are in none of the lists, are reminded of nothing, and have to be gone in the step after, or the save is
refused as it was before.

A source with nothing left is off the map, but workers who carry the last of it, and what an opponent knows, still name it. They look again
when they need to. A save has these sources by place and kind, so that they can be named after a load as well.

Letting the names go as a source is spent would be simpler. It would also change where the opponent puts a storehouse, and so its
matches.

## One mesh each, a material for each side

A unit is one skinned mesh with one material, and its colour is the material. A crowd of two hundred is then three
meshes for the instancing and not one for each part. 2,700 to 4,300 triangles are enough for the nearest that the camera goes, and
the skeleton has lost its fingers and toes: 19 to 21 joints.

The cloth is dyed in the picture, not by a tint, as a tint would dye the skin and the steel with it. Blue and red are as far apart as the
fog of war's grey leaves them.

A building is one mesh with a section for each material. The colour is in two of them, roof and flag. The same mesh is the shell that
rises out of the ground while one is built.

## Buildings keep their ground

Body, `NavObstacle` and `Footprint` are the old numbers, and the models were cut and scaled to them. The red side's buildings are
turned half round: its base is mirrored, and its units come out on that side. The physics box is the same when turned.

The navigation mesh was baked again. Workers used to be static models and were baked as obstacles where they began; they
have a skeleton now and are not, so their ground is open. The same orders over the slightly other mesh give another battle in its details.

**Nothing unseen is baked any more.** The plans of the buildings waited invisible in the middle of the map. A node that is
enabled is baked, seen or not, so there was a building's worth of wall there that nobody saw. While it was a closed box, everybody went
round it. The new barracks has corners to be caught in: in a match with the seeds 1 and 6, most workers of both sides and an archer
stood in one for good, and the match had no end. The plans and the pattern of the arrow now wait under the
ground, and the middle of either map is open. This is the one place where the ground is not what it was before.

## What was refused

- Clips that drive the damage: the tick would then follow from the animation.
- A ragdoll for the dead: it would be the first body whose state no replay compares, for something seen for a second
  from thirty metres.
- Several bodies of each kind: each is another mesh for the crowd, and at the game's distance they are not told apart.
- Rubble where a building falls: it vanishes with its sound, as before. The way is open at once, and rubble would hide that.
