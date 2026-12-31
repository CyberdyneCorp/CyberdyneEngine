// SPDX-License-Identifier: MIT
// The cooked standard material record. In cy::import-content, which a game links.

#include <cy/import/model.h>

#include <algorithm>

#include "record_bytes.h"

namespace cy::import {
namespace {

/// Every version begins with 13 little-endian 32-bit words: the version, four base colour lanes,
/// metallic, roughness, three emissive lanes, the alpha mode, the cutoff and the two-sided flag.
/// Version 2 adds the base colour's texture: its id, and its name with the length before it.
/// Version 3 has that for every map, and before them a word with two bits a map and axis of wrap.
/// Version 4 is a see-through material: version 3 with how much light it lets through before those.
constexpr usize kFactorBytes = usize{13} * 4;
constexpr usize kLinkBytes = 16 + 4;
constexpr u32 kVersionOneTexture = 2;
constexpr u32 kVersionEveryMap = 3;
constexpr u32 kBlended = 2;
constexpr u32 kWrapBits = 2;
constexpr u32 kWrapMask = (1U << kWrapBits) - 1U;

[[nodiscard]] bool lets_light_through(const StandardMaterial& material) noexcept {
    return material.alpha_mode == kBlended || material.transmission > 0.0f;
}

/// Whether the record needs version 3. What does not is written as version 2 always wrote it, so
/// a model with colours alone cooks to the bytes it had before there were other maps.
[[nodiscard]] bool needs_every_map(const StandardMaterial& material) noexcept {
    return !material.maps[0].repeats() ||
           std::any_of(material.maps + 1, material.maps + kStandardMapCount,
                       [](const StandardMapLink& map) {
                           return !map.texture.is_nil() || !map.name.empty();
                       });
}

/// The lowest version that holds all that the material says.
[[nodiscard]] u32 version_of(const StandardMaterial& material) noexcept {
    if (lets_light_through(material)) {
        return kCookedMaterialVersion;
    }
    return needs_every_map(material) ? kVersionEveryMap : kVersionOneTexture;
}

[[nodiscard]] Status put_link(Array<u8>& out, const StandardMapLink& map) noexcept {
    put_u64(out, map.texture.high());
    put_u64(out, map.texture.low());
    put_u32(out, static_cast<u32>(map.name.size()));
    return out.append(
        Span<const u8>(reinterpret_cast<const u8*>(map.name.data()), map.name.size()));
}

/// Read one link and step over it. False when the bytes end first.
[[nodiscard]] bool take_link(Span<const u8>& bytes, StandardMapLink& map) noexcept {
    if (bytes.size() < kLinkBytes) {
        return false;
    }
    const u8* at = bytes.data();
    map.texture = AssetId(get_u64(at), get_u64(at + 8));
    const u32 length = get_u32(at + 16);
    if (length > bytes.size() - kLinkBytes) {
        return false;
    }
    map.name.assign(reinterpret_cast<const char*>(at + kLinkBytes), length);
    bytes = Span<const u8>(at + kLinkBytes + length, bytes.size() - kLinkBytes - length);
    return true;
}

[[nodiscard]] u32 wraps_of(const StandardMaterial& material) noexcept {
    u32 bits = 0;
    u32 shift = 0;
    for (const StandardMapLink& map : material.maps) {
        for (const TextureWrap wrap : map.wrap) {
            bits |= static_cast<u32>(wrap) << shift;
            shift += kWrapBits;
        }
    }
    return bits;
}

[[nodiscard]] bool read_wraps(u32 bits, StandardMaterial& out) noexcept {
    for (StandardMapLink& map : out.maps) {
        for (TextureWrap& wrap : map.wrap) {
            const u32 value = bits & kWrapMask;
            if (value > static_cast<u32>(TextureWrap::Mirror)) {
                return false;
            }
            wrap = static_cast<TextureWrap>(value);
            bits >>= kWrapBits;
        }
    }
    return bits == 0;
}

}  // namespace

Status write_cooked_material(const StandardMaterial& material, Array<u8>& out) noexcept {
    const u32 version = version_of(material);
    const usize links = version >= kVersionEveryMap ? kStandardMapCount : 1;
    usize bytes = kFactorBytes + 8;
    for (usize index = 0; index < links; ++index) {
        bytes += kLinkBytes + material.maps[index].name.size();
    }
    if (Status reserved = out.reserve(out.size() + bytes); !reserved) {
        return reserved;
    }
    put_u32(out, version);
    for (const f32 lane : material.base_colour) {
        put_f32(out, lane);
    }
    put_f32(out, material.metallic);
    put_f32(out, material.roughness);
    for (const f32 lane : material.emissive) {
        put_f32(out, lane);
    }
    put_u32(out, material.alpha_mode);
    put_f32(out, material.alpha_cutoff);
    put_u32(out, material.double_sided ? 1U : 0U);
    if (version == kCookedMaterialVersion) {
        put_f32(out, material.transmission);
    }
    if (version >= kVersionEveryMap) {
        put_u32(out, wraps_of(material));
    }
    for (usize index = 0; index < links; ++index) {
        if (Status put = put_link(out, material.maps[index]); !put) {
            return put;
        }
    }
    return ok();
}

Status read_cooked_material(Span<const u8> payload, StandardMaterial& out) noexcept {
    if (payload.size() < kFactorBytes) {
        return fail(ErrorCode::InvalidArgument,
                    "a cooked material record is shorter than a header");
    }
    const u8* at = payload.data();
    const u32 version = get_u32(at);
    if (version == 0 || version > kCookedMaterialVersion) {
        return fail(ErrorCode::InvalidArgument,
                    "a cooked material record at a version this build does not read");
    }
    at += 4;
    for (f32& lane : out.base_colour) {
        lane = get_f32(at);
        at += 4;
    }
    out.metallic = get_f32(at);
    at += 4;
    out.roughness = get_f32(at);
    at += 4;
    for (f32& lane : out.emissive) {
        lane = get_f32(at);
        at += 4;
    }
    out.alpha_mode = get_u32(at);
    at += 4;
    out.alpha_cutoff = get_f32(at);
    at += 4;
    out.double_sided = get_u32(at) != 0U;
    for (StandardMapLink& map : out.maps) {
        map = StandardMapLink{};
    }
    out.see_through = version == kCookedMaterialVersion;
    out.transmission = 0.0f;
    Span<const u8> rest(payload.data() + kFactorBytes, payload.size() - kFactorBytes);
    if (version == 1) {
        return ok();
    }
    if (out.see_through) {
        if (rest.size() < 4) {
            return fail(ErrorCode::InvalidArgument, "a cooked see-through material is truncated");
        }
        out.transmission = get_f32(rest.data());
        rest = Span<const u8>(rest.data() + 4, rest.size() - 4);
    }
    if (version >= kVersionEveryMap) {
        if (rest.size() < 4 || !read_wraps(get_u32(rest.data()), out)) {
            return fail(ErrorCode::InvalidArgument,
                        "a cooked material's texture wrap is not one this build knows");
        }
        rest = Span<const u8>(rest.data() + 4, rest.size() - 4);
    }
    const usize links = version >= kVersionEveryMap ? kStandardMapCount : 1;
    for (usize index = 0; index < links; ++index) {
        if (!take_link(rest, out.maps[index])) {
            return fail(ErrorCode::InvalidArgument, "a cooked material texture link is truncated");
        }
    }
    if (!rest.empty()) {
        return fail(ErrorCode::InvalidArgument, "a cooked material with bytes after its textures");
    }
    return ok();
}

}  // namespace cy::import
