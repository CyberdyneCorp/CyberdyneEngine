// SPDX-License-Identifier: MIT
// See authored_exposure.h.

#include "authored_exposure.h"

#include <cy/core/math/scalar.h>
#include <cy/scene/serialization/component_reader.h>

#include <cmath>
#include <new>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace ser = cy::scene::serialization;
using ser::ComponentReader;

constexpr std::string_view kType = "Exposure";
/// From starlight to a light nothing on Earth has.
constexpr f32 kDarkest = -10.0F;
constexpr f32 kBrightest = 24.0F;
/// A sky darker than this adds nothing at any exposure.
constexpr f32 kDarkestSky = -40.0F;
constexpr f32 kSlowest = 0.01F;
constexpr f32 kFastest = 100.0F;
/// A camera that went further than this in a frame shows another place, as `FrameHistory` has it.
constexpr f32 kFarthestStep = 4.0F;

/// The number a component gives, held to a range, or `fallback` where it gives none that is one.
[[nodiscard]] f32 number(const ComponentReader& from, std::string_view name, f32 fallback, f32 low,
                         f32 high) noexcept {
    const f32 value = from.real(name, fallback);
    return std::isfinite(value) ? math::clamp(value, low, high) : fallback;
}

[[nodiscard]] rendering::AutoExposureSettings read_metering(const ComponentReader& from) {
    rendering::AutoExposureSettings out;
    out.min_ev = number(from, "min_ev100", 0.0F, kDarkest, kBrightest);
    // A range without width meters nothing.
    out.max_ev =
        math::max(number(from, "max_ev100", 16.0F, kDarkest, kBrightest), out.min_ev + 0.1F);
    out.speed_brightening = number(from, "brightening_per_second", 3.0F, kSlowest, kFastest);
    out.speed_darkening = number(from, "darkening_per_second", 1.0F, kSlowest, kFastest);
    // A brighter picture is a lower exposure value.
    const f32 added = -number(from, "compensation_stops", 0.0F, -10.0F, 10.0F);
    for (f32& point : out.compensation.compensation) {
        point = added;
    }
    return out;
}

}  // namespace

f32 AuthoredExposureSettings::sky_scale() const noexcept {
    return authored ? std::exp2(sky_stops) : 1.0F;
}

f32 AuthoredExposureSettings::stops() const noexcept {
    return authored ? rendering::exposure_stops_for_ev100(ev100) : kDaylightStops;
}

f32 AuthoredExposureSettings::studio_scale() const noexcept {
    return authored && !automatic ? std::exp2(kDaylightStops - stops()) : 1.0F;
}

AuthoredExposureSettings read_exposure(const ser::World& world) {
    AuthoredExposureSettings out;
    for (const ser::WorldNode& node : world.nodes()) {
        const ComponentReader from(world, node, kType);
        if (!node.shown() || !from.present()) {
            continue;
        }
        out.authored = from.flag("enabled", true);
        out.automatic = from.text("mode") == "automatic";
        out.ev100 = number(from, "ev100", out.ev100, kDarkest, kBrightest);
        out.metering = read_metering(from);
        out.sky_stops = number(from, "sky_stops", 0.0F, kDarkestSky, 0.0F);
        break;
    }
    return out;
}

f32 ExposureClock::step(const ExposureMoment& now) noexcept {
    const bool elsewhere =
        !started_ || now.camera != last_.camera || length(now.eye - last_.eye) > kFarthestStep;
    const f32 passed = now.seconds - last_.seconds;
    last_ = now;
    started_ = true;
    return elsewhere ? kWhole : math::max(passed, 0.0F);
}

AuthoredExposure::~AuthoredExposure() = default;

Status AuthoredExposure::prepare(rhi::Format output) noexcept {
    if (!settings_.authored || !settings_.automatic) {
        metering_ = false;
        return ok();
    }
    return make_renderer(output);
}

Status AuthoredExposure::make_renderer(rhi::Format output) noexcept {
    if (renderer_ == nullptr) {
        auto made = std::unique_ptr<rendering::grading::GradingRenderer>(
            new (std::nothrow) rendering::grading::GradingRenderer());
        if (made == nullptr) {
            return fail(ErrorCode::OutOfMemory, "cannot allocate the exposure's resolve");
        }
        rendering::grading::GradingRendererDescription description;
        description.output_format = output;
        // Bloom's threshold is told in the picture's own stops.
        description.readback = true;
        if (Status ready = made->initialize(*device_, *allocator_, description); !ready) {
            return ready;
        }
        renderer_ = std::move(made);
    }
    return ok();
}

Status AuthoredExposure::grade(const effects::AuthoredGrade& grade, rhi::Format output) noexcept {
    grade_ = grade.wanted() ? &grade : nullptr;
    if (grade_ != nullptr) {
        if (Status made = make_renderer(output); !made) {
            return made;
        }
    }
    if (renderer_ == nullptr) {
        return ok();
    }
    if (grade_ == nullptr || !grade.graded()) {
        renderer_->clear_lut();
        table_revision_ = 0;
        return ok();
    }
    if (table_revision_ == grade.revision()) {
        return ok();
    }
    table_revision_ = grade.revision();
    bool applied = false;
    return renderer_->set_lut(grade.table(), rendering::kDisplayLutSize, applied);
}

f32 AuthoredExposure::stops_in_force() const noexcept {
    rendering::grading::ExposureReadback metered;
    const bool automatic = metering_ && renderer_ != nullptr;
    return automatic && renderer_->read_exposure(metered)
               ? rendering::exposure_stops_for_ev100(metered.current_ev100)
               : settings_.stops();
}

void AuthoredExposure::attach(rendering::RenderGraph& graph, bool metered,
                              rendering::FramePassCallback& resolve) noexcept {
    const bool automatic = settings_.authored && settings_.automatic;
    attached_ = metered && renderer_ != nullptr && (automatic || grade_ != nullptr);
    if (!attached_) {
        metering_ = false;
        return;
    }
    if (!automatic) {
        renderer_->set_manual_stops(settings_.stops());
        metering_ = false;
    } else if (metering_) {
        renderer_->adjust_automatic(settings_.metering);
    } else {
        renderer_->set_automatic(settings_.metering, settings_.ev100);
        clock_.restart();
        metering_ = true;
    }
    (void)renderer_->import_state(graph);
    resolve = renderer_->post_process();
}

Status AuthoredExposure::meter(rendering::RenderGraph& graph,
                               const rendering::FrameResources& resources, u32 width, u32 height,
                               const ExposureMoment& moment, f32 dither_steps) noexcept {
    if (!attached_) {
        return ok();
    }
    renderer_->set_delta_seconds(clock_.step(moment));
    renderer_->set_dither(dither_steps);
    renderer_->set_film(grade_ != nullptr ? grade_->film_at(moment.seconds)
                                          : rendering::grading::FilmSettings{});
    return renderer_->declare_metering(graph, resources, width, height);
}

}  // namespace cy::sample::editor_window
