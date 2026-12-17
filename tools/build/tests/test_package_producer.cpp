// SPDX-License-Identifier: MIT
// Build-time packaging, as a graph node over a real cook. M11.e, `asset-import-pipeline` —
// "Build-time cooking and packaging":
//
//   Scenario: Unreferenced asset is excluded — WHEN an asset is not reachable from any root scene
//   or explicit include THEN it SHALL be excluded from the package and listed in the report.
//
//   Scenario: Chunked packaging — WHEN packages are chunked per level THEN each level's package
//   SHALL be independently mountable, enabling partial downloads and patches.
//
// A project of two levels, three props and an orphan is cooked by the `cook` node and packaged by
// the `package` node. Each level's package is then mounted ALONE into a fresh asset system and its
// level loaded with every dependency; the orphan is in no package and named in the report; the
// merged pipeline manifest warms a pipeline cache; and an edit to one level's prop changes that
// level's package and nothing else, so the patch between the two builds carries one package.

#include <cy/backends/shader/pipeline.h>
#include <cy/build/content_package.h>
#include <cy/build/content_producers.h>
#include <cy/build/description.h>
#include <cy/build/package.h>
#include <cy/build/patch.h>
#include <cy/build/service.h>
#include <cy/core/assets/asset_system.h>
#include <cy/core/assets/file.h>
#include <cy/core/assets/package.h>
#include <cy/core/assets/vfs.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ecs/world.h>
#include <cy/scene/serialization/document.h>
#include <cy/scene/serialization/format.h>
#include <cy/test/fixtures.h>
#include <cy/test/test.h>

#include <filesystem>
#include <string>
#include <vector>

using namespace cy;
using namespace cy::build;

namespace {

constexpr u64 kPackMarkerType = 0x9A7C'0001ULL;

struct PackMarker {
    u32 value = 0;
};

[[nodiscard]] Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Assets);
}

[[nodiscard]] const reflect::TypeInfo& pack_marker_type() noexcept {
    static reflect::FieldInfo fields[1];
    fields[0].name = "value";
    fields[0].id = reflect::FieldId(1);
    fields[0].kind = reflect::FieldKind::U32;
    fields[0].offset = 0;
    fields[0].size = sizeof(u32);
    static reflect::TypeInfo info;
    info.name = "cy::build::test::PackMarker";
    info.id = reflect::TypeId(kPackMarkerType);
    info.size = static_cast<u32>(sizeof(PackMarker));
    info.alignment = static_cast<u32>(alignof(PackMarker));
    info.trivially_relocatable = true;
    info.fields = fields;
    info.field_count = 1;
    return info;
}

// The project's asset ids. Minted ids would do; fixed ones make a failure message readable.
const AssetId kLevelA(0, 0xAAAA);
const AssetId kLevelB(0, 0xBBBB);
const AssetId kShared(0, 0x5A5A);
const AssetId kCrate(0, 0xA001);
const AssetId kBarrel(0, 0xB001);
const AssetId kOrphan(0, 0x0F0F);

[[nodiscard]] std::string id_text(AssetId id) {
    char text[AssetId::kTextLength + 1] = {};
    (void)id.format(text);
    return text;
}

/// A document of one entity carrying the marker, instancing `instances`.
[[nodiscard]] std::string document_text(scene::serialization::AssetKind kind, AssetId id, u32 value,
                                        std::initializer_list<AssetId> instances) {
    using namespace cy::scene::serialization;
    Document document(allocator());
    document.kind = kind;
    document.id = id;
    const Expected<DocumentEntity*, Error> entity = document.add_entity(kNoLocalId, "e");
    CY_REQUIRE(entity.has_value());
    const Expected<ComponentData*, Error> component =
        (*entity)->ensure(reflect::TypeId(kPackMarkerType));
    CY_REQUIRE(component.has_value());
    CY_REQUIRE((*component)
                   ->record.set_scalar(reflect::FieldId(1), serialize::WireType::U32, &value, 4)
                   .has_value());
    for (const AssetId source : instances) {
        CY_REQUIRE(document.add_instance(source, kNoLocalId, "instance").has_value());
    }
    Array<char> text(allocator());
    CY_REQUIRE(write_text(document, text).has_value());
    return {text.data(), text.size()};
}

