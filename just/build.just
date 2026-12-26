# just/build.just — Build: engine, editor, tools, shaders; per profile and per platform.
#
# These recipes orchestrate. CMake and Ninja decide what is out of date, Cargo decides it for the
# editor, and the Slang toolchain for shaders; a recipe here that compared timestamps would be a
# defect against `developer-workflow-and-just`.
#
# Every recipe takes `--profile <name>` and `--platform <name>`, and reports any local override in
# effect, because a build that used a different tree or a different profile from the one the
# developer assumed is the first thing to rule out when a result makes no sense.

# Configure and build the engine. Usage: just build-engine [--profile <p>] [--platform <p>] [--target <t>]... [cmake args...]
build-engine *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    split="$(just _split {{args}})"
    IFS=$'\t' read -r profile rest <<< "$split"
    config="$(just _profile-column "$profile" 2)"
    just _report-overrides

    # The target platform is selected here and nowhere else, so `just test-unit` and
    # `just run-sample` inherit it through this recipe rather than each growing their own flag.
    #
    # `--target <t>`, once or more, builds only those targets and what they need. Configuring is
    # the same either way; a recipe that runs one binary asks for that binary rather than paying
    # for the whole tree — `test-bench-jobs` compiled every engine target in a cold profile tree to
    # run one benchmark, which grew past m1:job-throughput's hour as the tree grew.
    target=""
    only_targets=()
    cmake_args=()
    expecting=""
    for argument in ${rest}; do
        case "${expecting}" in
            platform) target="${argument}"; expecting=""; continue ;;
            target)   only_targets+=("${argument}"); expecting=""; continue ;;
        esac
        case "${argument}" in
            --platform)   expecting=platform ;;
            --platform=*) target="${argument#*=}" ;;
            --target)     expecting=target ;;
            --target=*)   only_targets+=("${argument#*=}") ;;
            *)            cmake_args+=("${argument}") ;;
        esac
    done
    if [ -n "${expecting}" ]; then
        echo "build-engine: --${expecting} needs a value" >&2
        exit 2
    fi
    # A PORT IS NOT AN OPERATING SYSTEM, and `--platform` now carries both. M11.d added two
    # implementations of the porting surface that are not cross-compilation targets — `stub`, which
    # shares no desktop assumption, and `native`, the Linux backend that is not SDL3 — and the
    # milestone ledger's `porting-surface-against-a-stub` criterion is literally
    # `just build-engine --platform stub`. Rather than invent a second flag for a question the
    # developer asks the same way ("build this for X"), the two names are recognised here and turn
    # into a RESTRICTED BUILD of that port's dependency closure and its suite.
    #
    # That restriction is the whole value of the criterion: a port's closure that links and a suite
    # that runs prove the layers above it need nothing the port does not have. Building the whole
    # tree instead would prove only that the desktop backends still compile.
    port=""
    case "${target}" in
        stub)
            port="stub"
            build_targets=(cy_platform_stub cy_test_integration_stub_platform)
            target="$(just _host-platform)"
            ;;
        native)
            port="native"
            build_targets=(cy_platform_linux_native cy_test_integration_linux_native cy_sample_empty)
            target="$(just _host-platform)"
            ;;
        *)
            build_targets=()
            target="$(just _resolve-target "${target:-${CY_TARGET_PLATFORM:-}}")"
            ;;
    esac

    # Both the profile and the configuration are passed: cmake/profiles.cmake cross-checks them, so
    # the table above cannot drift away from the one in cmake/profiles.cmake without a configure
    # error. The preset owns everything else, so building through CMake directly gives the same
    # result as building through this recipe.
    configure=(--preset "${profile}" -D "CMAKE_BUILD_TYPE=${config}")
    build=(--build --preset "${profile}")
    # A cross-compiled target (just/targets.toml names its toolchain file) gets its own tree, so a
    # cross build never reconfigures the host's: CMake refuses a toolchain change in an existing tree.
    toolchain=""
    if [ -z "${port}" ]; then
        toolchain="$(just _target-toolchain "${target}")"
    fi
    if [ -n "${toolchain}" ]; then
        configure+=(-D "CMAKE_TOOLCHAIN_FILE=${toolchain}")
        export CY_BUILD_DIR="${CY_BUILD_DIR:-build/${profile}-${target}}"
    fi
    if [ -n "${CY_BUILD_DIR:-}" ]; then
        configure+=(-B "${CY_BUILD_DIR}")
        build=(--build "${CY_BUILD_DIR}")
    fi

    # ONE BUILD AT A TIME PER TREE. Two CMake configures in one directory do not merely race, they
    # corrupt: a half-populated FetchContent checkout looks exactly like a broken dependency, and the
    # error it produces names SDL rather than the concurrency that caused it. This project lost an
    # hour to that twice — once to orphaned processes from an interrupted gate, and once to a
    # milestone ledger running while a developer built by hand — and both times the symptom was
    # blamed on the code before the cause was found.
    #
    # A second build WAITS rather than failing: it is a legitimate thing to do, it just cannot happen
    # at the same time. The wait is announced, because a build that silently blocks looks like a
    # build that hung.
    # ONE PRIMITIVE, NOT THREE. `mkdir` either creates the directory or it does not, atomically, on
    # every filesystem this project builds on; it needs no privilege and it exists everywhere. The
    # three-way flock / lockf / symlink arrangement this replaces did not:
    #
    #   * `flock` is absent from macOS and from Git Bash;
    #   * `lockf` is absent from Git Bash, and is an API rather than an executable on macOS;
    #   * `ln -s "$$"` — the fallback both of those fell through to — CANNOT SUCCEED under MSYS,
    #     which is what `just` runs a shebang recipe under on Windows. Without
    #     `winsymlinks:nativestrict` MSYS gives `ln -s` copy semantics and there is no file named
    #     after the PID to copy ("No such file or directory"); with it, making a symlink needs
    #     Developer Mode or admin ("Operation not permitted"). The loop therefore never terminated,
    #     and the Windows CI leg span at ~0% CPU until GitHub cancelled it at the six-hour default.
    #     That is CI run 36332309125, and every Windows and macOS test job was gated behind it.
    #
    # The owner's PID goes in a file inside the directory, so a crashed build leaves a lock the next
    # process can identify and reap rather than wedging the tree forever.
    lock_dir="${CY_BUILD_DIR:-build/${profile}}"
    mkdir -p "${lock_dir}"
    lock="${lock_dir}/.cy-build.lock.d"
    # THE OWNER IS A PID ON A HOST. On CI, `actions/cache` restores `build/dev` verbatim — including
    # a lock a prior job left on ANOTHER runner, whose PID means nothing here and may even match a
    # live local process. A lock naming another host is therefore stale by definition, and only one
    # naming this host is judged by `kill -0`. This replaced a purge of any lock on CI before the
    # loop, which also deleted a LIVE build's lock whenever two builds shared one runner's tree:
    # `two builds on one tree take turns` failed on every hosted runner and passed everywhere else.
    host="${HOSTNAME:-localhost}"
    me="$$@${host}"
    announced=0
    while ! mkdir "${lock}" 2>/dev/null; do
        # An empty or absent pid file is a lock whose owner has not written its PID yet, which is a
        # live owner mid-acquisition: wait rather than reap. A bare PID (no host) is this host's.
        holder="$(cat "${lock}/pid" 2>/dev/null || true)"
        owner="${holder%%@*}"
        owner_host="${holder#*@}"
        [ "${owner_host}" != "${holder}" ] || owner_host="${host}"
        stale=0
        if [[ "${owner}" =~ ^[0-9]+$ ]]; then
            if [ "${owner_host}" != "${host}" ] || ! kill -0 "${owner}" 2>/dev/null; then
                stale=1
            fi
        fi
        if [ "${stale}" -eq 1 ]; then
            # Re-read before removing: between the read above and here another waiter may have
            # reaped this lock and taken it, and deleting it then would hand the tree to two
            # builds at once. Only remove a lock that still names the stale owner we found.
            if [ "$(cat "${lock}/pid" 2>/dev/null || true)" = "${holder}" ]; then
                rm -rf "${lock}"
            fi
            continue
        fi
        if [ "${announced}" -eq 0 ]; then
            echo "==> waiting     another build holds ${lock_dir}; waiting for it to finish" >&2
            announced=1
        fi
        sleep 0.1
    done
    echo "${me}" > "${lock}/pid"
    # The ownership check prevents one build from deleting a lock another has acquired — on the
    # ordinary exit path, and on the reap path above.
    release_lock() {
        [ "$(cat "${lock}/pid" 2>/dev/null || true)" != "${me}" ] || rm -rf "${lock}"
    }
    trap release_lock EXIT

    echo "==> configure   profile=${profile}  configuration=${config}  platform=${target}"
    cmake "${configure[@]}" ${cmake_args[@]+"${cmake_args[@]}"}
    build_targets+=(${only_targets[@]+"${only_targets[@]}"})
    if [ -n "${port}" ]; then
        echo "==> build       profile=${profile}  port=${port}  targets=${build_targets[*]}"
        build+=(--target "${build_targets[@]}")
    elif [ "${#build_targets[@]}" -gt 0 ]; then
        echo "==> build       profile=${profile}  targets=${build_targets[*]}"
        build+=(--target "${build_targets[@]}")
    else
        echo "==> build       profile=${profile}"
    fi
    cmake "${build[@]}" --parallel "$(just _jobs)"

