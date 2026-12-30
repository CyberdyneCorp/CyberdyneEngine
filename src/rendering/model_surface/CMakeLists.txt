# src/rendering/model_surface/ — layer 4: an imported model's surface in the forward frame, where the
# frame's own shaders do not draw it.
#
# It declares no pass, as src/rendering/foliage_surface/ declares none: it is a pipeline for each of
# the frame's depth, shadow and opaque passes, which a draw selects through
# `FrameRecorder::set_draw_pipeline`.
#
# THE SPIR-V IS CHECKED IN, not compiled by the build, for the reason
# src/rendering/occlusion/CMakeLists.txt gives. shaders/regenerate.py rewrites it.
cy_add_module(
    NAME cy_rendering_model_surface
    LAYER rendering
    ALIAS cy::rendering-model-surface
    TYPE STATIC
    SOURCES src/model_surface.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-memory cy::rendering-pipeline cy::rhi)

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
