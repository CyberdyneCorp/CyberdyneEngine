# SPDX-License-Identifier: MIT
"""The dependency policy, applied to deps/manifest.toml.

`thirdparty-dependencies` says when a library may be adopted and what the engine builds itself.
manifest.py checks that an entry is well formed; this checks that it is allowed:

* its licence is permissive, or it states why another one is acceptable. Code that links into a
  shipped game can never be GPL, LGPL or AGPL, whatever it states, and MPL only as an optional
  dependency;
* it solves a problem the engine does not build itself;
* the OpenSpec change that evaluated it exists and names it.

`tools/deps/attribution.py --check` applies it on every pull request, through
`just maintenance-deps-check`, and tools/deps/selftest.py shows each rule refusing.
"""

from __future__ import annotations

import re
from pathlib import Path

import rust_crates
from manifest import REPO_ROOT, Dependency

CHANGES = REPO_ROOT / "openspec" / "changes"

# What the engine integrates a library for. A new area is a decision, so it is added here by the
# change that argues it.
AREAS = frozenset({
    "audio-device-and-codecs",
    "compression",
    "cryptography",
    "font-rasterisation",
    "gpu-capture-markers",
    "gpu-memory-allocation",
    "graphics-api-loader",
    "hashing",
    "inference",
    "model-parsing",
    "navmesh-voxelisation",
    "profiler-capture",
    "rigid-body-physics",
    "shader-compiler",
    "spatial-acoustics",
    "test-framework",
    "text-shaping",
    "unicode-data",
    "uv-unwrapping",
    "windowing",
})

# What the engine builds itself: the bold names in the requirement of that title, which
# tools/deps/selftest.py compares with this table, and what a library there would have to replace.
ENGINE_AREAS = {
    "ECS core": "the scheduler, change detection and the storage layout are designed together with "
                "the renderer and the job system, which a general-purpose library's cannot be",
    "renderer": "the render graph, the GPU scene and the frame budget are one design",
    "material compiler": "its intermediate form is what the renderer's budgets and variants read",
    "renderer budget arbiter": "it moves frame cost between the engine's own passes",
    "denoising framework": "it reads the renderer's own history and signals",
    "illumination architecture": "its caches are lit from the GPU scene",
    "virtual geometry system": "its pages are streamed and culled by the renderer",
    "VFX system": "effects publish into the engine's GPU scene, sorting and budgets, and a runtime "
                  "with its own renderer cannot",
    "AI system": "agents are scheduled, budgeted and replayed by the engine",
    "animation runtime": "poses are evaluated on the job system into the GPU pose world",
    "UI system": "elements are stored, routed and drawn by the engine",
    "virtual texture and virtual shadow systems": "their pages share the renderer's residency",
    "residency policy layer": "it is the one owner of streaming memory",
    "procedural generation framework": "its datasets and determinism are the world's own",
    "atmosphere and weather architecture": "one environment state drives every consumer",
    "environment systems": "terrain, foliage and water share the world's fields and streaming",
    "scene, prefab, and serialization": "stable identity and overrides are the engine's format",
    "input action model": "contexts, bindings and users are the engine's own",
    "camera system": "one owner composes the final view",
    "simulation integrity layer": "the commit boundary and its hashes are what replay relies on",
    "gameplay framework": "sessions, rules and rosters are the engine's own model",
    "persistent world": "cells, streaming and saves share one identity",
    "asset pipeline": "derivation keys and the package format are the engine's own",
    "AudioServer": "voice budgets, tiering, job system use and asset residency are engine policy, "
                   "and middleware with its own threads and assets cannot provide it",
    "networking and replication": "replication reads the ECS's own change detection",
    "C ABI and Swift binding": "it is the engine's contract with a game",
    "foundations": "identity, reflection, tasks and memory are what everything else is built on",
    "diagnostics infrastructure": "one trace schema covers every subsystem",
    "sequencing system": "its clock is the simulation's",
    "ability module": "its effects commit with the simulation",
    "graph infrastructure and its gameplay lowering": "one graph toolchain serves every graph",
    "editor": "its documents and transactions are the engine's own",
    "project, module and plugin graph": "layering is enforced on it",
    "build pipeline": "it is what makes an artefact reproducible",
}

_COPYLEFT = re.compile(r"\b(A|L)?GPL\b", re.IGNORECASE)
# Copyleft by file: it asks for the source of changed files, and nothing of the program.
_FILE_COPYLEFT = re.compile(r"\bMPL\b", re.IGNORECASE)


def _fold(text: str) -> str:
    return re.sub(r"[^a-z0-9]", "", text.lower())


def engine_area(area: str) -> str | None:
    """The engine-owned name `area` spells, whatever its case and punctuation."""
    return next((name for name in ENGINE_AREAS if _fold(name) == _fold(area)), None)


def find_change(name: str, root: Path = CHANGES) -> Path | None:
    """The OpenSpec change called `name`, active or archived. Archiving adds a date in front."""
    if (root / name).is_dir():
        return root / name
    archived = sorted((root / "archive").glob(f"????-??-??-{name}"))
    return archived[-1] if archived else None


def _names(change: Path, dependency: str) -> bool:
    wanted = _fold(dependency)
    return any(wanted in _fold(path.read_text(encoding="utf-8")) for path in change.rglob("*.md"))


def _licence(dependency: Dependency) -> list[str]:
    if rust_crates.permissive(dependency.licence):
        if dependency.licence_exception:
            return ["states a licence_exception for a licence that needs none"]
        return []
    ships = dependency.scope == "runtime"
    if ships and _COPYLEFT.search(dependency.licence):
        return [f"is {dependency.licence}, which would impose its terms on every game built with "
                f"the engine. No exception is possible for code a game links."]
    if ships and _FILE_COPYLEFT.search(dependency.licence) and not dependency.optional:
        return [f"is {dependency.licence}, which is accepted only for an optional dependency of a "
                f"feature that is off by default"]
    if not dependency.licence_exception:
        return [f"is {dependency.licence}, which is not in the permissive set, and states no "
                f"licence_exception"]
    return []


def _area(dependency: Dependency) -> list[str]:
    owned = engine_area(dependency.area)
    if owned is not None:
        return [f"is proposed for the {owned}, which the engine builds itself: "
                f"{ENGINE_AREAS[owned]}"]
    if dependency.area not in AREAS:
        return [f"is for `{dependency.area}`, which is not an area the engine integrates a library "
                f"for. If it should be, the change that adopts it adds the area to "
                f"tools/deps/policy.py."]
    return []


def _review(dependency: Dependency, changes: Path) -> list[str]:
    change = find_change(dependency.adopted_by, changes)
    if change is None:
        return [f"names `{dependency.adopted_by}` as the OpenSpec change that evaluated it, and "
                f"there is no such change"]
    if not _names(change, dependency.name):
        return [f"names `{dependency.adopted_by}` as the OpenSpec change that evaluated it, and "
                f"that change never mentions it"]
    return []


def check(dependencies: list[Dependency], changes: Path = CHANGES) -> list[str]:
    """Everything the policy refuses, one complaint a line. Empty when it refuses nothing."""
    complaints = []
    for dependency in dependencies:
        found = _licence(dependency) + _area(dependency) + _review(dependency, changes)
        found += [f"says nothing for `{field}`" for field in
                  ("justification", "interface", "maturity", "cost", "headers")
                  if not getattr(dependency, field).strip()]
        complaints += [f"{dependency.name}: {text}" for text in found]
    return complaints
