# Design

## Why a count of cells, and not a time

A tick has to be the same in a replay and on every peer. A budget in milliseconds would make the tick in which a
group sets off depend on the machine's load.

## Why a part of a search can be walked by

The search is Dijkstra's, from the target outward. A cell that is settled has its final cost, and each cell on its way
to the target was settled before it. So a member whose cell is settled has all of its way, whatever is still open.

## A mesh that changes

A change can raise or lower the cost only of cells that are farther than the nearest changed one. Those nearer are
kept, and the search goes on from them into a second set of ways. That is taken when it has come to every member.
Until then the first is walked by, with the blocked cells closed in it. If the target itself is covered, the group is
ordered again to the nearest place that is not, and walks on meanwhile.

## What was measured, and what stays

The field took 9.5 to 10 ms of the tick in the dev profile: 3.6 for sampling the ground, 4.4 for the search and 1.5
for the directions.

Placing a barracks is a tick of 10 ms too, and no group need be walking. Its cause is another: the building is cut out
of the mesh (`NavMesh::carve`), 5 to 8 ms for the four tiles that it touches and the three beside them, two thirds of it
publishing the tiles again. It is recorded as a gap in `implement-m12-the-game`.
