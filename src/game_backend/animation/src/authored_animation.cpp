// SPDX-License-Identifier: MIT
#include <cy/game_backend/authored_animation.h>

#include <cy/animation/animation_system.h>
#include <cy/animation/library.h>
#include <cy/animation/rig_manifest.h>
#include <cy/core/assets/asset_system.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/assets/package.h>
#include <cy/core/assets/vfs.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/ownership.h>
#include <cy/game_backend/animation_backend.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <system_error>

namespace cy::game_backend {
namespace {

/// A path the manifest names inside its rig's directory: relative, and never leaving it.
[[nodiscard]] bool inside(std::string_view path) noexcept {
    return !path.empty() && path.front() != '/' && path.find("..") == std::string_view::npos &&
           path.find('\\') == std::string_view::npos && path.find(':') == std::string_view::npos;
}

[[nodiscard]] Status read_record(const std::string& path, Array<u8>& record) noexcept {
    Array<u8> cooked(record.allocator());
    if (Status read = assets::fs::read_whole(path.c_str(), cooked); !read) {
        return read;
    }
    const auto payload = assets::read_cooked_payload(cooked.data(), cooked.size(), true);
    if (!payload) {
        return make_unexpected(payload.error());
    }
    record.clear();
    return record.append(*payload);
}

/// The longest side of the box about its joints at rest.
[[nodiscard]] f32 height_of(const animation::Skeleton& skeleton) noexcept {
    Aabb box = Aabb::empty();
    for (const Transform& joint : skeleton.bind_model()) {
        box = Aabb::from_min_max(cwise_min(box.min, joint.translation),
                                 cwise_max(box.max, joint.translation));
    }
    const Vec3 size = box.max - box.min;
    return std::max({size.x, size.y, size.z, 0.0F});
}

}  // namespace

/// Everything one session's animation owns, dropped before the workers it was read on.
struct AuthoredAnimation::Loaded {
    Loaded() noexcept = default;
    ~Loaded() {
        adapter.reset();
        system.reset();
        library.reset();
        if (assets_started) {
            assets.shutdown();
        }
        if (async_started) {
            async.stop();
        }
    }

    Loaded(const Loaded&) = delete;
    Loaded& operator=(const Loaded&) = delete;
    Loaded(Loaded&&) = delete;
    Loaded& operator=(Loaded&&) = delete;

    [[nodiscard]] Status start(Allocator& allocator, jobs::JobSystem& workers) noexcept;
    /// The record of the cooked file at `path`, as `id`.
    [[nodiscard]] Status store(Allocator& allocator, const std::string& path, AssetId id) noexcept;

