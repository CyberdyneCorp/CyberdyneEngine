## MODIFIED Requirements

### Requirement: Persistent identity
Saved references SHALL use **stable identities** — persistent entity identity, asset identity,
participant, team, type, and field identifiers — as required by `core-type-system` and
`world-partition-and-streaming`.

Runtime entity indices, memory addresses, pointers, and archetype positions SHALL NEVER be
serialised.

A reference whose target is not resident SHALL remain valid and resolve to a defined unresolved
state, not become invalid.

#### Scenario: A save survives repartitioning
- **WHEN** content is rebuilt with unchanged partition settings
- **THEN** saved references SHALL resolve to the same objects

#### Scenario: References into unloaded regions
- **WHEN** a quest refers to an entity in an unloaded region
- **THEN** the reference SHALL be preserved and resolvable when that region loads

#### Scenario: A reference saved in a scope fragment waits for its region
- **WHEN** a campaign-scope record holding a persistent reference is saved, and the save is loaded
  with the target's region unloaded
- **THEN** the reference read back out of the save SHALL resolve as not resident, naming the region,
  and SHALL resolve to the same object once that region streams in

### Requirement: Consistent snapshots and background writing
A save SHALL be taken from a **tick-consistent** view of authoritative state captured at a commit
boundary, and serialisation, compression, and writing SHALL proceed in the background while
simulation continues.

The main-thread cost of capturing that view SHALL be **bounded and budgeted**, and SHALL be achieved
by exploiting chunked storage — versioning or copy-on-write of the chunks that hold persistent state
— rather than by copying the world.

Presentation and derived data SHALL NOT be captured.

The simulation SHALL NOT be paused for the duration of a save.

#### Scenario: Saving does not stall the game
- **WHEN** a large save is produced
- **THEN** the capture SHALL be a bounded main-thread cost and the remainder SHALL happen in the
  background

#### Scenario: The snapshot is one moment
- **WHEN** state is captured
- **THEN** it SHALL correspond to one commit boundary, not to values read at different times

#### Scenario: A capture copies only changed regions
- **WHEN** a save is captured after a previous one, with a few regions changed in between
- **THEN** each region SHALL carry a version stamped by every change to its persistent state, the
  capture SHALL copy only the regions whose version moved and reuse the rest unread, and the
  capture's cost SHALL be reported against a budget the game sets

#### Scenario: A committed save clears only what it captured
- **WHEN** a region changes while a save is being written, and the save then commits
- **THEN** only the regions and fragments whose version still equals the captured one SHALL become
  clean, and the change made during the write SHALL stay dirty for the next save

### Requirement: The load pipeline
Loading SHALL proceed: read the manifest, validate compatibility, load profile and session scopes,
construct the session, load the persistent world index, begin world streaming, **apply persistent
deltas as cells activate**, restore participant and control state, and resume simulation.

The entire world SHALL NOT be instantiated before the player sees anything; loading SHALL use the
same streaming path as normal play.

Delta application SHALL occur during cell activation, so a region's authored content and its
persistent changes are combined once rather than instantiated and then corrected.

#### Scenario: Loading streams
- **WHEN** a save in a large world is loaded
- **THEN** initial regions SHALL stream in and play SHALL begin without instantiating the whole
  world

#### Scenario: Deltas apply on activation
- **WHEN** a region activates during load
- **THEN** its authored content and persistent deltas SHALL be combined during activation

#### Scenario: One driver runs the stages in order
- **WHEN** a game loads a save through the engine's load driver
- **THEN** the driver SHALL read the manifest and validate compatibility before reading a chunk,
  load the non-world scopes before the session is constructed, fill the world's persistence
  overlay with deltas rather than entities, hand activation to the normal streaming path, and
  restore participants only once the cells the game's sources need are activated

#### Scenario: A failed load names its stage
- **WHEN** a stage of the load fails
- **THEN** the driver SHALL report which stage, carry the structured load failure, and leave the
  world overlay and the ECS world as they were

### Requirement: Plugin-owned state
Saved records SHALL identify the **owning module or plugin** of the types they contain.

Loading a save whose required plugin is absent SHALL produce a structured error naming the plugin
and version, not a partial load.

Where a plugin is optional and policy permits, its state MAY be **preserved opaquely** so that
re-enabling it restores that state rather than having lost it.

#### Scenario: A missing plugin is named
- **WHEN** a save requires an absent plugin
- **THEN** the error SHALL name the plugin and its version rather than reporting corruption

#### Scenario: Optional state survives
- **WHEN** an optional plugin is disabled and later re-enabled
- **THEN** its preserved state SHALL be restored if policy allowed preservation

#### Scenario: Records name their plugin
- **WHEN** a record of a type a plugin owns is written
- **THEN** the chunk SHALL carry the owning plugin's name, version and optional flag beside that
  record, the manifest's plugin inventory SHALL be derived from those attributions, and a chunk with
  no attributed record SHALL be written at the first container format so its bytes are unchanged

### Requirement: Save performance and testing
Save capture on the main thread SHALL be bounded and budgeted, and the engine SHALL maintain a
**large-world save benchmark**: a world of over a million persistent objects with most regions
unloaded and tens of thousands of dirty records, producing an autosave with no world-wide load, no
full entity scan, and a bounded main-thread cost.

Testing SHALL include: **transactional tests** simulating failure after every write phase and
verifying the previous save remains valid; **fuzzing** with truncated chunks, corrupted hashes,
unknown fields, older schemas, missing plugins, and duplicate identities, all of which SHALL fail
diagnostically rather than crash; **migration tests** across schema chains; and **save-as-fixture**
tests that load a save and run for a period verifying no migration errors and no performance
regression.

Telemetry SHOULD record save failure rate, migration failure rate, and save duration, subject to the
project's privacy policy.

#### Scenario: The world size does not set the save cost
- **WHEN** the large-world benchmark runs
- **THEN** save cost SHALL scale with changes rather than with world size

#### Scenario: Malformed saves never crash
- **WHEN** fuzzed saves are loaded
- **THEN** each SHALL fail with a structured diagnostic

#### Scenario: A committed save plays on
- **WHEN** a frozen save committed to the repository, written by an older build against an older
  schema, is loaded and played for a period with autosaves, compactions and reloads
- **THEN** every record SHALL migrate with no migration failure, every reload SHALL equal the played
  state, and each autosave SHALL write one object per changed region and no more bytes than those
  regions' chunks