/// Two pipeline states a play session used, collected and serialized.
[[nodiscard]] std::string recorded_pipelines(const char* program, u32 uses) {
    const assets::ContentHash programs[] = {
        assets::content_hash(program, std::char_traits<char>::length(program))};
    shader::PipelineStateInputs inputs;
    inputs.programs = {programs, 1};
    inputs.sample_count = 1;
    const shader::PipelineStateKey key = shader::derive_pipeline_state_key(inputs);
    shader::PipelineManifest manifest(allocator());
    for (u32 use = 0; use < uses; ++use) {
        CY_REQUIRE(manifest.record(key, {programs, 1}).has_value());
    }
    Array<u8> bytes(allocator());
    CY_REQUIRE(manifest.serialize(bytes).has_value());
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

const char* const kDocuments[] = {
    "content/levels/a.cyscene",      "content/levels/b.cyscene",
    "content/props/shared.cyprefab", "content/props/crate.cyprefab",
    "content/props/barrel.cyprefab", "content/unused/orphan.cyprefab",
};

class PackagingProject {
public:
    explicit PackagingProject(const char* label)
        : temp_(label), world_(allocator(), ecs::WorldConfig{"package-node", 1024}) {
        CY_REQUIRE(temp_.valid());
        CY_REQUIRE(world_.initialize().has_value());
        CY_REQUIRE(world_.components().register_reflected(pack_marker_type()).has_value());
        CY_REQUIRE(producers_.add_builtins().has_value());
        CY_REQUIRE(add_content_producers(producers_, &world_).has_value());
        CY_REQUIRE(assets::fs::create_directories(scratch().c_str()).has_value());
        write_project(1);
    }

    [[nodiscard]] std::string root() const { return temp_.path() + "/project"; }
    [[nodiscard]] std::string scratch() const { return temp_.path() + "/scratch"; }
    [[nodiscard]] std::string path(const char* name) const { return temp_.path() + "/" + name; }

    void write(const std::string& name, std::string_view content) const {
        const std::string full = root() + "/" + name;
        CY_REQUIRE(
            assets::fs::create_directories(full.substr(0, full.rfind('/')).c_str()).has_value());
        CY_REQUIRE(
            assets::fs::write_atomic(full.c_str(), content.data(), content.size()).has_value());
    }

    /// The whole project. `barrel` is the value in level B's own prop, which a later edit changes.
    void write_project(u32 barrel) const {
        using scene::serialization::AssetKind;
        write(kDocuments[0], document_text(AssetKind::Scene, kLevelA, 10, {kCrate, kShared}));
        write(kDocuments[1], document_text(AssetKind::Scene, kLevelB, 20, {kBarrel, kShared}));
        write(kDocuments[2], document_text(AssetKind::Prefab, kShared, 30, {}));
        write(kDocuments[3], document_text(AssetKind::Prefab, kCrate, 40, {}));
        write(kDocuments[4], document_text(AssetKind::Prefab, kBarrel, barrel, {}));
        write(kDocuments[5], document_text(AssetKind::Prefab, kOrphan, 60, {}));
        write("pipelines/session_a.cypipelines", recorded_pipelines("forward", 3));
        write("pipelines/session_b.cypipelines", recorded_pipelines("forward", 2));
    }

    [[nodiscard]] std::string description() const {
        const std::string scratch_word = std::filesystem::path(scratch()).generic_string();
        std::string text =
            "cybuild 1\nroot \"package:levels\"\nnode \"cook:content\" cook \"cook\" 1\n";
        for (const char* document : kDocuments) {
            text += std::string("  source \"") + document + "\"\n";
        }
        text +=
            "  output \"derived/content.cypak\"\n"
            "  option \"source\" \"content\"\n"
            "  option \"variant\" \"desktop\"\n"
            "  option \"scratch\" \"" +
            scratch_word + "\"\n";
        text += "node \"package:levels\" cook \"package\" 1\n  upstream \"cook:content\"\n";
        for (const char* document : kDocuments) {
            text += std::string("  source \"") + document + "\"\n";
        }
        text +=
            "  source \"pipelines/session_a.cypipelines\"\n"
            "  source \"pipelines/session_b.cypipelines\"\n"
            "  output \"packages/level_a.cypak\"\n"
            "  output \"packages/level_b.cypak\"\n"
            "  output \"packages/trim.report\"\n"
            "  output \"packages/pipelines.cypipelines\"\n"
            "  option \"rule\" \"scene\"\n"
            "  option \"scene\" \"level_a=" +
            id_text(kLevelA) +
            "\"\n"
            "  option \"scene\" \"level_b=" +
            id_text(kLevelB) +
            "\"\n"
            "  option \"variant\" \"desktop\"\n"
            "  option \"scratch\" \"" +
            scratch_word + "\"\n";
        return text;
    }

    /// Build the graph into `artefacts`, sharing one cache across builds.
    [[nodiscard]] BuildReport build(BuildGraph& graph) {
        CY_REQUIRE(read_description(description(), graph, &producers_).has_value());
        sources_ = std::make_unique<DirectorySourceProvider>(root());
        BuildConfig config;
        config.graph = &graph;
        config.producers = &producers_;
        config.sources = sources_.get();
        config.artefact_root = path("artefacts");
        cache_ = path("cache");
        config.cache.local = cache_.c_str();
        config.workers = 0;
        BuildService service;
        CY_REQUIRE(service.configure(std::move(config)).has_value());
        Expected<BuildReport, Error> report = service.build();
        CY_REQUIRE(report.has_value());
        return report.has_value() ? std::move(*report) : BuildReport{};
    }

    /// The bytes of one output of one node.
    [[nodiscard]] std::string output(const BuildReport& report, std::string_view node,
                                     std::string_view name) const {
        for (const NodeResult& result : report.nodes) {
            if (result.name != node) {
                continue;
            }
            for (const NodeOutput& produced : result.outputs) {
                if (produced.name == name) {
                    ArtefactStore store;
                    CY_REQUIRE(store.configure(path("artefacts")).has_value());
                    Array<u8> bytes(allocator());
                    CY_REQUIRE(store.get(produced.digest, bytes).has_value());
                    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
                }
            }
        }
        CY_REQUIRE(false);
        return {};
    }

private:
    cy::test::TempDir temp_;
    ecs::World world_;
    ProducerRegistry producers_;
    std::unique_ptr<DirectorySourceProvider> sources_;
    std::string cache_;
};

[[nodiscard]] const NodeResult* result_for(const BuildReport& report, std::string_view name) {
    for (const NodeResult& result : report.nodes) {
        if (result.name == name) {
            return &result;
        }
    }
    return nullptr;
}

/// One package, mounted alone into a fresh asset system, with its loads counted.
class MountedAlone {
public:
    MountedAlone(const std::string& file, std::string_view bytes) {
        CY_REQUIRE(assets::fs::write_atomic(file.c_str(), bytes.data(), bytes.size()).has_value());
        jobs::JobSystemConfig config;
        config.worker_count = 2;
        CY_REQUIRE(jobs_.start(config).has_value());
        CY_REQUIRE(async_.start(jobs_).has_value());
        auto reader = assets::PackageReader::open(file.c_str(), assets::PackageOpenOptions{});
        CY_REQUIRE(reader.has_value());
        manifest_bundle_ = reader.value()->manifest().bundle;
        dependency_count_ = reader.value()->manifest().dependency_count;
        auto mount =
            make_unique<assets::PackageMount>(current_allocator(), std::move(reader.value()));
        CY_REQUIRE(mount.has_value());
        CY_REQUIRE(files_.mount_owned(std::move(mount.value()), 0).has_value());
        CY_REQUIRE(assets_.start(jobs_, async_, files_, assets::AssetSystemConfig{}).has_value());
    }

    ~MountedAlone() {
        assets_.shutdown();
        async_.stop();
        jobs_.shutdown();
    }

    MountedAlone(const MountedAlone&) = delete;
    MountedAlone& operator=(const MountedAlone&) = delete;

    /// Whether `id` loads as itself — not a placeholder — along with everything it depends on.
    [[nodiscard]] bool loads_whole(AssetId id) {
        assets::LoadOptions options;
        options.variant = assets::VariantKey::parse("desktop").value();
        const u64 placeholders = assets_.stats().placeholders_served;
        Expected<Ref<assets::AssetData>, Error> loaded = assets_.load(id, options);
        return loaded.has_value() && !loaded.value()->is_placeholder() &&
               assets_.stats().placeholders_served == placeholders;
    }

    [[nodiscard]] u64 dependency_loads() const { return assets_.stats().dependency_loads; }
    [[nodiscard]] const std::string& bundle() const { return manifest_bundle_; }
    [[nodiscard]] u32 package_dependencies() const { return dependency_count_; }

private:
    jobs::JobSystem jobs_;
    jobs::AsyncService async_;
    assets::VirtualFileSystem files_;
    assets::AssetSystem assets_;
    std::string manifest_bundle_;
    u32 dependency_count_ = 0;
};

}  // namespace

