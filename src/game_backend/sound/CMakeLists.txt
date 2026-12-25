# src/game_backend/sound/ — a project's sound: the mixer, the cues and the world's sources as they are
# authored, and what plays them.
#
# The editor's previews and Play mode (`cy::editor::AudioAuthoring`) and a packaged world are both
# this module, so a world cannot sound one way in the editor and another in the game.
cy_add_module(
    NAME cy_game_backend_sound
    LAYER abi
    ALIAS cy::game-backend-sound
    TYPE STATIC
    SOURCES
        src/project_sound.cpp
        src/sound_assets.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES
        cy::game-backend
        cy::scene-serialization
        cy::servers-audio)

if(CY_BUILD_TESTS)
    add_subdirectory(tests)
endif()
