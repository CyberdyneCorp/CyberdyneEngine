// SPDX-License-Identifier: MIT
#include <cy/core/assets/file.h>
#include <cy/ui/platform/file_chooser.h>

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace cy::ui {
namespace {

constexpr std::string_view kParent = "..";

[[nodiscard]] std::string_view view_of(const Array<char>& text) noexcept {
    return {text.data(), text.size()};
}

[[nodiscard]] Status assign(Array<char>& out, std::string_view text) noexcept {
    out.clear();
    return out.append(Span<const char>(text.data(), text.size()));
}

/// The entries' names compare as a person reads them, whatever case they were typed in.
[[nodiscard]] char lower(char letter) noexcept {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

[[nodiscard]] bool same_letters(std::string_view a, std::string_view b) noexcept {
    return std::ranges::equal(a, b, {}, lower, lower);
}

/// Null-terminated, for the calls that want it. Truncation would open another file, so a path that
/// does not fit is refused.
[[nodiscard]] Status terminated(std::string_view text, Array<char>& out) noexcept {
    if (Status copied = assign(out, text); !copied) {
        return copied;
    }
    return out.push_back('\0');
}

/// `directory` and `name` joined, in the platform's own separators.
[[nodiscard]] Status join(std::string_view directory, std::string_view name,
                          Array<char>& out) noexcept {
    const std::filesystem::path joined =
        std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(directory.data()),
                                                 directory.size())) /
        std::u8string_view(reinterpret_cast<const char8_t*>(name.data()), name.size());
    const std::u8string text = joined.lexically_normal().u8string();
    return assign(out, {reinterpret_cast<const char*>(text.data()), text.size()});
}

[[nodiscard]] const char* usual_title(FileDialogKind kind) noexcept {
    switch (kind) {
        case FileDialogKind::SaveFile:
            return "Save a file";
        case FileDialogKind::OpenFolder:
            return "Choose a folder";
        default:
            return "Open a file";
    }
}

}  // namespace

// --- The listing
// ----------------------------------------------------------------------------------

std::string_view FileChooser::Listing::name(u32 index) const noexcept {
    if (index >= entries.size()) {
        return {};
    }
    return {names.data() + entries[index].begin, entries[index].length};
}

Status FileChooser::Listing::add(std::string_view name, bool directory) noexcept {
    const Entry entry{static_cast<u32>(names.size()), static_cast<u32>(name.size()), directory};
    if (Status kept = names.append(Span<const char>(name.data(), name.size())); !kept) {
        return kept;
    }
    return entries.push_back(entry);
}

Status FileChooser::Listing::text(u32 index, Array<char>& out) const noexcept {
    const std::string_view shown = name(index);
    if (Status written = out.append(Span<const char>(shown.data(), shown.size())); !written) {
        return written;
    }
    return index < entries.size() && entries[index].directory ? out.push_back('/') : ok();
}

// --- Opening
// --------------------------------------------------------------------------------------

FileChooser::FileChooser(Allocator& allocator, DisplayServer& display, Toolkit& toolkit) noexcept
    : allocator_(&allocator),
      display_(&display),
      toolkit_(&toolkit),
      extensions_(allocator),
      title_(allocator),
      directory_(allocator),
      name_(allocator),
      chosen_(allocator),
      listing_(allocator) {}

FileChooser::~FileChooser() {
    close();
}

Status FileChooser::keep(const FileDialogDescription& description) noexcept {
    kind_ = description.kind;
    extensions_.clear();
    for (usize index = 0; index < description.filter_count; ++index) {
        const std::string_view each = description.filters[index].extensions;
        if (each == "*") {
            // One filter that shows everything makes the others say nothing.
            extensions_.clear();
            break;
        }
        Status kept = extensions_.append(Span<const char>(each.data(), each.size()));
        kept = kept ? extensions_.push_back(';') : kept;
        if (!kept) {
            return kept;
        }
    }
    if (Status kept =
            assign(title_, description.title != nullptr ? description.title : usual_title(kind_));
        !kept) {
        return kept;
    }
    // Where to open: the directory itself, or a file's, with its name suggested.
    std::error_code failed;
    std::filesystem::path where =
        description.location != nullptr
            ? std::filesystem::path(reinterpret_cast<const char8_t*>(description.location))
            : std::filesystem::path();
    where = std::filesystem::absolute(where.empty() ? std::filesystem::path(".") : where, failed)
                .lexically_normal();
    name_.clear();
    if (!std::filesystem::is_directory(where, failed)) {
        const std::u8string name = where.filename().u8string();
        if (Status kept = assign(name_, {reinterpret_cast<const char*>(name.data()), name.size()});
            !kept) {
            return kept;
        }
        where = where.parent_path();
    }
    const std::u8string text = where.u8string();
    return assign(directory_, {reinterpret_cast<const char*>(text.data()), text.size()});
}

