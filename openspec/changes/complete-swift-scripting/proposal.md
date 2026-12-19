# swift-scripting: the toolchain pin on every Swift leg, `swift test` on Windows, inspector exports, and a static shipping build

## Why

Three of `swift-scripting`'s requirements were still answered by an `exempt:m11e` that 1.0 cannot
carry.

- **Build and packaging.** The Swift pin (`swift_pin_version`, 6.0.3) was held only on install
  steps. The linux-arm64 image ships its own Swift, so that leg built every game module with 6.4.3
  on green runs (run 50234944920, `build linux-arm64`: "Swift bindings: Swift version 6.4.3"), and
  Windows installed nothing because `swift-actions/setup-swift@v2` crashes on the Node 24 runtime.
  Only a development configuration existed: a module is always a shared library opened with
  `dlopen`, so a shipping build could not register its behaviours without a dynamic load.
- **Generated overlay.** The layout tests ran on Linux and macOS, never on Windows.
- **Behaviour programming model.** No editor surface listed a behaviour's `@Export` properties with
  their types and constraints, and the editor's runtime applied an authored override by forging
  CyberdyneKit's private state-blob format in C++.

## What changes

- **The pin, enforced where every Swift build starts.** `cy_swift_module.py --probe` compares the
  toolchain with the pin; with `CY_SWIFT_PIN_ENFORCE=1` (set for every CI job) another version is
  exit 3 and a configure error. linux-arm64 installs the pin from swift.org's signed tarball
  (`just ci-swift-install`); Windows installs it with compnerd/gha-setup-swift, a composite action.
  `tools/ci/check_workflows.py` holds both installs to the pin.
- **Windows runs the package's tests.** `--probe-package` registers `integration.swift_package`
  (`swift test`: the overlay's layout tests among them) on Windows; `--probe` declines game modules
  there, which are shared libraries named `lib<target>.so` that no one has ported to DLLs.
- **ABI 1.22: a behaviour describes its exports.** `CyExportDesc` and four `CyBehaviourVTable`
  entries (`export_count`, `exports`, `get_export`, `set_export`); `behaviour_export_count` and
  `behaviour_export` in the interface table, so an embedding editor reads a type's exports with
  their types and range constraints. CyberdyneKit fills them from the class's `@Export`s.
- **C++ runtime.** `BehaviourRuntime::exports`, `get_export` and `set_export` by name, refusing a
  value of the wrong type or outside its range. The editor runtime applies an authored override
  through `set_export` instead of forging a blob.
- **Editor backend.** `script.behaviour.exports` lists a named behaviour's exports with their kinds
  and ranges, from the hosted runtime's loaded module (or, outside Play, the project's latest
  build). In the Rust editor, `script.set-export` and `script.clear-export` write and remove an
  override as a field of one entity's `ScriptBehaviour`, refusing a value outside the reported
  range; the world file saves and loads it. The inspector gains an Add Component control over
  `scene.add-component`.
- **A static shipping build.** `BehaviourRuntime::load_static` brings a module up from its entry
  function, with no library opened, and refuses `reload`. The driver builds a game package as a
  static archive plus a link response file (`--static-archive`); a C++ test links one and runs its
  behaviours.
- Coverage: "Behaviour programming model" and "Build and packaging" answered; "Generated overlay"
  joins the existing deferral for its `async` half only, which is what the "Concurrency rules"
  re-entry adds (no ABI entry is asynchronous yet).

## Impact

`swift-scripting`, `native-abi` (ABI 1.22), the CI workflow, the editor backend and editor.
Mutation proofs: `evidence/falsification.txt`.
