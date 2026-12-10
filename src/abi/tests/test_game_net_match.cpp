// SPDX-License-Identifier: MIT
// ABI 1.20's online-match thunks, against a fake `NetMatchBackend`. Issue #82, online lockstep.
//
// The boundary only: UNAVAILABLE offline, the phases, `struct_size` in both directions, and every
// entry reaching its backend. What a real match does is integration.networking_lockstep's and
// integration.game_backend_net_lockstep's.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/net_match.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace {

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

class FakeMatch final : public cy::abi::game::NetMatchBackend {
public:
    CyResult status(CyNetMatchStatus& out) const noexcept override {
        out.role = CY_NET_MATCH_CLIENT;
        out.phase = CY_NET_MATCH_PHASE_RUNNING;
        out.local_slot = 1;
        out.local_team = 2;
        out.slot_count = 2;
        out.input_delay_ticks = 14;
        out.tick = 600;
        out.worst_latency_ms = 250.0F;
        return CY_RESULT_OK;
    }
    CyResult slot(cy::u32 index, CyNetMatchSlot& out) const noexcept override {
        if (index >= 2) {
            return cy::abi::report(CY_RESULT_OUT_OF_RANGE, "no such slot");
        }
        out.kind = CY_NET_SLOT_HUMAN;
        out.team = index + 1;
        out.flags = CY_NET_SLOT_READY | (index == 1 ? CY_NET_SLOT_LOCAL : 0U);
        std::snprintf(out.name, sizeof(out.name), "%s", index == 0 ? "host" : "guest");
        return CY_RESULT_OK;
    }
    CyResult set_ready(bool value) noexcept override {
        ready = value;
        return CY_RESULT_OK;
    }
    CyResult start() noexcept override {
        ++starts;
        return CY_RESULT_OK;
    }
    CyResult pause(bool value) noexcept override {
        paused = value;
        return CY_RESULT_OK;
    }
    CyResult desync(CyNetDesyncReport& out) const noexcept override {
        if (!diverged) {
            return cy::abi::report(CY_RESULT_NOT_FOUND, "no divergence");
        }
        out.flags = CY_NET_MATCH_DESYNC | CY_NET_MATCH_NARROWED | CY_NET_DESYNC_VALUES;
        out.slot = 1;
        out.entity = 7;
        out.diverged_value = 41;
        out.agreed_value = 40;
        std::snprintf(out.field_name, sizeof(out.field_name), "%s", "health");
        return CY_RESULT_OK;
    }
    CyResult unit_owner(cy::u32 unit, cy::u32& out_slot) const noexcept override {
        out_slot = unit % 2U;
        return CY_RESULT_OK;
    }
    CyResult leave() noexcept override {
        ++leaves;
        return CY_RESULT_OK;
    }

    bool ready = false;
    bool paused = false;
    bool diverged = false;
    int starts = 0;
    int leaves = 0;
};

struct MatchHost {
    cy::abi::Host host{cy::system_allocator(cy::MemoryDomain::Scripting)};
    FakeMatch match;

    explicit MatchHost(bool bound = true) {
        if (bound) {
            host.game.net_match = &match;
        }
    }
};

}  // namespace

