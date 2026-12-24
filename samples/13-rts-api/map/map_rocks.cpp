// SPDX-License-Identifier: MIT
// map_rocks.cpp — reading a `.rockset`. See map_rocks.h.

#include "map_rocks.h"

#include <algorithm>
#include <cstring>
#include <type_traits>

namespace sample::rts::map {
namespace {

using cy::Status;
using cy::usize;

constexpr char kMagic[8] = {'C', 'Y', 'R', 'O', 'C', 'K', 'S', '1'};
constexpr u32 kMaxRocks = 64;
constexpr u32 kMaxRockLevels = 8;
constexpr usize kVertexBytes = 28;
constexpr usize kNormalOffset = 20;

/// Where a level's vertices and indices are in the file's shared arrays.
struct Range {
    u32 first_vertex = 0;
    u32 vertices = 0;
    u32 first_index = 0;
    u32 indices = 0;
};

/// A bounded cursor. The first read past the end sticks, and reads zeroes from then on.
class Cursor {
public:
    explicit Cursor(cy::Span<const u8> bytes) noexcept : bytes_(bytes) {}

    [[nodiscard]] const u8* take(usize count) noexcept {
        if (!ok_ || count > bytes_.size() - at_) {
            ok_ = false;
            return nullptr;
        }
        at_ += count;
        return bytes_.data() + (at_ - count);
    }
    [[nodiscard]] u32 word() noexcept {
        u32 value = 0;
        if (const u8* at = take(sizeof(value)); at != nullptr) {
            std::memcpy(&value, at, sizeof(value));
        }
        return value;
    }
    [[nodiscard]] bool ok() const noexcept { return ok_; }
    [[nodiscard]] bool at_end() const noexcept { return ok_ && at_ == bytes_.size(); }

private:
    cy::Span<const u8> bytes_;
    usize at_ = 0;
    bool ok_ = true;
};

template <class T>
[[nodiscard]] T read_at(const u8* at) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    T value{};
    std::memcpy(&value, at, sizeof(T));
    return value;
}

[[nodiscard]] Status refused(const char* why) {
    return cy::fail(cy::ErrorCode::InvalidArgument, why);
}

/// The names and the ranges: everything before the shared arrays.
[[nodiscard]] Status decode_header(Cursor& in, RockSet& out, std::vector<Range>& ranges) {
    const u8* magic = in.take(sizeof(kMagic));
    if (magic == nullptr || std::memcmp(magic, kMagic, sizeof(kMagic)) != 0) {
        return refused("the file is not a rock set");
    }
    const u32 rocks = in.word();
    if (rocks > kMaxRocks) {
        return refused("a rock set's count is past its bound");
    }
    out.rocks.resize(rocks);
    for (RockModel& rock : out.rocks) {
        constexpr usize kNameBytes = 16;
        const u8* name = in.take(kNameBytes);
        const u32 levels = in.word();
        if (!in.ok() || levels == 0 || levels > kMaxRockLevels) {
            return refused("a rock set's header is truncated or out of range");
        }
        const auto* text = reinterpret_cast<const char*>(name);
        rock.name.assign(text, std::find(text, text + kNameBytes, '\0'));
        rock.levels.resize(levels);
        for (u32 level = 0; level < levels; ++level) {
            Range range;
            range.first_vertex = in.word();
            range.vertices = in.word();
            range.first_index = in.word();
            range.indices = in.word();
            ranges.push_back(range);
        }
    }
    return cy::ok();
}

[[nodiscard]] bool inside(u32 first, u32 count, u32 total) noexcept {
    return first <= total && count <= total - first;
}

void read_vertices(const u8* at, u32 count, RockLevel& out) {
    for (u32 vertex = 0; vertex < count; ++vertex, at += kVertexBytes) {
        const auto number = [&](usize word) { return read_at<f32>(at + (word * sizeof(f32))); };
        const auto normal = [&](usize axis) {
            return static_cast<f32>(read_at<cy::i16>(at + kNormalOffset + (axis * 2U))) / 32767.0F;
        };
        out.positions.push_back(Vec3{number(0), number(1), number(2)});
        out.uvs.push_back(Vec2{number(3), number(4)});
        out.normals.push_back(Vec3{normal(0), normal(1), normal(2)});
    }
}

[[nodiscard]] Status read_indices(const u8* at, const Range& range, RockLevel& out) {
    if (range.indices == 0 || range.indices % 3U != 0) {
        return refused("a rock's level is not made of triangles");
    }
    for (u32 index = 0; index < range.indices; ++index) {
        const u32 vertex = read_at<cy::u16>(at + (static_cast<usize>(index) * 2U));
        if (vertex >= range.vertices) {
            return refused("a rock's index is past its vertices");
        }
        out.indices.push_back(vertex);
    }
    return cy::ok();
}

}  // namespace

const RockModel* RockSet::find(const char* name) const noexcept {
    for (const RockModel& rock : rocks) {
        if (rock.name == name) {
            return &rock;
        }
    }
    return nullptr;
}

Status decode_rock_set(cy::Span<const u8> bytes, RockSet& out) {
    out = RockSet{};
    Cursor in(bytes);
    std::vector<Range> ranges;
    if (Status read = decode_header(in, out, ranges); !read) {
        return read;
    }
    const u32 vertices = in.word();
    const u32 indices = in.word();
    const u8* vertex_bytes = in.take(static_cast<usize>(vertices) * kVertexBytes);
    const u8* index_bytes = in.take(static_cast<usize>(indices) * 2U);
    if (!in.at_end()) {
        return refused("a rock set is truncated or has bytes after its end");
    }
    usize next = 0;
    for (RockModel& rock : out.rocks) {
        for (RockLevel& level : rock.levels) {
            const Range& range = ranges[next++];
            if (!inside(range.first_vertex, range.vertices, vertices) ||
                !inside(range.first_index, range.indices, indices)) {
                return refused("a rock's level is outside its set");
            }
            read_vertices(vertex_bytes + (static_cast<usize>(range.first_vertex) * kVertexBytes),
                          range.vertices, level);
            if (Status read = read_indices(
                    index_bytes + (static_cast<usize>(range.first_index) * 2U), range, level);
                !read) {
                return read;
            }
        }
    }
    return cy::ok();
}

}  // namespace sample::rts::map
