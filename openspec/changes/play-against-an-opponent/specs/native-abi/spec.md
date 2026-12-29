# native-abi Spec Delta

## ADDED Requirements

### Requirement: Starting over and ending through the ABI
ABI 1.27 SHALL append `play_request`, by which a game asks its host to start its world over, or to end. It SHALL be
allowed in every phase. Starting over SHALL be done where the next fixed step would begin, and ending once the frame is
done; asking twice SHALL be the same as asking
once, and ending SHALL win over starting over. A host that cannot SHALL answer `CY_RESULT_UNAVAILABLE`, and a request
that is not one SHALL be refused with `CY_RESULT_INVALID_ARGUMENT`.

#### Scenario: In the middle of a step
- **WHEN** a behaviour asks to start over in its fixed step
- **THEN** the other behaviours SHALL have their step, and the world SHALL start over before the next one

#### Scenario: Ending the editor's Play
- **WHEN** a game asks to end while the editor plays it
- **THEN** the call SHALL return `CY_RESULT_UNAVAILABLE`, and Play SHALL go on
