// SPDX-License-Identifier: MIT
// ABI 1.19's online-play thunks, against a fake `NetworkBackend`. Issue #82.
//
// The boundary only: phases, argument checks, `struct_size` in both directions, the resimulation
// drop, and UNAVAILABLE with nothing bound. What a session does is
// integration.game_backend_netplay's.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/network.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ecs/world.h>
#include <cy/test/test.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>

namespace {

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

/// A backend that records what reached it and answers from a fixed picture of a session.
class FakeNetwork final : public cy::abi::game::NetworkBackend {
public:
    CyResult launch(CyNetLaunch& out) const noexcept override {
        out.request = CY_NET_LAUNCH_JOIN;
        std::strcpy(out.address, "127.0.0.1:27016");
        out.server_key[0] = 0xAB;
        return CY_RESULT_OK;
    }
    CyResult replicate(::CyWorld_T&, CyComponentTypeId component,
                       cy::Span<const CyNetField> fields) noexcept override {
        ++calls;
        replicated_component = component;
        replicated_fields = static_cast<cy::u32>(fields.size());
        last_field = fields.empty() ? "" : fields[0].name;
        return CY_RESULT_OK;
    }
    CyResult host(const CyNetSessionDesc& desc) noexcept override {
        ++calls;
        hosted = desc;
        return CY_RESULT_OK;
    }
    CyResult join(const CyNetSessionDesc& desc) noexcept override {
        ++calls;
        joined = desc;
        return CY_RESULT_OK;
    }
    CyResult leave() noexcept override {
        ++calls;
        return CY_RESULT_OK;
    }
    CyResult status(CyNetStatus& out) const noexcept override {
        out.role = CY_NET_ROLE_CLIENT;
        out.phase = CY_NET_PHASE_CONNECTED;
        out.local_player = 3;
        out.players = 2;
        out.round_trip_ms = 104;
        out.corrected = 5;
        return CY_RESULT_OK;
    }
    CyResult players(cy::Span<CyNetPlayerInfo> out, cy::u32& out_count) const noexcept override {
        const CyNetPlayer ids[] = {1, 3};
        out_count = 0;
        for (const CyNetPlayer id : ids) {
            if (out.size() == 0U) {
                ++out_count;  // asked for the count
            } else if (out_count < out.size()) {
                out[out_count].player = id;
                out[out_count].flags = id == 3 ? CY_NET_PLAYER_LOCAL : 0U;
                ++out_count;
            }
        }
        return CY_RESULT_OK;
    }
    CyResult submit(const CyNetInput& input) noexcept override {
        ++calls;
        submitted = input;
        return CY_RESULT_OK;
    }
    CyResult input(CyNetPlayer player, CyNetInput& out) const noexcept override {
        if (player != 2) {
            return cy::abi::report(CY_RESULT_NOT_FOUND, "nothing applied");
        }
        out.buttons = CY_NET_BUTTON_FIRE;
        out.sequence = 77;
        return CY_RESULT_OK;
    }
    CyResult hitscan(const CyNetShot& shot, CyNetHit& out) noexcept override {
        ++calls;
        last_shot = shot;
        out.kind = CY_NET_HIT_PLAYER;
        out.player = 1;
        out.distance = 12.5F;
        return CY_RESULT_OK;
    }
    CyResult send(const CyNetEvent& event) noexcept override {
        ++calls;
        sent = event;
        return CY_RESULT_OK;
    }
    CyResult events(cy::u64 first, cy::Span<CyNetEvent> out,
                    cy::u32& out_count) const noexcept override {
        out_count = 0;
        for (cy::u64 number = first; number <= 4; ++number) {
            if (out.size() != 0U && out_count < out.size()) {
                out[out_count].number = number;
            }
            ++out_count;
        }
        if (out.size() != 0U && out_count > out.size()) {
            out_count = static_cast<cy::u32>(out.size());
        }
        return CY_RESULT_OK;
    }
    CyResult control(CyNetPlayer player, const CyNetControl& control) noexcept override {
        ++calls;
        controlled = player;
        last_control = control;
        return CY_RESULT_OK;
    }

