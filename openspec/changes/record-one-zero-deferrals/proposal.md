# Record what the owner deferred past 1.0

## Why

`just roadmap-one-zero check` named 134 requirements between the tree and 1.0. The project's owner
read them and decided, on 2026-12-27, that nine things ship after it:

1. engine health monitoring
2. a ready-made CI container
3. patching of third-party libraries
4. Intel Mac and Windows ARM builds
5. deploy to device
6. optional paid middleware
7. a perceptual golden-image metric
8. scheduled benchmarks
9. precompiled Swift packages

The owner also accepted Eigen's MPL-2.0 licence for 1.0. `answer-one-zero-platform-tooling` had left
that open. Eigen comes with ONNX Runtime, an optional feature that is off by default.

A deferral that is not in `docs/roadmap/deferrals.toml` does not count, and a requirement that holds
more than what was deferred cannot be deferred whole without losing the rest.

## What changes

**Six requirements are deferred whole**, because what they lack is what was deferred:

| Capability | Requirement | Item |
|---|---|:-:|
| `diagnostics-profiling-and-crash` | Assertions and health | 1 |
| `thirdparty-dependencies` | Vendoring and patching | 3 |
| `core-platform-abstraction` | Supported platforms | 4 |
| `developer-workflow-and-just` | Cross-platform and cross-compilation | 5 |
| `thirdparty-dependencies` | Optional proprietary middleware | 6 |
| `audio` | Optional middleware backends | 6 |

**Five requirements are split.** The deferred clause becomes a requirement of its own, in the same
words, and what is left stays open for 1.0:

| Capability | Requirement, still open | Split off and deferred | Item |
|---|---|---|:-:|
| `developer-workflow-and-just` | Reproducible environments | Isolated build environments | 2 |
| `testing-and-quality` | Golden-image rendering tests | Perceptual image comparison | 7 |
| `testing-and-quality` | Performance benchmarks | Scheduled benchmark runs | 8 |
| `build-system-and-platforms` | Continuous integration | Continuous integration of the remaining desktop targets; Continuous integration of benchmarks | 4, 8 |
| `build-system-and-platforms` | Swift toolchain integration | Precompiled game Swift packages | 9 |

**Two Complete rows return to Working**, `testing-and-quality` and `developer-workflow-and-just`: a
Complete row cannot carry a deferral. M11.d's ledger expects them at Working and checks both halves
of the move. `core-platform-abstraction` and `thirdparty-dependencies` leave M11.e's exit tiers.
All four join M14's *Editor and tooling* group.

**MPL-2.0 has a rule.** The dependency policy accepts a licence that is copyleft by file for an
optional dependency only, by the owner's decision, and `tools/deps/policy.py` refuses it for any
other.

## Not in this change

Nothing else is deferred. Each half left open keeps its note in
`tools/roadmap/requirements-coverage.toml`, which says what would close it.

## Impact

- The 1.0 check names 128 requirements instead of 134.
- `docs/roadmap/1.0-record.md`, `open-debts.md` and `THIRD_PARTY.md` are generated again.
- The living text of `Continuous integration`, `Golden-image rendering tests` and `Dependency policy`
  takes in what `implement-m11e-ship`, `implement-m11d-desktop` and
  `answer-one-zero-platform-tooling` already changed in them, so that archiving in any order loses
  nothing.
