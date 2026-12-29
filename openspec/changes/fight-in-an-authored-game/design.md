# Design

## One set of rules, two kinds of arithmetic

`think` is a template over a fighter and a field, as the crowd's solver is over its arithmetic. The field answers
where a target is, whether it is in range and how to get there: in fixed point over the mover for the session, in
`f32` over the navigation adapter for an authored game. Everything that decides is in the template. Two things are
the authored game's own, and stated there: it prefers who can strike back to who cannot, and it lets go of a target
that it chose for itself once that is well out of sight.

Hold is a stance of the rules that the session gives no order for.

## Fighting on the way

An attack-move is a group's move. Who meets an enemy leaves the way without leaving the group: it keeps its place, and
the group keeps its field, until it goes on. So a skirmish on the way costs no new field and no search across the map.
A chase is a straight line where the mesh is clear between the two, and a search in the queue where it is not.

An attack on a building across the map is the group's move to it, and each picks its own way from within its sight.

## Sides block, whatever avoidance does

Avoidance is a preference of velocities and does not prevent anything. So the step itself is cut: what would bring an
agent nearer to an enemy than their two bodies is taken out of it, and what is left slides past. The check is against
where everybody is at that moment, one after another in entity order, so it holds in every tick and not on average.
Who spawns inside an enemy may leave.

## A tick in which many fall

The dead leave the crowd in the tick they die in, which is cheap. What cost was the game destroying their nodes, and
the mesh being put back where a building stood: 8 ms of a tick for 185 dead, and 10 ms for thirteen buildings.

The first was the siblings of each being numbered again by a sort whose every comparison looked two components up.
Their numbers are read once now, and written only where they change.

Of the second, two obstacles are settled in a step and the rest wait for the next, in turn, so one that moves all the
time does not keep the others waiting. Thirteen that fall at once have all opened the way within seven steps. It is the
same in every run, as it counts obstacles and not milliseconds. `evidence/cost.txt` has the frames.

## Seen from above

Whether an agent is on the mesh is asked with `NavMesh::find_under`, which measures as seen from above. The nearest
place in three dimensions to one that floats over a slope is uphill, so it was said to be off the mesh, and one that
came to the edge of a polygon was led back there for ever.

## No way there

An enemy may be in sight and out of reach, over a ravine. A path to it is partial, or there is none. Whoever finds that
out does not go after that enemy again for ten seconds, unless it comes in range, and gets on with what it was at. One
that was ordered to attack it stays at the end of the way there.

## The order of blows

Everybody thinks on the battle as the tick began, and the blows land together after that. Of two that would kill each
other in one tick both fall, and both have the kill. While blows counted at once, whoever was made first won every even
fight. Blows land in entity order: when several strike one in the tick it falls, whose blow takes its last point has the
kill, and what is struck after that is lost.

The lockstep session is left as it was: there a melee blow counts at once, and the first in order wins an even duel.
Landing them together was tried, and it changes the committed digest of its battle. Its projectiles land together
already.

A unit looks round for a better target every fifteen ticks. Which of the fifteen goes by how many were armed before it,
not by its entity's bits, which are the host's to give. So a battle is the same in a world that has made other entities
first.

## Arrows

A shot is simulation: who is struck, and when. So it moves over the ground at its speed, in a straight line to where its
target is, and its height is worked out only for a picture. It cannot miss, as nothing in the rules lets anybody dodge,
and an arrow that misses who stands still would look like an error. Walls do not stop it: the owner's decision, and what
most strategy games do. Arrows that arrive are blows of that tick, before those struck in it, in the order they were
shot in. A tower's have a flatter arc than an archer's, as they leave from higher up.

## A picture of a battle

What the picture shows beyond the world's nodes is one struct, `PlayPicture`: who is hidden, what flies, and the fog.
`AuthoredPlay` writes it and both hosts hand it to the same `AuthoredFrame`, so Play and the package cannot differ. An
arrow is not a node. Two hundred archers would make and destroy a hundred nodes a second, each a structural change of
the world; it is drawn as one more instance of the model of a node that is not shown itself.

Health bars are drawn by the interface's renderer, as the first thing on the screen's root, so they are under every
panel of the game. They are for the hurt and the highlighted: four hundred full bars say nothing.

## What the fog hides

The grid covers the terrain, a metre a cell, and is updated after everybody has walked. Whom the team does not see is
left out of the draw list with all below its node. It is the game that says who sees, so a node without a vision is
always drawn. The fight does not ask the fog: a unit's sight in its arms is its own, and the game gives a little more in
the fog than in the arms, so nobody is seen fighting nothing.
