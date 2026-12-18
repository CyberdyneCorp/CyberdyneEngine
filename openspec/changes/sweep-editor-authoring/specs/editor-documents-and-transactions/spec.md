## ADDED Requirements

### Requirement: Components are authored by the schema's names
Any component type a world's schema declares SHALL be attachable to an entity, removable from it,
and its fields settable, through commands that name the component and field as the schema names
them — the same commands for the interface, the palette and an agent. Each SHALL be one undoable
transaction. A new component's fields SHALL start at their zero value. A field's value SHALL be
read from text against the field's declared kind and refused, with the expected form named, when it
does not fit. A component the engine reads by name from the world itself, such as
`ScriptBehaviour`, SHALL be declared by the world on first use.

#### Scenario: A behaviour is attached to an entity
- **WHEN** an author adds `ScriptBehaviour` to an entity of a world that did not declare it, and
  sets its `class`
- **THEN** the world SHALL declare it, the entity SHALL carry it, the save SHALL write it, and a
  second editor SHALL reopen the world and write the same bytes

#### Scenario: Removal is undone exactly
- **WHEN** a component is removed and the removal is undone
- **THEN** the component SHALL return with the values it had
