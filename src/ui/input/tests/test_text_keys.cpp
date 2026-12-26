// SPDX-License-Identifier: MIT
// The keys that edit a text field, from the raw key stream.

#include <cy/test/test.h>
#include <cy/ui/input/text_keys.h>

#include <initializer_list>
#include <string_view>

#include "../../toolkit/tests/fixture.h"

namespace {

using namespace cy;
using namespace cy::ui;
using input::Key;
using input::KeyEvent;
using input::KeyModifier;

[[nodiscard]] KeyEvent press(Key key, u32 keycode, std::initializer_list<KeyModifier> held = {},
                             Nanoseconds at = 0) {
    KeyEvent event;
    event.timestamp = at;
    event.key = key;
    event.keycode = keycode;
    event.pressed = true;
    for (const KeyModifier modifier : held) {
        event.modifiers = static_cast<u8>(event.modifiers | static_cast<u8>(modifier));
    }
    return event;
}

[[nodiscard]] input::TextEvent typed(std::string_view text, Nanoseconds at) {
    input::TextEvent event;
    event.timestamp = at;
    event.length = static_cast<u8>(text.copy(event.text, sizeof(event.text)));
    return event;
}

}  // namespace

CY_TEST_CASE("text keys: a shortcut is the letter on the player's layout, and AltGr is none") {
    // On a French keyboard the key where Q is on an American one types "a".
    CY_CHECK(text_edit_for(press(Key::Q, U'a', {KeyModifier::Control})).command ==
             TextCommand::SelectAll);
    CY_CHECK_FALSE(text_edit_for(press(Key::A, U'q', {KeyModifier::Control})).any());
    CY_CHECK(text_edit_for(press(Key::V, U'v', {KeyModifier::Super})).command ==
             TextCommand::Paste);
    CY_CHECK(
        text_edit_for(press(Key::Z, U'z', {KeyModifier::Control, KeyModifier::Shift})).command ==
        TextCommand::Redo);
    CY_CHECK_FALSE(
        text_edit_for(press(Key::V, U'v', {KeyModifier::Control, KeyModifier::Alt})).any());
    CY_CHECK_FALSE(text_edit_for(press(Key::V, U'v')).any());
    // Deleting forward has a code and no number, and letting a key go does nothing.
    CY_CHECK(text_edit_for(press(Key::Unknown, 0x7FU)).command == TextCommand::DeleteForward);
    KeyEvent released = press(Key::Backspace, 8U);
    released.pressed = false;
    CY_CHECK_FALSE(text_edit_for(released).any());
}

CY_TEST_CASE("text keys: a field is typed into and corrected in the order it happened") {
    toolkit_test::Kit kit;
    CY_REQUIRE(kit.started);
    const WidgetId field = kit.make(kNoElement, WidgetKind::TextField, "name");
    const input::TextEvent text[] = {typed("cat", 10), typed("r", 30)};
    KeyEvent again = press(Key::Backspace, 8U, {}, 50);
    again.repeat = true;
    const KeyEvent keys[] = {press(Key::Backspace, 8U, {}, 20)};
    // Nothing has the focus: nothing is taken, and nothing is edited.
    CY_CHECK_EQ(type_into(kit.toolkit, text, keys), 0U);
    CY_REQUIRE(kit.toolkit.focus(field).has_value());
    CY_CHECK_EQ(type_into(kit.toolkit, text, keys), 2U);
    CY_CHECK_EQ(kit.toolkit.text(field), "car");
    // Held down, it deletes once more for each repeat.
    const KeyEvent held[] = {press(Key::Backspace, 8U, {}, 40), again};
    CY_CHECK_EQ(type_into(kit.toolkit, {}, held), 0U);
    CY_CHECK_EQ(kit.toolkit.text(field), "c");
    // Select all, copy, and paste it twice.
    const KeyEvent copied[] = {press(Key::A, U'a', {KeyModifier::Control}, 60),
                               press(Key::C, U'c', {KeyModifier::Control}, 61),
                               press(Key::V, U'v', {KeyModifier::Control}, 62),
                               press(Key::V, U'v', {KeyModifier::Control}, 63)};
    (void)type_into(kit.toolkit, {}, copied);
    CY_CHECK_EQ(kit.toolkit.text(field), "cc");
}
