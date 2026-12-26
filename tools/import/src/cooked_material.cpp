// SPDX-License-Identifier: MIT
// The cooked standard material record. In cy::import-content, which a game links.

#include <cy/import/model.h>

#include "record_bytes.h"

namespace cy::import {
namespace {

/// The record is 13 little-endian 32-bit words: the version, four base colour lanes, metallic,
/// roughness, three emissive lanes, the alpha mode, the cutoff and the two-sided flag.
constexpr usize kMaterialRecordBytesV1 = usize{13} * 4;
constexpr usize kMaterialRecordBytesV2 = kMaterialRecordBytesV1 + 16 + 4;

}  // namespace

Status write_cooked_material(const StandardMaterial& material, Array<u8>& out) noexcept {
    if (Status reserved = out.reserve(out.size() + kMaterialRecordBytesV2 +
                                      material.base_color_texture_name.size());
        !reserved) {
        return reserved;
    }
    put_u32(out, kCookedMaterialVersion);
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
    put_u64(out, material.base_color_texture.high());
    put_u64(out, material.base_color_texture.low());
    put_u32(out, static_cast<u32>(material.base_color_texture_name.size()));
    if (Status appended = out.append(
            Span<const u8>(reinterpret_cast<const u8*>(material.base_color_texture_name.data()),
                           material.base_color_texture_name.size()));
        !appended) {
        return appended;
    }
    return ok();
}

Status read_cooked_material(Span<const u8> payload, StandardMaterial& out) noexcept {
    if (payload.size() < kMaterialRecordBytesV1) {
        return fail(ErrorCode::InvalidArgument,
                    "a cooked material record is shorter than a header");
    }
    const u8* at = payload.data();
    const u32 version = get_u32(at);
    if (version != 1 && version != kCookedMaterialVersion) {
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
    out.base_color_texture = {};
    out.base_color_texture_name.clear();
    if (version == 1) {
        return ok();
    }
    if (payload.size() < kMaterialRecordBytesV2) {
        return fail(ErrorCode::InvalidArgument, "a cooked material texture link is truncated");
    }
    at += 4;
    out.base_color_texture = AssetId(get_u64(at), get_u64(at + 8));
    const u32 name_length = get_u32(at + 16);
    if (name_length != payload.size() - kMaterialRecordBytesV2) {
        return fail(ErrorCode::InvalidArgument, "a cooked material texture name is truncated");
    }
    out.base_color_texture_name.assign(reinterpret_cast<const char*>(at + 20), name_length);
    return ok();
}

}  // namespace cy::import
