# Survive the hosted runner image's broken toolchain shim and apt source

## Why

main's push CI (run 49593903674) went red on two changes to GitHub's hosted runner images, neither
of them in this repository, and both would block every pull request:

- **`build linux-arm64`, "Diagnose the environment".** The arm64 image puts a `rustc` on PATH that
  cannot answer `rustc --version` (a rustup shim with no toolchain for `rust-toolchain.toml`'s pin).
  `_doctor-host-tools` assigned that pipeline's output under `set -euo pipefail`, so the failing
  command ended the whole doctor after the clang lines, with no report line for rust and a
  `generator frontend` problem that was not one. The same held for `swiftc`.
- **`identity and reflection` and every other Linux job, "Install ...".** The image lists
  packages.microsoft.com as an apt source; it answered 403 and apt reported the repository as "no
  longer signed", failing `apt-get update`. Nothing the build installs comes from that source.

## What changes

- **The doctor reports a toolchain that cannot answer.** A `rustc` or `swiftc` on PATH whose
  `--version` fails is a report line — `rustc is on PATH but \`rustc --version\` failed: <its first
  line>` — with the pin's correction, advisory because both toolchains are optional for the engine.
- **`just ci-apt-update`.** Every workflow step and recipe that refreshed apt's index now calls this
  recipe. It moves aside each file under `/etc/apt/sources.list.d` that names only hosts outside
  ubuntu.com (`tools/ci/apt_sources.py` chooses them), then runs `apt-get update` with its
  signature checks and exit status untouched, so a failure of the Ubuntu archives still fails the
  step.
- **`tools/ci/check_workflows.py` refuses a bare `apt-get update`** in a workflow, naming the recipe.

## Regression tests

- `tools/ci/test_env_doctor.py`: a `rustc`, and a `swiftc`, on PATH that exit 1 on `--version`. Both
  fail on the old recipe (the doctor exits 1 with no line for the toolchain).
- `tools/ci/check_workflows.py --selftest`: `sudo apt-get update` and `sudo apt update` are
  violations. The old `ci.yml` has twenty.
- `tools/ci/test_recipes.py`: the sources `ci-apt-update` sets aside, over a fixture of the image's
  layout — the archives behind `mirror+file:`, the Microsoft `.list`, the ports archive the cross job
  adds, a deb822 third-party file, a commented line and a mixed file.

All three run in `just ci-check`, which the `quality` job runs.
