// SPDX-License-Identifier: MIT
#include <cy/build/content_package.h>

#include "text.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <unordered_map>

namespace cy::build {
namespace {

using AssetIndex = std::unordered_map<cy::AssetId, usize, cy::AssetIdHash>;

[[nodiscard]] std::string id_text(cy::AssetId id) {
    char text[cy::AssetId::kTextLength + 1] = {};
    (void)id.format(text);
    return text;
}

/// A failure naming one asset. The message is kept in a static buffer because `Error` carries a
/// `const char*`, and a packaging step fails once and stops.
[[nodiscard]] Error named_failure(ErrorCode code, const char* what, cy::AssetId id) {
    static thread_local char message[192] = {};
    (void)std::snprintf(message, sizeof(message), "%s: %s", what, id_text(id).c_str());
    return Error{code, message, 0};
}

[[nodiscard]] bool wanted(const CookAsset& asset, const ChunkPolicy& policy) noexcept {
    return asset.variant.is_any() || policy.variant.is_any() || asset.variant == policy.variant;
}

/// Index the assets this cook is for, by id. Two of them under one id is two answers for one load.
[[nodiscard]] Expected<AssetIndex, Error> index_assets(const std::vector<CookAsset>& assets,
                                                       const ChunkPolicy& policy) {
    AssetIndex index;
    for (usize at = 0; at < assets.size(); ++at) {
        if (!wanted(assets[at], policy)) {
            continue;
        }
        if (!index.emplace(assets[at].id, at).second) {
            return make_unexpected(named_failure(ErrorCode::AlreadyExists,
                                                 "two cooked assets share an id", assets[at].id));
        }
    }
    return index;
}

/// Every asset `root` reaches through declared dependencies, `root` included, as indices.
[[nodiscard]] Expected<std::set<usize>, Error> closure(const std::vector<CookAsset>& assets,
                                                       const AssetIndex& index, cy::AssetId root) {
    std::set<usize> reached;
    std::vector<cy::AssetId> pending{root};
    while (!pending.empty()) {
        const cy::AssetId id = pending.back();
        pending.pop_back();
        const auto found = index.find(id);
        if (found == index.end()) {
            return make_unexpected(named_failure(
                ErrorCode::NotFound, "a root or a dependency is not among the cooked assets", id));
        }
        if (!reached.insert(found->second).second) {
            continue;
        }
        for (const cy::AssetId dependency : assets[found->second].dependencies) {
            pending.push_back(dependency);
        }
    }
    return reached;
}

/// The first `depth` folders of a source path, or `base` for a file at the project root.
[[nodiscard]] std::string folder_of(std::string_view path, u32 depth) {
    usize end = std::string_view::npos;
    usize from = 0;
    for (u32 level = 0; level < depth; ++level) {
        const usize slash = path.find('/', from);
        if (slash == std::string_view::npos) {
            break;
        }
        end = slash;
        from = slash + 1;
    }
    return end == std::string_view::npos ? std::string(kBasePackage)
                                         : std::string(path.substr(0, end));
}

[[nodiscard]] std::string assigned_by_manifest(const CookAsset& asset,
                                               const std::vector<ChunkAssignment>& table) {
    const std::string id = id_text(asset.id);
    for (const ChunkAssignment& line : table) {
        if (id == line.prefix || (!asset.path.empty() && asset.path.starts_with(line.prefix))) {
            return line.package;
        }
    }
    return kBasePackage;
}

/// Which package one reachable asset goes to under a rule that places each asset once.
[[nodiscard]] std::string placed_in(const CookAsset& asset, const ChunkPolicy& policy) {
    if (policy.rule == ChunkRule::Folder) {
        return asset.path.empty() ? std::string(kBasePackage)
                                  : folder_of(asset.path, policy.folder_depth);
    }
    return assigned_by_manifest(asset, policy.manifest);
}

void add_to(std::map<std::string, std::set<usize>>& packages, const std::string& name,
            const std::set<usize>& members) {
    packages[name].insert(members.begin(), members.end());
}

/// `Scene`: each root scene's closure is a package; includes not in any of them are `base`.
[[nodiscard]] Expected<std::map<std::string, std::set<usize>>, Error> scene_packages(
    const std::vector<CookAsset>& assets, const AssetIndex& index, const ChunkPolicy& policy,
    std::set<usize>& reachable) {
    std::map<std::string, std::set<usize>> packages;
    for (const SceneRoot& root : policy.scenes) {
        Expected<std::set<usize>, Error> reached = closure(assets, index, root.scene);
        if (!reached) {
            return make_unexpected(reached.error());
        }
        add_to(packages, root.package, *reached);
        reachable.insert(reached->begin(), reached->end());
    }
    std::set<usize> base;
    for (const cy::AssetId include : policy.includes) {
        Expected<std::set<usize>, Error> reached = closure(assets, index, include);
        if (!reached) {
            return make_unexpected(reached.error());
        }
        for (const usize member : *reached) {
            if (reachable.insert(member).second) {
                base.insert(member);
            }
        }
    }
    if (!base.empty()) {
        add_to(packages, kBasePackage, base);
    }
    return packages;
}

/// `Folder` and `Manifest`: every reachable asset placed once.
[[nodiscard]] Expected<std::map<std::string, std::set<usize>>, Error> placed_packages(
    const std::vector<CookAsset>& assets, const AssetIndex& index, const ChunkPolicy& policy,
    std::set<usize>& reachable) {
    std::vector<cy::AssetId> roots = policy.includes;
    for (const SceneRoot& root : policy.scenes) {
        roots.push_back(root.scene);
    }
    for (const cy::AssetId root : roots) {
        Expected<std::set<usize>, Error> reached = closure(assets, index, root);
        if (!reached) {
            return make_unexpected(reached.error());
        }
        reachable.insert(reached->begin(), reached->end());
    }
    std::map<std::string, std::set<usize>> packages;
    for (const usize member : reachable) {
        packages[placed_in(assets[member], policy)].insert(member);
    }
    return packages;
}

/// The packages holding a dependency of `package` that it does not hold itself.
[[nodiscard]] std::vector<std::string> required_by(
    const std::vector<CookAsset>& assets, const AssetIndex& index, const std::set<usize>& members,
    const std::map<std::string, std::set<usize>>& packages) {
    std::set<std::string> needed;
    for (const usize member : members) {
        for (const cy::AssetId dependency : assets[member].dependencies) {
            const usize held = index.at(dependency);
            if (members.contains(held)) {
                continue;
            }
            for (const auto& [name, others] : packages) {
                if (others.contains(held)) {
                    needed.insert(name);
                }
            }
        }
    }
    return {needed.begin(), needed.end()};
}

[[nodiscard]] PlannedPackage planned(const std::vector<CookAsset>& assets, std::string name,
                                     const std::set<usize>& members) {
    PlannedPackage package;
    package.name = std::move(name);
    package.assets.assign(members.begin(), members.end());
    std::ranges::sort(package.assets,
                      [&assets](usize a, usize b) { return assets[a].id < assets[b].id; });
    for (const usize member : members) {
        package.bytes += assets[member].payload.size();
    }
    return package;
}

[[nodiscard]] std::vector<ExcludedAsset> exclusions(const std::vector<CookAsset>& assets,
                                                    const ChunkPolicy& policy,
                                                    const std::set<usize>& reachable) {
    std::vector<ExcludedAsset> excluded;
    for (usize at = 0; at < assets.size(); ++at) {
        if (!wanted(assets[at], policy)) {
            excluded.push_back({at, ExclusionReason::OtherVariant});
        } else if (!reachable.contains(at)) {
            excluded.push_back({at, ExclusionReason::Unreachable});
        }
    }
    std::ranges::sort(excluded, [&assets](const ExcludedAsset& a, const ExcludedAsset& b) {
        return assets[a.asset].id < assets[b.asset].id;
    });
    return excluded;
}

}  // namespace

const char* chunk_rule_name(ChunkRule rule) noexcept {
    switch (rule) {
        case ChunkRule::Scene:
            return "scene";
        case ChunkRule::Folder:
            return "folder";
        case ChunkRule::Manifest:
            return "manifest";
    }
    return "unknown";
}

Expected<ChunkRule, Error> chunk_rule_from_name(std::string_view name) noexcept {
    for (const ChunkRule rule : {ChunkRule::Scene, ChunkRule::Folder, ChunkRule::Manifest}) {
        if (name == chunk_rule_name(rule)) {
            return rule;
        }
    }
    return fail(ErrorCode::InvalidArgument, R"(a package rule is "scene", "folder" or "manifest")");
}

const char* exclusion_reason_name(ExclusionReason reason) noexcept {
    return reason == ExclusionReason::Unreachable ? "unreachable" : "other-variant";
}

const PlannedPackage* ChunkPlan::package(std::string_view name) const noexcept {
    for (const PlannedPackage& candidate : packages) {
        if (candidate.name == name) {
            return &candidate;
        }
    }
    return nullptr;
}

Expected<ChunkPlan, Error> plan_chunks(const std::vector<CookAsset>& assets,
                                       const ChunkPolicy& policy) {
    if (policy.scenes.empty() && policy.includes.empty()) {
        return fail(ErrorCode::InvalidArgument,
                    "packaging declares no root: trimming is relative to declared roots, and "
                    "without one every asset is unreachable");
    }
    Expected<AssetIndex, Error> index = index_assets(assets, policy);
    if (!index) {
        return make_unexpected(index.error());
    }
    std::set<usize> reachable;
    Expected<std::map<std::string, std::set<usize>>, Error> packages =
        policy.rule == ChunkRule::Scene ? scene_packages(assets, *index, policy, reachable)
                                        : placed_packages(assets, *index, policy, reachable);
    if (!packages) {
        return make_unexpected(packages.error());
    }
    ChunkPlan plan;
    for (const auto& [name, members] : *packages) {
        PlannedPackage package = planned(assets, name, members);
        package.requires_packages = required_by(assets, *index, members, *packages);
        plan.packages.push_back(std::move(package));
    }
    plan.excluded = exclusions(assets, policy, reachable);
    return plan;
}

std::string trim_report(const std::vector<CookAsset>& assets, const ChunkPolicy& policy,
                        const ChunkPlan& plan) {
    std::string out = "cytrim 1\n";
    out += "rule " + std::string(chunk_rule_name(policy.rule)) + "\n";
    usize packaged = 0;
    for (const PlannedPackage& package : plan.packages) {
        out += "package " + text::quote(package.name) + " assets " +
               std::to_string(package.assets.size()) + " bytes " + std::to_string(package.bytes);
        for (const std::string& needed : package.requires_packages) {
            out += " requires " + text::quote(needed);
        }
        out += "\n";
        packaged += package.assets.size();
    }
    for (const ExcludedAsset& excluded : plan.excluded) {
        const CookAsset& asset = assets[excluded.asset];
        out += "excluded " + id_text(asset.id) + " " + assets::asset_kind_name(asset.kind) + " " +
               text::quote(asset.path.empty() ? std::string("-") : asset.path) + " " +
               exclusion_reason_name(excluded.reason) + "\n";
    }
    out += "summary packaged " + std::to_string(packaged) + " excluded " +
           std::to_string(plan.excluded.size()) + "\n";
    return out;
}

Expected<std::vector<ChunkAssignment>, Error> read_chunk_manifest(std::string_view document) {
    Expected<std::vector<text::Line>, Error> lines = text::read(document);
    if (!lines) {
        return make_unexpected(lines.error());
    }
    std::vector<ChunkAssignment> table;
    bool header = false;
    for (const text::Line& line : *lines) {
        if (line.empty()) {
            continue;
        }
        if (!header) {
            if (line.word(0) != "cychunks" || line.word(1) != "1") {
                return fail(ErrorCode::InvalidArgument, "a chunk table begins \"cychunks 1\"");
            }
            header = true;
            continue;
        }
        if (line.word(0) != "chunk" || line.words.size() != 3) {
            return fail(ErrorCode::InvalidArgument,
                        R"(a chunk table line is: chunk "<package>" "<path prefix or asset id>")");
        }
        table.push_back(ChunkAssignment{std::string(line.word(2)), std::string(line.word(1))});
    }
    if (!header) {
        return fail(ErrorCode::InvalidArgument, "a chunk table begins \"cychunks 1\"");
    }
    return table;
}

}  // namespace cy::build
