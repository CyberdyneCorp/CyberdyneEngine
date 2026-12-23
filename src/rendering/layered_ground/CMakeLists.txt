# src/rendering/layered_ground/ — layer 4: a ground drawn from its layers, in the forward frame.
#
# The device half of layered_surface/, which has no device on purpose: the opaque pass's pipeline
# variant, set 3 with the layer table, the ground's place for each frame slot, and the tiers. The RTS
# map and the editor's viewport draw their ground with it. It links cy::rendering-pipeline for the
# variant and nothing of cy::terrain, because `terrain` forbids a terrain-specific renderer.
#
# THE SPIR-V IS CHECKED IN, for the reason src/rendering/occlusion/CMakeLists.txt gives.
# shaders/regenerate.py rewrites src/layered_ground_spirv.h.
cy_add_module(
    NAME cy_rendering_layered_ground
    LAYER rendering
    ALIAS cy::rendering-layered-ground
    TYPE STATIC
    SOURCES src/layered_ground.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::rendering-pipeline cy::rhi
    PRIVATE_DEPENDENCIES cy::rendering-layered-surface)

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
