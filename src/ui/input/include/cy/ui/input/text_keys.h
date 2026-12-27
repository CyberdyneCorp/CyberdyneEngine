// SPDX-License-Identifier: MIT
#ifndef CY_UI_INPUT_TEXT_KEYS_H
#define CY_UI_INPUT_TEXT_KEYS_H
// The keys that edit a text field: Backspace, Delete, the arrows, and the shortcuts for the
// clipboard and undo.
//
// Not UI actions, because they are not a game's to bind: they are the keys a player's own desktop
// edits text with, they repeat at the rate the player chose there, and a shortcut is the letter on
// the player's layout. So they are read from the input server's key stream, where all three are,
// and become `TextCommand`s. What is typed still comes from the text stream and never from a key.

#include <cy/servers/input/frame.h>
#include <cy/servers/input/raw.h>
#include <cy/ui/toolkit/toolkit.h>

namespace cy::ui {

struct TextEdit {
    TextCommand command = TextCommand::Count;
    /// Shift held: the selection grows instead of the caret moving.
    bool extend = false;

    [[nodiscard]] constexpr bool any() const noexcept { return command != TextCommand::Count; }
};

/// What `event` does to a text field, or nothing. Control and Command are both the shortcut key.
[[nodiscard]] TextEdit text_edit_for(const input::KeyEvent& event) noexcept;

/// Give the focused field everything typed and every editing key, in the order they happened.
/// Returns how many text events a field took.
u32 type_into(Toolkit& toolkit, Span<const input::TextEvent> text,
              Span<const input::KeyEvent> keys) noexcept;

}  // namespace cy::ui

#endif  // CY_UI_INPUT_TEXT_KEYS_H
