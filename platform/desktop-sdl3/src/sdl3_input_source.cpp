// The SDL3 input event source. Task 4.1.1. See sdl3_input_source.h for why this is an event watch.

#include <cy/platform/sdl3_event_injector.h>
#include <cy/platform/sdl3_input_source.h>

#include <SDL3/SDL.h>

#include <string_view>

namespace cy {
namespace {

using input::Control;
using input::DeviceKind;
using input::GamepadControl;
using input::Key;
using input::MouseControl;

/// SDL's physical scancode to the engine's key numbering.
///
/// SCANCODE, NOT KEYCODE, AND THE REASON IS PLAYABILITY. A scancode is the physical key; a keycode
/// is what the layout says it produces. Binding WASD to keycodes puts a French player's movement on
/// ZQSD-shaped nonsense, and binding them to scancodes puts it under the same four fingers on every
/// layout. Text is the other stream entirely — see `input-and-actions`' "Text entry is separate" —
/// so nothing is lost by ignoring the layout here.
[[nodiscard]] Key key_from_scancode(SDL_Scancode scancode) noexcept {
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) {
        return static_cast<Key>(static_cast<u16>(Key::A) +
                                static_cast<u16>(scancode - SDL_SCANCODE_A));
    }
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9) {
        return static_cast<Key>(static_cast<u16>(Key::Num1) +
                                static_cast<u16>(scancode - SDL_SCANCODE_1));
    }
    switch (scancode) {
        case SDL_SCANCODE_0:
            return Key::Num0;
        case SDL_SCANCODE_SPACE:
            return Key::Space;
        case SDL_SCANCODE_RETURN:
            return Key::Enter;
        case SDL_SCANCODE_ESCAPE:
            return Key::Escape;
        case SDL_SCANCODE_TAB:
            return Key::Tab;
        case SDL_SCANCODE_BACKSPACE:
            return Key::Backspace;
        case SDL_SCANCODE_LSHIFT:
            return Key::LeftShift;
        case SDL_SCANCODE_RSHIFT:
            return Key::RightShift;
        case SDL_SCANCODE_LCTRL:
            return Key::LeftControl;
        case SDL_SCANCODE_RCTRL:
            return Key::RightControl;
        case SDL_SCANCODE_LALT:
            return Key::LeftAlt;
        case SDL_SCANCODE_RALT:
            return Key::RightAlt;
        case SDL_SCANCODE_LEFT:
            return Key::Left;
        case SDL_SCANCODE_RIGHT:
            return Key::Right;
        case SDL_SCANCODE_UP:
            return Key::Up;
        case SDL_SCANCODE_DOWN:
            return Key::Down;
        case SDL_SCANCODE_F1:
            return Key::F1;
        case SDL_SCANCODE_F2:
            return Key::F2;
        case SDL_SCANCODE_F3:
            return Key::F3;
        case SDL_SCANCODE_F4:
            return Key::F4;
        case SDL_SCANCODE_F5:
            return Key::F5;
        case SDL_SCANCODE_F6:
            return Key::F6;
        case SDL_SCANCODE_F7:
            return Key::F7;
        case SDL_SCANCODE_F8:
            return Key::F8;
        case SDL_SCANCODE_F9:
            return Key::F9;
        case SDL_SCANCODE_F10:
            return Key::F10;
        case SDL_SCANCODE_F11:
            return Key::F11;
        case SDL_SCANCODE_F12:
            return Key::F12;
        default:
            return Key::Unknown;
    }
}

/// SDL's gamepad button to the engine's vendor-neutral numbering.
///
/// `South` rather than `A` or `Cross`: `input-and-actions` forbids gameplay depending on controller
/// button indices, and a name that means "the bottom face button" is the same on every pad.
[[nodiscard]] GamepadControl button_from_sdl(SDL_GamepadButton button) noexcept {
    switch (button) {
        case SDL_GAMEPAD_BUTTON_SOUTH:
            return GamepadControl::South;
        case SDL_GAMEPAD_BUTTON_EAST:
            return GamepadControl::East;
        case SDL_GAMEPAD_BUTTON_WEST:
            return GamepadControl::West;
        case SDL_GAMEPAD_BUTTON_NORTH:
            return GamepadControl::North;
        case SDL_GAMEPAD_BUTTON_BACK:
            return GamepadControl::Back;
        case SDL_GAMEPAD_BUTTON_GUIDE:
            return GamepadControl::Guide;
        case SDL_GAMEPAD_BUTTON_START:
            return GamepadControl::Start;
        case SDL_GAMEPAD_BUTTON_LEFT_STICK:
            return GamepadControl::LeftStick;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
            return GamepadControl::RightStick;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
            return GamepadControl::LeftShoulder;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
            return GamepadControl::RightShoulder;
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return GamepadControl::DpadUp;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return GamepadControl::DpadDown;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return GamepadControl::DpadLeft;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return GamepadControl::DpadRight;
        default:
            return GamepadControl::Unknown;
    }
}

