# src/rendering/foliage_surface/ — layer 4: how a plant is drawn by the forward frame.
#
# `foliage` requires plants to be "culled, shaded, and shadowed by the same passes as other
# geometry", so this declares no pass: it is a pipeline for each of the frame's depth, shadow and
# opaque passes, selected a draw at a time through `FrameRecorder::set_draw_pipeline`, and the set
# they read the wind from. The wind itself is `cy/foliage_wind.slang`, `cy::foliage`'s
# `evaluate_response` for a vertex stage; it is a standard-library module so grass shares it.
#
# IT DOES NOT LINK cy::foliage. The numbers a species answers the wind with are three plain fields
# here, so a scene with a hedge and no ecosystem can draw one. The device suite links both and holds
# the two evaluations together.
#
# THE SPIR-V IS CHECKED IN, not compiled by the build, for the reason
# src/rendering/occlusion/CMakeLists.txt gives. shaders/regenerate.py rewrites it.
cy_add_module(
    NAME cy_rendering_foliage_surface
    LAYER rendering
    ALIAS cy::rendering-foliage-surface
    TYPE STATIC
    SOURCES src/coverage_mips.cpp src/foliage_surface.cpp src/level_fade.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::core-memory cy::rendering-culling
                        cy::rendering-pipeline cy::rhi cy::servers-render)

# A cut-out's mips are a cook's output, and the same image is the same bytes on every machine. A fused
# multiply-add rounds once where two operations round twice, and an ARM compiler fuses by default.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cy_rendering_foliage_surface PRIVATE -ffp-contract=off)
elseif(MSVC)
    target_compile_options(cy_rendering_foliage_surface PRIVATE /fp:precise)
endif()

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
