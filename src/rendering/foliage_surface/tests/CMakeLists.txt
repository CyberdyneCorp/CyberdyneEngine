# src/rendering/foliage_surface/tests/ — plants, without a device and on one.
#
#   rendering_foliage_surface  KIND unit. The coverage of a cut-out's mip chain, and which levels of
#                              a plant are drawn as it recedes.
#
#   foliage_surface            KIND render, Vulkan only. `cy/foliage_wind.slang` dispatched against
#                              `cy::foliage::evaluate_response`, and cards drawn by the forward frame
#                              through this module's pipelines: what the cut-out removes from the
#                              frame, the prepass and the shadow map; the two sides; light through a
#                              leaf; still and moving air, and the motion vectors of both; and the
#                              two halves of a cross-fade. It compiles
#                              src/rendering/pipeline/tests/frame_scene.cpp — the one scene.
#
# Declared with cy_add_test(), deferred to the end of the top-level directory for the reason
# src/rendering/pipeline/tests/CMakeLists.txt gives.
set_property(GLOBAL PROPERTY CY_FOLIAGE_SURFACE_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_foliage_surface_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_FOLIAGE_SURFACE_TESTS_DIR)
    foreach(kind IN ITEMS unit render)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/rendering/foliage_surface/tests: the '${kind}' entry of the test taxonomy "
                "could not be read from tests/CMakeLists.txt.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME rendering_foliage_surface
        KIND unit
        SOURCES "${tests_dir}/test_foliage_levels.cpp"
        DEPENDENCIES cy::rendering-foliage-surface)

    if(NOT CY_RENDERER_VULKAN)
        return()
    endif()
    set(pipeline_tests "${CMAKE_SOURCE_DIR}/src/rendering/pipeline/tests")
    cy_add_test(
        NAME foliage_surface
        KIND render
        SOURCES "${tests_dir}/test_foliage_wind_device.cpp" "${tests_dir}/test_foliage_frame.cpp"
                "${pipeline_tests}/frame_scene.cpp" "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
        DEPENDENCIES cy::foliage cy::rendering-foliage-surface cy::rendering-particles
                     cy::rendering-pipeline cy::rhi cy::rhi-null cy::rhi-vulkan)
    target_include_directories(cy_test_render_foliage_surface
                               PRIVATE "${tests_dir}" "${pipeline_tests}"
                                       "${CMAKE_SOURCE_DIR}/tests/render")
    set_tests_properties(render.foliage_surface PROPERTIES
                         SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_foliage_surface_declare_tests)
