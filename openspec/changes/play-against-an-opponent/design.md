# Design

## Starting over belongs to the host

A game could put its own world back: destroy whoever is there, copy the keeps and the mines again, reset the stock. The
second match would then differ from the first in the order of everybody's entities, in who was armed first and in what
the crowd remembers, and every new kind of thing would be one more to put back. The host already has what is needed. It
stops a play and starts one whenever an author presses the buttons, and that restores the world to the byte.

So a game only asks. `AuthoredPlay` keeps the request, and each host takes it where the next fixed step would begin: it
stops everything, enters the session again and goes on with tick 1. That is a place in the ticks and not in the frames,
so a match that starts over does it at the same tick at any frame rate. A test holds the second match to the first one's state,
line for line. What a module keeps in statics is not the host's: the module stays loaded. The game's own, the sides and
the sources, are emptied as their behaviours go.

`quit` is for a packaged game. The protocol between the editor and its runtime says that Play never ends unasked, as an
author could not tell that from a crash. In Play it is refused as unavailable, and the game says that Stop ends it.

## Who has lost

A side has lost when it has **no keep and no finished barracks**. Those train, and without them nobody comes any more. A
storehouse does not count, or a match would end with a hunt for a shed in a corner. Nor does a tower, which nobody can
build, or a building that is not finished, which a side about to lose could put down anywhere. If both fall in one tick
the match is drawn. `samples/13-rts-api` judges in one function from the state alone, and so does this.

It is drawn as well when **nobody fights any more and nobody ever can**: neither side has a soldier or an archer, in
training or on the map, nor the price of one if it gathered all that is left. The gold runs out, and a few matches
between equals come to that: two bases that stood, workers with nothing to do, and no end.

While somebody does fight, the match goes on, so an opponent may not wait for ever either. It goes out with half of the
army it wants once its patience is over, and with whomever it has after twice that time: with the gold gone, two that
each kept three soldiers at home waited for the other. An attack that nobody comes back from is one that failed, after
which it musters again. And in the engine, a unit that walks after somebody harmless and cannot get there fights whoever
harmless is in its way: an archer stood before one worker for the rest of a match, on its way to another.

## The same orders and the same purse

The opponent gives `Order`s to a `Quartermaster`, as the player's `Commander` does. That is where prices, the limit of
units, the queue and the sites are checked, so there is no other way to a soldier. `RedOpponent` of
`samples/13-rts-api` gave the shape of its army: postures of holding, defending and attacking, decided from the state,
and nobody told again what they are at already. Its eyes could not be used: it reads every unit's place.

## What it knows

All it knows of the enemy is in `Sightings`, the only place in the opponent that asks about units that are not its own,
and it asks the fog about each of them first. A unit that its side sees is noted with its place. One that it saw and
sees no longer is remembered there for a while. A building is remembered until its place is seen without it. Gold and
timber are known once their place has been explored, and that a source is worked out is known where it is seen.

Two rules of the game gave more away, to a person too, and change for both sides:

- **A site.** A building is refused where units stand, so trying told who is there under the fog. Now it is refused, as
  out of sight, unless all of its ground is seen. The questions after that are about what one can see anyway.
- **An attack on a unit** follows it wherever it goes. When its side sees it no longer, those who were sent go on to
  where it was last seen, fighting whom they meet.

The proof is a match played twice with blue's units in other places under the fog. Every decision goes into a running
hash that the state shows, and the hashes have to be the same until red first sees something, and differ later.

### Fight by the fog, or by sight?

The gap table asks whether units should fight by the fog. They keep fighting by their own sight, for these reasons.
Whom a unit picks for itself is within its sight, 10 or 11 metres from edge to edge, and it opens the fog to 13 or 14
metres round itself. So whoever a unit picks is seen by its side already. A tower reaches 12 and sees 14. What was left
is the target that an order names, and that is closed above, in the game.

Doing it in the engine would mean asking the fog for each candidate of each search: with 200 a side some 400 fighters
look round every fifteen ticks at up to dozens of others. It would also tie combat to a world that has a terrain, change
the digest of every battle, and hold a unit back that is attacked by somebody whose cell is not open yet. That is a cost
for no difference that a player could see.

## Decisions spread over ticks

A thought is a round of small steps, one a tick: look at a share of the enemy's units, then the workers, the buildings,
the training, the scouts and the army. Looking takes four ticks, a quarter of the enemy's units in each. A site is
tried one a tick, as each try casts nine rays. The next thought begins when the temper's pause is over. Two opponents
begin on different ticks.

Whatever it decides comes from the state, the tick and a generator seeded by an export. Nothing is read from a set or a
dictionary in their own order, which Swift changes from run to run. Its counters, its posture and the hash of all its
orders are exports, so they are in the digest.

## Difficulty is numbers

`Temper` is a behaviour that does nothing and has exports. The map has three, and the opponent reads the one its level
names. They differ in how often it thinks, how many workers and barracks it wants, how large an army it goes with, how
many it queues, how much stronger the enemy may be before it turns back, and how often it scouts. All get the same
resources, prices, times and sight. A player may change the level at any time, with a key or a button, and it is kept
for the next match.

## Two worlds from one script

The recorded hands need the two hundred, so `ridge.cyworld` stays. A second copy of 480 lines would drift. An entity's
identity is a hash of its world's path and how many were made before it, so `tools/content/make_rts_match.py` reads
`author.cyscript`, leaves out the armies, renumbers the rest, and adds what a match has. The ground, the walls and the
trees are the same. The smoke test refuses a `match.cyscript` that is not what the
tool writes. The tests ask the same tool for the worlds that only they need: another seed, a second opponent, blue's
units elsewhere.

**A bake without the window.** A baked mesh is refused when its world changed after the bake, and what is compared holds
the identities of the surfaces, which are others in another world. So the match needs a bake of its own though its ground
is the ridge's. Baking opened the editor's window, for a script's editor has no engine. `cy_world_cook
--bake-navigation` now does it with the services the cook links anyway. For the ridge it writes the same mesh, byte for
byte, as the window did, so `just author-rts` and `just author-playable-world` need no display any more.

## Is the map fair?

Keeps, towers, gold and timber are mirrored through the middle of the map. The ridge's noise, the old walls and the
trees are not. `evidence/fairness.txt` has who won when an opponent played itself, with the seeds exchanged.
