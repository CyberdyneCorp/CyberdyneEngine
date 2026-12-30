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
// and of those the oldest.
//
// PRESENTATION. Nothing simulated reads them, they are in no saved state, and a world that starts
// over or goes on from a saved game has none.

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/game_backend/decals_backend.h>
#include <cy/game_backend/play_picture.h>
#include <cy/scene/serialization/worldfile.h>

namespace cy::game_backend {

inline constexpr u32 kMostPlacedDecals = 256;

class PlayDecals {
public:
    explicit PlayDecals(Allocator& allocator) noexcept
        : budget_(allocator), adapter_(allocator, budget_) {}

    [[nodiscard]] Status start(abi::Host& host,
                               const scene::serialization::World& authored) noexcept;
    /// Before the frame's behaviours: the step it follows, which is what a mark's age counts in.
    void begin_frame(u64 tick) noexcept;
    void gather(const scene::serialization::World& authored, PlayPicture& out) const;

private:
    rendering::DecalBudget budget_;
    DecalsAdapter adapter_;
};

}  // namespace cy::game_backend