[[nodiscard]] GamepadControl axis_from_sdl(SDL_GamepadAxis axis) noexcept {
    switch (axis) {
        case SDL_GAMEPAD_AXIS_LEFTX:
            return GamepadControl::LeftStickX;
        case SDL_GAMEPAD_AXIS_LEFTY:
            return GamepadControl::LeftStickY;
        case SDL_GAMEPAD_AXIS_RIGHTX:
            return GamepadControl::RightStickX;
        case SDL_GAMEPAD_AXIS_RIGHTY:
            return GamepadControl::RightStickY;
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
            return GamepadControl::LeftTrigger;
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
            return GamepadControl::RightTrigger;
        default:
            return GamepadControl::Unknown;
    }
}

/// An SDL axis is an `int16`; a trigger uses only the positive half.
///
/// The asymmetry of the signed range is handled rather than ignored: dividing by 32767 lets -32768
/// produce -1.00003, and a value outside [-1, 1] arriving at a dead zone that rescales by
/// `(v - t) / (1 - t)` comes out above 1 as well. Clamping here is one comparison and removes the
/// whole class.
[[nodiscard]] f32 axis_value(i16 raw, bool trigger) noexcept {
    if (trigger) {
        return static_cast<f32>(raw) / 32767.0F;
    }
    const f32 scaled = static_cast<f32>(raw) / 32767.0F;
    return scaled < -1.0F ? -1.0F : scaled;
}

/// SDL's Y axis grows downward for sticks. The engine's two-dimensional actions grow upward, so
/// "push the stick forward" and "press W" produce the same sign — which is the whole point of an
/// action being device-independent.
[[nodiscard]] bool axis_is_inverted(SDL_GamepadAxis axis) noexcept {
    return axis == SDL_GAMEPAD_AXIS_LEFTY || axis == SDL_GAMEPAD_AXIS_RIGHTY;
}

/// A key, a pointer or a text event: what a script pushes itself. A script's gamepad is a virtual
/// device whose events SDL makes at the pump, so a gamepad is told by its device instead.
[[nodiscard]] bool is_hand_event(u32 type) noexcept {
    return (type >= SDL_EVENT_KEY_DOWN && type <= SDL_EVENT_TEXT_INPUT) ||
           (type >= SDL_EVENT_MOUSE_MOTION && type <= SDL_EVENT_MOUSE_WHEEL) ||
           (type >= SDL_EVENT_FINGER_DOWN && type <= SDL_EVENT_FINGER_CANCELED) ||
           (type >= SDL_EVENT_PINCH_BEGIN && type <= SDL_EVENT_PINCH_END) ||
           (type >= SDL_EVENT_PEN_PROXIMITY_IN && type <= SDL_EVENT_PEN_AXIS);
}

[[nodiscard]] u8 modifiers_from_sdl(SDL_Keymod held) noexcept {
    using input::KeyModifier;
    const struct {
        SDL_Keymod sdl;
        KeyModifier modifier;
    } table[] = {{SDL_KMOD_SHIFT, KeyModifier::Shift},   {SDL_KMOD_CTRL, KeyModifier::Control},
                 {SDL_KMOD_ALT, KeyModifier::Alt},       {SDL_KMOD_GUI, KeyModifier::Super},
                 {SDL_KMOD_CAPS, KeyModifier::CapsLock}, {SDL_KMOD_NUM, KeyModifier::NumLock}};
    u32 modifiers = 0;
    for (const auto& row : table) {
        modifiers |= (held & row.sdl) != 0 ? static_cast<u32>(row.modifier) : 0U;
    }
    return static_cast<u8>(modifiers);
}