CY_TEST_CASE("net match: offline, every entry answers UNAVAILABLE") {
    MatchHost fixture(false);
    CyNetMatchStatus status{};
    status.struct_size = sizeof(status);
    CY_CHECK_EQ(table().net_match_status(&fixture.host, &status), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(table().net_match_start(&fixture.host), CY_RESULT_UNAVAILABLE);
    cy::u32 slot = 0;
    CY_CHECK_EQ(table().net_match_unit_owner(&fixture.host, 3, &slot), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(table().net_match_leave(&fixture.host), CY_RESULT_UNAVAILABLE);
}

CY_TEST_CASE("net match: status, slots and the report are read whole or by an older prefix") {
    MatchHost fixture;
    CyNetMatchStatus status{};
    status.struct_size = sizeof(status);
    CY_REQUIRE_EQ(table().net_match_status(&fixture.host, &status), CY_RESULT_OK);
    CY_CHECK_EQ(status.struct_size, sizeof(CyNetMatchStatus));
    CY_CHECK_EQ(status.role, CY_NET_MATCH_CLIENT);
    CY_CHECK_EQ(status.local_team, 2U);
    CY_CHECK_EQ(status.tick, 600U);
    CY_CHECK_EQ(status.worst_latency_ms, 250.0F);

    // A caller that knows only up to `tick`: nothing past it is written.
    CyNetMatchStatus older{};
    older.struct_size = static_cast<cy::u32>(offsetof(CyNetMatchStatus, frontier));
    older.bytes_in = 99;
    CY_REQUIRE_EQ(table().net_match_status(&fixture.host, &older), CY_RESULT_OK);
    CY_CHECK_EQ(older.tick, 600U);
    CY_CHECK_EQ(older.bytes_in, 99U);
    older.struct_size = 3;
    CY_CHECK_EQ(table().net_match_status(&fixture.host, &older), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().net_match_status(&fixture.host, nullptr), CY_RESULT_INVALID_ARGUMENT);

    CyNetMatchSlot slot{};
    slot.struct_size = sizeof(slot);
    CY_REQUIRE_EQ(table().net_match_slot(&fixture.host, 1, &slot), CY_RESULT_OK);
    CY_CHECK_EQ(std::strcmp(slot.name, "guest"), 0);
    CY_CHECK((slot.flags & CY_NET_SLOT_LOCAL) != 0U);
    CY_CHECK_EQ(table().net_match_slot(&fixture.host, 2, &slot), CY_RESULT_OUT_OF_RANGE);

    CyNetDesyncReport report{};
    report.struct_size = sizeof(report);
    CY_CHECK_EQ(table().net_match_desync(&fixture.host, &report), CY_RESULT_NOT_FOUND);
    fixture.match.diverged = true;
    CY_REQUIRE_EQ(table().net_match_desync(&fixture.host, &report), CY_RESULT_OK);
    CY_CHECK_EQ(report.entity, 7U);
    CY_CHECK_EQ(report.diverged_value - report.agreed_value, 1);
    CY_CHECK_EQ(std::strcmp(report.field_name, "health"), 0);

    cy::u32 owner = CY_NET_NO_SLOT;
    CY_CHECK_EQ(table().net_match_unit_owner(&fixture.host, 5, &owner), CY_RESULT_OK);
    CY_CHECK_EQ(owner, 1U);
    CY_CHECK_EQ(table().net_match_unit_owner(&fixture.host, 5, nullptr),
                CY_RESULT_INVALID_ARGUMENT);
}

CY_TEST_CASE("net match: what a person asks for is a frame's, never a fixed step's") {
    MatchHost fixture;
    fixture.host.game.clock.phase = CY_PHASE_FIXED_UPDATE;
    CY_CHECK_EQ(table().net_match_pause(&fixture.host, 1), CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(table().net_match_set_ready(&fixture.host, 1), CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_FALSE(fixture.match.paused);
    // Reading answers in a fixed step: a step that gives orders asks who may.
    cy::u32 owner = CY_NET_NO_SLOT;
    CY_CHECK_EQ(table().net_match_unit_owner(&fixture.host, 4, &owner), CY_RESULT_OK);

    fixture.host.game.clock.phase = CY_PHASE_FRAME_UPDATE;
    CY_CHECK_EQ(table().net_match_pause(&fixture.host, 1), CY_RESULT_OK);
    CY_CHECK(fixture.match.paused);
    CY_CHECK_EQ(table().net_match_set_ready(&fixture.host, 7), CY_RESULT_OK);
    CY_CHECK(fixture.match.ready);
    CY_CHECK_EQ(table().net_match_start(&fixture.host), CY_RESULT_OK);
    CY_CHECK_EQ(table().net_match_leave(&fixture.host), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.match.starts, 1);
    CY_CHECK_EQ(fixture.match.leaves, 1);
}
