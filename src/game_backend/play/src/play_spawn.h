// SPDX-License-Identifier: MIT
#pragma once
// `Spawn` for a project: its prefabs are the nodes its author placed. `Spawn.copy(of:)` names one,
// and an instance is a copy of it and everything below it, as authored, with its bodies, its
// behaviours and its navigation obstacles.

#include <cy/abi/game/spawn.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/gameplay/play/session.h>

#include <vector>

namespace cy::game_backend {

/// Everything a play has made and unmade, in the order it did. Which row, entity and slot the next
/// thing gets follows from that and from nothing else, so whoever does it all again from the
/// authored world has the same ones: play_state.h.
class PlayLog {
public:
    enum class Kind : u8 {
        /// A copy of the authored row `row` at `placement` under `parent`, which became `entity`.
        Copy,
        /// `entity`, with all below it.
        Destroy,
        /// The node at `row` got its behaviour, as somebody enabled it.
        Wake,
        /// The end of a step after which rows were free again.
        Retire,
    };
    struct Entry {
        Kind kind = Kind::Copy;
        u32 row = 0;
        u64 entity = 0;
        u64 parent = 0;
        Transform placement;

        friend bool operator==(const Entry&, const Entry&) noexcept = default;
    };

    void note(const Entry& entry) {
        retires_ = retires_ || entry.kind == Kind::Destroy;
        entries_.push_back(entry);
    }
    /// Everybody in it so far has been told that they are ready.
    void note_ready() noexcept { ready_ = entries_.size(); }
    /// The step is over.
    void note_step() {
        if (retires_) {
            entries_.push_back({Kind::Retire, 0, 0, 0, {}});
            retires_ = false;
        }
    }
    [[nodiscard]] const std::vector<Entry>& entries() const noexcept { return entries_; }
    [[nodiscard]] usize ready() const noexcept { return ready_; }

private:
    std::vector<Entry> entries_;
    usize ready_ = 0;
    bool retires_ = false;
};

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

    /// What it has done. A thing done by a behaviour that is being made or destroyed for another is
    /// no entry of its own: it is done again with that one.
    [[nodiscard]] PlayLog& log() noexcept { return log_; }
    /// Whether the log says it all: a copy that was refused half way is not in it.
    [[nodiscard]] bool repeatable() const noexcept { return repeatable_; }
    /// Do an entry of the log of another play. False when it does not come out as it did there.
    [[nodiscard]] bool repeat(const PlayLog::Entry& entry) noexcept;

private:
    /// While one is there, what is made and destroyed is for something else that is.
    class Within {
    public:
        explicit Within(PlaySpawn& spawn) noexcept : spawn_(&spawn) { ++spawn.depth_; }
        ~Within() { --spawn_->depth_; }
        Within(const Within&) = delete;
        Within& operator=(const Within&) = delete;
        Within(Within&&) = delete;
        Within& operator=(Within&&) = delete;

        [[nodiscard]] bool outermost() const noexcept { return spawn_->depth_ == 1; }

    private:
        PlaySpawn* spawn_;
    };

    [[nodiscard]] Expected<ecs::Entity, Error> make(CyPrefab prefab, CyEntity parent,
                                                    const Transform& placement) noexcept;
    void remove(ecs::Entity root) noexcept;

    Allocator* allocator_;
    gameplay::PlaySession* session_;
    Populate populate_;
    void* user_;
    PlayLog log_;
    u32 depth_ = 0;
    bool repeatable_ = true;
};

}  // namespace cy::game_backend
