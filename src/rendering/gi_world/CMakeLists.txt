# src/rendering/gi_world/ — layer 4: a world of placed meshes as the GI holds it. Issue #35.
#
# The editor's viewport (`editor::IlluminationPreview`) and a packaged game light the same authored
# world. What turns its meshes, materials, lights and settings into a `gi::IlluminationSystem` is
# here, so that a game has it without the editor's services. It needs no device.
cy_add_module(
    NAME cy_rendering_gi_world
    LAYER rendering
    ALIAS cy::rendering-gi-world
    TYPE STATIC
    SOURCES src/illumination_world.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::core-memory cy::rendering-gi
                        cy::rendering-raytracing)