/// SDL's keycode for a character is its code point; every other key has a bit above them set.
[[nodiscard]] u32 character_of(SDL_Keycode keycode) noexcept {
    return (keycode & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK)) == 0 ? keycode : 0U;
}

[[nodiscard]] input::ContactPhase finger_phase(u32 type) noexcept {
    switch (type) {
        case SDL_EVENT_FINGER_DOWN:
            return input::ContactPhase::Began;
        case SDL_EVENT_FINGER_UP:
            return input::ContactPhase::Ended;
        case SDL_EVENT_FINGER_CANCELED:
            return input::ContactPhase::Cancelled;
        default:
            return input::ContactPhase::Moved;
    }
}

[[nodiscard]] bool is_over(input::ContactPhase phase) noexcept {
    return phase == input::ContactPhase::Ended || phase == input::ContactPhase::Cancelled;
}

/// The trampoline. SDL takes a plain function pointer with its own signature, and
/// sdl3_input_source.h may not name `SDL_Event` — so the type-correct function is here and it
/// forwards to the class. Casting the member's `void*` signature to `SDL_EventFilter` instead would
/// be a call through an incompatible function pointer type, which is undefined even where it
/// happens to work.
bool SDLCALL event_watch(void* userdata, SDL_Event* event) {
    return Sdl3InputSource::watch(userdata, event);
}

}  // namespace

Sdl3InputSource::~Sdl3InputSource() {
    detach();
}

Status Sdl3InputSource::attach(input::InputServer& server) noexcept {
    if (server_ != nullptr) {
        return ok();
    }
    if (SDL_WasInit(SDL_INIT_EVENTS) == 0u) {
        return fail(ErrorCode::Unavailable,
                    "SDL3 input: the event subsystem is not initialised; bring the display server "
                    "up first, or call SDL_InitSubSystem(SDL_INIT_EVENTS)");
    }
    // Gamepads are their own subsystem and are optional: a machine with none is ordinary, and a
    // dedicated server has neither. Failing here would make "no controller" a startup error.
    if (SDL_WasInit(SDL_INIT_GAMEPAD) == 0u) {
        (void)SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    }

    input::DeviceDescription keyboard;
    keyboard.kind = DeviceKind::Keyboard;
    keyboard.hardware_id = Name::intern("sdl3/keyboard");
    keyboard.display_name = keyboard.hardware_id;
    keyboard.capabilities = static_cast<u16>(input::DeviceCapability::TextInput);
    auto connected_keyboard = server.devices().connect(keyboard, 0);
    if (!connected_keyboard) {
        return make_unexpected(connected_keyboard.error());
    }

    input::DeviceDescription mouse;
    mouse.kind = DeviceKind::Mouse;
    mouse.hardware_id = Name::intern("sdl3/mouse");
    mouse.display_name = mouse.hardware_id;
    auto connected_mouse = server.devices().connect(mouse, 0);
    if (!connected_mouse) {
        return make_unexpected(connected_mouse.error());
    }

    if (!SDL_AddEventWatch(&event_watch, this)) {
        return fail(ErrorCode::Unavailable, "SDL3 input: SDL_AddEventWatch failed");
    }
    keyboard_ = *connected_keyboard;
    mouse_ = *connected_mouse;
    server_ = &server;

    // Gamepads already plugged in when we attached. SDL only sends ADDED for ones that arrive
    // afterwards, so without this a controller connected before start-up is invisible — a bug that
    // reproduces on every machine except the developer's, who plugs theirs in while the game runs.
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids != nullptr) {
        for (int index = 0; index < count; ++index) {
            open_gamepad(static_cast<u32>(ids[index]), 0);
        }
        SDL_free(ids);
    }
    return ok();
}

void Sdl3InputSource::detach() noexcept {
    if (server_ == nullptr) {
        return;
    }
    SDL_RemoveEventWatch(&event_watch, this);
    for (u32 index = 0; index < gamepad_count_; ++index) {
        if (gamepads_[index].handle != nullptr) {
            SDL_CloseGamepad(static_cast<SDL_Gamepad*>(gamepads_[index].handle));
        }
    }
    gamepad_count_ = 0;
    touch_ = {};
    pen_ = {};
    pen_state_ = {};
    pen_down_ = false;
    primary_down_ = false;
    server_ = nullptr;
}

