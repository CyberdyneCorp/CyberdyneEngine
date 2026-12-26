# just/ci.just — Continuous integration: the workflows, and the checks that keep them honest.
#
# Continuous integration invokes the recipes a developer invokes, and nothing else. That is a
# requirement of `developer-workflow-and-just`, and "a continuous integration script that duplicates
# rather than invokes recipes" is on its list of forbidden patterns — a list whose every entry has
# to be checkable. This category holds the checks that make those two entries checkable.
#
# There is no `ci-run`. A job runs recipes from other categories; a category that ran jobs would be
# the duplication itself.

# Check the workflow itself: CI duplicates no recipe logic, and doctor diagnoses a broken environment.
ci-check *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    echo "==> rules       negative fixtures, so a rule that stopped firing is caught"
    python3 tools/ci/check_workflows.py --selftest
    echo "==> workflows   .github/workflows/"
    python3 tools/ci/check_workflows.py {{args}}
    echo "==> env-doctor  against deliberately broken environments"
    python3 tools/ci/test_env_doctor.py {{args}}
    echo "==> patterns    the forbidden workflow patterns, over the recipes and the documentation"
    python3 tools/workflow/check_patterns.py --selftest
    python3 tools/workflow/check_patterns.py
    echo "==> diagnostics a crashed program's report, packed and read back"
    python3 tools/trace/test_bundle.py
    echo "==> recipes     invariants a gate downstream of a recipe depends on"
    python3 tools/ci/test_recipes.py {{args}}
    python3 tools/ci/test_recipe_effects.py
    # M11.a section 4. The cross-leg comparator is the only thing between "two architectures agreed"
    # and a green tick over nothing: `m9:lockstep-cross-platform` was declared a gap rather than a
    # `where = "ci"` criterion precisely because a single-leg suite would have satisfied the latter.
    # Its refusals are checked here, with negative fixtures, for the same reason check_workflows'
    # are: a rule that stopped firing looks exactly like a tree with nothing wrong in it.
    echo "==> cross-leg   the digest comparator's refusals, against fixtures that must not pass"
    python3 tools/ci/test_cross_leg_digests.py {{args}}
    # And one layer up: the three criteria that job answers were word-greps until M11.a's gate read
    # them, so what checks them now RUNS the job's own comparison command against digests it wrote —
    # and, since the repair-2 gate showed that A COMMAND IS NOT A JOB, also evaluates every `if:`
    # between the trigger and the comparison, and runs the LEG's own publishing command to see
    # whether it routes the path its job uploads. THE REPAIR-3 GATE THEN SHOWED THAT A JOB IS NOT A
    # RUN, in one line: `continue-on-error: true` on the comparison step leaves the comparator
    # running, exiting 1 on a disagreement, and the job's conclusion SUCCESS — so the audit now also
    # asks whether a red anywhere in the chain reaches the pipeline at all. Its seventeen fixtures
    # are the dummy job the greps accepted, the repair-2 gate's three (`if: false` on the comparison
    # job, the publishing step deleted, that step replaced by an `echo`), the repair-3 gate's own
    # one-liner and the rest of its family (the comparison job forgiven, the publishing step
    # forgiven, `if-no-files-found` left at `warn`, forgiveness behind an unreadable expression), a
    # condition nobody can read, a publication with no comparison, a comparison that does not
    # `needs:` its publication, a one-leg matrix, a one-runner matrix, and a job that fails whatever
    # it is handed. Every one must be refused, and refused SAYING the thing it is about — a rule that
    # began refusing everything would otherwise read exactly like seventeen discriminating ones.
    echo "==> cross-leg   the audit behind m9:lockstep-cross-platform and two more, against a dummy job"
    python3 tools/ci/cross_leg_audit.py --selftest
    echo "==> cross-leg   the nightly ledger receives the publisher artifacts"
    python3 tools/ci/test_cross_leg_ledger.py

