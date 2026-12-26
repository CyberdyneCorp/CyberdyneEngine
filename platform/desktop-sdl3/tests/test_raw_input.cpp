// SPDX-License-Identifier: MIT
// The rest of what `core-platform-abstraction` ("Input") lists, by real SDL events: keycodes,
// modifiers and repeats, fingers, a pen, a pinch, a pad that comes back, and an event that is read
// late. test_input_source.cpp says why this needs no display.

#include <SDL3/SDL.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/platform/sdl3_input_source.h>
#include <cy/servers/input/raw.h>
#include <cy/test/test.h>

#include <string>
#include <utility>

namespace {

using cy::f32;
using cy::u32;
using cy::u64;
using cy::usize;
using namespace cy::input;

struct Fixture {
    Fixture() : server(cy::system_allocator(cy::MemoryDomain::World)) {
        CY_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
        InputServerConfig config;
        config.event_capacity = 64;
        config.users = 2;
        CY_REQUIRE(server.configure(config).has_value());
        CY_REQUIRE(server.initialize().has_value());
        CY_REQUIRE(source.attach(server).has_value());
    }
    ~Fixture() {
        source.detach();
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
    }
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    /// The last value `control` was given, or -1 for none.
    [[nodiscard]] f32 last(DeviceId device, Control control) const {
        f32 value = -1.0F;
        for (usize index = 0; index < server.pending().size(); ++index) {
            const DeviceEvent& event = server.pending()[index];
            if (event.device == device && event.control == control) {
                value = event.value;
            }
        }
        return value;
    }

    InputServer server;
    cy::Sdl3InputSource source;
};

void push_finger(Uint32 type, SDL_FingerID finger, f32 x, f32 y, u64 at) {
    SDL_Event event{};
    event.type = type;
    event.tfinger.timestamp = at;
    event.tfinger.touchID = 1;
    event.tfinger.fingerID = finger;
    event.tfinger.x = x;
    event.tfinger.y = y;
    event.tfinger.pressure = 0.5F;
    CY_REQUIRE(SDL_PushEvent(&event));
}

/// A virtual pad with an identity of its own, and one button.
[[nodiscard]] SDL_JoystickID attach_pad() {
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.vendor_id = 0x1209;
    description.product_id = 0xCADE;
    description.nbuttons = 4;
    description.naxes = 2;
    description.name = "Database Pad";
    const SDL_JoystickID joystick = SDL_AttachVirtualJoystick(&description);
    CY_REQUIRE(joystick != 0);
    return joystick;
}

}  // namespace

CY_TEST_CASE("sdl3 input: a key carries its layout's character, its modifiers and its repeats") {
    Fixture fixture;
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.timestamp = 100;
    // Where Q is on an American keyboard, and marked A on a French one.
    event.key.scancode = SDL_SCANCODE_Q;
    event.key.key = SDLK_A;
    event.key.mod = SDL_KMOD_LCTRL | SDL_KMOD_RSHIFT;
    event.key.down = true;
    CY_REQUIRE(SDL_PushEvent(&event));
    event.key.timestamp = 200;
    event.key.repeat = true;
    CY_REQUIRE(SDL_PushEvent(&event));
    event.key = {};
    event.type = SDL_EVENT_KEY_UP;
    event.key.timestamp = 300;
    event.key.scancode = SDL_SCANCODE_LEFT;
    event.key.key = SDLK_LEFT;
    CY_REQUIRE(SDL_PushEvent(&event));

    const auto& keys = fixture.server.keys();
    CY_REQUIRE_EQ(keys.size(), 3U);
    CY_CHECK(keys[0].key == Key::Q);
    CY_CHECK_EQ(keys[0].keycode, u32{'a'});
    CY_CHECK(keys[0].holds(KeyModifier::Control));
    CY_CHECK(keys[0].holds(KeyModifier::Shift));
    CY_CHECK_FALSE(keys[0].holds(KeyModifier::Alt));
    CY_CHECK_FALSE(keys[0].repeat);
    CY_CHECK(keys[1].repeat);
    CY_CHECK_EQ(keys[1].timestamp, 200U);
    CY_CHECK_FALSE(keys[2].pressed);
    CY_CHECK_EQ(keys[2].keycode, 0U);
    // The repeat is no transition: one down and one up are what an action sees.
    CY_CHECK_EQ(fixture.server.pending().size(), 2U);
    fixture.server.clear_raw();
    CY_CHECK(fixture.server.keys().empty());
}

