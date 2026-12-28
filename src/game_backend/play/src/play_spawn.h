// SPDX-License-Identifier: MIT
#pragma once
// `Spawn` for a project: its prefabs are the nodes its author placed. `Spawn.copy(of:)` names one,
// and an instance is a copy of it and everything below it, as authored, with its bodies, its
// behaviours and its navigation obstacles.

#include <cy/abi/game/spawn.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/gameplay/play/session.h>

namespace cy::game_backend {

class PlaySpawn final : public abi::game::SpawnBackend {
public:
    /// What the game gives the nodes of a copy, before the call that asked for it returns.
    using Populate = Status (*)(void* user, const gameplay::CopiedNode& copy) noexcept;

    PlaySpawn(Allocator& allocator, gameplay::PlaySession& session, Populate populate,
              void* user) noexcept
        : allocator_(&allocator), session_(&session), populate_(populate), user_(user) {}

    /// A project has no prefab assets, so no path names one.
    [[nodiscard]] CyResult resolve(const char* asset, bool may_load,
                                   CyPrefab& out_prefab) noexcept override;
    /// The same prefab for a node and for any copy of it.
    [[nodiscard]] CyResult prefab_of(CyEntity entity, CyPrefab& out_prefab) noexcept override;
    [[nodiscard]] CyResult instantiate(CyPrefab prefab, const CySpawnParams& params,
                                       CyEntity& out_root) noexcept override;
    [[nodiscard]] CyResult instantiate_many(CyPrefab prefab, CyEntity parent,
                                            Span<const CyPose> poses,
                                            Span<CyEntity> out_roots) noexcept override;
    [[nodiscard]] CyResult destroy(CyEntity root) noexcept override;

private:
    [[nodiscard]] Expected<ecs::Entity, Error> make(CyPrefab prefab, CyEntity parent,
                                                    const Transform& placement) noexcept;
    void remove(ecs::Entity root) noexcept;

    Allocator* allocator_;
    gameplay::PlaySession* session_;
    Populate populate_;
    void* user_;
};

}  // namespace cy::game_backend
