# src/rendering/layered_surface/tests/ — the layered surface, without a device and against one.
#
#   rendering_layered_surface  KIND unit. The table's words and what the surface function promises,
#                              on the processor.
#
#   layered_surface            KIND render, Vulkan only. `cy/layered_surface.slang` dispatched over
#                              the same region, the same texels and the same receivers as the
#                              processor's evaluation, and compared value by value.
#
# Declared with cy_add_test(), deferred to the end of the top-level directory for the reason
# src/rendering/pipeline/tests/CMakeLists.txt gives.
set_property(GLOBAL PROPERTY CY_LAYERED_SURFACE_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_layered_surface_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_LAYERED_SURFACE_TESTS_DIR)
    foreach(kind IN ITEMS unit render)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/rendering/layered_surface/tests: the '${kind}' entry of the test taxonomy "
                "could not be read from tests/CMakeLists.txt.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME rendering_layered_surface
        KIND unit
        SOURCES "${tests_dir}/test_layered_surface.cpp"
        DEPENDENCIES cy::rendering-layered-surface)

    if(NOT CY_RENDERER_VULKAN)
        return()
    endif()
    cy_add_test(
        NAME layered_surface
        KIND render
        SOURCES "${tests_dir}/test_layered_surface_device.cpp"
        DEPENDENCIES cy::rendering-layered-surface cy::rhi cy::rhi-null cy::rhi-vulkan)
    target_include_directories(cy_test_render_layered_surface
                               PRIVATE "${tests_dir}" "${CMAKE_SOURCE_DIR}/tests/render")
    set_tests_properties(render.layered_surface PROPERTIES
                         SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_layered_surface_declare_tests)