Status FileChooser::open(const FileDialogDescription& description) noexcept {
    close();
    if (Status kept = keep(description); !kept) {
        return kept;
    }
    if (display_->has_feature(Feature::NativeFileDialog)) {
        if (const Expected<DialogId, Error> shown = display_->show_file_dialog(description)) {
            native_ = *shown;
            state_ = FileDialogState::Open;
            return ok();
        }
    }
    return open_own();
}

Status FileChooser::open_own() noexcept {
    Status opened = build_dialog();
    opened = opened ? list_directory() : opened;
    opened = opened ? toolkit_->open(dialog_) : opened;
    if (!opened) {
        close();
        return opened;
    }
    state_ = FileDialogState::Open;
    return ok();
}

Status FileChooser::build_dialog() noexcept {
    Status failed = ok();
    const auto make = [&](WidgetId parent, WidgetKind kind, std::string_view id,
                          std::string_view text) noexcept {
        WidgetDesc desc;
        desc.kind = kind;
        desc.id = id;
        desc.text = text;
        desc.title = text;
        const Expected<WidgetId, Error> made = toolkit_->create(parent, desc);
        if (!made && failed) {
            failed = make_unexpected(made.error());
        }
        return made ? *made : kNoElement;
    };
    dialog_ = make(kNoElement, WidgetKind::Dialog, "file-chooser", view_of(title_));
    if (!failed) {
        return failed;
    }
    where_ = make(dialog_, WidgetKind::Label, "file-chooser-directory", view_of(directory_));
    list_ = make(dialog_, WidgetKind::ListView, "file-chooser-list", {});
    if (kind_ == FileDialogKind::SaveFile) {
        name_field_ = make(dialog_, WidgetKind::TextField, "file-chooser-name", view_of(name_));
    }
    const WidgetId buttons = make(dialog_, WidgetKind::Row, "file-chooser-buttons", {});
    accept_button_ = make(buttons, WidgetKind::Button, "file-chooser-accept",
                          kind_ == FileDialogKind::SaveFile ? "Save" : "Open");
    cancel_button_ = make(buttons, WidgetKind::Button, "file-chooser-cancel", "Cancel");
    if (!failed) {
        return failed;
    }
    // A list has no height of its own to give a dialog that is sized by what it holds.
    if (Status sized = toolkit_->set_inline_style(list_, "width: 420; height: 260"); !sized) {
        return sized;
    }
    return toolkit_->set_list_source(list_, &listing_);
}

// --- The directory
// --------------------------------------------------------------------------------

/// What `enumerate` calls back with: folders on the first walk, files on the second.
struct FileChooser::Walk {
    FileChooser* chooser = nullptr;
    bool directories = false;
    Status added = ok();
};

bool FileChooser::shows(std::string_view name) const noexcept {
    std::string_view rest = view_of(extensions_);
    if (rest.empty()) {
        return true;
    }
    const usize dot = name.rfind('.');
    if (dot == std::string_view::npos) {
        return false;
    }
    const std::string_view extension = name.substr(dot + 1U);
    while (!rest.empty()) {
        const usize end = std::min(rest.find(';'), rest.size());
        if (same_letters(rest.substr(0, end), extension)) {
            return true;
        }
        rest.remove_prefix(std::min(end + 1U, rest.size()));
    }
    return false;
}

Status FileChooser::list_directory() noexcept {
    Array<char> path(*allocator_);
    if (Status named = terminated(directory(), path); !named) {
        return named;
    }
    listing_.entries.clear();
    listing_.names.clear();
    if (Status added = listing_.add(kParent, true); !added) {
        return added;
    }
    const auto visit = [](void* user, const assets::DirectoryEntry& entry) noexcept {
        auto& walk = *static_cast<Walk*>(user);
        const std::string_view name = entry.name;
        const bool wanted =
            entry.is_directory ? walk.directories : !walk.directories && walk.chooser->shows(name);
        // A dot in front is how a Unix desktop says "not for a person to see".
        if (wanted && !name.starts_with('.')) {
            walk.added = walk.chooser->listing_.add(name, entry.is_directory);
        }
        return walk.added.has_value();
    };
    for (const bool directories : {true, false}) {
        if (!directories && kind_ == FileDialogKind::OpenFolder) {
            break;
        }
        Walk walk{this, directories, ok()};
        if (Status walked = assets::fs::enumerate(path.data(), false, visit, &walk); !walked) {
            return walked;
        }
        if (!walk.added) {
            return walk.added;
        }
    }
    if (Status shown = toolkit_->set_text(where_, directory()); !shown) {
        return shown;
    }
    // Set again: the count changed, and the row that was selected is another file now.
    if (Status listed = toolkit_->set_list_source(list_, &listing_); !listed) {
        return listed;
    }
    if (Status first = toolkit_->set_selected(list_, 0); !first) {
        return first;
    }
    return toolkit_->set_scroll(list_, 0.0F);
}

