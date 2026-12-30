// SPDX-License-Identifier: MIT
#pragma once
// The exposure of an authored world: how bright a scene the picture is set for.
//
// One component, `Exposure`, read from the world every frame. A world has one: the first shown is
// it.
//
//   enabled            (bool)
//   mode               (text) manual, or automatic: metered from the picture
//   ev100              (float) the exposure value, at ISO 100. 15 is a sunny noon, 4 a street at
//   night.
//                      Automatic exposure draws its very first frame with it
//   compensation_stops (float) automatic: how much brighter than metered. Below zero is darker
//   min_ev100, max_ev100                         (float) automatic: the range it keeps to
//   brightening_per_second, darkening_per_second (float) automatic: how fast it follows a scene
//   that
//                      became brighter, or darker
//   sky_stops          (float) how much darker than a clear noon's the sky's own light is, 0 or
//   below:
//                      the ambient light, the sky that is drawn, and what reflects it. A world's
//                      lights do not change it
//
// A world without one, or with one that is off, draws the frame it always drew, byte for byte.

#include "authored_grade.h"

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/grading/grading_renderer.h>
#include <cy/rendering/post/exposure.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>

namespace cy::sample::editor_window {

/// The stops of a frame that no world asked an exposure of: EV100 15.74, a daylit scene.
inline constexpr f32 kDaylightStops = -16.0F;

struct AuthoredExposureSettings {
    /// Whether the world has an exposure of its own.
    bool authored = false;
    bool automatic = false;
    f32 ev100 = 15.74F;
    rendering::AutoExposureSettings metering;
    f32 sky_stops = 0.0F;

    /// What the sky's light is multiplied by. Exactly one without an exposure.
    [[nodiscard]] f32 sky_scale() const noexcept;
    /// The stops a manual exposure multiplies the picture by, and an automatic one starts from.
    [[nodiscard]] f32 stops() const noexcept;
    /// What a light of the editor's own is multiplied by to look the same at this exposure.
    [[nodiscard]] f32 studio_scale() const noexcept;
};

[[nodiscard]] AuthoredExposureSettings read_exposure(const scene::serialization::World& world);

/// Where a frame is seen from, and when.
struct ExposureMoment {
    u64 camera = 0;
    Vec3 eye;
    f32 seconds = 0.0F;
};

/// How long automatic exposure adapts for in each frame.
///
/// IT IS THE FRAMES' OWN CLOCK, so a picture depends on the moments it was drawn at and never on
/// how long a machine took. The first frame, and one that shows another place, is metered and
/// followed whole, since nobody saw what came before it. A clock that stands still adapts nothing.
class ExposureClock {
public:
    /// Far beyond what the slowest speed needs to arrive.
    static constexpr f32 kWhole = 1.0e6F;

    [[nodiscard]] f32 step(const ExposureMoment& now) noexcept;
    void restart() noexcept { started_ = false; }

private:
    ExposureMoment last_;
    bool started_ = false;
};

class AuthoredExposure {
public:
    AuthoredExposure(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device) {}
    ~AuthoredExposure();
    AuthoredExposure(const AuthoredExposure&) = delete;
    AuthoredExposure& operator=(const AuthoredExposure&) = delete;

    void read(const scene::serialization::World& world) { settings_ = read_exposure(world); }
    /// Make what an automatic exposure needs of the device. Outside a frame.
    [[nodiscard]] Status prepare(rhi::Format output) noexcept;
    /// Give the picture the world's colours too, which one resolve does with the exposure. After
    /// `prepare`, outside a frame.
    [[nodiscard]] Status grade(const effects::AuthoredGrade& grade, rhi::Format output) noexcept;
    [[nodiscard]] const AuthoredExposureSettings& settings() const noexcept { return settings_; }

    /// The stops the next frame is drawn at: the setting's, or what the last frame metered. That
    /// frame has completed, as each of `AuthoredFrame`'s has. Before `attach`.
    [[nodiscard]] f32 stops_in_force() const noexcept;

    /// Give an automatic or a graded frame its resolve. `metered` is false for a frame that shows
    /// something other than the scene's light, which is resolved at the exposure's `ev100`.
    void attach(rendering::RenderGraph& graph, bool metered,
                rendering::FramePassCallback& resolve) noexcept;
    /// Meter the assembled frame for the next one, where `attach` gave it its resolve. That one
    /// dithers over `dither_steps` of the output, as the frame's own does where it is asked.
    [[nodiscard]] Status meter(rendering::RenderGraph& graph,
                               const rendering::FrameResources& resources, u32 width, u32 height,
                               const ExposureMoment& moment, f32 dither_steps) noexcept;

private:
    [[nodiscard]] Status make_renderer(rhi::Format output) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    /// The world's grade, where it has one.
    const effects::AuthoredGrade* grade_ = nullptr;
    /// The table the renderer holds.
    u32 table_revision_ = 0;
    AuthoredExposureSettings settings_;
    std::unique_ptr<rendering::grading::GradingRenderer> renderer_;
    ExposureClock clock_;
    /// Whether the frame before this one was metered too, so that there is something to go on from.
    bool metering_ = false;
    /// Whether this frame's resolve is the metered one.
    bool attached_ = false;
};

}  // namespace cy::sample::editor_window
