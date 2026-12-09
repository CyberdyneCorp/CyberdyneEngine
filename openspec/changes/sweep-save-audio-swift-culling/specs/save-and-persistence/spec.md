## MODIFIED Requirements

### Requirement: The save journal
Persistent change MAY be recorded incrementally in a **journal** appended as change occurs, with a
base checkpoint periodically **compacted** from base plus journal.

Journalling SHALL allow frequent, cheap capture without rewriting a full save, and SHALL be the
mechanism shared with the editor's transaction journal and crash recovery where a project uses it.

Compaction SHALL be atomic and SHALL leave the previous base valid until it completes.

#### Scenario: Frequent capture is cheap
- **WHEN** checkpoints are taken often
- **THEN** each SHALL append changes rather than rewriting the full state

#### Scenario: Compaction is safe
- **WHEN** compaction is interrupted at any of its writes
- **THEN** the previous base and journal SHALL remain loadable, and what loads SHALL carry every
  journalled change, from the previous base and its journal or from the completed new base
