## ADDED Requirements

### Requirement: Online lockstep through the ABI
ABI 1.19 SHALL append `net_match_status`, `net_match_slot`, `net_match_set_ready`,
`net_match_start`, `net_match_pause`, `net_match_desync`, `net_match_unit_owner` and
`net_match_leave`, with `CyNetMatchStatus`, `CyNetMatchSlot`, `CyNetDesyncReport`,
`CyNetMatchRole`, `CyNetMatchPhase`, `CyNetMatchEnd` and `CyNetSlotKind`. With no match bound every
entry SHALL answer `CY_RESULT_UNAVAILABLE`, so a game knows it is offline. Reading the status, a
slot, the report and a unit's owner SHALL be allowed in every phase; asking to be ready, to start,
to pause and to leave SHALL be refused in a fixed step. With a match bound, ABI 1.8's
`lockstep_order` SHALL submit the order to the match for a tick a turn delay ahead, and refuse with
`CY_RESULT_PERMISSION_DENIED` an order for a unit another slot owns. The Swift overlay SHALL expose
the entries through CyberdyneKit's `NetMatch`, whose `status` and `desync` are nil offline and while
there is no divergence.

#### Scenario: A game knows it is offline
- **WHEN** a game reads `NetMatch.status` in a host that bound no match
- **THEN** it SHALL get nil, and every other `NetMatch` call SHALL throw `.unavailable`

#### Scenario: An order for the enemy's unit
- **WHEN** an online game orders a unit another slot owns
- **THEN** `lockstep_order` SHALL answer `CY_RESULT_PERMISSION_DENIED` and submit nothing
