# src/rendering/model_surface/tests/ — an imported model's surface, on a device.
#
#   model_surface  KIND render, Vulkan only. A card drawn by the forward frame through this module's
#                  pipelines: what the cut-out removes from the frame and the shadow map, its two
#                  sides, an edge that clamps, and a skinned card against the frame's own skinned
#                  pipelines, motion vectors included. It compiles
#                  src/rendering/pipeline/tests/frame_scene.cpp — the one scene.
#
# Declared with cy_add_test(), deferred to the end of the top-level directory for the reason
# src/rendering/pipeline/tests/CMakeLists.txt gives.
set_property(GLOBAL PROPERTY CY_MODEL_SURFACE_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_model_surface_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_MODEL_SURFACE_TESTS_DIR)
    foreach(kind IN ITEMS render)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/rendering/model_surface/tests: the '${kind}' entry of the test taxonomy "
                "could not be read from tests/CMakeLists.txt.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    if(NOT CY_RENDERER_VULKAN)
        return()
    endif()
    set(pipeline_tests "${CMAKE_SOURCE_DIR}/src/rendering/pipeline/tests")
    cy_add_test(
        NAME model_surface
        KIND render
        SOURCES "${tests_dir}/test_model_surface.cpp"
                "${pipeline_tests}/frame_scene.cpp" "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
        DEPENDENCIES cy::rendering-model-surface cy::rendering-particles
                     cy::rendering-pipeline cy::rhi cy::rhi-null cy::rhi-vulkan)
    target_include_directories(cy_test_render_model_surface
                               PRIVATE "${tests_dir}" "${pipeline_tests}"
                                       "${CMAKE_SOURCE_DIR}/tests/render")
    set_tests_properties(render.model_surface PROPERTIES
                         SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_model_surface_declare_tests)