# List the jobs of every workflow and the recipes each one invokes. The gate set, from the source.
ci-jobs:
    @cd "{{root}}" && python3 tools/ci/check_workflows.py --list

# THE NIGHTLY LEDGER RAN THE HOSTED RUNNER OUT OF DISK. Twice, on 2026-10-13 and 2026-10-14, the
# `milestone` job's runner crashed with `No space left on device` after five hours and took the log
# with it. The ubuntu-24.04 image (20261004) has 145 GB on `/` with 87 GB free; a full ledger run
# builds trees totalling several times that, which `just roadmap-milestone --reclaim-builds` now
# deletes as their last user finishes (tools/roadmap/reclaim.py). The run still holds the default
# tree, two sanitizer trees and four profile trees at once, so this recipe also removes the SDKs the
# image preinstalls and nothing here uses — Android, .NET, Haskell, CodeQL, the image's own Docker
# images — and prints `df` before and after, so the next full disk is a number in the log.
#
# EVERY LINUX JOB THAT BUILDS OR UNPACKS A TREE RUNS IT TOO, since 2026-11-03. That afternoon about
# one hosted ubuntu job in seven died with `No space left on device` (the runner's own log write
# failing, so the job's log was lost), mostly while `ci-build-tree-unpack` held the 6.6 GB archive
# and the ~20 GB tree it expands to at once. The same commit passed on other runners, so the space
# a runner starts with varies. Freeing ~30 GB first costs a few minutes and removes that variance.
#
# CI only: it deletes system directories with sudo, and refuses to run anywhere GITHUB_ACTIONS is
# not `true`.
#
# Free the hosted runner's disk of the SDKs the image preinstalls. Usage: just ci-free-disk
ci-free-disk:
    #!/usr/bin/env bash
    set -euo pipefail
    if [ "${GITHUB_ACTIONS:-}" != "true" ]; then
        echo "ci-free-disk: refusing outside a GitHub-hosted runner (GITHUB_ACTIONS is not 'true'): it deletes system directories" >&2
        exit 2
    fi
    echo "==> before"
    df -h /
    if mountpoint -q /mnt 2>/dev/null; then
        df -h /mnt
    fi
    # The second group is what a sharded ledger's heaviest shards still lacked (four profile rows
    # beside the default tree, or four sanitizer trees): browsers, the JVMs, PowerShell, Boost and
    # the cloud CLIs, none of which any recipe here invokes.
    for sdk in /usr/local/lib/android /usr/share/dotnet /opt/ghc /usr/local/.ghcup \
               /opt/hostedtoolcache/CodeQL \
               /usr/local/share/boost /usr/local/share/powershell /usr/local/share/chromium \
               /usr/lib/jvm /opt/microsoft /opt/google /opt/az /usr/local/lib/heroku \
               /usr/local/julia*; do
        if [ -e "${sdk}" ]; then
            echo "==> remove      ${sdk}"
            sudo rm -rf "${sdk}"
        fi
    done
    if command -v docker > /dev/null; then
        echo "==> remove      the image's Docker images"
        sudo docker image prune --all --force > /dev/null || true
    fi
    echo "==> after"
    df -h /
    # A second disk, where the image has one, is the place a run can put what does not fit on `/`.
    if mountpoint -q /mnt 2>/dev/null; then
        df -h /mnt
    fi

