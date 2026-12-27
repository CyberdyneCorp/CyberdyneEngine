// SPDX-License-Identifier: MIT
#ifndef CY_UI_PLATFORM_FILE_CHOOSER_H
#define CY_UI_PLATFORM_FILE_CHOOSER_H
// Ask the player for a file: the desktop's dialog where the display server has one, and one made of
// the toolkit's widgets where it does not, or could not show it.
//
//     FileChooser chooser(allocator, display, toolkit);
//     (void)chooser.open(description);
//     ...each frame, after the events are read and before `clear_events()`:
//     if (chooser.update() == FileDialogState::Accepted) { load(chooser.path(0)); chooser.close();
//     }
//
// A caller does not know which of the two it was, except by asking `native()`.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/core/platform/display_server.h>
#include <cy/ui/toolkit/toolkit.h>

#include <string_view>

namespace cy::ui {

class FileChooser {
public:
    FileChooser(Allocator& allocator, DisplayServer& display, Toolkit& toolkit) noexcept;
    ~FileChooser();

    FileChooser(const FileChooser&) = delete;
    FileChooser& operator=(const FileChooser&) = delete;
    FileChooser(FileChooser&&) = delete;
    FileChooser& operator=(FileChooser&&) = delete;

    /// Show a dialog, closing one already shown. `location` is where it opens; without one the
    /// toolkit's opens in the working directory. The toolkit's picks one file, whatever
    /// `allow_many` says, and shows the files any of the filters names.
    [[nodiscard]] Status open(const FileDialogDescription& description) noexcept;

    /// Read what the player did. `Unknown` when nothing is open.
    [[nodiscard]] FileDialogState update() noexcept;

    /// The chosen paths, once `update` has said `Accepted` and until `close`. UTF-8.
    [[nodiscard]] usize path_count() const noexcept;
    [[nodiscard]] std::string_view path(usize index) const noexcept;

    void close() noexcept;

    /// Whether the dialog that is open is the desktop's.
    [[nodiscard]] bool native() const noexcept { return native_ != kInvalidDialog; }
    /// The toolkit's dialog, or none. Its parts are `#file-chooser-list`, `-name`, `-accept`,
    /// `-cancel` and `-directory`, for a game's sheet.
    [[nodiscard]] WidgetId dialog() const noexcept { return dialog_; }
    /// The directory the toolkit's dialog is showing.
    [[nodiscard]] std::string_view directory() const noexcept {
        return {directory_.data(), directory_.size()};
    }

private:
    struct Entry {
        u32 begin = 0;
        u32 length = 0;
        bool directory = false;
    };

    /// The rows: the directory's entries, asked for as they are seen.
    class Listing final : public ListSource {
    public:
        explicit Listing(Allocator& allocator) noexcept : entries(allocator), names(allocator) {}
        [[nodiscard]] u32 count() const noexcept override {
            return static_cast<u32>(entries.size());
        }
        [[nodiscard]] Status text(u32 index, Array<char>& out) const noexcept override;
        [[nodiscard]] std::string_view name(u32 index) const noexcept;
        [[nodiscard]] Status add(std::string_view name, bool directory) noexcept;

        Array<Entry> entries;
        Array<char> names;
    };

    struct Walk;

    [[nodiscard]] Status keep(const FileDialogDescription& description) noexcept;
    [[nodiscard]] Status open_own() noexcept;
    [[nodiscard]] Status build_dialog() noexcept;
    [[nodiscard]] Status list_directory() noexcept;
    [[nodiscard]] Status enter(std::string_view name) noexcept;
    /// A row was chosen with Accept, or the dialog's button pressed.
    [[nodiscard]] Status choose() noexcept;
    [[nodiscard]] Status accept(std::string_view name) noexcept;
    [[nodiscard]] Status read_events() noexcept;
    [[nodiscard]] bool shows(std::string_view name) const noexcept;
    void remove_dialog() noexcept;

    Allocator* allocator_;
    DisplayServer* display_;
    Toolkit* toolkit_;

    FileDialogKind kind_ = FileDialogKind::OpenFile;
    /// Every filter's extensions in one semicolon-separated list; empty shows every file.
    Array<char> extensions_;
    Array<char> title_;
    Array<char> directory_;
    Array<char> name_;
    Array<char> chosen_;
    Listing listing_;

    DialogId native_ = kInvalidDialog;
    FileDialogState state_ = FileDialogState::Unknown;
    WidgetId dialog_;
    WidgetId where_;
    WidgetId list_;
    WidgetId name_field_;
    WidgetId accept_button_;
    WidgetId cancel_button_;
};

}  // namespace cy::ui

#endif  // CY_UI_PLATFORM_FILE_CHOOSER_H
