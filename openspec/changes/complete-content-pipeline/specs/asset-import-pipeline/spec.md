## ADDED Requirements

### Requirement: Packaging is a build node with a declared plan
Packaging SHALL run as a node of the content build graph, so an unchanged input set is served from
the build cache and an edit re-packages only what changed. The node SHALL write one package per
chunk its rule produces and SHALL fail, naming both ends, when a root or a dependency was never
cooked. Under the scene rule each scene's package SHALL hold the scene's whole dependency closure;
under the folder and manifest rules each asset SHALL be placed in exactly one package, and a package
SHALL record in its manifest the packages it depends on.

#### Scenario: An edit to one level re-packages that level alone
- **WHEN** content reached only by level B changes and the build runs again
- **THEN** level A's package SHALL be byte-identical to the previous build's, and the content
  manifest diff SHALL carry level B's package and not level A's

#### Scenario: A dependency that was never cooked fails the node
- **WHEN** a packaged asset declares a dependency that no cooked package holds
- **THEN** packaging SHALL fail and name the missing asset