# Build everything this milestone has: the engine, its tools, and the editor. Shaders are their own
# recipe — `build-shaders` compiles the set for every target and compares what they declare, which is
# not something every build wants to pay for.
#
# Build everything there is to build: the engine, its tools, and the editor.
build-all *args:
    @just build-engine {{args}}
    @just build-editor {{args}}

# Cross-compile the native Metal iOS sample. Usage: just build-ios [simulator|device]
build-ios target="simulator":
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    case "{{target}}" in
        simulator|device) ;;
        *) echo "build-ios: target must be 'simulator' or 'device'" >&2; exit 2 ;;
    esac
    preset="ios-{{target}}"
    # The explicit stress recipe reuses the device cache. Normal builds must reset that option.
    configure=(--preset "${preset}" -D CY_IOS_RTS_STRESS=OFF)
    if [ -n "${CY_IOS_BUNDLE_IDENTIFIER:-}" ]; then
        configure+=(-D "CY_IOS_BUNDLE_IDENTIFIER=${CY_IOS_BUNDLE_IDENTIFIER}")
    fi
    if [ -n "${CY_IOS_DEVELOPMENT_TEAM:-}" ]; then
        configure+=(-D "CY_IOS_DEVELOPMENT_TEAM=${CY_IOS_DEVELOPMENT_TEAM}")
    fi
    echo "==> configure   ${preset}"
    cmake "${configure[@]}"
    echo "==> build       cy_sample_ship_ios  configuration=Development"
    cmake --build --preset "${preset}" --parallel "$(just _jobs)"

