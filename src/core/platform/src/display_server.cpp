#include <cy/core/platform/display_server.h>

namespace cy {

const char* feature_name(Feature feature) {
    switch (feature) {
        case Feature::WindowResizable:
            return "WindowResizable";
        case Feature::WindowBorderless:
            return "WindowBorderless";
        case Feature::WindowAlwaysOnTop:
            return "WindowAlwaysOnTop";
        case Feature::WindowTransparency:
            return "WindowTransparency";
        case Feature::WindowNoFocus:
            return "WindowNoFocus";
        case Feature::WindowPopup:
            return "WindowPopup";
        case Feature::MousePassthrough:
            return "MousePassthrough";
        case Feature::HighDpi:
            return "HighDpi";
        case Feature::PerScreenDpiScale:
            return "PerScreenDpiScale";
        case Feature::ExclusiveFullscreen:
            return "ExclusiveFullscreen";
        case Feature::VSyncAdaptive:
            return "VSyncAdaptive";
        case Feature::VSyncMailbox:
            return "VSyncMailbox";
        case Feature::ScreenRefreshRate:
            return "ScreenRefreshRate";
        case Feature::VulkanSurface:
            return "VulkanSurface";
        case Feature::MetalSurface:
            return "MetalSurface";
        case Feature::D3D12Surface:
            return "D3D12Surface";
        case Feature::Clipboard:
            return "Clipboard";
        case Feature::NativeFileDialog:
            return "NativeFileDialog";
        case Feature::NativeMessageDialog:
            return "NativeMessageDialog";
        case Feature::CustomCursor:
            return "CustomCursor";
        case Feature::RelativeMouse:
            return "RelativeMouse";
        case Feature::ImePositioning:
            return "ImePositioning";
        case Feature::OnScreenKeyboard:
            return "OnScreenKeyboard";
        case Feature::ScreenOrientation:
            return "ScreenOrientation";
        case Feature::KeepAwake:
            return "KeepAwake";
        case Feature::SystemTray:
            return "SystemTray";
    }
    return "<invalid>";
}

Status DisplayServer::set_window_relative_mouse(WindowId /*window*/, bool /*enabled*/) {
    return fail(ErrorCode::Unsupported,
                "this display server cannot hold the pointer; has_feature(RelativeMouse) is false");
}

Expected<bool, Error> DisplayServer::window_relative_mouse(WindowId /*window*/) const {
    return false;
}

namespace {

[[nodiscard]] Unexpected<Error> without(Feature feature) {
    // feature_name() is a literal, so the message outlives the error.
    return fail(ErrorCode::Unsupported, feature_name(feature));
}

}  // namespace

Status DisplayServer::set_clipboard_text(std::string_view /*text*/) {
    return without(Feature::Clipboard);
}

Expected<usize, Error> DisplayServer::clipboard_text(char* /*buffer*/, usize /*capacity*/) const {
    return without(Feature::Clipboard);
}

Status DisplayServer::set_clipboard_image(const IconImage& /*image*/) {
    return without(Feature::Clipboard);
}

Expected<Extent, Error> DisplayServer::clipboard_image(u8* /*pixels*/, usize /*capacity*/) const {
    return without(Feature::Clipboard);
}

Expected<DialogId, Error> DisplayServer::show_file_dialog(
    const FileDialogDescription& /*description*/) {
    return without(Feature::NativeFileDialog);
}

FileDialogState DisplayServer::file_dialog_state(DialogId /*dialog*/) const {
    return FileDialogState::Unknown;
}

usize DisplayServer::file_dialog_path_count(DialogId /*dialog*/) const {
    return 0;
}

std::string_view DisplayServer::file_dialog_path(DialogId /*dialog*/, usize /*index*/) const {
    return {};
}

void DisplayServer::close_file_dialog(DialogId /*dialog*/) {}

Expected<usize, Error> DisplayServer::show_message_dialog(
    const MessageDialogDescription& /*description*/) {
    return without(Feature::NativeMessageDialog);
}

Status DisplayServer::set_cursor(CursorShape /*shape*/) {
    return without(Feature::CustomCursor);
}

Status DisplayServer::set_custom_cursor(const IconImage& /*image*/, Point /*hot*/) {
    return without(Feature::CustomCursor);
}

Status DisplayServer::set_text_input_area(WindowId /*window*/, const TextInputArea& /*area*/) {
    return without(Feature::ImePositioning);
}

bool DisplayServer::on_screen_keyboard_visible(WindowId /*window*/) const {
    return false;
}

Status DisplayServer::allow_orientations(ScreenOrientation /*allowed*/) {
    return without(Feature::ScreenOrientation);
}

ScreenOrientation DisplayServer::screen_orientation(ScreenId /*screen*/) const {
    return ScreenOrientation::Unknown;
}

Status DisplayServer::set_keep_awake(bool /*awake*/) {
    return without(Feature::KeepAwake);
}

bool DisplayServer::keep_awake() const {
    return false;
}

Expected<TrayId, Error> DisplayServer::create_tray(const TrayDescription& /*description*/) {
    return without(Feature::SystemTray);
}

void DisplayServer::destroy_tray(TrayId /*tray*/) {}

bool DisplayServer::poll_tray(TrayId /*tray*/, usize& /*entry*/) {
    return false;
}

}  // namespace cy
