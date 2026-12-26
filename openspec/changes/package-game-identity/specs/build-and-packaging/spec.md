# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world carries its project's identity
A package of a project's world SHALL be named by that project's declared name, version and icon: the artefact,
the executable, the window's title and icon, the desktop's menu entry, and the folder its player's settings,
saves and cache are kept in. The name, the folder and the version SHALL be in the signed manifest, and the icon
SHALL be content it covers.

What the project does not declare SHALL have a default: the sample's name, the engine's version, and no icon.

#### Scenario: A project with a name and an icon
- **WHEN** a world is packaged whose project declares the name `My Game`, a version and an icon
- **THEN** the executable SHALL be `my-game`, the window SHALL show `My Game` and that icon, and the player's
  files SHALL be under `My Game` in the user's directories

#### Scenario: Nothing declared
- **WHEN** the project declares no name, version or icon
- **THEN** the world SHALL be packaged under the defaults, and SHALL start

#### Scenario: A desktop without window icons
- **WHEN** the desktop does not take the window's icon
- **THEN** the game SHALL start without it, and SHALL say what the desktop answered

### Requirement: An identity a game cannot carry is refused when packaging
The packager SHALL refuse a declared name that cannot be a file's name on every desktop, a version that is not
one, and an icon that is not a square PNG of a supported size inside the project or does not decode. The
refusal SHALL say which member it is and why, and SHALL come before any artefact is written.

#### Scenario: A name no file can have
- **WHEN** a project is named `Half: Life`
- **THEN** packaging SHALL stop, naming the manifest, the name and the character

#### Scenario: A damaged icon
- **WHEN** the declared icon is cut short
- **THEN** packaging SHALL stop and name the file
