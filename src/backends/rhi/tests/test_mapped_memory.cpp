// SPDX-License-Identifier: MIT
#include <cy/backends/rhi/mapped_memory.h>
#include <cy/test/test.h>

#include <algorithm>
#include <array>
#include <cstddef>

CY_TEST_CASE("a mapped fill writes every byte it was asked for and none beside them") {
    using namespace cy;
    constexpr usize kGuard = 7;
    constexpr u8 kUntouched = 0x5A;
    // Around the block the fill copies, where a wrong last part would show.
    for (const usize bytes :
         {usize{0}, usize{1}, usize{1023}, usize{1024}, usize{1025}, usize{2500}}) {
        for (const u8 value : {u8{0}, u8{0xFF}}) {
            std::array<u8, 2500 + (2 * kGuard)> memory{};
            memory.fill(kUntouched);
            rhi::fill_mapped(memory.data() + kGuard, value, bytes);
            const u8* const from = memory.data() + kGuard;
            const u8* const to = from + bytes;
            const u8* const end = memory.data() + memory.size();
            CY_CHECK_EQ(std::count(from, to, value), static_cast<std::ptrdiff_t>(bytes));
            CY_CHECK_EQ(std::count(from - kGuard, from, kUntouched),
                        static_cast<std::ptrdiff_t>(kGuard));
            CY_CHECK_EQ(std::count(to, end, kUntouched), end - to);
        }
    }
}
