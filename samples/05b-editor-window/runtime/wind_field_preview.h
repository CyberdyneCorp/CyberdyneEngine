// SPDX-License-Identifier: MIT
#pragma once

#include <cy/core/base/assert.h>
#include <cy/core/base/expected.h>
#include <cy/environment/gpu.h>
#include <cy/weather/system.h>

#include <optional>

namespace cy::sample::editor_window {

/// Weather-owned wind for a scene preview. The editor has no authored weather component yet, so
/// this provider runs one deterministic clear-weather tick around the viewed scene and exposes the
/// same field image that a world renderer consumes. It never invents wind values in the material.
class WindFieldPreview {
public:
    /// What blows where the world does not say.
    static constexpr Vec2 kPreviewWind{10.0F, 0.0F};

    explicit WindFieldPreview(Allocator& allocator) noexcept;

    WindFieldPreview(const WindFieldPreview&) = delete;
    WindFieldPreview& operator=(const WindFieldPreview&) = delete;

    /// `wind` is the climate's prevailing one, metres a second.
    [[nodiscard]] Status initialize(const cy::world::WorldVec3d& centre,
                                    Vec2 wind = kPreviewWind) noexcept;
    [[nodiscard]] bool ready() const noexcept { return image_.has_value(); }
    [[nodiscard]] bool covers(const cy::world::WorldVec3d& camera) const noexcept;
    [[nodiscard]] Vec2 prevailing() const noexcept { return prevailing_; }
    /// The published image. Callers check `ready()` first; asking before then is a caller defect.
    [[nodiscard]] const environment::FieldGpuImage& image() const noexcept {
        CY_ASSERT_MSG(image_.has_value(), "WindFieldPreview::image() before initialize()");
        return *image_;
    }
    [[nodiscard]] const environment::FieldStore& store() const noexcept { return store_; }
    [[nodiscard]] environment::FieldId field() const noexcept { return wind_; }

private:
    cy::world::PartitionConfig partition_;
    environment::FieldRegistry registry_;
    environment::FieldStore store_;
    weather::ClimateMap climate_;
    weather::WeatherSystem weather_;
    environment::FieldId wind_;
    cy::world::WorldVec3d centre_;
    Vec2 prevailing_ = kPreviewWind;
    std::optional<environment::FieldGpuImage> image_;
};

}  // namespace cy::sample::editor_window
