// SPDX-License-Identifier: MIT
#include <cy/ui/input/text_keys.h>

namespace cy::ui {
namespace {

using input::Key;
using input::KeyModifier;

/// Delete as a keycode: the engine numbers no key for it.
constexpr u32 kDelete = 0x7FU;

[[nodiscard]] TextCommand shortcut_for(u32 letter, bool shift) noexcept {
    switch (letter) {
        case U'a':
            return TextCommand::SelectAll;
        case U'c':
            return TextCommand::Copy;
        case U'x':
            return TextCommand::Cut;
        case U'v':
            return TextCommand::Paste;
        case U'z':
            return shift ? TextCommand::Redo : TextCommand::Undo;
        case U'y':
            return TextCommand::Redo;
        default:
            return TextCommand::Count;
    }
}

}  // namespace

TextEdit text_edit_for(const input::KeyEvent& event) noexcept {
    if (!event.pressed) {
        return {};
    }
    const bool shift = event.holds(KeyModifier::Shift);
    const bool alt = event.holds(KeyModifier::Alt);
    const bool shortcut = event.holds(KeyModifier::Control) || event.holds(KeyModifier::Super);
    switch (event.key) {
        case Key::Left:
            return {shortcut || alt ? TextCommand::MoveWordLeft : TextCommand::MoveLeft, shift};
        case Key::Right:
            return {shortcut || alt ? TextCommand::MoveWordRight : TextCommand::MoveRight, shift};
        case Key::Backspace:
            return {TextCommand::DeleteBackward, false};
        default:
            break;
    }
    if (event.keycode == kDelete) {
        return {TextCommand::DeleteForward, false};
    }
    // Control with Alt is AltGr on Windows, which types a character.
    return shortcut && !alt ? TextEdit{shortcut_for(event.keycode, shift), false} : TextEdit{};
}

u32 type_into(Toolkit& toolkit, Span<const input::TextEvent> text,
              Span<const input::KeyEvent> keys) noexcept {
    u32 taken = 0;
    usize key = 0;
    const auto edit_until = [&](Nanoseconds moment, bool all) {
        for (; key < keys.size() && (all || keys[key].timestamp < moment); ++key) {
            if (const TextEdit edit = text_edit_for(keys[key]); edit.any()) {
                (void)toolkit.edit(edit.command, edit.extend);
            }
        }
    };
    for (const input::TextEvent& event : text) {
        edit_until(event.timestamp, false);
        TextInput typed;
        typed.text = event.view();
        typed.composing = event.composing;
        typed.composition_caret = static_cast<u32>(typed.text.size());
        taken += toolkit.text_input(typed) ? 1U : 0U;
    }
    edit_until(0, true);
    return taken;
}

}  // namespace cy::ui
