// SPDX-License-Identifier: MIT
// The character step both ends of a session share, the input's wire form, and the prediction
// model over the local character. See cy/game_backend/netplay.h.

#include <cy/abi/host.h>
#include <cy/core/math/quat.h>
#include <cy/game_backend/netplay.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "netplay_internal.h"

namespace cy::netplay {

// --- The aim ------------------------------------------------------------------------------------

Vec3 aim_direction(f32 yaw, f32 pitch) noexcept {
    const f32 flat = std::cos(pitch);
    return Vec3{std::sin(yaw) * flat, std::sin(pitch), -std::cos(yaw) * flat};
}

void aim_angles(Vec3 direction, f32& yaw, f32& pitch) noexcept {
    const f32 length = cy::length(direction);
    if (!(length > 1e-6F)) {
        yaw = 0.0F;
        pitch = 0.0F;
        return;
    }
    const Vec3 unit = direction / length;
    yaw = std::atan2(unit.x, -unit.z);
    pitch = std::asin(std::clamp(unit.y, -1.0F, 1.0F));
}

// --- The input on the wire ----------------------------------------------------------------------
//
//   0  u32  sequence           20  f32x3 aim origin       41  u16  tick - view_from
//   4  f32  velocity x         32  f32  aim yaw           43  u8   view_to - view_from
//   8  f32  velocity z         36  f32  aim pitch         44  u16  view weight, 1/16384ths
//  12  f32  jump speed         40  u8   buttons
//  16  f32  height
//
// Forty-six bytes of the command's forty-eight. The view is relative to the tick the input is for,
// so it costs five bytes rather than twenty.

namespace {

constexpr u16 kInputBytes = 46;

template <class T>
void put(u8* out, u32 at, T value) noexcept {
    std::memcpy(out + at, &value, sizeof(T));
}

template <class T>
[[nodiscard]] T take(const u8* in, u32 at) noexcept {
    T value{};
    std::memcpy(&value, in + at, sizeof(T));
    return value;
}

[[nodiscard]] bool finite(f32 value) noexcept {
    return std::isfinite(value);
}

}  // namespace

u16 encode_input(const NetInput& input, u8 (&out)[net::kMaxNetCommandPayload]) noexcept {
    std::memset(out, 0, sizeof(out));
    put<u32>(out, 0, input.sequence);
    put<f32>(out, 4, input.velocity_x);
    put<f32>(out, 8, input.velocity_z);
    put<f32>(out, 12, input.jump_speed);
    put<f32>(out, 16, input.height);
    put<f32>(out, 20, input.aim_origin.x);
    put<f32>(out, 24, input.aim_origin.y);
    put<f32>(out, 28, input.aim_origin.z);
    put<f32>(out, 32, input.aim_yaw);
    put<f32>(out, 36, input.aim_pitch);
    put<u8>(out, 40, static_cast<u8>(input.buttons));
    const u64 back = input.tick > input.view_from ? input.tick - input.view_from : 0;
    const u64 span = input.view_to > input.view_from ? input.view_to - input.view_from : 0;
    put<u16>(out, 41, static_cast<u16>(std::min<u64>(back, 0xFFFF)));
    put<u8>(out, 43, static_cast<u8>(std::min<u64>(span, 0xFF)));
    // The weight in quarters of a 1/65536th, so a view carried past its newest frame — up to four
    // intervals on — travels too. `quantise_view` is the client's own copy of this rounding.
    put<u16>(out, 44, static_cast<u16>(std::min<u32>(input.view_alpha_q16 >> 2U, 0xFFFF)));
    return kInputBytes;
}

u32 quantise_view_alpha(u32 alpha_q16) noexcept {
    return std::min<u32>(alpha_q16 >> 2U, 0xFFFF) << 2U;
}

bool decode_input(const net::NetCommand& command, NetInput& out) noexcept {
    if (command.type != kInputCommand || command.payload_size != kInputBytes) {
        return false;
    }
    const u8* in = command.payload;
    out.sequence = take<u32>(in, 0);
    out.velocity_x = take<f32>(in, 4);
    out.velocity_z = take<f32>(in, 8);
    out.jump_speed = take<f32>(in, 12);
    out.height = take<f32>(in, 16);
    out.aim_origin = Vec3{take<f32>(in, 20), take<f32>(in, 24), take<f32>(in, 28)};
    out.aim_yaw = take<f32>(in, 32);
    out.aim_pitch = take<f32>(in, 36);
    out.buttons = take<u8>(in, 40);
    out.tick = command.tick;
    const u64 back = take<u16>(in, 41);
    out.view_from = command.tick > back ? command.tick - back : 0;
    out.view_to = out.view_from + take<u8>(in, 43);
    out.view_alpha_q16 = static_cast<u32>(take<u16>(in, 44)) << 2U;
    const f32 numbers[] = {out.velocity_x,   out.velocity_z,   out.jump_speed,
                           out.height,       out.aim_origin.x, out.aim_origin.y,
                           out.aim_origin.z, out.aim_yaw,      out.aim_pitch};
    return std::all_of(std::begin(numbers), std::end(numbers), finite);
}

// --- The character step -------------------------------------------------------------------------

namespace detail {

physics::CharacterController* controller_of(const NetplayWorld& world,
                                            ecs::Entity entity) noexcept {
    return world.characters == nullptr ? nullptr
                                       : world.characters->controller(abi::to_abi(entity));
}

}  // namespace detail

Status NetplaySession::make_character(ecs::Entity entity, Vec3 centre, f32 height) noexcept {
    CyCharacterDesc desc{};
    desc.struct_size = sizeof(desc);
    desc.flags = config_.avatar.push_bodies ? 0U : CY_CHARACTER_NO_PUSH;
    desc.radius = config_.avatar.radius;
    desc.height = height;
    desc.layer = config_.avatar.layer;
    desc.mask = config_.avatar.mask;
    desc.start.position[0] = centre.x;
    desc.start.position[1] = centre.y;
    desc.start.position[2] = centre.z;
    desc.start.rotation[3] = 1.0F;
    const CyResult made = world_.characters->create(abi::to_abi(entity), desc);
    return made == CY_RESULT_OK
               ? ok()
               : fail(ErrorCode::Unavailable, "netplay: the avatar's character was refused");
}

Status NetplaySession::stance(ecs::Entity entity, f32 wanted) noexcept {
    physics::CharacterController* controller = detail::controller_of(world_, entity);
    if (controller == nullptr || !(wanted > 0.0F)) {
        return ok();
    }
    const f32 height = std::clamp(wanted, config_.avatar.minimum_height, config_.avatar.height);
    const f32 current = controller->description().height;
    if (std::fabs(height - current) < 1e-4F) {
        return ok();
    }
    const Vec3 feet = controller->state().transform.translation - Vec3{0.0F, current * 0.5F, 0.0F};
    Vec3 centre = feet + Vec3{0.0F, height * 0.5F, 0.0F};
    if (height > current) {
        // TALLER ONLY WHERE IT FITS: a capsule of the new size, a little above the floor and a
        // little thinner, so the floor under the feet and a wall at the shoulder are not refusals.
        centre = feet + Vec3{0.0F, (height * 0.5F) + 0.05F, 0.0F};
        if (detail::blocked(world_, config_.avatar, *controller, centre, height)) {
            return ok();
        }
    }
    if (world_.characters->destroy(abi::to_abi(entity)) != CY_RESULT_OK) {
        return fail(ErrorCode::Internal, "netplay: the avatar's character could not be rebuilt");
    }
    return make_character(entity, centre, height);
}

Status NetplaySession::apply_input(ecs::Entity entity, const NetInput& input) noexcept {
    if (Status stood = stance(entity, input.height); !stood) {
        return stood;
    }
    physics::CharacterController* controller = detail::controller_of(world_, entity);
    if (controller == nullptr) {
        return fail(ErrorCode::NotFound, "netplay: the avatar has no character");
    }
    // A JUMP ONLY FROM THE GROUND, decided here rather than trusted from the input: both ends read
    // the same state, so the client's prediction and the server's step agree, and a client that
    // claims a jump in the air gets none.
    const bool jump =
        input.jump_speed > 0.0F && controller->state().ground == physics::GroundState::Grounded;
    physics::CharacterInput move;
    move.desired_velocity = Vec3{input.velocity_x, 0.0F, input.velocity_z};
    move.jump = jump;
    move.jump_speed = jump ? input.jump_speed : 0.0F;
    return controller->move(1.0F / static_cast<f32>(config_.tick_rate_hz), move);
}

// --- The prediction model -----------------------------------------------------------------------

void NetplaySession::model_step(void* user, const void* input) noexcept {
    auto* self = static_cast<NetplaySession*>(user);
    NetInput step;
    std::memcpy(&step, input, sizeof(step));
    (void)self->apply_input(self->local_entity_, step);
}

void NetplaySession::model_capture(void* user, void* state) noexcept {
    auto* self = static_cast<NetplaySession*>(user);
    detail::AvatarState out{};
    if (const physics::CharacterController* controller =
            detail::controller_of(self->world_, self->local_entity_);
        controller != nullptr) {
        const physics::CharacterState& moved = controller->state();
        out.position[0] = moved.transform.translation.x;
        out.position[1] = moved.transform.translation.y;
        out.position[2] = moved.transform.translation.z;
        out.velocity[0] = moved.velocity.x;
        out.velocity[1] = moved.velocity.y;
        out.velocity[2] = moved.velocity.z;
        out.ground = static_cast<u32>(moved.ground);
        out.height = controller->description().height;
    }
    std::memcpy(state, &out, sizeof(out));
}

void NetplaySession::model_restore(void* user, const void* state) noexcept {
    auto* self = static_cast<NetplaySession*>(user);
    detail::AvatarState in{};
    std::memcpy(&in, state, sizeof(in));
    const Vec3 centre{in.position[0], in.position[1], in.position[2]};
    physics::CharacterController* controller =
        detail::controller_of(self->world_, self->local_entity_);
    if (controller != nullptr && std::fabs(controller->description().height - in.height) > 1e-4F) {
        // The server's capsule is another height: rebuilt to it before the state goes in.
        (void)self->world_.characters->destroy(abi::to_abi(self->local_entity_));
        controller = nullptr;
    }
    if (controller == nullptr) {
        if (!self->make_character(self->local_entity_, centre, in.height)) {
            return;
        }
        controller = detail::controller_of(self->world_, self->local_entity_);
    }
    if (controller != nullptr) {
        (void)controller->restore(Transform::from_translation(centre),
                                  Vec3{in.velocity[0], in.velocity[1], in.velocity[2]},
                                  static_cast<physics::GroundState>(in.ground));
    }
}

u64 NetplaySession::model_error(void* /*user*/, const void* a, const void* b) noexcept {
    detail::AvatarState left{};
    detail::AvatarState right{};
    std::memcpy(&left, a, sizeof(left));
    std::memcpy(&right, b, sizeof(right));
    f64 squared = 0.0;
    for (u32 axis = 0; axis < 3; ++axis) {
        const f64 d =
            (static_cast<f64>(left.position[axis]) - static_cast<f64>(right.position[axis])) * 1e6;
        squared += d * d;
    }
    const f64 tall = (static_cast<f64>(left.height) - static_cast<f64>(right.height)) * 1e6;
    squared += tall * tall;
    return squared >= 1.8e19 ? ~u64{0} : static_cast<u64>(squared);
}

}  // namespace cy::netplay