input::DeviceId Sdl3InputSource::gamepad(u32 instance_id) const noexcept {
    for (u32 index = 0; index < gamepad_count_; ++index) {
        if (gamepads_[index].instance_id == instance_id) {
            return gamepads_[index].device;
        }
    }
    return input::DeviceId{};
}

bool Sdl3InputSource::watch(void* userdata, void* sdl_event) noexcept {
    static_cast<Sdl3InputSource*>(userdata)->on_event(sdl_event);
    // True: the event stays in the queue. This source observes; the display server still pumps.
    return true;
}

void Sdl3InputSource::forward(input::DeviceId device, Control control, f32 value,
                              Nanoseconds timestamp) noexcept {
    if (!control.is_valid() || control.code == 0) {
        ++ignored_;
        return;
    }
    input::DeviceEvent event;
    event.timestamp = timestamp;
    event.device = device;
    event.control = control;
    event.value = value;
    event.source = input::EventSource::Physical;
    server_->submit(event);
    ++forwarded_;
}

void Sdl3InputSource::forward_text(const char* text, bool composing,
                                   Nanoseconds timestamp) noexcept {
    const std::string_view utf8 = text != nullptr ? std::string_view(text) : std::string_view();
    // An empty composition is the input method saying it has nothing provisional left — the
    // candidate window closed, or the composition was committed and a TEXT_INPUT follows. It is
    // delivered, so a field clears its inline preview; an empty commit carries nothing and is not.
    if (utf8.empty() && !composing) {
        ++ignored_;
        return;
    }
    usize offset = 0;
    do {
        input::TextEvent event;
        event.timestamp = timestamp;
        event.user = text_user_;
        event.composing = composing;
        const usize length = input::utf8_prefix(utf8.substr(offset), sizeof(event.text));
        for (usize index = 0; index < length; ++index) {
            event.text[index] = utf8[offset + index];
        }
        event.length = static_cast<u8>(length);
        server_->submit_text(event);
        ++text_events_;
        offset += length;
        // A COMMIT LONGER THAN ONE EVENT IS SPLIT, never truncated: a pasted sentence arrives
        // whole, in order, at code point boundaries. A composition is provisional and is replaced
        // by the next one, so only its first event's worth is shown — the field would otherwise
        // append the tail of one preview to the head of the next.
    } while (!composing && offset < utf8.size());
}

void Sdl3InputSource::forward_key(const void* sdl_event, Nanoseconds timestamp) noexcept {
    const SDL_KeyboardEvent& key = static_cast<const SDL_Event*>(sdl_event)->key;
    input::KeyEvent event;
    event.timestamp = timestamp;
    event.device = keyboard_;
    event.key = key_from_scancode(key.scancode);
    event.keycode = character_of(key.key);
    event.modifiers = modifiers_from_sdl(key.mod);
    event.pressed = key.down;
    event.repeat = key.repeat;
    server_->submit_key(event);
}

bool Sdl3InputSource::connect_contact_device(input::DeviceId& device, const char* name,
                                             Nanoseconds timestamp) noexcept {
    if (!device.is_null()) {
        return true;
    }
    // On the first contact, not in attach(): SDL lists no touchscreen until it is touched on some
    // platforms, and a device nobody has is one a menu would offer.
    input::DeviceDescription description;
    description.kind = DeviceKind::Touch;
    description.hardware_id = Name::intern(name);
    description.display_name = description.hardware_id;
    const auto connected = server_->devices().connect(description, timestamp);
    if (connected) {
        device = *connected;
    }
    return connected.has_value();
}

void Sdl3InputSource::forward_contact(const input::ContactEvent& contact, bool bindable) noexcept {
    using input::TouchControl;
    server_->submit_contact(contact);
    if (!bindable) {
        return;
    }
    const auto send = [&](TouchControl control, f32 value) {
        forward(contact.device, input::touch_control(control), value, contact.timestamp);
    };
    send(TouchControl::PositionX, contact.x);
    send(TouchControl::PositionY, contact.y);
    send(TouchControl::Pressure, contact.pressure);
    if (contact.phase == input::ContactPhase::Began) {
        send(TouchControl::Primary, 1.0F);
    } else if (is_over(contact.phase)) {
        send(TouchControl::Primary, 0.0F);
    }
}

