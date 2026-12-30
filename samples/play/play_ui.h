// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_PLAY_UI_H
#define CY_SAMPLE_PLAY_PLAY_UI_H
// play_ui.h — the interface a played game draws with: CyberUI's store, text and widget toolkit,
// and the ABI's `UiAdapter` over them, which the game host binds so the Swift game builds its HUD
// and its pause menu through ABI 1.6 and 1.12.
//
// THE PLAY HOST READS WIDGETS BY NAME, AND NOTHING ELSE. A click on a widget whose author id is
// `play-resume` resumes a paused game, and one on `play-quit` ends the run (CyberdyneKit's
// `PauseMenu` names its buttons so). A change to one of the settings widgets player_settings.h
// names — the look's sensitivity and inverted Y, the three volumes, full screen — is noted into the
// player's settings, which the host applies and saves; and at start the saved values are put back
// into those widgets as changes (`Toolkit::change_value`), so the game hears them exactly as it
// hears a player's. Every event still goes to its owner first — the game hears its own widgets —
// and the host only notes the names as they pass. That is the whole contract between a game's menu
// and the host that runs it: no component, no callback, no ABI entry, and a game with no menu loses
// nothing.
//
// One frame, from the game host's frame update, before the behaviours' `onUpdate`:
//
//   frame(seconds, viewport, pointer, deliver)   the toolkit's update (layout, animations), the
//                                                pointer routed, every event handed to `deliver`
//                                                (the runtime's `ui_event`) and the two names noted
//
// The presenter flattens the store and draws it over the presented picture (presenter.h).

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/game_backend/ui_backend.h>
#include <cy/game_backend/world_bar.h>
#include <cy/servers/input/frame.h>
#include <cy/servers/input/raw.h>
#include <cy/servers/text/server.h>
#include <cy/ui/paint.h>
#include <cy/ui/platform/window_interface.h>
#include <cy/ui/store.h>
#include <cy/ui/text/text_painter.h>
#include <cy/ui/toolkit/document_host.h>
#include <cy/ui/toolkit/toolkit.h>

#include <functional>
#include <memory>

#include "player_settings.h"

namespace cy::play {

/// The pointer as the frame routes it: window pixels, and the CY_INPUT_BUTTON_* edges since the
/// last frame.
struct UiPointer {
    Vec2 position{0.0F, 0.0F};
    u32 pressed = 0;
    u32 released = 0;
};

/// What the game's interface asked of the host this frame.
struct UiRequests {
    bool resume = false;
    bool quit = false;
    /// What the settings widgets changed: `SettingChange` bits.
    u32 settings = kNoChange;
};

class PlayUi {
public:
    explicit PlayUi(Allocator& allocator) noexcept;
    ~PlayUi();

    PlayUi(const PlayUi&) = delete;
    PlayUi& operator=(const PlayUi&) = delete;

    /// The text server, the painter over the built-in font, the store's screen root, the adapter
    /// and the toolkit. Before a game binds it.
    [[nodiscard]] Status start() noexcept;
    /// Bind the adapter as `host`'s interface (`ui_*`).
    void bind(abi::Host& host) noexcept;
    static void unbind(abi::Host& host) noexcept;
    /// The game is over: everything it made is gone from the screen, for the next one to draw on.
    void clear() noexcept;

    /// One frame of the interface; see the header. `deliver` receives every event in order.
    [[nodiscard]] Status frame(f32 seconds, Vec2 viewport, const UiPointer& pointer,
                               const std::function<void(const CyUiEvent&)>& deliver) noexcept;
    /// Lay out what the behaviours wrote since `frame` — a menu shown, a counter changed — so the
    /// picture presented this frame is this frame's interface, not the last one's.
    [[nodiscard]] Status settle() noexcept;
    /// The interface as a renderer draws it, `bars` under every widget.
    [[nodiscard]] Status flatten(ui::PrimitiveBuffer& out) noexcept;
    /// The health bars of the frame being made.
    void show_bars(Span<const game_backend::WorldBar> bars) noexcept;
    /// What the frames since the last call asked for, and cleared.
    [[nodiscard]] UiRequests take_requests() noexcept;
    /// The input server's text stream into the focused text field, in order: a composition shown
    /// inline, a commit inserted. `input-and-actions` — "Text entry is separate": the text comes
    /// from the platform's text services, never from the keys. Returns how many events a field
    /// took; none when no text field has the focus.
    /// `keys` are the raw keys of the same frame, of which the editing ones, Backspace and the
    /// arrows and the shortcuts, act on the field in their place among what was typed.
    u32 type(Span<const input::TextEvent> text, Span<const input::KeyEvent> keys = {}) noexcept;
    /// How many text events a field has taken, over the interface's life.
    [[nodiscard]] u64 typed() const noexcept { return typed_; }
    /// Whether a text field has the focus, so the host keeps the platform's text services on.
    [[nodiscard]] bool wants_text_input() const noexcept;
    /// Copy to and paste from `display`'s clipboard. It outlives the interface.
    void attach_desktop(DisplayServer& display) noexcept;
    /// Tell `window`'s input method where the caret of the focused field is.
    void place_text_input(DisplayServer& display, WindowId window) const noexcept;
    /// Whether the pointer is over an element: CY_INPUT_POINTER_OVER_UI.
    [[nodiscard]] bool pointer_over() const noexcept;
    /// Note the settings widgets' changes into `settings` (borrowed; null stops), and put its
    /// values into those widgets as soon as the game's menu has made them.
    void track_settings(PlayerSettings* settings) noexcept;

    [[nodiscard]] ui::ElementStore& store() noexcept { return store_; }
    [[nodiscard]] ui::TextPainter& text() noexcept { return text_; }
    [[nodiscard]] Vec2 viewport() const noexcept { return viewport_; }
    [[nodiscard]] const ui::ScaleSettings& scale() const noexcept { return settings_; }
    [[nodiscard]] u32 widgets() const noexcept { return toolkit_->widget_count(); }
    /// The toolkit the game's widgets live in. For a host's own widgets and a test's.
    [[nodiscard]] ui::Toolkit& toolkit() noexcept { return *toolkit_; }

private:
    /// The complete text backend, where the build has one: the interface font's rasteriser.
    struct Backend;

    [[nodiscard]] Status start_text() noexcept;
    void note(const CyUiEvent& event) noexcept;
    /// The saved settings into the menu's widgets, once they exist.
    void restore() noexcept;

    Allocator* allocator_;
    std::unique_ptr<Backend> backend_;
    text::TextServer server_;
    ui::TextPainter text_;
    ui::ElementStore store_;
    ui::ElementId root_ = ui::kNoElement;
    Array<game_backend::WorldBar> bars_;
    std::unique_ptr<game_backend::UiAdapter> adapter_;
    std::unique_ptr<ui::Toolkit> toolkit_;
    std::unique_ptr<ui::FileDocumentResolver> resolver_;
    std::unique_ptr<ui::SystemClipboard> clipboard_;
    ui::ScaleSettings settings_;
    Vec2 viewport_{1280.0F, 720.0F};
    UiRequests requests_;
    u64 typed_ = 0;
    PlayerSettings* player_ = nullptr;
    /// Frames left to wait for the menu's widgets; zero once restored or given up on.
    u32 restore_frames_ = 0;
    Name resume_;
    Name quit_;
};

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_PLAY_UI_H
