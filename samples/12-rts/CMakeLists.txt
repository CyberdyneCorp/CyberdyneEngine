# samples/12-rts — a real-time strategy game that is an editor project and nothing more: no program of its
# own, no host. samples/17-authored-world's plays it, as `just package world` ships it.
#
# smoke.rts_game: the project authored, packaged, played with a recorded hand and compared with the
# editor's Play mode. smoke.rts_game_controls: what the hand can do. Two entries, each inside the smoke
# tier's time on a hosted runner. tools/ship/test_rts_game.py.
get_property(rts_profile GLOBAL PROPERTY CY_PLAYABLE_WORLD_PROFILE)
if(NOT rts_profile)
    message(STATUS "samples/12-rts: smoke.rts_game needs what smoke.playable_world does; "
                   "it is not registered")
    return()
endif()
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
get_directory_property(rts_smoke_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                       DEFINITION CY_TEST_TIMEOUT_smoke)
add_test(NAME smoke.rts_game
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_game.py"
                 --build-dir "${CMAKE_BINARY_DIR}" --profile "${rts_profile}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME smoke.rts_game_controls
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_game.py" --controls
                 --build-dir "${CMAKE_BINARY_DIR}" --profile "${rts_profile}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
# They compile into the directory the other project's module does, so all take turns.
set_tests_properties(smoke.rts_game smoke.rts_game_controls PROPERTIES
                     LABELS "smoke" TIMEOUT "${rts_smoke_timeout}" RESOURCE_LOCK cy_world_module)
cy_sample_requires_editor("${rts_profile}" smoke.rts_game smoke.rts_game_controls)
set_property(TEST smoke.rts_game smoke.rts_game_controls APPEND PROPERTY FIXTURES_REQUIRED cy_world_module)
