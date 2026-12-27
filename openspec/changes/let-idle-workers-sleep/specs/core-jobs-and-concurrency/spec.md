# Spec Delta

## ADDED Requirements

### Requirement: An idle worker sleeps until there is a task

A worker with no task to run SHALL sleep, after a bounded time awake far shorter than a frame, and
SHALL be woken by the submission of a task. It SHALL NOT go through other participants' queues while
no task is ready. A wake SHALL NOT be missed, so that the length of the sleep is never what a task
waits for.

#### Scenario: A game that gives its workers nothing
- **WHEN** a job system runs with no task submitted
- **THEN** its workers make no attempt to take a task from one another, and use no measurable
  processor time

#### Scenario: A task for sleeping workers
- **WHEN** a task is submitted while every worker sleeps, and the submitting thread does not wait on
  it
- **THEN** a worker wakes and runs it at once, not when its sleep runs out
