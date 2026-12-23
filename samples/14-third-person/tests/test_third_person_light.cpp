// SPDX-License-Identifier: MIT
// The courtyard as the GI holds it. samples/14-third-person/host/illumination.cpp.

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <vector>

#include "illumination.h"
#include "level.h"

namespace {

using cy::Vec3;
using sample::tps::GiBox;
using sample::tps::LevelPiece;

}  // namespace

CY_TEST_CASE("third person light: the air over the ramp is air to the GI") {
    // REGRESSION. The ramp was held as the upright box round it, 1.4 m of stone over its foot: the
    // hero running off it was lit as if inside a wall, and their legs and shadow went black.
    const std::vector<LevelPiece>& pieces = sample::tps::level_pieces();
    const auto ramp = std::ranges::find_if(pieces, [](const LevelPiece& p) { return p.roll != 0; });
    CY_REQUIRE(ramp != pieces.end());
    sample::tps::TpsIllumination light(cy::system_allocator(cy::MemoryDomain::Renderer));
    CY_REQUIRE(light.build({sample::tps::gi_box(*ramp)}, Vec3{0.3F, -0.8F, 0.2F}, 1.0e5F, nullptr)
                   .has_value());
    CY_REQUIRE(light.update(ramp->centre, 1).has_value());
    const auto& field = light.system().field();

    // A knee's height over the ramp at its top, its middle and its foot, and inside the slab.
    const cy::Quat turn = cy::Quat::from_axis_angle(Vec3{0.0F, 0.0F, 1.0F}, ramp->roll);
    for (const cy::f32 along : {-0.8F, 0.0F, 0.8F}) {
        const Vec3 on{ramp->half.x * along, ramp->half.y, 0.0F};
        const Vec3 knee = ramp->centre + (turn * on) + Vec3{0.0F, 0.5F, 0.0F};
        CY_CHECK_GT(field.distance(knee), 0.25F);
    }
    CY_CHECK_LT(field.distance(ramp->centre), 0.05F);
}
