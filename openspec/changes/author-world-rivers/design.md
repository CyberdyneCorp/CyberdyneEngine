## The points are one field

`points` is a text of `x y z width depth speed`, as a sound's area and a path of the editor's other tools are. One field is one undo step,
is diffed and merged as a line, and can be written over MCP. The points are from the object, so a river moves as an object does.

## The course

`water::RiverNetwork` curves through the points and keeps the flow. The runtime takes stations along it and adds what a picture needs:

- The level is the running minimum, for a point laid on a bump must not lift the water.
- Speed comes from the flow: what the points ask, times the cross-section's share between them. A fall multiplies it, three times at most.
- Foam comes from the fall and the Froude number, and decays over some metres after them.
- Where any of a cross-section is over a lake the river takes the lake's level to the last bit, and it goes down again after it no steeper
  than one in four. Testing the middle only left a corner of the lake above the river.
- It fades out inside a lake, in the sea and at a dry end, over no more room than there is, else the end shows as a rectangle.

## The pattern moves, not the texture

Foam and ripples are functions of the distance run, of which time is subtracted at one speed for a whole river. A speed for each station
would shear the pattern without end. The marks are stretched where the water is faster.

## What is behind it

The refraction picture is taken before the ocean is drawn. A river's mouth lies over the sea, and with the sea in that picture it had the
sea's foam on its bed.

## The sun

The ocean's glitter is a wide lobe over many waves. On flat water it was a white disc, so lakes and rivers have one narrow lobe for the
ripples a pixel holds. A river in a gorge shone in the shade: the waters read the sun's shadow maps with the fog's words for them.

## Carving

The terrain has a lower brush with strength, radius and a journal. The command lays strokes of it along the line, so the bed is part of the
terrain's own edits, is undone with them, and needed no new modifier.

A stroke has one radius. A river that widens is cut with a brush for each half again of its width, eight at most, from the widest down, and
each narrower one takes what the wider ones have left, so that where two overlap the bed is as deep as asked and not twice that. One mean
radius cut a head of 4 m as wide as 28 m and left the banks of a 40 m mouth standing in its water. A stroke goes four metres down; beds of
more than eight on each other are refused with their depth, where they had been cut short without a word.
