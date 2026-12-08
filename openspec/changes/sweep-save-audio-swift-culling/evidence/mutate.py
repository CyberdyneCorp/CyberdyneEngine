#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the save-and-persistence, audio, swift-scripting and rendering-culling-and-lod
requirement sweep.

Every `test:` entry the sweep keeps for these rows in tools/roadmap/requirements-coverage.toml
names ONE case. A mapping is done when the behaviour its requirement names has been deleted and that
case went red. Each mutation below replaces one exact snippet (which must occur once), rebuilds the
named test target in `build/dev`, runs the NAMED case alone, restores the file and verifies its md5.
A mutation whose case still passes is written as SURVIVED and makes the driver exit non-zero.
Output: falsification.txt beside this file.

Run after `just build-engine --profile dev`:
    python3 openspec/changes/sweep-save-audio-swift-culling/evidence/mutate.py [name...]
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

SAVE = "src/save/src"
UNIT_SAVE = ("cy_test_unit_save",)
INT_SAVE_ARCHIVE = ("cy_test_integration_save_archive",)
DET_KILL_NINE = ("cy_test_determinism_save_kill_nine",)
SAVE_MUTATIONS = [
    ("s01_every_scope_in_every_chunk", "Persistence scopes", f"{SAVE}/container.cpp",
     "        count += fragment.scope == scope ? 1U : 0U;\n    }\n\n    serialize::TaggedWriter writer(out);\n"
     "    if (Status began = begin_one_chunk(writer, kFragmentChunkTag); !began) {\n        return began;\n    }\n"
     "    serialize::ValueRecord scratch(overlay.allocator());\n"
     "    if (Status header = write_chunk_header(writer, scratch, kGlobalRegion, scope, count); !header) {\n"
     "        return header;\n    }\n    for (const Fragment& fragment : overlay.fragments()) {\n"
     "        if (fragment.scope != scope) {\n            continue;\n        }\n",
     "        count += (fragment.scope == scope) ? 1U : 1U;\n    }\n\n    serialize::TaggedWriter writer(out);\n"
     "    if (Status began = begin_one_chunk(writer, kFragmentChunkTag); !began) {\n        return began;\n    }\n"
     "    serialize::ValueRecord scratch(overlay.allocator());\n"
     "    if (Status header = write_chunk_header(writer, scratch, kGlobalRegion, scope, count); !header) {\n"
     "        return header;\n    }\n    for (const Fragment& fragment : overlay.fragments()) {\n",
     UNIT_SAVE, "forbidden save pattern monolithic-blob: profile, campaign and session are separate chunks"),
    ("s02_every_field_saved", "Persistence traits", "src/save/include/cy/save/traits.h",
     "    return serialize::field_is_written(field, serialize::Purpose::Persistence);",
     "    return serialize::field_is_written(field, serialize::Purpose::Persistence) || field.id.value() != 0U;",
     UNIT_SAVE, "the schema decides what a save captures, and only PersistentState is captured"),
    ("s03_tombstone_keeps_values", "Entity deltas and tombstones", f"{SAVE}/overlay.cpp",
     "    target.components.clear();", "",
     UNIT_SAVE, "a destroyed authored entity becomes a tombstone and drops its values"),
    ("s04_clean_regions_listed", "Dirty tracking", f"{SAVE}/overlay.cpp",
     "        if (!region.dirty) {\n            continue;\n        }\n        if (Status pushed = out.push_back(region.key); !pushed) {",
     "        if (Status pushed = out.push_back(region.key); !pushed) {",
     UNIT_SAVE, "a save inspects dirty records rather than the world"),
    ("s05_residency_in_the_bytes", "Saving an unloaded world", f"{SAVE}/container.cpp",
     "    const u32 entry_count = found == nullptr ? 0U : static_cast<u32>(found->entries.size());",
     "    const u32 entry_count = found == nullptr ? 0U : static_cast<u32>(found->entries.size()) + (found->residency == Residency::Resident ? 1U : 0U);",
     UNIT_SAVE, "residency does not change what a save contains, byte for byte"),
    ("s06_journal_replayed_backwards", "The save journal", f"{SAVE}/archive.cpp",
     "    for (const KeyBuffer& key : entries) {\n        if (Status read = backend_->read(key.view(), bytes); !read) {",
     "    for (usize index = entries.size(); index-- > 0;) {\n        const KeyBuffer& key = entries[index];\n        if (Status read = backend_->read(key.view(), bytes); !read) {",
     INT_SAVE_ARCHIVE, "the journal appends what changed and replays in order"),
    ("s07_journal_dropped_before_the_new_base", "The save journal", f"{SAVE}/archive.cpp",
     "    Expected<u32, Error> generation = commit(folded, identity);\n    if (!generation) {\n        return generation;\n    }\n\n"
     "    Array<KeyBuffer> stale(*allocator_);\n    KeyCollector collector{&stale};\n"
     "    const KeyBuffer prefix = journal_prefix_for(*previous);\n"
     "    if (Status listed = backend_->list(prefix.view(), collect_key, &collector); !listed) {\n"
     "        return make_unexpected(listed.error());\n    }\n    for (const KeyBuffer& key : stale) {\n"
     "        if (Status removed = backend_->remove(key.view()); !removed) {\n"
     "            return make_unexpected(removed.error());\n        }\n    }\n    return generation;",
     "    Array<KeyBuffer> stale(*allocator_);\n    KeyCollector collector{&stale};\n"
     "    const KeyBuffer prefix = journal_prefix_for(*previous);\n"
     "    if (Status listed = backend_->list(prefix.view(), collect_key, &collector); !listed) {\n"
     "        return make_unexpected(listed.error());\n    }\n    for (const KeyBuffer& key : stale) {\n"
     "        if (Status removed = backend_->remove(key.view()); !removed) {\n"
     "            return make_unexpected(removed.error());\n        }\n    }\n"
     "    return commit(folded, identity);",
     INT_SAVE_ARCHIVE, "an interrupted compaction leaves the previous base and journal loadable"),
    ("s08_manifest_point_misread", "Save container and manifest", f"{SAVE}/container.cpp",
     "    out.simulation_point = *point;", "    out.simulation_point = *point + 1U;",
     UNIT_SAVE, "a manifest round-trips, and reports its size by scope"),
    ("s09_pointer_switched_first", "Atomic writes and generations", f"{SAVE}/archive.cpp",
     "    notify(WritePhase::ChunksWritten);",
     "    (void)write_pointer(generation, assets::ContentHash{});\n    notify(WritePhase::ChunksWritten);",
     DET_KILL_NINE, "a save killed with SIGKILL at any phase leaves a whole generation behind"),
    ("s10_migration_skipped", "Compatibility and migration", f"{SAVE}/container.cpp",
     "        if (Status migrated = policy.schemas->migrate(record); !migrated) {",
     "        if (Status migrated = ok(); !migrated) {",
     UNIT_SAVE, "a save written against an older schema migrates on the way in"),
    ("s11_remote_lead_never_decided", "Storage backends and the cloud boundary", f"{SAVE}/conflict.cpp",
     "    if (generation <= 0 && point <= 0 && progress <= 0) {",
     "    if (false && generation <= 0 && point <= 0 && progress <= 0) {",
     INT_SAVE_ARCHIVE, "a conflict is decided on meaning, not on which file was written last"),
    ("s12_restore_merges_into_play", "Checkpoints and restore", f"{SAVE}/checkpoint.cpp",
     "    out.clear();\n    if (const Status merged = out.merge(found->state); !merged) {",
     "    if (const Status merged = out.merge(found->state); !merged) {",
     UNIT_SAVE, "a checkpoint restores the session without restarting it"),
]

