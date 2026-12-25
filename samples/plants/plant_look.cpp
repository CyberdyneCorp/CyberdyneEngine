// SPDX-License-Identifier: MIT
// plant_look.cpp — how the cooked plants are drawn. See plant_look.h.

#include "plant_look.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace sample::plants {

using cy::f32;
using cy::Mat4;
using cy::usize;
using cy::Vec3;
using cy::Vec4;

namespace {

/// What a map's species is drawn as.
struct Kind {
    std::string_view species;
    const char* plant;
};
constexpr Kind kKinds[] = {
    {"pine", "fir"}, {"oak", "broadleaf"}, {"bush", "shrub"}, {"fern", "fern"}};

}  // namespace

cy::Span<const TrunkPoint> trunk_of(std::string_view plant) noexcept {
    if (plant == "fir") {
        return kFirTrunk;
    }
    return plant == "broadleaf" ? cy::Span<const TrunkPoint>(kBroadleafTrunk)
                                : cy::Span<const TrunkPoint>();
}

const char* plant_of(std::string_view species) noexcept {
    const auto* found = std::ranges::find(kKinds, species, &Kind::species);
    return found == std::end(kKinds) ? nullptr : found->plant;
}

const PlantLook* look_of(std::string_view plant) noexcept {
    const auto* found = std::ranges::find(kPlantLooks, plant, &PlantLook::plant);
    return found == std::end(kPlantLooks) ? nullptr : found;
}

f32 level_coverage(usize level, usize levels) noexcept {
    constexpr f32 kCoverage[] = {0.45F, 0.11F};
    if (level + 1U >= levels) {
        return 0.0F;
    }
    // A short chain — a fern's — goes from its finest straight to its card.
    return kCoverage[std::min(level + (std::size(kCoverage) + 1U - levels),
                              std::size(kCoverage) - 1U)];
}

Mat4 plant_placement(Vec3 position, f32 tilt_x, f32 tilt_z, f32 yaw, f32 scale) noexcept {
    const f32 cx = std::cos(tilt_x);
    const f32 sx = std::sin(tilt_x);
    const f32 cz = std::cos(tilt_z);
    const f32 sz = std::sin(tilt_z);
    const f32 c = std::cos(yaw);
    const f32 s = std::sin(yaw);
    const Mat4 about_x =
        Mat4::from_columns(Vec4{1.0F, 0.0F, 0.0F, 0.0F}, Vec4{0.0F, cx, sx, 0.0F},
                           Vec4{0.0F, -sx, cx, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    const Mat4 about_z =
        Mat4::from_columns(Vec4{cz, sz, 0.0F, 0.0F}, Vec4{-sz, cz, 0.0F, 0.0F},
                           Vec4{0.0F, 0.0F, 1.0F, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    const Mat4 turn = Mat4::from_columns(Vec4{c, 0.0F, -s, 0.0F}, Vec4{0.0F, 1.0F, 0.0F, 0.0F},
                                         Vec4{s, 0.0F, c, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    return Mat4::from_translation(position) * about_x * about_z * turn *
           Mat4::from_scale(Vec3{scale, scale, scale});
}

}  // namespace sample::plants
