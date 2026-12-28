// SPDX-License-Identifier: MIT
#pragma once
// Work the device does for a table or a structure BETWEEN two of the host's frames: a texture's
// texels copied in, an acceleration structure built.
//
// IT IS NOT A FRAME, and that is the whole of this header. `begin_frame` advances the frame ring:
// it takes the next slot, resets that slot's command and descriptor pools and frees what was
// retired `frames_in_flight` frames ago. A module that wrapped its copy in a `begin_frame` and an
// `end_frame` of its own moved all of that behind the host's back — with two frames in flight the
// host's next frame ran in the slot its previous one had used, and two frames' retirements were
// freed at once. `UiRenderer::upload_atlas` did so every sixth frame of a battle and the device was
// lost (`openspec/changes/fix-ui-atlas-upload-frame`).
//
// The submission needs no frame. Its command buffers come from the slot the last frame used, whose
// pool the ring resets only after waiting for everything submitted from it, this included.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/graph/graph.h>

namespace cy::rendering {

/// Execute `graph` and wait for the device, leaving the frame ring and the retirement queue where
/// they were. Call it between frames: a graph executed inside one shares the device's transients
/// with the frame's own. What `graph` only staged from may be destroyed as soon as this returns;
/// the device frees it, as it frees everything, when the host's frames have come round.
[[nodiscard]] Status execute_between_frames(RenderGraph& graph, Allocator& allocator,
                                            rhi::Device& device) noexcept;

}  // namespace cy::rendering
