// SPDX-License-Identifier: MIT
#pragma once
// A playing world as bytes, and a world that goes on from them as the first one would have. ABI
// 1.28's `play_state_save` and `play_state_restore`; openspec change `menu-and-saves`.
//
// WHO IS WHO. Everything a game and the engine know of each other is by entity, so what was entity
// 214 has to be entity 214 again. Entities, rows and behaviours' slots are given out in the order
// in which things are made and unmade, so the restored world makes and unmakes everything the first
// one did (`PlayLog`), from the same authored start, and checks that each comes out as it did then.
// After that every state is put back under the numbers it was written with.
//
// WHEN. A save is of the moment between two steps. It is gone on from in two:
//
//     step 1   the game asks; who was there is made again
//     step 2   they are told they are ready, as anybody made is, and take up arms, sight and a way;
//              the game puts back what its behaviours know; and at the end of the step the engine
//              puts everything it knows over what the two steps came to, the number of the step too
//     step 3   is the step after the one that was saved
//
// Whoever was made in the very step that was saved had not been told yet, so is made at the end of
// step 2 and told in step 3.
//
// WHAT IS NOT IN IT. The camera, sounds, animation and everything else of the picture; what the
// module keeps for itself, which the game adds to its own file; and bodies and characters that the
// solver moves: a world that has any is not saved, rather than saved without how fast they fly.

#include <cy/abi/game/play_request.h>
#include <cy/abi/game/play_state.h>
#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/game_backend/character_backend.h>
#include <cy/game_backend/state_archive.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>

#include <vector>

#include "play_fog.h"
#include "play_navigation.h"
#include "play_presence.h"
#include "play_spawn.h"

namespace cy::game_backend {

class PlayState final : public abi::game::PlayStateBackend {
public:
    /// What the state is of. All of it outlives this.
    struct Parts {
        gameplay::PlaySession* session = nullptr;
        const scene::serialization::World* authored = nullptr;
        /// The world as the module's own calls have it.
        const abi::World* binding = nullptr;
        CharacterAdapter* characters = nullptr;
        PlayPresence* presence = nullptr;
        PlayNavigation* navigation = nullptr;
        PlayFog* fog = nullptr;
        PlaySpawn* spawn = nullptr;
        /// Asked to start the world over when it cannot be put back after all.
        abi::game::PlayRequestBackend* requests = nullptr;
        /// The behaviours' exports, and giving one to the node at a row.
        void (*keep_scripts)(void* user, StateArchive& archive) noexcept = nullptr;
        Status (*wake)(void* user, u32 row) noexcept = nullptr;
        void* user = nullptr;
    };

    PlayState(Allocator& allocator, const Parts& parts) noexcept
        : parts_(parts), taken_(allocator), pending_(allocator) {}

    [[nodiscard]] CyResult save(Span<u8> out, u64& size) noexcept override;
    [[nodiscard]] CyResult restore(Span<const u8> bytes) noexcept override;
    /// At the end of each step, after everything in it.
    [[nodiscard]] Status step_over() noexcept;

private:
    /// Why this world cannot be saved now, or null.
    [[nodiscard]] const char* unsaveable() const noexcept;
    [[nodiscard]] Status take_down() noexcept;
    /// Which world a state is of: the authored one, as text.
    [[nodiscard]] u64 fingerprint() const noexcept;
    [[nodiscard]] static CyResult check(Span<const u8> bytes, u64 world) noexcept;
    static void keep_log(StateArchive& archive, std::vector<PlayLog::Entry>& entries,
                         u32& ready) noexcept;
    void keep_nodes(StateArchive& archive) noexcept;
    void keep_node(StateArchive& archive, u32 row) const noexcept;
    void keep_services(StateArchive& archive) noexcept;
    /// Do entries `from` to `to` of the log that is being gone on from.
    [[nodiscard]] bool repeat(usize from, usize to) noexcept;
    /// What was read at the end of step 2.
    [[nodiscard]] bool put_back() noexcept;

    Parts parts_;
    /// What was last taken down, until it is copied out.
    Array<u8> taken_;
    /// What is being gone on from, and in how many steps.
    Array<u8> pending_;
    std::vector<PlayLog::Entry> entries_;
    usize ready_ = 0;
    u32 steps_left_ = 0;
};

}  // namespace cy::game_backend
