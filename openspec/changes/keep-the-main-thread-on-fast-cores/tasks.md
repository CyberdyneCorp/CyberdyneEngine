# Tasks

## 1. The platform layer

- [x] 1.1 Read and choose the fast cores (`core_classes.h`), with unit tests on written-out machines
- [x] 1.2 Place a thread on Linux, Windows and macOS (`thread_placement.h`), and leave a restricted process as it is
- [x] 1.3 Give every other thread the machine back on Linux
- [x] 1.4 Step aside when the fast cores are crowded

## 2. The games

- [x] 2.1 The play host and the RTS place their thread when they draw, and report it
- [x] 2.2 `--any-core`, `--fast-cores`, `fast_cores` in a packaged game's settings and in `project.json`

## 3. Close

- [x] 3.1 Measure before and after, with the fast cores crowded, and the editor's runtime (`evidence/frame-times.txt`)
- [x] 3.2 Each test seen failing with its fault put back (`evidence/faults.txt`)
- [x] 3.3 The guides and the READMEs
- [ ] 3.4 Run it on Windows and macOS
