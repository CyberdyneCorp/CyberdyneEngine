## ADDED Requirements

### Requirement: A played game is heard and keeps its player's settings
A game played under the desktop play host SHALL sound on the platform's output device, with a
master, a music and an effects volume, and SHALL keep what its player chose — the look's
sensitivity and inverted Y, the volumes, full screen and the window's size, and their rebindings —
in a versioned per-user file read at the next start. A device that is missing or lost SHALL leave
the game running on the null backend until one opens again. A settings file that does not read, or
is of another version, SHALL leave the game on its defaults with the reason logged and SHALL never
stop it starting; a save SHALL replace the file atomically. Headless and scripted runs SHALL keep
the null backend and read no settings unless asked, so their reports and digests are unchanged.

#### Scenario: A rebinding made in one run is active in the next
- **WHEN** a played run applies a rebinding and ends, and the next run starts with only the settings
- **THEN** the rebound control SHALL perform the action in the next run and the authored one SHALL not

#### Scenario: A sensitivity set in the menu is the next run's look
- **WHEN** the player drags the menu's sensitivity up and resumes, and the next run moves the mouse
- **THEN** the camera SHALL turn by the game's sensitivity times the saved one

#### Scenario: A corrupt settings file is the defaults
- **WHEN** the settings file holds a value its key cannot take
- **THEN** the game SHALL start on its defaults, log the line, and set the file aside

#### Scenario: A save cut short leaves the old file
- **WHEN** a save stops after any prefix of the new file
- **THEN** the old file SHALL be whole and SHALL load as it was

#### Scenario: A lost device falls back and recovers
- **WHEN** the output device stops underneath the game and later opens again
- **THEN** the null backend SHALL mix meanwhile and the device SHALL sound the game again

#### Scenario: The game's sound reaches a device's own thread
- **WHEN** a game is played on miniaudio's null device
- **THEN** that device's thread SHALL pull the game's mix, at the player's bus volume
