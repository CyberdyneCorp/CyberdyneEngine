// SPDX-License-Identifier: MIT
#include <cy/ui/platform/window_interface.h>

#include <cmath>

namespace cy::ui {

bool follow_window_scale(const WindowEvent& event, WindowId window,
                         ScaleSettings& settings) noexcept {
    if (event.type != WindowEventType::DpiChanged || event.window != window ||
        event.dpi_scale == settings.dpi_scale) {
        return false;
    }
    settings.dpi_scale = event.dpi_scale;
    return true;
}

Status SystemClipboard::keep(std::string_view text) const noexcept {
    text_.clear();
    return text_.append(Span<const char>(text.data(), text.size()));
}

Status SystemClipboard::set_text(std::string_view text) noexcept {
    if (display_->has_feature(Feature::Clipboard) && display_->set_clipboard_text(text)) {
        return ok();
    }
    return keep(text);
}

std::string_view SystemClipboard::text() const noexcept {
    if (display_->has_feature(Feature::Clipboard)) {
        const Expected<usize, Error> length = display_->clipboard_text(nullptr, 0);
        // One more for the terminator the display server writes, which is then dropped.
        if (length && text_.resize(*length + 1U) &&
            display_->clipboard_text(text_.data(), text_.size())) {
            return {text_.data(), *length};
        }
    }
    return {text_.data(), text_.size()};
}

Status place_text_input(DisplayServer& display, WindowId window, const Toolkit& toolkit, f32 scale,
                        Vec2 offset) noexcept {
    Rect caret;
    if (!display.has_feature(Feature::ImePositioning) || !toolkit.text_input_rect(caret)) {
        return ok();
    }
    const auto to_window = [scale](f32 value, f32 from) {
        return static_cast<i32>(std::lround((value * scale) + from));
    };
    TextInputArea area;
    area.x = to_window(caret.x, offset.x);
    area.y = to_window(caret.y, offset.y);
    area.width = to_window(caret.width, 0.0F);
    area.height = to_window(caret.height, 0.0F);
    return display.set_text_input_area(window, area);
}

}  // namespace cy::ui
