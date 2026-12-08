# Tasks

## 1. Evidence that observes its requirement

- [x] 1.1 Interrupt a compaction at each of its writes and require the journalled change to load
- [x] 1.2 Count the audio server's allocations across the blocks in which a voice starts and plays
- [x] 1.3 Change the null device's rate and layout before `device_changed()` and require the mixer to take both on
- [x] 1.4 Give each persistence scope its own value in the monolithic-blob case, so a chunk carrying another scope's state fails

## 2. Mutation proofs

- [x] 2.1 Write `evidence/mutate.py` with one mutation per kept `test:` mapping of the four rows
- [x] 2.2 Record the result in `evidence/falsification.txt`, and the old device-change and monolithic-blob cases surviving their mutations in `evidence/regression.txt`

## 3. The record

- [x] 3.1 Record every mapping whose case observes only part of its requirement as `exempt:m11e`, naming the clause and the case that replaces it
- [x] 3.2 Keep `rendering-culling-and-lod` Complete and the other three Working, and say so in implement-m11e-ship task 6.2
