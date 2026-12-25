# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world carries its sounds
Packaging a world SHALL carry the project's mixer and every cue and clip the world can play: those its
enabled audio sources name and, when the world runs behaviours, every cue of the project. Packaging the
same world twice SHALL give the same bytes.

#### Scenario: Only what can be played
- **WHEN** a world without behaviours has a source playing one of the project's two cues
- **THEN** the package SHALL hold the mixer, that cue and its clip, and not the other cue

#### Scenario: A sound that cannot be played
- **WHEN** a source's cue or clip is missing, is in a form a game does not play, or names a bus the mixer
  lacks
- **THEN** packaging SHALL fail, naming the source's object and the file

#### Scenario: A broken cue only a behaviour could play
- **WHEN** a world runs behaviours and a cue of its project has no clip
- **THEN** packaging SHALL fail, naming the cue and the clip
