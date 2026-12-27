# thirdparty-dependencies

## MODIFIED Requirements

### Requirement: Dependency policy
A third-party dependency SHALL be adopted only when it satisfies all of:

1. **The problem is not differentiating.** Solving it better than the existing library would not
   make the engine meaningfully better.
2. **The library is mature and maintained**, with a track record in shipped software.
3. **The licence is permissive** — MIT, BSD, Apache 2.0, Zlib, or equivalent. Copyleft licences
   (GPL, LGPL for static linking) SHALL NOT be adopted for runtime code. A licence that is copyleft
   by file and asks nothing of the program that links it (MPL-2.0) MAY be accepted, by the project's
   owner, for an optional dependency of a feature that is off by default; the manifest SHALL state
   the exception and the acceptance. Eigen, which ONNX Runtime brings, is the one accepted.
4. **It can be isolated** behind an engine-owned interface, so it is replaceable.
5. **Its cost is bounded** — build time, binary size, and transitive dependencies are acceptable.

A dependency SHALL be rejected when the engine's requirements would force it far from its intended
use, or when its API would leak into engine headers.

The policy SHALL be applied to the manifest by a check that runs on every pull request. Each entry
SHALL state the area it is for, how mature it is, what it costs, and the OpenSpec change that
evaluated it. A runtime dependency under GPL, LGPL or AGPL SHALL be refused whatever it states; any
other licence outside the permissive set SHALL state why it is acceptable.

#### Scenario: Dependency is isolated
- **WHEN** a library is adopted
- **THEN** its types SHALL NOT appear in any engine header outside its backend module, so it can
  be replaced without touching consumers

#### Scenario: Copyleft is rejected
- **WHEN** a candidate library is GPL-licensed
- **THEN** it SHALL be rejected for runtime code, since it would impose obligations on games built
  with the engine

#### Scenario: File-level copyleft stays optional
- **WHEN** a library under MPL-2.0 is proposed for runtime code as a dependency that is not optional
- **THEN** it SHALL be rejected, whatever exception its entry states

#### Scenario: New dependency is a reviewed decision
- **WHEN** a change adds a dependency
- **THEN** it SHALL go through the OpenSpec change flow recording the evaluation against these
  criteria

#### Scenario: What the engine builds itself is not integrated
- **WHEN** a manifest entry is for an area the engine builds itself
- **THEN** the check SHALL refuse it, naming the area and what a library there would have to replace