CY_TEST_CASE("packaging per level writes independently mountable packages and trims the orphan") {
    PackagingProject project("package-node");
    BuildGraph graph;
    const BuildReport report = project.build(graph);
    CY_REQUIRE(report.succeeded());
    const NodeResult* packaged = result_for(report, "package:levels");
    CY_REQUIRE(packaged != nullptr);
    CY_CHECK(packaged->outcome == NodeOutcome::Ran);
    CY_CHECK(report.violations.empty());

    // --- Chunked packaging: each level's package mounts alone and loads its level whole --------
    {
        MountedAlone level_a(project.path("level_a.cypak"),
                             project.output(report, "package:levels", "packages/level_a.cypak"));
        CY_CHECK(level_a.bundle() == "level_a");
        CY_CHECK_EQ(level_a.package_dependencies(), 0U);  // it needs no other package
        CY_CHECK(level_a.loads_whole(kLevelA));
        CY_CHECK_EQ(level_a.dependency_loads(), u64{2});  // the crate and the shared prop
        CY_CHECK_FALSE(level_a.loads_whole(kLevelB));     // the other level is not in it
        CY_CHECK_FALSE(level_a.loads_whole(kOrphan));
    }
    {
        MountedAlone level_b(project.path("level_b.cypak"),
                             project.output(report, "package:levels", "packages/level_b.cypak"));
        CY_CHECK(level_b.loads_whole(kLevelB));
        CY_CHECK_EQ(level_b.dependency_loads(), u64{2});  // the barrel and the shared prop
        CY_CHECK_FALSE(level_b.loads_whole(kCrate));
        CY_CHECK_FALSE(level_b.loads_whole(kOrphan));
    }

    // --- Unreferenced asset excluded, and listed in the report ----------------------------------
    const std::string trimmed = project.output(report, "package:levels", "packages/trim.report");
    CY_CHECK(trimmed.starts_with("cytrim 1\nrule scene\n"));
    CY_CHECK(trimmed.find("excluded " + id_text(kOrphan) +
                          " prefab "
                          "\"content/unused/orphan.cyprefab\" unreachable\n") != std::string::npos);
    CY_CHECK(trimmed.find("package \"level_a\" assets 3 ") != std::string::npos);
    CY_CHECK(trimmed.find("package \"level_b\" assets 3 ") != std::string::npos);
    CY_CHECK(trimmed.find("summary packaged 6 excluded 1\n") != std::string::npos);

    // --- The pipeline manifest for warm-up: both sessions merged, and it warms a cache ---------
    const std::string pipelines =
        project.output(report, "package:levels", "packages/pipelines.cypipelines");
    Expected<shader::PipelineManifest, Error> manifest = shader::PipelineManifest::parse(
        allocator(),
        Span<const u8>(reinterpret_cast<const u8*>(pipelines.data()), pipelines.size()));
    CY_REQUIRE(manifest.has_value());
    CY_REQUIRE(manifest->size() == 1);
    CY_CHECK_EQ(manifest->entry_at(0)->uses, 5U);
}