# Build the engine's command-line tools and code generators. CY_BUILD_TOOLS is on by default.
build-tools *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    # Several of M0's tools — the layer check, the header generators, the trace reader — are Python
    # scripts that recipes invoke directly and that nothing compiles. What this recipe builds is the
    # compiled half, under tools/, which CY_BUILD_TOOLS gates.
    just build-engine {{args}} -D CY_BUILD_TOOLS=ON

# Cargo owns the editor's compilation, as the justfile's header says: this recipe orchestrates and
# does not reimplement it. What it adds is the two things `just` is for — mapping the workflow's
# profile onto Cargo's, and putting the output where a milestone's build trees go rather than in
# editor/target/.
#
# `--generate` rewrites the SDK bindings from the ABI description before building. It is a flag
# rather than a separate recipe because generation is a step of building the editor: the alternative
# is a developer who edits `src/abi/include/cy/abi/cy_abi.h` and discovers the mismatch as a test
# failure with no obvious cause. `cargo test -p cy-editor-sdk` fails when the committed bindings are
# stale, so the currency check runs whether or not this flag was passed.
#
# `--platform <id>` asks for the editor of a target in just/targets.toml. The editor is built
# natively for its host, so a target it cannot serve — a cross-compiled or a mobile one — is
# refused here with the table's reason, before Cargo runs, rather than left half-built.

# Build the Rust editor workspace. Usage: just build-editor [--profile <p>] [--platform <id>] [--generate] [cargo args...]
build-editor *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-overrides

    generate=""
    platform=""
    expecting=""
    cargo_args=()
    for argument in ${rest}; do
        if [ -n "${expecting}" ]; then
            platform="${argument}"
            expecting=""
            continue
        fi
        case "${argument}" in
            --generate) generate=yes ;;
            --platform) expecting=platform ;;
            --platform=*) platform="${argument#*=}" ;;
            *) cargo_args+=("${argument}") ;;
        esac
    done
    if [ -n "${expecting}" ]; then
        echo "build-editor: --platform needs a value" >&2
        exit 2
    fi
    if [ -n "${platform:-${CY_TARGET_PLATFORM:-}}" ]; then
        just _editor-target "${platform:-${CY_TARGET_PLATFORM:-}}"
    fi

    if [ -n "${generate}" ]; then
        echo "==> generate    the Rust SDK bindings from src/abi/include/cy/abi/cy_abi.h"
        python3 tools/gen/rust/sdk_gen.py
    fi

    cargo_profile="$(just _cargo-profile "${profile}")"
    export CARGO_TARGET_DIR="$(just _editor-target-dir)"
    # Passed to the workspace so that `tests/profiles.rs` can assert that the binary it is running
    # in was compiled with the assertions its row of the profile table declares. Without it the
    # mapping is checked as text and never as behaviour.
    export CY_EDITOR_PROFILE="${profile}"

    # Every rustc through the machine-wide job pool, as every CMake compile is — `_cargo-pool`.
    eval "$(just _cargo-pool)"

    echo "==> cargo build profile=${profile}  cargo-profile=${cargo_profile}  target=${CARGO_TARGET_DIR}"
    cargo build --manifest-path editor/Cargo.toml --profile "${cargo_profile}" \
        --jobs "$(just _jobs)" ${cargo_args[@]+"${cargo_args[@]}"}

