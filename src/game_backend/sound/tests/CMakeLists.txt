# integration.project_sound: a project's sound files on disk, played into a buffer the cases read.
# DEFERRED, because cy_add_test is declared after this directory.
set_property(GLOBAL PROPERTY CY_PROJECT_SOUND_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_project_sound_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_PROJECT_SOUND_TESTS_DIR)
    get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${budget}")
    set(CY_TEST_TIMEOUT_integration "${timeout}")
    cy_add_test(
        NAME project_sound
        KIND integration
        SOURCES "${tests_dir}/test_project_sound.cpp"
        DEPENDENCIES cy::game-backend-sound cy::scene
        DEFINITIONS "CY_TEST_BINARY_DIR=\"${CMAKE_BINARY_DIR}/project-sound\"")
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_project_sound_declare_tests)
