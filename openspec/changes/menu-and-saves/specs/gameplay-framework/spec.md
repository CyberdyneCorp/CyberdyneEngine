# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: The strategy game begins with its menu
The strategy game SHALL begin with a title from which a match is begun against the opponent that was picked, the last save is gone
on with, a save is loaded, the settings are changed, and the game is ended, by the mouse alone or the keyboard alone. The
map behind it SHALL stand still. A way to begin with a match SHALL be kept for tests.

#### Scenario: A new match
- **WHEN** the player picks a level and New match
- **THEN** the match SHALL be the one that a game started without the menu plays against that opponent

#### Scenario: In the editor
- **WHEN** the author plays the map in the editor
- **THEN** the menu SHALL work, Quit SHALL say how to leave Play, and nothing SHALL be saved

#### Scenario: A map without a menu
- **WHEN** a map has a match and no menu, and the player begins it again at its end
- **THEN** the match SHALL begin again against the opponent that was picked, and no way to a menu SHALL be offered

### Requirement: The strategy game can be paused
Escape SHALL let go of a plan in hand, and otherwise pause the match. While it is paused nothing of the match SHALL
change, whatever is pressed, and it SHALL go on as one that was never paused.

#### Scenario: Orders in the pause
- **WHEN** the player clicks the map and presses the keys of orders and groups in the pause, and resumes
- **THEN** the match SHALL be the one in which none of that was pressed

### Requirement: A match of the strategy game can be saved and gone on with
The player SHALL be able to save a match to one of several slots and load it. The game SHALL save it by itself now and then
and when the player leaves it. Each save SHALL show its date, the opponent's level and the time played. A match that is
gone on with SHALL be the match that was never left. Whatever would lose a match or write over a save SHALL ask first.

#### Scenario: The same match
- **WHEN** a match is saved, and goes on in the same game and in one started anew from the save
- **THEN** the two SHALL be the same in every value some hundred ticks later

#### Scenario: A file that is no save
- **WHEN** a file in a slot is foreign, cut off, damaged, of another version or of another map
- **THEN** the game SHALL say so in words, and no match SHALL begin or be lost by it

#### Scenario: The window is closed
- **WHEN** the player closes the window in a match, paused or not
- **THEN** the match SHALL be saved as it is when the player leaves it by the menu

#### Scenario: Saved by itself
- **WHEN** the autosave is written during a match
- **THEN** the match SHALL be the one that has no autosave
