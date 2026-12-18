// The SDL3 DisplayServer for Linux, Windows and macOS. Tasks 3.3.2, 3.3.3, 3.3.5 and 3.3.6.
//
// design.md §4 records what this costs: "some DisplayServer feature queries degrade to what SDL3
// exposes — transparency, tray items, IME positioning. has_feature() already exists for exactly
// this, so the cost is answered by the interface rather than absorbed silently." Every such
// degradation is one `case` in has_feature() with the reason written next to it.
//
// No SDL type appears in this header. The window handles are held as void*, and every SDL call is
// inside sdl3_display_server.cpp — design.md §4, enforced by tools/layercheck/.

#pragma once

#include <cy/core/base/types.h>
#include <cy/core/platform/display_server.h>
#include <cy/core/platform/display_support.h>

namespace cy {

class Sdl3DisplayServer final : public DisplayServer {
public:
    static constexpr usize kMaxWindows = 8;

    Sdl3DisplayServer() = default;
    ~Sdl3DisplayServer() override;

    // Initialises SDL's video subsystem. Fails, rather than opening a window that cannot be drawn
    // to, when there is no display to talk to — which is the case CI runs the headless server for.
    Status initialise();
    void shutdown();

    [[nodiscard]] std::string_view name() const override { return "desktop-sdl3"; }
    [[nodiscard]] bool has_feature(Feature feature) const override;

    // SDL's own name for the driver it selected: "x11", "wayland", "cocoa", "windows", "dummy".
    // Several feature answers depend on it, so it is worth reporting in a diagnostic.
    /// The video driver SDL selected. Static because SDL's video subsystem is process state, not
    /// this object's: two servers cannot disagree about it.
    [[nodiscard]] static std::string_view video_driver();

    Expected<WindowId, Error> create_window(const WindowDescription& description) override;
    void destroy_window(WindowId window) override;
    [[nodiscard]] bool window_exists(WindowId window) const override;

    Expected<Point, Error> window_position(WindowId window) const override;
    Status set_window_position(WindowId window, Point position) override;

    Expected<Extent, Error> window_size(WindowId window) const override;
    Status set_window_size(WindowId window, Extent size) override;

    Status set_window_minimum_size(WindowId window, Extent size) override;
    Status set_window_maximum_size(WindowId window, Extent size) override;

    Status set_window_title(WindowId window, const char* title) override;
    Status set_window_icon(WindowId window, const IconImage& icon) override;

    Expected<WindowMode, Error> window_mode(WindowId window) const override;
    Status set_window_mode(WindowId window, WindowMode mode) override;

    Expected<WindowFlags, Error> window_flags(WindowId window) const override;

    Expected<f32, Error> window_dpi_scale(WindowId window) const override;
    Expected<ScreenId, Error> window_screen(WindowId window) const override;

    Expected<VSyncMode, Error> window_vsync(WindowId window) const override;
    Status set_window_vsync(WindowId window, VSyncMode mode) override;

    Status set_window_relative_mouse(WindowId window, bool enabled) override;
    Expected<bool, Error> window_relative_mouse(WindowId window) const override;

    /// Start or stop the platform's text input services for a window: composition, the input
    /// method editor's candidate window, and an on-screen keyboard where the platform has one.
    ///
    /// `input-and-actions` — "Text entry is separate": text comes from these services as
    /// `SDL_EVENT_TEXT_EDITING` and `SDL_EVENT_TEXT_INPUT`, which `Sdl3InputSource` turns into the
    /// input server's text stream. A host turns them on while a text field has the focus and off
    /// otherwise, because while they are on a platform keyboard may cover the game and an input
    /// method may swallow the keys gameplay binds. SDL-specific, so not on `DisplayServer`: a port
    /// with no text services has nothing to start.
    Status set_window_text_input(WindowId window, bool enabled);
    [[nodiscard]] Expected<bool, Error> window_text_input(WindowId window) const;

    /// SDL's own number for a window — what an `SDL_Event` addressed to it carries — or zero. A
    /// number rather than an SDL type, so `Sdl3EventInjector` can address a window's events with
    /// no SDL type crossing this header.
    [[nodiscard]] u32 native_window_id(WindowId window) const;

    [[nodiscard]] usize screen_count() const override;
    Expected<ScreenInfo, Error> screen(usize index) const override;
    Expected<ScreenInfo, Error> screen_by_id(ScreenId id) const override;

    Expected<NativeSurface, Error> create_surface(WindowId window,
                                                  const SurfaceDescription& description) override;
    void destroy_surface(const NativeSurface& surface) override;

    void pump_events() override;
    bool poll_event(WindowEvent& event) override { return events_.pop(event); }
    u32 take_dropped_event_count() override { return events_.take_dropped_count(); }

private:
    struct Window {
        bool alive = false;
        WindowId id = kInvalidWindow;
        // SDL's own window id, which is what an SDL_Event carries.
        u32 sdl_id = 0;
        // The SDL_Window*, held as void* so that no SDL type reaches this header.
        void* handle = nullptr;
        WindowFlags flags = WindowFlags::None;
        VSyncMode vsync = VSyncMode::Enabled;
        // The last values seen, so that a redundant SDL event does not become a spurious engine
        // one: DisplayServer promises a DPI-change event when the scale changed, not whenever SDL
        // mentions the subject.
        f32 dpi_scale = 1.0F;
        ScreenId screen = kInvalidScreen;
    };

    Window* find(WindowId window);
    const Window* find(WindowId window) const;
    Window* find_by_sdl_id(u32 sdl_id);

    // The SDL_Window* behind a WindowId, or null.
    void* handle_of(WindowId window) const;

    // Converts one SDL event, if it is a window event this interface has a shape for. Non-window
    // events — keyboard, mouse, gamepad — are discarded: they belong to the input backend, which
    // arrives at M2 and takes over the pump.
    void translate_event(const void* sdl_event);

    // Re-reads the window's screen and scale and emits ScreenChanged and DpiChanged only where they
    // actually changed. The single place either is produced.
    void refresh_window_screen(Window& window, Nanoseconds timestamp);

    void push(WindowEventType type, const Window& window, Nanoseconds timestamp);

    Window windows_[kMaxWindows];
    WindowEventQueue events_;
    WindowId next_id_ = 1;
    bool initialised_ = false;
    /// Whether SDL could load a Vulkan loader at start-up.
    ///
    /// It decides two things together, and they have to agree: whether has_feature(VulkanSurface)
    /// answers true, and whether every window is created with SDL_WINDOW_VULKAN. SDL will only
    /// build a VkSurfaceKHR for a window that carries that flag, and the flag has to be chosen when
    /// the window is created — long before anything asks for a surface. So the answer is decided
    /// once, at initialise(), and both sites read it. M3 task 2.3.2.
    bool vulkan_loader_ = false;
};

}  // namespace cy
