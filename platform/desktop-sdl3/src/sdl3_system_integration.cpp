// SPDX-License-Identifier: MIT
// The desktop around the window, over SDL3: the clipboard, the desktop's dialogs, the cursor, text
// input placement, the screen saver and status items. `core-platform-abstraction`, "Clipboard,
// dialogs, and system integration".

#include <cy/platform/sdl3_display_server.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace cy {
namespace {

constexpr const char* kPng = "image/png";

struct SurfaceDeleter {
    void operator()(SDL_Surface* surface) const noexcept { SDL_DestroySurface(surface); }
};
using Surface = std::unique_ptr<SDL_Surface, SurfaceDeleter>;

struct SdlDeleter {
    void operator()(void* memory) const noexcept { SDL_free(memory); }
};
template <typename T>
using SdlMemory = std::unique_ptr<T, SdlDeleter>;

/// SDL's message outlives the next SDL call here, and not the next refusal on this thread.
[[nodiscard]] Unexpected<Error> refused(ErrorCode code) {
    thread_local char message[256];
    std::snprintf(message, sizeof(message), "%s", SDL_GetError());
    return fail(code, message);
}

[[nodiscard]] Unexpected<Error> without(Feature feature) {
    return fail(ErrorCode::Unsupported, feature_name(feature));
}

[[nodiscard]] bool has_pixels(const IconImage& image) {
    return image.pixels != nullptr && image.width > 0 && image.height > 0;
}

/// A surface over the caller's pixels, which it does not own.
[[nodiscard]] Surface surface_over(const IconImage& image) {
    return Surface(SDL_CreateSurfaceFrom(image.width, image.height, SDL_PIXELFORMAT_RGBA32,
                                         const_cast<u8*>(image.pixels), image.width * 4));
}

/// What was last put on the clipboard, held until something else is: a desktop asks for the bytes
/// when somebody pastes, not when they are copied.
struct ClipboardPng {
    std::vector<u8> bytes;
};

const void* SDLCALL give_png(void* userdata, const char* mime_type, size_t* size) {
    const auto& held = *static_cast<const ClipboardPng*>(userdata);
    if (mime_type == nullptr || std::strcmp(mime_type, kPng) != 0) {
        *size = 0;
        return nullptr;
    }
    *size = held.bytes.size();
    return held.bytes.data();
}

void SDLCALL release_png(void* userdata) {
    delete static_cast<ClipboardPng*>(userdata);
}

[[nodiscard]] bool encode_png(SDL_Surface* surface, std::vector<u8>& out) {
    SDL_IOStream* stream = SDL_IOFromDynamicMem();
    if (stream == nullptr) {
        return false;
    }
    bool written = SDL_SavePNG_IO(surface, stream, false);
    if (written) {
        out.resize(static_cast<usize>(std::max<Sint64>(SDL_GetIOSize(stream), 0)));
        written = SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET) == 0 &&
                  SDL_ReadIO(stream, out.data(), out.size()) == out.size();
    }
    return SDL_CloseIO(stream) && written;
}

/// A dialog's answer. Shared with SDL's callback, which may come on another thread, and after this
/// server has gone.
struct DialogAnswer {
    std::mutex mutex;
    FileDialogState state = FileDialogState::Open;
    std::vector<std::string> paths;
    /// What SDL reads until it answers.
    std::vector<std::string> filter_text;
    std::vector<SDL_DialogFileFilter> filters;
};

void SDLCALL file_dialog_answered(void* userdata, const char* const* files, int /*filter*/) {
    const std::unique_ptr<std::shared_ptr<DialogAnswer>> held(
        static_cast<std::shared_ptr<DialogAnswer>*>(userdata));
    DialogAnswer& answer = **held;
    const std::lock_guard lock(answer.mutex);
    if (files == nullptr) {
        answer.state = FileDialogState::Failed;
        return;
    }
    for (; *files != nullptr; ++files) {
        answer.paths.emplace_back(*files);
    }
    answer.state = answer.paths.empty() ? FileDialogState::Cancelled : FileDialogState::Accepted;
}

void copy_filters(const FileDialogDescription& description, DialogAnswer& out) {
    // Reserved first: the filters point into the strings.
    out.filter_text.reserve(description.filter_count * 2U);
    for (usize index = 0; index < description.filter_count; ++index) {
        const FileDialogFilter& filter = description.filters[index];
        const std::string& name = out.filter_text.emplace_back(filter.name);
        const std::string& extensions = out.filter_text.emplace_back(filter.extensions);
        out.filters.push_back(SDL_DialogFileFilter{name.c_str(), extensions.c_str()});
    }
}

