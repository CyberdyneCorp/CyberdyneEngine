# src/game_backend/play/ — an authored world's behaviours, bodies, ground, input and camera, running.
#
# `cy::gameplay::PlaySession` simulates a world the editor authored. This is what runs the game on
# it: the project's Swift module, its behaviours with their authored exports, and every service they
# call. The editor's Play mode and a packaged world are both this module over a `PlaySession`, so
# neither can come to behave differently from the other.
#
# A module of its own because it links the play session, the physics bridge and the terrain, which no
# single adapter needs.
cy_add_module(
    NAME cy_game_backend_play
    LAYER abi
    ALIAS cy::game-backend-play
    TYPE STATIC
    SOURCES
        src/authored_navigation.cpp
        src/authored_play.cpp
        src/gameplay_input.cpp
        src/play_battle.cpp
        src/play_camera.cpp
        src/play_decals.cpp
        src/play_fog.cpp
        src/play_ground.cpp
        src/play_marks.cpp
        src/play_navigation.cpp
        src/play_presence.cpp
        src/play_spawn.cpp
        src/play_state.cpp
        src/remote_input.cpp
        src/painted_strokes.cpp
        src/script_component.cpp
        src/trunk_colliders.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES
        cy::abi
        cy::core-assets
        cy::game-backend
        cy::game-backend-decals
        cy::game-backend-fog
        cy::gameplay-play
        cy::navigation
        cy::physics-bridge
        cy::rendering-selection
        cy::scene
        cy::scene-serialization
        cy::servers-camera
        cy::servers-input
        cy::servers-physics
        cy::terrain)

if(CY_BUILD_TESTS)
    add_subdirectory(tests)
endif()
