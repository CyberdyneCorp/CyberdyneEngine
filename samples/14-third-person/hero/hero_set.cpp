// SPDX-License-Identifier: MIT
// hero_set.cpp — the hero's mesh record. See hero_set.h.

#include "hero_set.h"

#include <algorithm>
#include <cstring>
#include <type_traits>

namespace sample::tps {
namespace {

using cy::Status;
using cy::u32;
using cy::u8;
using cy::usize;

struct Header {
    char magic[8] = {'C', 'Y', 'H', 'E', 'R', 'O', 'M', '1'};
    u32 joints = 0;
    u32 vertices = 0;
    u32 indices = 0;
};

static_assert(std::is_trivially_copyable_v<HeroVertex> && sizeof(HeroVertex) == 40U,
              "the record holds the vertices as they are in memory");

void append(const void* from, usize bytes, std::vector<u8>& out) {
    const auto* first = static_cast<const u8*>(from);
    out.insert(out.end(), first, first + bytes);
}

[[nodiscard]] bool follows_skeleton(const HeroVertex& vertex, u32 joints) noexcept {
    return std::ranges::all_of(vertex.joints, [joints](u8 joint) { return joint < joints; });
}

}  // namespace

void encode_hero_mesh(const HeroMesh& mesh, std::vector<u8>& out) {
    Header header;
    header.joints = mesh.joint_count;
    header.vertices = static_cast<u32>(mesh.vertices.size());
    header.indices = static_cast<u32>(mesh.indices.size());
    append(&header, sizeof(header), out);
    append(mesh.vertices.data(), mesh.vertices.size() * sizeof(HeroVertex), out);
    append(mesh.indices.data(), mesh.indices.size() * sizeof(u32), out);
}

Status decode_hero_mesh(cy::Span<const u8> bytes, HeroMesh& out) {
    Header header;
    const Header expected;
    if (bytes.size() < sizeof(header)) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "not a cooked hero mesh");
    }
    std::memcpy(&header, bytes.data(), sizeof(header));
    if (std::memcmp(header.magic, expected.magic, sizeof(header.magic)) != 0) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "not a cooked hero mesh");
    }
    const usize vertex_bytes = usize{header.vertices} * sizeof(HeroVertex);
    const usize index_bytes = usize{header.indices} * sizeof(u32);
    if (bytes.size() != sizeof(header) + vertex_bytes + index_bytes) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "the hero's mesh is not the size it declares");
    }
    out.joint_count = header.joints;
    out.vertices.resize(header.vertices);
    out.indices.resize(header.indices);
    std::memcpy(out.vertices.data(), bytes.data() + sizeof(header), vertex_bytes);
    std::memcpy(out.indices.data(), bytes.data() + sizeof(header) + vertex_bytes, index_bytes);
    const bool sound =
        std::ranges::all_of(out.indices, [&](u32 index) { return index < header.vertices; }) &&
        std::ranges::all_of(out.vertices, [&](const HeroVertex& vertex) {
            return follows_skeleton(vertex, header.joints);
        });
    return sound ? cy::ok()
                 : Status(cy::fail(cy::ErrorCode::OutOfRange,
                                   "the hero's mesh names a vertex or a joint it does not have"));
}

}  // namespace sample::tps
