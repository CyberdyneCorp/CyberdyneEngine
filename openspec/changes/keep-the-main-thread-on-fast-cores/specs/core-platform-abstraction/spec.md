# Spec Delta

## ADDED Requirements

### Requirement: The main thread of a drawing game runs on fast cores

On a processor with more than one kind of core, a game that draws SHALL have its main thread kept
on, or preferred on, the fast cores, by the gentlest means its operating system has for that. It
SHALL be given the whole set of them and never a single core. The kinds SHALL be read from the
operating system: the core classes it names, or the cores' own speeds where it names none.

Nothing SHALL be changed where there is one kind of core, where the machine does not say, or where
the process was already restricted: an affinity it was started with, a container, a processor quota.
No thread SHALL be given a processor its process was not given.

The player, by an argument, and the project, by a setting, SHALL be able to turn it off. The run's
report SHALL say in one line what was done, or why nothing was. A run that draws nothing SHALL NOT
place its thread unless asked to, and placing it SHALL NOT change what a run computes.

#### Scenario: A hybrid processor
- **WHEN** a game that draws starts on a processor with fast and slow cores
- **THEN** its main thread may run on every fast core and on no slow one, or prefers them where the
  system only takes a preference, and its report names the cores

#### Scenario: Started with cores of its own
- **WHEN** the same game is started by a launcher that gave it some of the processors
- **THEN** its affinity is the one it was given, and the report says it was restricted

#### Scenario: One kind of core
- **WHEN** every core is of the same kind, or their kinds cannot be read
- **THEN** no thread is placed, and the report says why

### Requirement: Placing the main thread confines no other thread

A thread that inherits the main thread's cores by accident of being started from it SHALL be given
back every processor the process had: job workers, the audio device's thread, the graphics driver's
and any library's. A thread that had chosen cores of its own SHALL keep them.

#### Scenario: A thread started by the placed thread
- **WHEN** the main thread, once placed, starts a thread, with the C library's default attributes or
  with its own
- **THEN** that thread may run on every processor the process had, from its first instruction in the
  first case and within about a second in the second
