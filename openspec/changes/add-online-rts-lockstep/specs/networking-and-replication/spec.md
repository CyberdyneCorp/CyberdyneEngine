## ADDED Requirements

### Requirement: Online lockstep match
The engine SHALL run a lockstep session between machines as a MATCH over the secure transport: a
lobby of slots, each playing a team, that a host opens and peers join, refusing a joiner whose
build, platform, architecture or content differs from the host's, a full lobby by name, and a
running match unless the joiner holds a dropped slot's token. Every peer SHALL send its commands to
the host, and the host SHALL close a tick only once every participant has declared it complete,
then send every peer the tick's commands in one order; a peer SHALL simulate only closed ticks.
Turns and closed ticks SHALL each repeat what the receiver has not acknowledged, so that a lost
datagram is covered by the next rather than by a retransmission. The host SHALL keep the turn delay
at what the slowest participant's round trip and jitter need, within declared bounds, and announce
each change as an event at a future tick; no peer SHALL issue a command for a tick it already
declared complete. The host SHALL time only a participant the next tick is waiting on, and drop it
after a declared deadline, recording the decision; the dropped slot's units SHALL stand, or under a
declared rule be played by the host's game. A dropped player SHALL be able to return with its token
and re-simulate the match from its frames. A pause SHALL take effect on every peer at the same tick.
Every exchange interval every peer SHALL publish its state's hierarchical hash; the host SHALL judge
the hashes by majority and narrow a divergence to the entity and field that differ by walking the
diverging peer's tree one node at a time, and SHALL send every peer the report with both values.
The host SHALL refuse a command the application's rule does not let its slot give.

#### Scenario: In step at a bad round trip
- **WHEN** two peers, and separately four, play a minute-long battle at a 150 ms round trip with 5 %
  loss and reordering
- **THEN** every peer ends in one digest, equal to the digest of a session that played no network
  and was fed the match's command log, and the match runs at its tick rate

#### Scenario: A divergence is named
- **WHEN** one point of health is taken from one unit on one peer
- **THEN** the next hash exchange detects it and the report names that unit, its combat component
  and its health field, with the two values, on every peer

#### Scenario: A silent peer is dropped within a bound
- **WHEN** a peer stops sending in the middle of a match
- **THEN** the others stall for no longer than the drop deadline and a crossing, the drop is an
  event at a tick every peer meets, and the slot gives no command after it

#### Scenario: A forged order is refused
- **WHEN** a client submits an order for a unit another slot owns, bypassing its own game
- **THEN** the host refuses it, counts it, and no peer runs it
