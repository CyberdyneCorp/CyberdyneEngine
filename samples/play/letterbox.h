// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_LETTERBOX_H
#define CY_SAMPLE_PLAY_LETTERBOX_H
// letterbox.h — where a picture is in a window of another shape.

#include <cy/backends/rhi/types.h>
#include <cy/core/base/types.h>

#include <algorithm>
#include <cmath>

namespace cy::play {

/// The picture's rectangle in a target of `target_width` x `target_height`: as large as fits, its
/// aspect kept, centred. What the presenter draws it in, and where a pointer on the window is on
/// it.
[[nodiscard]] inline rhi::Rect2D letterbox(u32 picture_width, u32 picture_height, u32 target_width,
                                           u32 target_height) noexcept {
    const f64 scale = std::min(static_cast<f64>(target_width) / static_cast<f64>(picture_width),
                               static_cast<f64>(target_height) / static_cast<f64>(picture_height));
    const auto width = static_cast<u32>(std::lround(static_cast<f64>(picture_width) * scale));
    const auto height = static_cast<u32>(std::lround(static_cast<f64>(picture_height) * scale));
    rhi::Rect2D rect;
    rect.width = std::min(width, target_width);
    rect.height = std::min(height, target_height);
    rect.x = static_cast<i32>((target_width - rect.width) / 2U);
    rect.y = static_cast<i32>((target_height - rect.height) / 2U);
    return rect;
}

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_LETTERBOX_H
