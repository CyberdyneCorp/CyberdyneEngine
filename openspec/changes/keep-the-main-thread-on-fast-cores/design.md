# Design

## What it is worth

`evidence/frame-times.txt`, an i9-12900K that was building other work throughout, runs interleaved.

| | pairs | p99 lower when placed | median p99, left alone and placed |
|---|---|---|---|
| samples/12-rts, the march | 15 | 13 | 10.5 and 7.4 ms |
| samples/13-rts-api, the stress battle | 19 | 7 | 13.7 and 14.9 ms |
| the battle beside a build's sixteen threads | 10 | 5 | 16.1 and 15.8 ms |

That machine was busy with other work. With nothing else running (`evidence/frame-times.txt`, 9) the march's p99 is 7.9
and 6.9 ms, lower in 8 pairs of 12, and the battle's 13.7 and 13.6 ms, lower in 5 of 8: little or nothing. So it is
worth having for the player who runs something beside the game, and costs nothing measurable otherwise.

The march gains. The battle does not, and may lose a little; why is not known. The median frame is the
same in all. A good part of what the march was losing was its own idle job workers, which
`let-idle-workers-sleep` puts right: with it the march left alone has a p99 of 7 to 22 ms with a median of 10.5, and had 14 to
19 ms before.

## Which cores are fast

Reading is per system and thin; choosing is one pure function over what was read
(`cy/core/platform/core_classes.h`), tested on machines written out by hand.

| System | Read | Ranks |
|---|---|---|
| Linux | `/sys/devices/cpu_core/cpus`, else `cpu_capacity`, else the highest frequency | a class, or speeds |
| Windows | `EfficiencyClass` from `GetSystemCpuSetInformation` | classes |
| macOS | `hw.nperflevels` | only whether there are two kinds |

Where the system names a class the highest is taken. Speeds are a scale: the fast cores are those above
its widest gap, which has to be at least 25 %. An i9-12900K's kinds are 31 % apart, and the favoured
cores of one kind under 10 %. A phone's single prime core is never taken alone: the next kind joins it.

## The means

| System | Means | Can the thread leave? |
|---|---|---|
| Linux | `sched_setaffinity`, all fast cores | no |
| Windows | `SetThreadSelectedCpuSets` | yes, the scheduler's choice |
| macOS | user-interactive quality of service | yes |

Linux has no weaker means that works on a desktop: a utilisation clamp is read only where cores have
capacities, which today's hybrid desktops do not report.

## Crowded fast cores

An affinity cannot be left, so the first version was worse than nothing where something else was kept to
the same cores. With sixteen busy threads held on the fast cores, 547 of 1 250 frames were late, against
17 with the thread left to the system.

The kernel counts how long a thread was ready and had no processor. In a game undisturbed that is at most
0.1 % of the time; with the fast cores crowded, 44 %. The placement reads it four times a second, and when
it is over 10 % gives the thread the machine back for ten seconds, then twenty, up to 160, until a stay of
a minute. In the same test 3, 3 and 4 frames are late then, against 5, 0 and 0 with no placement.

## The other threads

On Linux a thread starts with its maker's affinity. Free is the default:

- the thread is placed last, when workers and the device exist;
- the C library's default thread attributes carry the whole machine, so a thread made later without
  attributes of its own has it from its first instruction;
- a look at the process's threads once a second (18 us) frees the rest: audio, driver, SDL.

A packaged game with the sound on has 37 threads: the main one on 0-15, the other 36 on 0-23.

## When nothing is changed

One kind of core; no information; fewer than two fast cores; an affinity narrower than the machine
(`taskset`, Process Lasso, a launcher); a container; a processor quota on the process's cgroup. Headless
runs and tests are not placed: they are held to digests and not to frame times. Placed or not, the digest
of a march and of a battle are the same (`evidence/frame-times.txt`).

## The editor's runtime is left alone

It draws the same viewport as fast either way (same file), and shares the machine with the editor.

## Limits

- A program the game starts inherits the game's cores on Linux.
- A thread that chooses exactly the fast cores after the main thread was placed is freed as if it had
  inherited them.
- A container is recognised by what its runtime leaves behind. Flatpak's counts as one.
- Windows and macOS have not been run, or compiled, for this change.
