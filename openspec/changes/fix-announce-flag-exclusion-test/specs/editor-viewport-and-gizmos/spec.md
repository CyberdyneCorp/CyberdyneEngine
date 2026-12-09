## ADDED Requirements

### Requirement: The shared-texture slot reservation is exclusive
When the runtime and the editor share a ring of images, the runtime SHALL NOT write into a slot
while the editor is reading it. Each side SHALL raise its own flag, the runtime's slot being
written or the editor's claim, and only then look at the other's. Both flags SHALL be sequentially
consistent, so that in any execution at least one side sees the other and backs off. Backing off
SHALL be harmless: the runtime drops the frame, and the editor shows the frame it already has.

The decision each side takes after raising its flag SHALL be one function, shared by the runtime,
the editor and the tests. The tests SHALL prove exclusion over every interleaving of the two sides'
steps. They SHALL also check it between two real threads, which no scheduling can fail on a correct
protocol. A test of this property SHALL NOT assert how the threads were scheduled.

#### Scenario: Every interleaving keeps the two sides apart
- **WHEN** the runtime and the editor contend for one slot, under each of the 20 interleavings of
  raising a flag, looking at the other's, and leaving
- **THEN** the two SHALL never both be inside the slot, and a side that runs before the other
  starts SHALL proceed

#### Scenario: A relaxed ordering is caught
- **WHEN** the flags' stores are relaxed from sequentially consistent to release
- **THEN** the two-thread case SHALL find a round in which both sides proceeded, and fail
