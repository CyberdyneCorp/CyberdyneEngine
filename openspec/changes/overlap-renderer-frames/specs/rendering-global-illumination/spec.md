# Spec Delta

## ADDED Requirements

### Requirement: The GI updates while the device still draws the last frame
The device GI SHALL support a host that updates and records a stated number of frames ahead of the
last one the device completed. What the host writes for a new frame SHALL NOT change what a frame
in flight reads. An update SHALL retire only the results of a frame that has completed.

A GI created for a host that waits for each frame SHALL write its buffers in place, as before.

The hardware tier's acceleration structures are written in place. Creating a GI frame that uses
them with a host running ahead SHALL be refused with an error that says so.

#### Scenario: The host updates the caches during a frame
- **WHEN** the host writes cards, probes or field bricks while the device draws the previous frame
- **THEN** the previous frame SHALL read what it was submitted with
- **AND** the next frame SHALL read the new values

### Requirement: The update budget is not spent twice on work in flight
A scheduler whose backend answers after more than one update SHALL rank a probe or a card that a
frame in flight is already updating behind every one that is not. If the probe or card changes
while it is in flight, its answer will be dropped, so it SHALL be due again at once.

#### Scenario: More probes are due than the budget covers
- **WHEN** an update chooses probes while an earlier choice is still being gathered on the device
- **THEN** it SHALL NOT choose a probe of the earlier choice while another probe is waiting

#### Scenario: A probe is invalidated in flight
- **WHEN** a probe is invalidated while the device gathers it
- **THEN** the next update SHALL be free to choose it on its priority alone