# THE PACKAGE INDEX, WITHOUT THE IMAGE'S THIRD-PARTY SOURCES. Every package a workflow installs
# comes from the Ubuntu archives. The hosted image also ships third-party apt sources, and one of
# them broke every Linux job at once: run 49593903674 failed in `apt-get update` because
# packages.microsoft.com answered 403 for the source the image lists, which apt reports as "no
# longer signed". tools/ci/apt_sources.py names the files under /etc/apt/sources.list.d that point
# only at hosts outside ubuntu.com; they are moved aside, never deleted, and the update runs with
# its signature checks and its exit status untouched — so a failure of the Ubuntu archives still
# fails the step. `tools/ci/check_workflows.py` refuses a bare `apt-get update` in a workflow, so
# no step can bypass this. CI only, for the same reason as `ci-cross-install`.
#
# Refresh apt's index from the Ubuntu archives alone. Usage: just ci-apt-update
ci-apt-update:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if [ "${GITHUB_ACTIONS:-}" != "true" ]; then
        echo "ci-apt-update: refusing outside a GitHub-hosted runner (GITHUB_ACTIONS is not 'true'): it edits the package sources" >&2
        exit 2
    fi
    aside=/etc/apt/sources.list.d.third-party
    third_party="$(python3 tools/ci/apt_sources.py /etc/apt/sources.list.d)"
    while IFS= read -r source; do
        [ -n "${source}" ] || continue
        echo "==> set aside   ${source}"
        sudo mkdir -p "${aside}"
        sudo mv "${source}" "${aside}/"
    done <<< "${third_party}"
    sudo apt-get update

# THE ARM64 LINUX CROSS TOOLCHAIN, on an x86-64 Ubuntu 24.04 runner: the GNU cross compiler, qemu
# user-mode emulation for running what it builds, and the arm64 development libraries SDL3 builds
# against, from Ubuntu's ports archive (the main archive serves amd64 only, so the existing sources
# are restricted to amd64 first). cmake/toolchains/README.md documents the same procedure for a
# developer machine. CI only, for the same reason as `ci-free-disk`: it edits the system's package
# sources with sudo.
#
# Install the ARM64 Linux cross toolchain on a hosted runner. Usage: just ci-cross-install linux-arm64
ci-cross-install target:
    #!/usr/bin/env bash
    set -euo pipefail
    if [ "${GITHUB_ACTIONS:-}" != "true" ]; then
        echo "ci-cross-install: refusing outside a GitHub-hosted runner (GITHUB_ACTIONS is not 'true'): it edits the package sources" >&2
        exit 2
    fi
    if [ "{{target}}" != "linux-arm64" ]; then
        echo "ci-cross-install: no cross toolchain is declared for '{{target}}'" >&2
        exit 2
    fi
    # The image may list the archive in either format; both are pinned to amd64.
    sources=/etc/apt/sources.list.d/ubuntu.sources
    if [ -f "${sources}" ] && ! grep -q '^Architectures:' "${sources}"; then
        sudo sed -i 's/^Types: deb$/Types: deb\nArchitectures: amd64/' "${sources}"
    fi
    if [ -f /etc/apt/sources.list ]; then
        sudo sed -i 's/^deb \(http\)/deb [arch=amd64] \1/' /etc/apt/sources.list
    fi
    printf '%s\n' 'Types: deb' 'URIs: http://ports.ubuntu.com/ubuntu-ports' \
        'Suites: noble noble-updates noble-security' 'Components: main universe' \
        'Architectures: arm64' 'Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg' \
        | sudo tee /etc/apt/sources.list.d/arm64.sources > /dev/null
    sudo dpkg --add-architecture arm64
    just ci-apt-update
    sudo apt-get install -y --no-install-recommends ninja-build g++-aarch64-linux-gnu \
        qemu-user-static libx11-dev:arm64 libxext-dev:arm64 libxrandr-dev:arm64 \
        libxcursor-dev:arm64 libxi-dev:arm64 libxfixes-dev:arm64 libxkbcommon-dev:arm64 \
        libwayland-dev:arm64

