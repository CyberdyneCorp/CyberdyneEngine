## 1. Models

- [x] `tools/content/make_rts_models.py`: seven CC0 archives, pinned by digest, to three units and four buildings in both colours, with `--check`
- [x] Provenance, digests and the row in `THIRD_PARTY.md`
- [x] `make_rts_kit.py` without what is replaced

## 2. The game

- [x] Both worlds with the new units and buildings; navigation baked and exports made again
- [x] `Motion.swift`: what a unit is seen to do follows from what it is at
- [x] `Fallen.swift`: a body for whoever falls
- [x] Saves of version 2
- [x] A match that is saved in any step can be gone on with
- [x] The plans and the arrow under the ground, where they are not baked into the navigation

## 3. Tests and records

- [x] `smoke.rts_looks`, in which a worker falls too, and which needs neither numpy nor Pillow
- [x] `smoke.rts_saves_any_step`; and `smoke.rts_save_files`, which is what `smoke.rts_saves` said of files that are refused
- [x] `smoke.rts_game_battle`, `smoke.rts_sound` and `smoke.rts_saves` as `evidence/falsification.txt` says
- [x] The worlds of one test share what was imported
- [x] Faults put back, in `evidence/falsification.txt`; costs, in `evidence/cost.txt`
- [x] README, guide and pictures

## 4. Not done here

- [ ] A run on Metal, D3D12 or arm64
- [ ] Levels of detail for a posed model
