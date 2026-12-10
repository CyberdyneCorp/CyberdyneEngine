# Tasks

## 1. Toolchains and the mobile leg (implement-m11e-ship 1.1, 1.3–1.5)

- [x] 1.1 Add `cmake/toolchains/linux-aarch64.cmake` and document every target's toolchain in `cmake/toolchains/README.md`
- [x] 1.2 Add the `linux-arm64` target to `just/targets.toml`; build and test it through `--platform` into its own tree, under qemu
- [x] 1.3 Make the Swift probe decline on a cross toolchain, so no host-arch module lands beside target binaries
- [x] 1.4 Add the `cross-linux-arm64` CI job and the `cross-compile` gate
- [x] 1.5 Run `mobile.yml` on every pull request, add the `mobile` gate, and refuse a filtered pull_request trigger on a permanent gate's job
- [x] 1.6 Derive the iOS dependency set (`tools/deps/mobile_set.py`) and check the README's table in `maintenance-deps-check`
- [x] 1.7 Name Android's rung (M13) in the modules diagnostic and the targets table

## 2. Toolchain pins

- [x] 2.1 Declare the Swift pin in `deps/host-tools.toml`, held to the justfile by `check_host_tool_pins`
- [x] 2.2 Probe `toolchain` entries in `just env-doctor` and report a mismatch with the pin and the correction
- [x] 2.3 Fake a mismatched `rustc` and `swiftc` in `tools/ci/test_env_doctor.py`
- [x] 2.4 Prove the editor builds without the engine build (`tools/ci/test_editor_isolation.py`, run by `just build-editor-check`)

## 3. Proof and record

- [ ] 3.1 Mutation proofs in `evidence/falsification.txt` for every mapping this change adds
- [ ] 3.2 Map the answered requirements in `tools/roadmap/requirements-coverage.toml`
