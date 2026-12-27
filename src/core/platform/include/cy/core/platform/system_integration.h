// SPDX-License-Identifier: MIT
// What a DisplayServer offers of the desktop around the window: the types of the calls
// `core-platform-abstraction` ("Clipboard, dialogs, and system integration") names. The calls are
// on DisplayServer, each behind a Feature, and each refuses with Unsupported where it is false.

#pragma once

#include <cy/core/base/types.h>

namespace cy {

struct IconImage;

// --- Dialogs ----------------------------------------------------------------------------------

enum class FileDialogKind {
    OpenFile,
    SaveFile,
    OpenFolder,
};

// One row of the dialog's "type" list: "Images", "png;jpg". Extensions without their dot,
// separated by semicolons; "*" is every file.
struct FileDialogFilter {
    const char* name = "";
    const char* extensions = "*";
};

struct FileDialogDescription {
    FileDialogKind kind = FileDialogKind::OpenFile;
    // The window the dialog belongs to, and is kept in front of; zero for none.
    u32 window = 0;
    // The dialog's own caption, or null for the desktop's.
    const char* title = nullptr;
    // The directory it opens in, or the file it suggests; null for the desktop's choice.
    const char* location = nullptr;
    // Copied before the call returns.
    const FileDialogFilter* filters = nullptr;
    usize filter_count = 0;
    bool allow_many = false;
};

// A dialog that was shown. Zero is never one.
using DialogId = u32;
inline constexpr DialogId kInvalidDialog = 0;

enum class FileDialogState {
    // No such dialog: closed, or never shown.
    Unknown,
    // The person has not answered.
    Open,
    // Paths were chosen: file_dialog_path_count() and file_dialog_path().
    Accepted,
    Cancelled,
    // The desktop could not show it. A caller shows its own.
    Failed,
};

enum class MessageSeverity {
    Information,
    Warning,
    Error,
};

struct MessageDialogDescription {
    u32 window = 0;
    MessageSeverity severity = MessageSeverity::Information;
    const char* title = "";
    const char* text = "";
    // The buttons, left to right. None is one button, "OK".
    const char* const* buttons = nullptr;
    usize button_count = 0;
    // What Enter and Escape press.
    usize default_button = 0;
    usize cancel_button = 0;
};

// --- The cursor -------------------------------------------------------------------------------

enum class CursorShape {
    Arrow,
    Text,
    Wait,
    // Busy, and still accepting input.
    Progress,
    Crosshair,
    Hand,
    Move,
    Forbidden,
    ResizeHorizontal,
    ResizeVertical,
    // Along the diagonal from the top left, and from the top right.
    ResizeDiagonalDown,
    ResizeDiagonalUp,
};

// --- Text input -------------------------------------------------------------------------------

// Where the text being typed is, in the window's units, so that an input method puts its candidates
// beside it and an on-screen keyboard does not cover it.
struct TextInputArea {
    i32 x = 0;
    i32 y = 0;
    i32 width = 0;
    i32 height = 0;
    // The caret, from the area's left edge.
    i32 caret = 0;
};

// --- The screen -------------------------------------------------------------------------------

// Values are a mask, so that a game allows several.
enum class ScreenOrientation : u32 {
    Unknown = 0,
    Landscape = 1u << 0,
    LandscapeFlipped = 1u << 1,
    Portrait = 1u << 2,
    PortraitFlipped = 1u << 3,
};

constexpr ScreenOrientation operator|(ScreenOrientation a, ScreenOrientation b) {
    return static_cast<ScreenOrientation>(static_cast<u32>(a) | static_cast<u32>(b));
}
constexpr bool allows(ScreenOrientation set, ScreenOrientation orientation) {
    return (static_cast<u32>(set) & static_cast<u32>(orientation)) != 0;
}

// --- The status area --------------------------------------------------------------------------

using TrayId = u32;
inline constexpr TrayId kInvalidTray = 0;

struct TrayDescription {
    // Null for the platform's own picture.
    const IconImage* icon = nullptr;
    const char* tooltip = "";
    // The menu, top to bottom. A null entry is a line between two others.
    const char* const* entries = nullptr;
    usize entry_count = 0;
};

}  // namespace cy
