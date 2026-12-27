# src/ui/platform/tests/ — `integration.ui_platform`: the interface over the headless display server
# and over ones a case invents. Integration, because the file chooser lists a real directory.
set_property(GLOBAL PROPERTY CY_UI_PLATFORM_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_ui_platform_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_UI_PLATFORM_TESTS_DIR)
    get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    if(NOT budget OR NOT timeout)
        message(FATAL_ERROR "src/ui/platform/tests: the 'integration' entry of the taxonomy is missing.")
    endif()
    set(CY_TEST_BUDGET_integration "${budget}")
    set(CY_TEST_TIMEOUT_integration "${timeout}")
    cy_add_test(
        NAME ui_platform
        KIND integration
        SOURCES "${tests_dir}/test_ui_platform.cpp"
        DEPENDENCIES cy::ui-platform cy::platform-headless cy::core-assets
        DEFINITIONS CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(cy_test_integration_ui_platform
                               PRIVATE "${CMAKE_SOURCE_DIR}/src/ui/toolkit/tests")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_ui_platform_declare_tests)
