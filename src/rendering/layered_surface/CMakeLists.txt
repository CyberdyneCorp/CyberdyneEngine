# src/rendering/layered_surface/ — layer 4: a ground of many layers, at most four at a pixel.
#
# `terrain` — "Terrain material layers" and "Material frequency separation". The table a shader reads
# a region's layers from and the processor's reference for `cy/layered_surface.slang`. NO DEVICE: the
# renderer that draws with it owns the textures and the pipeline, so a cook and a headless test link
# this without either. It links nothing of cy::terrain, because `terrain` forbids a
# terrain-specific renderer and this is a surface function.
cy_add_module(
    NAME cy_rendering_layered_surface
    LAYER rendering
    ALIAS cy::rendering-layered-surface
    TYPE STATIC
    SOURCES src/image_textures.cpp src/layer_table.cpp src/layered_surface.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::core-memory)

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