AUDIO_SERVER = "src/servers/audio/src/server.cpp"
INT_AUDIO_MIXER = ("cy_test_integration_audio_mixer",)
INT_AUDIO_MINIAUDIO = ("cy_test_integration_audio_miniaudio",)
INT_EDITOR_AUDIO = ("cy_test_integration_editor_backend_audio",)
UNIT_AUDIO_ACOUSTICS = ("cy_test_unit_audio_acoustics",)
UNIT_ABI = ("cy_test_unit_abi",)
AUDIO_MUTATIONS = [
    ("au01_cycle_not_checked", "Bus graph", "src/editor_backend/src/audio_authoring.cpp",
     "        if (reaches_cycle(mixer, index, state)) {",
     "        if (false && reaches_cycle(mixer, index, state)) {",
     INT_EDITOR_AUDIO, "editor audio: a mixer is refused whole when it would cycle, dangle or overload"),
    ("au02_device_never_rendered", "miniaudio as the default low-level backend",
     "src/backends/audio-miniaudio/src/miniaudio_backend.cpp",
     "    state->render(static_cast<f32*>(output), frame_count, device->playback.channels,\n                  state->render_user);",
     "    (void)frame_count;",
     INT_AUDIO_MINIAUDIO, "the mixer runs on the device's own thread and the clock advances"),
    ("au03_device_format_kept", "Audio driver layer", AUDIO_SERVER,
     "    backend_->stop();\n    format_ = backend_->format();\n", "    backend_->stop();\n",
     INT_AUDIO_MIXER, "the device changing keeps every playing voice"),
    ("au04_gain_steps", "Mixing", AUDIO_SERVER,
     "        const f32 ramp = static_cast<f32>(frame) / static_cast<f32>(block_frames);",
     "        const f32 ramp = 1.0F;",
     INT_AUDIO_MIXER, "a gain change ramps across the block rather than stepping"),
    ("au05_stop_cuts", "Thread-safe state handoff", AUDIO_SERVER,
     "                if (command.scalar <= 0.0F) {\n                    playback.state = VoiceState::Stopped;\n                    slot.finished.store(1, std::memory_order_release);\n                } else {\n                    playback.state = VoiceState::Stopping;\n                }",
     "                playback.state = VoiceState::Stopped;\n                slot.finished.store(1, std::memory_order_release);",
     INT_AUDIO_MIXER, "a stop fades rather than cutting, which is what stops a click"),
    ("au06_callback_allocates_on_play", "Thread-safe state handoff", AUDIO_SERVER,
     "                playback.previous_gains = PanGains{0.0F, 0.0F};\n                break;",
     "                playback.previous_gains = PanGains{0.0F, 0.0F};\n                (void)bus_buffers_.reserve(bus_buffers_.capacity() + 64);\n                break;",
     INT_AUDIO_MIXER, "a voice starting mid-mix activates a prepared slot and allocates nothing"),
    ("au07_top_tier_over_budget", "Audio importance and simulation tiers", "src/audio/src/tiers.cpp",
     "    if (rank < budgets.full_acoustic) {", "    if (rank < budgets.full_acoustic + 1U) {",
     UNIT_AUDIO_ACOUSTICS, "audio_tiers: budgets bound the cost, whatever the content does"),
    ("au08_resume_restarts_the_loop", "Voice virtualisation", "src/audio/src/tiers.cpp",
     "    plan.position = voice.position;\n    plan.resumable = true;",
     "    plan.position = 0.0;\n    plan.resumable = true;",
     UNIT_AUDIO_ACOUSTICS, "audio_virtual: a virtualised loop keeps its place and resumes there"),
    ("au09_transition_on_this_bar", "Interactive and adaptive audio", "src/audio/src/interactive.cpp",
     "            const f64 index = std::floor(static_cast<f64>(playhead) / unit) + 1.0;",
     "            const f64 index = std::floor(static_cast<f64>(playhead) / unit);",
     UNIT_AUDIO_ACOUSTICS, "music_transition: nothing changes until the bar arrives, then it cross-fades"),
    # --- swift-scripting ---------------------------------------------------------------------------
    ("sw01_script_write_registered_as_read", "System programming model", "src/abi/src/systems.cpp",
     "        case CY_ACCESS_WRITE:\n            return access.write(term.component);",
     "        case CY_ACCESS_WRITE:\n            return access.read(term.component);",
     UNIT_ABI, "a script system is ordered against a native one by the same conflict rules"),
]

