// SPDX-License-Identifier: MIT
// cy_world_rig_bake — an animation graph baked for a character of the project, as the editor's
// animation panel bakes one (`animation.bake`), for a level that is authored by a script: the
// editor bakes through its running engine, which a script's headless one is not.
//
//   cy_world_rig_bake <project dir> <graph.cyanimgraph> <model>
//
// The two paths are below the project. The rig is named after the graph's file.

#include <cstdio>

#include "rig_bake.h"

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr,
                     "usage: cy_world_rig_bake <project dir> <graph.cyanimgraph> <model>\n");
        return 2;
    }
    if (cy::Status baked = sample::authored::bake_rig(argv[1], argv[2], argv[3]); !baked) {
        std::fprintf(stderr, "cy_world_rig_bake: %s: %s\n", argv[2], baked.error().message);
        return 1;
    }
    std::printf("baked %s\n", argv[2]);
    return 0;
}
