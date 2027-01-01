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
- The box the GI lights grows by what comes into it. A hidden thing far away does not make it larger. How far a ray goes, how
  far apart the probes are and how wide the distance field is all come from that box, so a world that began with a small camp in
  sight and found another 200 m away has to be laid out again. That is done when the box asks for a quarter more than was laid out, over all
  that has been seen, and not by what is seen at the moment, which would do it over and over for two things that take turns.
  It costs what loading the GI costs, a few times in a game at most. Something that walks out of the box does not count.
- What is needed of a mesh and costs time, its distance field, is still made when the game loads, for all of them. That
  decides when time is spent and no pixel.
- The device's room for cards follows the cards that are there. When it is outgrown, the device half is made anew.

## In place

`IlluminationWorld::follow` compares the scene with what it holds, by identity: adds, removes, moves. A static thing that is moved is a moving thing from
then on. The settings, the classes and the emitter rules of the document are compared with what the document said before, not with what the GI
has: where they differ from that, a running game has said otherwise since, and it is right until the document itself changes. Lights are compared one by one: a lamp that comes, goes or jumps has its reach gathered again, and one that is
carried along is not, or a walking torch would restart the caches in every frame.

An object that went and came back has another number, and a new life in the GI. What the game said of it is therefore kept by the
entity it named (`IlluminationAdapter`), and said again when the object is there. While it is hidden the adapter answers for it: NOT_FOUND
would tell a script, and so whoever plays it, what the player cannot see.

A slot is never given out again, so the list of slots grows by 100 bytes each time that something comes into sight. An hour in which ten
things a second do makes 4 MB. The list is only walked to be read by the editor's report.

## Marks

A mark is shown or withheld (`DecalInstance::withheld`), and each kind has the whole budget. In one budget 256 marks made in the fog emptied the
picture of its own, which is as good as seeing the shots. Who has seen a mark is kept for every team in every step, and not only for
the shown side while a picture is taken: a view that goes over to the other side has that side's marks.

## Two sides, a replay, a saved game

- **Two sides in one process.** The list is of the side that is shown at the moment. A view that changes sides follows it in the same frame, like
  anything else that comes and goes. The GI keeps one picture's light; two views at once with different sides would need two of them, and
  no authored game has that.
- **A replay** runs the same steps, and the list follows from them. The light is no part of the state that is compared. A game that reads the
  light in a step gets the light of what is seen, as before, and that was never a part of the simulation.
- **A saved game** holds neither the light nor the marks. What a side sees and has seen is in it, so the first picture after loading
  has the same list as the last one before saving, and the GI is made from that.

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
- **Lay the GI out over the whole map from the start.** The largest hidden thing would then set how finely the light of the visible ones is
  read, which is a number a player can see.