[[nodiscard]] SDL_FileDialogType dialog_type(FileDialogKind kind) {
    switch (kind) {
        case FileDialogKind::SaveFile:
            return SDL_FILEDIALOG_SAVEFILE;
        case FileDialogKind::OpenFolder:
            return SDL_FILEDIALOG_OPENFOLDER;
        case FileDialogKind::OpenFile:
            break;
    }
    return SDL_FILEDIALOG_OPENFILE;
}

[[nodiscard]] SDL_MessageBoxFlags message_flags(MessageSeverity severity) {
    switch (severity) {
        case MessageSeverity::Warning:
            return SDL_MESSAGEBOX_WARNING;
        case MessageSeverity::Error:
            return SDL_MESSAGEBOX_ERROR;
        case MessageSeverity::Information:
            break;
    }
    return SDL_MESSAGEBOX_INFORMATION;
}

[[nodiscard]] SDL_SystemCursor system_cursor(CursorShape shape) {
    switch (shape) {
        case CursorShape::Arrow:
            return SDL_SYSTEM_CURSOR_DEFAULT;
        case CursorShape::Text:
            return SDL_SYSTEM_CURSOR_TEXT;
        case CursorShape::Wait:
            return SDL_SYSTEM_CURSOR_WAIT;
        case CursorShape::Progress:
            return SDL_SYSTEM_CURSOR_PROGRESS;
        case CursorShape::Crosshair:
            return SDL_SYSTEM_CURSOR_CROSSHAIR;
        case CursorShape::Hand:
            return SDL_SYSTEM_CURSOR_POINTER;
        case CursorShape::Move:
            return SDL_SYSTEM_CURSOR_MOVE;
        case CursorShape::Forbidden:
            return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
        case CursorShape::ResizeHorizontal:
            return SDL_SYSTEM_CURSOR_EW_RESIZE;
        case CursorShape::ResizeVertical:
            return SDL_SYSTEM_CURSOR_NS_RESIZE;
        case CursorShape::ResizeDiagonalDown:
            return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
        case CursorShape::ResizeDiagonalUp:
            return SDL_SYSTEM_CURSOR_NESW_RESIZE;
    }
    return SDL_SYSTEM_CURSOR_DEFAULT;
}

/// A status item's menu entry, for its callback. Its address is SDL's to keep, so it is held apart.
struct TrayEntry {
    std::vector<usize>* chosen = nullptr;
    usize index = 0;
};

struct Tray {
    TrayId id = kInvalidTray;
    SDL_Tray* handle = nullptr;
    std::vector<usize> chosen;
    std::vector<std::unique_ptr<TrayEntry>> entries;
};

void SDLCALL tray_entry_chosen(void* userdata, SDL_TrayEntry* /*entry*/) {
    const auto& entry = *static_cast<const TrayEntry*>(userdata);
    entry.chosen->push_back(entry.index);
}

[[nodiscard]] bool fill_tray(Tray& tray, const TrayDescription& description) {
    if (description.entry_count == 0) {
        return true;
    }
    SDL_TrayMenu* menu = SDL_CreateTrayMenu(tray.handle);
    if (menu == nullptr) {
        return false;
    }
    for (usize index = 0; index < description.entry_count; ++index) {
        // A null label is SDL's separator too.
        const char* label = description.entries[index];
        SDL_TrayEntry* entry = SDL_InsertTrayEntryAt(menu, -1, label, SDL_TRAYENTRY_BUTTON);
        if (entry == nullptr) {
            return false;
        }
        if (label != nullptr) {
            tray.entries.push_back(std::make_unique<TrayEntry>(TrayEntry{&tray.chosen, index}));
            SDL_SetTrayEntryCallback(entry, &tray_entry_chosen, tray.entries.back().get());
        }
    }
    return true;
}

}  // namespace

struct Sdl3DisplayServer::System {
    struct Dialog {
        DialogId id = kInvalidDialog;
        std::shared_ptr<DialogAnswer> answer;
    };

    [[nodiscard]] DialogAnswer* dialog(DialogId id) const {
        const auto found = std::ranges::find(dialogs, id, &Dialog::id);
        return found != dialogs.end() ? found->answer.get() : nullptr;
    }
    [[nodiscard]] Tray* tray(TrayId id) const {
        const auto found =
            std::ranges::find_if(trays, [id](const auto& each) { return each->id == id; });
        return found != trays.end() ? found->get() : nullptr;
    }

    std::vector<Dialog> dialogs;
    std::vector<std::unique_ptr<Tray>> trays;
    SDL_Cursor* cursor = nullptr;
    u32 next_id = 1;
};

