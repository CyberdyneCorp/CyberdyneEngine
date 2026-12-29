# just/quality.just — Quality: format, lint, layering, spec validation. Every recipe here is a merge
# gate, and a gate that has gone green stays green.
#
# The two source-level gates take optional paths: `just quality-format tests` formats one directory.
# With no paths they cover the engine tree, which is what CI runs — a gate that only ever ran over
# what the author remembered to name would not be one.
#
# clang-format and clang-tidy are found on PATH, or named by CY_CLANG_FORMAT and CY_CLANG_TIDY. Their
# version matters: two versions of clang-format disagree about some files, so a formatting gate is
# also a version check. `just env-doctor` reports the version it found.

# Format the source tree in place. Usage: just quality-format [paths...]
quality-format *paths:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    formatter="$(just _tool clang-format "${CY_CLANG_FORMAT:-}")"
    files=()
    while IFS= read -r file; do
        files[${#files[@]}]="${file}"
    done < <(just _cpp-files {{paths}})
    if [ ${#files[@]} -eq 0 ]; then
        echo "quality-format: no C++ sources under $(just _cpp-roots {{paths}})"
        exit 0
    fi
    # Through xargs, in as many batches as it takes: the engine tree is thousands of files, and one
    # command line naming all of them overflows the system argument limit — about 32k characters on
    # Windows, where the failure surfaces as "Argument list too long" from the formatter. NUL
    # separators and -0 rather than -d, which BSD xargs on macOS does not have.
    printf '%s\0' "${files[@]}" | xargs -0 "${formatter}" -i
    echo "quality-format: formatted ${#files[@]} file(s) with $("${formatter}" --version)"

# Check formatting without modifying anything. Fails naming every file that differs.
quality-format-check *paths:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    formatter="$(just _tool clang-format "${CY_CLANG_FORMAT:-}")"
    files=()
    while IFS= read -r file; do
        files[${#files[@]}]="${file}"
    done < <(just _cpp-files {{paths}})
    if [ ${#files[@]} -eq 0 ]; then
        echo "quality-format-check: no C++ sources under $(just _cpp-roots {{paths}})"
        exit 0
    fi
    echo "==> clang-format ${#files[@]} file(s)"
    # Batched like `quality-format` above, and for the same reason. xargs answers 123 when any batch
    # reported a difference, which is what this `if` is reading — an overflowing command line used to
    # surface here as a formatting difference rather than as the tooling failure it was.
    if ! printf '%s\0' "${files[@]}" | xargs -0 "${formatter}" --dry-run -Werror; then
        echo >&2
        echo "quality-format-check: formatting differs from .clang-format." >&2
        echo "  Fix it with: just quality-format" >&2
        exit 1
    fi
    echo "formatting matches .clang-format"

# Run clang-tidy over the engine tree. Needs a configured build; minutes on a cold run.
quality-lint *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile paths <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    linter="$(just _tool clang-tidy "${CY_CLANG_TIDY:-}")"

    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    database="${build_dir}/compile_commands.json"
    if [ ! -f "${database}" ]; then
        echo "quality-lint: no compile database at ${database}." >&2
        echo "  clang-tidy needs the flags every file is compiled with; configure first:" >&2
        echo "      just build-engine --profile ${profile}" >&2
        exit 1
    fi

    # Lint what the build actually compiles, restricted to the engine's own sources: a fetched
    # dependency's translation units are in the database too, and they are not this project's to fix.
    files=()
    while IFS= read -r file; do
        files[${#files[@]}]="${file}"
    done < <(just _lint-files "${database}" ${paths})
    if [ ${#files[@]} -eq 0 ]; then
        echo "quality-lint: the compile database contains no engine sources yet." >&2
        exit 1
    fi

    # CY_JOBS, or every core but two — `_jobs` in just/build.just says why — and each clang-tidy
    # inside the machine-wide job pool the compiles use, so a lint beside a build shares its cores.
    jobs="$(just _jobs)"
    # `_job-slots` answers one argument per line so that a repository path containing a space
    # survives; reading it with `read -a` off a single line would split it at that space.
    slot=()
    while IFS= read -r argument; do
        slot[${#slot[@]}]="${argument}"
    done < <(just _job-slots)

    # CY_TIDY_CACHE: a directory remembering which files clang-tidy passed at this exact clean
    # tree, so a second job linting the same commit skips what the first confirmed. Off unless set;
    # a dirty tree reads and writes nothing; a file with findings is never remembered. CI's `quality`
    # job hands its directory to the nightly ledger's shards, whose `m0:lint` otherwise cannot finish
    # 44 minutes of linting inside the criterion's 1800 s on four cores. tools/quality/tidy_cache.py.
    cache=()
    if [ -n "${CY_TIDY_CACHE:-}" ]; then
        key="$(python3 tools/quality/tidy_cache.py prepare "${CY_TIDY_CACHE}" "${database}" "${linter}")"
        cache=(python3 tools/quality/tidy_cache.py lint "${CY_TIDY_CACHE}" "${key}" --)
    fi

    echo "==> clang-tidy ${#files[@]} file(s) against ${database}"
    printf '%s\n' "${files[@]}" \
        | xargs -P "${jobs}" -n 1 ${cache[@]+"${cache[@]}"} ${slot[@]+"${slot[@]}"} "${linter}" -p "${build_dir}" --quiet
    echo "clang-tidy: no findings"

# The two halves of the layer rule are checked in different places, so this recipe runs both.
#
# layercheck.py reads the tree: every #include points at its own layer or below, no SDL header
# appears outside platform/, and no target is declared outside cy_add_module(). It is the check that
# fires in practice, and it is cheap enough to run on every pull request.
#
# selftest.py runs the fixtures under tools/layercheck/fixtures/, and that is where the
# *configure-time* half is exercised: cy_add_module() refusing an upward link is proved by a project
# whose configure must fail, not asserted in prose. It also catches enforcement that has silently
# stopped firing, because a fixture that passes is a test that fails.
#
# CI invokes this recipe and nothing else, so there is no second copy of the gate to keep in step.

# Check the layer order: declared links and source-level includes, including the platform/ SDL rule.
quality-layers *args:
    cd "{{root}}" && python3 tools/layercheck/layercheck.py {{args}}
    cd "{{root}}" && python3 tools/layercheck/selftest.py

# The identity gate. `core-type-system` requires a check that "diffs the manifest and fails when an
# existing entry's identifier changes, so an accidental identity change is a red build rather than a
# corrupted save months later". This is that check, and it is a merge gate.
#
# Three failures it produces, each naming the entry and its identifier:
#
#   * a declaration in the tree with no identifier in the manifest — run `just generate-headers`;
#   * a live entry in the manifest that has left the tree — a rename or a removal, and the generator
#     will not guess which, so it names both fixes;
#   * an identifier that has moved since the revision being diffed against, or that has been
#     recycled, or a counter lowered below a number already issued.
#
# It reads the annotated headers the *build* declares, from the argument vector
# src/core/reflect/CMakeLists.txt writes at configure time, so it cannot check a different set of
# types than the build compiles.

# Check type and field identity: nothing unassigned, nothing removed silently, no identifier moved.
quality-identity *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    reflect_inputs="$(just _reflect-inputs "${build_dir}")"
    reflect_args=()
    while IFS= read -r reflect_arg; do
        reflect_args[${#reflect_args[@]}]="${reflect_arg}"
    done <<< "${reflect_inputs}"
    echo "==> identity    identity/manifest.toml against the tree and against git"
    python3 tools/gen/reflect_gen.py --source-root . "${reflect_args[@]}" \
        --cache "${build_dir}/generated/cy_reflect_gate.json" --gate ${rest}

# The ABI compatibility gate. `native-abi` requires that the build "generate a machine-readable
# description of the ABI (function names, signatures, struct layouts, enum values)" and that CI
# "diff it against the committed baseline", failing on "any change other than an append ... unless
# accompanied by an explicit, reviewed approval entry".
#
# design.md §1 fixes WHEN it lands: with the first exported symbol, not the first consumer. The
# obligation starts the moment anything links the table, and by M5 that is the editor — so the window
# in which a reordering is cheap is M4 and no other.
#
# Three failures it produces, each naming the entry and the key an approval would use:
#
#   * a reordered or removed table entry, or one whose signature changed — a module calls the slot,
#     not the name, and none of those fails to compile anywhere;
#   * a struct member inserted, removed or retyped, or an enum value changed;
#   * a table that grew without CY_ABI_MINOR being incremented, which would make
#     `cy_get_interface(1, 0)` and `cy_get_interface(1, 1)` return the same table while meaning
#     different things.
#
# It needs no build: the description is computed from the declarations in cy/abi/cy_abi.h under the
# layout model the C ABI fixes, and src/abi/tests/test_layout.cpp is what checks that model against
# the compiler. So this recipe runs on a bare checkout, which is what lets it be the cheapest gate in
# the set.
#
#   just quality-abi              check the header against src/abi/abi_baseline.json
#   just quality-abi --selftest   prove the gate still refuses a reorder, a removal and a break
#   just quality-abi --update     accept the current header as the new baseline

# Check the C ABI against its committed baseline: appends pass, everything else is named and refused.
quality-abi *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if [ "{{args}}" = "--selftest" ]; then
        echo "==> abi-gate    the gate's own negative fixtures"
        exec python3 tools/abi/selftest.py
    fi
    echo "==> abi-gate    src/abi/include/cy/abi/cy_abi.h against src/abi/abi_baseline.json"
    python3 tools/abi/abi_gate.py {{args}}

# The play-mode and live-edit-policy contracts. `editor-architecture` and `live-editing` sat at Seed
# from M5 to M11 because two greps returned nothing, and the first attempt to take them off it was
# those same greps INVERTED — which M11's gate called "word-greps a dummy job satisfies". This is
# what replaced them: each side's table is DERIVED from the declaration that fixes it — the engine's
# `constexpr` name arrays and switch arms, the editor's `const fn` matches, the specification's own
# markdown tables — and the sides are required to agree.
#
# It needs no build, for the reason `just quality-abi` needs none: the spellings and the capability
# rows are fixed by the declarations, so reading them states the rule rather than sampling one
# instance of it. See tools/editor/README.md.
#
#   just quality-editor-contract             every contract against the tree
#   just quality-editor-contract --selftest  prove the gate still refuses each break of it

# Verify the editor MCP capture client's timeout and reply framing without a device.
quality-editor-mcp-client:
    @cd "{{root}}" && python3 samples/05b-editor-window/test_mcp_window.py

# Check issue #28's acceptance runner refuses an empty Cargo filter and a native probe below its
# assertion floor, and that the navigation docs it requires are present. Needs no build; the full
# ledger is `python3 tools/issue28_acceptance.py` on a built tree.
#
# Check the navigation ledger's assertion floors and the documents it requires. Needs no build.
quality-issue28-ledger:
    @cd "{{root}}" && python3 tools/test_issue28_acceptance.py && python3 tools/issue28_acceptance.py --check-docs

# Run issue #28's native acceptance probes on the dev tree: the runner rebuilds the probed test
# binaries first, then runs each probe's one doctest case with --no-skip against its assertion
# floor. The Cargo probes' tests run in the editor job's `cargo test`.
#
# Run the navigation probes against their assertion floors. Builds their binaries.
quality-issue28-native:
    @cd "{{root}}" && python3 tools/issue28_acceptance.py --native-only

# Check the engine's play-mode, live-edit-policy and specialised-editor tables against the editor's
# and the specification's.
#
# Check the engine's play-mode, live-edit and specialised-editor tables against the editor's.
quality-editor-contract *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if [ "{{args}}" = "--selftest" ]; then
        echo "==> editor-contract  the gate's own negative cases"
        exec python3 tools/editor/selftest.py
    fi
    echo "==> editor-contract  play-modes"
    python3 tools/editor/play_contract.py play-modes {{args}}
    echo "==> editor-contract  live-edit-policy"
    python3 tools/editor/play_contract.py live-edit-policy {{args}}
    echo "==> editor-contract  specialised-editors"
    python3 tools/editor/play_contract.py specialised-editors {{args}}

# Validate the specification set: openspec validate --specs --strict. Seconds.
quality-specs *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if ! command -v openspec >/dev/null 2>&1; then
        echo "quality-specs: openspec is not on PATH." >&2
        echo "  It is the tool that validates openspec/specs/, and a specification that does not" >&2
        echo "  validate is not a specification. Install it with:" >&2
        echo "      npm install -g @fission-ai/openspec" >&2
        exit 1
    fi
    echo "==> openspec validate --specs --strict"
    openspec validate --specs --strict {{args}}

# Every requirement of a capability row, against the test, gate or exemption that answers it.
#
# `docs/roadmap/capability-matrix.md` counts each row's requirements out of its specification and
# `delivery-roadmap` says a Complete cell is one whose requirements are ANSWERED. Nothing joined the
# two until M11's repair round: five criteria across four ledgers ran `just quality-requirements` and
# there was no such recipe, so `just` refused at argument parsing and the criteria were recorded as
# checks that had been watched going red. tools/roadmap/requirements.py is what they were written
# for, and tools/roadmap/requirements-coverage.toml is the map it reads.
#
#   just quality-requirements networking-and-replication          one row
#   just quality-requirements --list live-editing                 every requirement and its evidence
#
# Report how the evidence answers a capability. Usage: just quality-requirements [--list] [<capability>]
quality-requirements *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if [ -z "{{args}}" ]; then
        echo "quality-requirements: name at least one capability row, as openspec/specs/ spells it." >&2
        echo "  e.g. just quality-requirements networking-and-replication replay-and-rollback" >&2
        exit 2
    fi
    echo "==> requirements coverage  {{args}}"
    python3 tools/roadmap/requirements.py {{args}}

# --- M11.d's four gates: swift-format, licence headers, spelling, undocumented symbols ---------------
#
# `testing-and-quality`'s "Static analysis and formatting" lists six enforcement points and this
# repository had three of them: clang-format, clang-tidy, and the specification validator. The other
# three — `swift-format` for Swift, spelling over documentation and comments, a licence header on
# every source file — existed in the specification and nowhere else. Its "Documentation as a gate"
# requirement names a fourth, the undocumented-symbol check, and that one is the "documentation gate"
# the M11 exit criteria name by that phrase.
#
# EACH OF THE FOUR HAS BEEN WATCHED GOING RED. `just quality-gates-selftest` breaks what each gate
# checks, in a temporary tree derived from the live one, and requires the gate to refuse — fourteen
# cases, thirteen of which run on a machine with no Swift toolchain. That is not politeness: this
# project has shipped NINE checks that could not fail (`tools/roadmap/falsify.py` enumerates them)
# and M9's gate found one that had passed 44 of 44 runs with its enforcement point deleted. Four new
# gates landing without that file would be the tenth through thirteenth.
#
# Two of the four carry a DECLARED BACKLOG rather than a clean tree, and the distinction between a
# backlog and an allowlist is mechanical: a baseline entry that has since been FIXED also fails, so
# the debt can only shrink and a stale baseline is a red build. tools/quality/README.md has the
# numbers and the argument.

# Check the Swift this project owns against the committed .swift-format. --fix formats.
quality-swift-format *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    echo "==> swift-format  bindings/swift/ and samples/04-character/game/ against .swift-format"
    python3 tools/quality/swift_format_gate.py {{args}}

# The licence-header check: every source file carries `SPDX-License-Identifier: MIT`. --update rebaselines.
quality-licence *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    echo "==> licence       SPDX headers against tools/quality/licence_baseline.txt"
    python3 tools/quality/licence_gate.py {{args}}

# Spelling over documentation and comments, through codespell's misspelling dictionary.
quality-spelling *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if ! command -v codespell >/dev/null 2>&1; then
        echo "quality-spelling: codespell is not on PATH." >&2
        echo "  It is the tool that holds the misspelling dictionary, and a spelling gate with no" >&2
        echo "  dictionary checks nothing. Install it with:" >&2
        echo "      pip install codespell==2.4.3" >&2
        exit 1
    fi
    echo "==> spelling      documentation and comments"
    python3 tools/quality/spell_gate.py {{args}}

# The undocumented-symbol gate — the documentation gate the M11 exit criteria name. --update rebaselines.
quality-docs *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    echo "==> doc-gate      public C++ headers, the C ABI and the Swift overlay"
    python3 tools/quality/doc_gate.py {{args}}

# Committed shader headers (`*_spirv.h`, `*_msl.h`) are what their Slang sources compile to today.
#
# tools/shaders/embedded_headers.toml says how each one is produced; the check reruns every group
# in a scratch copy of the tree and compares bytes, and fails on a header no group or exclusion
# names. It needs the dev build's slangc — a Development tree built with CY_SHADER_SLANG, which is
# what `just build-engine` gives — and the pinned clang-format. Its own negative cases run first
# and need neither. The regenerated text of every stale header is kept under <build>/shader-headers.
#
# THE REFERENCE COMPILER IS A GCC-BUILT slangc. The same Slang release built by clang orders some
# SPIR-V ids and decorations differently (equivalent modules, different bytes), so headers are
# regenerated on Linux with the dev build's slangc, or taken from the artefacts CI keeps.
#
# Fail if a committed shader header is not what its Slang source compiles to. Needs the dev build.
quality-shader-headers *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    echo "==> shader-headers  the check's own negative cases"
    python3 tools/shaders/tests/test_embedded_headers.py
    python3 tools/shaders/tests/test_source_digest.py
    python3 tools/shaders/tests/test_msl_light_layout.py
    python3 tools/shaders/tests/test_msl_frame_layout.py
    python3 tools/shaders/tests/test_msl_function_constants.py
    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    slangc="${build_dir}/Development/bin/slangc"
    if [ ! -x "${slangc}" ]; then
        echo "quality-shader-headers: ${slangc} was not built." >&2
        echo "  Build the dev profile first (just build-engine), or name the tree with CY_BUILD_DIR." >&2
        exit 1
    fi
    formatter="$(just _tool clang-format "${CY_CLANG_FORMAT:-}")"
    echo "==> shader-headers  every committed header against ${slangc}"
    rm -rf "${build_dir}/shader-headers"
    python3 tools/shaders/embedded_headers.py check --slangc "${slangc}" \
        --clang-format "${formatter}" --artifacts "${build_dir}/shader-headers" ${rest}

# Prove all four of M11.d's gates still refuse what they exist to refuse. --strict requires every case.
quality-gates-selftest *args:
    cd "{{root}}" && python3 tools/quality/selftest.py {{args}}
    cd "{{root}}" && python3 tools/quality/test_tidy_cache.py

# --- Shared implementation --------------------------------------------------------------------------

# Resolve a pinned tool, or fail naming what was found, what is required, and how to correct it.
#
# The pin is `llvm_pin` in the justfile, and it is enforced here rather than reported: a gate that
# quietly ran clang-tidy 18 where the project pins 22 is a gate whose result depends on the machine
# it ran on, which is the whole reason `developer-workflow-and-just` asks for a pin. An explicit
# CY_CLANG_FORMAT or CY_CLANG_TIDY names a binary but does not exempt it from the major it must be:
# the override exists so a developer can point at a correct tool in an unusual place, not so a
# wrong one can be smuggled past the check.
[private]
_tool name override:
    #!/usr/bin/env bash
    set -euo pipefail
    IFS=$'\t' read -r status version path <<< "$(just _tool-resolve {{name}} "{{override}}")"
    case "${status}" in
        ok) echo "${path}" ;;
        wrong)
            echo "{{name}} ${version} is not the pinned LLVM {{llvm_pin}} (found ${path})." >&2
            just _doctor-hint {{name}} "$(just _host-platform)" \
                "the quality gates are run at one pinned version" >&2
            echo "             or name a correct one: CY_$(echo {{name}} | tr 'a-z-' 'A-Z_')=/path/to/{{name}}" >&2
            exit 1 ;;
        *)
            echo "{{name}} {{llvm_pin_version}} is not on PATH${path:+ (tried '${path}')}." >&2
            just _doctor-hint {{name}} "$(just _host-platform)" \
                "the quality gates are run at one pinned version" >&2
            exit 1 ;;
    esac

# Resolve a pinned LLVM tool without failing: `status<TAB>version<TAB>path`, where status is ok,
# wrong or missing. `just env-doctor` and `just _tool` both read this, so the version the doctor
# reports and the binary the gates run are decided in one place and cannot disagree.
#
# Search order, first match wins: an explicit override, then `<name>-<pin>` on PATH, then the
# LLVM distribution's own directory, then the unversioned name. Only the override is used when it
# is set — naming a binary and then silently running a different one would be worse than failing.
[private]
_tool-resolve name override:
    #!/usr/bin/env bash
    set -euo pipefail
    candidates=()
    if [ -n "{{override}}" ]; then
        just _report-override "CY_$(echo {{name}} | tr 'a-z-' 'A-Z_')" "{{override}}"
        candidates=("{{override}}")
    else
        candidates=("{{name}}-{{llvm_pin}}"
                    "/usr/lib/llvm-{{llvm_pin}}/bin/{{name}}"
                    "/opt/homebrew/opt/llvm@{{llvm_pin}}/bin/{{name}}"
                    "{{name}}")
    fi
    found_path=""
    found_version=""
    for candidate in "${candidates[@]}"; do
        path="$(command -v "${candidate}" 2>/dev/null)" || continue
        version=""
        output="$("${path}" --version 2>&1 || true)"
        if [[ "${output}" =~ ([0-9]+(\.[0-9]+)+) ]]; then
            version="${BASH_REMATCH[1]}"
        fi
        if [ "${version%%.*}" = "{{llvm_pin}}" ]; then
            printf 'ok\t%s\t%s\n' "${version}" "${path}"
            exit 0
        fi
        # Remember the first tool that exists but is the wrong version, so the report can name it.
        if [ -z "${found_path}" ]; then
            found_path="${path}"
            found_version="${version:-unknown}"
        fi
    done
    if [ -n "${found_path}" ]; then
        printf 'wrong\t%s\t%s\n' "${found_version}" "${found_path}"
    else
        printf 'missing\t-\t%s\n' "${candidates[0]}"
    fi

# The directories the source gates cover when none are named. bindings/ and editor/ are here so that
# they are covered the day they gain a file; a root that does not exist is skipped.
[private]
_cpp-roots *paths:
    @[ -n "{{paths}}" ] && echo "{{paths}}" || echo "src platform modules tests benchmarks samples editor bindings tools"

# Every C and C++ file under those roots, one per line. Build trees are excluded by name rather than
# by location, because a developer's build/ is not always where the presets put it — but a directory
# named `build*` is pruned only when it actually IS a build tree, which is what the CMakeCache.txt
# beside it says. M6 added `tools/build/`, the derivation graph and build service, and a bare name
# match made all fourteen of its translation units invisible to `just quality-format` and
# `just quality-format-check` with no diagnostic whatsoever. A formatting gate that silently skips a
# directory is the same defect class M1 paid for: green because it looked at nothing.
#
# `.build` is the Swift package manager's scratch directory, and it is named here for the same
# reason: `swift build` in bindings/swift/ checks out swift-syntax into it, whose C shim headers are
# a third party's and are not formatted to this project's .clang-format. Without this, a machine that
# had ever run `swift test` failed the formatting gate on somebody else's headers.
# bindings/swift/tools/cy_swift_module.py points SwiftPM's scratch at build/ so that the engine's own
# recipes never create one, but a developer running `swift build` by hand still does.
#
# tools/layercheck/fixtures/ is excluded for the same reason tools/layercheck/layercheck.py excludes
# it from its own scan: those files are inputs to a checker rather than engine code, and several are
# deliberately malformed.
[private]
_cpp-files *paths:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    for target in $(just _cpp-roots {{paths}}); do
        [ -e "${target}" ] || continue
        find "${target}" \
            \( -type d \( -name '.build' -o -name '.git' -o -name '_deps' \) -prune \) -o \
            \( -type d -name 'build*' -exec test -e '{}/CMakeCache.txt' \; -prune \) -o \
            \( -type d -path '*/layercheck/fixtures' -prune \) -o \
            -type f \( -name '*.cpp' -o -name '*.cc' -o -name '*.cxx' -o -name '*.c' \
                     -o -name '*.h' -o -name '*.hpp' -o -name '*.inl' \) -print
    done | sort -u

# The translation units in the compile database that belong to this repository. clang-tidy needs the
# compile command for a file, so the database decides what can be linted; the roots decide what
# should be.
[private]
_lint-files database *paths:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    roots="$(just _cpp-roots {{paths}})"
    python3 - "{{database}}" ${roots} <<'PY'
    import json, os, sys

    database, roots = sys.argv[1], tuple(root.rstrip("/") + "/" for root in sys.argv[2:])
    repository = os.getcwd()
    seen = set()
    for entry in json.load(open(database, encoding="utf-8")):
        # `roots` are forward-slash paths, and os.path.relpath answers in os.sep — which is a
        # backslash on Windows, so every startswith() below missed and the recipe reported an
        # empty compile database on a tree that had just built.
        path = os.path.relpath(os.path.realpath(entry["file"]), repository).replace(os.sep, "/")
        if path.startswith(roots) and path not in seen:
            seen.add(path)
            print(path)
    PY
