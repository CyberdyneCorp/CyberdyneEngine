## Decision

Use the flat plan built by `criteria.build_plan` for M11.e. It already owns ordering,
inheritance from earlier green gates and deduplication. Filtering milestone filenames
by order alone would admit earlier milestones whose gates have not joined the permanent
set, creating a second interpretation of the ledger.

This check still judges whether a tier criterion belongs to the plan, not whether each
platform ran it successfully. The milestone execution remains the authority on execution
results. A narrower set of evaluators does not move a capability's tier or add a deferral.