void Sdl3InputSource::forward_finger(const void* sdl_event, Nanoseconds timestamp) noexcept {
    const SDL_TouchFingerEvent& finger = static_cast<const SDL_Event*>(sdl_event)->tfinger;
    if (!connect_contact_device(touch_, "sdl3/touch", timestamp)) {
        ++ignored_;
        return;
    }
    input::ContactEvent contact;
    contact.timestamp = timestamp;
    contact.device = touch_;
    contact.contact = static_cast<u64>(finger.fingerID);
    contact.phase = finger_phase(finger.type);
    contact.pressure = is_over(contact.phase) ? 0.0F : finger.pressure;
    // SDL gives a finger as a part of its window, which the mapping's units are pixels of. Over no
    // window it stays a part.
    contact.x = finger.x;
    contact.y = finger.y;
    int width = 0;
    int height = 0;
    if (SDL_GetWindowSize(SDL_GetWindowFromID(finger.windowID), &width, &height)) {
        contact.x = mapping_.x(finger.x * static_cast<f32>(width));
        contact.y = mapping_.y(finger.y * static_cast<f32>(height));
    }
    if (contact.phase == input::ContactPhase::Began && !primary_down_) {
        primary_down_ = true;
        primary_finger_ = contact.contact;
    }
    const bool primary = primary_down_ && primary_finger_ == contact.contact;
    forward_contact(contact, primary);
    if (primary && is_over(contact.phase)) {
        primary_down_ = false;
    }
}

void Sdl3InputSource::forward_pen(const void* sdl_event, Nanoseconds timestamp) noexcept {
    using input::ContactPhase;
    const auto& event = *static_cast<const SDL_Event*>(sdl_event);
    if (!connect_contact_device(pen_, "sdl3/pen", timestamp)) {
        ++ignored_;
        return;
    }
    input::ContactEvent& pen = pen_state_;
    pen.timestamp = timestamp;
    pen.device = pen_;
    pen.pen = true;
    pen.phase = pen_down_ ? ContactPhase::Moved : ContactPhase::Hovering;
    // `which` and the position are at the same place in none of SDL's pen structures.
    switch (event.type) {
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP:
            pen.contact = event.ptouch.which;
            pen.x = mapping_.x(event.ptouch.x);
            pen.y = mapping_.y(event.ptouch.y);
            pen_down_ = event.ptouch.down;
            pen.phase = pen_down_ ? ContactPhase::Began : ContactPhase::Ended;
            break;
        case SDL_EVENT_PEN_MOTION:
            pen.contact = event.pmotion.which;
            pen.x = mapping_.x(event.pmotion.x);
            pen.y = mapping_.y(event.pmotion.y);
            break;
        case SDL_EVENT_PEN_AXIS:
            pen.contact = event.paxis.which;
            if (event.paxis.axis == SDL_PEN_AXIS_PRESSURE) {
                pen.pressure = event.paxis.value;
            } else if (event.paxis.axis == SDL_PEN_AXIS_XTILT) {
                pen.tilt_x = event.paxis.value;
            } else if (event.paxis.axis == SDL_PEN_AXIS_YTILT) {
                pen.tilt_y = event.paxis.value;
            }
            break;
        default:
            // Taken away. One lifted first was over already, and says nothing more.
            if (!pen_down_) {
                return;
            }
            pen_down_ = false;
            pen.phase = ContactPhase::Cancelled;
            break;
    }
    if (is_over(pen.phase)) {
        pen.pressure = 0.0F;
    }
    forward_contact(pen, true);
}

void Sdl3InputSource::forward_pinch(const void* sdl_event, Nanoseconds timestamp) noexcept {
    const SDL_PinchFingerEvent& pinch = static_cast<const SDL_Event*>(sdl_event)->pinch;
    input::PinchEvent event;
    event.timestamp = timestamp;
    event.phase = input::GesturePhase::Changed;
    if (pinch.type == SDL_EVENT_PINCH_BEGIN) {
        event.phase = input::GesturePhase::Began;
    } else if (pinch.type == SDL_EVENT_PINCH_END) {
        event.phase = input::GesturePhase::Ended;
    }
    // SDL sets a scale on updates alone.
    event.scale = event.phase == input::GesturePhase::Changed ? pinch.scale : 1.0F;
    server_->submit_pinch(event);
}