# THE PINNED SWIFT ON A LINUX LEG swift-actions/setup-swift DOES NOT SERVE. The linux-arm64 image
# ships its own Swift, and until this recipe that leg built every game module with it — 6.4.3 while
# the justfile pinned 6.0.3 (run 50234944920). This installs `swift_pin_version` from swift.org's
# release tarball for the runner's distribution and architecture, verifies the tarball's signature
# against swift.org's published keys before unpacking it, and puts it first on the PATH of every
# later step. cy_swift_module.py's probe then holds the build to that version
# (CY_SWIFT_PIN_ENFORCE). CI only: it installs packages with sudo.
#
# Install the pinned Swift toolchain from swift.org on a hosted Linux runner. Usage: just ci-swift-install
ci-swift-install:
    #!/usr/bin/env bash
    set -euo pipefail
    if [ "${GITHUB_ACTIONS:-}" != "true" ]; then
        echo "ci-swift-install: refusing outside a GitHub-hosted runner (GITHUB_ACTIONS is not 'true'): it installs system packages" >&2
        exit 2
    fi
    version="{{swift_pin_version}}"
    case "$(uname -m)" in
        aarch64) platform="ubuntu2404-aarch64"; suffix="ubuntu24.04-aarch64" ;;
        x86_64) platform="ubuntu2404"; suffix="ubuntu24.04" ;;
        *) echo "ci-swift-install: no swift.org toolchain is declared for $(uname -m)" >&2; exit 2 ;;
    esac
    # The packages swift.org lists for Ubuntu 24.04, less those every hosted image already has.
    just ci-apt-update
    sudo apt-get install -y --no-install-recommends binutils gnupg2 libc6-dev         libcurl4-openssl-dev libedit2 libgcc-13-dev libncurses-dev libpython3-dev libsqlite3-0         libstdc++-13-dev libxml2-dev libz3-dev pkg-config tzdata unzip zlib1g-dev
    name="swift-${version}-RELEASE-${suffix}"
    url="https://download.swift.org/swift-${version}-release/${platform}/swift-${version}-RELEASE/${name}.tar.gz"
    work="${RUNNER_TEMP:-/tmp}/swift-install"
    rm -rf "${work}"
    mkdir -p "${work}"
    curl -fsSL --retry 3 -o "${work}/${name}.tar.gz" "${url}"
    curl -fsSL --retry 3 -o "${work}/${name}.tar.gz.sig" "${url}.sig"
    # swift.org serves the key file with Content-Encoding: gzip; without --compressed curl saves the
    # compressed bytes and gpg imports nothing ("no valid OpenPGP data found", run 50288015448).
    curl -fsSL --compressed --retry 3 -o "${work}/keys.asc" https://www.swift.org/keys/all-keys.asc
    export GNUPGHOME="${work}/gnupg"
    mkdir -m 700 "${GNUPGHOME}"
    gpg --batch --quiet --import "${work}/keys.asc"
    gpg --batch --verify "${work}/${name}.tar.gz.sig" "${work}/${name}.tar.gz"
    prefix="${RUNNER_TOOL_CACHE:-${HOME}/.local}/swift-${version}"
    rm -rf "${prefix}"
    mkdir -p "${prefix}"
    tar -xzf "${work}/${name}.tar.gz" -C "${prefix}" --strip-components=1
    echo "${prefix}/usr/bin" >> "${GITHUB_PATH}"
    "${prefix}/usr/bin/swift" --version

# THE WINDOWS SDK MODULE MAP THE PINNED SWIFT NEEDS ON windows-2022. Swift 6.0.3's ucrt.modulemap
# predates Windows SDK 10.0.26100 and importing the C runtime cycles through clang's intrinsics;
# tools/ci/swift_windows_sdk.py says why the fixed map comes from a pinned swiftlang/swift commit
# rather than from gha-setup-swift's `update-sdk-modules`. Run after the Swift install, which
# exports SDKROOT. CI only: it rewrites a file inside the installed toolchain.
#
# Install the pinned ucrt.modulemap into the Swift Windows SDK. Usage: just ci-swift-windows-sdk
ci-swift-windows-sdk:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if [ "${GITHUB_ACTIONS:-}" != "true" ]; then
        echo "ci-swift-windows-sdk: refusing outside a GitHub-hosted runner (GITHUB_ACTIONS is not 'true'): it rewrites the installed toolchain" >&2
        exit 2
    fi
    if command -v python.exe >/dev/null 2>&1; then
        exec python.exe tools/ci/swift_windows_sdk.py
    fi
    exec python3 tools/ci/swift_windows_sdk.py

