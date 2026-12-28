# Design

## A copy is more rows of the authored world

A played world is an authored one and an entity for each of its rows. The renderer, the animation, the bodies and
the navigation all walk those rows. A copy therefore adds rows after the authored ones, with identities of their own,
and everything that walks them has it with no further work. The authored rows never move, so what holds a row number
goes on holding the right one.

- **It copies what was authored**, not what the original has become. A soldier that has walked away or died is still
  the pattern of the next.
- **Rows are used again** once what was in them is gone, by a copy of the same size, so a game that trains and loses
  soldiers for an hour does not grow.
- **They are dropped when Play stops**, so nothing a game made is ever saved.

Assets named by path stay refused: a project has no cooked prefabs. The refusal says to name a node instead.

## When a copy starts

Its behaviours exist when `instantiate` returns, so that the game may keep what it made. `onReady` comes at the start
of the next step, as for everyone. A copy made from inside a behaviour's callback runs nothing in that callback's
round: whether it did would depend on where in the list it landed.

A copy of a disabled node is disabled, as authored. The game enables it once it is where it belongs, and its
behaviours start then.

## Obstacles mark polygons, and those on their way are told

An obstacle marks the polygons whose centre it covers. The mesh keeps a short log of what changed at each version. An
agent asks whether any of it touches its own way, and only then looks for another. A group's field is built again
whole, once for each change. An agent whose way ended short because it was shut looks again at every change, because
the opening may be anywhere.

An agent is steered by its middle, so an obstacle has to be wider than what it stands for by the agent's radius and
the size of a cell. The sample gives them 0.6 m and more.

## What the picture keeps

An object that appears used to cut the temporal history of the whole frame. In the editor that shows an edit at once.
In a game each soldier trained shook the picture, so `set_playing` turns it off. A light that changes still cuts it.

## The game: everyone does their own work

A worker is told once. It takes a seat at the source, digs, carries, banks and goes back by itself, and when the
source is gone looks for the next of the same kind within 40 m. A building counts the labour given it, and then trains.
Both report to the `Realm` of their side, which has the stock and the list of what there is. An `Order` is all a player
can ask of a side, and `Quartermaster` does it or says why not. An opponent will give the same orders.

- **Twelve seats at a source.** More would stand in each other's way. A thirteenth goes to the next one.
- **A price is taken when the order is given**, once, in the fixed step, so the stock never goes below nothing.
- **A building is placed twice**: the frame shows green or red, and the fixed step asks again before it pays.
- **Lists are kept in the order things came**, and nothing is iterated in the order of a hash, which differs from one
  process to the next.

## Not done

- **Shadows fitted to the view.** The register gave this to step 2, for ground beyond the map's edge. The map did not
  grow, so it moves on.
- **Graph materials on what is copied.** Each node with one takes a slot of its own, and there are 128. The models here
  are imported ones, which share theirs.
