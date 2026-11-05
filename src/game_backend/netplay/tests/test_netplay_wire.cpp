// SPDX-License-Identifier: MIT
// THE INPUT AND THE EVENT ON THE WIRE, AND THE AIM'S ANGLES. Issue #82, online play.

#include <cy/game_backend/netplay.h>
#include <cy/test/test.h>

#include <cmath>
#include <cstring>
#include <limits>

using namespace cy::netplay;
using cy::f32;
using cy::u32;
using cy::u64;
using cy::Vec3;

CY_TEST_CASE("netplay wire: an input survives the wire bit for bit") {
    NetInput input;
    input.velocity_x = 3.25F;
    input.velocity_z = -1.5F;
    input.jump_speed = 5.0F;
    input.height = 1.1F;
    input.aim_origin = Vec3{1.0F, 1.65F, -2.0F};
    input.aim_yaw = 0.7F;
    input.aim_pitch = -0.2F;
    input.buttons = buttons::kFire | 0x40U;
    input.sequence = 4242;
    input.tick = 9000;
    input.view_from = 8990;
    input.view_to = 8992;
    input.view_alpha_q16 = 12344;  // a multiple of four, as a client's view is

    cy::net::NetCommand command;
    command.tick = input.tick;
    command.type = kInputCommand;
    command.payload_size = encode_input(input, command.payload);
    CY_CHECK_LE(command.payload_size, cy::net::kMaxNetCommandPayload);

    NetInput back;
    CY_REQUIRE(decode_input(command, back));
    CY_CHECK_EQ(back.sequence, 4242U);
    CY_CHECK_EQ(back.velocity_x, input.velocity_x);
    CY_CHECK_EQ(back.velocity_z, input.velocity_z);
    CY_CHECK_EQ(back.jump_speed, input.jump_speed);
    CY_CHECK_EQ(back.height, input.height);
    CY_CHECK_EQ(back.aim_origin.y, input.aim_origin.y);
    CY_CHECK_EQ(back.aim_yaw, input.aim_yaw);
    CY_CHECK_EQ(back.aim_pitch, input.aim_pitch);
    CY_CHECK_EQ(back.buttons, input.buttons);
    CY_CHECK_EQ(back.view_from, u64{8990});
    CY_CHECK_EQ(back.view_to, u64{8992});
    CY_CHECK_EQ(back.view_alpha_q16, 12344U);
}

CY_TEST_CASE("netplay wire: a forged input is refused, not applied") {
    NetInput input;
    cy::net::NetCommand command;
    command.tick = 10;
    command.type = kInputCommand;
    command.payload_size = encode_input(input, command.payload);
    NetInput back;
    // Not a number in the velocity: a character moved by it would leave the world.
    const f32 nan = std::numeric_limits<f32>::quiet_NaN();
    std::memcpy(command.payload + 4, &nan, sizeof(nan));
    CY_CHECK_FALSE(decode_input(command, back));
    // The wrong size, or another command's type.
    command.payload_size = encode_input(input, command.payload);
    command.payload_size = static_cast<cy::u16>(command.payload_size - 1);
    CY_CHECK_FALSE(decode_input(command, back));
    command.payload_size = encode_input(input, command.payload);
    command.type = kEventCommand;
    CY_CHECK_FALSE(decode_input(command, back));
}

CY_TEST_CASE("netplay wire: the aim's angles name the direction they came from") {
    const Vec3 directions[] = {{0.0F, 0.0F, -1.0F},
                               {1.0F, 0.0F, 0.0F},
                               {0.3F, 0.4F, -0.86F},
                               {-0.5F, -0.7F, 0.5F},
                               {0.0F, 0.99F, 0.14F}};
    for (const Vec3& raw : directions) {
        const Vec3 unit = raw / cy::length(raw);
        f32 yaw = 0.0F;
        f32 pitch = 0.0F;
        aim_angles(unit, yaw, pitch);
        const Vec3 back = aim_direction(yaw, pitch);
        CY_CHECK_NEAR(back.x, unit.x, 1e-5F);
        CY_CHECK_NEAR(back.y, unit.y, 1e-5F);
        CY_CHECK_NEAR(back.z, unit.z, 1e-5F);
    }
}

CY_TEST_CASE("netplay wire: an event of the wrong size or with a non-finite value is dropped") {
    NetEvent event;
    cy::u8 bytes[60] = {};
    CY_CHECK_FALSE(decode_event(cy::Span<const cy::u8>(bytes, 59), event));
    CY_CHECK(decode_event(cy::Span<const cy::u8>(bytes, 52), event));
    const f32 infinity = std::numeric_limits<f32>::infinity();
    std::memcpy(bytes + 20, &infinity, sizeof(infinity));
    CY_CHECK_FALSE(decode_event(cy::Span<const cy::u8>(bytes, 52), event));
}
