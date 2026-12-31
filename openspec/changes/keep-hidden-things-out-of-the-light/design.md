# Design

## One answer

The play says whom the shown side does not see (`PlayPicture::hidden`: the enemies and all that is below them, or buildings nobody
has found). The frame keeps that list and draws no instance and no light of it. The GI asks the frame for the same list,
in the same frame, before it is updated. There is no second rule to keep in step. A building seen once and lost is drawn
where it was seen, so it is not in the list, and the GI has it.

## A function of what was drawn

The strong form of "nothing shows" is that two worlds which differ only in hidden things give the same bytes. So
everything the GI makes is a function of the sequence of the drawn sets:

- Objects, materials and triangles are numbered when they are first drawn, not when the world is read. An order in the world's file, or a count of
  what is in it, would reach the picture through the order of sums and through what each ray is seeded with.
- A number is given once. A game's emission rule may name an object by it, and one that went must not hand its rule on.
- The box the GI lights grows by what comes into it. A hidden thing far away does not make it larger.
- What is needed of a mesh and costs time, its distance field, is still made when the game loads, for all of them. That
  decides when time is spent and no pixel.
- The device's room for cards follows the cards that are there. When it is outgrown, the device half is made anew.

## In place

`IlluminationWorld::follow` compares the scene with what it holds, by identity: adds, removes, moves. A static thing that is moved is a moving thing from
then on. Lights are compared one by one: a lamp that comes, goes or jumps has its reach gathered again, and one that is
carried along is not, or a walking torch would restart the caches in every frame.

## History

Three things remember: the screen's accumulation, the probes, and the fog's grid of bounced light. Each removal and each lamp put out files
the box it leaves (`IlluminationSystem::departures`), and in the next update the screen's history in it is dropped, the
probes in it are gathered first, and the fog's points in it are answered anew. What is left is what the caches themselves hold on the
surfaces around, which are shaded again in the budget's order.

That the light fades within frames and not at once is no leak: the player saw the thing where it was. What it does
afterwards cannot be told from the picture, which is what the test of two worlds holds.

## Not chosen

- **Hide the bounced light under the fog of war's darkness.** Ground that is seen now beside a hidden thing is in full light, and
  that is where the shadow falls.
- **Let the GI hold only what never moves.** Buildings are what a strategy player looks for.
- **Rebuild the GI when the list changes.** A building seen would cost a quarter of a second.
