# Device half of CyberSky. The CPU atmosphere/CloudField does not depend on RHI.
cy_add_module(
    NAME cy_rendering_sky_gpu
    LAYER rendering
    ALIAS cy::rendering-sky-gpu
    TYPE STATIC
    SOURCES src/cloud_density_pass.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::rendering-sky cy::rendering-graph cy::rhi)

if(CY_BUILD_TESTS AND (CY_RENDERER_VULKAN OR CY_RENDERER_METAL))
    add_subdirectory(tests)
endif()
