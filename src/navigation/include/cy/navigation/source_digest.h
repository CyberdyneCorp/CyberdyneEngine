// SPDX-License-Identifier: MIT
#pragma once
// The digest navigation names stored things by: 64-bit FNV-1a over values written little-endian.
// It is the same on every platform and in every process, where the engine's `hash_bytes` is seeded
// per process and cannot be stored.

#include <cy/core/base/types.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>

#include <cstring>
#include <string_view>

namespace cy::navigation {

/// Names what a bake was made from, so that a recorded number says whether it still is that.
class SourceDigest {
public:
    void u8_value(u8 value) noexcept {
        state_ ^= value;
        state_ *= kPrime;
    }
    void u32_value(u32 value) noexcept {
        for (u32 shift = 0; shift < 32; shift += 8) {
            u8_value(static_cast<u8>((value >> shift) & 0xFFU));
        }
    }
    void u64_value(u64 value) noexcept {
        u32_value(static_cast<u32>(value & 0xFFFF'FFFFU));
        u32_value(static_cast<u32>(value >> 32U));
    }
    void i32_value(i32 value) noexcept { u32_value(static_cast<u32>(value)); }
    /// By bits, with -0 folded into +0 so equal values digest equal.
    void f32_value(f32 value) noexcept {
        const f32 folded = (value == 0.0F) ? 0.0F : value;
        u32 bits = 0;
        std::memcpy(&bits, &folded, sizeof(bits));
        u32_value(bits);
    }
    void f64_value(f64 value) noexcept {
        const f64 folded = (value == 0.0) ? 0.0 : value;
        u64 bits = 0;
        std::memcpy(&bits, &folded, sizeof(bits));
        u64_value(bits);
    }
    void vec3(Vec3 value) noexcept {
        f32_value(value.x);
        f32_value(value.y);
        f32_value(value.z);
    }
    void aabb(const Aabb& value) noexcept {
        vec3(value.min);
        vec3(value.max);
    }
    /// Its length and then its bytes, so that two texts in a row cannot be read as two others.
    void text(std::string_view value) noexcept {
        u64_value(value.size());
        for (const char each : value) {
            u8_value(static_cast<u8>(each));
        }
    }

    [[nodiscard]] u64 value() const noexcept { return state_; }

private:
    static constexpr u64 kOffset = 0xcbf29ce484222325ULL;
    static constexpr u64 kPrime = 0x100000001b3ULL;
    u64 state_ = kOffset;
};

}  // namespace cy::navigation
