// SPDX-License-Identifier: MIT
#pragma once
// The little-endian writer and reader the cooked records share.

#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

#include <cstring>

namespace cy::import {

inline void put_u32(Array<u8>& out, u32 value) noexcept {
    for (u32 index = 0; index < 4; ++index) {
        (void)out.push_back(static_cast<u8>((value >> (index * 8U)) & 0xFFU));
    }
}

inline void put_u16(Array<u8>& out, u16 value) noexcept {
    (void)out.push_back(static_cast<u8>(value & 0xFFU));
    (void)out.push_back(static_cast<u8>((value >> 8U) & 0xFFU));
}

inline void put_f32(Array<u8>& out, f32 value) noexcept {
    u32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    put_u32(out, bits);
}

[[nodiscard]] inline u32 get_u32(const u8* data) noexcept {
    u32 value = 0;
    for (u32 index = 0; index < 4; ++index) {
        value |= static_cast<u32>(data[index]) << (index * 8U);
    }
    return value;
}

[[nodiscard]] inline u16 get_u16(const u8* data) noexcept {
    return static_cast<u16>(static_cast<u16>(data[0]) | static_cast<u16>(data[1] << 8U));
}

[[nodiscard]] inline f32 get_f32(const u8* data) noexcept {
    const u32 bits = get_u32(data);
    f32 value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

inline void put_u64(Array<u8>& out, u64 value) noexcept {
    put_u32(out, static_cast<u32>(value));
    put_u32(out, static_cast<u32>(value >> 32U));
}

[[nodiscard]] inline u64 get_u64(const u8* data) noexcept {
    return static_cast<u64>(get_u32(data)) | (static_cast<u64>(get_u32(data + 4)) << 32U);
}

}  // namespace cy::import
