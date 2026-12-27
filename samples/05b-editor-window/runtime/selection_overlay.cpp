// SPDX-License-Identifier: MIT
#include "selection_overlay.h"

namespace cy::sample::editor_window {

Status SelectionOverlay::create(const OverlayTarget& target) noexcept {
    // Without it the game still plays, and shows no marks.
    if (!rendering::selection::OutlinePass::supported(*target.device)) {
        return ok();
    }
    rendering::selection::OutlinePassDescription description;
    description.width = target.width;
    description.height = target.height;
    const Status made = pass_.create(*target.device, *target.pipelines, description);
    ready_ = made.has_value();
    return made;
}

Status SelectionOverlay::declare(const rendering::pipeline::FrameRecorder& recorder,
                                 Span<const rendering::ResourceId> skinned,
                                 rendering::assembly::FrameSinks& sinks) noexcept {
    if (!ready_ || marks_.empty()) {
        return ok();  // no stage: the frame a world without a game has
    }
    if (Status reads = pass_.set_vertex_reads(skinned); !reads) {
        return reads;
    }
    if (Status set = pass_.set_highlights(&marks_, rendering::selection::OutlineSettings{}); !set) {
        return set;
    }
    sinks.selection_outlines = pass_.stage(recorder);
    return ok();
}

}  // namespace cy::sample::editor_window