# WHY THESE LIVE HERE RATHER THAN IN just/quality.just AND just/test.just. They belong there, and
# whoever owns those files should call this recipe from them — `quality-format-check`,
# `quality-lint` and `test-all` cover C and C++ only, and an editor whose Rust is linted by nobody
# is the shape of defect this project has already paid for twice. They are here because this change
# owns just/build.just and not those two, and a gate that exists in a file nobody runs is worse than
# one that exists in the wrong file.
#
# Five gates, in increasing cost:
#   * the SDK generator's own selftest, which edits the live C header in memory and checks that the
#     generator refuses what it should. It is first because it is the cheapest and because a broken
#     generator makes every failure after it harder to read.
#   * rustfmt. Note that it formats a crate by walking the module tree from the crate root and has
#     no stable way to skip a module, so it reaches the generated bindings whatever file list it is
#     given. That is why `tools/gen/rust/sdk_gen.py` writes its output THROUGH rustfmt: the
#     formatting gate and the currency gate would otherwise disagree by construction, each undoing
#     what the other requires.
#   * clippy with the workspace's lint table, which denies pedantic. Warnings are errors.
#   * the tests, which include the layering, safety and profile-mapping checks.
#   * editor isolation: an editor-only change rebuilds the editor and runs no CMake or Ninja
#     (tools/ci/test_editor_isolation.py).

# Check the editor: rustfmt, clippy and its tests. Usage: just build-editor-check [--profile <p>]
build-editor-check *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-overrides

    cargo_profile="$(just _cargo-profile "${profile}")"
    export CARGO_TARGET_DIR="$(just _editor-target-dir)"
    export CY_EDITOR_PROFILE="${profile}"

    echo "==> generator   tools/gen/rust/tests/run_tests.py"
    python3 tools/gen/rust/tests/run_tests.py

    echo "==> rustfmt     the editor's hand-written sources"
    sources=()
    while IFS= read -r source; do
        sources+=("${source}")
    done < <(just _editor-rust-files)
    rustfmt --edition 2024 --check "${sources[@]}"
    echo "rustfmt: ${#sources[@]} file(s) match editor/rustfmt.toml"

    eval "$(just _cargo-pool)"
    echo "==> clippy      profile=${profile}"
    cargo clippy --manifest-path editor/Cargo.toml --profile "${cargo_profile}" \
        --all-targets --jobs "$(just _jobs)" ${rest}

    echo "==> cargo test  profile=${profile}"
    # --jobs bounds the compile; the test harness picks its own thread count, all of them, unless
    # RUST_TEST_THREADS says otherwise. A caller's own RUST_TEST_THREADS still wins.
    export RUST_TEST_THREADS="${RUST_TEST_THREADS:-$(just _jobs)}"
    cargo test --manifest-path editor/Cargo.toml --profile "${cargo_profile}" \
        --jobs "$(just _jobs)" ${rest}

    # Editor-only work rebuilds the editor and nothing of the engine (build-system-and-platforms,
    # Rust toolchain integration). Cheap here: the binary is already built by the tests above.
    echo "==> isolation   an editor change rebuilds the editor, never the engine"
    python3 tools/ci/test_editor_isolation.py

# Format the editor's hand-written Rust in place.
build-editor-format:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    sources=()
    while IFS= read -r source; do
        sources+=("${source}")
    done < <(just _editor-rust-files)
    rustfmt --edition 2024 "${sources[@]}"
    echo "build-editor-format: formatted ${#sources[@]} file(s)"

# Install and select the Rust toolchain this repository declares, and print what it selected.
#
# WHY THIS IS A RECIPE AND NOT FOUR LINES IN A WORKFLOW. `just ci-check` refuses a workflow step that
# is not a recipe, and it is right to: a version pinned in a YAML file is a version a developer
# cannot reproduce and a reviewer has to read a workflow to discover. It is also the third place the
# minimum supported version would otherwise be written down — after `editor/Cargo.toml` and
# `rust-toolchain.toml` — and three copies of a number is two too many.
#
# So the version comes from `rust-toolchain.toml`, which is the file rustup itself reads, and
# `crates/cy-editor-app/tests/toolchain.rs` fails if it and `editor/Cargo.toml` ever disagree.
#
# AN INSTALL THAT DID NOT TAKE IS REMOVED AND MADE AGAIN, up to three times. A nightly shard's rustup
# reported the toolchain "installed - (error reading rustc version)" and then "'cargo' is not
# installed" (run 40266516833): a download that ended short leaves a toolchain rustup believes is
# there, and every later install call answers "unchanged". Running `rustc` and `cargo` through it is
# the only check that sees that.
#
# Install the editor's pinned Rust toolchain, and prove it runs.
build-editor-toolchain:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    version="$(just _editor-toolchain)"
    echo "==> toolchain   ${version}, from rust-toolchain.toml"
    # A FAILED INSTALL IS RETRIED TOO, not only one that installed and does not run. A hosted image
    # whose own toolchain already carries a component can refuse the install outright (rustup's
    # "detected conflict" on clippy's binaries), and under `set -e` that ended the recipe on the
    # first attempt. Removing the half-installed toolchain and installing again is the remedy for
    # both.
    for attempt in 1 2 3; do
        if rustup toolchain install "${version}" --profile minimal --component rustfmt --component clippy &&
           rustup run "${version}" rustc --version >/dev/null 2>&1 &&
           rustup run "${version}" cargo --version >/dev/null 2>&1; then
            break
        fi
        if [ "${attempt}" = 3 ]; then
            echo "build-editor-toolchain: ${version} did not install with rustc and cargo running, three times" >&2
            exit 1
        fi
        echo "==> toolchain   ${version} did not install or does not run (attempt ${attempt}); removing it and installing again" >&2
        rustup toolchain uninstall "${version}" || true
    done
    rustup default "${version}"
    cargo --version
    rustc --version

