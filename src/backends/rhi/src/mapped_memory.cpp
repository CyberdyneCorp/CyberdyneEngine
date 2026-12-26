// SPDX-License-Identifier: MIT
#include <cy/backends/rhi/mapped_memory.h>

#include <algorithm>
#include <cstring>

namespace cy::rhi {

void fill_mapped(void* mapped, u8 value, usize bytes) noexcept {
    // Short enough that the C library copies it with ordinary vector stores.
    constexpr usize kBlock = 1024;
    alignas(64) u8 block[kBlock];
    std::memset(block, value, std::min(bytes, kBlock));
    auto* to = static_cast<u8*>(mapped);
    while (bytes > 0) {
        const usize part = std::min(bytes, kBlock);
        std::memcpy(to, block, part);
        to += part;
        bytes -= part;
    }
}

}  // namespace cy::rhi
