# just/test.just — Test, graduated by cost. Each recipe states its expected duration; the fast set
# exceeding its budget is a regression to correct, not a new normal.
#
# The graduation is the taxonomy in `testing-and-quality`, and it is data rather than convention:
# tests/CMakeLists.txt gives every suite its kind as a CTest label and its budget as a compiled-in
# constant, so these recipes select a suite by label and nothing here can drift away from the table.
#
# Every recipe builds first. A test recipe that runs whatever binaries happen to be lying in the
# build tree reports on a revision nobody has, and CMake and Ninja decide what is out of date — a
# recipe that tried to would be reimplementing incremental logic, which the workflow specification
# forbids.

# M11.c's seventh close. The harness's stall ceiling is a wall-clock assertion, and three successive
# allowances that tried to excuse a loaded host's share of it from inside the case were each refuted
# by a case that made the wait itself. So the premise is stated and checked from outside instead:
# a criterion that runs a timing-sensitive suite runs it through this recipe, which builds the tree
# FIRST (so the build's load is over before the host is judged), waits up to `--wait-s` for every
# other process together to use at most two cores and for CPU and I/O pressure to be low (the I/O
# half since M11.c's eighth close, whose writeback burst used no core), runs the command in a
# session of its own, and
# judges the host across the run with the command's whole process tree subtracted. A host that is
# not quiet at either point FAILS with "host too busy:" and the numbers — never a pass, never a
# skip. tools/quiet-host/ is the check; `m11a:world-budget-on-a-device` has used the same one since
# M11.c.
#
# Run a command on a QUIET HOST, or fail saying the host was not. Usage: just test-quiet-host [--profile <p>] [--wait-s <n>] -- <command...>
test-quiet-host *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    just build-engine --profile "${profile}"
    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    wrapper="${build_dir}/tools/quiet-host/cy_quiet_host"
    if [ ! -x "${wrapper}" ]; then
        echo "test-quiet-host: ${wrapper} was not built. The wrapper is Linux-only (it reads /proc);" >&2
        echo "  on another host the premise cannot be checked, and the command is NOT run bare." >&2
        exit 1
    fi
    # THE WRAPPED COMMAND INHERITS THIS RECIPE'S PROFILE. `_split` takes `--profile` out of the whole
    # argument list, the part after `--` included, so a `just test-*` inside would otherwise fall
    # back to the default profile — and, with CY_BUILD_DIR pointing at this profile's tree, would
    # reconfigure that tree as the other profile and rebuild all of it. The justfile's default
    # profile reads CY_PROFILE, so exporting it hands the same profile to every `just` inside.
    export CY_PROFILE="${profile}"
    exec "${wrapper}" ${rest}

