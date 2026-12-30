# just/release.just — Release: version, changelog, artefacts, publication.
#
# The recipes are thin wrappers over tools/release/release.py. CMake and Cargo remain the build
# systems and cy_build remains the project package engine; this layer selects the public outputs,
# records their provenance and creates deterministic component archives.

# Report or set the engine and editor version together.
release-version *args:
    @python3 "{{root}}/tools/release/release.py" version {{args}}

# Assemble the changelog for a version from first-parent Git history.
release-changelog *args:
    @python3 "{{root}}/tools/release/release.py" changelog {{args}}

# Build and assemble versioned editor, runtime, SDK, tools and template archives for this platform.
release-artefacts *args:
    @python3 "{{root}}/tools/release/release.py" artifacts {{args}}

# Verify a release and print its draft GitHub publication; --execute requires --confirm v<version>.
release-publish *args:
    @python3 "{{root}}/tools/release/release.py" publish {{args}}

# Build a complete release in a temporary directory and verify its dry-run publication.
release-check:
    @python3 "{{root}}/tools/release/release.py" check

# The iOS artefact checks run here too: their bundles are fabricated, so they run on any host.
# Test release versioning, reproducible archives, verification, publication and iOS artefacts.
release-test:
    @python3 "{{root}}/tools/release/test_release.py"
    @python3 "{{root}}/tools/ship/test_package_ios.py"

# --- Distributable games (issue #87) --------------------------------------------------------------
#
# `just package <game> <target>` turns a played game into an artefact a person downloads: the
# executable, the libraries it loads that the target does not carry, its cooked content cut into
# chunks, a signed manifest listing every file, the licences, the version and the changelog
# `release-changelog` writes. tools/ship/package.py does the work and its docstring says what each
# target's artefact holds; docs/guides/shipping.md is the guide. The release profile is the default
# because that is what ships; `--profile dev` packages the tree a developer already has, and the
# manifest says which profile it was either way. A target is packaged on its own operating system:
# `macos` on a Mac, `windows` on Windows, and asking for another is refused by name.

# Package a game as a signed, self-contained artefact. Usage: just package <rts|fps|tps|ship|world|all> <linux|windows|macos|host> [--profile <p>] [--key <file>] [--out <dir>] [--project <dir> --world <file>]
package game target *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    # The release profile unless the arguments name another: a later --profile wins in _split.
    IFS=$'\t' read -r profile rest <<< "$(just _split --profile release {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    just build-engine --profile "${profile}"
    echo "==> package     {{game}}  target={{target}}  profile=${profile}"
    python3 tools/ship/package.py --game "{{game}}" --target "{{target}}" \
        --build-dir "${CY_BUILD_DIR:-build/${profile}}" ${rest}

# Author samples/17-authored-world's project again from its script, with the editor
author-sample-world *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile _rest <<< "$(just _split --profile dev {{args}})"
    just build-editor --profile "${profile}"
    python3 tools/ship/test_packaged_world.py --profile "${profile}" --update

# Draw README.md's and the fog guide's pictures of samples/17-authored-world's abbey, fog off and on
photograph-abbey *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile _rest <<< "$(just _split --profile dev {{args}})"
    just build-engine --profile "${profile}"
    python3 tools/ship/photograph_abbey.py --build-dir "build/${profile}"

# Draw the fog guide's picture of a lantern without a bloom and with one
photograph-bloom *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile _rest <<< "$(just _split --profile dev {{args}})"
    just build-engine --profile "${profile}"
    python3 tools/ship/photograph_bloom.py --build-dir "build/${profile}"

# Rewrite samples/17-authored-world/playable's world and export from its script, with an editor built
# first. Usage: just author-playable-world [--profile <name>]
#
# Rewrite samples/17-authored-world's playable world from its script. Usage: just author-playable-world [--profile <name>]
author-playable-world *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile _rest <<< "$(just _split --profile dev {{args}})"
    just build-editor --profile "${profile}"
    python3 tools/ship/test_playable_world.py --profile "${profile}" --update

# Rewrite samples/12-rts's two worlds, the map and the match, from the map's script, with an editor built
# first, and bake their navigation. Usage: just author-rts [--profile <name>]
#
# Rewrite samples/12-rts's worlds from their script. Usage: just author-rts [--profile <name>]
author-rts *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile _rest <<< "$(just _split --profile dev {{args}})"
    just build-editor --profile "${profile}"
    python3 tools/ship/test_rts_game.py --profile "${profile}" --update

# Every game this host built, packaged from the release profile into dist/releases/<version>/games,
# and refused when the tree is not the release profile.
# Package every game for this host as a release. Usage: just release-games [--key <file>]
release-games *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    version="$(python3 tools/release/release.py version | awk '/^engine/ { print $2 }')"
    just package all host --profile release --require-shipping --out "dist/releases/${version}/games" {{args}}

# smoke.ship_games by itself: each game this tree built, packaged, unpacked into a clean directory
# and launched there — its digests held to the build tree's, a tampered chunk refused, a crash
# reported. tools/ship/test_ship_games.py says what each act checks.
# Launch every packaged game from a clean directory. Usage: just package-test [--profile <p>]
package-test *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just build-engine --profile "${profile}"
    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    python3 tools/ship/test_ship_games.py --build-dir "${build_dir}" \
        --work "${build_dir}/tools/ship/ship-games" ${rest}

# --- Mobile artefacts (M11.e's risk spike) --------------------------------------------------------
#
# `just package-ios` cross-compiles an iOS application bundle on a Mac, archives it, unpacks the
# archive again and verifies what it holds: Info.plist names an executable that is there, and every
# Mach-O slice is arm64 built for the platform asked for. The device archive is an unsigned .ipa,
# because no identity is needed to produce one and a distributor re-signs it with theirs; the
# simulator archive is the zipped .app. tools/ship/package_ios.py says what each holds.
# .github/workflows/mobile.yml runs both recipes on a hosted runner and uploads what they make.

# Cross-compile and package an iOS bundle. Usage: just package-ios [simulator|device] [empty|ship] [--out <dir>]
package-ios target="simulator" sample="empty" *args="":
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    python3 tools/ship/package_ios.py package --target "{{target}}" --sample "{{sample}}" \
        --jobs "$(just _jobs)" {{args}}

# Launch a packaged empty iOS sample on a simulator and check its report. Usage: just package-ios-test [<artefact.zip>]
package-ios-test artefact="":
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    artefact="{{artefact}}"
    if [ -z "${artefact}" ]; then
        artefact="$(ls -t dist/ios/CyberdyneEmpty-*-iossimulator-*.zip 2>/dev/null | head -n 1 || true)"
    fi
    if [ -z "${artefact}" ]; then
        echo "package-ios-test: no simulator artefact; run 'just package-ios simulator' first" >&2
        exit 2
    fi
    python3 tools/ship/package_ios.py launch --artefact "${artefact}"

# Print every iOS artefact report as Markdown, and add it to a workflow run's summary when in one.
package-ios-summary:
    @python3 "{{root}}/tools/ship/package_ios.py" summary
