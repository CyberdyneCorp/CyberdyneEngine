// SPDX-License-Identifier: MIT
#pragma once
#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cstring>

namespace cy::sample::editor_window {
class Bytes {
public:
    void byte(u8 value) { CY_REQUIRE(out_.push_back(value)); }

    void number(u64 value, usize width) {
        for (usize index = 0; index < width; ++index) {
            byte(static_cast<u8>(value >> (index * 8U)));
        }
    }

    void identity(const scene::serialization::EditorId& value) {
        number(value.low, 8);
        number(value.high, 8);
    }

    void real(f32 value) {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        number(bits, 4);
    }

    void text(const char* value) {
        const usize length = std::strlen(value);
        number(length, 4);
        for (usize index = 0; index < length; ++index) {
            byte(static_cast<u8>(value[index]));
        }
    }

    void vec3(f32 x, f32 y, f32 z) {
        byte(6);
        real(x);
        real(y);
        real(z);
    }

    void quat(f32 x, f32 y, f32 z, f32 w) {
        byte(8);
        real(x);
        real(y);
        real(z);
        real(w);
    }

    void header(const scene::serialization::EditorId& document, u32 operations) {
        number(1, 8);
        identity(document);
        text("an edit");
        byte(0);
        text("designer");
        byte(0);
        number(operations, 4);
    }

    [[nodiscard]] cy::Span<const u8> span() const noexcept { return out_.span(); }

private:
    cy::Array<u8> out_{system_allocator(MemoryDomain::Gpu)};
};

}  // namespace cy::sample::editor_window