void Sdl3InputSource::open_gamepad(u32 instance_id, Nanoseconds timestamp) noexcept {
    if (gamepad_count_ == kMaxGamepads || !gamepad(instance_id).is_null()) {
        return;
    }
    if (script_only_ && !SDL_IsJoystickVirtual(static_cast<SDL_JoystickID>(instance_id))) {
        return;
    }
    SDL_Gamepad* handle = SDL_OpenGamepad(static_cast<SDL_JoystickID>(instance_id));
    if (handle == nullptr) {
        return;
    }
    input::DeviceDescription description;
    description.kind = DeviceKind::Gamepad;
    // The controller's own GUID, which is what makes reconnection restore the pairing — see
    // device.h. It survives unplugging; the instance id does not.
    char guid[33] = {};
    const SDL_GUID id = SDL_GetJoystickGUIDForID(static_cast<SDL_JoystickID>(instance_id));
    SDL_GUIDToString(id, guid, sizeof(guid));
    description.hardware_id = Name::intern(guid);
    const char* name = SDL_GetGamepadName(handle);
    description.display_name = Name::intern(name != nullptr ? name : "gamepad");
    description.capabilities = static_cast<u16>(input::DeviceCapability::Rumble);

    auto connected = server_->devices().connect(description, timestamp);
    if (!connected) {
        SDL_CloseGamepad(handle);
        return;
    }
    gamepads_[gamepad_count_] = GamepadSlot{instance_id, handle, *connected};
    ++gamepad_count_;
}

void Sdl3InputSource::close_gamepad(u32 instance_id, Nanoseconds timestamp) noexcept {
    for (u32 index = 0; index < gamepad_count_; ++index) {
        if (gamepads_[index].instance_id != instance_id) {
            continue;
        }
        server_->devices().disconnect(gamepads_[index].device, timestamp);
        if (gamepads_[index].handle != nullptr) {
            SDL_CloseGamepad(static_cast<SDL_Gamepad*>(gamepads_[index].handle));
        }
        for (u32 shift = index + 1; shift < gamepad_count_; ++shift) {
            gamepads_[shift - 1] = gamepads_[shift];
        }
        --gamepad_count_;
        return;
    }
}

