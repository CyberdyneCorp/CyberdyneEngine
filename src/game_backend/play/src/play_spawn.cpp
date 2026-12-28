// SPDX-License-Identifier: MIT
#include "play_spawn.h"

#include <cy/abi/errors.h>
#include <cy/abi/host.h>
#include <cy/core/memory/array.h>
#include <cy/game_backend/spawn_backend.h>
#include <cy/scene/node.h>

namespace cy::game_backend {
namespace {

/// A prefab is an authored row, above a mark that keeps the first of them from being null.
constexpr CyPrefab kAuthored = CyPrefab{1} << 32U;

constexpr float kAuthoredSize[3] = {0.0F, 0.0F, 0.0F};

}  // namespace

CyResult PlaySpawn::resolve(const char* /*asset*/, bool /*may_load*/,
                            CyPrefab& /*out_prefab*/) noexcept {
    return abi::report(CY_RESULT_NOT_FOUND,
                       "spawn_resolve: a project has no prefab assets; name a node of its world "
                       "with Spawn.copy(of:)");
}

CyResult PlaySpawn::prefab_of(CyEntity entity, CyPrefab& out_prefab) noexcept {
    const u32 row = session_->row_of(abi::from_abi(entity));
    if (row == scene::serialization::WorldNode::kNoParent) {
        return abi::report(CY_RESULT_NOT_FOUND,
                           "spawn_prefab_of: the entity is no node of the authored world");
    }
    out_prefab = kAuthored | session_->origin_of(row);
    return CY_RESULT_OK;
}

Expected<ecs::Entity, Error> PlaySpawn::make(CyPrefab prefab, CyEntity parent,
                                             const Transform& placement) noexcept {
    if ((prefab & ~CyPrefab{0xFFFFFFFFU}) != kAuthored) {
        return fail(ErrorCode::NotFound, "spawn: the prefab is null or not of this world");
    }
    const auto copy =
        session_->copy_node(static_cast<u32>(prefab), placement, abi::from_abi(parent));
    if (!copy) {
        return make_unexpected(copy.error());
    }
    if (Status populated = populate_(user_, *copy); !populated) {
        remove(copy->root);
        return make_unexpected(populated.error());
    }
    return copy->root;
}

void PlaySpawn::remove(ecs::Entity root) noexcept {
    if (const scene::Node node = session_->tree()->node(root); node.valid()) {
        (void)session_->tree()->destroy_node(node);
    }
}

CyResult PlaySpawn::instantiate(CyPrefab prefab, const CySpawnParams& params,
                                CyEntity& out_root) noexcept {
    const auto made = make(prefab, params.parent, placement_of(params.pose, params.scale));
    if (!made) {
        return abi::report(made.error());
    }
    out_root = abi::to_abi(*made);
    return CY_RESULT_OK;
}

CyResult PlaySpawn::instantiate_many(CyPrefab prefab, CyEntity parent, Span<const CyPose> poses,
                                     Span<CyEntity> out_roots) noexcept {
    Array<ecs::Entity> batch(*allocator_);
    if (Status reserved = batch.reserve(poses.size()); !reserved) {
        return abi::report(reserved.error());
    }
    for (const CyPose& pose : poses) {
        const auto made = make(prefab, parent, placement_of(pose, kAuthoredSize));
        if (!made) {
            for (const ecs::Entity root : batch) {
                remove(root);
            }
            return abi::report(made.error());
        }
        (void)batch.push_back(*made);  // reserved above
    }
    for (usize index = 0; index < batch.size(); ++index) {
        out_roots[index] = abi::to_abi(batch[index]);
    }
    return CY_RESULT_OK;
}

CyResult PlaySpawn::destroy(CyEntity root) noexcept {
    const scene::Node node = session_->tree()->node(abi::from_abi(root));
    if (!node.valid()) {
        return abi::report(CY_RESULT_NOT_FOUND, "spawn_destroy: the entity is not a live node");
    }
    if (node.entity() == session_->tree()->root().entity()) {
        return abi::report(CY_RESULT_INVALID_ARGUMENT,
                           "spawn_destroy: the world's root is not a copy of anything");
    }
    const Status destroyed = session_->tree()->destroy_node(node);
    return destroyed ? CY_RESULT_OK : abi::report(destroyed.error());
}

}  // namespace cy::game_backend
