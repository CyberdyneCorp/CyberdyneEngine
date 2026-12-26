# just/diagnose.just — Diagnose: trace inspection, crash artefacts, log collection.
#
# A developer reporting a defect should be able to produce a complete reproduction bundle with one
# command. Everything in this category serves that.
#
# The readers do not link the engine, because `diagnostics-profiling-and-crash` requires a capture to
# be readable without the game runtime and a crash report to be usable on a machine with no symbols.
# Only `diagnose-profile`, which runs a sample, builds anything.

# Inspect a trace file written by the engine. Pass --events N to list events, --json for a machine.
diagnose-trace *args:
    @cd "{{root}}" && python3 tools/trace/trace_inspect.py {{args}}

# Read a crash report; with no argument, the newest where the engine writes them ($CY_CRASH_DIR first).
diagnose-crash *args:
    @cd "{{root}}" && python3 tools/trace/crash_inspect.py {{args}}

# Print the log lines in a capture or a crash report. Pass --level warning for the worst of them.
diagnose-logs *args:
    @cd "{{root}}" && python3 tools/trace/logs.py {{args}}

# The capture goes to `build/<profile>/captures/<sample>.cytrace`, and its summary is printed. A
# sample that writes no trace fails here rather than leaving an old capture to be read as the new one.
#
# Run a sample with its trace open and keep the capture. Usage: just diagnose-profile [<sample>] [--profile <p>] [sample args...]
diagnose-profile *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    argv=(${rest})
    sample="empty"
    if [ "${#argv[@]}" -gt 0 ] && [[ "${argv[0]}" != --* ]]; then
        sample="${argv[0]}"
        argv=("${argv[@]:1}")
    fi
    capture="${CY_BUILD_DIR:-build/${profile}}/captures/${sample}.cytrace"
    mkdir -p "$(dirname "${capture}")"
    rm -f "${capture}"
    just run-sample "${sample}" --profile "${profile}" --trace "${capture}" ${argv[@]+"${argv[@]}"}
    if [ ! -s "${capture}" ]; then
        echo "diagnose-profile: '${sample}' ran and wrote no trace; empty, character and multiplayer do" >&2
        exit 1
    fi
    python3 tools/trace/trace_inspect.py "${capture}"

# Pack a defect report: identity, configuration, logs, trace, crash, and any replay. Usage: just diagnose-bundle [--crash <report>] [--trace <capture>] [--replay <log>] [--out <zip>]
diagnose-bundle *args:
    @cd "{{root}}" && python3 tools/trace/bundle.py --build-dir "${CY_BUILD_DIR:-build/{{default_profile}}}" {{args}}

# Inspect a save directory. `show <dir> [--why]` prints what is in it and why each field is there;
# `diff <dir>[@n] <dir>[@n]` the semantic difference between two generations. Unlike the two above
# it links the engine: a save is read through the same loader a game uses, so the inspector cannot
# disagree with it about what the save contains. Build it with `just build-engine` first.
#
# Inspect a save directory. Usage: just diagnose-save show <dir> [--why] | diff <dir>[@n] <dir>[@n]
diagnose-save *args:
    @cd "{{root}}" && "${CY_BUILD_DIR:-build/{{default_profile}}}/tools/save/cy_save_inspect" {{args}}

# The ten forbidden save patterns, checked: the static half over the tree, the runtime half through
# the `forbidden save pattern` cases in unit.save, and the checker's own selftest.
#
# Check the ten forbidden save patterns, over the tree and in unit.save.
diagnose-save-patterns:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    python3 tools/save/check_forbidden_test.py
    python3 tools/save/check_forbidden.py --binary "${CY_BUILD_DIR:-build/{{default_profile}}}/cy_test_unit_save"

# The emission benchmark's figures — trace closed, recording, at development volume, a filtered log
# record, a consumer draining — against a 60 Hz frame. It links the engine and asserts nothing;
# `integration.diagnostics_overhead` is the suite that holds what it relies on. The sample count
# defaults to 400000, the figure src/core/diagnostics/README.md records. Build the engine first.
# Measure what diagnostics cost. Arguments: [samples] [trace-path].
diagnose-overhead *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    argv=({{args}})
    exec "${CY_BUILD_DIR:-build/{{default_profile}}}/src/core/diagnostics/tests/cy_diag_overhead" \
        "${argv[@]:-400000}"
