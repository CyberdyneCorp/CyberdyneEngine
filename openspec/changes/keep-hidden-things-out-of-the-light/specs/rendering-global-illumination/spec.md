## ADDED Requirements

### Requirement: The GI of a played world holds what the picture draws
The global illumination of an authored world that plays SHALL be made of the objects and the lights that the frame it lights
draws, decided by the frame's own list of hidden nodes and by nothing else. An object or a light that is in the list, and all it
would add to the caches, SHALL be out of the GI from that frame on, and in it from the frame that draws it. Coming, going
and moving SHALL be applied in place, without a rebuild, unless what has been drawn has outgrown the distance light is
followed over: then the GI SHALL be what it would be had it been built over all of that. The picture SHALL be a function of what has been drawn: nothing
that is hidden SHALL change it, by its place, its size, its light, its number or its count, in the frame or in a later
one. The history of the light that a thing threw SHALL be dropped where it threw it in the frame that no longer draws it.

#### Scenario: Two worlds that differ in what is hidden
- **WHEN** two worlds in which only hidden objects and lights differ are drawn over many frames with the GI on
- **THEN** every frame of one SHALL be the other's to the byte, also while a unit walks into sight and out of it, and
  after it has gone different ways in the two

#### Scenario: A thing goes out of sight
- **WHEN** a lamp or an object that the GI held is hidden
- **THEN** the light it gave SHALL be gone from the picture, and no ray, card or distance of the GI SHALL find it

#### Scenario: A thing is seen again
- **WHEN** an object that was hidden is drawn again, where it was or elsewhere
- **THEN** the GI SHALL hold it where it is drawn, without a rebuild

#### Scenario: The world grows
- **WHEN** something is drawn far beyond everything drawn so far
- **THEN** the GI SHALL light it as one built with it from the start would

### Requirement: A running game keeps what it said of the GI
The settings, object classes and emission rules a game sets while it runs SHALL stay in force while its world is followed, until the
world's document itself says something else. What a game says of an object SHALL hold when the object goes out of the picture and comes back. A call
that names an object that is hidden SHALL be answered as it would be if the object were in sight.

#### Scenario: A game lowers the quality
- **WHEN** a game sets the GI's settings, an object's class and an emission rule, and the world goes on
- **THEN** each SHALL be as the game set it in every later frame

#### Scenario: A hidden lamp is switched off
- **WHEN** a game switches off a lamp that the player's side does not see, and the side sees it later
- **THEN** the call SHALL succeed, and the lamp SHALL be off when it is seen