# THE HOSTED IMAGE'S CRASH REPORTER, STOPPED BEFORE A QUIET-HOST CRITERION RUNS. `m0:test`,
# `m1:four-profiles` and `m11d5:renderer-options-off-is-clean` failed nightly run 47981195151 with
# "host too busy: other processes used 2.36 to 2.96 of 4 cores". Sampled a second at a time on the
# same runner image while `just test-quiet-host -- just test-all` ran (probe run 48100607207), the
# other processes were Ubuntu's `apport`: every test that crashes a child on purpose — a runtime
# killed under the editor, a death test, a crash artefact — makes the kernel pipe a core dump to
# apport, which ran niced at up to five instances and three cores at once, outside the suite's
# session, and so counted against the host. Nothing here reads what apport writes. Pointing the
# kernel's core pattern at a command that exits at once keeps every crash a crash, as the suites
# require, and keeps the image's reporter from turning each one into seconds of someone else's
# load. The image's unattended-upgrade timers go too: they are the same kind of background agent
# and held `apt-get` for nine minutes in that probe's first run. The wrapper's limits are not
# touched; this removes load the job never asked for.
#
# Stop the hosted image's crash reporter and package timers. Usage: just ci-quiet-runner
ci-quiet-runner:
    #!/usr/bin/env bash
    set -euo pipefail
    if [ "${GITHUB_ACTIONS:-}" != "true" ]; then
        echo "ci-quiet-runner: refusing outside a GitHub-hosted runner (GITHUB_ACTIONS is not 'true'): it reconfigures the machine" >&2
        exit 2
    fi
    for unit in apport.service apport-forward.socket apt-daily.timer apt-daily-upgrade.timer \
                unattended-upgrades.service; do
        sudo systemctl stop "${unit}" 2>/dev/null || true
        sudo systemctl disable "${unit}" 2>/dev/null || true
    done
    sudo sysctl -q -w kernel.core_pattern='|/bin/false'
    echo "==> quiet       core pattern: $(cat /proc/sys/kernel/core_pattern); apport and the apt timers stopped"

# THE JOBS THAT TEST A BUILD USE THAT BUILD. Until October 2026 the `test` legs restored the build
# job's tree from the actions cache and then rebuilt all of it: a fresh checkout stamps every source
# file with the checkout's time, which is later than every object in a tree built earlier, so Ninja
# found the whole engine out of date — 4 512 steps and 14 to 17 minutes on windows-x86_64 with an
# exact cache hit. When the cache entry had been evicted (the repository's caches outgrow GitHub's
# 10 GB limit within one run), the leg rebuilt from nothing: 59 of its 60 minutes, run 37730586551.
#
# So the tree travels as an artefact of the run, which no eviction can remove, and records the
# commit it was built from; `ci-build-tree-unpack` refuses it at any other commit. The archive is
# tar through zstd because the artefact store's zip loses the modification times Ninja compares.
#
# AND IT CARRIES ITS OWN SIZE AND DIGEST, because the download can end short and still succeed. Three
# nightly runs of one commit (40059896233, 40159825948, 40266516833) lost ten jobs between them to
# "build-tree.tar.zst : Read error (39) : premature end": `actions/download-artifact` stopped partway
# through the six-gigabyte archive without its "download completed" line and without failing the
# step. `<archive>.digest` is written here; `ci-build-tree-verify` lets a job fetch it again
# (`ci-build-tree-fetch`) when what arrived is not what was packed, and `ci-build-tree-unpack`
# refuses it outright.
#
# Pack the build tree for the jobs of this run that test it. Usage: just ci-build-tree-pack [archive]
ci-build-tree-pack *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    tree="${CY_BUILD_DIR:-build/${profile}}"
    archive="${rest:-build-tree.tar.zst}"
    just _ci-build-tree-preconditions "${tree}"
    if [ ! -f "${tree}/CMakeCache.txt" ]; then
        echo "ci-build-tree-pack: ${tree} is not a configured build tree; run \`just build-engine\` first" >&2
        exit 1
    fi
    # A tree built from modified sources does not correspond to any commit, and the commit is the
    # one thing the unpacking side is allowed to trust.
    if ! git diff --quiet HEAD --; then
        echo "ci-build-tree-pack: tracked files differ from HEAD, so ${tree} was not built from a commit:" >&2
        git status --short --untracked-files=no >&2
        exit 1
    fi
    git rev-parse HEAD > "${tree}/.cy-build-tree-commit"
    rm -f "${archive}" "${archive}.digest"
    echo "==> pack        ${tree} at $(git rev-parse --short HEAD) -> ${archive}"
    tar -cf - "${tree}" | zstd -T0 -3 -q -o "${archive}"
    just _ci-build-tree-digest "${archive}" > "${archive}.digest"
    echo "==> packed      $(cat "${archive}.digest")"

