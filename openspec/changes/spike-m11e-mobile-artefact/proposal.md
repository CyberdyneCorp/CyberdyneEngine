# Proposal

## Why

M11.e's first task is its risk spike: find out whether a hosted continuous-integration runner can
produce a mobile artefact at all, before anything else in the mobile scope is planned
(`docs/ROADMAP.md`, "M11.e — Ship"; `implement-m11e-ship` tasks 0.1–0.4). The iOS port and a
Metal sample already exist and have run on an iPhone 16, but only from a developer's Mac. No
workflow has cross-compiled, packaged or launched anything for a mobile target. So the exit
criterion *"A mobile artefact is produced by the continuous-integration matrix, or mobile is a
recorded deferral with a re-entry point"* had no evidence for either outcome.

## What Changes

- `samples/00-empty/ios/`: the empty project as an iOS application bundle. It contains the
  runtime and the iOS port and needs no Metal device. A `CADisplayLink` ticks the runtime for 120
  frames, then the runtime shuts down and the app prints a report.
- `just package-ios [simulator|device] [empty|ship]` (`tools/ship/package_ios.py`) cross-compiles
  the bundle and archives it, as an unsigned `.ipa` for a device or a zipped `.app` for the
  simulator. It then unpacks the archive and verifies its layout and every Mach-O slice's
  architecture and platform. A JSON report beside each archive records the sizes, the build time
  and the verified facts.
- `just package-ios-test` installs the simulator archive on an iPhone simulator, launches it
  headless and checks its report.
- `.github/workflows/mobile.yml` runs all three recipes on a hosted macOS runner and uploads the
  artefacts. It runs on every push to `main`, on `workflow_dispatch`, and on pull requests that
  touch the iOS port, its samples, the packager or the workflow. It is a separate workflow added
  next to `ci.yml`; `ci.yml` is not changed.
- `platform/ios/`: the user directories the iOS `Platform` returns now exist when they are
  returned. The sandbox does not create `Library/Application Support/`. The first launch on the
  runner therefore failed to create the runtime's trace there. The simulator launch is the
  regression test, and the sample reports `trace_bytes`.
- `just release-test` also runs the packager's verifier tests, which use fabricated bundles, so
  the `quality` job runs them on every pull request.
- The spike's answer is recorded in the roadmap, the risk register, `implement-m11e-ship`'s design
  §1 and tasks 0.x, and the `build-system-and-platforms` coverage notes. Android was assessed and
  recorded rather than built.

## Capabilities

### New Capabilities

- `ios-ci-artefact`: a hosted runner produces, verifies, launches and publishes an iOS artefact.

### Modified Capabilities

None. `build-system-and-platforms` keeps its requirements. Its coverage notes record the new
evidence and keep the existing exemptions, because the ARM64 Linux cross-compilation scenario and
the Shipping-per-platform CI legs are still not built.

## Impact

Adds a sample directory, a packaging tool and its tests, three `just` recipes and one workflow. It
fixes one iOS port function. No engine-layer source (`src/`), ABI or `ci.yml` job changes.