Sdl3DisplayServer::Sdl3DisplayServer() = default;

Sdl3DisplayServer::~Sdl3DisplayServer() {
    if (initialised_) {
        shutdown();
    }
}

Sdl3DisplayServer::System& Sdl3DisplayServer::system() {
    if (system_ == nullptr) {
        system_ = std::make_unique<System>();
    }
    return *system_;
}

void Sdl3DisplayServer::release_system() {
    if (system_ == nullptr) {
        return;
    }
    for (const std::unique_ptr<Tray>& tray : system_->trays) {
        SDL_DestroyTray(tray->handle);
    }
    SDL_DestroyCursor(system_->cursor);
    system_.reset();
}

// --- The clipboard
// --------------------------------------------------------------------------------

Status Sdl3DisplayServer::set_clipboard_text(std::string_view text) {
    if (!has_feature(Feature::Clipboard)) {
        return without(Feature::Clipboard);
    }
    if (!SDL_SetClipboardText(std::string(text).c_str())) {
        return refused(ErrorCode::Unavailable);
    }
    return ok();
}

Expected<usize, Error> Sdl3DisplayServer::clipboard_text(char* buffer, usize capacity) const {
    if (!has_feature(Feature::Clipboard)) {
        return without(Feature::Clipboard);
    }
    const SdlMemory<char> text(SDL_GetClipboardText());
    if (text == nullptr) {
        return refused(ErrorCode::Unavailable);
    }
    const usize length = std::strlen(text.get());
    if (buffer != nullptr) {
        // Refused rather than cut short, as Platform's text calls do.
        if (capacity <= length) {
            return fail(ErrorCode::BufferTooSmall,
                        "the clipboard's text is longer than the buffer");
        }
        std::memcpy(buffer, text.get(), length + 1U);
    }
    return length;
}

Status Sdl3DisplayServer::set_clipboard_image(const IconImage& image) {
    if (!has_feature(Feature::Clipboard)) {
        return without(Feature::Clipboard);
    }
    if (!has_pixels(image)) {
        return fail(ErrorCode::InvalidArgument, "an image needs RGBA pixels and a positive extent");
    }
    const Surface surface = surface_over(image);
    auto png = std::make_unique<ClipboardPng>();
    if (surface == nullptr || !encode_png(surface.get(), png->bytes)) {
        return refused(ErrorCode::Internal);
    }
    // Once SDL takes the callbacks it releases the bytes, and it does so on every failure after
    // its arguments are checked, which these pass.
    if (!SDL_SetClipboardData(&give_png, &release_png, png.release(), &kPng, 1)) {
        return refused(ErrorCode::Unavailable);
    }
    return ok();
}

Expected<Extent, Error> Sdl3DisplayServer::clipboard_image(u8* pixels, usize capacity) const {
    if (!has_feature(Feature::Clipboard)) {
        return without(Feature::Clipboard);
    }
    size_t size = 0;
    const SdlMemory<void> bytes(SDL_HasClipboardData(kPng) ? SDL_GetClipboardData(kPng, &size)
                                                           : nullptr);
    if (bytes == nullptr) {
        return fail(ErrorCode::NotFound, "the clipboard holds no image");
    }
    const Surface decoded(SDL_LoadPNG_IO(SDL_IOFromConstMem(bytes.get(), size), true));
    if (decoded == nullptr) {
        return refused(ErrorCode::InvalidArgument);
    }
    const Extent extent{decoded->w, decoded->h};
    const int pitch = decoded->w * 4;
    if (pixels == nullptr) {
        return extent;
    }
    if (capacity < static_cast<usize>(pitch) * static_cast<usize>(decoded->h)) {
        return fail(ErrorCode::BufferTooSmall, "the clipboard's image is larger than the buffer");
    }
    if (!SDL_ConvertPixels(decoded->w, decoded->h, decoded->format, decoded->pixels, decoded->pitch,
                           SDL_PIXELFORMAT_RGBA32, pixels, pitch)) {
        return refused(ErrorCode::Unsupported);
    }
    return extent;
}

// --- Dialogs
// ----------------------------------------------------------------------------------------

