// SPDX-License-Identifier: MIT
#pragma once
// What `AuthoredFrame` is lit by, without what keeps it (authored_gi_world.h).

#include <cy/core/base/types.h>
#include <cy/core/math/shapes.h>
#include <cy/rendering/gi/system.h>

namespace cy::sample::editor_window {

/// The GI the frame is lit by on the device (`AuthoredFrame::set_global_illumination`): the
/// system that `AuthoredGiWorld` keeps, where its clock stands, and the height its
/// distance-field view slices at.
struct AuthoredGi {
    rendering::gi::IlluminationSystem* system = nullptr;
    /// Bumped when the system is rebuilt: the device half is made again over the new one.
    u64 generation = 0;
    /// Moves when what the GI holds has come or gone (`IlluminationWorld::roster`).
    u64 roster = 0;
    /// The system's frame, which its caches' ages are counted in.
    u64 frame = 0;
    f32 field_slice_height = 0.0F;
    /// The box of everything the GI holds, which the fog's grid of its light is laid over.
    Aabb bounds{};
    /// Whether the Lit view takes the GI (`lights_frame`). False resolves it only for a GI view,
    /// and the pixels the view leaves clear are the frame as it was.
    bool composite = true;
};

}  // namespace cy::sample::editor_window
