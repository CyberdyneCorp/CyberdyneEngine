# Tasks

## 1. Evidence that observes its requirement

- [x] 1.1 Add the twenty-thousand-agent flow-field case with its measured bound to `integration.navigation_fields`
- [x] 1.2 Add the inherited-velocity case to `integration.physics_behaviour`, prove it red on the old controller, and fix the controller
- [x] 1.3 Point Flow fields, Fixed-step integration and Engine-owned physics interface at evidence that observes them

## 2. Mutation proofs

- [x] 2.1 Write `evidence/mutate.py` with one mutation per kept `test:` mapping and run it against the named case alone
- [x] 2.2 Record the result in `evidence/falsification.txt`; repair any mapping whose case survives

## 3. The record

- [x] 3.1 Record the seven requirements with an unbuilt clause as `exempt:m11e`, each naming the clause and the case that replaces it
- [x] 3.2 Keep both rows Working and say why in the roadmap and in implement-m11e-ship task 6.1b
- [x] 3.3 Update the navigation and physics module READMEs
