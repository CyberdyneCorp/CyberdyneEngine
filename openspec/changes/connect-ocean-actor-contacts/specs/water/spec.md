## ADDED Requirements

### Requirement: Actor water contact presentation
The contact tracker SHALL consume the authoritative water query without changing it. It SHALL expose dry-to-wet entry and keep trail segments within one water body.

#### Scenario: A wet actor moves between different bodies
- **WHEN** successive contact points belong to different bodies
- **THEN** no wake joins the points across that boundary