Expected<DialogId, Error> Sdl3DisplayServer::show_file_dialog(
    const FileDialogDescription& description) {
    if (!has_feature(Feature::NativeFileDialog)) {
        return without(Feature::NativeFileDialog);
    }
    auto answer = std::make_shared<DialogAnswer>();
    copy_filters(description, *answer);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0) {
        return refused(ErrorCode::OutOfMemory);
    }
    if (!answer->filters.empty() && description.kind != FileDialogKind::OpenFolder) {
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER,
                               answer->filters.data());
        SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER,
                              static_cast<Sint64>(answer->filters.size()));
    }
    SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER,
                           handle_of(description.window));
    if (description.location != nullptr) {
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING,
                              description.location);
    }
    if (description.title != nullptr) {
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, description.title);
    }
    SDL_SetBooleanProperty(properties, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, description.allow_many);

    System& state = system();
    const DialogId id = state.next_id++;
    state.dialogs.push_back(System::Dialog{id, answer});
    // The callback owns this reference and runs exactly once, possibly before this returns.
    auto held = std::make_unique<std::shared_ptr<DialogAnswer>>(std::move(answer));
    SDL_ShowFileDialogWithProperties(dialog_type(description.kind), &file_dialog_answered,
                                     held.release(), properties);
    SDL_DestroyProperties(properties);
    return id;
}

FileDialogState Sdl3DisplayServer::file_dialog_state(DialogId dialog) const {
    DialogAnswer* answer = system_ != nullptr ? system_->dialog(dialog) : nullptr;
    if (answer == nullptr) {
        return FileDialogState::Unknown;
    }
    const std::lock_guard lock(answer->mutex);
    return answer->state;
}

usize Sdl3DisplayServer::file_dialog_path_count(DialogId dialog) const {
    // The paths are written before the state, and never after it, so a state that says Accepted is
    // all the lock a reader needs.
    const DialogAnswer* answer = system_ != nullptr ? system_->dialog(dialog) : nullptr;
    return answer != nullptr && file_dialog_state(dialog) == FileDialogState::Accepted
               ? answer->paths.size()
               : 0;
}

std::string_view Sdl3DisplayServer::file_dialog_path(DialogId dialog, usize index) const {
    const DialogAnswer* answer = system_ != nullptr ? system_->dialog(dialog) : nullptr;
    return answer != nullptr && index < file_dialog_path_count(dialog)
               ? std::string_view(answer->paths[index])
               : std::string_view();
}

void Sdl3DisplayServer::close_file_dialog(DialogId dialog) {
    if (system_ != nullptr) {
        std::erase_if(system_->dialogs, [dialog](const auto& each) { return each.id == dialog; });
    }
}

Expected<usize, Error> Sdl3DisplayServer::show_message_dialog(
    const MessageDialogDescription& description) {
    if (!has_feature(Feature::NativeMessageDialog)) {
        return without(Feature::NativeMessageDialog);
    }
    static constexpr const char* kOk = "OK";
    const char* const* labels = description.button_count > 0 ? description.buttons : &kOk;
    const usize count = std::max<usize>(description.button_count, 1);
    std::vector<SDL_MessageBoxButtonData> buttons;
    for (usize index = 0; index < count; ++index) {
        SDL_MessageBoxButtonFlags flags = 0;
        if (index == description.default_button) {
            flags |= SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
        }
        if (index == description.cancel_button) {
            flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
        }
        buttons.push_back(SDL_MessageBoxButtonData{flags, static_cast<int>(index), labels[index]});
    }
    SDL_MessageBoxData data{};
    data.flags = message_flags(description.severity) | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    data.window = static_cast<SDL_Window*>(handle_of(description.window));
    data.title = description.title;
    data.message = description.text;
    data.numbuttons = static_cast<int>(buttons.size());
    data.buttons = buttons.data();
    int pressed = -1;
    if (!SDL_ShowMessageBox(&data, &pressed)) {
        return refused(ErrorCode::Unavailable);
    }
    // Closed with no button pressed is the answer Escape gives.
    return pressed >= 0 ? static_cast<usize>(pressed) : description.cancel_button;
}

// --- The cursor and text input
// ------------------------------------------------------------------------

namespace {

/// Show `next` in the place of `held`, which is freed.
[[nodiscard]] Status replace_cursor(SDL_Cursor*& held, SDL_Cursor* next) {
    if (next == nullptr) {
        return refused(ErrorCode::Unavailable);
    }
    if (!SDL_SetCursor(next)) {
        SDL_DestroyCursor(next);
        return refused(ErrorCode::Unavailable);
    }
    SDL_DestroyCursor(held);
    held = next;
    return ok();
}

}  // namespace

Status Sdl3DisplayServer::set_cursor(CursorShape shape) {
    if (!has_feature(Feature::CustomCursor)) {
        return without(Feature::CustomCursor);
    }
    return replace_cursor(system().cursor, SDL_CreateSystemCursor(system_cursor(shape)));
}