Status FileChooser::enter(std::string_view name) noexcept {
    Array<char> next(*allocator_);
    Array<char> before(*allocator_);
    Status moved = join(directory(), name, next);
    moved = moved ? assign(before, directory()) : moved;
    moved = moved ? assign(directory_, view_of(next)) : moved;
    if (!moved) {
        return moved;
    }
    if (Status listed = list_directory(); !listed) {
        // A folder the player may not read: stay where they were.
        moved = assign(directory_, view_of(before));
        return moved ? list_directory() : moved;
    }
    return ok();
}

// --- Answering
// ------------------------------------------------------------------------------------

Status FileChooser::accept(std::string_view name) noexcept {
    if (Status joined = join(directory(), name, chosen_); !joined) {
        return joined;
    }
    state_ = FileDialogState::Accepted;
    return ok();
}

Status FileChooser::choose() noexcept {
    const u32 selected = toolkit_->selected(list_);
    const bool on_directory =
        selected < listing_.entries.size() && listing_.entries[selected].directory;
    if (kind_ == FileDialogKind::SaveFile) {
        const std::string_view typed = toolkit_->text(name_field_);
        // A name with a separator in it would write somewhere the dialog is not showing.
        return typed.empty() || typed.find_first_of("/\\") != std::string_view::npos
                   ? ok()
                   : accept(typed);
    }
    if (kind_ == FileDialogKind::OpenFolder) {
        // ".." chooses the folder shown, which is what a player who opened it means.
        return accept(selected == 0 ? std::string_view(".") : listing_.name(selected));
    }
    if (on_directory) {
        return enter(listing_.name(selected));
    }
    return selected < listing_.entries.size() ? accept(listing_.name(selected)) : ok();
}

Status FileChooser::read_events() noexcept {
    // Copied: what an event leads to makes and removes widgets, which raises events.
    Array<WidgetEvent> events(*allocator_);
    if (Status copied = events.append(toolkit_->events()); !copied) {
        return copied;
    }
    for (const WidgetEvent& event : events.span()) {
        if (state_ != FileDialogState::Open) {
            break;
        }
        Status handled = ok();
        if ((event.kind == WidgetEventKind::Closed && event.widget == dialog_) ||
            (event.kind == WidgetEventKind::Clicked && event.widget == cancel_button_)) {
            state_ = FileDialogState::Cancelled;
        } else if ((event.kind == WidgetEventKind::Clicked && event.widget == accept_button_) ||
                   (event.kind == WidgetEventKind::Submitted && event.widget == name_field_)) {
            handled = choose();
        } else if (event.kind == WidgetEventKind::Submitted && event.widget == list_) {
            // Enter on a folder opens it, in a dialog that chooses folders too.
            const bool folder =
                event.index < listing_.entries.size() && listing_.entries[event.index].directory;
            handled = folder ? enter(listing_.name(event.index)) : choose();
        } else if (event.kind == WidgetEventKind::Changed && event.widget == list_ &&
                   kind_ == FileDialogKind::SaveFile && event.index < listing_.entries.size() &&
                   !listing_.entries[event.index].directory) {
            handled = toolkit_->set_text(name_field_, listing_.name(event.index));
        }
        if (!handled) {
            return handled;
        }
    }
    return ok();
}

FileDialogState FileChooser::update() noexcept {
    if (state_ != FileDialogState::Open) {
        return state_;
    }
    if (native()) {
        state_ = display_->file_dialog_state(native_);
        if (state_ != FileDialogState::Failed) {
            return state_;
        }
        // The desktop said it could and then did not: no portal, no zenity.
        display_->close_file_dialog(native_);
        native_ = kInvalidDialog;
        if (!open_own()) {
            state_ = FileDialogState::Failed;
        }
        return state_;
    }
    if (!read_events()) {
        state_ = FileDialogState::Failed;
    }
    if (state_ != FileDialogState::Open) {
        remove_dialog();
    }
    return state_;
}

usize FileChooser::path_count() const noexcept {
    if (state_ != FileDialogState::Accepted) {
        return 0;
    }
    return native() ? display_->file_dialog_path_count(native_) : 1U;
}

std::string_view FileChooser::path(usize index) const noexcept {
    if (index >= path_count()) {
        return {};
    }
    return native() ? display_->file_dialog_path(native_, index) : view_of(chosen_);
}

void FileChooser::remove_dialog() noexcept {
    if (toolkit_->alive(dialog_)) {
        (void)toolkit_->set_list_source(list_, nullptr);
        (void)toolkit_->destroy(dialog_);
    }
    dialog_ = kNoElement;
    where_ = kNoElement;
    list_ = kNoElement;
    name_field_ = kNoElement;
    accept_button_ = kNoElement;
    cancel_button_ = kNoElement;
}

void FileChooser::close() noexcept {
    if (native()) {
        display_->close_file_dialog(native_);
        native_ = kInvalidDialog;
    }
    remove_dialog();
    state_ = FileDialogState::Unknown;
}

}  // namespace cy::ui
