// SPDX-License-Identifier: MIT
#include "world_game.h"

#include <algorithm>

#include "play_bindings.h"

namespace sample::authored {
namespace {

using cy::f32;
using cy::Status;
using cy::Vec2;
using cy::Vec3;
namespace input = cy::input;
using input::GamepadControl;
using input::Key;

constexpr f32 kTickSeconds = 1.0F / 60.0F;
constexpr f32 kMetresPerSecond = 8.0F;
constexpr f32 kHurry = 4.0F;
constexpr f32 kTurnPerSecond = 1.8F;
constexpr f32 kRadiansPerPixel = 0.0022F;
constexpr f32 kSteepest = 1.5F;

/// Four controls as two axes: x and y, each its lesser first.
[[nodiscard]] input::Binding keys(input::ActionId action, Key left, Key right, Key back,
                                  Key forward) noexcept {
    input::Binding binding;
    binding.action = action;
    binding.kind = input::BindingKind::Axis2D;
    binding.schemes = input::scheme_mask(input::scheme_of(input::key_control(left).kind));
    binding.component_count = 4;
    binding.components[0] = {input::key_control(left), Vec3{-1.0F, 0.0F, 0.0F}};
    binding.components[1] = {input::key_control(right), Vec3{1.0F, 0.0F, 0.0F}};
    binding.components[2] = {input::key_control(back), Vec3{0.0F, -1.0F, 0.0F}};
    binding.components[3] = {input::key_control(forward), Vec3{0.0F, 1.0F, 0.0F}};
    binding.trigger.kind = input::TriggerKind::Down;
    return binding;
}

[[nodiscard]] input::Binding pointer(input::ActionId action) noexcept {
    input::Binding binding;
    binding.action = action;
    binding.kind = input::BindingKind::Axis2D;
    binding.interpretation = input::Interpretation::Delta;
    binding.component_count = 2;
    binding.components[0] = {input::mouse_control(input::MouseControl::MoveX),
                             Vec3{1.0F, 0.0F, 0.0F}};
    binding.components[1] = {input::mouse_control(input::MouseControl::MoveY),
                             Vec3{0.0F, -1.0F, 0.0F}};
    binding.trigger.kind = input::TriggerKind::Down;
    binding.trigger.actuation_threshold = 0.0F;
    return binding;
}

}  // namespace

Status WorldGame::start(cy::Allocator& allocator) noexcept {
    if (Status ready = input_.configure(input::InputServerConfig{}); !ready) {
        return ready;
    }
    if (Status ready = input_.initialize(); !ready) {
        return ready;
    }
    struct Action {
        const char* name;
        input::ActionValueType type;
        input::ActionId* id;
    };
    const Action actions[] = {{"world.move", input::ActionValueType::Axis2, &move_},
                              {"world.turn", input::ActionValueType::Axis2, &turn_},
                              {"world.mouse", input::ActionValueType::Axis2, &mouse_},
                              {"world.rise", input::ActionValueType::Axis2, &rise_},
                              {"world.hurry", input::ActionValueType::Digital, &hurry_}};
    cy::u32 stable = 0;
    for (const Action& action : actions) {
        input::ActionDeclaration declaration;
        declaration.name = cy::Name::intern(action.name);
        declaration.stable_id = input::ActionStableId{++stable};
        declaration.type = action.type;
        const auto declared = input_.actions().declare(declaration);
        if (!declared) {
            return cy::make_unexpected(declared.error());
        }
        *action.id = *declared;
    }
    if (Status ready = input_.finalize_declarations(); !ready) {
        return ready;
    }
    input::MappingContext context(allocator);
    context.set_name(cy::Name::intern("world"));
    const input::Binding bindings[] = {
        keys(move_, Key::A, Key::D, Key::S, Key::W),
        keys(turn_, Key::Left, Key::Right, Key::Down, Key::Up),
        keys(rise_, Key::Unknown, Key::Unknown, Key::Q, Key::E),
        pointer(mouse_),
        cy::play::scheme_binding(hurry_, input::key_control(Key::LeftShift)),
        cy::play::stick_binding(move_, GamepadControl::LeftStickX, GamepadControl::LeftStickY),
        cy::play::stick_binding(turn_, GamepadControl::RightStickX, GamepadControl::RightStickY),
        cy::play::scheme_binding(hurry_, input::gamepad_control(GamepadControl::LeftStick))};
    for (const input::Binding& binding : bindings) {
        if (Status added = context.add(binding); !added) {
            return added;
        }
    }
    const auto registered = input_.register_context(std::move(context));
    if (!registered) {
        return cy::make_unexpected(registered.error());
    }
    const auto pushed = input_.user(0).push_context(*registered, 0, input::FocusLayer::Gameplay);
    return pushed ? cy::ok() : Status{cy::make_unexpected(pushed.error())};
}

Vec2 WorldGame::axis(input::ActionId action) const noexcept {
    return input_.user(0).action_state(action).value.axis2();
}

Status WorldGame::tick(cy::Nanoseconds now) noexcept {
    input_.resolve_tick(++ticks_, now, kTickSeconds);
    const Vec2 turn =
        axis(turn_) * (kTurnPerSecond * kTickSeconds) + axis(mouse_) * kRadiansPerPixel;
    eye_.yaw += turn.x;
    eye_.pitch = std::clamp(eye_.pitch + turn.y, -kSteepest, kSteepest);
    const bool hurried = input_.user(0).action_state(hurry_).value.digital();
    const f32 step = kMetresPerSecond * kTickSeconds * (hurried ? kHurry : 1.0F);
    const Vec3 forward = eye_.forward();
    const Vec3 right = cy::normalize(cy::cross(forward, Vec3{0.0F, 1.0F, 0.0F}));
    const Vec2 move = axis(move_);
    eye_.position = eye_.position + (right * move.x + forward * move.y) * step +
                    Vec3{0.0F, axis(rise_).y * step, 0.0F};
    return cy::ok();
}

Status WorldGame::drain(cy::Nanoseconds now) noexcept {
    input_.resolve_tick(ticks_, now, 0.0F);
    return cy::ok();
}

Status WorldGame::frame(const cy::play::FrameClock& clock) noexcept {
    seconds_ += clock.paused ? 0.0F : static_cast<f32>(clock.seconds);
    return cy::ok();
}

cy::Expected<cy::play::PresentSource, cy::Error> WorldGame::draw() noexcept {
    if (view_ == nullptr) {
        return cy::fail(cy::ErrorCode::Unavailable, "the world was started without a picture");
    }
    if (Status drawn = view_->draw(eye_, seconds_); !drawn) {
        return cy::make_unexpected(drawn.error());
    }
    cy::play::PresentSource source;
    source.texture = view_->frame().output();
    source.format = cy::rhi::Format::Rgba8Srgb;
    source.width = width_;
    source.height = height_;
    source.use = cy::rhi::ImageUse::TransferSource;
    return source;
}

}  // namespace sample::authored
