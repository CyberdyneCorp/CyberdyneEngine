// SPDX-License-Identifier: MIT
// A mesh as every importer hands it on, and its cooked payload. In cy::import-content, which a game
// links: reading a cooked mesh takes no parser and no mesh processing.

#include <cy/import/gltf.h>
#include <cy/import/mesh.h>

#include "record_bytes.h"

namespace cy::import {

// --- MeshData ------------------------------------------------------------------------------------

Status MeshData::validate() const noexcept {
    const usize count = positions.size();
    if (count == 0 && indices.empty()) {
        return ok();
    }
    if (!normals.empty() && normals.size() != count) {
        return fail(ErrorCode::InvalidArgument, "the mesh has a normal count unlike its vertices");
    }
    if (!uvs.empty() && uvs.size() != count) {
        return fail(ErrorCode::InvalidArgument, "the mesh has a uv count unlike its vertices");
    }
    if (!uv2.empty() && uv2.size() != count) {
        return fail(ErrorCode::InvalidArgument, "the mesh has a uv2 count unlike its vertices");
    }
    if (!skin.empty() && skin.size() != count) {
        return fail(ErrorCode::InvalidArgument,
                    "the mesh has a skin influence count unlike its vertices");
    }
    if (!tangents.empty() && tangents.size() != count) {
        return fail(ErrorCode::InvalidArgument, "the mesh has a tangent count unlike its vertices");
    }
    if (indices.size() % 3 != 0) {
        return fail(ErrorCode::InvalidArgument,
                    "the mesh's index count is not a multiple of three");
    }
    for (const u32 index : indices) {
        if (index >= count) {
            return fail(ErrorCode::OutOfRange, "the mesh has an index past its last vertex");
        }
    }
    usize covered = 0;
    for (const MeshSection& section : sections) {
        if (section.first_index != covered) {
            return fail(ErrorCode::InvalidArgument,
                        "the mesh's sections do not tile its index list in order");
        }
        if (section.index_count % 3 != 0) {
            return fail(ErrorCode::InvalidArgument,
                        "a mesh section's index count is not a multiple of three");
        }
        covered += section.index_count;
    }
    if (!sections.empty() && covered != indices.size()) {
        return fail(ErrorCode::InvalidArgument, "the mesh's sections do not cover its index list");
    }
    return ok();
}

Aabb MeshData::bounds() const noexcept {
    Aabb box = Aabb::empty();
    for (const Vec3& position : positions) {
        box.min = cwise_min(box.min, position);
        box.max = cwise_max(box.max, position);
    }
    return box;
}

void MeshData::clear() noexcept {
    positions.clear();
    normals.clear();
    uvs.clear();
    uv2.clear();
    tangents.clear();
    skin.clear();
    indices.clear();
    sections.clear();
}

// --- The cooked mesh payload ---------------------------------------------------------------------

Status write_cooked_mesh(const MeshData& mesh, Array<u8>& out) noexcept {
    if (Status valid = mesh.validate(); !valid) {
        return valid;
    }
    MeshAttributes attributes = MeshAttributes::None;
    if (!mesh.normals.empty()) {
        attributes = attributes | MeshAttributes::Normals;
    }
    if (!mesh.uvs.empty()) {
        attributes = attributes | MeshAttributes::TexCoords;
    }
    if (!mesh.uv2.empty()) {
        attributes = attributes | MeshAttributes::TexCoords2;
    }
    if (!mesh.tangents.empty()) {
        attributes = attributes | MeshAttributes::Tangents;
    }
    if (!mesh.skin.empty()) {
        attributes = attributes | MeshAttributes::Skin;
    }

    if (Status reserved =
            out.reserve(out.size() + 32 + (mesh.vertex_count() * 72) + (mesh.indices.size() * 4));
        !reserved) {
        return reserved;
    }
    put_u32(out, kCookedMeshVersion);
    put_u32(out, static_cast<u32>(attributes));
    put_u32(out, static_cast<u32>(mesh.vertex_count()));
    put_u32(out, static_cast<u32>(mesh.indices.size()));
    put_u32(out, static_cast<u32>(mesh.sections.size()));

    const Aabb bounds = mesh.bounds();
    // The bounds go in the header rather than being recomputed on load: the culler needs them on
    // every frame and the loader has them for free here.
    const Vec3 lo = mesh.vertex_count() == 0 ? Vec3{} : bounds.min;
    const Vec3 hi = mesh.vertex_count() == 0 ? Vec3{} : bounds.max;
    put_f32(out, lo.x);
    put_f32(out, lo.y);
    put_f32(out, lo.z);
    put_f32(out, hi.x);
    put_f32(out, hi.y);
    put_f32(out, hi.z);

    for (const Vec3& position : mesh.positions) {
        put_f32(out, position.x);
        put_f32(out, position.y);
        put_f32(out, position.z);
    }
    for (const Vec3& normal : mesh.normals) {
        put_f32(out, normal.x);
        put_f32(out, normal.y);
        put_f32(out, normal.z);
    }
    for (const Vec2& uv : mesh.uvs) {
        put_f32(out, uv.x);
        put_f32(out, uv.y);
    }
    for (const Vec2& uv : mesh.uv2) {
        put_f32(out, uv.x);
        put_f32(out, uv.y);
    }
    for (const Vec4& tangent : mesh.tangents) {
        put_f32(out, tangent.x);
        put_f32(out, tangent.y);
        put_f32(out, tangent.z);
        put_f32(out, tangent.w);
    }
    // Joints then weights, both per vertex, in the slot order the influence holds them. Indices
    // are 16-bit because `kMaxSkeletonJoints` is 256 and a pose mask cannot address more.
    for (const SkinInfluence& influence : mesh.skin) {
        for (const u16 joint : influence.joints) {
            put_u16(out, joint);
        }
        for (const f32 weight : influence.weights) {
            put_f32(out, weight);
        }
    }
    for (const u32 index : mesh.indices) {
        put_u32(out, index);
    }
    for (const MeshSection& section : mesh.sections) {
        put_u32(out, section.first_index);
        put_u32(out, section.index_count);
        put_u32(out, section.material);
    }
    return ok();
}

namespace {

/// Read `count` elements through `read`, appending each to `out` and advancing `cursor`.
///
/// EXTRACTED AT M11.b, when the skin binding made `read_cooked_mesh` the sixth copy of one loop.
/// Six copies of "for each vertex, decode, advance the cursor, push, check" is six places for the
/// cursor arithmetic to be wrong in, and the last one added put the function over this tree's
/// complexity band for a parser. The shape is now stated once and the element decode is what
/// differs, which is the only thing that ever did.
template <class T, class Read>
[[nodiscard]] Status read_elements(Span<const u8> payload, usize& cursor, usize count, usize stride,
                                   Read read, Array<T>& out) noexcept {
    if (Status reserved = out.reserve(count); !reserved) {
        return reserved;
    }
    for (usize index = 0; index < count; ++index) {
        if (Status pushed = out.push_back(read(payload.data() + cursor)); !pushed) {
            return pushed;
        }
        cursor += stride;
    }
    return ok();
}

}  // namespace

Status read_cooked_mesh(Span<const u8> payload, MeshData& out) noexcept {
    constexpr usize kHeaderBytes = 44;
    if (payload.size() < kHeaderBytes) {
        return fail(ErrorCode::InvalidArgument, "shorter than a cooked mesh header");
    }
    if (get_u32(payload.data()) != kCookedMeshVersion) {
        return fail(ErrorCode::Unsupported, "a cooked mesh from another format version");
    }
    const auto attributes = static_cast<MeshAttributes>(get_u32(payload.data() + 4));
    const usize vertices = get_u32(payload.data() + 8);
    const usize indices = get_u32(payload.data() + 12);
    const usize sections = get_u32(payload.data() + 16);

    usize needed = kHeaderBytes + (vertices * 12);
    needed += has(attributes, MeshAttributes::Normals) ? vertices * 12 : 0;
    needed += has(attributes, MeshAttributes::TexCoords) ? vertices * 8 : 0;
    needed += has(attributes, MeshAttributes::TexCoords2) ? vertices * 8 : 0;
    needed += has(attributes, MeshAttributes::Tangents) ? vertices * 16 : 0;
    needed += has(attributes, MeshAttributes::Skin) ? vertices * kSkinInfluences * 6 : 0;
    needed += indices * 4;
    needed += sections * 12;
    if (payload.size() != needed) {
        return fail(ErrorCode::InvalidArgument,
                    "a cooked mesh whose payload does not match its header");
    }

    out.clear();
    usize cursor = kHeaderBytes;
    const auto vec3_at = [](const u8* at) noexcept {
        return Vec3{get_f32(at), get_f32(at + 4), get_f32(at + 8)};
    };
    const auto vec2_at = [](const u8* at) noexcept { return Vec2{get_f32(at), get_f32(at + 4)}; };
    const auto vec4_at = [](const u8* at) noexcept {
        return Vec4{get_f32(at), get_f32(at + 4), get_f32(at + 8), get_f32(at + 12)};
    };
    const auto influence_at = [](const u8* at) noexcept {
        SkinInfluence influence;
        for (usize slot = 0; slot < kSkinInfluences; ++slot) {
            influence.joints[slot] = get_u16(at + (slot * 2));
            influence.weights[slot] = get_f32(at + (kSkinInfluences * 2) + (slot * 4));
        }
        return influence;
    };

    // The arrays in the order `write_cooked_mesh` wrote them. An attribute the header does not
    // claim contributes nothing and advances the cursor by nothing, which is why the count rather
    // than the block is what the flag controls.
    if (Status read = read_elements(payload, cursor, vertices, 12, vec3_at, out.positions); !read) {
        return read;
    }
    const usize normals = has(attributes, MeshAttributes::Normals) ? vertices : 0;
    if (Status read = read_elements(payload, cursor, normals, 12, vec3_at, out.normals); !read) {
        return read;
    }
    const usize uvs = has(attributes, MeshAttributes::TexCoords) ? vertices : 0;
    if (Status read = read_elements(payload, cursor, uvs, 8, vec2_at, out.uvs); !read) {
        return read;
    }
    const usize uv2 = has(attributes, MeshAttributes::TexCoords2) ? vertices : 0;
    if (Status read = read_elements(payload, cursor, uv2, 8, vec2_at, out.uv2); !read) {
        return read;
    }
    const usize tangents = has(attributes, MeshAttributes::Tangents) ? vertices : 0;
    if (Status read = read_elements(payload, cursor, tangents, 16, vec4_at, out.tangents); !read) {
        return read;
    }
    const usize skin = has(attributes, MeshAttributes::Skin) ? vertices : 0;
    if (Status read =
            read_elements(payload, cursor, skin, kSkinInfluences * 6, influence_at, out.skin);
        !read) {
        return read;
    }
    for (usize index = 0; index < indices; ++index) {
        if (Status pushed = out.indices.push_back(get_u32(payload.data() + cursor)); !pushed) {
            return pushed;
        }
        cursor += 4;
    }
    for (usize index = 0; index < sections; ++index) {
        MeshSection section;
        section.first_index = get_u32(payload.data() + cursor);
        section.index_count = get_u32(payload.data() + cursor + 4);
        section.material = get_u32(payload.data() + cursor + 8);
        cursor += 12;
        if (Status pushed = out.sections.push_back(section); !pushed) {
            return pushed;
        }
    }
    return out.validate();
}

}  // namespace cy::import
