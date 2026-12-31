# Design

## Where the time went

Device time at 1920x1080 through ray queries, with the card at 2.8 GHz:

| | abbey | RTS map, marching |
|---|---|---|
| all of the GI | 5.64 ms | 3.41 ms |
| the probes' trace | 3.46 | 1.36 |
| every other stage | 2.18 | 2.05 |

Of the trace, half was the lookup of cards, and a part was not trace at all: the pass that numbers the adaptive probes had
no stamp of its own. How far a ray may go matters little (20 m in place of 109 m saves 0.1 ms), and so do fewer rays.

On the host the update was 2.0 to 2.4 ms while units marched, most of it a rebuild; following the drawn set in place
(`keep-hidden-things-out-of-the-light`) made that 0.35 ms.

## Shells

`CardNeighbourGrid` lists in each cell every card within the lookup radius of any point of the cell. An entry now also says
how far the card is from the middle of the cell, in 96ths of a cell, rounded down: its shell. A list is in order of shells.
A hit is `own` from that middle, so no card of shell `s` is nearer to it than `s - own`. A score is the squared distance over the alignment,
and so never less than the squared distance. The lookup ends where `(s - own)^2` is more than the best score, or than the
radius. `card_lookup_prefers` never depended on order, so the card is the same one.

The shell shares the word that holds the handle: 21 bits for the handle, 8 for the shell, and the two high bits set so that the word is an
ordinary float on every device that might flush the others. That is where the limit of 2^21 cards comes from. An entry stays 16 bytes.

Two cells that share a bucket share a list, as before. An entry's shell is of its own cell, and every card within reach of a
hit is listed in the hit's cell, so an entry of the other cell can neither answer nor hide an answer.

## Lanes

A probe is a workgroup, a lane a ray. The stand-in from the radiance cache was gathered by lane 0 while the others waited; each lane now
answers one cell of it, and lane 0 adds the answers in the order in which it visited the cells itself. A first version let each lane sum its
part: the same sum in another order, and the last bit that differed moved 43 texels of the third-person sample's reference picture, by way of a
ray that grazes an edge. Lanes share 8 floats each where they shared more, and
the trace of 32 rays is compiled for 32 lanes, not 64 of which half are idle: shared memory is what limits how many probes a
card has in flight.

## Numbering the adaptive probes

A frame keeps the first so many candidates in the order of cells, as the host does, whatever order the device's threads run in. One
workgroup used to read every cell for that. Now the placement counts candidates per group of 64 cells, one short pass adds the counts up, and a third
gives each candidate its number.

## Half resolution

The budget could already halve the grid (`TracingResolution`), but only after a frame had been too dear. A world can now say so from the start.
The probes, the rays and the caches are the same; only what each pixel reads of them is worked out for a quarter of
the pixels. It is the one change here that moves pixels, so it is a setting, off by default. A game that sets its
GI's quality at run time through the engine's table keeps what the world chose.

## Not chosen

- **Fewer rays, or probes further apart.** Small gains (the wave ends with its slowest lane), and a loss everywhere.
- **Shorter rays.** 0.1 ms.
- **Holding authored worlds to `budget_ms`.** The levers would change the picture whenever another program loads the card. Left as it is: the
  measured cost is not fed back in an authored world.
