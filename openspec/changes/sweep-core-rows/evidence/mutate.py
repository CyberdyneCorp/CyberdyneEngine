#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the engine-architecture, core-jobs-and-concurrency,
core-memory-and-containers, core-assets-and-io and core-platform-abstraction requirement sweep.

Every `test:` entry the sweep keeps for these five rows in tools/roadmap/requirements-coverage.toml
names ONE case. A mapping is done when the behaviour its requirement names has been deleted and that
case went red. Each mutation below replaces one exact snippet (which must occur once), rebuilds the
named test target in `build/dev`, runs the NAMED case alone, restores the file and verifies its md5.
A mutation whose case still passes is written as SURVIVED and makes the driver exit non-zero.
`expect_build_failure` marks the one mutation whose proof is that the build refuses it.
Output: falsification.txt beside this file.

Run after `just build-engine --profile dev`:
    python3 openspec/changes/sweep-core-rows/evidence/mutate.py [name...]
"""
import hashlib
import os
import pathlib
import re
import signal
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
OUT = HERE / "falsification.txt"
BUILD = ROOT / "build/dev"
TIMEOUT_S = 300
JOBS = os.environ.get("CY_JOBS", "4")

MEM = "src/core/memory"
JOBS_SRC = "src/core/jobs"

UNIT_MEMORY = ("cy_test_unit_memory",)
INT_MEMORY_DIAG = ("cy_test_integration_memory_diagnostics",)
UNIT_JOBS = ("cy_test_unit_jobs",)
INT_JOBS_SYSTEM = ("cy_test_integration_jobs_system",)
INT_JOBS_SCHEDULE = ("cy_test_integration_jobs_schedule",)
INT_JOBS_COROUTINES = ("cy_test_integration_jobs_coroutines",)
INT_JOBS_BLOCKING = ("cy_test_integration_jobs_blocking",)
INT_JOBS_DETERMINISM = ("cy_test_integration_jobs_determinism",)
INT_JOBS_COMMAND_QUEUE = ("cy_test_integration_jobs_command_queue",)
INT_JOBS_DIAGNOSTICS = ("cy_test_integration_jobs_diagnostics",)
UNIT_RUNTIME = ("cy_test_unit_runtime",)
INT_RUNTIME_SIM = ("cy_test_integration_runtime_simulation",)
SMOKE_STARTUP = ("cy_test_smoke_startup_order", "cy_runtime_startup_probe")
ASSETS = "src/core/assets"
UNIT_ASSETS = ("cy_test_unit_assets",)
INT_ASSETS_IO = ("cy_test_integration_assets_io",)
INT_ASSETS_LOADING = ("cy_test_integration_assets_loading",)
INT_ASSETS_STREAMING = ("cy_test_integration_assets_streaming",)
INT_COOK_PATH = ("cy_test_integration_cook_path",)
INT_SDL3_INJECTOR = ("cy_test_integration_sdl3_injector",)
SMOKE_FIRST_PERSON = ("cy_test_smoke_first_person_play", "cy_sample_first-person")

# (name, requirement, file, before, after, targets, case[, expect_build_failure])
MUTATIONS = [
    # --- engine-architecture ---------------------------------------------------------------------
    ("e01_exceptions_back_on", "C++20 as the implementation language",
     "src/runtime/tests/CMakeLists.txt",
     "            \"${cy_runtime_tests_dir}/test_servers.cpp\"\n        DEPENDENCIES cy::runtime)\n",
     "            \"${cy_runtime_tests_dir}/test_servers.cpp\"\n        DEPENDENCIES cy::runtime)\n"
     "    target_compile_options(cy_test_unit_runtime PRIVATE -fexceptions -frtti)\n",
     UNIT_RUNTIME, "the engine is compiled without exceptions or RTTI, in C++20", True),
    ("e02_failed_stage_not_unwound", "Deterministic startup and shutdown",
     "src/runtime/src/runtime.cpp",
     "                unwind();\n                return entered;",
     "                return entered;",
     SMOKE_STARTUP, "a stage that fails unwinds every stage entered, in reverse, and names itself"),
    ("e03_tick_cap_ignored", "Main loop with fixed simulation and variable rendering",
     "src/core/determinism/src/clock.cpp",
     "result.ticks = static_cast<u32>(available < cap ? available : cap);",
     "result.ticks = static_cast<u32>(available);",
     INT_RUNTIME_SIM, "a slow frame is bounded and a fixed-step frame ignores the clock"),
    ("e04_flush_reverses_submission", "Deferred command queue",
     "src/runtime/src/frame_commands.cpp",
     "(right.order == left.order && right.sequence < left.sequence);",
     "(right.order == left.order && right.sequence > left.sequence);",
     INT_RUNTIME_SIM, "frame commands are deferred to the flush point, in submission order"),
    # --- core-jobs-and-concurrency ---------------------------------------------------------------
    ("j01_second_system_admitted", "Single job system owns all worker threads",
     f"{JOBS_SRC}/src/job_system.cpp",
     "    if (detail::current_impl() != nullptr) {\n        return fail(ErrorCode::AlreadyExists,",
     "    if (detail::current_impl() != nullptr && false) {\n        return fail(ErrorCode::AlreadyExists,",
     INT_JOBS_SYSTEM, "only one job system owns the worker threads"),
    ("j02_violation_not_counted", "Thread roles", f"{JOBS_SRC}/src/thread_role.cpp",
     "    g_violations.fetch_add(1, std::memory_order_relaxed);\n    g_last_violation",
     "    g_last_violation",
     UNIT_JOBS, "a thread role violation is counted in every configuration"),
    ("j03_every_pair_serialised", "Parallel system execution is safe by construction",
     f"{JOBS_SRC}/src/schedule.cpp",
     "if (!systems_[other].access.conflicts_with(systems_[id].access, conflict)) {",
     "if (!systems_[other].access.conflicts_with(systems_[id].access, conflict) && false) {",
     INT_JOBS_SCHEDULE, "independent systems run concurrently on different workers"),
    ("j04_context_unnamed", "Task context", f"{JOBS_SRC}/src/job_system.cpp",
     "        context.name = record.name;", "        context.name = nullptr;",
     INT_JOBS_SYSTEM, "a task context carries its worker, its scratch and its name"),
    ("j05_continuation_does_not_wait", "Coroutines are the asynchronous model",
     f"{JOBS_SRC}/include/cy/core/jobs/coroutine.h",
     "        desc.dependencies = &handle_;\n        desc.dependency_count = 1;",
     "        desc.dependencies = &handle_;\n        desc.dependency_count = 0;",
     INT_JOBS_COROUTINES, "a cell load reads as a sequence, and its worker is released while it waits"),
    ("j06_read_on_a_worker_thread", "Workers never block on I/O or the GPU",
     f"{JOBS_SRC}/src/async.cpp",
     "    set_thread_role(ThreadRole::AssetIo);", "    (void)ThreadRole::AssetIo;",
     INT_JOBS_BLOCKING, "a file read is submitted asynchronously and its continuation is scheduled"),
    ("j07_children_not_cancelled", "Cancellation", f"{JOBS_SRC}/src/cancellation.cpp",
     "                child->cancel();", "                (void)child;",
     UNIT_JOBS, "cancellation propagates to children and not to parents"),
    ("j08_lowest_class_first", "Priority classes, fairness, and deadlines",
     f"{JOBS_SRC}/src/job_system.cpp",
     "result.order[i] = sweep ? kPriorityCount - 1 - i : i;",
     "result.order[i] = sweep ? i : kPriorityCount - 1 - i;",
     INT_JOBS_SYSTEM, "an urgent preparation is preferred over a speculative prefetch queued before it"),
    ("j09_deterministic_mode_ignored", "Deterministic scheduling mode",
     f"{JOBS_SRC}/src/job_system.cpp",
     "        // deliberately not part of the key.\n        if (ordered.push(task, record.sequence)) {",
     "        // deliberately not part of the key.\n        if (ordered.push(task, ~record.sequence)) {",
     INT_JOBS_DETERMINISM, "a deterministic run takes its tasks in submission order"),
    ("j10_partitions_follow_the_worker_count", "Deterministic parallel primitives",
     f"{JOBS_SRC}/include/cy/core/jobs/parallel.h",
     "    const u64 effective_grain = reduction_grain(count, grain);\n"
     "    const u64 partitions = JobSystem::partition_count(count, effective_grain);\n"
     "    const u64 chunk = (count + partitions - 1) / partitions;\n\n    T partials[",
     "    const u64 effective_grain = reduction_grain(count, grain * (jobs.worker_count() + 1));\n"
     "    const u64 partitions = JobSystem::partition_count(count, effective_grain);\n"
     "    const u64 chunk = (count + partitions - 1) / partitions;\n\n    T partials[",
     INT_JOBS_DETERMINISM, "a floating-point reduction is bit-identical across runs and worker counts"),
    ("j11_shared_lock_is_exclusive", "Synchronisation primitives",
     f"{JOBS_SRC}/include/cy/core/jobs/sync.h",
     "return mutex_.try_lock_shared();", "return mutex_.try_lock();",
     UNIT_JOBS, "a read-write lock admits many readers or one writer"),
    ("j12_drain_runs_nothing", "Command queue for single-threaded servers",
     f"{JOBS_SRC}/src/command_queue.cpp",
     "        execute(staging_[i]);\n        executed_.fetch_add(1);",
     "        executed_.fetch_add(1);",
     INT_JOBS_COMMAND_QUEUE, "a fire-and-forget call returns immediately and is applied at the drain"),
    ("j13_chain_forgets_predecessor", "Concurrency diagnostics", f"{JOBS_SRC}/src/job_system.cpp",
     "    entry.predecessor = predecessor;",
     "    entry.predecessor = predecessor != kNoNode ? kNoNode : predecessor;",
     INT_JOBS_DIAGNOSTICS, "the critical path is the longest chain, not the sum of the durations"),
    # --- core-memory-and-containers --------------------------------------------------------------
    ("m01_allocation_unattributed", "Allocator interface", f"{MEM}/src/system_allocator.cpp",
     "    domain_record_allocation(domain_, size);\n    return pointer;",
     "    return pointer;",
     UNIT_MEMORY, "allocation is attributable: every allocation carries a tag and a domain"),
    ("m02_gpu_reports_to_engine", "Memory domains", f"{MEM}/src/domain.cpp",
     "    MemoryDomain::Renderer,  // Gpu", "    MemoryDomain::Engine,    // Gpu",
     UNIT_MEMORY, "domains are hierarchical: a child reports into its parent's aggregate"),
    ("m03_oversubscription_accepted", "Memory budget tree", f"{MEM}/src/budget.cpp",
     "        if (child_sum > entries_[parent].bytes) {",
     "        if (child_sum > entries_[parent].bytes && false) {",
     UNIT_MEMORY, "over-subscription is caught at startup, naming the parent and the sum"),
    ("m04_only_first_subscriber_told", "Memory pressure levels", f"{MEM}/src/pressure.cpp",
     "        responder->on_pressure(next, previous);\n        responder = following;",
     "        responder->on_pressure(next, previous);\n        responder = following != nullptr ? nullptr : following;",
     UNIT_MEMORY, "everything trims together: one broadcast, every subscriber's declared response"),
    ("m05_scope_ignored", "Allocator propagation", f"{MEM}/src/scope.cpp",
     "    return *t_scopes.entries[t_scopes.depth - 1];", "    return default_allocator();",
     UNIT_MEMORY, "containers allocate from the scope they were constructed in"),
    ("m06_relocation_per_element", "Sequence containers",
     f"{MEM}/include/cy/core/memory/array.h",
     "    if constexpr (is_trivially_relocatable_v<T>) {\n        if (count != 0) {\n            std::memcpy(",
     "    if constexpr (false && is_trivially_relocatable_v<T>) {\n        if (count != 0) {\n            std::memcpy(",
     UNIT_MEMORY, "trivially relocatable types move with one memcpy, others move one at a time"),
    ("m07_seed_fixed_in_development", "Associative containers", f"{MEM}/src/hash.cpp",
     "    return (seed == 0) ? kFixedSeed : seed;", "    return (seed == 0) ? kFixedSeed : kFixedSeed;",
     UNIT_MEMORY, "the hash seed is randomised in development and fixed otherwise"),
    ("m08_pool_storage_moves", "Handle pools", f"{MEM}/include/cy/core/memory/handle_pool.h",
     "        if (chunk >= chunk_count_.load(std::memory_order_relaxed)) {\n            void* block",
     "        if (chunk + 1 >= chunk_count_.load(std::memory_order_relaxed)) {\n            void* block",
     UNIT_MEMORY, "pointer stability: a pool grows and an existing T* stays valid"),
    ("m09_capacity_not_the_largest", "Chunked component storage", f"{MEM}/src/chunk_storage.cpp",
     "    layout.capacity_ = low;", "    layout.capacity_ = low / 2;",
     UNIT_MEMORY, "chunk capacity derives from the column set and is recorded"),
    ("m10_no_poison", "Scratch and frame memory", f"{MEM}/src/arena.cpp",
     "    std::memset(data_ + offset, kArenaPoisonByte, bytes);", "    (void)kArenaPoisonByte;",
     UNIT_MEMORY, "use after reset is caught: the region carries a poison pattern"),
    ("m11_reclaims_a_live_epoch", "Retirement and frame epochs", f"{MEM}/src/epoch.cpp",
     "queue_[0].epoch <= completed_)) {", "queue_[0].epoch <= completed_ + 1)) {",
     UNIT_MEMORY, "one mechanism, many consumers: the asset system and the renderer share it"),
    ("m12_commit_not_recorded", "Virtual address reservation", f"{MEM}/src/virtual_arena.cpp",
     "    domain_record_allocation(domain_, bounded - committed_);\n    committed_ = bounded;",
     "    committed_ = bounded;",
     UNIT_MEMORY, "a cache grows without moving: pages are committed inside the reservation"),
    ("m13_last_release_keeps_it", "Reference-counted shared data",
     f"{MEM}/include/cy/core/memory/ownership.h",
     "        if (release_ != nullptr) {\n            release_(",
     "        if (release_ == nullptr) {\n            release_(",
     UNIT_MEMORY, "an asset is unloaded when the last Ref is released"),
    ("m14_violation_off_the_timeline", "Memory diagnostics", f"{MEM}/src/diagnostics.cpp",
     "        diag::field_u64(wanted_bytes(), wanted),\n        diag::field_u64(budget_bytes(), allowance),\n"
     "        diag::field_u64(live_bytes(), domain_stats_recursive(which).live_bytes),\n    };\n"
     "    static const diag::NameId name = diag::register_name(\"memory.budget_violation\");\n"
     "    diag::trace_instant(",
     "        diag::field_u64(wanted_bytes(), wanted),\n        diag::field_u64(budget_bytes(), allowance),\n"
     "        diag::field_u64(live_bytes(), domain_stats_recursive(which).live_bytes),\n    };\n"
     "    static const diag::NameId name = diag::register_name(\"memory.budget_violation\");\n"
     "    if (allowance != 0) return;\n    diag::trace_instant(",
     INT_MEMORY_DIAG, "a pressure transition and a budget violation are on the timeline, not only in a counter"),
    # --- core-assets-and-io ----------------------------------------------------------------------
    ("a01_rebind_keeps_the_old_source", "Asset identity", f"{ASSETS}/src/identity.cpp",
     "    records_[index].source = source;\n    return ok();",
     "    (void)source;\n    return ok();",
     UNIT_ASSETS, "Scenario: Asset moved on disk"),
    ("a02_header_names_the_wrong_kind", "Assets are cooked, not parsed at runtime",
     f"{ASSETS}/src/cooked.cpp",
     "    write_u16(header + kKindOffset, static_cast<u16>(kind));",
     "    write_u16(header + kKindOffset,\n              static_cast<u16>(kind == AssetKind::Scene ? AssetKind::Texture : kind));",
     INT_COOK_PATH, "a cooked asset begins with a header naming its kind, hash and variant"),
    ("a03_marker_does_not_mask", "Virtual filesystem", f"{ASSETS}/src/vfs.cpp",
     "        if (entry.mount->is_deleted(path)) {\n            counters::record_mount_resolution(false);",
     "        if (false && entry.mount->is_deleted(path)) {\n            counters::record_mount_resolution(false);",
     INT_ASSETS_IO, "Scenario: Patch overrides base content"),
    ("a04_dependencies_never_started", "Asset loading", f"{ASSETS}/src/asset_system.cpp",
     "            Expected<u32, Error> child = self.begin_load(dependency, options, true);",
     "            Expected<u32, Error> child = fail(ErrorCode::NotFound, \"mutated\");\n            (void)dependency;",
     INT_ASSETS_LOADING, "Scenario: Dependencies load with the parent"),
    ("a05_only_the_base_level_lands", "Streaming", f"{ASSETS}/src/streaming.cpp",
     "                level.bytes = std::move(read.bytes);\n                level.resident = true;",
     "                level.bytes = std::move(read.bytes);\n                level.resident = read.level == 0;",
     INT_ASSETS_STREAMING, "streaming: approaching a surface swaps a higher level in"),
    ("a06_temporaries_kept", "File and directory access", f"{ASSETS}/src/file.cpp",
     "            if (remove_file(full.c_str())) {", "            if (false && remove_file(full.c_str())) {",
     INT_ASSETS_IO, "Scenario: Interrupted save"),
    ("a07_float_text_rounded", "Serialization formats", f"{ASSETS}/src/serialization.cpp",
     "            return std::snprintf(out, capacity, \"%.9g\", static_cast<f64>(value));",
     "            return std::snprintf(out, capacity, \"%.3g\", static_cast<f64>(value));",
     UNIT_ASSETS, "Text to binary to text preserves values and ordering"),
    # --- core-platform-abstraction ---------------------------------------------------------------
    ("p01_every_key_injected_as_a_release", "Synthetic platform input",
     "platform/desktop-sdl3/src/sdl3_event_injector.cpp",
     "    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;",
     "    event.type = SDL_EVENT_KEY_UP;",
     INT_SDL3_INJECTOR, "sdl3 injector: an injected key arrives as the key a person's press of it is"),
    ("p02_mouse_hold_not_reported", "Relative mouse mode", "samples/play/play_host.cpp",
     "        report_.relative_mouse = report_.relative_mouse || hold;",
     "        report_.relative_mouse = false;",
     SMOKE_FIRST_PERSON, "first-person play drawn: every frame presented, valid, and the game unchanged"),
]


def md5(path: pathlib.Path) -> str:
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(targets) -> subprocess.CompletedProcess:
    return subprocess.run(["cmake", "--build", str(BUILD), "-j", JOBS, "--target", *targets],
                          capture_output=True, text=True, timeout=TIMEOUT_S * 3)


def run_case(target: str, case: str) -> subprocess.CompletedProcess:
    binary = next(BUILD.rglob(target), None)
    if binary is None:
        raise SystemExit(f"no binary {target} under {BUILD}")
    # doctest splits a filter on commas, so a case whose name has one is escaped.
    escaped = case.replace(",", "\\,")
    return subprocess.run([str(binary), f"--test-case={escaped}"], capture_output=True, text=True,
                          timeout=TIMEOUT_S, cwd=binary.parent)


def summary(output: str) -> list[str]:
    lines = [line for line in output.splitlines() if "test cases:" in line or "ERROR" in line]
    return lines[:4]


def verdict_of(target: str, case: str) -> list[str]:
    # A case that hangs under the mutation is not a pass, but it is recorded as what it is.
    try:
        ran = run_case(target, case)
    except subprocess.TimeoutExpired:
        return [f"TIMEOUT   the case did not finish in {TIMEOUT_S} s"]
    lines = summary(ran.stdout + ran.stderr)
    ran_nothing = any(re.search(r"test cases:\s*\d+ \|\s*0 passed \|\s*0 failed", line)
                      for line in lines)
    verdict = "NO-CASE " if ran_nothing else ("KILLED  " if ran.returncode != 0 else "SURVIVED")
    return [f"{verdict}  {lines[0].strip() if lines else ''}"] + \
        [f"          {line.strip()[:160]}" for line in lines[1:]]


def apply(mutation) -> list[str]:
    name, requirement, rel, before, after, targets, case = mutation[:7]
    expect_build_failure = len(mutation) > 7 and mutation[7]
    path = ROOT / rel
    original = path.read_text()
    digest = md5(path)
    if original.count(before) != 1:
        raise SystemExit(f"{name}: the snippet occurs {original.count(before)} times in {rel}")
    report = [f"== {name}: {rel}", f"   requirement: {requirement}", f"   case: {case}"]
    report += [f"<  {line}" for line in before.splitlines()]
    report += [f">  {line}" for line in after.splitlines()]
    try:
        path.write_text(original.replace(before, after))
        built = build(targets)
        if built.returncode != 0:
            errors = [l.replace(f"{ROOT}/", "") for l in built.stdout.splitlines() if "error:" in l][:2]
            verdict = "KILLED    (the build refuses it)" if expect_build_failure else "BUILD-FAILED"
            report.append(verdict)
            report += [f"          {line.strip()[:160]}" for line in errors]
        elif expect_build_failure:
            report.append("SURVIVED  the build accepted it")
        else:
            report += verdict_of(targets[0], case)
    finally:
        path.write_text(original)
    report.append("RESTORED md5 ok" if md5(path) == digest else "RESTORED md5 MISMATCH")
    return report


def stop_on_signal(signum, frame) -> None:
    # A terminated run still restores the mutated file: `apply`'s `finally` runs on SystemExit.
    raise SystemExit(f"stopped by signal {signum}")


def main(argv: list[str]) -> int:
    signal.signal(signal.SIGTERM, stop_on_signal)
    chosen = [m for m in MUTATIONS if not argv or m[0] in argv]
    lines = ["Mutations that turn the engine-architecture, core-jobs-and-concurrency,",
             "core-memory-and-containers, core-assets-and-io and core-platform-abstraction mapped",
             "cases red, Development profile, Linux. Each was",
             "applied, its test target rebuilt, the named case run alone, the file restored and",
             "md5-verified.", ""]
    failed = False
    for mutation in chosen:
        report = apply(mutation)
        print("\n".join(report), flush=True)
        lines += report + [""]
        failed |= any(l.startswith(("SURVIVED", "NO-CASE", "TIMEOUT", "BUILD-FAILED", "RESTORED md5 MISMATCH")) for l in report)
    # Rebuild once more so the tree is left matching the sources.
    build(sorted({t for m in chosen for t in m[5]}))
    if not argv:
        OUT.write_text("\n".join(lines))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
