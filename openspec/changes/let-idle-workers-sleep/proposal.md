# Proposal

## Why

A job worker with nothing to do kept working at finding that out. It went through every other
participant's queues 64 times, taking a lock for each, slept one millisecond at most, and began
again. On an i9-12900K with 23 workers and no jobs at all, that is 24 million looks a second and
eight and a half cores, in an optimised build. The thread that had work ran slower for it: the same
work took 5.8 ms beside the idle workers and 4.9 ms without them.

## What Changes

- A worker looks through the queues only when a task is ready to be taken.
- It stays awake for some twenty microseconds, so that a second wave of jobs finds it up, and then
  sleeps until it is woken.
- The wake can no longer be missed, which is what the one-millisecond sleep was there to bound.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `core-jobs-and-concurrency`: an idle worker sleeps until there is a task.

## Impact

`src/core/jobs`. No interface changes, and no scheduling order does. A batch of a few short jobs
given to sleeping workers waits up to 90 us longer for them to wake; the frame around it is shorter.
