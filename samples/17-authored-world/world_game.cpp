// SPDX-License-Identifier: MIT
#include "world_game.h"

#include <cy/core/assets/file.h>
#include <cy/game_backend/gameplay_input.h>

#include <algorithm>

#include "driven_camera.h"
#include "letterbox.h"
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

Status WorldGame::declare_flight() noexcept {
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
    // Out of a project's way: its identity manifest counts up from one.
    cy::u32 stable = 0xFF00'0000;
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
    return cy::ok();
}

Status WorldGame::push_flight() noexcept {
    input::MappingContext context(*allocator_);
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

Status WorldGame::start(const std::string& directory, const std::string& library,
                        std::string& detail) {
    cy::Array<cy::u8> cooked(*allocator_);
    detail = kInputName;
    if (std::ranges::count(world_->files, kInputName) != 0) {
        if (Status read =
                cy::assets::fs::read_whole((directory + "/" + kInputName).c_str(), cooked);
            !read) {
            return read;
        }
    }
    cy::game_backend::GameplayInput gameplay(*allocator_);
    Status ready = input_.configure(input::InputServerConfig{});
    ready = ready ? input_.initialize() : ready;
    ready = ready ? gameplay.declare(input_, cooked.span()) : ready;
    ready = ready ? declare_flight() : ready;
    ready = ready ? input_.finalize_declarations() : ready;
    ready = ready ? gameplay.push(input_) : ready;
    ready = ready ? push_flight() : ready;
    if (!ready) {
        return ready;
    }
    play_.game().set_viewport(width_, height_);
    play_.game().set_interface(interface_ ? &*interface_ : nullptr);
    return play_.start(directory, library, detail);
}

Vec2 WorldGame::axis(input::ActionId action) const noexcept {
    return input_.user(0).action_state(action).value.axis2();
}

Status WorldGame::tick(cy::Nanoseconds now) noexcept {
    if (Status ticked = play_.tick(now); !ticked) {
        return ticked;
    }
    if (play_.game().camera() == nullptr) {
        fly();
    }
    return cy::ok();
}

void WorldGame::fly() noexcept {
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
}

Status WorldGame::drain(cy::Nanoseconds now) noexcept {
    input_.resolve_tick(play_.session().clock().tick(), now, 0.0F);
    return cy::ok();
}

void WorldGame::place_picture(Vec2 window) noexcept {
    if (window.x < 1.0F || window.y < 1.0F) {
        return;
    }
    const cy::rhi::Rect2D box = cy::play::letterbox(width_, height_, static_cast<cy::u32>(window.x),
                                                    static_cast<cy::u32>(window.y));
    play_.game().set_viewport(
        {static_cast<cy::u32>(box.x), static_cast<cy::u32>(box.y), box.width, box.height}, window);
}

Status WorldGame::frame(const cy::play::FrameClock& clock) noexcept {
    const auto seconds = static_cast<f32>(clock.seconds);
    place_picture(clock.viewport);
    if (ui_ != nullptr) {
        (void)ui_->type(input_.text());
        input_.clear_text();
    }
    seconds_ += clock.paused ? 0.0F : seconds;
    if (Status framed = play_.frame({seconds, clock.interpolation, clock.paused, clock.closing});
        !framed) {
        return framed;
    }
    if (const cy::camera::EvaluatedCamera* driven = play_.game().camera(); driven != nullptr) {
        // Flying on from here, should the behaviour let go.
        eye_.position = driven->pose.translation;
        eye_.look_along(driven->pose.forward());
        eye_.fov_y = driven->lens.vertical_fov_radians();
        eye_.camera = cy::sample::editor_window::driven_camera(*driven);
    }
    play_.sound().frame(seconds, clock.paused, eye_.position, eye_.forward());
    return cy::ok();
}

cy::Expected<cy::play::PresentSource, cy::Error> WorldGame::draw() noexcept {
    if (view_ == nullptr) {
        return cy::fail(cy::ErrorCode::Unavailable, "the world was started without a picture");
    }
    if (Status marked = play_.game().gather_marks(view_->marks()); !marked) {
        return cy::make_unexpected(marked.error());
    }
    view_->show(play_.game());
    const cy::u64 picture = pictures_++;
    if (Status drawn = view_->draw(eye_, seconds_, play_.presence(), play_.session()); !drawn) {
        return cy::make_unexpected(drawn.error());
    }
    if (on_picture) {
        if (Status kept = on_picture(picture, view_->frame().pixels()); !kept) {
            return cy::make_unexpected(kept.error());
        }
    }
    cy::play::PresentSource source;
    source.texture = view_->frame().output();
    source.format = cy::rhi::Format::Rgba8Srgb;
    source.width = width_;
    source.height = height_;
    source.use = cy::rhi::ImageUse::TransferSource;
    return source;
}

cy::Span<const cy::play::FrameScope> WorldGame::frame_scopes() noexcept {
    if (view_ == nullptr) {
        return {};
    }
    if (scopes_.empty()) {
        view_->time_frames(true);
    }
    const cy::sample::editor_window::AuthoredFrame& frame = view_->frame();
    const cy::rendering::pipeline::RecorderReport& drawn = frame.recorded();
    scopes_ = {
        {"device_ms", frame.frame_device_ms()},
        {"opaque_device_ms", frame.opaque_device_ms()},
        {"sun_shadow_device_ms", frame.sun_shadow_device_ms()},
        {"lamp_shadow_device_ms", frame.spot_shadow_device_ms()},
        {"characters", static_cast<cy::f64>(frame.characters())},
        {"poses", static_cast<cy::f64>(play_.presence().poses_worked_out())},
        {"sun_shadow_draws",
         static_cast<cy::f64>(drawn.sun_shadow_draws + drawn.sun_cascade_draws)},
        {"lamp_shadow_draws", static_cast<cy::f64>(drawn.spot_shadow_draws)},
    };
    return {scopes_.data(), scopes_.size()};
}

}  // namespace sample::authored