# Several suites of different kinds as ONE command. Usage: just test-suites [--profile <p>] <kind>:<regex>...
#
# For a criterion whose premise must hold over every suite it runs: `just test-quiet-host` wraps ONE
# command, and `just` hands `{{args}}` on as text, so `-- a && b` cannot reach the wrapper as one
# shell line — the `&&` is the criterion's own shell's, and `b` runs outside the wrapper. That was
# `m6:culling` until M11.c's eighth close: its teardown suite ran bare after the wrapped unit suite.
# Every spec runs, like `test-all`, so a red suite does not hide the state of the ones after it.
test-suites *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    specs=(${rest})
    if [ ${#specs[@]} -eq 0 ]; then
        echo "test-suites: name at least one <kind>:<regex>, e.g. unit:^unit.determinism\$" >&2
        exit 2
    fi
    failed=()
    for spec in "${specs[@]}"; do
        kind="${spec%%:*}"
        regex="${spec#*:}"
        if [ "${kind}" = "${spec}" ] || [ -z "${regex}" ]; then
            echo "test-suites: '${spec}' is not <kind>:<regex>" >&2
            exit 2
        fi
        case "${kind}" in
            unit|integration|smoke|render|determinism) ;;
            *) echo "test-suites: '${kind}' is not a suite kind (unit, integration, smoke, render, determinism)" >&2
               exit 2 ;;
        esac
        if ! just _ctest "${kind}" --profile "${profile}" -R "${regex}"; then
            failed+=("${spec}")
        fi
    done
    if [ ${#failed[@]} -ne 0 ]; then
        echo "test-suites: failed — ${failed[*]}" >&2
        exit 1
    fi

# The suites a change touches are rarely all one kind, so this is the graduated recipes without the
# label: `just test-named physics` runs the unit, integration and render suites with that in their
# name. A name that matches nothing fails.
#
# Tests of any kind whose name matches a regular expression. Usage: just test-named <regex> [--profile <p>] [ctest args...]
test-named regex *args:
    @CY_NAMED_TESTS='{{regex}}' just _ctest named {{args}}

# Unit tests: sub-millisecond, no I/O. Under a minute including the build. Run on every save.
test-unit *args:
    @just _ctest unit {{args}}

# One named compiler family, end to end: build, the unit set, and the warning-scope fixture.
#
# `build-system-and-platforms`, Compiler support: the engine supports Clang 17+, GCC 13+ and MSVC
# 19.38+. The `build` legs use each host's default compiler, which on Linux is GCC by accident of the
# image; this names the family, builds into its own tree (build/<profile>-<family>), refuses a tree
# that CMake configured with any other compiler, and runs `integration.warning_scope` — a
# dependency's macro warning at its expansion site, suppressed by a bracket scoped to that
# expansion — under that compiler and the engine's own flags. CY_CC / CY_CXX override the names.
# Build and test with one named compiler family. Usage: just test-compiler <gcc|clang> [--profile <p>]
test-compiler family *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    case "{{family}}" in
        gcc)   cc="${CY_CC:-gcc}";   cxx="${CY_CXX:-g++}";     id="GNU" ;;
        clang) cc="${CY_CC:-clang}"; cxx="${CY_CXX:-clang++}"; id="Clang" ;;
        *)
            echo "test-compiler: '{{family}}' is not a compiler family this recipe names (gcc, clang)." >&2
            echo "  MSVC is the windows-x86_64 legs' own compiler." >&2
            exit 2 ;;
    esac
    export CC="${cc}" CXX="${cxx}"
    export CY_BUILD_DIR="${CY_BUILD_DIR:-build/${profile}-{{family}}}"
    echo "==> compiler    {{family}}: $("${cxx}" --version | sed -n 1p)"
    just test-unit --profile "${profile}" ${rest}

    # A tree configured earlier with another compiler keeps it whatever CC says, so the family is
    # read back from what CMake recorded rather than assumed from the environment.
    recorded="$(sed -n 's/^set(CMAKE_CXX_COMPILER_ID "\(.*\)")$/\1/p' \
        "${CY_BUILD_DIR}"/CMakeFiles/*/CMakeCXXCompiler.cmake | sed -n 1p)"
    if [ "${recorded}" != "${id}" ]; then
        echo "test-compiler: ${CY_BUILD_DIR} was configured with '${recorded}', not ${id}." >&2
        echo "  Remove the tree or set CY_BUILD_DIR to a fresh one." >&2
        exit 1
    fi
    just test-integration --profile "${profile}" -R '^integration[.]warning_scope$'

# Integration tests: subsystems together, a second each. Seconds to a couple of minutes. Before pushing.
test-integration *args:
    @just _ctest integration {{args}}

# Smoke tests: the samples, headless, asserted to exit cleanly. Thirty seconds each; a minute or two.
test-smoke *args:
    @just _ctest smoke {{args}}

# They SKIP loudly rather than fail on a machine with no GPU, and the suite is not built at all
# without a rendering backend — so this recipe is green on a continuous integration machine with no
# device, and says so, which is the only arrangement under which anybody leaves it in the set.
#
# Render tests: conventions asserted on a device, and golden images. Five seconds each.
test-render *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    argv=({{args}})
    if [ "${argv[0]:-}" = "--compare-backends" ]; then
        python3 tools/ci/compare_backend_goldens.py --selftest
        exec python3 tools/ci/compare_backend_goldens.py "${argv[@]:1}"
    fi
    exec just _ctest render ${argv[@]+"${argv[@]}"}

# Build and validate the native D3D12 backend and its first-light capture. This is one recipe so
# the Windows workflow and a developer machine exercise the same configuration, test selection and
# evidence assertion. CY_GOLDEN_CAPTURE_DIR and CY_GOLDEN_LEDGER deliberately name the artefacts;
# an unnamed temporary image cannot support the cross-backend comparison.
#
# Build and validate the native D3D12 backend and its first-light capture.
test-d3d12-golden:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    capture_dir="${CY_GOLDEN_CAPTURE_DIR:?set CY_GOLDEN_CAPTURE_DIR to the evidence directory}"
    ledger="${CY_GOLDEN_LEDGER:?set CY_GOLDEN_LEDGER to the evidence manifest}"
    build_dir="${CY_BUILD_DIR:-build/dev}"
    mkdir -p "${capture_dir}"
    if [ "${CY_D3D12_REGENERATE_DXIL:-0}" = 1 ]; then
        dxil_work="${CY_DXIL_WORK_DIR:-${RUNNER_TEMP:-${build_dir}/m11d5-dxil}}"
        pwsh -NoProfile -File tools/ci/prepare_m11d5_dxil.ps1 \
            -WorkDir "${dxil_work}" -Profile sm_6_2
    fi
    just build-engine --profile dev \
        -D CMAKE_C_COMPILER=cl \
        -D CMAKE_CXX_COMPILER=cl \
        -D CY_RENDERER_D3D12=ON \
        -D CY_RENDERER_VULKAN=OFF \
        -D CY_RENDERER_METAL=OFF \
        -D CY_SHADER_SLANG=OFF \
        -D CY_SHADER_DXIL=OFF \
        -D CY_BUILD_EDITOR=OFF
    ctest --test-dir "${build_dir}" -C Development \
        -R '^(unit.rhi_d3d12|integration.rhi_d3d12|render.golden_backends)$' \
        --output-on-failure
    if ! grep -Eq 'row backend=d3d12 .* outcome=matched ' "${ledger}"; then
        cat "${ledger}" 2>/dev/null || true
        echo "D3D12 produced no matched golden image" >&2
        exit 1
    fi