# Whether a downloaded archive is the one the build job packed, as `intact=true` or `intact=false`
# in the step's outputs, so that the workflow can download it again. Never fails on a short or
# corrupt archive — the second download is the remedy, and `ci-build-tree-unpack` the refusal.
# Usage: just ci-build-tree-verify [archive]
ci-build-tree-verify *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r _ rest <<< "$(just _split {{args}})"
    archive="${rest:-build-tree.tar.zst}"
    if just _ci-build-tree-intact "${archive}"; then
        intact=true
    else
        intact=false
        echo "ci-build-tree-verify: ${archive} is not the archive the build job packed; fetch it again" >&2
    fi
    echo "==> verify      ${archive}: intact=${intact}"
    if [ -n "${GITHUB_OUTPUT:-}" ]; then
        echo "intact=${intact}" >> "${GITHUB_OUTPUT}"
    fi

# Fetch the build tree's artefact again through the REST API, until what arrives is what was packed.
#
# A SECOND `actions/download-artifact` IS NOT ENOUGH. On this branch's own PR run (40505846704) the
# `first light` job's two downloads both ended short, before the zip even reached the digest. So the
# fallback changes transport: `gh run download` fetches the whole zip and unpacks it from its central
# directory, which a short download fails loudly, and this repeats it up to three times. Needs
# GH_TOKEN and GITHUB_RUN_ID, which a workflow step provides. Usage: just ci-build-tree-fetch <artefact>
#
# Download a build job's packed tree, repeating a short download. Usage: just ci-build-tree-fetch <artefact>
ci-build-tree-fetch artefact:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    archive="build-tree.tar.zst"
    staging=".build-tree-fetch"
    for attempt in 1 2 3; do
        rm -rf "${staging}"
        echo "==> fetch       {{artefact}} through the REST API (attempt ${attempt})"
        if gh run download "${GITHUB_RUN_ID:?ci-build-tree-fetch runs inside a workflow}" \
                --name "{{artefact}}" --dir "${staging}"; then
            mv -f "${staging}/${archive}" "${staging}/${archive}.digest" . 2>/dev/null || true
            if just _ci-build-tree-intact "${archive}"; then
                rm -rf "${staging}"
                echo "==> fetched     ${archive}, intact"
                exit 0
            fi
        fi
        echo "ci-build-tree-fetch: attempt ${attempt} did not deliver the packed archive" >&2
    done
    rm -rf "${staging}"
    echo "ci-build-tree-fetch: {{artefact}} did not arrive intact in three attempts" >&2
    exit 1

# `<sha256> <bytes>` of a file, on every host the legs run on.
[private]
_ci-build-tree-digest archive:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if command -v sha256sum >/dev/null 2>&1; then
        digest="$(sha256sum "{{archive}}" | cut -d' ' -f1)"
    else
        digest="$(shasum -a 256 "{{archive}}" | cut -d' ' -f1)"
    fi
    echo "${digest} $(wc -c < "{{archive}}" | tr -d ' ')"

