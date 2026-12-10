# Proposal

## Why

`build-system-and-platforms` has been recorded at Seed since M0. M11.e's ledger expects it at
Complete (`m11e:roadmap-tiers`), `implement-m11e-ship` section 1 asks for the mobile toolchains and
the cross-compilation leg, and the 1.0 gate (`just roadmap-one-zero check`) names ten of its
requirements as exempted to M11.e. The approved build-or-defer triage (M11.e sweep) builds eight of
them and, in its lean variant, defers two to M14: *Build performance* (precompiled headers, unity
builds, build-time tracking) and *Dependency management*'s `CY_USE_SYSTEM_<NAME>` packaging path.
A row that carries a deferral cannot be recorded Complete, so the honest end state is the eight
answered and the row recorded with its deferral named.

What was missing, requirement by requirement, is in each exemption's note in
`tools/roadmap/requirements-coverage.toml`; the ones this change answers:

- *Cross-compilation and toolchains*: only the iOS toolchain files existed, and the `linux-arm64`
  CI leg is a native ARM64 runner, so nothing cross-compiled for a target whose host differs.
- *Swift toolchain integration* and *Rust toolchain integration*: the Swift pin lived only in the
  justfile, and `just env-doctor` had no branch for a toolchain entry, so a mismatched `rustc` or
  `swiftc` was never reported.
- `implement-m11e-ship` 1.5: the iOS leg ran only on pull requests that touched iOS paths, so a
  change to shared engine code that broke the iOS build merged green.

## What Changes

- `cmake/toolchains/linux-aarch64.cmake`, documented with every target's toolchain in
  `cmake/toolchains/README.md`. `just/targets.toml` gains the `linux-arm64` target with its
  toolchain file, and `just build-engine --platform linux-arm64` / `just test-unit --platform
  linux-arm64` configure with it into `build/<profile>-linux-arm64`; ctest runs the ARM64 binaries
  under qemu user-mode emulation. The Swift probe declines on that toolchain, so no host-arch Swift
  module lands beside ARM64 engine binaries.
- CI: a `cross-linux-arm64` job on an x86-64 runner builds the Profile configuration (Shipping's
  code without its link-time optimisation) through the toolchain file and runs the unit suites
  under emulation, with the per-case CPU budget scaled as under a sanitizer (permanent gate
  `cross-compile`).
  `mobile.yml` runs on every pull request (permanent gate `mobile`), and
  `tools/ci/check_workflows.py` refuses a permanent gate whose job a pull request can skip through a
  trigger filter.
- `tools/deps/mobile_set.py` derives the iOS ABI's dependency set from the manifest, the iOS preset
  and the feature defaults, and `just maintenance-deps-check` fails when the table in
  `cmake/toolchains/README.md` disagrees (task 1.4). The modules diagnostic and `just/targets.toml`
  name Android's rung (M13) rather than M11.e (task 1.3).
- `deps/host-tools.toml` declares the Swift toolchain pin beside Rust's; `just env-doctor` probes
  `rustc` and `swiftc` and reports a different version with the pin and the correction
  (`tools/ci/test_env_doctor.py` fakes both).

## Impact

- Specs: `build-system-and-platforms` (Cross-compilation and toolchains gains its CI scenario).
- Code: cmake/toolchains/, just/{build,test,ci,env,maintenance}.just, just/targets.toml,
  tools/workflow/targets.py, tools/deps/, tools/ci/, bindings/swift/tools/cy_swift_module.py,
  .github/workflows/{ci,mobile}.yml, tools/roadmap/gates.toml.
- Record: the row's requirement map; the tier is recorded once its remaining requirements are
  answered or deferred.
