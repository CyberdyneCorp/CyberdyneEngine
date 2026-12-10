# Design — online play

## One step on both ends

The server applies each player's inputs one a tick, each one fixed step of `apply_input()`: the
stance, then the character controller's move, a jump only from the ground. The client's prediction
is the same function over the same character type, so replaying the inputs the server applied from
the state it reported — position, velocity, ground, capsule height, sent to the owner only — lands
where the server did. The acknowledgement names the input's SEQUENCE, not a server tick: late
inputs and two landing in one tick change nothing about the state after input `k`.

## Inputs travel unreliably, redundantly, and wait in a queue

A reliable, ordered command channel holds every later input behind a lost one for a retransmission,
and the player stands still on every screen. Inputs go instead on their own unreliable channel,
each message carrying every unacknowledged input up to four; the server keeps the newest sequence
per peer, drops repeats and counts what no message carried. On the server each player's inputs
wait in a short queue and are applied one a tick (two while more than two wait), so bunched
arrival is not bunched motion. Reliable commands and sequenced inputs are ordered each within
itself, never against each other.

## What a client draws, and the view a shot carries

A frame per snapshot holds every remote avatar's channels. The moment drawn is the server tick as
heard less the delay; the view is the bracket of two frames and a weight. The input carries the
view relative to its own tick (five bytes); the weight is quantised to 1/16384ths on both ends, up
to four intervals past the newest frame. Capsules are blended in integer micrometres by one
function, so the client's own hitscan and the server's rewind are the same arithmetic on the same
numbers — which needs the snapshot for tick T to hold the server's state at T: the session sets
every replication band to update every snapshot, and its budget is generous.

## Corrections are corrected at once and drawn blended

A reconciliation restores the character immediately; the session keeps the difference between
where it was drawn and where it now is and blends it out over a fifth of a second of the client's
own ticks. A teleport counter in the avatar marks a respawn: forced through the predictor, snapped,
never blended, and taken from the later frame by the interpolator.

## Swift's half

The C++ session knows players, capsules, inputs, shots and events; the game knows rules. A Swift
game declares which fields of its components replicate (built at run time into the `TypeInfo` a
schema compiles against, ids derived from names, bound by name), hosts or joins as the embedder
was launched to, submits intent, and on the host reads applied inputs and calls the lag-compensated
hitscan. The declaration, the capsule, the tick and the snapshot rate fold into the compatibility
scope's schema hash, so a client that differs is refused before it receives state.
