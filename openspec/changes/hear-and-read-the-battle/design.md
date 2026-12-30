# Design

## What makes a noise says so, and nobody asks what was heard

Everyone reports in their fixed step what they do that can be heard, and the frame after it plays some of that. No
rule of the game reads anything back. So a match is the same with a sound device and with none, which a test compares.
A map without the `Soundscape` node is silent, and nothing else.

Which sounds are played does not depend on the device either. The engine can say whether a voice still plays, but that
differs with the device. The game keeps its own list of who sounds and until when, from how long each kind takes. The
counts are exports, and equal in the package and in the editor's Play.

## A battle that stays clear

Two hundred soldiers strike some two hundred times a second. Each kind of noise has a number of voices, swords five and
buildings that fall two, and a shortest time from one to the next. In a frame one of each kind is played at most: the
one nearest to where the player looks, a little louder when others of its kind are within six metres of it. All kinds
together stay far below the 64 voices that a project's sound has. Swords, bows, arrows and cries have several clips that
take turns, and their cues vary the pitch and the volume.

## From above

The engine's voices fall off with one over the distance, one metre being full. The camera is 14 to 70 metres above the
map, so what is in the middle of the picture would be a thirtieth as loud as it was made, and what is at its edge as
loud as that. What the player calls near is near to where they look. So a voice is put on the line from the camera to
what happened, but at a distance that follows from how far that is from the middle of the picture: full there, two
fifths as loud at the edge, a quarter half as far again, and not played beyond. The bus of the map and its cues are louder by as much
as the distance takes. The direction is the true one, so the left of the picture is heard on the left.

What is told to the player, a building finished, a unit trained, an attack, comes from its direction too and is never
less than half as loud.

## The fog has ears

A noise of the player's own side is always heard. One of the other side is heard when the player's side sees the place
it comes from at that moment. That is asked for the place and not for who made it: whoever dies is gone when the frame
comes. A notice of the other side's is never heard. The hidden ones are counted, so a test can show that there were some,
and they take no voice away from those that are heard: the nearest is looked for until one is found that may be heard,
however many hidden ones are nearer.

## The minimap knows what the opponent knows

`Sightings` is the only place in the opponent that asks about units that are not its own, and it asks the fog first. The
minimap uses another one of them, for the player's side. A unit is on it while it is seen, and a building until its
place is seen without it. The height of the ground is asked for a cell only once that cell has been seen.

It is made of the interface's panels. There are about 1,000 for the ground, which change when the fog does, and up to
420 for marks, which are moved ten times a second. Units that stand together are one mark. An image would be one element
instead, but a project cannot give the interface a picture of its own. That is a gap of the engine, written down in M12's
table and not closed here.

North stays up when the camera turns. What the camera sees is drawn as the four lines that it is on the ground,
as far as they are on the map. A panel cannot lean, so a slanting one is a stair of 14 pieces.

Where it is on the screen is asked of the interface and not computed. The interface is laid out over the whole window, and
the picture keeps its shape, with bars beside it in a window of another. In such a window the minimap may lie over a bar,
so the pointer on it does not pan the camera as it does at the picture's edges.

## A sound for an order that was given

An order is carried out in the fixed step after the click, and only then is it known whether there is gold for it or room
where it points. So it is confirmed in the frame after that step, and not when it is refused.

## A copy of the game with a crowd in it

A battle does not get every kind of noise to its limit, and seldom has many hidden ones in one step. So the test compiles
a copy of the game in which a crowd says that it makes them all, and counts the voices of each kind there. The game itself has
nothing in it for the test.

## Two meanings for one key

The numbers chose the opponent's level at any time of the match. Two ways out were looked at. The level could be taken
from the number only while nothing is selected, but then the same key does one thing or another by something that is easy
to overlook, and a slip changes the opponent for the rest of the match. So the level moved to F1 to F3, the buttons say
so, and a number is always a group. A number without a group says how to make one.

## Attacks

A flash shows on the minimap for three seconds, and further harm within 14 metres of it is the same attack. The horn is
for what the player does not see: it sounds when the place is not in the picture, and not again within ten seconds.
