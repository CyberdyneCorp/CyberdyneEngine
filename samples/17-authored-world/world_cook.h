// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_COOK_H
#define CY_SAMPLE_AUTHORED_WORLD_COOK_H
// The cook: what the editor's `world.ground.export` wrote, evaluated once by the services the
// editor evaluates it with, and stored with every file the world is drawn from (world_package.h).

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

#include <string>

namespace sample::authored {

struct CookRequest {
    /// The export, `<project>/.cy/cooked/worlds/<world>.cyground`.
    std::string source;
    /// The project the world was authored in.
    std::string project;
    /// The directory `content/` is in.
    std::string engine;
    /// The cooked plants, `vegetation.cyplants`.
    std::string plants;
    /// The directory to write, which must not hold anything.
    std::string out;
};

struct CookReport {
    cy::u32 plants = 0;
    cy::u32 grass_patches = 0;
    cy::u32 species = 0;
    cy::u32 files = 0;
    cy::u64 package_bytes = 0;
    cy::f64 place_ms = 0.0;
    /// `describe_placements` of what the editor's evaluation placed, before it was stored.
    std::string placements;
};

/// On a refusal `detail` names the object or the file.
[[nodiscard]] cy::Status cook_world(const CookRequest& request, CookReport& report,
                                    std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_COOK_H
