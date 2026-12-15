## Why

The 1.0 audit accepts tier criteria from every milestone file, including M12–M14. A
recorded Complete capability can therefore pass this part of the audit even though its
only tier check is not in the M11.e closing run.

## What Changes

- Count Complete tier checks from the actual M11.e execution plan.
- Prove that a check available only in a future or not-yet-inherited ledger cannot close a row.
- Keep the status record, deferrals and milestone gate states unchanged.

## Impact

- Affected specification: delivery-roadmap.
- Affected code: the roadmap audit and its self-tests. No engine, release or CI workflow changes.