    jobs::AsyncService async;
    assets::VirtualFileSystem files;
    assets::AssetSystem assets;
    std::unique_ptr<animation::AnimationLibrary> library;
    std::unique_ptr<animation::AnimationSystem> system;
    std::unique_ptr<AnimationAdapter> adapter;
    /// Each rig's mesh, by its `RigId`, and how tall it stands in its own units.
    std::vector<AssetId> meshes;
    std::vector<f32> heights;
    std::unique_ptr<DistantPoses> distant;
    std::vector<DistantPoses::Drawn> drawn;
    jobs::JobSystem* pool = nullptr;
    /// The length of the last tick.
    f32 tick_seconds = 0.0F;
    ecs::World* world = nullptr;
    ecs::ComponentTypeId animator = ecs::ComponentTypeId{};
    bool async_started = false;
    bool assets_started = false;
};

Status AuthoredAnimation::Loaded::start(Allocator& allocator, jobs::JobSystem& workers) noexcept {
    if (Status started = async.start(workers); !started) {
        return started;
    }
    async_started = true;
    pool = &workers;
    distant = std::make_unique<DistantPoses>(allocator);
    auto memory = make_unique<assets::MemoryMount>(allocator, "baked-rigs");
    if (!memory) {
        return make_unexpected(memory.error());
    }
    if (const auto mounted = files.mount_owned(std::move(*memory), assets::mount_priority::kMemory);
        !mounted) {
        return make_unexpected(mounted.error());
    }
    if (Status started = assets.start(workers, async, files, assets::AssetSystemConfig{});
        !started) {
        return started;
    }
    assets_started = true;
    library = std::make_unique<animation::AnimationLibrary>(allocator, assets);
    return ok();
}

Status AuthoredAnimation::Loaded::store(Allocator& allocator, const std::string& path,
                                        AssetId id) noexcept {
    Array<u8> record(allocator);
    if (Status read = read_record(path, record); !read) {
        return read;
    }
    const auto entry = assets::package_entry_path(id, {});
    return entry ? files.write(*entry, record.data(), record.size())
                 : Status{make_unexpected(entry.error())};
}

AuthoredAnimation::AuthoredAnimation(Allocator& allocator) noexcept : allocator_(&allocator) {}

AuthoredAnimation::~AuthoredAnimation() {
    stop();
}

void AuthoredAnimation::stop() noexcept {
    loaded_.reset();
    rigs_.clear();
}

abi::game::AnimationBackend* AuthoredAnimation::backend() noexcept {
    return loaded_ != nullptr ? loaded_->adapter.get() : nullptr;
}

Status AuthoredAnimation::start(const std::string& project, ecs::World& world,
                                scene::SceneTree* tree, jobs::JobSystem& workers) noexcept {
    stop();
    problems_.clear();
    auto loaded = std::make_unique<Loaded>();
    if (Status started = loaded->start(*allocator_, workers); !started) {
        return started;
    }
    const auto animator = animation::register_animator(world);
    if (!animator) {
        return make_unexpected(animator.error());
    }
    loaded->system =
        std::make_unique<animation::AnimationSystem>(*allocator_, world, *animator, tree);
    loaded->adapter =
        std::make_unique<AnimationAdapter>(*allocator_, world, *loaded->system, *animator, tree);
    loaded->world = &world;
    loaded->animator = *animator;
    loaded_ = std::move(loaded);
    return load_rigs(project);
}

Status AuthoredAnimation::load_rigs(const std::string& project) noexcept {
    const std::vector<std::string> baked = baked_rigs(project);
    for (u32 index = 0; index < baked.size(); ++index) {
        std::string reason;
        if (Status loaded = load_rig(project, baked[index], index, reason); !loaded) {
            if (reason.empty()) {
                reason = loaded.error().message;
            }
            problems_.push_back({baked[index], std::move(reason)});
        }
    }
    return ok();
}

Status AuthoredAnimation::load_rig(const std::string& project, const std::string& directory,
                                   u32 index, std::string& reason) noexcept {
    const std::string root =
        project + "/" + std::string(animation::kRigDirectory) + "/" + directory + "/";
    Array<u8> text(*allocator_);
    if (Status read =
            assets::fs::read_whole((root + std::string(animation::kRigManifestFile)).c_str(), text);
        !read) {
        return fail(read.error().code, "it has no manifest; bake it again");
    }
    animation::RigManifest manifest(*allocator_);
    if (Status parsed = animation::read_rig_manifest(
            {reinterpret_cast<const char*>(text.data()), text.size()}, manifest);
        !parsed) {
        return parsed;
    }
    // Ids local to this session: the rig's place among the baked ones, and the record's in it.
    const u64 rig = u64{index} + 1U;
    const AssetId skeleton{rig, 1};
    const AssetId program{rig, 2};
    char skeleton_name[AssetId::kTextLength + 1] = {};
    (void)manifest.skeleton.format(skeleton_name);
    if (Status stored = loaded_->store(
            *allocator_, project + "/.cy/cooked/" + skeleton_name + ".cyasset", skeleton);
        !stored) {
        return fail(ErrorCode::NotFound,
                    "the rig's skeleton is not cooked; import its model again");
    }
    if (!inside(manifest.program.text())) {
        return fail(ErrorCode::InvalidArgument, "the rig's program lies outside its directory");
    }
    if (Status stored =
            loaded_->store(*allocator_, root + std::string(manifest.program.text()), program);
        !stored) {
        return stored;
    }
    std::vector<AssetId> clips;
    for (const animation::RigClip& clip : manifest.clips) {
        if (!inside(clip.path.text())) {
            return fail(ErrorCode::InvalidArgument, "a rig's clip lies outside its directory");
        }
        const AssetId id{rig, 3U + clips.size()};
        if (Status stored = loaded_->store(*allocator_, root + std::string(clip.path.text()), id);
            !stored) {
            reason = "its clip '" + std::string(clip.name.text()) + "': " + stored.error().message;
            return stored;
        }
        clips.push_back(id);
    }
    const auto bound = loaded_->library->rig({skeleton, program, {clips.data(), clips.size()}});
    if (!bound) {
        return make_unexpected(bound.error());
    }
    const auto added = loaded_->system->add_rig(**bound);
    if (!added) {
        return make_unexpected(added.error());
    }
    loaded_->meshes.resize(usize{*added} + 1U);
    loaded_->meshes[*added] = manifest.mesh;
    loaded_->heights.resize(loaded_->meshes.size());
    loaded_->heights[*added] = height_of((*bound)->skeleton());
    const std::string name(manifest.rig.text());
    if (Status registered = loaded_->adapter->add_rig(name.c_str(), *added); !registered) {
        return registered;
    }
    rigs_.push_back(name);
    return ok();
}

Status AuthoredAnimation::tick(f32 seconds) noexcept {
    if (loaded_ == nullptr) {
        return ok();
    }
    loaded_->tick_seconds = seconds;
    if (Status ran = loaded_->system->run(1, seconds, loaded_->pool); !ran) {
        return ran;
    }
    if (Status moved = loaded_->adapter->update(seconds); !moved) {
        return moved;
    }
    return loaded_->adapter->end_tick();
}

Status AuthoredAnimation::begin_frame() noexcept {
    return loaded_ != nullptr ? loaded_->adapter->begin_frame() : ok();
}

Status AuthoredAnimation::present(const PoseViewer& viewer,
                                  Span<const ecs::Entity> drawn) noexcept {
    if (loaded_ == nullptr) {
        return ok();
    }
    loaded_->drawn.clear();
    for (const ecs::Entity entity : drawn) {
        const auto* animator = loaded_->world->get<animation::Animator>(entity, loaded_->animator);
        if (animator == nullptr || animator->rig >= loaded_->heights.size() ||
            !loaded_->system->poses().live(animator->pose)) {
            continue;
        }
        const Transform placed = loaded_->system->placement_of(entity);
        const f32 scale = std::max(
            {std::fabs(placed.scale.x), std::fabs(placed.scale.y), std::fabs(placed.scale.z)});
        loaded_->drawn.push_back(
            {entity, loaded_->heights[animator->rig] * scale, placed.translation});
    }
    return loaded_->distant->update(*loaded_->system, viewer,
                                    {loaded_->drawn.data(), loaded_->drawn.size()},
                                    loaded_->tick_seconds, loaded_->pool);
}

u32 AuthoredAnimation::distant() const noexcept {
    return loaded_ != nullptr ? loaded_->distant->distant() : 0U;
}

u64 AuthoredAnimation::poses_worked_out() const noexcept {
    if (loaded_ == nullptr) {
        return 0;
    }
    const animation::AnimationSystemStats& stats = loaded_->system->stats();
    return stats.evaluated_total + stats.foreseen_total;
}

bool AuthoredAnimation::pose_of(ecs::Entity entity, AnimatedPose& out) const noexcept {
    const auto* animator = loaded_ != nullptr
                               ? loaded_->world->get<animation::Animator>(entity, loaded_->animator)
                               : nullptr;
    if (animator == nullptr || animator->rig >= loaded_->meshes.size() ||
        !loaded_->system->poses().live(animator->pose)) {
        return false;
    }
    out.mesh = loaded_->meshes[animator->rig];
    out.matrices = loaded_->distant->pose_of(entity);
    if (out.matrices.empty()) {
        out.matrices = loaded_->system->poses().current(animator->pose);
    }
    return true;
}

std::vector<std::string> baked_rigs(const std::string& project) {
    std::vector<std::string> names;
    if (project.empty()) {
        // No project, no baked rigs: never the working directory's.
        return names;
    }
    std::error_code error;
    const std::filesystem::path root =
        std::filesystem::path(project) / std::string(animation::kRigDirectory);
    for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
        if (entry.is_directory(error)) {
            names.push_back(entry.path().filename().string());
        }
    }
    // In name order, so the rigs register in the same order on every machine.
    std::ranges::sort(names);
    return names;
}

}  // namespace cy::game_backend