CY_TEST_CASE("sdl3 input: composed text is not the keys that composed it") {
    Fixture fixture;
    // A compose key, a quote and an E: three keys, one character.
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.down = true;
    for (const SDL_Scancode scancode :
         {SDL_SCANCODE_RALT, SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_E}) {
        event.key.scancode = scancode;
        event.key.timestamp += 10;
        CY_REQUIRE(SDL_PushEvent(&event));
    }
    SDL_Event text{};
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.timestamp = 40;
    text.text.text = "\xC3\xA9";
    CY_REQUIRE(SDL_PushEvent(&text));
    CY_REQUIRE_EQ(fixture.server.text().size(), 1U);
    CY_CHECK_EQ(fixture.server.text()[0].view(), "\xC3\xA9");
    CY_CHECK_FALSE(fixture.server.text()[0].composing);
    CY_CHECK_EQ(fixture.server.keys().size(), 3U);
}

CY_TEST_CASE("sdl3 input: each finger has its own identity, and the first is the one bound") {
    Fixture fixture;
    CY_CHECK(fixture.source.touch().is_null());
    push_finger(SDL_EVENT_FINGER_DOWN, 11, 0.25F, 0.5F, 10);
    push_finger(SDL_EVENT_FINGER_DOWN, 22, 0.75F, 0.5F, 20);
    push_finger(SDL_EVENT_FINGER_MOTION, 22, 0.8F, 0.6F, 30);
    push_finger(SDL_EVENT_FINGER_MOTION, 11, 0.3F, 0.4F, 40);
    push_finger(SDL_EVENT_FINGER_CANCELED, 22, 0.8F, 0.6F, 50);

    const auto& contacts = fixture.server.contacts();
    CY_REQUIRE_EQ(contacts.size(), 5U);
    const struct {
        u64 finger;
        ContactPhase phase;
    } expected[] = {{11, ContactPhase::Began},
                    {22, ContactPhase::Began},
                    {22, ContactPhase::Moved},
                    {11, ContactPhase::Moved},
                    {22, ContactPhase::Cancelled}};
    for (usize at = 0; at < contacts.size(); ++at) {
        CY_TEST_INFO(at);
        CY_CHECK_EQ(contacts[at].contact, expected[at].finger);
        CY_CHECK(contacts[at].phase == expected[at].phase);
        CY_CHECK_EQ(contacts[at].timestamp, 10U * (at + 1U));
        CY_CHECK_FALSE(contacts[at].pen);
    }
    CY_CHECK_EQ(contacts[2].x, 0.8F);
    CY_CHECK_EQ(contacts[0].pressure, 0.5F);

    const DeviceId touch = fixture.source.touch();
    CY_REQUIRE_FALSE(touch.is_null());
    CY_CHECK_EQ(fixture.last(touch, touch_control(TouchControl::PositionX)), 0.3F);
    CY_CHECK_EQ(fixture.last(touch, touch_control(TouchControl::Primary)), 1.0F);
    push_finger(SDL_EVENT_FINGER_UP, 11, 0.3F, 0.4F, 60);
    CY_CHECK_EQ(fixture.last(touch, touch_control(TouchControl::Primary)), 0.0F);
    // The next to touch is the first again, on the same device.
    push_finger(SDL_EVENT_FINGER_DOWN, 33, 0.9F, 0.1F, 70);
    CY_CHECK_EQ(fixture.last(touch, touch_control(TouchControl::Primary)), 1.0F);
    CY_CHECK_EQ(fixture.last(touch, touch_control(TouchControl::PositionX)), 0.9F);
    CY_CHECK(fixture.source.touch() == touch);
}

