// SPDX-License-Identifier: MIT
#pragma once
// What a frame seen through a behaviour's camera calls that camera: `AuthoredFrame::look_through`.

#include <cy/core/base/types.h>
#include <cy/servers/camera/camera.h>

namespace cy::sample::editor_window {

/// The name of the camera a behaviour drives. Its cut count is left out on purpose: a behaviour
/// that follows a character sets its target afresh every frame without a blend, and each one counts
/// as a cut. `FrameHistory` sees a real one by how far the camera went.
[[nodiscard]] inline u64 driven_camera(const camera::EvaluatedCamera& driven) noexcept {
    return driven.history_id;
}

}  // namespace cy::sample::editor_window
