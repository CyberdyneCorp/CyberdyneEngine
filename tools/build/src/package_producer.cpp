// SPDX-License-Identifier: MIT
// The `package` producer: cooked packages in, one mountable package per chunk out, trimmed to what
// the declared roots reach, with the trimming report and the merged pipeline manifest beside them.
// M11.e, `asset-import-pipeline` — "Build-time cooking and packaging". The decisions are argued in
// `cy/build/content_package.h`; this file is the node around them.
//
//   node "package:game" cook "package" 1
//     upstream "cook:content"                     each upstream's first output is a .cypak
//     source "levels/a.cyscene"                   documents: they give each id its source path
//     source "packaging/levels.cychunks"          the explicit table, for rule "manifest"
//     source "pipelines/play.cypipelines"         pipeline states collected in play
//     output "packages/level_a.cypak"             one per package; the file name is the package
//     output "packages/trim.report"               the `cytrim 1` report
//     output "packages/pipelines.cypipelines"     every recording, merged, for warm-up
//     option "rule" "scene"                       scene | folder | manifest
//     option "scene" "level_a=<asset id>"         a root scene and, under "scene", its package
//     option "include" "<asset id>"               a root that is not a scene
//     option "variant" "desktop"                  what the cook is for
//     option "depth" "1"                          leading folders that name a package
//     option "scratch" "<directory>"              where packages are staged

#include "package_producer.h"

#include <cy/build/content_package.h>

#include <cy/backends/shader/pipeline.h>
#include <cy/core/assets/file.h>
#include <cy/core/assets/package.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/document.h>
#include <cy/scene/serialization/format.h>

#include <charconv>
#include <string>
#include <string_view>
#include <unordered_map>

