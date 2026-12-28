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

The dead leave the crowd in the tick they die in, which is cheap. What costs is the game destroying their nodes, and
the mesh being put back where a building stood. Both are bounded per tick; see the measurements in `evidence/`.

## The order of blows

Everybody thinks in entity order and a blow counts at once, as in the lockstep session: of two that would kill each
other in one tick, the first in order does. It is the same in every run.
