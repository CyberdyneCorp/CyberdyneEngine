## ADDED Requirements

### Requirement: Sealed save scopes are verified by hash before they are opened
A save SHALL be able to seal the chunks of chosen scopes with authenticated encryption from `core/crypto`,
compressing before sealing. A sealed chunk SHALL be named and verified by the content hash of its
stored bytes, and SHALL be checked against that hash before it is opened even when hashing on load
is otherwise disabled. An altered sealed chunk SHALL therefore fail as a corrupt chunk named by its
hash. A sealed chunk whose hash matches and which does not open under the key the load was given
SHALL fail as a structured key refusal, restoring nothing. An unchanged sealed region SHALL seal to
the same bytes, so an incremental save does not rewrite it.

#### Scenario: A confidential scope round-trips
- **WHEN** a save with sealed scopes is committed and loaded with its key
- **THEN** every sealed chunk SHALL be stored sealed, no plaintext encoding SHALL appear in the
  store, and the load SHALL restore the state written

#### Scenario: A tampered sealed chunk is corruption, not a key problem
- **WHEN** a byte of a sealed chunk is changed
- **THEN** the load SHALL fail as a corrupt chunk naming that chunk's hash

#### Scenario: Another key is refused
- **WHEN** an intact sealed save is loaded with a different key or none
- **THEN** the load SHALL fail as a key refusal and SHALL restore nothing