    int calls = 0;
    CyComponentTypeId replicated_component = 0;
    cy::u32 replicated_fields = 0;
    std::string last_field;
    CyNetSessionDesc hosted{};
    CyNetSessionDesc joined{};
    CyNetInput submitted{};
    CyNetShot last_shot{};
    CyNetEvent sent{};
    CyNetPlayer controlled = 0;
    CyNetControl last_control{};
};

struct NetHost {
    cy::abi::Host host{cy::system_allocator(cy::MemoryDomain::Scripting)};
    FakeNetwork network;

    NetHost() { host.game.network = &network; }
    void phase(CyPhase phase) noexcept { host.game.clock.phase = phase; }
};

[[nodiscard]] CyNetSessionDesc session() noexcept {
    CyNetSessionDesc desc{};
    desc.struct_size = sizeof(desc);
    desc.max_players = 4;
    desc.avatar = 0x100000005ULL;
    desc.radius = 0.3F;
    desc.interpolation_delay = 0.1F;
    desc.address = "127.0.0.1:27016";
    return desc;
}

[[nodiscard]] CyNetInput stride() noexcept {
    CyNetInput input{};
    input.struct_size = sizeof(input);
    input.velocity[0] = 4.0F;
    input.aim_direction[2] = -1.0F;
    input.buttons = CY_NET_BUTTON_FIRE;
    return input;
}

}  // namespace