# The toolchain rust-toolchain.toml selects.
[private]
_editor-toolchain:
    @grep -m1 '^channel' "{{root}}/rust-toolchain.toml" | sed 's/.*"\(.*\)".*/\1/'

# The Cargo profile a workflow profile maps to, from the profile table. Column 5.
[private]
_cargo-profile profile:
    @just _profile-column {{profile}} 5

# The path of one of the editor workspace's binaries, for a workflow profile. Cargo's own `dev`
# profile writes to `debug/`; every other profile writes to a directory of its own name.
[private]
_editor-binary profile name:
    #!/usr/bin/env bash
    set -euo pipefail
    cargo_profile="$(just _cargo-profile {{profile}})"
    target_dir="$(just _editor-target-dir)"
    if [ "${cargo_profile}" = "dev" ]; then
        echo "${target_dir}/debug/{{name}}"
    else
        echo "${target_dir}/${cargo_profile}/{{name}}"
    fi

# Where the editor's build output goes.
#
# `build/editor/` by default, never editor/target/: a build tree belongs under build/ with the
# others, so that `just build-clean` and a milestone's per-label trees mean the same thing for
# Cargo as they do for CMake. CY_BUILD_DIR redirects it the way it redirects the engine's.
#
# AN ABSOLUTE CY_BUILD_DIR IS A PATH, NOT A FRAGMENT. This line read
# `{{root}}/${CY_BUILD_DIR:-build}/editor` unconditionally, so an absolute override produced
# `<root>/<root>/<override>/editor` — a second copy of the tree written INSIDE the source
# directory, three gigabytes of it, while every consumer looked for the editor under the override
# itself. M10's gate found it: `just build-editor` reported success in twenty-five seconds and
# `integration.editor_session_selftest`, `smoke.editor_session` and `smoke.authoring` then failed
# with "cyberdyne-editor is not at <override>/editor/debug/cyberdyne-editor. Build it with: just
# build-editor" — the recipe that had just run. Nothing else joined: `build-engine` hands the
# override to `cmake -B`, and `_ctest`, `run-*` and `_sanitize-dir` are relative to the root they
# cd into. tools/ci/test_recipes.py holds this.
[private]
_editor-target-dir:
    #!/usr/bin/env bash
    set -euo pipefail
    directory="${CY_BUILD_DIR:-build}"
    case "${directory}" in
        /*) echo "${directory}/editor" ;;
        *)  echo "{{root}}/${directory}/editor" ;;
    esac

# The files rustfmt is pointed at.
#
# It reaches more than these: rustfmt walks each crate's module tree from its root, so naming
# src/lib.rs also formats every `mod` below it, including the generated bindings. The list excludes
# src/generated/ anyway, because naming a file rustfmt would reach regardless says something untrue
# about who owns it — and the generator, which writes its output through rustfmt, is what keeps the
# two gates agreeing.
[private]
_editor-rust-files:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    find editor -type d \( -name target -o -name generated \) -prune -o \
        -type f -name '*.rs' -print | sort

# M11.c tasks 1.5-1.7. `shader-system`'s pipeline step 4 is "SPIR-V retained (Vulkan), or translated (MSL
# for Metal, DXIL for D3D12)"; until this rung the front end emitted only the first and this recipe
# refused with a milestone label. M11.d's first task is a Metal and a D3D12 backend and cannot start
# without the other two, which is why both rungs' ledgers carry the same claim from opposite sides.
#
# EMITTING A FILE IS NOT THE CLAIM, and this recipe is written so that it cannot become one. What it
# runs compiles the SAME graph for each target and compares what the artefacts DECLARE — the entry
# point, the stage, the workgroup, and the parameters with their kinds. A stub that wrote the SPIR-V
# out twice under two names passes a file-exists check and fails every one of those. See
# tools/shaders/README.md.
#
# `--targets` prints the table and compiles nothing, which is what a caller asking "what can this
# machine do" wants; the table is PROBED — each target is answered by compiling a shader for it.

# Compile the Slang shader set for every target this build emits and compare what they declare.
build-shaders *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-overrides

    list_only=""
    tool_args=()
    for argument in ${rest}; do
        case "${argument}" in
            --targets) list_only=yes ;;
            *) tool_args+=("${argument}") ;;
        esac
    done

    # The tool is part of the engine's build, so this recipe builds it the way every other recipe
    # builds what it runs rather than asking the developer to have done it first.
    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    just build-engine --profile "${profile}" > /dev/null
    tool="${build_dir}/tools/shaders/cy_shaderc"
    if [ ! -x "${tool}" ]; then
        echo "build-shaders: ${tool} was not built." >&2
        echo "  The shader front end is behind CY_SHADER_SLANG, which is off in the Profile and" >&2
        echo "  Shipping profiles because \`shader-system\` requires a shipping build to contain no" >&2
        echo "  Slang compiler. Use --profile dev, or configure with -D CY_SHADER_SLANG=ON." >&2
        exit 1
    fi

    if [ -n "${list_only}" ]; then
        echo "==> targets     ${tool}"
        exec "${tool}" targets
    fi

    echo "==> shaders     profile=${profile}  ${tool}"
    exec "${tool}" build ${tool_args[@]+"${tool_args[@]}"}

# Remove build output. Names exactly what it removes and confirms; --yes for CI. Scoped by target.
build-clean *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    IFS=$'\t' read -r profile rest <<< "$(just _split {{args}})"
    just _report-overrides

    assume_yes=""
    targets=()
    for argument in ${rest}; do
        case "${argument}" in
            --yes | -y) assume_yes=yes ;;
            -*) echo "build-clean: unknown option '${argument}'" >&2
                echo "  Usage: just build-clean [--profile <p>] [--yes] [target...]" >&2
                exit 2 ;;
            *)  targets+=("${argument}") ;;
        esac
    done

    build_dir="${CY_BUILD_DIR:-build/${profile}}"
    if [ ! -d "${build_dir}" ]; then
        echo "build-clean: nothing to remove — ${build_dir} does not exist"
        exit 0
    fi

    # Scoped: naming targets removes what ninja built for them and for their inputs, and leaves the
    # rest of the tree — and the configuration — alone. Asking ninja is the whole implementation; a
    # recipe that deleted the files it believed were a target's would be reimplementing dependency
    # tracking, which the workflow specification forbids.
    if [ "${#targets[@]}" -gt 0 ]; then
        echo "==> clean       ${targets[*]}  in ${build_dir}"
        just _confirm "remove what ninja built for ${targets[*]} and its inputs" "${assume_yes}"
        ninja -C "${build_dir}" -t clean "${targets[@]}"
        exit 0
    fi

    echo "==> clean       ${build_dir}"
    echo "    this removes the whole build tree, including the fetched dependency sources:"
    du -sh "${build_dir}" 2>/dev/null || true
    just _confirm "remove ${build_dir} and everything under it" "${assume_yes}"
    rm -rf "${build_dir}"
    echo "build-clean: removed ${build_dir}"

# --- Shared implementation ------------------------------------------------------------------------

# How many jobs a recipe runs at once: CY_JOBS when it is set, and otherwise EVERY CORE BUT TWO.
#
# WHY NOT ALL OF THEM. Ninja's own default is cores + 2, Cargo's and clang-tidy's `xargs -P` were
# the core count, and the milestone ledger runs several of those at once. On the 24-core
# workstation the ledger closes on, that left nothing for the desktop, the agents driving the run,
# or the timing-sensitive tests running beside a build — `m11a:world-budget-on-a-device` measures a
# 10.8 ms worst frame on a quiet host and 58-286 ms on a loaded one. Two cores are the machine's.
#
# THIS IS ONE BUILD'S SHARE. Two builds at once would still take cores - 2 EACH; what keeps the
# machine-wide total at cores - 2 is the job pool every compile and link goes through
# (cmake/jobpool.cmake, tools/workflow/job_slot.py), and `_job-slots` below for what CMake does not
# compile. A CONTINUOUS-INTEGRATION RUNNER (`CI` set) keeps every core: nobody sits at it.
#
# ctest is deliberately NOT given this number. It runs one test at a time unless CY_JOBS says
# otherwise, and that is kept: the suites carry wall-clock budgets that a parallel run would break.
# The arithmetic is tools/workflow/jobs.sh, the one copy of it; tools/ci/test_recipes.py fails if a
# recipe goes back to asking for every core.
[private]
_jobs:
    @bash "{{root}}/tools/workflow/jobs.sh" build

# The prefix that puts a command that is not a CMake compile — a rustc, a clang-tidy — into the same
# machine-wide pool of `jobs.sh machine` slots the CMake launchers use. Empty on a CI runner (`CI`
# set), with CY_JOB_POOL=OFF, on Windows, and without python3; a caller then runs the command bare.
[private]
_job-slots:
    #!/usr/bin/env bash
    set -euo pipefail
    # Windows answers `uname -s` in more than one spelling, and the pool is wired on none of them.
    # Git Bash says MINGW64_NT-*, but a `just` shebang recipe runs through MSYS's env and says
    # MSYS_NT-* — which the MINGW-only test missed, so every Windows caller was handed a slot prefix
    # and then failed trying to run it.
    case "$(uname -s)" in
        Windows_NT | MINGW* | MSYS* | CYGWIN*) exit 0 ;;
    esac
    if [ -n "${CI:-}" ] || [ "${CY_JOB_POOL:-ON}" = "OFF" ] || ! command -v python3 >/dev/null 2>&1; then
        exit 0
    fi
    # ONE ARGUMENT PER LINE, because the repository path may contain a space: a caller splitting a
    # single-line answer on whitespace tears the script path in half and runs python3 against its
    # first fragment. The callers read this back a line at a time.
    printf '%s\n' python3 -I -S "{{root}}/tools/workflow/job_slot.py" \
        --slots "$(bash "{{root}}/tools/workflow/jobs.sh" machine)" --

# The environment that puts every rustc Cargo starts into the same pool, printed as `export` lines
# for `eval`. Cargo's RUSTC_WRAPPER names one program and passes it no options, so job_slot.py reads
# them from the environment; a link or a codegen-heavy crate gets up to three more slots that are free
# at that moment as jobserver tokens, and no more. rustc KEEPS a jobserver where a C++ link gets none
# (cmake/jobpool.cmake): it is a cooperative client that proceeds on its implicit token and compiles
# on one thread when the pipe is empty, whereas GCC's LTO deadlocks on an empty pipe. Nothing is
# printed when `_job-slots` is empty or the caller already chose a RUSTC_WRAPPER (sccache, say):
# theirs wins.
[private]
_cargo-pool:
    #!/usr/bin/env bash
    set -euo pipefail
    if [ -n "${RUSTC_WRAPPER:-}" ] || [ -z "$(just _job-slots)" ]; then
        exit 0
    fi
    echo "export RUSTC_WRAPPER='{{root}}/tools/workflow/job_slot.py'"
    echo "export CY_JOB_SLOTS='$(bash "{{root}}/tools/workflow/jobs.sh" machine)'"
    echo "export CY_JOB_SLOT_JOBSERVER=1 CY_JOB_SLOT_MAX_EXTRA=3"

# The platform a build targets, or a diagnostic saying why this host cannot produce it.
#
# `developer-workflow-and-just` requires that a target which cannot be built on the current host is
# reported with what is required, rather than failing somewhere inside CMake. THE ANSWER IS A TABLE
# NOW, not an `if`. Until M11.d this recipe compared the request against the host and printed one
# sentence for every difference — the same words about `macos` (supported, wrong machine), about
# `android` (no port exists) and about `macoss` (a typo), naming a milestone that had already
# closed. A developer could not tell those three apart.
#
# `just/targets.toml` is the table and tools/workflow/targets.py reads it; `just env-targets` prints
# it, and the three refusals carry three different messages and three different exit statuses — 2
# for a target this host cannot produce, 3 for one that does not exist. The table's `owner` field is
# checked against `record.MILESTONES` at load, so a refusal cannot tell a developer to wait for a
# milestone that is not on the ladder. See tools/workflow/README.md.
[private]
_resolve-target requested:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    # setup-python installs python.exe on Windows. Prefer that explicit native executable there:
    # the Windows ARM image also exposes a `python3` App Execution Alias which redirects to WSL and
    # fails before this script starts. Unix hosts do not have python.exe and use their normal
    # python3 command.
    if command -v python.exe >/dev/null 2>&1; then
        exec python.exe tools/workflow/targets.py resolve '{{requested}}'
    fi
    exec python3 tools/workflow/targets.py resolve '{{requested}}'

# The CMake toolchain file a target cross-compiles with, or nothing for a native target.
_target-toolchain target:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if command -v python.exe >/dev/null 2>&1; then
        exec python.exe tools/workflow/targets.py toolchain '{{target}}'
    fi
    exec python3 tools/workflow/targets.py toolchain '{{target}}'

# Refuse, with the table's reason, a target the editor does not build for.
_editor-target target:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"
    if command -v python.exe >/dev/null 2>&1; then
        exec python.exe tools/workflow/targets.py editor '{{target}}'
    fi
    exec python3 tools/workflow/targets.py editor '{{target}}'

# Reclaim the build directories nothing is using.
# Usage: just build-reap [--older-than <minutes>] [--keep <name>] [--in <directory>] [--apply]
#
# WHY THIS EXISTS. Hard rule 11 gives every agent its own build directory and NOTHING collects them.
# Twice now the tree has had to be cleared by hand — 218 GB, then 892 GB across 106 directories — and
# the second time the shortage had already blocked a criterion: `m10:four-profiles` needs four engine
# trees plus four `test-all` passes and there was no room for them. A build tree is pure derived state,
# rebuildable from a committed source tree, so the only question a reaper has to answer correctly is
# WHICH ONES ARE IN USE.
#
# It answers that five ways, and every one of them has to say yes before a directory is removed:
#   * no process has its working directory inside it (/proc/*/cwd),
#   * it has not been written to inside --older-than minutes (default 120), which is what protects a
#     tree a build is writing to from OUTSIDE this machine's process table,
#   * it is not named by --keep,
#   * it is not `ledger-matrix`, the ledger's shared build matrix (tools/roadmap/matrix.py), and
#   * it holds no `.cy-keep` marker, at its top or one level down. `just roadmap-milestone` writes one
#     into the tree it evaluates in, and matrix.py into the matrix; the marker's first line is the
#     reason, and deleting the file is how a tree is let go.
#
# WHY THE LAST TWO. Between M11.c's fourth and fifth closes this recipe, applied, removed
# `build/m11c-final` — the ledger's warm tree, idle for more than two hours between two runs, which
# is exactly what a tree between two closes looks like. The fifth close then built every per-label
# tree from empty and took 7 h 28 m. Age and a process table cannot tell "abandoned" from "between
# two ledger runs"; only the ledger can, so it says so in the tree. tools/ci/test_recipes.py applies
# this recipe to a scratch directory and fails if a marked tree or the matrix is removed.
#
# `--in <directory>` reaps somewhere other than build/ — for that test, and nothing else needs it.
#
# DRY RUN BY DEFAULT. It prints what it would remove and stops; `--apply` is what deletes. That is the
# opposite of most cleanup tools and deliberate: the cost of keeping a stale tree is disk, and the cost
# of removing a live one is somebody's multi-hour run.
#
# Remove idle build trees. A dry run unless --apply. Usage: just build-reap [--minutes <n>] [--keep <name>]... [--apply]
build-reap *args:
    #!/usr/bin/env bash
    set -euo pipefail
    cd "{{root}}"

    # BIND THE RECIPE'S ARGUMENTS TO $@ BEFORE PARSING THEM. Without this the loop below reads an
    # empty positional list, every flag is silently ignored, and the recipe reports a dry run whatever
    # it was asked for — which is what the self-test caught: --keep, --older-than and --apply all did
    # nothing. `just` interpolates {{args}} as text, it does not set $@.
    set -- {{args}}

    minutes=120
    apply=0
    keep=()
    trees=build
    while (($#)); do
        case "$1" in
            --older-than) minutes="$2"; shift 2 ;;
            --keep)       keep+=("$2");  shift 2 ;;
            --in)         trees="$2";    shift 2 ;;
            --apply)      apply=1;       shift ;;
            *) echo "build-reap: unknown argument '$1'" >&2; exit 2 ;;
        esac
    done

    if [[ ! -d "${trees}" ]]; then
        echo "build-reap: no ${trees}/ directory; nothing to reap"
        exit 0
    fi

    # A directory whose name a running process sits inside is live whatever its timestamp says.
    active=()
    while IFS= read -r cwd; do
        case "$cwd" in
            */build/*) active+=("$(basename "${cwd#*/build/}" | cut -d/ -f1)") ;;
        esac
    done < <(readlink /proc/*/cwd 2>/dev/null || true)

    reaped=0
    kept=0
    freed=0
    for path in "${trees}"/*/; do
        name="$(basename "$path")"
        skip=""
        for k in ${keep[@]+"${keep[@]}"}; do
            [[ "$name" == "$k" ]] && skip="named by --keep"
        done
        [[ "$name" == "ledger-matrix" ]] && skip="the ledger's shared build matrix"
        marker="$(find "$path" -mindepth 1 -maxdepth 2 -name .cy-keep -type f -print -quit 2>/dev/null)"
        if [[ -z "$skip" ]] && [[ -n "$marker" ]]; then
            skip="marked by ${marker#"$path"}: $(head -n 1 "$marker" 2>/dev/null)"
        fi
        for a in ${active[@]+"${active[@]}"}; do
            [[ "$name" == "$a" ]] && skip="a process is inside it"
        done
        if [[ -z "$skip" ]] && [[ -n "$(find "$path" -maxdepth 0 -mmin "-${minutes}" 2>/dev/null)" ]]; then
            skip="written to within ${minutes} minutes"
        fi

        size="$(du -sm "$path" 2>/dev/null | cut -f1)"
        if [[ -n "$skip" ]]; then
            printf '  keep    %-28s %6s MB  (%s)\n' "$name" "${size:-?}" "$skip"
            kept=$((kept + 1))
            continue
        fi
        printf '  reap    %-28s %6s MB\n' "$name" "${size:-?}"
        reaped=$((reaped + 1))
        freed=$((freed + ${size:-0}))
        if ((apply)); then
            rm -rf -- "$path"
        fi
    done

    if ((apply)); then
        echo "build-reap: removed ${reaped} directory(ies), ${freed} MB; kept ${kept}"
    else
        echo "build-reap: would remove ${reaped} directory(ies), ${freed} MB; kept ${kept}"
        echo "build-reap: this was a DRY RUN — pass --apply to remove them"
    fi
