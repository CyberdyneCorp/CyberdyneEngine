// SPDX-License-Identifier: MIT
#pragma once
// The editor-window runtime's side of global illumination. Issue #35, the tooling half.
//
// ================================================================================================
// WHO DOES WHAT
// ================================================================================================
//
// The engine's `IlluminationPreview` (src/editor_backend) lights the world with CyberGI, draws its
// debug views and writes its report; `IlluminationService` answers `illumination.report`. This
// file is `AuthoredGiWorld` (authored_gi_world.h), which reads the `.cyworld` the editor has open,
// over that preview, and carries its results to the frame:
//
//   * the GI view the editor's viewport asked for (`GizmoIntent::debug_view`), drawn for the
//     frame's camera at a fraction of its resolution and composited by the forward frame
//     (`AuthoredFrame::set_gi_overlay`), so every one of `gi/debug_views.h`'s nineteen views is a
//     view mode of the editor's own viewport;
//   * the GI volumes' boxes over the frame, so a volume the transform gizmo moves and scales is
//     seen where it is.
//
// The GI is kept in step lazily: a document change marks it stale, and the next view or report
// brings it up to date — rebuilt when the geometry changed, applied in place otherwise.
//

#include <cy/core/base/expected.h>
#include <cy/core/math/shapes.h>
#include <cy/core/memory/array.h>
#include <cy/editor/illumination_preview.h>
#include <cy/editor/illumination_service.h>
#include <cy/game_backend/illumination_backend.h>
#include <cy/gameplay/play/session.h>
#include <cy/servers/render/model.h>
#include <cy/servers/render/types.h>

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "authored_gi_world.h"
#include "overlay.h"

namespace cy::sample::editor_window {

class AuthoredIllumination final : public AuthoredGiWorld, public editor::IlluminationRuntime {
public:
    AuthoredIllumination(Allocator& allocator, std::string project) noexcept;
    ~AuthoredIllumination() override;

    /// The view and eye frame `frame` was rendered with, for `illumination.report`'s pick.
    void record_frame(u64 frame, const render::View& view, Vec3 eye);

    editor::IlluminationPreview* preview() noexcept override;
    [[nodiscard]] Expected<Ray, Error> pick_ray(u32 viewport, u64 frame, f32 x,
                                                f32 y) noexcept override;

    /// The GI view `mode` names for a frame of `width` by `height` from `view` at `eye`, drawn at
    /// one `divisor`-th of the resolution and repeated up to the frame's: `width * height` texels,
    /// alpha zero where the view draws nothing. Refused for a mode that is not a GI view.
    [[nodiscard]] Status render_view(render::DebugViewMode mode, const render::View& view, Vec3 eye,
                                     u32 width, u32 height, u32 divisor, Array<u32>& out) noexcept;

    /// ABI 1.9 for Play: an adapter over the GI the viewport is lit by, every object of the world
    /// bound by its Play entity and every material by its authored name, so a project's Swift
    /// game names what the author placed. One that the picture leaves out is known too: what the
    /// player sees is not the game's to be told by an error. Null when the world has nothing for
    /// the GI to light.
    [[nodiscard]] std::unique_ptr<game_backend::IlluminationAdapter> bind_play(
        const gameplay::PlaySession& play) noexcept;
    /// THE GI WAS REBUILT UNDER A RUNNING GAME (an edit during Play changed geometry): `adapter`
    /// is bound again over the new system — every object by its Play entity, every material by
    /// name — and the volumes and emission rules the game placed are placed again
    /// (`IlluminationAdapter::rebind`, `restore`). The game's handles stay valid.
    [[nodiscard]] Status rebind_play(game_backend::IlluminationAdapter& adapter,
                                     const gameplay::PlaySession& play) noexcept;
    /// What there is has come, gone, or been hidden or seen (`AuthoredGi::roster`): `adapter` knows
    /// it by its entities again, and what the game said of an object that has come back is said to
    /// the GI again. After `follow` and before `advance`, so that no frame is lit without it.
    [[nodiscard]] Status name_play(game_backend::IlluminationAdapter& adapter,
                                   const gameplay::PlaySession& play) noexcept;

private:
    /// Takes ownership of `made`.
    AuthoredIllumination(Allocator& allocator, std::string project,
                         editor::IlluminationPreview* made) noexcept;

    struct Frame {
        u64 identity = 0;
        render::View view;
        Vec3 eye{0.0F, 0.0F, 0.0F};
    };
    std::deque<Frame> frames_;
    /// The base's GI, by what it is.
    editor::IlluminationPreview* preview_;
};

/// Draw every volume's box as its twelve edges over `canvas`, as `view` at `eye` sees them.
void draw_gi_volumes(const Canvas& canvas, const render::View& view, Vec3 eye,
                     Span<const GiVolumeBox> boxes) noexcept;

}  // namespace cy::sample::editor_window
