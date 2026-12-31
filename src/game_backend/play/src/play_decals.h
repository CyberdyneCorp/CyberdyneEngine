// SPDX-License-Identifier: MIT
#pragma once
// The marks a playing game leaves on the world: scorches, blood, tyre tracks. ABI 1.15's `decal_*`,
// over the world's own `Decal` objects.
//
// EVERY NAMED `Decal` OF THE WORLD IS A LOOK A GAME MAY PLACE, by its name: `decal_find_material`
// finds it. One that its author switched off is only that, a pattern. Where two have a name, the
// first in the file is meant.
//
// SO MANY AT A TIME. Past `kMostPlacedDecals` one goes for each that comes: the least important,
// and of those the oldest. As many again are kept that the shown side has not seen, and one of the
// two kinds never takes the place of the other: a mark that goes from a picture would say that
// somebody made one out of sight.
//
// PRESENTATION. Nothing simulated reads them, they are in no saved state, and a world that starts
// over or goes on from a saved game has none.

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/game_backend/decals_backend.h>
#include <cy/game_backend/play_picture.h>
#include <cy/scene/serialization/worldfile.h>

#include <vector>

#include "play_fog.h"

namespace cy::game_backend {

inline constexpr u32 kMostPlacedDecals = 256;

class PlayDecals {
public:
    /// `fog` outlives this.
    PlayDecals(Allocator& allocator, const PlayFog& fog) noexcept
        : fog_(&fog), budget_(allocator), adapter_(allocator, budget_) {}

    [[nodiscard]] Status start(abi::Host& host,
                               const scene::serialization::World& authored) noexcept;
    /// Before the frame's behaviours: the step it follows, which is what a mark's age counts in.
    void begin_frame(u64 tick) noexcept;
    /// After the fog of a step, and after a frame's behaviours: who sees each mark now. One made
    /// where a team does not see is there for it once it does, and stays, as the ground it is on
    /// does. Every team's, whichever is shown, so that a picture may go over from one to another.
    void update() noexcept;
    /// The marks that the shown team has seen.
    void gather(const scene::serialization::World& authored, PlayPicture& out) const;

private:
    /// Which teams have seen a mark, a bit each.
    struct Seen {
        u64 mark = 0;
        u32 teams = 0;
    };

    [[nodiscard]] u32 teams_of(usize index) const noexcept;
    static bool unseen(Vec3 place, const void* user) noexcept;

    const PlayFog* fog_;
    rendering::DecalBudget budget_;
    DecalsAdapter adapter_;
    /// In the budget's order, as of the last step, and room for the next one's.
    std::vector<Seen> seen_;
    std::vector<Seen> next_;
    /// Which come into the picture in a step, and which go from it: no teams.
    std::vector<Seen> turned_;
    f64 now_ = 0.0;
};

}  // namespace cy::game_backend
