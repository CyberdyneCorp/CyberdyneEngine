// SPDX-License-Identifier: MIT
#pragma once
// What a playing world shows that its nodes do not say: whom the player's side does not see, what
// flies, the marks it has left, and the fog over the ground. `AuthoredPlay::gather_picture` writes
// it for the host that draws the world.

#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/gameplay/fog/fog_of_war.h>
#include <cy/rendering/lighting/decals.h>

#include <vector>

namespace cy::game_backend {

struct PlayPicture {
    /// A model of the world's drawn once more, for this frame.
    struct Flown {
        /// The same thing's in every frame, and nothing else's.
        u64 key = 0;
        /// The node whose model it is, by identity. It need not be shown itself.
        u64 node = 0;
        Mat4 placed;
    };
    /// A decal that the game placed.
    struct Mark {
        /// The `Decal` object whose look it has, by identity. It need not be shown itself.
        u64 node = 0;
        rendering::DecalInstance placed;
    };

    /// Nodes that are not to be drawn, by identity, in ascending order.
    std::vector<u64> hidden;
    std::vector<Flown> flown;
    std::vector<Mark> marks;
    /// The fog that `team` sees the ground under, or null. Until the play's next step.
    const gameplay::fog::FogOfWar* fog = nullptr;
    gameplay::TeamId team = gameplay::kNoTeam;
};

}  // namespace cy::game_backend