void Sdl3InputSource::on_event(const void* sdl_event) noexcept {
    const auto& event = *static_cast<const SDL_Event*>(sdl_event);
    // SDL3 stamps every event in nanoseconds, at the moment it was observed. Carried through
    // unchanged — `input-and-actions` requires the observation time, not the processing time.
    const auto timestamp = static_cast<Nanoseconds>(event.common.timestamp);

    if (script_only_ && is_hand_event(event.type) && !Sdl3EventInjector::pushing()) {
        ++turned_away_;
        return;
    }

    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            forward_key(sdl_event, timestamp);
            if (event.key.repeat) {
                // A repeat is not a transition: the key never came up. Forwarding it would report a
                // press the player did not make. Repetition is `TriggerKind::Pulse`'s job, on the
                // game's own terms and at the game's own rate.
                ++ignored_;
                return;
            }
            const Key key = key_from_scancode(event.key.scancode);
            forward(keyboard_, input::key_control(key),
                    event.type == SDL_EVENT_KEY_DOWN ? 1.0F : 0.0F, timestamp);
            return;
        }

        case SDL_EVENT_MOUSE_MOTION:
            // Deltas and the absolute position are separate controls, because they are separate
            // interpretations: `xrel` is a displacement that must never be scaled by frame time,
            // and `x` is a position. See `Interpretation` in types.h.
            // Both are in the view's units: `mapping_` is the window-to-view conversion, the
            // identity unless a host scales its view into the window.
            forward(mouse_, input::mouse_control(MouseControl::MoveX),
                    event.motion.xrel * mapping_.scale_x, timestamp);
            forward(mouse_, input::mouse_control(MouseControl::MoveY),
                    -event.motion.yrel * mapping_.scale_y, timestamp);
            forward(mouse_, input::mouse_control(MouseControl::PositionX),
                    mapping_.x(event.motion.x), timestamp);
            forward(mouse_, input::mouse_control(MouseControl::PositionY),
                    mapping_.y(event.motion.y), timestamp);
            return;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            MouseControl control = MouseControl::Unknown;
            switch (event.button.button) {
                case SDL_BUTTON_LEFT:
                    control = MouseControl::Left;
                    break;
                case SDL_BUTTON_RIGHT:
                    control = MouseControl::Right;
                    break;
                case SDL_BUTTON_MIDDLE:
                    control = MouseControl::Middle;
                    break;
                case SDL_BUTTON_X1:
                    control = MouseControl::Extra1;
                    break;
                case SDL_BUTTON_X2:
                    control = MouseControl::Extra2;
                    break;
                default:
                    break;
            }
            forward(mouse_, input::mouse_control(control),
                    event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? 1.0F : 0.0F, timestamp);
            return;
        }

        case SDL_EVENT_MOUSE_WHEEL:
            forward(mouse_, input::mouse_control(MouseControl::Wheel), event.wheel.y, timestamp);
            forward(mouse_, input::mouse_control(MouseControl::WheelX), event.wheel.x, timestamp);
            return;

        case SDL_EVENT_GAMEPAD_ADDED:
            open_gamepad(static_cast<u32>(event.gdevice.which), timestamp);
            return;

        case SDL_EVENT_GAMEPAD_REMOVED:
            close_gamepad(static_cast<u32>(event.gdevice.which), timestamp);
            return;

        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            const input::DeviceId device = gamepad(static_cast<u32>(event.gbutton.which));
            if (device.is_null()) {
                ++ignored_;
                return;
            }
            forward(device,
                    input::gamepad_control(
                        button_from_sdl(static_cast<SDL_GamepadButton>(event.gbutton.button))),
                    event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? 1.0F : 0.0F, timestamp);
            return;
        }

        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const input::DeviceId device = gamepad(static_cast<u32>(event.gaxis.which));
            if (device.is_null()) {
                ++ignored_;
                return;
            }
            const auto axis = static_cast<SDL_GamepadAxis>(event.gaxis.axis);
            const bool trigger =
                axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
            f32 value = axis_value(event.gaxis.value, trigger);
            if (axis_is_inverted(axis)) {
                value = -value;
            }
            forward(device, input::gamepad_control(axis_from_sdl(axis)), value, timestamp);
            return;
        }

        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_CANCELED:
            forward_finger(sdl_event, timestamp);
            return;

        case SDL_EVENT_PEN_PROXIMITY_OUT:
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP:
        case SDL_EVENT_PEN_MOTION:
        case SDL_EVENT_PEN_AXIS:
            forward_pen(sdl_event, timestamp);
            return;

        case SDL_EVENT_PINCH_BEGIN:
        case SDL_EVENT_PINCH_UPDATE:
        case SDL_EVENT_PINCH_END:
            forward_pinch(sdl_event, timestamp);
            return;

        case SDL_EVENT_TEXT_EDITING:
            forward_text(event.edit.text, true, timestamp);
            return;

        case SDL_EVENT_TEXT_INPUT:
            forward_text(event.text.text, false, timestamp);
            return;

        default:
            // Window events, quit, everything else: not this source's. Counted so that "the
            // platform produced nothing" is distinguishable from "this source ignored it".
            ++ignored_;
            return;
    }
}

}  // namespace cy

// --- The translations, for the event injector ----------------------------------------------------
//
// `Sdl3EventInjector` runs them backwards, so an injected key reaches the input server as the same
// `Key` a person's press of it would: one table, read both ways.

#include "sdl3_controls.h"

namespace cy::sdl3 {

input::Key key_of_scancode(int scancode) noexcept {
    return key_from_scancode(static_cast<SDL_Scancode>(scancode));
}

input::GamepadControl control_of_gamepad_button(int button) noexcept {
    return button_from_sdl(static_cast<SDL_GamepadButton>(button));
}

input::GamepadControl control_of_gamepad_axis(int axis) noexcept {
    return axis_from_sdl(static_cast<SDL_GamepadAxis>(axis));
}

}  // namespace cy::sdl3
