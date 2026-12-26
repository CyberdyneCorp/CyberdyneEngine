# swift-scripting Spec Delta

## ADDED Requirements

### Requirement: Swift sends a group in one call
`NavAgent.move(_:to:spacing:)` SHALL send every agent it is given with one call of the C ABI.

#### Scenario: Three agents
- **WHEN** a behaviour orders three agents to one point
- **THEN** the engine SHALL receive one order naming the three
