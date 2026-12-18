# Spec Delta

## ADDED Requirements

### Requirement: An in-process lockstep follower may run beside the issuer
A host that runs a lockstep verification follower in its own process MAY advance the follower's
tick concurrently with the issuer's. The follower SHALL first receive the commands the issuer
committed for that tick. The two sessions SHALL share no other state, and every tick's state hash,
the digest and the disagreement count SHALL equal those of the serial order.

#### Scenario: The follower runs as a job
- **WHEN** the follower's tick runs on a job worker while the issuer's runs on the caller
- **THEN** both sessions SHALL end with the digests the serial adapter produces, and no tick SHALL disagree
