## ADDED Requirements

### Requirement: Character prediction reconciled by input sequence
An online action game's local player SHALL be predicted by applying each of its inputs to its own
character controller the moment the input is issued, through the same character step the server
applies, and the input and the state it produced SHALL be kept until the server acknowledges them.
The server SHALL report to the owner only, in every snapshot, the sequence of the last of its inputs
applied and the state that produced. The client SHALL compare that state with its kept prediction
for the same sequence; within a tolerance nothing SHALL happen, and beyond it the client SHALL
restore the server's state and replay every later kept input through the same step. A teleport
the server makes SHALL be taken whole, replaying the kept inputs from where it put the player. The
character SHALL be corrected at once while what is drawn of it SHALL blend to the corrected place
over a short interval, except across a teleport. A jump SHALL be taken from the ground only, on
both ends, whatever the input claims.

#### Scenario: The prediction is the server's state
- **WHEN** a client walks, sprints, jumps and crouches into walls at a 100 or 200 ms round trip
  with 5 % loss and jitter, and nothing the client cannot know intervenes
- **THEN** its prediction for every input the server applied SHALL equal the server's state after
  that input within a micrometre, and the only corrections SHALL be for inputs the server never
  received

#### Scenario: The server intervenes
- **WHEN** the server holds a player still for a second and later teleports it
- **THEN** the client SHALL correct, and every input it issued after hearing of both SHALL be
  predicted where the server put it, with the drawn player never moving further in a frame than it
  walks plus a blended part of the correction

### Requirement: Inputs sent unreliably and redundantly
A client's inputs SHALL travel on an unreliable channel of their own, sequenced, each message
carrying every input the server has not acknowledged up to a bound. The server SHALL keep the newest
sequence heard from each peer, drop repeats, count inputs no message carried, and validate each
input's rate, order and timing apart from the peer's reliable commands. Each player's inputs SHALL
be applied one a fixed tick from a short queue, two while more than its bound wait. A client SHALL
label each input with the server tick it should arrive for — the tick heard plus a round trip, two
jitters and a margin — moving the label by at most one tick per input beyond the one each input
advances it, and never backwards.

#### Scenario: Loss costs no input
- **WHEN** one input a step is sent at 20 % loss each way
- **THEN** every input SHALL be applied once, in order, except those lost in every copy, which
  SHALL be counted, and the stream SHALL not stall behind a loss

### Requirement: Remote players drawn behind a delay
A client SHALL keep one frame per applied snapshot of every remote player's position, aim, capsule,
state and teleport count, and SHALL draw each at the server tick it has heard of less a configurable
delay, blended between the two frames either side, the short way round for angles, carried past the
newest frame for a bounded time and then held, and taken from the later frame across a teleport.
The estimate of the server's tick SHALL follow the freshest arrival and SHALL never move by more
than a tenth of a tick per snapshot. Every replicated avatar SHALL be in every snapshot, so a frame
for tick T holds the server's state at T.

#### Scenario: No snap
- **WHEN** a remote player paces at 4 m/s and the client draws it every frame at a 100 or 200 ms
  round trip with 20 ms of jitter and 5 % loss
- **THEN** no frame SHALL move it more than twice the distance it walks in one

### Requirement: Hitscan compensated to the shooter's view
Every input SHALL carry the view its client drew — the two snapshot ticks blended and the weight
between them — and the server SHALL test that input's shot against every player's capsule rewound to
exactly that view from a retained history of capsules, blended in integers by the same function the
client uses for its own test of the shot, and against the world as it is. A shot from a view older
than the shooter's round trip, jitter, the interpolation delay, the input margin and queue and the
window can explain SHALL hit no player and SHALL be counted. A shot's claimed origin further than a
bound from the shooter's eyes on the server SHALL be taken from the server's eyes. The capsule
history SHALL keep every recorded tick intact when a tick records more capsules than those before it.

#### Scenario: A hit on the shooter's screen is a hit on the server
- **WHEN** a client fires at a strafing player as its screen draws it, at a 100 or 200 ms round
  trip with 20 ms of jitter and 5 % loss
- **THEN** every shot that hit a player on the client SHALL hit the same player on the server, at
  the same distance

#### Scenario: Too old a view
- **WHEN** a shooter's view is older than the rewind window
- **THEN** the server SHALL hit no player with it and count the refusal

### Requirement: A listen server and its clients for an action game
The engine SHALL provide a session in which one player hosts and up to seven join, every player's
avatar a character controller and a replicated entity, the local player's the game's own entity on
every end. The capsule, the tick, the snapshot rate and the game's declared replicated fields SHALL
be part of the compatibility check, so a client that differs is refused by name before it receives
any state. The game's rules SHALL run on the host, reading the inputs applied at the last tick, and
SHALL reach the clients through replicated fields of the game's own components, declared by name,
and through events sent to one player or to all, reliable and in order. A match played twice from
the same seeds under the simulated network SHALL produce the same server state every tick.

#### Scenario: A match replays
- **WHEN** a two-client headless match — moving, shooting, scoring, announcing — runs twice from the
  same seeds at a 200 ms round trip with loss and jitter
- **THEN** the server's replicated digest SHALL be equal at every tick and the input logs equal

#### Scenario: Eight players
- **WHEN** seven clients and the host all move every tick
- **THEN** each client SHALL receive and send under 40 KB a second, and the cost of a server tick
  SHALL be reported
