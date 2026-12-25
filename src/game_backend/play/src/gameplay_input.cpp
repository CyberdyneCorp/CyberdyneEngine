// SPDX-License-Identifier: MIT
#include <cy/game_backend/gameplay_input.h>

#include <cy/servers/input/binding.h>
#include <cy/servers/input/types.h>

#include <iterator>

namespace cy::game_backend {
namespace {

using input::GamepadControl;
using input::Key;

constexpr f32 kStickDeadZone = 0.15F;
constexpr f32 kStickActuation = 0.001F;

struct Action {
    const char* name;
    u32 stable;
    input::ActionValueType type;
};

constexpr Action kActions[] = {{"move", 0x6A01, input::ActionValueType::Axis2},
                               {"look", 0x6A02, input::ActionValueType::Axis2},
                               {"pointer", 0x6A03, input::ActionValueType::Axis2},
                               {"jump", 0x6A04, input::ActionValueType::Digital},
                               {"sprint", 0x6A05, input::ActionValueType::Digital},
                               {"interact", 0x6A06, input::ActionValueType::Digital},
                               {"fire", 0x6A07, input::ActionValueType::Digital}};

[[nodiscard]] input::Binding button(input::ActionId action, input::Control control) noexcept {
    input::Binding binding;
    binding.action = action;
    binding.kind = input::BindingKind::Simple;
    binding.schemes = input::scheme_mask(input::scheme_of(control.kind));
    binding.component_count = 1;
    binding.components[0] = {control, Vec3{1.0F, 0.0F, 0.0F}};
    binding.trigger.kind = input::TriggerKind::Down;
    return binding;
}

[[nodiscard]] input::Binding keys(input::ActionId action, Key left, Key right, Key down,
                                  Key up) noexcept {
    input::Binding binding = button(action, input::key_control(left));
    binding.kind = input::BindingKind::Axis2D;
    binding.component_count = 4;
    binding.components[0].weight = Vec3{-1.0F, 0.0F, 0.0F};
    binding.components[1] = {input::key_control(right), Vec3{1.0F, 0.0F, 0.0F}};
    binding.components[2] = {input::key_control(down), Vec3{0.0F, -1.0F, 0.0F}};
    binding.components[3] = {input::key_control(up), Vec3{0.0F, 1.0F, 0.0F}};
    return binding;
}

[[nodiscard]] input::Binding stick(input::ActionId action, GamepadControl x,
                                   GamepadControl y) noexcept {
    input::Binding binding = button(action, input::gamepad_control(x));
    binding.kind = input::BindingKind::Radial;
    binding.component_count = 2;
    binding.components[1] = {input::gamepad_control(y), Vec3{0.0F, 1.0F, 0.0F}};
    binding.processor_count = 1;
    binding.processors[0] =
        input::Processor{input::ProcessorKind::RadialDeadZone, kStickDeadZone, 0.0F};
    binding.trigger.actuation_threshold = kStickActuation;
    return binding;
}

[[nodiscard]] input::Binding mouse_motion(input::ActionId action) noexcept {
    input::Binding binding = button(action, input::mouse_control(input::MouseControl::MoveX));
    binding.kind = input::BindingKind::Axis2D;
    binding.interpretation = input::Interpretation::Delta;
    binding.component_count = 2;
    // The window's +y is down.
    binding.components[1] = {input::mouse_control(input::MouseControl::MoveY),
                             Vec3{0.0F, -1.0F, 0.0F}};
    binding.trigger.actuation_threshold = 0.0F;
    return binding;
}

[[nodiscard]] Status declare_gameplay_actions(input::InputServer& server) noexcept {
    for (const Action& action : kActions) {
        input::ActionDeclaration declaration;
        declaration.name = Name::intern(action.name);
        declaration.stable_id = input::ActionStableId{action.stable};
        declaration.type = action.type;
        if (const auto declared = server.actions().declare(declaration); !declared) {
            return make_unexpected(declared.error());
        }
    }
    return ok();
}

[[nodiscard]] Status push_gameplay_context(input::InputServer& server,
                                           Allocator& allocator) noexcept {
    input::ActionId ids[std::size(kActions)];
    for (usize index = 0; index < std::size(kActions); ++index) {
        ids[index] = server.actions().find(Name::intern(kActions[index].name));
        if (ids[index] == input::kInvalidAction) {
            return fail(ErrorCode::NotFound, "the gameplay actions were not declared");
        }
    }
    input::MappingContext context(allocator);
    context.set_name(Name::intern("gameplay"));
    const input::Binding bindings[] = {
        keys(ids[0], Key::A, Key::D, Key::S, Key::W),
        stick(ids[0], GamepadControl::LeftStickX, GamepadControl::LeftStickY),
        keys(ids[1], Key::Left, Key::Right, Key::Down, Key::Up),
        stick(ids[1], GamepadControl::RightStickX, GamepadControl::RightStickY),
        mouse_motion(ids[2]),
        button(ids[3], input::key_control(Key::Space)),
        button(ids[3], input::gamepad_control(GamepadControl::South)),
        button(ids[4], input::key_control(Key::LeftShift)),
        button(ids[4], input::gamepad_control(GamepadControl::LeftStick)),
        button(ids[5], input::key_control(Key::E)),
        button(ids[5], input::gamepad_control(GamepadControl::West)),
        button(ids[6], input::mouse_control(input::MouseControl::Left)),
        button(ids[6], input::gamepad_control(GamepadControl::RightTrigger))};
    for (const input::Binding& binding : bindings) {
        if (Status added = context.add(binding); !added) {
            return added;
        }
    }
    const auto registered = server.register_context(std::move(context));
    if (!registered) {
        return make_unexpected(registered.error());
    }
    const auto pushed = server.user(0).push_context(*registered, 0, input::FocusLayer::Gameplay);
    return pushed ? ok() : Status{make_unexpected(pushed.error())};
}

}  // namespace

Status GameplayInput::declare(input::InputServer& server, Span<const u8> cooked) noexcept {
    own_ = !cooked.empty();
    if (!own_) {
        return declare_gameplay_actions(server);
    }
    const Status read = input::decode_input_tables(cooked, tables_);
    return read ? input::install_input_tables(server, tables_, *allocator_, installed_) : read;
}

Status GameplayInput::push(input::InputServer& server) noexcept {
    if (!own_) {
        return push_gameplay_context(server, *allocator_);
    }
    if (installed_.contexts.empty()) {
        return ok();
    }
    const auto pushed = server.user(0).push_context(
        installed_.contexts[0], tables_.contexts[0].priority, input::FocusLayer::Gameplay);
    return pushed ? ok() : Status{make_unexpected(pushed.error())};
}

Status start_gameplay_input(input::InputServer& server, Allocator& allocator,
                            Span<const u8> cooked) noexcept {
    GameplayInput gameplay(allocator);
    Status ready = server.configure(input::InputServerConfig{});
    ready = ready ? server.initialize() : ready;
    ready = ready ? gameplay.declare(server, cooked) : ready;
    ready = ready ? server.finalize_declarations() : ready;
    return ready ? gameplay.push(server) : ready;
}

}  // namespace cy::game_backend