CY_TEST_CASE("sdl3 input: a pen says where it is, how hard it presses and how it leans") {
    Fixture fixture;
    SDL_Event event{};
    event.type = SDL_EVENT_PEN_MOTION;
    event.pmotion.which = 5;
    event.pmotion.x = 40.0F;
    event.pmotion.y = 30.0F;
    CY_REQUIRE(SDL_PushEvent(&event));
    event = {};
    event.type = SDL_EVENT_PEN_DOWN;
    event.ptouch.which = 5;
    event.ptouch.x = 41.0F;
    event.ptouch.y = 31.0F;
    event.ptouch.down = true;
    CY_REQUIRE(SDL_PushEvent(&event));
    for (const auto& [axis, value] :
         {std::pair{SDL_PEN_AXIS_PRESSURE, 0.75F}, std::pair{SDL_PEN_AXIS_XTILT, -20.0F},
          std::pair{SDL_PEN_AXIS_YTILT, 35.0F}}) {
        event = {};
        event.type = SDL_EVENT_PEN_AXIS;
        event.paxis.which = 5;
        event.paxis.axis = axis;
        event.paxis.value = value;
        CY_REQUIRE(SDL_PushEvent(&event));
    }
    event = {};
    event.type = SDL_EVENT_PEN_PROXIMITY_OUT;
    event.pproximity.which = 5;
    CY_REQUIRE(SDL_PushEvent(&event));

    const auto& contacts = fixture.server.contacts();
    CY_REQUIRE_EQ(contacts.size(), 6U);
    CY_CHECK(contacts[0].phase == ContactPhase::Hovering);
    CY_CHECK(contacts[1].phase == ContactPhase::Began);
    const ContactEvent& leaning = contacts[4];
    CY_CHECK(leaning.pen);
    CY_CHECK(leaning.phase == ContactPhase::Moved);
    CY_CHECK_EQ(leaning.contact, 5U);
    CY_CHECK_EQ(leaning.x, 41.0F);
    CY_CHECK_EQ(leaning.pressure, 0.75F);
    CY_CHECK_EQ(leaning.tilt_x, -20.0F);
    CY_CHECK_EQ(leaning.tilt_y, 35.0F);
    // Taken from the tablet while it was down.
    CY_CHECK(contacts[5].phase == ContactPhase::Cancelled);
    CY_CHECK_EQ(fixture.last(fixture.source.pen(), touch_control(TouchControl::Primary)), 0.0F);
}

CY_TEST_CASE("sdl3 input: a pinch says how far the fingers have spread") {
    Fixture fixture;
    SDL_Event event{};
    for (const auto& [type, scale] :
         {std::pair{SDL_EVENT_PINCH_BEGIN, 0.0F}, std::pair{SDL_EVENT_PINCH_UPDATE, 1.25F},
          std::pair{SDL_EVENT_PINCH_END, 0.0F}}) {
        event.type = type;
        event.pinch.scale = scale;
        CY_REQUIRE(SDL_PushEvent(&event));
    }
    const auto& pinches = fixture.server.pinches();
    CY_REQUIRE_EQ(pinches.size(), 3U);
    CY_CHECK(pinches[0].phase == GesturePhase::Began);
    CY_CHECK_EQ(pinches[0].scale, 1.0F);
    CY_CHECK_EQ(pinches[1].scale, 1.25F);
    CY_CHECK(pinches[2].phase == GesturePhase::Ended);
}

CY_TEST_CASE("sdl3 input: a raw stream nobody reads is bounded, and says what it lost") {
    Fixture fixture;
    for (usize index = 0; index < kMaxRawEvents + 5U; ++index) {
        fixture.server.submit_pinch({});
    }
    CY_CHECK_EQ(fixture.server.pinches().size(), kMaxRawEvents);
    CY_CHECK_EQ(fixture.server.dropped_raw_events(), 5U);
}

CY_TEST_CASE("sdl3 input: held motion goes on where a pointer would have met the screen's edge") {
    Fixture fixture;
    // A captured mouse: SDL reports the counts, and a position that stays put.
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = 640.0F;
    event.motion.y = 360.0F;
    event.motion.xrel = 500.0F;
    f32 turned = 0.0F;
    for (u32 count = 0; count < 10; ++count) {
        event.motion.timestamp = 100U + count;
        CY_REQUIRE(SDL_PushEvent(&event));
    }
    for (usize index = 0; index < fixture.server.pending().size(); ++index) {
        const DeviceEvent& moved = fixture.server.pending()[index];
        turned += moved.control == mouse_control(MouseControl::MoveX) ? moved.value : 0.0F;
    }
    CY_CHECK_EQ(turned, 5000.0F);
}

