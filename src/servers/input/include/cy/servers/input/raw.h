// SPDX-License-Identifier: MIT
#pragma once
// What a device says that is not a control moving.
//
// `core-platform-abstraction` ("Input") lists event types an action never needs and an interface
// does: a key's layout-dependent code with its modifiers and repeats, every finger on a screen with
// its own identity, a pen's tilt, a pinch. None fits `DeviceEvent`, which is one control taking one
// value, and which a replay records; so they are streams beside it, as `TextEvent` is.
//
// AN ACTION NEVER READS THESE. A key also arrives as its transition, and the first finger and the
// pen as `TouchControl`s: that is what bindings, ticks and replays are made of. A reader of these
// is a text field, a map pinched to zoom, a drawing surface.
//
// The host clears them each frame, with `InputServer::clear_raw()`. A host that never does keeps
// the oldest `kMaxRawEvents` of each and counts the rest.

#include <cy/core/base/types.h>
#include <cy/servers/input/event.h>
#include <cy/servers/input/types.h>

namespace cy::input {

inline constexpr usize kMaxRawEvents = 512;

enum class KeyModifier : u8 {
    None = 0,
    Shift = 1U << 0U,
    Control = 1U << 1U,
    Alt = 1U << 2U,
    /// The Windows key, or Command.
    Super = 1U << 3U,
    CapsLock = 1U << 4U,
    NumLock = 1U << 5U,
};

struct KeyEvent {
    Nanoseconds timestamp = 0;
    DeviceId device;
    /// Where the key is, whatever the layout: what a binding names. `Unknown` for a key the engine
    /// does not number, whose `keycode` still says what it types.
    Key key = Key::Unknown;
    /// What the key means on the player's layout, unshifted, as a Unicode code point: U+0061 for
    /// the key marked A, wherever it is. Zero for a key that is no character, an arrow or a
    /// function key.
    u32 keycode = 0;
    /// `KeyModifier`s held.
    u8 modifiers = 0;
    bool pressed = false;
    /// The platform repeating a key held down, at the rate its owner chose. A repeat is not a
    /// transition, and no `DeviceEvent` accompanies it.
    bool repeat = false;

    [[nodiscard]] constexpr bool holds(KeyModifier modifier) const noexcept {
        return (modifiers & static_cast<u8>(modifier)) != 0;
    }
};

enum class ContactPhase : u8 {
    Began = 0,
    Moved,
    Ended,
    /// The platform took the contact away: a palm, or a gesture of its own.
    Cancelled,
    /// A pen near the surface and not on it.
    Hovering,
};

/// One finger or one pen, once each time it changes.
struct ContactEvent {
    Nanoseconds timestamp = 0;
    DeviceId device;
    /// The same from `Began` to `Ended`, and of no other contact between them.
    u64 contact = 0;
    ContactPhase phase = ContactPhase::Began;
    bool pen = false;
    /// In the view's units, as `MouseControl::PositionX` is.
    f32 x = 0.0F;
    f32 y = 0.0F;
    /// [0, 1].
    f32 pressure = 0.0F;
    /// A pen's lean from upright in degrees, right and towards the player positive.
    f32 tilt_x = 0.0F;
    f32 tilt_y = 0.0F;
};

enum class GesturePhase : u8 {
    Began = 0,
    Changed,
    Ended,
};

/// Two fingers spreading or closing, where the platform recognises it.
struct PinchEvent {
    Nanoseconds timestamp = 0;
    GesturePhase phase = GesturePhase::Began;
    /// Since the event before: over one is spreading.
    f32 scale = 1.0F;
};

}  // namespace cy::input