CY_TEST_CASE(
    "an edit to one level's content re-packages that level alone, and the patch carries "
    "one package") {
    PackagingProject project("package-node-patch");
    BuildGraph first_graph;
    const BuildReport first = project.build(first_graph);
    CY_REQUIRE(first.succeeded());

    // Nothing changed: the packaging node is served from the cache — the incremental half of a
    // build-time cook.
    BuildGraph again_graph;
    const BuildReport again = project.build(again_graph);
    CY_REQUIRE(again.succeeded());
    const NodeResult* cached = result_for(again, "package:levels");
    CY_REQUIRE(cached != nullptr);
    CY_CHECK(cached->outcome == NodeOutcome::Cached);

    // Level B's own prop changes. Level A's package must be byte-identical, level B's must not.
    project.write_project(99);
    BuildGraph edited_graph;
    const BuildReport edited = project.build(edited_graph);
    CY_REQUIRE(edited.succeeded());
    CY_CHECK(project.output(first, "package:levels", "packages/level_a.cypak") ==
             project.output(edited, "package:levels", "packages/level_a.cypak"));
    CY_CHECK(project.output(first, "package:levels", "packages/level_b.cypak") !=
             project.output(edited, "package:levels", "packages/level_b.cypak"));

    // The content manifest a patch is computed from: between the two builds only level B's package
    // differs, so a player who has the first build downloads one package.
    Provenance provenance;
    provenance.project = "packaging";
    Expected<PackageSet, Error> before = assemble(first_graph, first, provenance);
    Expected<PackageSet, Error> after = assemble(edited_graph, edited, provenance);
    CY_REQUIRE(before.has_value());
    CY_REQUIRE(after.has_value());
    const PatchManifest patch = diff(*before, *after);
    bool carries_level_a = false;
    bool carries_level_b = false;
    for (const PatchChunk& chunk : patch.added) {
        carries_level_a = carries_level_a || chunk.name == "packages/level_a.cypak";
        carries_level_b = carries_level_b || chunk.name == "packages/level_b.cypak";
    }
    CY_CHECK(carries_level_b);
    CY_CHECK_FALSE(carries_level_a);

    // An edit to the orphan, which nothing ships, changes no package at all.
    project.write(kDocuments[5],
                  document_text(scene::serialization::AssetKind::Prefab, kOrphan, 61, {}));
    BuildGraph orphan_graph;
    const BuildReport orphan = project.build(orphan_graph);
    CY_REQUIRE(orphan.succeeded());
    CY_CHECK(project.output(edited, "package:levels", "packages/level_a.cypak") ==
             project.output(orphan, "package:levels", "packages/level_a.cypak"));
    CY_CHECK(project.output(edited, "package:levels", "packages/level_b.cypak") ==
             project.output(orphan, "package:levels", "packages/level_b.cypak"));
}

