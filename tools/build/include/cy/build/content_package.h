// SPDX-License-Identifier: MIT
#ifndef CY_BUILD_CONTENT_PACKAGE_H
#define CY_BUILD_CONTENT_PACKAGE_H
// Build-time packaging: cooked assets in, mountable packages out, chunked by a rule, trimmed to
// what the declared roots reach. M11.e, `asset-import-pipeline` — "Build-time cooking and
// packaging".
//
// > A cook step SHALL produce, for a target platform and configuration: all cooked assets in their
// > platform variants, packages (`.cypak`) organised into chunks by a configurable rule (by scene,
// > by folder, or by an explicit manifest), a pipeline manifest for shader warm-up, and a content
// > manifest for patching. Cooking SHALL support content trimming: excluding assets not reachable
// > from declared roots, with a report of what was excluded.
//
// Before this, a cook node wrote ONE `.cypak` holding every document it was given, and the content
// audit could say which files no root reaches without excluding any of them. This is the step
// between the cook and the shipped product: it reads cooked packages, follows each asset's declared
// dependencies from the roots, drops what nothing reaches, and writes one package per chunk.
//
// --- THE EDGES ARE THE ONES THE LOADER FOLLOWS ---------------------------------------------------
//
// Reachability is computed over the dependency list each package entry carries — the list
// `AssetSystem` reads to load an asset's dependencies before reporting it complete. Using any other
// graph would let the two disagree, and a disagreement either ships dead content or, worse, trims
// an asset the loader then asks for. A dependency no input provides fails the step naming both
// ends: a package that names an asset nobody ships is a load failure postponed to a player's
// machine.
//
// --- WHAT "INDEPENDENTLY MOUNTABLE" COSTS UNDER EACH RULE ----------------------------------------
//
// `Scene` writes one package per declared root scene holding that scene's whole closure, so an
// asset two levels share is in both. That is the price of the scenario "each level's package SHALL
// be independently mountable, enabling partial downloads": a level package that needed a shared one
// would not be independent. The duplicate costs download size and not patch size, because patching
// works on content digests and an unchanged shared asset has the same digest in both packages.
// Assets reached only from explicit includes go to the `base` package.
//
// `Folder` and `Manifest` place each asset once, by its source path or by an explicit table, and an
// asset's dependencies may then live in another package. Each package records the packages it needs
// in its own manifest (`PackageManifest::dependencies`) and the report lists them, so a mounter
// knows what to mount with it. Only `Scene` promises a package that needs nothing else.

#include <cy/core/assets/identity.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/values/asset_id.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::build {

/// The package an asset goes to when no rule places it.
inline constexpr const char* kBasePackage = "base";

enum class ChunkRule : u8 {
    /// One package per declared root scene, each holding its scene's closure.
    Scene = 0,
    /// One package per leading folder of the asset's source path.
    Folder = 1,
    /// One package per entry of an explicit table.
    Manifest = 2,
};

[[nodiscard]] const char* chunk_rule_name(ChunkRule rule) noexcept;
[[nodiscard]] Expected<ChunkRule, Error> chunk_rule_from_name(std::string_view name) noexcept;

/// One cooked asset, as the packaging step reads it out of a cooked package.
struct CookAsset {
    cy::AssetId id;
    assets::VariantKey variant;
    assets::AssetKind kind = assets::AssetKind::Unknown;
    std::vector<cy::AssetId> dependencies;
    std::vector<u8> payload;
    /// The project-relative source path, or empty when no declared document names this id.
    std::string path;
};

/// A root scene, and the package it names under `ChunkRule::Scene`.
struct SceneRoot {
    std::string package;
    cy::AssetId scene;
};

/// One line of an explicit chunk table: assets whose source path starts with `prefix`, or whose id
/// text is `prefix`, go to `package`. The first matching line wins.
struct ChunkAssignment {
    std::string prefix;
    std::string package;
};

struct ChunkPolicy {
    ChunkRule rule = ChunkRule::Scene;
    std::vector<SceneRoot> scenes;
    /// Explicit includes: roots that are not scenes.
    std::vector<cy::AssetId> includes;
    /// How many leading folders name a package under `ChunkRule::Folder`.
    u32 folder_depth = 1;
    std::vector<ChunkAssignment> manifest;
    /// The variant this cook is for. An asset cooked for another variant is excluded; the
    /// variant-free key is everybody's.
    assets::VariantKey variant;
};

struct PlannedPackage {
    std::string name;
    /// Indices into the asset list, sorted by asset id so the package is written in one order.
    std::vector<usize> assets;
    /// Packages holding a dependency of something in this one, sorted. Always empty under `Scene`.
    std::vector<std::string> requires_packages;
    u64 bytes = 0;
};

enum class ExclusionReason : u8 {
    /// No declared root reaches it.
    Unreachable = 0,
    /// Cooked for a variant this cook is not for.
    OtherVariant = 1,
};

[[nodiscard]] const char* exclusion_reason_name(ExclusionReason reason) noexcept;

struct ExcludedAsset {
    usize asset = 0;
    ExclusionReason reason = ExclusionReason::Unreachable;
};

struct ChunkPlan {
    /// Sorted by name.
    std::vector<PlannedPackage> packages;
    /// Sorted by asset id.
    std::vector<ExcludedAsset> excluded;

    [[nodiscard]] const PlannedPackage* package(std::string_view name) const noexcept;
};

/// Decide which asset goes where. Pure: no filesystem, no clock.
///
/// Fails naming the asset when a root is not among the assets, when two assets share an id and a
/// variant, or when a reachable asset depends on an id nothing provides.
[[nodiscard]] Expected<ChunkPlan, Error> plan_chunks(const std::vector<CookAsset>& assets,
                                                     const ChunkPolicy& policy);

/// The trimming report, `cytrim 1`: the rule, every package with its size, its asset count and what
/// it requires, every excluded asset with its kind, path and reason, and a closing summary line a
/// script reads. Deterministic.
[[nodiscard]] std::string trim_report(const std::vector<CookAsset>& assets,
                                      const ChunkPolicy& policy, const ChunkPlan& plan);

/// Read an explicit chunk table, `cychunks 1`: one `chunk "<package>" "<prefix>"` per line.
[[nodiscard]] Expected<std::vector<ChunkAssignment>, Error> read_chunk_manifest(
    std::string_view document);

}  // namespace cy::build

#endif  // CY_BUILD_CONTENT_PACKAGE_H
