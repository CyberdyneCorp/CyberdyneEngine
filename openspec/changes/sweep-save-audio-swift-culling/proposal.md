# Proposal

## Why

`docs/ROADMAP.md` (M11.e) asks the sweep for "every remaining requirement, or an explicitly recorded
deferral with its re-entry point". Implement-m11e-ship task 6.2 names four rows the rungs above
predicted would arrive here: `save-and-persistence`, `audio`, `swift-scripting` and
`rendering-culling-and-lod`. The sweep reads each one clause by clause against the tree, with the bar
task 6.1a set. A mapping is done when deleting the behaviour its requirement names turns the named
case red, and only when that case observes the whole requirement.

Several mappings fell short of that bar. Their own notes said so, or the code did:

- `save-and-persistence`:
  - "The save journal" makes the journal the mechanism the editor's transaction journal shares, and
    nothing outside `src/save/` appends to it. No case interrupted a compaction, either.
  - "Storage backends" has no server-database backend.
- `audio`:
  - "Audio components and playback": `AudioEffectVolume` and `AcousticMaterialRef` do not exist,
    and no velocity feeds Doppler.
  - "Spatial audio": no HRTF, and one listener.
  - "Asynchronous acoustic simulation": nothing schedules it on the job system at a rate.
  - "Audio assets and streaming": no Opus or ADPCM.
  - "Timing and synchronisation": a scheduled voice starts at block granularity, not at its sample.
  - "Audio diagnostics": no per-bus or per-effect CPU time, and no debug view.
  - "Audio driver layer": its device-change case never changed the device's format, so a
    reinitialisation that kept the old rate and layout passed it.
  - "Thread-safe state handoff": nothing checked the callback's allocations.
- `swift-scripting`:
  - "CyberdyneKit package": Xcode and SourceKit-LSP are not exercised.
  - "Generated overlay": the layout tests run on Linux only, and no async wrapper exists.
  - "Behaviour programming model": no inspector for `@Export`.
  - "Declarative registration via macros": no diagnostic for a non-representable exported type.

## What Changes

- `integration.save_archive` gains "an interrupted compaction leaves the previous base and journal
  loadable". The write budget stops `compact()` at each of its writes in turn, and the journalled
  change must load every time. The walk must also reach a completed compaction.
- `unit.save`'s monolithic-blob case records a different value per scope, and requires each scope's
  chunk to decode to its own. Before this change all three scopes held the same value, so a writer
  that put every scope's state in every chunk passed (`evidence/regression.txt`).
- `integration.audio_mixer`:
  - Gains "a voice starting mid-mix activates a prepared slot and allocates nothing". The server
    runs over a `TrackingAllocator`, and its allocation count must not move across the blocks in
    which a voice starts and plays.
  - "the device changing keeps every playing voice" now moves the null device to 44.1 kHz mono
    before the change. The server must report the new rate and layout, and keep playing.
    `evidence/regression.txt` shows the old case passing with the format update deleted.
- `tools/roadmap/requirements-coverage.toml`: the requirements above become `exempt:m11e`. Each
  entry names what is built, the clause that is not, and the case that would replace the
  exemption. Notes for "Thread-safe state handoff" and "Bus graph" cite the cases that cover their
  other scenarios.
- The save-and-persistence spec sharpens "Compaction is safe" to "interrupted at any of its writes",
  which is what the new case checks.
- `evidence/mutate.py` deletes the behaviour behind every kept `test:` mapping of the four rows and
  records which named case went red in `evidence/falsification.txt`.

Tiers do not move:

- `rendering-culling-and-lod` stays Complete, now with a mutation proof of each of its nine
  mappings.
- The other three stay Working.

## Impact

- `src/save/tests/`, `src/servers/audio/tests/`.
- `tools/roadmap/requirements-coverage.toml`, `openspec/changes/implement-m11e-ship/tasks.md`.
- No ABI, schema or format change. No engine behaviour changes.
