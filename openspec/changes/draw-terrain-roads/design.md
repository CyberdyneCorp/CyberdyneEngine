# Design

## Two profiles

`RoadProfile::Crown` is what a road was: full strength on the centre line, falling to nothing at the
edge. Maps and documents hold such roads, and the heights under them decide where units walk, so its
results are kept byte for byte. `RoadProfile::Roadbed` is level over the width and returns to the ground
over the shoulder. The editor writes a roadbed when a road has a falloff, as wire record 6, and the old
record 4 when it has none.

## The curve

A cubic through the points, whose direction at each runs along the chord between its neighbours, scaled
by the distance to them so that unequal spacing does not make a loop. The height along it takes the
harmonic mean of the slopes on either side of a point and is level at a crest or a dip, so a road never
rises over the ground its author put it on. A part of the curve depends on four points, which is what
lets an edit stay local.

Each point's height is the ground beneath it before the road, below the road in the stack. The engine
works that out; the editor sends positions only. Moving a hill under a road moves the road.

## What is evaluated again

`evaluation_key` hashes, for each tile, only the pieces of the road that can reach it. Before, any change
to a road changed the key of every tile in its bounds, and a long diagonal road has most of a terrain in
its bounds. `update_region` still equals `evaluate_region` byte for byte, over random stacks and edits.

## A road being moved

It is sent in its own place in the stack with the state a live stroke has, so what lies above it stays
above it. The engine evaluates it and marks no navigation stale until it is recorded. A road that is not
recorded yet is drawn as a line only: it has no place in the stack.

## Presses

What a press takes hold of is decided in pixels, by `RoadLine::grip`: a point within 10, then the line
within 8, then the ground. The road being edited is asked before the others, so where two cross its
points can still be reached. A press on the line of another road only chooses that road.

The editor draws the curve with its own copy of the horizontal formula, because it has to be there the
moment a point moves. Nothing is made from it, and both sides hold the same fixed values in their tests.

## The worn edge

The surface layer is whole to 0.6 of the half width. From there to a little into the shoulder it is kept
where a noise of the position is above a rising threshold. The noise is keyed by the terrain's own
coordinates, so moving one end of a road does not redraw the wear of the other.