namespace cy::build {
namespace {

[[nodiscard]] Allocator& package_allocator() noexcept {
    return system_allocator(MemoryDomain::Assets);
}

[[nodiscard]] bool ends_with(std::string_view text, std::string_view suffix) noexcept {
    return text.size() >= suffix.size() && text.substr(text.size() - suffix.size()) == suffix;
}

/// `packages/level_a.cypak` → `level_a`.
[[nodiscard]] std::string package_name_of(std::string_view output) {
    const usize slash = output.rfind('/');
    std::string_view name = slash == std::string_view::npos ? output : output.substr(slash + 1);
    return std::string(name.substr(0, name.size() - std::string_view(".cypak").size()));
}

[[nodiscard]] Status add_scene_root(ChunkPolicy& policy, std::string_view value) {
    const usize equals = value.find('=');
    if (equals == std::string_view::npos) {
        return fail(ErrorCode::InvalidArgument, "a scene option is \"<package>=<asset id>\"");
    }
    Expected<cy::AssetId, Error> id = cy::AssetId::parse(value.substr(equals + 1));
    if (!id) {
        return make_unexpected(id.error());
    }
    policy.scenes.push_back(SceneRoot{std::string(value.substr(0, equals)), *id});
    return ok();
}

[[nodiscard]] Status read_option(ChunkPolicy& policy, const NodeOption& option) {
    if (option.name == "rule") {
        Expected<ChunkRule, Error> rule = chunk_rule_from_name(option.value);
        if (!rule) {
            return make_unexpected(rule.error());
        }
        policy.rule = *rule;
    } else if (option.name == "scene") {
        return add_scene_root(policy, option.value);
    } else if (option.name == "include") {
        Expected<cy::AssetId, Error> id = cy::AssetId::parse(option.value);
        if (!id) {
            return make_unexpected(id.error());
        }
        policy.includes.push_back(*id);
    } else if (option.name == "variant") {
        Expected<assets::VariantKey, Error> variant = assets::VariantKey::parse(option.value);
        if (!variant) {
            return make_unexpected(variant.error());
        }
        policy.variant = *variant;
    } else if (option.name == "depth") {
        const auto parsed = std::from_chars(
            option.value.data(), option.value.data() + option.value.size(), policy.folder_depth);
        if (parsed.ec != std::errc{} || policy.folder_depth == 0) {
            return fail(ErrorCode::InvalidArgument, "the depth option is a positive integer");
        }
    }
    return ok();
}

[[nodiscard]] Status stage(const std::string& path, const Array<u8>& bytes) {
    return assets::fs::write_atomic(path.c_str(), bytes.data(), bytes.size());
}

/// Every live entry of one cooked package.
[[nodiscard]] Status read_cooked(const std::string& staged, std::vector<CookAsset>& out) {
    Expected<UniquePtr<assets::PackageReader>, Error> reader =
        assets::PackageReader::open(staged.c_str(), assets::PackageOpenOptions{});
    if (!reader) {
        return make_unexpected(reader.error());
    }
    Array<u8> payload(package_allocator());
    for (usize index = 0; index < reader.value()->entry_count(); ++index) {
        const assets::PackageEntry& entry = reader.value()->entry_at(index);
        if (entry.is_deleted() || entry.is_external()) {
            continue;  // a patch's tombstone or another package's chunk: nothing to ship from here
        }
        if (Status read = reader.value()->read_entry(entry, payload); !read) {
            return read;
        }
        CookAsset asset;
        asset.id = entry.id;
        asset.variant = entry.variant;
        asset.kind = entry.kind;
        const Span<const cy::AssetId> dependencies = reader.value()->dependencies(entry);
        asset.dependencies.assign(dependencies.begin(), dependencies.end());
        asset.payload.assign(payload.data(), payload.data() + payload.size());
        out.push_back(std::move(asset));
    }
    return ok();
}

[[nodiscard]] Status read_upstreams(NodeContext& context, const std::string& scratch,
                                    std::vector<CookAsset>& out) {
    Array<u8> bytes(package_allocator());
    const std::string staged = scratch + "/cy_package_node_input.cypak";
    for (const std::string& upstream : context.node().upstreams) {
        if (Status read = context.read(upstream, bytes); !read) {
            return read;
        }
        Status staged_ok = stage(staged, bytes);
        if (staged_ok) {
            staged_ok = read_cooked(staged, out);
        }
        (void)assets::fs::remove_file(staged.c_str());
        if (!staged_ok) {
            return staged_ok;
        }
    }
    return ok();
}

/// The id each declared authoring document carries, mapped to the document's path.
[[nodiscard]] Status index_document(
    NodeContext& context, const std::string& name,
    std::unordered_map<cy::AssetId, std::string, cy::AssetIdHash>& paths) {
    Array<u8> bytes(package_allocator());
    if (Status read = context.read(name, bytes); !read) {
        return read;
    }
    scene::serialization::Document document(package_allocator());
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (Status parsed = scene::serialization::read_text(text, document); !parsed) {
        return parsed;
    }
    paths[document.id] = name;
    return ok();
}

[[nodiscard]] Status merge_pipelines(NodeContext& context, const std::string& name,
                                     shader::PipelineManifest& merged) {
    Array<u8> bytes(package_allocator());
    if (Status read = context.read(name, bytes); !read) {
        return read;
    }
    Expected<shader::PipelineManifest, Error> recorded =
        shader::PipelineManifest::parse(package_allocator(), bytes.span());
    if (!recorded) {
        return make_unexpected(recorded.error());
    }
    return merged.merge(*recorded);
}

[[nodiscard]] Status read_table(NodeContext& context, const std::string& name,
                                ChunkPolicy& policy) {
    Array<u8> bytes(package_allocator());
    if (Status read = context.read(name, bytes); !read) {
        return read;
    }
    Expected<std::vector<ChunkAssignment>, Error> table = read_chunk_manifest(
        std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    if (!table) {
        return make_unexpected(table.error());
    }
    policy.manifest = std::move(*table);
    return ok();
}

/// The declared sources: documents name paths, a table places assets, recordings are merged.
[[nodiscard]] Status read_sources(NodeContext& context, ChunkPolicy& policy,
                                  std::vector<CookAsset>& assets,
                                  shader::PipelineManifest& pipelines) {
    std::unordered_map<cy::AssetId, std::string, cy::AssetIdHash> paths;
    for (const std::string& name : context.node().sources) {
        Status read = ok();
        if (ends_with(name, ".cyscene") || ends_with(name, ".cyprefab")) {
            read = index_document(context, name, paths);
        } else if (ends_with(name, ".cypipelines")) {
            read = merge_pipelines(context, name, pipelines);
        } else if (ends_with(name, ".cychunks")) {
            read = read_table(context, name, policy);
        }
        if (!read) {
            return read;
        }
    }
    for (CookAsset& asset : assets) {
        const auto found = paths.find(asset.id);
        asset.path = found == paths.end() ? std::string() : found->second;
    }
    return ok();
}

/// Write one planned package, staged through the scratch directory, into its declared output.
[[nodiscard]] Status write_package_output(NodeContext& context, const std::string& output,
                                          const std::string& scratch,
                                          const std::vector<CookAsset>& assets,
                                          const PlannedPackage& package) {
    assets::PackageWriter writer;
    assets::PackageManifest manifest;
    if (Status named = manifest.set_bundle(package.name); !named) {
        return named;
    }
    for (const std::string& needed : package.requires_packages) {
        if (Status added = manifest.add_dependency(needed); !added) {
            return added;
        }
    }
    if (Status set = writer.set_manifest(manifest); !set) {
        return set;
    }
    for (const usize index : package.assets) {
        const CookAsset& asset = assets[index];
        assets::PackageWriter::EntryOptions options;
        options.kind = asset.kind;
        if (Status added = writer.add(
                asset.id, asset.variant, Span<const u8>(asset.payload.data(), asset.payload.size()),
                options,
                Span<const cy::AssetId>(asset.dependencies.data(), asset.dependencies.size()));
            !added) {
            return added;
        }
    }
    const std::string staged = scratch + "/cy_package_node_output.cypak";
    Status written = writer.write(staged.c_str());
    Array<u8> produced(package_allocator());
    if (written) {
        written = assets::fs::read_whole(staged.c_str(), produced);
    }
    (void)assets::fs::remove_file(staged.c_str());
    if (!written) {
        return written;
    }
    return context.write(output, produced.data(), produced.size());
}

/// Every declared output, written from the plan. A package with no declared output, or a declared
/// package the plan does not produce, fails the node: the graph's outputs are its declaration.
[[nodiscard]] Status write_outputs(NodeContext& context, const std::string& scratch,
                                   const std::vector<CookAsset>& assets, const ChunkPolicy& policy,
                                   const ChunkPlan& plan,
                                   const shader::PipelineManifest& pipelines) {
    usize packages_written = 0;
    for (const std::string& output : context.node().outputs) {
        Status written = ok();
        if (ends_with(output, ".cypak")) {
            const PlannedPackage* package = plan.package(package_name_of(output));
            if (package == nullptr) {
                context.diagnose(Severity::Error, "package.undeclared",
                                 "the plan produces no package named by this output", output);
                return fail(ErrorCode::NotFound, "a declared package output has no content");
            }
            written = write_package_output(context, output, scratch, assets, *package);
            ++packages_written;
        } else if (ends_with(output, ".report")) {
            const std::string report = trim_report(assets, policy, plan);
            written = context.write(output, report.data(), report.size());
        } else if (ends_with(output, ".cypipelines")) {
            Array<u8> bytes(package_allocator());
            written = pipelines.serialize(bytes);
            if (written) {
                written = context.write(output, bytes.data(), bytes.size());
            }
        }
        if (!written) {
            return written;
        }
    }
    if (packages_written != plan.packages.size()) {
        context.diagnose(Severity::Error, "package.output-missing",
                         "every planned package needs an output named <package>.cypak", "");
        return fail(ErrorCode::InvalidArgument, "a planned package has no declared output");
    }
    return ok();
}

}  // namespace

Status produce_package(NodeContext& context) noexcept {
    const NodeDesc& node = context.node();
    ChunkPolicy policy;
    for (const NodeOption& option : node.options) {
        if (Status read = read_option(policy, option); !read) {
            return read;
        }
    }
    const std::string scratch(node.option("scratch", "."));
    std::vector<CookAsset> assets;
    if (Status read = read_upstreams(context, scratch, assets); !read) {
        return read;
    }
    shader::PipelineManifest pipelines(package_allocator());
    if (Status read = read_sources(context, policy, assets, pipelines); !read) {
        return read;
    }
    Expected<ChunkPlan, Error> plan = plan_chunks(assets, policy);
    if (!plan) {
        context.diagnose(Severity::Error, "package.plan", plan.error().message, node.name);
        return make_unexpected(plan.error());
    }
    return write_outputs(context, scratch, assets, policy, *plan, pipelines);
}

}  // namespace cy::build
