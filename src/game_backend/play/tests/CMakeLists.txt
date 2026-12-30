# integration.authored_play and integration.play_navigation: a world played over a real solver, with a
# game module written in C.
# DEFERRED, because cy_add_test and the solver are declared after this directory.
set_property(GLOBAL PROPERTY CY_AUTHORED_PLAY_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_authored_play_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_AUTHORED_PLAY_TESTS_DIR)
    # Contacts are what most of it is about, and the reference solver resolves none.
    if(NOT TARGET cy::physics-jolt)
        message(STATUS "game_backend: integration.authored_play needs CY_PHYSICS; not declared")
        return()
    endif()
    get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${budget}")
    set(CY_TEST_TIMEOUT_integration "${timeout}")
    cy_add_module(
        NAME cy_authored_play_players
        LAYER tools
        TYPE SHARED
        SOURCES "${tests_dir}/module/players.c"
        PRIVATE_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/src/abi/include")
    if(UNIX)
        target_link_libraries(cy_authored_play_players PRIVATE m)
    endif()
    if(WIN32)
        set_target_properties(cy_authored_play_players PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()
    cy_add_test(
        NAME authored_play
        KIND integration
        SOURCES "${tests_dir}/test_authored_play.cpp"
        DEPENDENCIES cy::game-backend-play cy::physics-jolt cy::rendering-selection
        DEFINITIONS "CY_PLAYERS_MODULE=\"$<TARGET_FILE:cy_authored_play_players>\""
                    "CY_GAME_INPUT_WIRE=\"${tests_dir}/data/game_input_v1.wire\"")
    cy_add_test(
        NAME play_navigation
        KIND integration
        SOURCES "${tests_dir}/test_play_navigation.cpp"
        DEPENDENCIES cy::game-backend-play cy::physics-jolt cy::core-assets cy::navigation-recast
        DEFINITIONS "CY_PLAYERS_MODULE=\"$<TARGET_FILE:cy_authored_play_players>\""
                    "CY_PLAY_NAVIGATION_WORK=\"${CMAKE_BINARY_DIR}/play-navigation-work\"")
    # What a play has made, whose end is too far away for a world to come to in a test.
    target_include_directories(cy_test_integration_play_navigation PRIVATE "${tests_dir}/../src")
    add_dependencies(cy_test_integration_authored_play cy_authored_play_players)
    add_dependencies(cy_test_integration_play_navigation cy_authored_play_players)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_authored_play_declare_tests)