CULL = "src/rendering/culling/src"
UNIT_CULL = ("cy_test_unit_render_culling",)
UNIT_GPU_CULL = ("cy_test_unit_render_gpu_culling",)
RENDER_GPU_CULL = ("cy_test_render_gpu_culling",)
CULL_MUTATIONS = [
    ("c01_always_visible_in_a_tree", "Spatial indexing", f"{CULL}/spatial.cpp",
     "    if ((stored.flags & kSpatialAlwaysVisible) != 0U) {\n        if (Status pushed = always_visible_.push_back(slot); !pushed) {",
     "    if (false && (stored.flags & kSpatialAlwaysVisible) != 0U) {\n        if (Status pushed = always_visible_.push_back(slot); !pushed) {",
     UNIT_CULL, "the broad phase reads three dense arrays, and the payload is a fourth"),
    ("c02_frustum_before_layer", "Frustum culling", f"{CULL}/cull.cpp",
     "    // 1. Layer. One AND over a word the loop already holds.\n"
     "    if ((index.layer_masks()[slot] & view.layer_mask) == 0U) {\n"
     "        ++stats.rejected_by_layer;\n        return false;\n    }\n\n"
     "    // 2. Frustum, against the TIGHT bounds. The tree's fat bounds are an accelerator; this is the\n"
     "    // answer.\n"
     "    const Aabb& bounds = index.bounds()[slot];\n"
     "    const bool always_visible = (flags & kSpatialAlwaysVisible) != 0U;\n"
     "    if (!always_visible && !view.frustum.intersects(bounds)) {\n"
     "        ++stats.rejected_by_frustum;\n        return false;\n    }\n",
     "    const Aabb& bounds = index.bounds()[slot];\n"
     "    const bool always_visible = (flags & kSpatialAlwaysVisible) != 0U;\n"
     "    if (!always_visible && !view.frustum.intersects(bounds)) {\n"
     "        ++stats.rejected_by_frustum;\n        return false;\n    }\n"
     "    if ((index.layer_masks()[slot] & view.layer_mask) == 0U) {\n"
     "        ++stats.rejected_by_layer;\n        return false;\n    }\n",
     UNIT_CULL, "the layer test rejects before any geometry is touched"),
    ("c03_occlusion_depth_reversed", "Occlusion culling", "src/servers/render/culling/src/hzb.cpp",
     "    return rect.nearest_depth < furthest;", "    return rect.nearest_depth > furthest;",
     UNIT_GPU_CULL, "hzb: an object behind the depth buffer is occluded and one in front is not"),
    ("c04_dispatch_ignores_the_view_layers", "GPU-driven culling",
     "src/rendering/gpu_culling/src/cull_pass.cpp",
     "    uploaded.instance_count = instances;",
     "    uploaded.instance_count = instances;\n    uploaded.layer_mask = ~0U;",
     RENDER_GPU_CULL, "gpu cull dispatch: a mixed scene produces the reference's buffers exactly"),
    ("c05_below_every_threshold_is_finest", "Level of detail", f"{CULL}/lod.cpp",
     "    u32 chosen = level_count - 1;", "    u32 chosen = 0;",
     UNIT_CULL, "selection walks the chain, and a mesh below every threshold gets the coarsest level"),
    ("c06_parent_does_not_replace_children", "Visibility ranges and HLOD", f"{CULL}/lod.cpp",
     "            if (out[parent].visible) {", "            if (false && out[parent].visible) {",
     UNIT_CULL, "an HLOD proxy replaces its children, and nesting resolves to one level per branch"),
    ("c07_no_swept_volume", "Shadow caster culling", f"{CULL}/cull.cpp",
     "    return camera_frustum.intersects(swept);", "    return camera_frustum.intersects(swept) || true;",
     UNIT_CULL, "a shadow caster that cannot reach the camera frustum is rejected"),
    ("c08_movers_not_listed_for_motion", "Culling results", f"{CULL}/cull.cpp",
     "            (void)results.motion.push_back(visible);", "",
     UNIT_CULL, "survivors are routed into their typed lists"),
    ("c09_range_rejections_uncounted", "Culling diagnostics", f"{CULL}/cull.cpp",
     "        ++stats.rejected_by_range;\n", "",
     UNIT_CULL, "every stage the diagnostics name is counted, with the histogram and the clock"),
]

MUTATIONS = SAVE_MUTATIONS + AUDIO_MUTATIONS + CULL_MUTATIONS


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
    lines = ["Mutations that turn the save-and-persistence, audio, swift-scripting and",
             "rendering-culling-and-lod mapped cases red, Development profile, Linux. Each was",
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
