// SPDX-License-Identifier: MIT
#pragma once
// The fog of war over a playing world's terrain: ABI 1.10's grid, as large as the ground, and what
// each fixed step sees of it. It is simulation, and so in the state that two runs are compared by.
// What the player's side does not see is left out of the picture, which is not.

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/game_backend/fog_backend.h>
#include <cy/game_backend/play_picture.h>
#include <cy/game_backend/state_archive.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/terrain/region.h>

#include <vector>

namespace cy::game_backend {

class PlayFog {
public:
    PlayFog(Allocator& allocator, gameplay::PlaySession& session) noexcept
        : session_(&session), adapter_(allocator) {}

    /// A grid over `ground`, which stands at `origin`, bound on `host`. A world without a terrain
    /// has no fog, and a behaviour that gives somebody sight is told so.
    [[nodiscard]] Status start(abi::Host& host, const terrain::RegionSnapshot& ground,
                               Vec3 origin) noexcept;
    /// After everybody has moved in the step.
    [[nodiscard]] Status update(u64 tick) noexcept;
    /// Whether anybody was given sight.
    [[nodiscard]] bool in_use() const noexcept { return adapter_.vision_count() > 0; }
    /// What everybody has seen, written to `archive` or read from it, between two steps.
    void keep(StateArchive& archive) noexcept { adapter_.keep(archive); }
    [[nodiscard]] u64 digest() const noexcept { return adapter_.fog().digest(); }

    /// Whom the shown team does not see, with all below them, and the fog itself.
    void gather(const scene::serialization::World& authored, PlayPicture& out);
    /// The team whose sight the picture is, or `kNoTeam` while it is of everything.
    [[nodiscard]] gameplay::TeamId shown() const noexcept {
        return in_use() ? adapter_.shown() : gameplay::kNoTeam;
    }
    /// The teams that see `place` now, a bit each.
    [[nodiscard]] u32 seen_by(Vec3 place) const noexcept;
    /// Whether the shown team sees nobody who is at `place`.
    [[nodiscard]] bool covers(Vec3 place) const noexcept;
    /// Whether it does not see `entity`.
    [[nodiscard]] bool hides(CyEntity entity) const noexcept { return adapter_.hides(entity); }

private:
    static bool place(CyEntity entity, i64& x_raw, i64& z_raw, void* user) noexcept;

    gameplay::PlaySession* session_;
    FogAdapter adapter_;
    /// By row, for the frame being gathered.
    std::vector<u8> rows_;
};

}  // namespace cy::game_backend
