## ADDED Requirements

### Requirement: Deferrals are recorded as validated data
Every deferral SHALL be an entry in one register of structured data. The entry SHALL name the
capability and optionally the requirements of that capability it defers. It SHALL state what is
unmet, why, and the condition that brings it back, and SHALL name the rung it re-enters at, the
specification that owns it and the rung that recorded it. The register SHALL be validated on every
pull request. An entry SHALL be refused when:

- any of its three parts is missing;
- its reason is a schedule, or its condition is a date;
- it names a requirement the capability does not have;
- it re-enters at a rung that is not after the rung shipping 1.0, or that lacks a gate, a ledger or
  a change directory, or whose gate is green;
- it was recorded by a rung other than the one shipping 1.0.

A requirement answered by an exemption past 1.0 SHALL be named by a deferral that re-enters at the
same rung. The 1.0 record SHALL be generated from the status record and this register rather than
written by hand. The status recipe SHALL fail when the committed record differs from what they
produce.

#### Scenario: A deferral without its re-entry point
- **WHEN** a deferral in the register names no rung to re-enter at
- **THEN** the register SHALL be refused, naming the entry and the missing part

#### Scenario: A Working row with no deferral
- **WHEN** the 1.0 check reads a capability recorded Working that no deferral names
- **THEN** it SHALL fail, naming the capability and its tier

#### Scenario: A requirement with no mapping
- **WHEN** a requirement of any capability is answered by no test, gate, criterion or exemption
- **THEN** the 1.0 check SHALL fail, naming the capability and the requirement

#### Scenario: An exemption parked at the rung that ships 1.0
- **WHEN** a requirement is exempted to the rung that ships 1.0, or to an earlier one
- **THEN** the 1.0 check SHALL fail, naming it, because at 1.0 a requirement is answered or deferred
  past 1.0

#### Scenario: The record is stale
- **WHEN** the status record or the register changes and the 1.0 record is not regenerated
- **THEN** the status recipe SHALL fail, naming the document and the command that regenerates it
