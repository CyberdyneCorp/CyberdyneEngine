# src/rendering/layered_ground/tests/ — what the ground decides, on the null device.
#
#   rendering_layered_ground   KIND integration. It builds the frame's pipelines and a null device,
#                              which the taxonomy names as what does not belong in `unit`.
#
# The picture is smoke.rts_api_map's and smoke.editor_terrain_layers'. Declared with cy_add_test(),
# deferred to the end of the top-level directory for the reason
# src/rendering/pipeline/tests/CMakeLists.txt gives.
set_property(GLOBAL PROPERTY CY_LAYERED_GROUND_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_layered_ground_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_LAYERED_GROUND_TESTS_DIR)
    get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    if(NOT budget OR NOT timeout)
        message(FATAL_ERROR
            "src/rendering/layered_ground/tests: the 'integration' entry of the test taxonomy "
            "could not be read from tests/CMakeLists.txt.")
    endif()
    set(CY_TEST_BUDGET_integration "${budget}")
    set(CY_TEST_TIMEOUT_integration "${timeout}")

    cy_add_test(
        NAME rendering_layered_ground
        KIND integration
        SOURCES "${tests_dir}/test_layered_ground.cpp"
        DEPENDENCIES cy::core-memory cy::rendering-layered-ground cy::rendering-layered-surface
                     cy::rendering-pipeline cy::rhi-null)
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_layered_ground_declare_tests)