CY_TEST_CASE("net: hosting, joining and replication are configuration, refused in a step") {
    NetHost fixture;
    const CyNetSessionDesc desc = session();
    CY_CHECK_EQ(table().net_host(&fixture.host, &desc), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.network.hosted.max_players, 4U);
    CY_CHECK_EQ(table().net_join(&fixture.host, &desc), CY_RESULT_OK);
    CY_CHECK_EQ(std::string(fixture.network.joined.address), "127.0.0.1:27016");
    fixture.phase(CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(table().net_host(&fixture.host, &desc), CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(table().net_leave(&fixture.host), CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(fixture.network.calls, 2);
}

CY_TEST_CASE("net: a session's bad numbers are refused before the backend sees them") {
    NetHost fixture;
    for (const auto& spoil : {+[](CyNetSessionDesc& d) { d.radius = -0.1F; },
                              +[](CyNetSessionDesc& d) { d.interpolation_delay = NAN; },
                              +[](CyNetSessionDesc& d) { d.max_players = 1; },
                              +[](CyNetSessionDesc& d) { d.max_players = 9; },
                              +[](CyNetSessionDesc& d) { d.spawn_count = 2; },
                              +[](CyNetSessionDesc& d) { d.struct_size = 3; }}) {
        CyNetSessionDesc desc = session();
        spoil(desc);
        CY_CHECK_EQ(table().net_host(&fixture.host, &desc), CY_RESULT_INVALID_ARGUMENT);
    }
    CyNetSessionDesc nowhere = session();
    nowhere.address = "";
    CY_CHECK_EQ(table().net_join(&fixture.host, &nowhere), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().net_host(&fixture.host, nullptr), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(fixture.network.calls, 0);
}

CY_TEST_CASE("net: a replicated field has a name and an audience") {
    NetHost fixture;
    cy::abi::World* world = nullptr;
    CyNetField fields[2] = {};
    fields[0].struct_size = sizeof(CyNetField);
    fields[0].name = "health";
    fields[0].audience = CY_NET_TO_EVERYONE;
    fields[1].struct_size = sizeof(CyNetField);
    fields[1].name = "ammo";
    fields[1].audience = CY_NET_TO_OWNER;
    // No world: refused.
    CY_CHECK_EQ(table().net_replicate(&fixture.host, world, 3, fields, 2),
                CY_RESULT_INVALID_ARGUMENT);
    cy::ecs::World ecs(cy::system_allocator(cy::MemoryDomain::World));
    CY_REQUIRE(ecs.initialize().has_value());
    cy::abi::World binding(cy::system_allocator(cy::MemoryDomain::Scripting), ecs);
    CY_CHECK_EQ(table().net_replicate(&fixture.host, &binding, 3, fields, 2), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.network.replicated_fields, 2U);
    CY_CHECK_EQ(fixture.network.last_field, "health");
    fields[1].audience = 7;
    CY_CHECK_EQ(table().net_replicate(&fixture.host, &binding, 3, fields, 2),
                CY_RESULT_INVALID_ARGUMENT);
    fields[1].audience = CY_NET_TO_OTHERS;
    fields[1].name = nullptr;
    CY_CHECK_EQ(table().net_replicate(&fixture.host, &binding, 3, fields, 2),
                CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().net_replicate(&fixture.host, &binding, 3, nullptr, 1),
                CY_RESULT_INVALID_ARGUMENT);
}

CY_TEST_CASE("net: an input is a fixed step's, finite, and dropped while resimulating") {
    NetHost fixture;
    const CyNetInput input = stride();
    CY_CHECK_EQ(table().net_submit(&fixture.host, &input), CY_RESULT_PERMISSION_DENIED);
    fixture.phase(CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(table().net_submit(&fixture.host, &input), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.network.submitted.velocity[0], 4.0F);
    for (const auto& spoil : {+[](CyNetInput& i) { i.velocity[1] = INFINITY; },
                              +[](CyNetInput& i) { i.jump_speed = -1.0F; },
                              +[](CyNetInput& i) { i.aim_origin[0] = NAN; },
                              +[](CyNetInput& i) { i.buttons = 0x100U; }}) {
        CyNetInput spoiled = stride();
        spoil(spoiled);
        CY_CHECK_EQ(table().net_submit(&fixture.host, &spoiled), CY_RESULT_INVALID_ARGUMENT);
    }
    const int before = fixture.network.calls;
    fixture.host.game.clock.flags = CY_TIME_RESIMULATING;
    CY_CHECK_EQ(table().net_submit(&fixture.host, &input), CY_RESULT_OK);
    CyNetEvent event{};
    event.struct_size = sizeof(event);
    CY_CHECK_EQ(table().net_send(&fixture.host, &event), CY_RESULT_OK);
    CyNetControl control{};
    control.struct_size = sizeof(control);
    CY_CHECK_EQ(table().net_control(&fixture.host, 2, &control), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.network.calls, before);
}

CY_TEST_CASE("net: status, players, inputs and events answer in their own sizes") {
    NetHost fixture;
    CyNetStatus status{};
    status.struct_size = sizeof(status);
    CY_CHECK_EQ(table().net_status(&fixture.host, &status), CY_RESULT_OK);
    CY_CHECK_EQ(status.phase, CY_NET_PHASE_CONNECTED);
    CY_CHECK_EQ(status.local_player, 3U);
    CY_CHECK_EQ(status.round_trip_ms, 104U);
    // A caller compiled before `corrected` existed gets its prefix and nothing past it.
    CyNetStatus older{};
    older.struct_size = static_cast<uint32_t>(offsetof(CyNetStatus, corrected));
    older.corrected = 99;
    CY_CHECK_EQ(table().net_status(&fixture.host, &older), CY_RESULT_OK);
    CY_CHECK_EQ(older.round_trip_ms, 104U);
    CY_CHECK_EQ(older.corrected, 99U);

    uint32_t count = 0;
    CY_CHECK_EQ(table().net_players(&fixture.host, nullptr, 0, &count), CY_RESULT_OK);
    CY_CHECK_EQ(count, 2U);
    CyNetPlayerInfo players[1] = {};
    CY_CHECK_EQ(table().net_players(&fixture.host, players, 1, &count), CY_RESULT_OK);
    CY_CHECK_EQ(count, 1U);
    CY_CHECK_EQ(players[0].player, 1U);
    CY_CHECK_EQ(table().net_players(&fixture.host, nullptr, 3, &count),
                CY_RESULT_INVALID_ARGUMENT);

    CyNetLaunch launch{};
    launch.struct_size = sizeof(launch);
    CY_CHECK_EQ(table().net_launch(&fixture.host, &launch), CY_RESULT_OK);
    CY_CHECK_EQ(launch.request, CY_NET_LAUNCH_JOIN);
    CY_CHECK_EQ(launch.server_key[0], 0xABU);

    fixture.phase(CY_PHASE_FIXED_UPDATE);
    CyNetInput applied{};
    applied.struct_size = sizeof(applied);
    CY_CHECK_EQ(table().net_input(&fixture.host, 2, &applied), CY_RESULT_OK);
    CY_CHECK_EQ(applied.sequence, 77U);
    CY_CHECK_EQ(table().net_input(&fixture.host, 4, &applied), CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(table().net_input(&fixture.host, 0, &applied), CY_RESULT_INVALID_ARGUMENT);

    CyNetEvent events[2] = {};
    CY_CHECK_EQ(table().net_events(&fixture.host, 2, events, 2, &count), CY_RESULT_OK);
    CY_CHECK_EQ(count, 2U);
    CY_CHECK_EQ(events[1].number, 3U);
    CY_CHECK_EQ(table().net_events(&fixture.host, 1, nullptr, 0, &count), CY_RESULT_OK);
    CY_CHECK_EQ(count, 4U);
}

CY_TEST_CASE("net: a shot and a control are a fixed step's and checked") {
    NetHost fixture;
    CyNetShot shot{};
    shot.struct_size = sizeof(shot);
    shot.range = 100.0F;
    shot.mask = 0x7;
    CyNetHit hit{};
    hit.struct_size = sizeof(hit);
    CY_CHECK_EQ(table().net_hitscan(&fixture.host, &shot, &hit), CY_RESULT_PERMISSION_DENIED);
    fixture.phase(CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(table().net_hitscan(&fixture.host, &shot, &hit), CY_RESULT_OK);
    CY_CHECK_EQ(hit.kind, CY_NET_HIT_PLAYER);
    CY_CHECK_EQ(hit.distance, 12.5F);
    shot.range = 0.0F;
    CY_CHECK_EQ(table().net_hitscan(&fixture.host, &shot, &hit), CY_RESULT_INVALID_ARGUMENT);
    shot.range = 10.0F;
    shot.layer = 40;
    CY_CHECK_EQ(table().net_hitscan(&fixture.host, &shot, &hit), CY_RESULT_INVALID_ARGUMENT);

    CyNetControl control{};
    control.struct_size = sizeof(control);
    control.flags = CY_NET_CONTROL_TELEPORT;
    control.feet[0] = 6.0F;
    CY_CHECK_EQ(table().net_control(&fixture.host, 2, &control), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.network.controlled, 2U);
    CY_CHECK_EQ(fixture.network.last_control.feet[0], 6.0F);
    control.flags = 0x80U;
    CY_CHECK_EQ(table().net_control(&fixture.host, 2, &control), CY_RESULT_INVALID_ARGUMENT);
    control.flags = 0;
    control.feet[1] = NAN;
    CY_CHECK_EQ(table().net_control(&fixture.host, 2, &control), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().net_control(&fixture.host, 0, &control), CY_RESULT_INVALID_ARGUMENT);

    CyNetEvent event{};
    event.struct_size = sizeof(event);
    event.type = 9;
    event.values[3] = NAN;
    CY_CHECK_EQ(table().net_send(&fixture.host, &event), CY_RESULT_INVALID_ARGUMENT);
    event.values[3] = 1.0F;
    CY_CHECK_EQ(table().net_send(&fixture.host, &event), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.network.sent.type, 9U);
}

CY_TEST_CASE("net: with no session bound every entry answers UNAVAILABLE, and a null engine fails") {
    cy::abi::Host bare{cy::system_allocator(cy::MemoryDomain::Scripting)};
    CyNetStatus status{};
    status.struct_size = sizeof(status);
    CY_CHECK_EQ(table().net_status(&bare, &status), CY_RESULT_UNAVAILABLE);
    const CyNetSessionDesc desc = session();
    CY_CHECK_EQ(table().net_host(&bare, &desc), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(table().net_status(nullptr, &status), CY_RESULT_INVALID_ARGUMENT);
}
