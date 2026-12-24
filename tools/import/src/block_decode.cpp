// SPDX-License-Identifier: MIT
// See block_decode.h.

#include <cy/import/block_decode.h>

#include <algorithm>
#include <cstring>

namespace cy::import {
namespace {

/// BC7's four-bit index weights, as the format tabulates them.
constexpr u32 kWeights4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

/// Reads a block's fields in order, each least significant bit first.
class BlockReader {
public:
    explicit BlockReader(const u8* block) noexcept : block_(block) {}

    [[nodiscard]] u32 take(u32 count) noexcept {
        u32 value = 0;
        for (u32 bit = 0; bit < count; ++bit, ++cursor_) {
            value |= static_cast<u32>((block_[cursor_ / 8U] >> (cursor_ % 8U)) & 1U) << bit;
        }
        return value;
    }

private:
    const u8* block_;
    u32 cursor_ = 0;
};

[[nodiscard]] bool decode_block(const u8* block, TextureFormat format, u8 rgba[64]) noexcept {
    if (format == TextureFormat::BC7) {
        return decode_bc7_block(block, rgba);
    }
    u8 red[16];
    u8 green[16] = {};
    decode_bc4_block(block, red);
    if (format == TextureFormat::BC5) {
        decode_bc4_block(block + 8, green);
    }
    for (usize texel = 0; texel < 16U; ++texel) {
        const u8 decoded[4] = {red[texel], green[texel], 0, 255};
        std::memcpy(rgba + (texel * 4U), decoded, sizeof(decoded));
    }
    return true;
}

[[nodiscard]] usize block_bytes(TextureFormat format) noexcept {
    return format == TextureFormat::BC4 ? 8U : 16U;
}

/// One level's blocks into `texels`, which holds exactly the level. A block past the edge is cut.
[[nodiscard]] bool decode_level(const u8* blocks, u32 width, u32 height, TextureFormat format,
                                u8* texels) noexcept {
    const u32 across = (width + 3U) / 4U;
    const u32 count = across * ((height + 3U) / 4U);
    for (u32 index = 0; index < count; ++index) {
        u8 rgba[64];
        if (!decode_block(blocks + (index * block_bytes(format)), format, rgba)) {
            return false;
        }
        const u32 left = (index % across) * 4U;
        const u32 top = (index / across) * 4U;
        const usize kept = static_cast<usize>(std::min(width - left, 4U)) * 4U;
        for (u32 row = 0; row < std::min(height - top, 4U); ++row) {
            const usize at = ((static_cast<usize>(top + row) * width) + left) * 4U;
            std::memcpy(texels + at, rgba + (static_cast<usize>(row) * 16U), kept);
        }
    }
    return true;
}

}  // namespace

bool decode_bc7_block(const u8 block[16], u8 rgba[64]) noexcept {
    BlockReader bits(block);
    if (bits.take(7) != 1U << 6U) {
        return false;
    }
    u32 ends[2][4];
    for (u32 channel = 0; channel < 4U; ++channel) {
        ends[0][channel] = bits.take(7) << 1U;
        ends[1][channel] = bits.take(7) << 1U;
    }
    for (auto& end : ends) {
        const u32 low_bit = bits.take(1);
        for (u32& channel : end) {
            channel |= low_bit;
        }
    }
    for (usize texel = 0; texel < 16U; ++texel) {
        // The first index is one bit short: its high bit is always zero.
        const u32 weight = kWeights4[bits.take(texel == 0 ? 3U : 4U)];
        for (usize channel = 0; channel < 4U; ++channel) {
            const u32 blend = (ends[0][channel] * (64U - weight)) + (ends[1][channel] * weight);
            rgba[(texel * 4U) + channel] = static_cast<u8>((blend + 32U) >> 6U);
        }
    }
    return true;
}

void decode_bc4_block(const u8 block[8], u8 values[16]) noexcept {
    const u32 first = block[0];
    const u32 second = block[1];
    // Six values between the ends, or four with zero and 255 when the first is not the greater.
    const u32 steps = first > second ? 7U : 5U;
    u32 palette[8] = {first, second, 0, 0, 0, 0, 0, 255};
    for (u32 step = 1; step < steps; ++step) {
        palette[step + 1U] = (((steps - step) * first) + (step * second)) / steps;
    }
    u64 indices = 0;
    for (u32 byte = 0; byte < 6U; ++byte) {
        indices |= static_cast<u64>(block[2U + byte]) << (byte * 8U);
    }
    for (u32 texel = 0; texel < 16U; ++texel) {
        values[texel] = static_cast<u8>(palette[(indices >> (texel * 3U)) & 7U]);
    }
}

Status decode_mip_chain(Span<const u8> blocks, u32 width, u32 height, u32 mip_count,
                        u32 first_level, TextureFormat format, Array<u8>& out) noexcept {
    if (format != TextureFormat::BC7 && format != TextureFormat::BC5 &&
        format != TextureFormat::BC4) {
        return fail(ErrorCode::Unsupported, "this build decodes BC7 mode 6, BC5 and BC4");
    }
    usize cursor = 0;
    for (u32 level = 0; level < mip_count; ++level) {
        const u32 across = std::max(width >> level, 1U);
        const u32 down = std::max(height >> level, 1U);
        const usize bytes =
            static_cast<usize>((across + 3U) / 4U) * ((down + 3U) / 4U) * block_bytes(format);
        if (blocks.size() - cursor < bytes) {
            return fail(ErrorCode::InvalidArgument, "a compressed mip chain is cut short");
        }
        if (level >= first_level) {
            const usize at = out.size();
            if (Status grown = out.resize(at + (static_cast<usize>(across) * down * 4U)); !grown) {
                return grown;
            }
            if (!decode_level(blocks.data() + cursor, across, down, format, out.data() + at)) {
                return fail(ErrorCode::Unsupported, "a BC7 block is not mode 6");
            }
        }
        cursor += bytes;
    }
    return ok();
}

}  // namespace cy::import
