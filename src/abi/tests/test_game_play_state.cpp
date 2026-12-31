// SPDX-License-Identifier: MIT
// `play_state_save` and `play_state_restore` of ABI 1.28 against a fake backend: the phase of each,
// the size asked first, and a host that has none. What is in a state is
// integration.play_navigation's.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/play_state.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <array>

namespace {

using cy::Span;
using cy::u32;
using cy::u64;
using cy::u8;

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

/// A state of four bytes.
class FakeState final : public cy::abi::game::PlayStateBackend {
public:
    static constexpr std::array<u8, 4> kBytes{1, 2, 3, 4};
    u32 taken = 0;
    u64 given = 0;

    CyResult save(Span<u8> out, u64& size) noexcept override {
        size = kBytes.size();
        if (out.empty()) {
            ++taken;
            return CY_RESULT_OK;
        }
        if (out.size() < kBytes.size()) {
            return cy::abi::report(CY_RESULT_BUFFER_TOO_SMALL, "small");
        }
        std::ranges::copy(kBytes, out.begin());
        return CY_RESULT_OK;
    }
    CyResult restore(Span<const u8> bytes) noexcept override {
        given = bytes.size();
        return bytes[0] == 1U ? CY_RESULT_OK
                              : cy::abi::report(CY_RESULT_INVALID_ARGUMENT, "damaged");
    }
};

CY_TEST_CASE("play_state: saved in a frame, restored in a step") {
    cy::abi::Host host(cy::system_allocator(cy::MemoryDomain::Scripting));
    FakeState state;
    std::array<u8, 4> bytes{};
    u64 size = 0;
    const auto save = [&](void* into, u64 capacity) {
        return table().play_state_save(&host, into, capacity, &size);
    };
    const auto restore = [&](u64 count) {
        return table().play_state_restore(&host, bytes.data(), count);
    };
    CY_CHECK_EQ(table().play_state_save(nullptr, nullptr, 0, &size), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().play_state_restore(nullptr, bytes.data(), 4), CY_RESULT_INVALID_ARGUMENT);
    {
        const cy::abi::game::PhaseScope frame(host.game.clock, CY_PHASE_FRAME_UPDATE);
        CY_CHECK_EQ(save(nullptr, 0), CY_RESULT_UNAVAILABLE);
        host.game.state = &state;
        CY_CHECK_EQ(save(nullptr, 0), CY_RESULT_OK);
        CY_CHECK_EQ(size, 4U);
        CY_CHECK_EQ(save(nullptr, 4), CY_RESULT_INVALID_ARGUMENT);
        size = 0;
        CY_CHECK_EQ(save(bytes.data(), 3), CY_RESULT_BUFFER_TOO_SMALL);
        CY_CHECK_EQ(size, 4U);
        CY_CHECK_EQ(save(bytes.data(), 4), CY_RESULT_OK);
        CY_CHECK(bytes == FakeState::kBytes);
        CY_CHECK_EQ(state.taken, 1U);
        CY_CHECK_EQ(table().play_state_save(&host, nullptr, 0, nullptr),
                    CY_RESULT_INVALID_ARGUMENT);
        CY_CHECK_EQ(restore(4), CY_RESULT_PERMISSION_DENIED);
    }
    {
        const cy::abi::game::PhaseScope step(host.game.clock, CY_PHASE_FIXED_UPDATE);
        CY_CHECK_EQ(save(nullptr, 0), CY_RESULT_PERMISSION_DENIED);
        CY_CHECK_EQ(restore(0), CY_RESULT_INVALID_ARGUMENT);
        CY_CHECK_EQ(restore(4), CY_RESULT_OK);
        CY_CHECK_EQ(state.given, 4U);
        bytes[0] = 9;
        CY_CHECK_EQ(restore(4), CY_RESULT_INVALID_ARGUMENT);
    }
    cy::abi::clear_last_error();
}

}  // namespace
