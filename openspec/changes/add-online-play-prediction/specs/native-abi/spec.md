## ADDED Requirements

### Requirement: Online play through the ABI
ABI 1.19 SHALL append `net_launch`, `net_replicate`, `net_host`, `net_join`, `net_leave`,
`net_status`, `net_players`, `net_submit`, `net_input`, `net_hitscan`, `net_send`, `net_events` and
`net_control`, with `CyNetPlayer`, `CyNetLaunch`, `CyNetField`, `CyNetSessionDesc`, `CyNetStatus`,
`CyNetPlayerInfo`, `CyNetInput`, `CyNetShot`, `CyNetHit`, `CyNetEvent` and `CyNetControl`. Declaring
replicated fields, hosting, joining and leaving SHALL be configuration (`[N]`), and replication SHALL
be refused once a session exists; submitting the local player's input, reading another's applied
input, a shot and a control SHALL be a fixed step's (`[F]`); the status, the players, the events
and sending an event SHALL answer anywhere. While the tick is a resimulation `net_submit`,
`net_send` and `net_control` SHALL answer `CY_RESULT_OK` and do nothing. A client SHALL test its own
player's shots only. Without a session bound every entry SHALL answer `CY_RESULT_UNAVAILABLE`. The
Swift overlay SHALL expose the entries through CyberdyneKit's `Network`.

#### Scenario: Two games play through the table
- **WHEN** one module hosts and another joins through the table, each declaring the same replicated
  component, and the joined one fires at the host
- **THEN** the shot SHALL hit the host on the client's own test and on the host's lag-compensated
  test at the same distance, the host's write to the replicated component SHALL reach the client's
  entity for the host, and the host's event SHALL reach the client

#### Scenario: Another capsule is refused
- **WHEN** a client joins with the same components and a different capsule height
- **THEN** its status SHALL report the join refused for its components
