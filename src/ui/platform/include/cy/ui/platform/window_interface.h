// SPDX-License-Identifier: MIT
#ifndef CY_UI_PLATFORM_WINDOW_INTERFACE_H
#define CY_UI_PLATFORM_WINDOW_INTERFACE_H
// What an interface takes from the window it is shown in: its scale, the desktop's clipboard, and
// where an input method is told the text is.

#include <cy/core/memory/array.h>
#include <cy/core/platform/display_server.h>
#include <cy/ui/layout.h>
#include <cy/ui/toolkit/text_edit.h>
#include <cy/ui/toolkit/toolkit.h>

namespace cy::ui {

/// Follow `window`'s scale: `settings.dpi_scale` becomes the one a `DpiChanged` event carries. True
/// when it changed, and the next `layout()` or `Toolkit::update()` is at the new one. For
/// `ScaleMode::FixedPixel`: the modes that fit a window to a reference follow its pixels already.
[[nodiscard]] bool follow_window_scale(const WindowEvent& event, WindowId window,
                                       ScaleSettings& settings) noexcept;

/// The desktop's clipboard for `Toolkit::set_clipboard`, so that text copied in a game pastes
/// outside it. In memory where the display server has none, or refuses.
class SystemClipboard final : public Clipboard {
public:
    SystemClipboard(Allocator& allocator, DisplayServer& display) noexcept
        : display_(&display), text_(allocator) {}

    [[nodiscard]] Status set_text(std::string_view text) noexcept override;
    [[nodiscard]] std::string_view text() const noexcept override;

private:
    [[nodiscard]] Status keep(std::string_view text) const noexcept;

    DisplayServer* display_;
    /// The last text read or written. `text()` answers a view, so it needs somewhere to be.
    mutable Array<char> text_;
};

/// Tell the window's input method where `toolkit`'s focused text field is. `scale` and `offset`
/// take the interface's reference units to the window's. Nothing when no field has the focus.
[[nodiscard]] Status place_text_input(DisplayServer& display, WindowId window,
                                      const Toolkit& toolkit, f32 scale, Vec2 offset) noexcept;

}  // namespace cy::ui

#endif  // CY_UI_PLATFORM_WINDOW_INTERFACE_H
