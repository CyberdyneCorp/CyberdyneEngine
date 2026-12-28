# Design

## What it cost

`evidence/idle-workers.txt`, an i9-12900K, `-O3`, 23 workers, old and new interleaved on a machine
that was also building (load 20 to 25).

| | before | after |
|---|---|---|
| no jobs at all: cores used by the workers | 8.5 | 0.004 |
| looks through another's queues, a second | 22 to 26 million | none |
| a 7 ms frame ending in 8 jobs of 200 us: cores used by the workers | 9.0 | 0.2 |
| the same fixed work on the main thread | 5.76 ms | 4.92 ms |
| the whole frame, median and p99 | 6.26 and 10.27 ms | 5.53 and 6.21 ms |
| the wait for the 8 jobs, median | 504 us | 588 us |

The last row is the price: a sleeping worker takes some tens of microseconds to wake, where one that
never slept did not. The frame gains ten times as much from the main thread's core running faster.
With three workers the same holds, and less of it.

`throughput.cpp`'s waves of jobs take as long as before (10.7 against 10.9 ms; 5.8 against 5.8 ms).
Its efficiencies read lower because they divide by the serial time, which fell from 112.6 to 94.5 ms.
An empty task costs 382 ns against 348 ns. All four thresholds hold as they were recorded.

In a game, samples/12-rts's march of 1 500 frames: 125 to 219 seconds of processor time before, 11 to 14
after; the median frame 6.6 to 8.7 ms before, 5.4 to 6.1 after; its p99 14 to 19 ms before, 7 to 11 after.

## No wake is missed

A submission raises `ready_count` and then reads `waiters`. A worker raises `waiters` and then reads
`ready_count`. Both are sequentially consistent, so one of them sees the other. When it is the
submission, it takes and lets go the idle lock before it notifies: the worker holds that lock from
its look at `ready_count` until it is asleep, so the notification comes before the look or after the
sleep has begun, never between them.

The lock is taken only when somebody sleeps. Without it, one job at a time given to one worker whose
sleep was made five seconds long missed 2 wakes in 210 000. With it, none in 812 000.

The sleep keeps a bound, a tenth of a second, so that a mistake here would be a slow frame and not a
hang.

## Tried and left out

- **Staying awake longer** (2 000 looks, about a millisecond). Up to ten cores again in short
  frames, and the main thread slower by up to a half.
- **Counting the workers that are already looking, and waking no more than are needed.** Submitting
  is cheaper (4 us against 15 us for eight jobs) but the batch ends later, because each worker wakes
  the next.
- **A cache line each for the counters.** No difference that could be measured.
