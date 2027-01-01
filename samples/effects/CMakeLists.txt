# samples/effects — the engine's effects as a world made in the editor asks for them.
#
# Each `authored_*` reads one component from the world, makes the engine's pass the first frame that
# needs it, and puts it into the frame that samples/05b-editor-window/runtime/authored_frame.cpp
# assembles: the editor's viewport, Play and a packaged game (samples/17-authored-world) draw with the
# same code. A library, so that a new effect is named here and not in every target of that frame.

cy_add_module(
    NAME cy_sample_authored_effects
    ALIAS cy::sample-authored-effects
    LAYER tools
    SOURCES authored_decals.cpp authored_effects.cpp authored_grade.cpp authored_lens.cpp authored_shade.cpp
            authored_upscale.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::core-memory cy::rendering-assembly
                        cy::rendering-contact-shadows cy::rendering-decals cy::rendering-depth-of-field
                        cy::rendering-grading cy::rendering-motion-blur cy::rendering-occlusion
                        cy::rendering-pipeline cy::rendering-post cy::rendering-temporal cy::rendering-upscale
                        cy::rhi cy::scene-serialization
    PRIVATE_DEPENDENCIES cy::rendering-lighting)
