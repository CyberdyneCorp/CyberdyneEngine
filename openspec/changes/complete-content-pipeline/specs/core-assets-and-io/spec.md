## ADDED Requirements

### Requirement: Dependencies load as their parent's variant
When an asset loaded for a platform variant declares dependencies, the asset system SHALL load each
dependency as that same variant, on the first load and on a reload. A cook writes every entry under
the variant it cooks for, so a dependency loaded as any other variant would match no entry and be
served as a placeholder.

#### Scenario: A desktop material's texture loads as desktop
- **WHEN** a package holds a material and its texture, both cooked for `desktop`, and the material
  is loaded for `desktop`
- **THEN** the texture SHALL be resident as the `desktop` variant and no placeholder SHALL be served

### Requirement: An importer's output directory is loadable as it is
The asset system SHALL be able to mount a directory of cooked assets as the importer writes them
(`<id>.cyasset`) and serve each at the path a load reads, read-only, so an imported asset loads, and
reloads after a re-import, without a packaging step.

#### Scenario: An imported asset loads and reloads from the cooked directory
- **WHEN** an asset is imported into a cooked directory that is mounted, loaded, and imported again
  with new content
- **THEN** the load SHALL return the imported payload and the reload SHALL replace it in place