# The kind `testing-and-quality` gives its own row and its own budget, and the one row of the
# taxonomy graded by SUBJECT rather than by cost — a golden replay is a ten-second case because a
# session is ten seconds long, not because somebody let it grow. It joined the taxonomy at M10; see
# tests/determinism/CMakeLists.txt for why it was empty until then.
# THREE MODES, AND TWO OF THEM ARE THE CROSS-LEG JOB. M11.a section 4.
#
#   just test-determinism                          the suite, as every other graduated recipe
#   just test-determinism --publish-digest <path>  one leg computes its state digest and writes it
#   just test-determinism --compare-legs [--pcg] [--detmath]
#                                                  every downloaded leg's digest, compared
#
# `ci.yml`'s matrices run four legs independently. Before the cross-leg jobs, nothing published a
# digest or downloaded one to compare, which is why `m9:lockstep-cross-platform` is a declared gap and
# `m10:pcg-regeneration-cross-platform` and `m10:pcg-gpu-domain-agreement` are reported NOT
# EVALUATED. The publish and compare halves are two modes of ONE recipe rather than two recipes,
# because `developer-workflow-and-just` requires the local and remote invocations to be the same
# code path and the comparison is the half a developer cannot run without the publications.
#
# The comparison is `tools/ci/cross_leg_digests.py`, and everything it refuses to call an agreement
# is listed at the top of that file. The publication is `determinism.cross_leg`, which is a case in
# this very suite: publishing is a side effect of a test that also CHECKS what it published, so a
# leg cannot publish a digest nothing verified.
#
# Determinism: reproducibility of simulation and replication. Ten seconds each.
test-determinism *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    publish=""
    compare=0
    forwarded=()
    compare_args=()
    argv=({{args}})
    i=0
    while (( i < ${#argv[@]} )); do
        case "${argv[i]}" in
            --publish-digest)   i=$((i + 1)); publish="${argv[i]:-}" ;;
            --publish-digest=*) publish="${argv[i]#*=}" ;;
            --compare-legs)     compare=1 ;;
            --digests)          i=$((i + 1)); compare_args+=(--dir "${argv[i]:-}") ;;
            --digests=*)        compare_args+=(--dir "${argv[i]#*=}") ;;
            --pcg)              compare_args+=(--pcg) ;;
            --detmath)          compare_args+=(--detmath) ;;
            --gpu-domain)       compare_args+=(--gpu-domain) ;;
            *)                  forwarded+=("${argv[i]}") ;;
        esac
        i=$((i + 1))
    done

    # The comparison reads files and runs no engine code, so it neither builds nor needs a build —
    # on a leg that only downloads digests there is nothing to build.
    if [ "${compare}" -eq 1 ]; then
        # `${array[@]+"${array[@]}"}` and not `"${array[@]:-}"`: under `set -u` the latter expands an
        # EMPTY array to one empty argument, and `just test-determinism --compare-legs` with no
        # further flags then reaches the comparator as an unparseable argument. That is the exact
        # invocation `m11a:lockstep-agrees-across-architectures` runs.
        exec python3 tools/ci/cross_leg_digests.py ${compare_args[@]+"${compare_args[@]}"}
    fi

    if [ -n "${publish}" ]; then
        # Absolute, because CTest runs a suite in its own binary directory: a relative path here
        # would put the digest somewhere the uploading step does not look, and a job that uploaded
        # nothing would then look exactly like a job whose leg agreed.
        case "${publish}" in
            /*) ;;
            *)  publish="${PWD}/${publish}" ;;
        esac
        mkdir -p "$(dirname "${publish}")"
        export CY_CROSS_LEG_DIGEST_OUT="${publish}"
        just _ctest determinism -R '^determinism\.cross_leg$' ${forwarded[@]+"${forwarded[@]}"}
        test -s "${publish}" || {
            echo "determinism.cross_leg passed and wrote nothing to ${publish}." >&2
            echo "A leg that publishes an empty digest is a leg the comparison cannot see." >&2
            exit 1
        }
        echo "==> published this leg's digest to ${publish}"
        cat "${publish}"
        exit 0
    fi

    just _ctest determinism ${forwarded[@]+"${forwarded[@]}"}

# Every suite: unit, integration, smoke, render, determinism, and anything registered outside them.
# What CI runs.
test-all *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    failed=()
    # `unclassified` is the last pass, and it is not a suite: it runs every test that carries none
    # of the taxonomy's labels. Without it, a test registered with a bare add_test() would be run by
    # nobody — invisible to every recipe here and green in CI by never executing. Running it is the
    # honest half; the recipe also names it, because a test with no label is a test with no budget
    # and the taxonomy is where it belongs.
    for kind in unit integration smoke render determinism unclassified; do
        # Not `set -e`: a failing suite must not hide the state of the two after it. CI reads the
        # summary below, and a developer who has broken two suites should learn that in one run.
        if ! just _ctest "${kind}" {{args}}; then
            failed+=("${kind}")
        fi
    done
    echo
    if [ ${#failed[@]} -eq 0 ]; then
        echo "test-all: unit, integration, smoke, render, determinism and the unclassified pass all green"
    else
        echo "test-all: failed — ${failed[*]}" >&2
        exit 1
    fi

# Issue #15's full authoring ledger, including native VFX and displaced-material image checks.
# Run on a Metal-capable macOS host; availability-only smoke results fail the ledger.
test-issue15-acceptance:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    just build-engine --profile dev
    python3 tools/issue15_acceptance.py

# Benchmarks, compared against benchmarks/baseline.json. Pass --record to rewrite it. A minute.
test-bench *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"

    # --record is this recipe's, not the runner's: it rewrites the committed thresholds, which is a
    # reviewed step, so it is separated out here rather than passed through.
    record=""
    runner_args=()
    for argument in ${rest}; do
        if [ "${argument}" = "--record" ]; then
            record="--record"
        else
            runner_args+=("${argument}")
        fi
    done

    if [ "$(just _profile-column "${profile}" 3)" = "on" ]; then
        echo "note: profile '${profile}' has assertions on. Measurements from it are not shipping" >&2
        echo "      numbers — use --profile profile for a figure worth recording." >&2
    fi

    just build-engine --profile "${profile}"

    # The tool that decides a threshold, checked before it decides one. It costs milliseconds and it
    # has caught a real defect: recording used to keep only the last runner's thresholds.
    echo "==> selftest    benchmarks/tools/compare.py"
    python3 benchmarks/tools/compare.py --selftest

    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    results="${build_dir}/benchmarks/results"
    mkdir -p "${results}"

    status=0
    found=0
    for runner in "${build_dir}"/benchmarks/cy_bench_*; do
        [ -x "${runner}" ] || continue
        name="$(basename "${runner}")"
        # Not everything in benchmarks/ is one of the shared harness's runners.
        # `cy_bench_jobs_throughput` is built by src/core/jobs/bench/, measures a thread pool against
        # a serial baseline rather than a fixed-iteration loop, owns its own thresholds file, and has
        # its own recipe — `just test-bench-jobs`. It has no --json option, so this loop handed it an
        # argument it rejects and the recipe exited 2 before reaching the runners after it. That has
        # been true since M1 and was invisible because the alphabetically later runner was the only
        # one it hid.
        #
        # The probe is `--list`, which every cy_add_benchmark() runner answers and nothing else does,
        # rather than a list of names here that would drift the first time a second such runner
        # appears.
        if ! "${runner}" --list >/dev/null 2>&1; then
            echo "==> ${name}: not a cy_add_benchmark() runner; it has a recipe of its own" >&2
            continue
        fi
        found=1
        echo "==> ${name}"
        "${runner}" --json "${results}/${name}.json" ${runner_args[@]+"${runner_args[@]}"}
        echo "==> thresholds  benchmarks/baseline.json"
        python3 benchmarks/tools/compare.py \
            --results "${results}/${name}.json" \
            --baseline benchmarks/baseline.json ${record} || status=$?
    done

    if [ "${found}" -eq 0 ]; then
        echo "test-bench: no benchmark runners in ${build_dir}/benchmarks/" >&2
        exit 1
    fi
    exit "${status}"

# --- Shared implementation ------------------------------------------------------------------------

# The build tree for one sanitizer. Two rules, and each was a real failure before it was one.
#
# **Never CY_BUILD_DIR itself.** A sanitized tree carries -D CY_SANITIZE and instrumented binaries,
# and handing it back as the ordinary build directory makes every later `just quality-lint` lint a
# database full of sanitizer flags and every later `just run-sample` run an instrumented binary.
# CY_BUILD_DIR selects the parent instead, so an override is honoured without an ordinary tree and a
# sanitized one ever being the same directory.
#
# **Never a comma in the path.** `--sanitizer address,undefined` named a directory
# `build/sanitize-address,undefined`, and SDL3 probes the linker with
# `-Wl,--version-script=<path>.sym`. `-Wl,` splits its argument on commas, so the linker was handed
# `<...>/sanitize-address` and reported that the platform does not support version scripts —
# configuring SDL3 failed outright. It never fired locally only because everyone who ran that gate
# had CY_BUILD_DIR set to a comma-free directory, which is the rule above being broken. Any
# character that is not a letter, a digit or a hyphen becomes a hyphen.
#
# tools/ci/test_recipes.py holds both rules.
[private]
_sanitize-dir sanitizer:
    @echo "${CY_BUILD_DIR:-build}/sanitize-$(echo '{{sanitizer}}' | tr -c 'a-zA-Z0-9-' '-' | sed 's/-*$//')"

# Build, then run one kind of suite. Private: the graduated recipes above are the interface.
#
# CY_BUILD_DIR redirects the build tree, CY_JOBS sets the parallelism, and CY_TEST_JUNIT names a
# file for the machine-readable results `testing-and-quality` requires of a CI run. Everything after
# `--profile <name>` is forwarded to ctest, so `just test-unit -R harness` and `just test-unit
# --rerun-failed` work without this recipe knowing what those options mean.
[private]
_ctest kind *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    just _report-override CY_TEST_JUNIT "${CY_TEST_JUNIT:-}"

    # `--platform` is selected here and handed to the build, so `just test-unit --platform stub`
    # tests what that platform builds rather than testing the host's build and reporting the
    # platform's name. M11.d task 7.7: the requirement names build, test, deploy AND package, and
    # until this rung only `build-engine` took the flag — a test recipe silently ignoring it is the
    # "fails obscurely" the scenario is about, one step further from the developer.
    platform=()
    ctest_rest=()
    expecting=0
    for argument in ${rest}; do
        if [ "${expecting}" -eq 1 ]; then
            platform=(--platform "${argument}"); expecting=0; continue
        fi
        case "${argument}" in
            --platform)   expecting=1 ;;
            --platform=*) platform=(--platform "${argument#*=}") ;;
            *)            ctest_rest+=("${argument}") ;;
        esac
    done
    if [ "${expecting}" -eq 1 ]; then
        echo "--platform needs a name. \`just env-targets\` prints the ones that exist." >&2
        exit 2
    fi
    rest="${ctest_rest[*]:-}"

    # A PORT IS NOT A TARGET PLATFORM, and the two share this flag. M11.d task 4.4 made
    # `just build-engine --platform stub` build ONLY that port's dependency closure and its suite —
    # which is what makes `m11d:porting-surface-against-a-stub` falsifiable rather than a synonym for
    # "the tree still compiles". Handing that name on from here would build three targets and then
    # ask ctest to run fifty executables that were never built. So a port name selects the host build
    # here, and the port's own claim is the suite it carries: `integration.stub_platform` and
    # `integration.linux_native`, which this recipe runs like any other.
    # And it SAYS SO. A flag that is accepted and quietly means something else is the same defect
    # this parse exists to fix, one layer down: the developer who typed `--platform stub` and read a
    # green host suite would have no way to tell it apart from a green stub suite.
    suite=""
    case "${platform[1]:-}" in
        stub)   suite="integration.stub_platform" ;;
        native) suite="integration.linux_native" ;;
    esac
    if [ -n "${suite}" ]; then
        echo "==> --platform ${platform[1]} names a PORT, not a target platform: building the host" >&2
        echo "    and running this suite, which includes ${suite}. The port's own claim is" >&2
        echo "    \`just build-engine --platform ${platform[1]}\`, which builds its closure alone." >&2
        platform=()
    fi

    just build-engine --profile "${profile}" ${platform[@]+"${platform[@]}"}

    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    # A cross-compiled target builds into its own tree (build-engine), and ctest runs its binaries
    # through the toolchain's emulator. Under qemu a case's CPU time measures the emulator, so the
    # per-case budget takes the same factor of twenty `test-sanitize` gives an instrumented binary;
    # the native budget is the one the target's own CI leg (linux-arm64) enforces, unchanged.
    if [ -n "${platform[1]:-}" ] && [ -n "$(just _target-toolchain "${platform[1]}")" ]; then
        build_dir="${CY_BUILD_DIR:-build/${profile}-${platform[1]}}"
        if grep -q '^CY_CROSS_EMULATOR:FILEPATH=/' "${build_dir}/CMakeCache.txt" 2>/dev/null; then
            export CY_TEST_BUDGET_SCALE="${CY_TEST_BUDGET_SCALE:-20}"
        fi
    fi
    ctest_args=(--test-dir "${build_dir}" --output-on-failure)

    # A suite that matches no test is an error everywhere except `unclassified`, which is empty
    # when every test has found its place in the taxonomy. That one exception is named rather than
    # blanket, so the day a label is misspelled the run says so instead of passing. Smoke carried
    # the same exemption until task 4.1.4 landed smoke.empty_sample; it does not any more, so a
    # smoke suite that stops being registered fails here rather than reporting a vacuous pass.
    if [ "{{kind}}" = "unclassified" ]; then
        ctest_args+=(--label-exclude "^(unit|integration|smoke|render|determinism)\$" --no-tests=ignore)
    elif [ "{{kind}}" = "named" ]; then
        ctest_args+=(--tests-regex "${CY_NAMED_TESTS:?}" --no-tests=error)
    elif [ "{{kind}}" = "render" ]; then
        # The render suites are declared only when a rendering backend is compiled in
        # (tests/render/CMakeLists.txt), because every case needs a device to read back from. So an
        # empty selection here is the ordinary state of a build with CY_RENDERER_VULKAN off, and it
        # is not an error — unlike a misspelled label, which the branch below still catches.
        ctest_args+=(--label-regex "^render\$" --no-tests=ignore)
    else
        ctest_args+=(--label-regex "^{{kind}}\$" --no-tests=error)
    fi
    if [ -n "${CY_JOBS:-}" ]; then
        ctest_args+=(--parallel "${CY_JOBS}")
    fi
    if [ -n "${CY_TEST_JUNIT:-}" ]; then
        ctest_args+=(--output-junit "${CY_TEST_JUNIT}")
    fi

    if [ "{{kind}}" = "unclassified" ]; then
        echo "==> tests carrying none of the taxonomy's labels"
    elif [ "{{kind}}" = "named" ]; then
        echo "==> tests matching ${CY_NAMED_TESTS}"
    else
        echo "==> {{kind}} tests"
    fi
    started=${SECONDS}
    status=0
    ctest "${ctest_args[@]}" ${rest} || status=$?
    elapsed=$((SECONDS - started))

    # The taxonomy's fast-feedback requirement is that the unit set completes in under a minute on a
    # development machine. Reported every run, because a budget nobody sees is a budget nobody keeps.
    if [ "{{kind}}" = "unclassified" ] && [ "${status}" -eq 0 ]; then
        # ctest names them on failure; on success they are silent, and silently-passing tests
        # outside the taxonomy are exactly what this pass exists to surface.
        unclassified="$(ctest --test-dir "${build_dir}" -N \
            --label-exclude "^(unit|integration|smoke|render|determinism)\$" 2>/dev/null \
            | sed -n 's/^  Test *#[0-9]*: //p')"
        if [ -n "${unclassified}" ]; then
            echo "note: these tests carry no taxonomy label, so no graduated recipe runs them:" >&2
            printf '        %s\n' ${unclassified} >&2
            echo "      Declare them with cy_add_test(NAME <n> KIND unit|integration|smoke|render|determinism ...)" >&2
            echo "      from tests/, or set LABELS on them; that is what gives them a budget." >&2
        fi
    fi

    if [ "{{kind}}" = "unit" ]; then
        echo "==> unit suite ran in ${elapsed}s of its 60 s budget"
        if [ "${elapsed}" -gt 60 ]; then
            echo "warning: the unit set is over its budget. Move what is slow into" >&2
            echo "         tests/integration/ — the taxonomy in testing-and-quality is the rule." >&2
        fi
    fi
    exit "${status}"

# The job system's throughput, checked against benchmarks/thresholds. Pass --record to rewrite them.
test-bench-jobs *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"

    # A separate recipe from `test-bench` because this benchmark is not one of the shared harness's:
    # it measures a thread pool against a serial baseline rather than a fixed-iteration loop, and it
    # owns its own thresholds (src/core/jobs/bench/thresholds.json) and its own comparison. The
    # runner exits non-zero on a regression, so this is a gate rather than a report.
    if [ "$(just _profile-column "${profile}" 3)" = "on" ]; then
        echo "note: profile '${profile}' has assertions on. Measurements from it are not shipping" >&2
        echo "      numbers — use --profile profile for a figure worth recording." >&2
    fi

    # The runner and what it links, not the engine: in a cold tree — m1:job-throughput's, on every
    # nightly — the whole engine is over an hour of compiling for a benchmark of src/core/jobs.
    just build-engine --profile "${profile}" --target cy_bench_jobs_throughput
    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    runner="${build_dir}/benchmarks/cy_bench_jobs_throughput"
    if [ ! -x "${runner}" ]; then
        echo "test-bench-jobs: no runner at ${runner}" >&2
        echo "  It is built with the tests (CY_BUILD_TESTS); check that they are enabled." >&2
        exit 1
    fi
    echo "==> jobs throughput"
    exec "${runner}" ${rest}

# Build and run a suite under a sanitizer. Usage: just test-sanitize [--sanitizer thread|address|...] [--tests <regex>]
test-sanitize *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"

    # `core-jobs-and-concurrency` asks for a data-race detector over the concurrency suites, and
    # `testing-and-quality` asks for the unit and integration suites under ASan, UBSan and TSan at
    # least nightly. This is the one recipe both mean: it configures a sanitized tree of its own —
    # a sanitized build is not interchangeable with an ordinary one, so it never reuses build/<profile>
    # — builds it, and runs the selected tests in it.
    sanitizer="thread"
    tests="."
    leaks="on"
    expecting=""
    ctest_args=()
    for argument in ${rest}; do
        case "${expecting}" in
            sanitizer) sanitizer="${argument}"; expecting=""; continue ;;
            tests)     tests="${argument}";     expecting=""; continue ;;
            leaks)     leaks="${argument}";     expecting=""; continue ;;
        esac
        case "${argument}" in
            --sanitizer) expecting=sanitizer ;;
            --sanitizer=*) sanitizer="${argument#*=}" ;;
            --tests) expecting=tests ;;
            --tests=*) tests="${argument#*=}" ;;
            --leaks) expecting=leaks ;;
            --leaks=*) leaks="${argument#*=}" ;;
            *) ctest_args+=("${argument}") ;;
        esac
    done

    # A sanitized tree is never an ordinary one, CY_BUILD_DIR or not. Reading the override as the
    # tree to build *in* configures the developer's own build directory with -D CY_SANITIZE and
    # leaves it that way: every later `just quality-lint` then lints a compile database carrying
    # sanitizer flags, and every later `just run-sample` runs an instrumented binary. That is not
    # hypothetical — it is how `just roadmap-milestone m1` turned `just roadmap-milestone m0` red on
    # the tree it had just proved green, which is the exact regression the ledger exists to catch.
    #
    # So the override selects the *parent*, and the sanitizer names a subdirectory under it. An
    # explicit CY_BUILD_DIR is still honoured — a developer who redirects the build tree gets their
    # sanitized trees beside it — and the default is unchanged. The decision is `_sanitize-dir`
    # rather than an expression here, so that tools/ci/test_recipes.py can hold it to the rule.
    build_dir="$(just _sanitize-dir "${sanitizer}")"
    just _report-override CY_BUILD_DIR "${CY_BUILD_DIR:-}"
    echo "==> sanitize    ${sanitizer}  profile=${profile}  tree=${build_dir}"

    # THE SHADER FRONT END IS OFF IN A SANITIZED TREE, AND THIS IS THE ROOT-CAUSE FIX FOR THREE
    # SEPARATE FAILURES RATHER THAN A CONVENIENCE. M4 turned CY_SHADER_SLANG on by default in the
    # dev profile — the profile this recipe builds — so from that commit a sanitized configuration
    # instrumented a thousand targets of Slang, including generators the build itself runs. All
    # three sanitizers then failed, in third-party code, before or instead of testing anything of
    # ours:
    #
    #   address     LeakSanitizer failed the BUILD on slang-fiddle — 818 214 bytes in 3 617
    #               allocations inside `fiddle::Parser::parseFiddleNode`.
    #   thread      slang-embed could not start: "FATAL: ThreadSanitizer: unexpected memory
    #               mapping", the ASLR case cmake/sanitizers.cmake prints at configure time.
    #   undefined   smoke.shader_slang failed twice over: first on Slang's own COM smart pointer
    #               (`slang-com-ptr.h:193 … object has invalid vptr`, a check -fno-rtti has been
    #               silently disabling for engine code since M0), and then, with that quietened,
    #               on Slang failing to dlopen its own downstream plugins in the sanitized tree —
    #               "failed to load dynamic library 'slang-glslang-2026.9.2'" — which it reports as
    #               an error while still emitting valid SPIR-V.
    #
    # WHAT THIS COSTS, STATED RATHER THAN DISCOVERED: `smoke.shader_slang` is not sanitized, here or
    # in the nightly "every suite under every sanitizer". It cannot be: the suite drives a compiler
    # that loads its own plugins at run time and those plugins are not in this tree. `shader-system`
    # calls the front end a tool-time dependency and the SPIR-V passthrough the shipping path, so
    # what a sanitized run is for — the engine's own code — is unaffected. Anyone who wants the
    # front end instrumented anyway passes -D CY_SHADER_SLANG=ON here and should read the list above
    # first.
    #
    # THE TWO WRAPPERS BELOW STAY EVEN THOUGH SLANG'S ABSENCE MAKES BOTH INERT TODAY. Each is one
    # line, each is backed by a reproduction above, and both describe a property of ANY dependency
    # that runs a binary during its own build — which is the next one, not this one.
    #   * detect_leaks=0 for the BUILD only: a build-time tool's leaks are not this gate's subject.
    #     The export further down turns detection back on before ctest, so every suite is still
    #     leak-checked.
    #   * setarch -R for the BUILD when the sanitizer is thread: the same one-line fix this recipe
    #     already applies to the test run.
    build_launcher=()
    if [[ "${sanitizer}" == *thread* ]] && command -v setarch >/dev/null 2>&1; then
        build_launcher=(setarch "$(uname -m)" -R)
    fi

    ASAN_OPTIONS="${ASAN_OPTIONS:-}${ASAN_OPTIONS:+:}detect_leaks=0" \
        "${build_launcher[@]}" env CY_BUILD_DIR="${build_dir}" just build-engine \
        --profile "${profile}" -D "CY_SANITIZE=${sanitizer}" -D CY_SHADER_SLANG=OFF \
        -D CY_SHADER_DXIL=OFF

    # A sanitized binary is five to twenty times slower, which is the tool working rather than the
    # test regressing. The harness scales its per-test budget under a sanitizer already; this makes
    # the intent explicit and gives CTest room too.
    #
    # TWENTY, NOT ZERO. Through M2 this line exported 0, which does not relax the budget — it
    # switches the check off — and `tests/unit/harness/test_assertions.cpp` asserted that the scale
    # was positive, so `just test-sanitize --tests .` failed on the harness suite and the recipe
    # could not be used over the whole tree. `testing-and-quality` asks for the unit and integration
    # suites under every sanitizer at least nightly, so "the whole tree" is the case that matters.
    # Both halves are fixed (task 1.5): the harness's own suite no longer requires a positive scale,
    # and the default here is the same twenty the harness picks for itself under a sanitizer, so the
    # budget still measures something. Export CY_TEST_BUDGET_SCALE=0 deliberately to switch it off.
    export CY_TEST_BUDGET_SCALE="${CY_TEST_BUDGET_SCALE:-20}"

    # LeakSanitizer is ON by default. It was off through M0 because the trace's per-thread rings are
    # pooled for the life of the process and nothing declared them, so every suite that opened a
    # trace reported them; M1 task 2.12 closed that in src/core/diagnostics/src/lifetime.h, which
    # declares the slot and its ring at the allocation site. A leak reported here is now a defect.
    # `--leaks off` turns detection off for a bisect; it is not a state anything should be left in.
    #
    # tests/lsan-suppressions.txt carries the one thing this project cannot free, with the stack
    # that says so. `print_suppressions=1` makes every entry report its count and byte total on
    # every run, so a suppression that has stopped matching, or has started matching more than it
    # was written for, shows up in the run's own output. Found by M7's gate: `--tests text` began
    # selecting `render.virtual_texturing_gpu` when M7 added it, and the Vulkan driver's D-Bus
    # registration is fifteen allocations no engine frame appears in.
    if [ "${leaks}" = "on" ]; then
        export ASAN_OPTIONS="${ASAN_OPTIONS:-}${ASAN_OPTIONS:+:}detect_leaks=1"
        export LSAN_OPTIONS="${LSAN_OPTIONS:-}${LSAN_OPTIONS:+:}suppressions={{root}}/tests/lsan-suppressions.txt:print_suppressions=1"
    else
        export ASAN_OPTIONS="${ASAN_OPTIONS:-}${ASAN_OPTIONS:+:}detect_leaks=0"
    fi
    export UBSAN_OPTIONS="${UBSAN_OPTIONS:-}${UBSAN_OPTIONS:+:}print_stacktrace=1"
    # tests/tsan-suppressions.txt is the same discipline for ThreadSanitizer: each entry is a race
    # in third-party code with the stack and the reason written beside it.
    export TSAN_OPTIONS="${TSAN_OPTIONS:-}${TSAN_OPTIONS:+:}suppressions={{root}}/tests/tsan-suppressions.txt:print_suppressions=1"

    # ThreadSanitizer maps its shadow memory at fixed addresses and refuses to start when the
    # kernel's ASLR entropy puts the executable where it wants to be — "unexpected memory mapping"
    # on a recent Linux with vm.mmap_rnd_bits at 32. `setarch -R` disables randomisation for the
    # run, which is the documented workaround and costs nothing else.
    launcher=()
    if [ "${sanitizer}" = "thread" ] && command -v setarch >/dev/null 2>&1; then
        launcher=(setarch "$(uname -m)" -R)
    fi

    echo "==> tests       ${tests}"
    "${launcher[@]}" ctest --test-dir "${build_dir}" --output-on-failure \
        --tests-regex "${tests}" --no-tests=error ${ctest_args[@]+"${ctest_args[@]}"}