Status Sdl3DisplayServer::set_custom_cursor(const IconImage& image, Point hot) {
    if (!has_feature(Feature::CustomCursor)) {
        return without(Feature::CustomCursor);
    }
    if (!has_pixels(image) || hot.x < 0 || hot.y < 0 || hot.x >= image.width ||
        hot.y >= image.height) {
        return fail(ErrorCode::InvalidArgument,
                    "a cursor needs RGBA pixels and a pointing pixel inside them");
    }
    const Surface surface = surface_over(image);
    if (surface == nullptr) {
        return refused(ErrorCode::Internal);
    }
    return replace_cursor(system().cursor, SDL_CreateColorCursor(surface.get(), hot.x, hot.y));
}

Status Sdl3DisplayServer::set_text_input_area(WindowId window, const TextInputArea& area) {
    void* handle = handle_of(window);
    if (handle == nullptr) {
        return fail(ErrorCode::NotFound, "no such window");
    }
    if (!has_feature(Feature::ImePositioning)) {
        return without(Feature::ImePositioning);
    }
    const SDL_Rect rect{area.x, area.y, area.width, area.height};
    if (!SDL_SetTextInputArea(static_cast<SDL_Window*>(handle), &rect, area.caret)) {
        return refused(ErrorCode::Unavailable);
    }
    return ok();
}

bool Sdl3DisplayServer::on_screen_keyboard_visible(WindowId window) const {
    void* handle = handle_of(window);
    return handle != nullptr && SDL_ScreenKeyboardShown(static_cast<SDL_Window*>(handle));
}

// --- The screen
// -----------------------------------------------------------------------------------------

ScreenOrientation Sdl3DisplayServer::screen_orientation(ScreenId screen) const {
    switch (SDL_GetCurrentDisplayOrientation(static_cast<SDL_DisplayID>(screen))) {
        case SDL_ORIENTATION_LANDSCAPE:
            return ScreenOrientation::Landscape;
        case SDL_ORIENTATION_LANDSCAPE_FLIPPED:
            return ScreenOrientation::LandscapeFlipped;
        case SDL_ORIENTATION_PORTRAIT:
            return ScreenOrientation::Portrait;
        case SDL_ORIENTATION_PORTRAIT_FLIPPED:
            return ScreenOrientation::PortraitFlipped;
        case SDL_ORIENTATION_UNKNOWN:
            break;
    }
    return ScreenOrientation::Unknown;
}

Status Sdl3DisplayServer::set_keep_awake(bool awake) {
    if (!has_feature(Feature::KeepAwake)) {
        return without(Feature::KeepAwake);
    }
    if (!(awake ? SDL_DisableScreenSaver() : SDL_EnableScreenSaver())) {
        return refused(ErrorCode::Unavailable);
    }
    return ok();
}

bool Sdl3DisplayServer::keep_awake() const {
    return initialised_ && !SDL_ScreenSaverEnabled();
}

// --- The status area
// ----------------------------------------------------------------------------------------

Expected<TrayId, Error> Sdl3DisplayServer::create_tray(const TrayDescription& description) {
    if (!has_feature(Feature::SystemTray)) {
        return without(Feature::SystemTray);
    }
    Surface icon;
    if (description.icon != nullptr) {
        if (!has_pixels(*description.icon)) {
            return fail(ErrorCode::InvalidArgument,
                        "an icon needs RGBA pixels and a positive extent");
        }
        icon = surface_over(*description.icon);
    }
    auto tray = std::make_unique<Tray>();
    tray->handle = SDL_CreateTray(icon.get(), description.tooltip);
    if (tray->handle == nullptr) {
        return refused(ErrorCode::Unavailable);
    }
    if (!fill_tray(*tray, description)) {
        const auto failure = refused(ErrorCode::Unavailable);
        SDL_DestroyTray(tray->handle);
        return failure;
    }
    System& state = system();
    tray->id = state.next_id++;
    state.trays.push_back(std::move(tray));
    return state.trays.back()->id;
}

void Sdl3DisplayServer::destroy_tray(TrayId tray) {
    Tray* found = system_ != nullptr ? system_->tray(tray) : nullptr;
    if (found == nullptr) {
        return;
    }
    SDL_DestroyTray(found->handle);
    std::erase_if(system_->trays, [tray](const auto& each) { return each->id == tray; });
}

bool Sdl3DisplayServer::poll_tray(TrayId tray, usize& entry) {
    Tray* found = system_ != nullptr ? system_->tray(tray) : nullptr;
    if (found == nullptr || found->chosen.empty()) {
        return false;
    }
    entry = found->chosen.front();
    found->chosen.erase(found->chosen.begin());
    return true;
}

}  // namespace cy
