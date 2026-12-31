// SPDX-License-Identifier: MIT
// The embedded Metal modules take their set and their constants from where the backend puts them.
// `unit.rendering_motion_blur`.

#include <cy/core/base/types.h>
#include <cy/test/test.h>

#include "motion_blur_msl.h"

#include <cstdio>
#include <cstring>

using namespace cy;

// Metal has no sets: the RHI binds set N at buffer N, and the push range after the last set. Slang
// numbers them in the order they are declared, and the constants came first: every dispatch read
// its textures as its constants.
CY_TEST_CASE("the Metal modules read their set at buffer 0 and their constants at buffer 1") {
    struct Module {
        const char* name;
        const char* source;
    };
    const Module modules[] = {
        {"kMotionBlurTileMax", rendering::motion_blur::kMotionBlurTileMaxMsl},
        {"kMotionBlurNeighbourMax", rendering::motion_blur::kMotionBlurNeighbourMaxMsl},
        {"kMotionBlurGather", rendering::motion_blur::kMotionBlurGatherMsl},
        {"kMotionBlurCopy", rendering::motion_blur::kMotionBlurCopyMsl},
    };
    for (const Module& module : modules) {
        const char* const kernel = std::strstr(module.source, "[[kernel]]");
        CY_REQUIRE(kernel != nullptr);
        const char* const constants = std::strstr(kernel, "cyMotionBlur_1 [[buffer(1)]]");
        const char* const set = std::strstr(kernel, "Set_1 [[buffer(0)]]");
        if (constants == nullptr || set == nullptr) {
            std::fprintf(stderr, "%s: the set or the constants are elsewhere\n", module.name);
        }
        CY_CHECK(constants != nullptr);
        CY_CHECK(set != nullptr);
    }
}
