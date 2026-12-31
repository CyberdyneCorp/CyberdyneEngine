// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_FILM_H
#define CY_SAMPLE_AUTHORED_WORLD_FILM_H

// A world drawn without a window: the device it is drawn on, what its frames took, and a game that
// is drawn as it plays.

#include <cy/backends/rhi/device.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "world_game.h"

namespace sample::authored {

/// A Vulkan device with no window. `made()` says why there is none.
class OffscreenDevice {
public:
    OffscreenDevice(cy::Allocator& allocator, const char* application, bool validation) noexcept;
    ~OffscreenDevice();
    OffscreenDevice(const OffscreenDevice&) = delete;
    OffscreenDevice& operator=(const OffscreenDevice&) = delete;

    [[nodiscard]] const cy::Status& made() const noexcept { return made_; }
    [[nodiscard]] cy::rhi::Device& operator*() const noexcept { return *device_; }
    [[nodiscard]] cy::u64 validation_errors() const noexcept;

private:
    cy::Allocator* allocator_;
    cy::rhi::Device* device_ = nullptr;
    cy::Status made_;
};

/// How long frames took: the whole of each and its device's part, and where the GI's went.
class FrameCost {
public:
    void add(const WorldView& view, cy::f64 milliseconds);
    /// The median and the 99th percentile of each. Nothing if no frame was added.
    void print();

private:
    struct Series {
        const char* name;
        std::vector<cy::f64> values;
    };
    static void say(Series& of);

    std::vector<Series> frame_;
    std::vector<Series> gi_;
};

/// What becomes of the pictures of a game nobody sees.
struct Film {
    /// Every so many frames one is written here, as `frame_00120.png`. Neither writes none.
    std::string directory;
    cy::u32 every = 0;
    /// The frames from this one on are timed.
    cy::u64 timed_from = ~cy::u64{0};
};

/// Drawn after every frame of its play, by the game's own camera and as its player would see it.
class FilmedGame final : public WorldGame {
public:
    template <typename... Arguments>
    explicit FilmedGame(Film film, WorldView& view, Arguments&&... arguments) noexcept
        : WorldGame(std::forward<Arguments>(arguments)...), film_(std::move(film)), seen_(&view) {}

    [[nodiscard]] cy::Status frame(const cy::play::FrameClock& clock) noexcept override;
    [[nodiscard]] FrameCost& cost() noexcept { return cost_; }

private:
    Film film_;
    WorldView* seen_;
    FrameCost cost_;
    cy::u64 frames_ = 0;
};

/// Writes `pixels` as frame `frame` of `directory`.
[[nodiscard]] cy::Status keep_frame(const std::string& directory, cy::u64 frame,
                                    cy::Span<const cy::u32> pixels, cy::u32 width,
                                    cy::u32 height) noexcept;

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_FILM_H