namespace {

[[nodiscard]] CookAsset cooked(AssetId id, const char* path, std::vector<AssetId> dependencies) {
    CookAsset asset;
    asset.id = id;
    asset.kind = assets::AssetKind::Prefab;
    asset.path = path;
    asset.dependencies = std::move(dependencies);
    asset.payload.assign(16, 1);
    return asset;
}

[[nodiscard]] std::vector<CookAsset> rule_project() {
    return {cooked(kLevelA, "content/levels/a.cyscene", {kCrate, kShared}),
            cooked(kCrate, "content/props/crate.cyprefab", {}),
            cooked(kShared, "content/shared/s.cyprefab", {}),
            cooked(kOrphan, "content/unused/o.cyprefab", {})};
}

}  // namespace

CY_TEST_CASE("folder and table rules place each asset once and record the packages each needs") {
    ChunkPolicy policy;
    // push_back rather than `= {kLevelA}`: GCC 13 under ASan reports a false -Warray-bounds on a
    // one-element initializer-list assignment of a 16-byte type.
    policy.includes.push_back(kLevelA);

    policy.rule = ChunkRule::Folder;
    policy.folder_depth = 2;
    Expected<ChunkPlan, Error> folders = plan_chunks(rule_project(), policy);
    CY_REQUIRE(folders.has_value());
    const PlannedPackage* levels = folders->package("content/levels");
    CY_REQUIRE(levels != nullptr);
    CY_CHECK(folders->package("content/unused") == nullptr);  // only the orphan lives there
    if (levels != nullptr) {
        CY_CHECK(levels->requires_packages ==
                 std::vector<std::string>{"content/props", "content/shared"});
    }
    CY_REQUIRE(folders->excluded.size() == 1);
    if (folders->excluded.size() == 1) {
        CY_CHECK(rule_project()[folders->excluded[0].asset].id == kOrphan);
    }

    Expected<std::vector<ChunkAssignment>, Error> table = read_chunk_manifest(
        "cychunks 1\nchunk \"common\" \"content/shared/\"\nchunk \"level\" \"content/\"\n");
    CY_REQUIRE(table.has_value());
    policy.rule = ChunkRule::Manifest;
    policy.manifest = *table;
    Expected<ChunkPlan, Error> tabled = plan_chunks(rule_project(), policy);
    CY_REQUIRE(tabled.has_value());
    CY_REQUIRE(tabled->packages.size() == 2);
    const PlannedPackage* level = tabled->package("level");
    const PlannedPackage* common = tabled->package("common");
    CY_REQUIRE(level != nullptr);
    CY_REQUIRE(common != nullptr);
    if (level == nullptr || common == nullptr) {
        return;
    }
    CY_CHECK_EQ(level->assets.size(), usize{2});
    CY_CHECK(level->requires_packages == std::vector<std::string>{"common"});
    CY_CHECK(common->requires_packages.empty());
}

CY_TEST_CASE("packaging refuses a dependency that was never cooked, and a cook with no root") {
    std::vector<CookAsset> project = rule_project();
    project[0].dependencies.push_back(kBarrel);  // named, never cooked
    ChunkPolicy policy;
    policy.scenes.push_back(SceneRoot{"level_a", kLevelA});
    Expected<ChunkPlan, Error> plan = plan_chunks(project, policy);
    CY_REQUIRE_FALSE(plan.has_value());
    CY_CHECK(plan.error().code == ErrorCode::NotFound);
    CY_CHECK(std::string(plan.error().message).find(id_text(kBarrel)) != std::string::npos);

    CY_CHECK_FALSE(plan_chunks(rule_project(), ChunkPolicy{}).has_value());
}
