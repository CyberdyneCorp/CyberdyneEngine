// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_VIEW_H
#define CY_SAMPLE_AUTHORED_WORLD_VIEW_H
// The packaged world drawn by the editor viewport's own frame, and the camera that goes through it.

#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>

#include <memory>
#include <string>

#include "authored_frame.h"
#include "authored_gi_world.h"
#include "played_picture.h"
#include "selection_overlay.h"
#include "world_package.h"
#include "world_presence.h"

namespace sample::authored {

/// Where the world is looked at from. Angles are in radians; a pitch above zero looks up.
struct Eye {
    cy::Vec3 position{0.0F, 0.0F, 0.0F};
    cy::f32 yaw = 0.0F;
    cy::f32 pitch = 0.0F;
    cy::f32 fov_y = 0.9F;
    /// Which camera this is. Another one is a cut.
    cy::u64 camera = 0;

    [[nodiscard]] cy::Vec3 forward() const noexcept;
    void look_along(cy::Vec3 direction) noexcept;
};

/// Light the next picture of `frame` by `gi`, seen from `eye`, or by nothing where `gi` is null or
/// the device cannot. `studio_light` is as `frame` is to be drawn with.
[[nodiscard]] cy::Status light_by(cy::sample::editor_window::AuthoredFrame& frame,
                                  cy::sample::editor_window::AuthoredGiWorld* gi, cy::Vec3 eye,
                                  bool studio_light) noexcept;

class WorldView {
public:
    WorldView(cy::Allocator& allocator, cy::rhi::Device& device) noexcept
        : allocator_(&allocator),
          selection_(allocator),
          played_(allocator),
          frame_(allocator, device) {}

    /// `world` is read for as long as the view is. `directory` holds the files beside its package.
    [[nodiscard]] cy::Status start(const AuthoredWorld& world, const std::string& directory,
                                   cy::u32 width, cy::u32 height) noexcept;
    /// What the player set of the scale and the sharpness, in place of the world's.
    void prefer_upscaling(const cy::sample::effects::UpscaleChoice& choice) noexcept {
        frame_.prefer_upscaling(choice);
    }
    /// `presence` is what the world's play shows beyond its nodes.
    [[nodiscard]] cy::Status draw(const Eye& eye, cy::f32 seconds,
                                  WorldPresence& presence) noexcept;

    /// Whether `frame().pixels()` holds each picture drawn, as it does by default.
    void keep_pixels(bool kept) noexcept { frame_.keep_pixels(kept); }
    /// See `AuthoredFrame::time_frames`.
    void time_frames(bool timed) noexcept { frame_.time_frames(timed); }

    /// What the last `draw` took to give the GI what it draws, and to bring the GI up to date.
    [[nodiscard]] cy::f64 gi_follow_ms() const noexcept { return gi_follow_ms_; }
    [[nodiscard]] cy::f64 gi_update_ms() const noexcept { return gi_update_ms_; }

    /// The next `draw` shows what `game` does beyond the world's nodes.
    void show(cy::game_backend::AuthoredPlay& game) { played_.show(game, frame_, true); }
    /// What the next `draw` outlines, by node.
    [[nodiscard]] cy::rendering::selection::HighlightSet& marks() noexcept {
        return selection_.marks();
    }

    /// The world's first camera, or above the terrain's near edge when it has none.
    [[nodiscard]] Eye first_eye() const noexcept;
    /// Whether the world has Global Illumination and this device draws it.
    [[nodiscard]] bool lit_by_gi() const noexcept { return gi_ != nullptr; }
    [[nodiscard]] const cy::sample::editor_window::AuthoredFrame& frame() const noexcept {
        return frame_;
    }

private:
    /// Says which lights cast no shadow, each once.
    void name_unshadowed_spots() noexcept;

    cy::Allocator* allocator_;
    cy::sample::editor_window::SelectionOverlay selection_;
    cy::sample::editor_window::PlayedPicture played_;
    /// Null in a world without the "Global Illumination" node, which pays nothing for it. Before
    /// the frame, which reads it to its end.
    std::unique_ptr<cy::sample::editor_window::AuthoredGiWorld> gi_;
    cy::sample::editor_window::AuthoredFrame frame_;
    const AuthoredWorld* world_ = nullptr;
    std::string project_;
    cy::usize unshadowed_spots_named_ = 0;
    cy::f64 gi_follow_ms_ = 0.0;
    cy::f64 gi_update_ms_ = 0.0;
    /// The editor's light, for a world that has none of its own.
    bool studio_light_ = false;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_VIEW_H