# Succeeds when `archive` matches the `<archive>.digest` packed beside it, and says why when not.
[private]
_ci-build-tree-intact archive:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if [ ! -f "{{archive}}" ] || [ ! -f "{{archive}}.digest" ]; then
        echo "ci-build-tree: {{archive}} or its .digest is missing" >&2
        exit 1
    fi
    read -r packed_digest packed_bytes < "{{archive}}.digest"
    bytes="$(wc -c < "{{archive}}" | tr -d ' ')"
    if [ "${bytes}" != "${packed_bytes}" ]; then
        echo "ci-build-tree: {{archive}} is ${bytes} bytes and was packed as ${packed_bytes}" >&2
        exit 1
    fi
    read -r digest _ <<< "$(just _ci-build-tree-digest "{{archive}}")"
    if [ "${digest}" != "${packed_digest}" ]; then
        echo "ci-build-tree: {{archive}} has sha256 ${digest} and was packed as ${packed_digest}" >&2
        exit 1
    fi

# A FRESH CHECKOUT IS NEWER THAN EVERY OUTPUT, so after unpacking, every tracked file is dated to
# 2000-01-01: the sources are the very bytes the tree was built from, and Ninja, which compares
# times rather than contents, then agrees that nothing needs rebuilding. That is only true when the
# tree is from THIS commit and no tracked file has been changed since checkout, so both are checked
# first and either refuses. Anything restored from a cache that predates this commit (the editor's
# Cargo target directory, say) must be built BEFORE this recipe runs, or its stale outputs would
# look newer than sources they were not built from; `just ci-check` holds the workflow to that order.
#
# Unpack a packed tree at the commit it was built from. Usage: just ci-build-tree-unpack [archive]
ci-build-tree-unpack *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    tree="${CY_BUILD_DIR:-build/${profile}}"
    archive="${rest:-build-tree.tar.zst}"
    just _ci-build-tree-preconditions "${tree}"
    if [ ! -f "${archive}" ]; then
        echo "ci-build-tree-unpack: no ${archive}; the job must download the build job's artefact first" >&2
        exit 1
    fi
    if [ -e "${tree}" ]; then
        echo "ci-build-tree-unpack: ${tree} already exists; refusing to merge another tree into it" >&2
        exit 1
    fi
    if ! git diff --quiet HEAD --; then
        echo "ci-build-tree-unpack: tracked files differ from HEAD, so the sources are not the ones the tree was built from:" >&2
        git status --short --untracked-files=no >&2
        exit 1
    fi
    if ! just _ci-build-tree-intact "${archive}"; then
        echo "ci-build-tree-unpack: ${archive} is not the archive the build job packed — a download that ended short — so it is not unpacked" >&2
        exit 1
    fi
    echo "==> unpack      ${archive} -> ${tree}"
    # MSYS's tar, which Git Bash runs on Windows, emulates a symlink by copying its target, so a link
    # extracted before its target fails ("Cannot create symlink to 'zstd'", in _deps/zstd-src's test
    # data). A shortcut needs no target and no privilege; elsewhere the variable means nothing.
    zstd -dc "${archive}" | MSYS="${MSYS:+${MSYS} }winsymlinks:lnk" tar -xf -
    rm -f "${archive}" "${archive}.digest"
    head="$(git rev-parse HEAD)"
    built="$(cat "${tree}/.cy-build-tree-commit" 2>/dev/null || echo "an unrecorded commit")"
    if [ "${built}" != "${head}" ]; then
        echo "ci-build-tree-unpack: ${tree} was built from ${built}, and this checkout is ${head}." >&2
        echo "  Its outputs would be trusted for sources they were not built from; removing it." >&2
        rm -rf "${tree}"
        exit 1
    fi
    git ls-files -z | xargs -0 touch -c -t 200001010000
    # THE TREE IS ON DISK WHEN THIS STEP ENDS, not in the page cache. Twenty-odd gigabytes written by
    # `tar` are still being written back for minutes afterwards, and the next step on a ledger shard
    # is `m0:test`, whose quiet-host wrapper waits for I/O pressure to fall before it starts the
    # suite — inside the criterion's own 1800 s. `sync` makes the writeback this step's time.
    if command -v sync >/dev/null 2>&1; then
        sync
    fi
    echo "==> unpacked    ${tree} at $(git rev-parse --short HEAD); tracked sources dated before its outputs"

