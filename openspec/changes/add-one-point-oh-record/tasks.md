# Tasks

- [x] Add `docs/roadmap/deferrals.toml` and the validation in `tools/roadmap/one_zero.py`. It refuses missing parts, a schedule as reason, a date as condition, unknown requirements and owners, a re-entry rung that cannot take the deferral, a deferral recorded below M11.e, and duplicates.
- [x] Add `just roadmap-one-zero check`, which names each capability that is neither Complete nor validly deferred and each requirement not answered at 1.0. Make it the body of `m11e:one-point-oh-record`.
- [x] Generate `docs/roadmap/1.0-record.md`. Validate the register and check the document is current in `just roadmap-status`, and regenerate it with `--write-lists`. Point `m11e:one-point-oh-record-states-what-it-is-not` at it.
- [x] Validate the register in `m11e:every-deferral-carries-its-three-parts`.
- [x] Let `requirements.py --all` audit every row. Regression case: red on the old code, which refused `--all`.
- [x] Record the `xr-support` and `ml-inference` deferrals decided by `implement-m13-after-one-point-oh`, and re-point their seven exemptions to `m13`.
- [x] Point `m11e:xr-prerequisites-still-pass` at `render.xr_prerequisites` (3 of 3 cases pass on build/dev), and record the half-open frame-timing seam in `xr-support`'s deferral. Prove the criterion against a built tree.
- [x] Selftest fixtures: a Working undeferred row is named; a deferral missing its re-entry point is refused; a requirement with no mapping is named; a fully closed fixture passes. Mutation proofs are in `evidence/falsification.txt`, and the three changed criteria are re-proven in `falsifiability.toml`.
- [x] Update `tools/roadmap/README.md`, `docs/roadmap/risks.md` and M11.e's task 6.4.
