# Spec Delta

## ADDED Requirements

### Requirement: A graph can follow submissions that have not completed
The render graph SHALL be able to execute a frame while earlier submissions are still running on
the device, without the host waiting for them. When a caller asks for this, every submit of the
graph SHALL wait on the device for the submissions made before it, on every queue. The first
barrier of every resource, imported or transient, SHALL name a source stage that chains to that
wait.

A graph executed without the request SHALL keep the plan it had: no wait, and no source stage on
a first use.

#### Scenario: A history image is still being written
- **WHEN** a frame that writes an imported image is submitted while the previous frame, which also wrote it, is still running
- **THEN** the image's first layout transition SHALL happen after the previous frame's work, ordered on the device
- **AND** the host SHALL NOT wait for the previous frame

#### Scenario: Two frames share the transient heap
- **WHEN** two frames in flight place their transients in the same memory
- **THEN** the second frame's first use of that memory SHALL happen after the first frame's last

### Requirement: Device timings are read from a completed frame
A feature that reports its device time SHALL read it from the newest frame that has completed. It
SHALL NOT reset or read a query pool that a frame in flight is still writing.

#### Scenario: The host is a frame ahead
- **WHEN** the host asks for a feature's device time while the last frame is still running
- **THEN** it SHALL be given the time of the frame before, or none if no frame has completed
