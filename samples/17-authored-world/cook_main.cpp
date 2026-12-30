// SPDX-License-Identifier: MIT
// cy_world_cook — an exported world made into the directory `cy_sample_authored-world` runs from.

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "game_icon.h"
#include "material_cook.h"
#include "world_cook.h"

namespace {

/// The exit code of a cook that needs one with a shader compiler. tools/ship/package.py reads it.
constexpr int kNeedsCompiler = 3;

/// `--icon <file.png>` by itself: whether the game could show it.
[[nodiscard]] int check_icon(const char* path) {
    sample::authored::GameIcon icon;
    if (const cy::Status loaded = sample::authored::load_game_icon(path, icon); !loaded) {
        std::fprintf(stderr, "cy_world_cook: the icon %s: %s\n", path, loaded.error().message);
        return 1;
    }
    std::printf("world icon size=%d\n", icon.size);
    return 0;
}

/// `--bake-navigation <world.cyground> <project>`: the meshes into the project, and what the
/// world's `NavigationWorld`s are to record of them, a line each.
[[nodiscard]] int bake(const char* source, const char* project) {
    std::vector<sample::authored::NavigationBake> bakes;
    std::string detail;
    if (const cy::Status baked =
            sample::authored::bake_world_navigation(source, project, bakes, detail);
        !baked) {
        std::fprintf(stderr, "cy_world_cook: %s: %s\n", detail.c_str(), baked.error().message);
        return 1;
    }
    for (const sample::authored::NavigationBake& each : bakes) {
        std::printf(
            "navigation world=%u bake_identity=%lld source_fingerprint=%lld tile_count=%u "
            "sidecar=%s\n",
            each.world, static_cast<long long>(each.identity),
            static_cast<long long>(each.fingerprint), each.tiles, each.sidecar.c_str());
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--compiler") == 0) {
        std::printf("compiler=%s shader_sources=%s\n",
                    sample::authored::compiles_graphs() ? "slang" : "none",
                    std::string(sample::authored::shader_sources()).c_str());
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "--icon") == 0) {
        return check_icon(argv[2]);
    }
    if (argc == 4 && std::strcmp(argv[1], "--bake-navigation") == 0) {
        return bake(argv[2], argv[3]);
    }
    sample::authored::CookRequest request;
    std::string placements;
    const std::pair<const char*, std::string*> flags[] = {{"--source", &request.source},
                                                          {"--project", &request.project},
                                                          {"--engine", &request.engine},
                                                          {"--plants", &request.plants},
                                                          {"--out", &request.out},
                                                          {"--placements", &placements},
                                                          {"--kept-ground", &request.kept_ground}};
    for (int index = 1; index < argc; index += 2) {
        std::string* value = nullptr;
        for (const auto& [name, field] : flags) {
            value = std::strcmp(argv[index], name) == 0 ? field : value;
        }
        if (value == nullptr || index + 1 >= argc) {
            std::fprintf(stderr, "cy_world_cook: '%s' is not a flag with a value\n", argv[index]);
            return 2;
        }
        *value = argv[index + 1];
    }
    if (request.source.empty() || request.project.empty() || request.engine.empty() ||
        request.plants.empty() || request.out.empty()) {
        std::fprintf(
            stderr,
            "usage: cy_world_cook --source <world.cyground> --project <dir> --engine <dir> "
            "--plants <file.cyplants> --out <dir> [--placements <file>] "
            "[--kept-ground <dir>]\n"
            "       cy_world_cook --compiler\n"
            "       cy_world_cook --bake-navigation <world.cyground> <project>\n");
        return 2;
    }
    sample::authored::CookReport report;
    std::string detail;
    if (const cy::Status cooked = sample::authored::cook_world(request, report, detail); !cooked) {
        std::fprintf(stderr, "cy_world_cook: %s: %s\n", detail.c_str(), cooked.error().message);
        return report.needs_compiler ? kNeedsCompiler : 1;
    }
    if (!placements.empty() &&
        !(std::ofstream(placements, std::ios::binary) << report.placements)) {
        std::fprintf(stderr, "cy_world_cook: %s could not be written\n", placements.c_str());
        return 1;
    }
    std::printf(
        "world cook plants=%u grass_patches=%u species=%u files=%u materials=%u rigs=%u "
        "effects=%u surfaces_read=%u package_bytes=%llu place_ms=%.1f\n",
        report.plants, report.grass_patches, report.species, report.files, report.graphs_compiled,
        report.rigs, report.effects, report.surfaces_read,
        static_cast<unsigned long long>(report.package_bytes), report.place_ms);
    return 0;
}
