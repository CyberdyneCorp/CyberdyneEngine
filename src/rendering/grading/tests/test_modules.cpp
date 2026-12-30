// SPDX-License-Identifier: MIT
// The embedded resolve reads its push block where C++ writes it, and its Metal text binds it where
// the backend puts it. `unit.rendering_grading`. The modules are compiled by hand and checked in,
// so that a block that grows without them would darken a picture by its dither.

#include <cy/rendering/grading/grading_renderer.h>
#include <cy/test/test.h>

#include "grading_msl.h"
#include "grading_spirv.h"

#include <cstddef>
#include <cstring>
#include <string_view>

using namespace cy;
using cy::rendering::grading::FilmSettings;
using cy::rendering::grading::GradedResolvePush;

namespace {

constexpr u32 kSpirvMagic = 0x07230203U;
constexpr u32 kOpMemberName = 6;
constexpr u32 kOpMemberDecorate = 72;
constexpr u32 kDecorationOffset = 35;
constexpr u32 kHeaderWords = 5;
constexpr u32 kNotFound = ~0U;

struct MemberId {
    u32 target = kNotFound;
    u32 member = kNotFound;
};

/// The (struct, member) an `OpMemberName` gives `name`, or `kNotFound` in both.
[[nodiscard]] MemberId find_member(Span<const u32> words, const char* name) noexcept {
    MemberId found;
    for (usize at = kHeaderWords; at < words.size();) {
        const u32 opcode = words[at] & 0xFFFFU;
        const u32 count = words[at] >> 16U;
        if (count == 0 || at + count > words.size()) {
            return {};
        }
        const auto* text = reinterpret_cast<const char*>(&words[at + 3]);
        const usize room = count > 3 ? (count - 3U) * sizeof(u32) : 0U;
        if (opcode == kOpMemberName && room > 0 && std::strncmp(text, name, room) == 0 &&
            std::strlen(name) < room) {
            found = MemberId{words[at + 1], words[at + 2]};
        }
        at += count;
    }
    return found;
}

/// The `Offset` decoration a module carries for the member called `name`, or `kNotFound`: the
/// (struct, member) the name belongs to, then the decoration on that pair.
[[nodiscard]] u32 member_offset(Span<const u32> words, const char* name) noexcept {
    if (words.size() < kHeaderWords || words[0] != kSpirvMagic) {
        return kNotFound;
    }
    const MemberId id = find_member(words, name);
    for (usize at = kHeaderWords; id.target != kNotFound && at < words.size();) {
        const u32 opcode = words[at] & 0xFFFFU;
        const u32 count = words[at] >> 16U;
        if (opcode == kOpMemberDecorate && count >= 5 && words[at + 1] == id.target &&
            words[at + 2] == id.member && words[at + 3] == kDecorationOffset) {
            return words[at + 4];
        }
        at += count;
    }
    return kNotFound;
}

}  // namespace

CY_TEST_CASE("the embedded resolve reads the film where the push block has it") {
    const Span<const u32> words(rendering::grading::kGradedResolveSpirv,
                                std::size(rendering::grading::kGradedResolveSpirv));
    CY_CHECK_EQ(member_offset(words, "exposure"), offsetof(GradedResolvePush, exposure));
    CY_CHECK_EQ(member_offset(words, "vignette"), offsetof(GradedResolvePush, vignette));
    CY_CHECK_EQ(member_offset(words, "grain"), offsetof(GradedResolvePush, grain));
    // Metal: a set at its own number, and the push constants after the last.
    const std::string_view text(rendering::grading::kGradedResolveMsl);
    CY_CHECK(text.find("cyGradedSet_1 [[buffer(0)]]") != std::string_view::npos);
    CY_CHECK(text.find("cyGradedPush_1 [[buffer(1)]]") != std::string_view::npos);
}

CY_TEST_CASE("a vignette is round and a grain is as large a part of any picture") {
    GradedResolvePush push;
    rendering::grading::push_film({}, 1920, 1080, push);
    CY_CHECK_EQ(push.vignette[0], 0.0F);
    CY_CHECK_EQ(push.grain[0], 0.0F);
    CY_CHECK_NEAR(push.vignette[2] / push.vignette[3], 1920.0F / 1080.0F, 1.0e-5F);
    CY_CHECK_NEAR((push.vignette[2] * push.vignette[2]) + (push.vignette[3] * push.vignette[3]),
                  1.0F, 1.0e-5F);
    CY_CHECK_EQ(push.grain[1], 1.0F);
    rendering::grading::push_film({.vignette = 3.0F, .grain = 0.5F, .picture = 9}, 3840, 2160,
                                  push);
    CY_CHECK_EQ(push.vignette[0], 1.0F);
    CY_CHECK_EQ(push.grain[0], 0.5F);
    CY_CHECK_EQ(push.grain[1], 2.0F);
    CY_CHECK_EQ(push.grain[2], 9.0F);
    rendering::grading::push_film({}, 640, 360, push);
    CY_CHECK_EQ(push.grain[1], 1.0F);
}