# THE LEDGER'S PROFILE ROWS ARE BUILT BESIDE THE SHARDS, NOT INSIDE ONE. `m1:four-profiles` builds
# the four `<profile>-default` rows of tools/roadmap/matrix.py and tests each, and on a four-core
# hosted runner that one criterion took 12 922 s of shard 1's 330 minutes in nightly run 47981195151
# with half its rows still to test; it cannot be split across shards because it is one criterion.
# So the nightly `ledger-row` jobs build each row on a runner of its own, at the same time, with the
# same command the criterion runs (`matrix.py build <row>`) and pack it the way `build` packs
# build/dev. A shard whose criteria build or read a row unpacks it here first; the criterion then
# runs its whole body unchanged, and CMake and Ninja find the row up to date — the trust the shards
# already give the build job's tree. A row with no artefact in this run (its job failed, or the
# fetch did) is left for the criterion to build, so a missing artefact costs time and never a verdict.
#
# Build one matrix row and the editor in it, as `four-profiles` does, and pack it. Usage: just ci-ledger-row-pack <row>
ci-ledger-row-pack row:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    tree="$(python3 tools/roadmap/matrix.py path "{{row}}")"
    profile="$(python3 tools/roadmap/matrix.py profile "{{row}}")"
    python3 tools/roadmap/matrix.py build "{{row}}"
    CY_BUILD_DIR="${tree}" just build-editor --profile "${profile}"
    CY_BUILD_DIR="${tree}" just ci-build-tree-pack

# Unpack the prebuilt matrix rows a ledger shard needs. Usage: just ci-ledger-rows-unpack <milestone> <i/n>
ci-ledger-rows-unpack milestone shard:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    needed="$(python3 tools/roadmap/roadmap.py milestone {{milestone}} --shard {{shard}} --matrix-rows)"
    if [ -z "${needed}" ]; then
        echo "==> rows        shard {{shard}} builds and reads no matrix row"
        exit 0
    fi
    published="$(gh api "repos/${GITHUB_REPOSITORY:?runs inside a workflow}/actions/runs/${GITHUB_RUN_ID:?runs inside a workflow}/artifacts" \
        --paginate -q '.artifacts[].name')"
    for row in ${needed}; do
        if ! grep -qx "ledger-row-${row}" <<< "${published}"; then
            echo "==> rows        ${row}: no ledger-row-${row} artefact in this run; the criteria build it"
            continue
        fi
        if ! just ci-build-tree-fetch "ledger-row-${row}"; then
            rm -f build-tree.tar.zst build-tree.tar.zst.digest
            echo "==> rows        ${row}: the artefact did not arrive; the criteria build it" >&2
            continue
        fi
        CY_BUILD_DIR="$(python3 tools/roadmap/matrix.py path "${row}")" just ci-build-tree-unpack
    done

# The two recipes' shared refusals: the tree must lie inside the repository, where `tar` stores the
# same relative path on every host, and the compressor must exist.
[private]
_ci-build-tree-preconditions tree:
    #!/usr/bin/env bash
    set -euo pipefail
    case "{{tree}}" in
        /*|[A-Za-z]:*|*..*)
            echo "ci-build-tree: '{{tree}}' must be a path inside the repository" >&2
            exit 2 ;;
    esac
    if ! command -v zstd >/dev/null 2>&1; then
        echo "ci-build-tree: zstd is not on PATH (apt-get install zstd, brew install zstd, choco install zstandard)" >&2
        exit 1
    fi
