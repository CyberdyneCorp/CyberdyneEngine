# just/maintenance.just — Maintenance: clean, caches, dependency update.
#
# Destructive recipes here name exactly what they will remove and confirm before doing it, unless
# invoked with --yes for non-interactive use.
#
# THE THREE DEPENDENCY RECORDS, AND WHICH RECIPE OWNS WHICH. `thirdparty-dependencies` asks for one
# machine-readable manifest per kind of dependency, and there are three kinds:
#
#   deps/manifest.toml     code the build fetches and links. cmake/dependencies.cmake drives
#                          FetchContent from it.
#   deps/host-tools.toml   software the machine must already provide and the build never links: the
#                          reflection generator's C++ frontend, and the Rust toolchain.
#   deps/rust-crates.toml  the crates Cargo acquires for the editor, checked against
#                          editor/Cargo.lock.
#
# `maintenance-deps` regenerates THIRD_PARTY.md from all three and needs nothing installed.
# `maintenance-deps-rust` regenerates the third from the lockfile and needs cargo.
# `maintenance-deps-check` is the merge gate over all of it.

# What the tools leave beside a build tree, one component at a time: cleaning one never costs another
# its rebuild. The engine's own trees are `build-clean`'s, which asks Ninja, and `build-reap`'s.
#
#   editor    editor/target          Cargo's output for the editor workspace
#   swift     every .build/          SwiftPM's output for the bindings and the game modules
#   content   cooked/, .cookcache/   cooked assets and the cook's cache
#   dist      dist/                  packages this machine made
#   python    every __pycache__/     bytecode
#
# With no component it says what each would free and removes nothing. A path git tracks a file under
# is refused, whatever the table says.
#
# Remove what tools leave beside the build trees, by component. Usage: just maintenance-clean [editor|swift|content|dist|python]... [--yes]
maintenance-clean *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    assume_yes=""
    chosen=()
    for argument in {{args}}; do
        case "${argument}" in
            --yes | -y) assume_yes=yes ;;
            editor | swift | content | dist | python) chosen+=("${argument}") ;;
            *) echo "maintenance-clean: there is no component '${argument}'" >&2
               echo "  Components: editor swift content dist python. \`just build-clean\` removes a build tree." >&2
               exit 2 ;;
        esac
    done

    # A build tree is another recipe's to clean, and .git is nobody's.
    directories_named() {
        find . \( -path ./build -o -path ./.git -o -path ./editor/target \) -prune \
            -o -type d -name "$1" -prune -print
    }
    paths_of() {
        case "$1" in
            editor)  echo ./editor/target ;;
            swift)   directories_named .build ;;
            content) printf '%s\n' ./cooked ./.cookcache ;;
            dist)    echo ./dist ;;
            python)  directories_named __pycache__ ;;
        esac
    }
    report() {
        local path
        while IFS= read -r path; do
            [ ! -d "${path}" ] || printf '  %-8s %7s MB  %s\n' "$1" "$(du -sm "${path}" | cut -f1)" "${path}"
        done < <(paths_of "$1")
    }

    if [ "${#chosen[@]}" -eq 0 ]; then
        echo "maintenance-clean: name what to remove; nothing was removed."
        for component in editor swift content dist python; do
            report "${component}"
        done
        exit 0
    fi

    found=()
    echo "==> clean       ${chosen[*]}"
    for component in "${chosen[@]}"; do
        report "${component}"
        while IFS= read -r path; do
            [ -d "${path}" ] || continue
            if [ -n "$(git ls-files -- "${path}")" ]; then
                echo "maintenance-clean: ${path} holds files git tracks; refusing" >&2
                exit 1
            fi
            found+=("${path}")
        done < <(paths_of "${component}")
    done
    if [ "${#found[@]}" -eq 0 ]; then
        echo "maintenance-clean: nothing to remove"
        exit 0
    fi
    just _confirm "remove the ${#found[@]} directory(ies) listed above" "${assume_yes}"
    rm -rf -- "${found[@]}"
    echo "maintenance-clean: removed ${#found[@]} directory(ies)"

# Regenerate THIRD_PARTY.md from the three dependency records.
maintenance-deps:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    python3 tools/deps/attribution.py

# Regenerate deps/rust-crates.toml from editor/Cargo.lock. Needs cargo and a populated registry
# cache; run it after any change to the editor's dependencies, then `just maintenance-deps`.
#
# Regenerate deps/rust-crates.toml and THIRD_PARTY.md from editor/Cargo.lock.
maintenance-deps-rust:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    python3 tools/deps/rust_crates.py --sync
    python3 tools/deps/attribution.py

# Fail if THIRD_PARTY.md no longer matches the dependency records, or if a record no longer matches
# what the build acquires. Run by CI on every pull request.
#
# TWO CHECKS, AND THE SECOND IS WHY THE FIRST IS TRUSTWORTHY. Until M6 this recipe compared
# THIRD_PARTY.md against the two C and C++ manifests and nothing else, so it reported green through
# a milestone in which the editor acquired 386 undeclared Rust crates — the document was current for
# a dependency set that was no longer the one being built. attribution.py now reads
# deps/rust-crates.toml as well and refuses to publish it until it agrees with editor/Cargo.lock,
# so a crate Cargo acquires and nobody declared fails here.
#
# The selftest runs first, and it is the same arrangement as `quality-layers`: the gate's own
# failures are proved by fixtures rather than asserted, because a gate that has quietly stopped
# firing looks exactly like a tree with nothing wrong in it. It costs a fraction of a second.
#
# Fail if THIRD_PARTY.md or a dependency record is stale.
maintenance-deps-check:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    python3 tools/deps/selftest.py
    cmake -P tools/deps/test_fetch_depth.cmake
    python3 tools/deps/attribution.py --check
    python3 tools/deps/mobile_set.py --check

# Prove a disabled feature fetches, builds and links nothing. Configures twice; minutes on a cold cache.
maintenance-deps-test *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    python3 tools/deps/test_gating.py {{args}}
