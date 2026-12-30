# samples/12-rts — a real-time strategy game that is an editor project and nothing more: no program of its
# own, no host. samples/17-authored-world's plays it, as `just package world` ships it.
#
# smoke.rts_game: the project authored, packaged, played with a recorded hand and compared with the
# editor's Play mode. smoke.rts_game_controls: what the hand can do. tools/ship/test_rts_game.py.
# smoke.rts_game_economy: gathering, building and training, by another hand. tools/ship/test_rts_economy.py.
# smoke.rts_game_battle: a base stormed and razed, by a third hand. tools/ship/test_rts_battle.py.
# smoke.rts_match, _duel and _fair_play: the match against its opponent, two opponents, and what one knows.
# tools/ship/test_rts_match.py.
# smoke.rts_sound and _minimap: what the player hears, and the minimap with the control groups.
# tools/ship/test_rts_sound.py.
# smoke.rts_menu, _saves, _saves_any_step and _save_files: the menu and the pause, and a match saved and gone on with.
# tools/ship/test_rts_saves.py.
# smoke.rts_looks: what the soldiers, workers and buildings are seen to do. tools/ship/test_rts_looks.py.
# Fourteen entries, each inside the smoke tier's time on a hosted runner.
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
add_test(NAME smoke.rts_game_economy
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_economy.py"
                 --build-dir "${CMAKE_BINARY_DIR}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME smoke.rts_game_battle
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_battle.py"
                 --build-dir "${CMAKE_BINARY_DIR}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME smoke.rts_sound
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_sound.py"
                 --build-dir "${CMAKE_BINARY_DIR}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME smoke.rts_minimap
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_sound.py" --minimap
                 --build-dir "${CMAKE_BINARY_DIR}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set(rts_smokes smoke.rts_game smoke.rts_game_controls smoke.rts_game_economy smoke.rts_game_battle
               smoke.rts_sound smoke.rts_minimap)
set(rts_mode_duel --duel)
set(rts_mode_fair_play --fair)
foreach(rts_play IN ITEMS match duel fair_play)
    add_test(NAME smoke.rts_${rts_play}
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_match.py"
                     --build-dir "${CMAKE_BINARY_DIR}" --profile "${rts_profile}" ${rts_mode_${rts_play}}
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    list(APPEND rts_smokes smoke.rts_${rts_play})
endforeach()
set(rts_mode_menu --menu)
set(rts_mode_saves_any_step --any-step)
set(rts_mode_save_files --files)
foreach(rts_act IN ITEMS menu saves saves_any_step save_files)
    add_test(NAME smoke.rts_${rts_act}
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_saves.py"
                     --build-dir "${CMAKE_BINARY_DIR}" --profile "${rts_profile}" ${rts_mode_${rts_act}}
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    list(APPEND rts_smokes smoke.rts_${rts_act})
endforeach()
add_test(NAME smoke.rts_looks
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_rts_looks.py"
                 --build-dir "${CMAKE_BINARY_DIR}" --profile "${rts_profile}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
list(APPEND rts_smokes smoke.rts_looks)
# They compile into the directory the other project's module does, so all take turns.
set_tests_properties(${rts_smokes} PROPERTIES
                     LABELS "smoke" TIMEOUT "${rts_smoke_timeout}" RESOURCE_LOCK cy_world_module)
cy_sample_requires_editor("${rts_profile}" ${rts_smokes})
set_property(TEST ${rts_smokes} APPEND PROPERTY FIXTURES_REQUIRED cy_world_module)
