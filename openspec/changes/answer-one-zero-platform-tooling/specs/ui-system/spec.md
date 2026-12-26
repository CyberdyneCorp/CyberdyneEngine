## ADDED Requirements

### Requirement: Editing keys in a text field
A focused text field in a played game SHALL answer the keys a player's desktop edits text with:
Backspace and Delete, the arrows by letter and by word, selection with Shift, and the shortcuts for
select all, copy, cut, paste, undo and redo.

These SHALL be read from the platform's key stream and not from bindable actions, because they repeat
at the rate the player chose and a shortcut is the letter on the player's layout. Characters SHALL
still come only from the text stream. Typing and editing SHALL be applied in the order they happened.

#### Scenario: A typing mistake
- **WHEN** a player types a letter, presses Backspace, and types another within one frame
- **THEN** the field SHALL hold the second letter

#### Scenario: Another keyboard layout
- **WHEN** a player on a French layout holds Control and presses the key marked A
- **THEN** the field's text SHALL be selected

#### Scenario: AltGr types
- **WHEN** Control and Alt are held together with a letter
- **THEN** no shortcut SHALL run
