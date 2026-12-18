# Tasks

## 1. The toolchain pin on every leg that builds Swift

- [x] 1.1 `cy_swift_module.py --probe` compares the toolchain with `swift_pin_version`; exit 3 under `CY_SWIFT_PIN_ENFORCE=1`, a warning otherwise
- [x] 1.2 `bindings/swift/CMakeLists.txt` makes exit 3 a configure error; `--probe-package` registers `integration.swift_package`, `--probe` the module suites
- [x] 1.3 Windows: Swift run without a shell; game modules declined by `--probe`
- [x] 1.4 `just ci-swift-install` (swift.org tarball, signature verified) on linux-arm64; compnerd/gha-setup-swift on Windows; `CY_SWIFT_PIN_ENFORCE` for every job
- [x] 1.5 `check_workflows.py`: an arm64 job without the install and a Windows install of another version are refused; selftest fixtures
- [x] 1.6 `test_recipes.py`: the enforced and unenforced probe, and the Windows probe and command
- [ ] 1.7 CI green on all four legs with the package's `swift test` on Windows

## 2. Exports in the editor (ABI 1.22)

- [x] 2.1 `CyExportDesc`, the vtable entries and the interface entries; generators and the ABI gate
- [x] 2.2 CyberdyneKit fills the descriptions and the get/set thunks
- [x] 2.3 `BehaviourRuntime::exports`, `get_export`, `set_export`; `unit.abi` cases
- [x] 2.4 The editor runtime applies authored overrides through `set_export`
- [x] 2.5 `script.behaviour.exports` and `integration.editor_window_behaviour_exports` over a Swift module: list, override, save, load, Play
- [x] 2.6 The Rust editor: `script.set-export`, `script.clear-export`, the inspector's Add Component control

## 3. A static shipping build

- [x] 3.1 `BehaviourRuntime::load_static`; `reload` refused for a static image
- [x] 3.2 The driver's `--static-archive`; a C++ test linking a Swift archive and running its behaviours

## 4. Record

- [x] 4.1 Coverage entries, the deferral, the 1.0 record, docs, mutation proofs