CY_TEST_CASE("sdl3 input: a pad plugged in again is the same pad, mapped by the database") {
    Fixture fixture;
    const SDL_JoystickID first = attach_pad();
    char guid[33];
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(first), guid, sizeof(guid));
    // The database's line for this pad: its fourth button is the one marked south.
    const std::string line = std::string(guid) + ",Database Pad,a:b3,leftx:a1,";
    CY_REQUIRE(SDL_AddGamepadMapping(line.c_str()) >= 0);
    SDL_PumpEvents();
    CY_REQUIRE_FALSE(fixture.source.gamepad(first).is_null());

    // Whose it is: the second player's.
    CY_REQUIRE(fixture.server.assign(fixture.source.gamepad(first), 1, 0).has_value());
    const auto pad = [&](SDL_JoystickID joystick) {
        const DeviceRecord* record =
            fixture.server.devices().find(fixture.source.gamepad(joystick));
        CY_REQUIRE(record != nullptr);
        return *record;
    };
    const DeviceRecord before = pad(first);
    CY_CHECK_FALSE(before.description.hardware_id.is_empty());

    const auto press_south = [&](SDL_JoystickID joystick) {
        SDL_Joystick* opened = SDL_OpenJoystick(joystick);
        CY_REQUIRE(opened != nullptr);
        CY_REQUIRE(SDL_SetJoystickVirtualButton(opened, 3, true));
        SDL_UpdateJoysticks();
        SDL_PumpEvents();
        const f32 value =
            fixture.last(fixture.source.gamepad(joystick), gamepad_control(GamepadControl::South));
        SDL_CloseJoystick(opened);
        return value;
    };
    CY_CHECK_EQ(press_south(first), 1.0F);

    CY_REQUIRE(SDL_DetachVirtualJoystick(first));
    SDL_PumpEvents();
    CY_CHECK(fixture.source.gamepad(first).is_null());
    const SDL_JoystickID second = attach_pad();
    SDL_PumpEvents();
    CY_REQUIRE_FALSE(fixture.source.gamepad(second).is_null());
    const DeviceRecord after = pad(second);
    // The hardware's identity is the stable one, and gives the pad back to its player. The
    // connection's is new, so that nothing sent by the old one is taken for the new.
    CY_CHECK(after.description.hardware_id == before.description.hardware_id);
    CY_CHECK_EQ(after.user, 1U);
    CY_CHECK_FALSE(after.id == before.id);
    bool announced = false;
    for (const DeviceLifecycleEvent& event : fixture.server.devices().lifecycle_events().span()) {
        announced =
            announced || (event.kind == DeviceLifecycle::Reconnected && event.device == after.id);
    }
    CY_CHECK(announced);
    CY_CHECK_EQ(press_south(second), 1.0F);
    CY_REQUIRE(SDL_DetachVirtualJoystick(second));
}

CY_TEST_CASE("sdl3 input: a press read late counts from when it was made") {
    constexpr cy::Nanoseconds kMs = 1'000'000;
    Fixture fixture;
    ActionDeclaration jump;
    jump.name = cy::Name::intern("Jump");
    jump.stable_id = ActionStableId{1};
    jump.buffer_window_seconds = 0.15F;
    const auto action = fixture.server.actions().declare(jump);
    CY_REQUIRE(action.has_value());
    MappingContext context(cy::system_allocator(cy::MemoryDomain::World));
    Binding binding;
    binding.action = *action;
    binding.component_count = 1;
    binding.components[0].control = key_control(Key::Space);
    binding.components[0].weight = cy::Vec3{1.0F, 0.0F, 0.0F};
    binding.trigger.kind = TriggerKind::Pressed;
    CY_REQUIRE(context.add(binding).has_value());
    CY_REQUIRE(fixture.server.finalize_declarations().has_value());
    const auto registered = fixture.server.register_context(std::move(context));
    CY_REQUIRE(registered.has_value());
    CY_REQUIRE(
        fixture.server.user(0).push_context(*registered, 0, FocusLayer::Gameplay).has_value());
    CY_REQUIRE(fixture.server.assign(fixture.source.keyboard(), 0, 0).has_value());

    // Pressed at 100 ms, in a frame that took until 220: the tick runs then.
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.timestamp = 100U * static_cast<u64>(kMs);
    event.key.scancode = SDL_SCANCODE_SPACE;
    event.key.down = true;
    CY_REQUIRE(SDL_PushEvent(&event));
    CY_CHECK_EQ(fixture.server.pending()[0].timestamp, 100 * kMs);
    fixture.server.resolve_tick(1, 220 * kMs, 1.0F / 60.0F);
    CY_CHECK(fixture.server.user(0).action_state(*action).triggered());
    // The jump is good for 150 ms after the press, not after the tick that read it.
    CY_CHECK_FALSE(fixture.server.user(0).consume_buffered(*action, 251 * kMs));
    CY_CHECK(fixture.server.user(0).consume_buffered(*action, 249 * kMs));
}
