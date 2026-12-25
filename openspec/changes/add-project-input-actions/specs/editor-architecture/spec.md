# editor-architecture Spec Delta

## ADDED Requirements

### Requirement: Input actions are edited in the editor
The editor SHALL add, rename and remove a project's input actions and bind them to controls, with a key bound
by pressing it. Each edit SHALL be one undoable command that scripts and agents can invoke, SHALL change only
the lines it is about, and SHALL count from the next Play without restarting the editor.

#### Scenario: A key that is also a shortcut
- **WHEN** a key bound to an editor command is pressed while a binding waits for one
- **THEN** the binding SHALL take it and the command SHALL NOT run

#### Scenario: Two actions on one key
- **WHEN** two actions of one context are bound to the same control
- **THEN** the editor SHALL show the control and both actions

#### Scenario: A renamed action
- **WHEN** an action is renamed
- **THEN** its bindings and its identity SHALL be kept, and undo SHALL restore the name

#### Scenario: A control the host keeps
- **WHEN** a binding is asked for on a control the host reserves
- **THEN** the editor SHALL refuse it and say what the control does
