# src/game_backend/ — the adapters behind ABI 1.3's game services. `add-swift-game-api`.
#
# `cy::abi` owns the entries and their thunks and names no server (cy/abi/game/services.h). This
# module is the other half: one adapter per service, each implementing its `cy::abi::game::*Backend`
# over the engine subsystem that owns the verb, and each binding itself onto a `cy::abi::Host` with
# its own `bind()`. It sits beside src/editor_backend/ and for the same reason: it is above the ABI
# and above the subsystems it adapts, and nothing below it links back.
#
# ONE SOURCE FILE PER SERVICE, OWNED BY ONE IMPLEMENTER (design.md, "File ownership"):
#   input_backend.cpp, camera_backend.cpp        A
#   physics_backend.cpp, navigation_backend.cpp  B
#   audio_backend.cpp, spawn_backend.cpp         C
#
# AND ONE THAT IS NOT AN ADAPTER: graph_behaviours.cpp (#29, visual scripting) runs compiled gameplay
# graphs on scene entities, and plays their cues through the audio adapter above — the same verb a
# Swift game reaches through the ABI — so it lives beside the adapters it shares.
cy_add_module(
    NAME cy_game_backend
    LAYER abi
    ALIAS cy::game-backend
    TYPE STATIC
    SOURCES
        src/input_backend.cpp
        src/input_rebinding.cpp
        src/camera_backend.cpp
        src/physics_backend.cpp
        src/navigation_backend.cpp
        src/navigation_state.cpp
        src/navigation_groups.cpp
        src/navigation_detours.cpp
        # ABI 1.25 (`fight-in-an-authored-game`): who fights whom.
        src/combat_backend.cpp
        src/combat_state.cpp
        src/audio_backend.cpp
        src/spawn_backend.cpp
        src/graph_behaviours.cpp
        # ABI 1.5 (`add-swift-m12-gaps`): rigid bodies, characters and script behaviours on nodes.
        src/body_backend.cpp
        src/character_backend.cpp
        src/scene_bridge.cpp
        # The camera rig's batched collision and occlusion queries, answered by a physics world.
        src/camera_collision.cpp
        # ABI 1.21: behaviours' collision callbacks, from the physics bridge's collision channel.
        src/collision_dispatch.cpp
        # ABI 1.17: the display settings and the player's files a game's menus change.
        src/menu_backends.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES
        cy::abi
        cy::core-assets
        cy::core-diagnostics
        cy::core-jobs
        cy::gameplay
        cy::graph
        cy::servers-input
        cy::servers-camera
        cy::camera
        cy::servers-physics
        cy::navigation
        cy::servers-audio
        cy::audio-streaming
        cy::scene
        cy::scene-serialization)

# ABI 1.7's animation adapter, a module of its own because it names the animation runtime, which
# `-D CY_ANIMATION=OFF` removes. See animation/CMakeLists.txt.
if(CY_ANIMATION)
    add_subdirectory(animation)
endif()

# ABI 1.8's lockstep adapter, a module of its own because it links the deterministic math module;
# see lockstep/CMakeLists.txt.
add_subdirectory(lockstep)

# An authored world playing: the editor's Play mode and a packaged world, over the play session.
add_subdirectory(play)

# A project's mixer, cues and sound sources playing: the editor's Play mode and a packaged world.
add_subdirectory(sound)

# ABI 1.20's online lockstep, a module of its own because it links cy::networking, which
# `-D CY_NETWORKING=OFF` removes; see net_lockstep/CMakeLists.txt.
if(TARGET cy::networking)
    add_subdirectory(net_lockstep)
endif()

# ABI 1.9's global illumination adapter, a module of its own because it links CyberGI; see
# illumination/CMakeLists.txt.
add_subdirectory(illumination)

# ABI 1.10's fog of war adapter, a module of its own because it links cy::gameplay-fog; see
# fog/CMakeLists.txt.
add_subdirectory(fog)

# ABI 1.11's lights adapter, a module of its own because it links cy::rendering-lighting; see
# lights/CMakeLists.txt.
add_subdirectory(lights)

# ABI 1.13's first-person adapter, a module of its own because it links cy::rendering-viewmodel;
# see first_person/CMakeLists.txt.
add_subdirectory(first_person)

# ABI 1.15's effects and decals adapters, modules of their own because one links cy::vfx — which
# `-D CY_VFX=OFF` removes, and the effects adapter with it — and the other cy::rendering-lighting;
# see effects/CMakeLists.txt and decals/CMakeLists.txt.
if(CY_VFX)
    add_subdirectory(effects)
endif()
add_subdirectory(decals)

# ABI 1.19's online-play adapter, a module of its own because it links CyberNet, which
# `-D CY_NETWORKING=OFF` removes; see netplay/CMakeLists.txt.
if(CY_NETWORKING)
    add_subdirectory(netplay)
endif()

# #29: `step_towards` is the one statement of a graph unit's arithmetic, and its Swift twin must agree
# with it float for float. Swift does not contract; GCC (aarch64) and clang (macOS) fuse
# `x += dx / distance * step` into a multiply-add, which moved the graph unit off its twin by an ULP
# from the twentieth tick on arm64. The flag only, not a declared determinism profile: the adapters
# beside it make no profile claim. See src/gameplay/CMakeLists.txt for the same argument.
# ABI 1.6's interface adapter, over CyberUI. A target of its own because CyberUI is behind CY_UI and
# the other adapters are not: `-D CY_UI=OFF` removes this and nothing else, and an embedder with no
# screen binds no `UiBackend`, so every `ui_*` entry answers UNAVAILABLE.
if(CY_UI)
    cy_add_module(
        NAME cy_game_backend_ui
        LAYER abi
        ALIAS cy::game-backend-ui
        TYPE STATIC
        SOURCES ui/src/ui_backend.cpp ui/src/ui_toolkit_backend.cpp
        PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/ui/include"
        PUBLIC_DEPENDENCIES cy::abi cy::ui cy::ui-text cy::ui-toolkit)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cy_game_backend PRIVATE -ffp-contract=off)
elseif(MSVC)
    target_compile_options(cy_game_backend PRIVATE /fp:precise)
endif()

# One integration suite per service, each registered when its source exists — so an implementer adds
# a test file and nothing else, and a service with no suite is visibly absent at configure time.
if(CY_BUILD_TESTS)
    set_property(GLOBAL PROPERTY CY_GAME_BACKEND_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    function(cy_game_backend_declare_tests)
        get_property(tests_dir GLOBAL PROPERTY CY_GAME_BACKEND_TESTS_DIR)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_integration)
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_integration)
        set(CY_TEST_BUDGET_integration "${budget}")
        set(CY_TEST_TIMEOUT_integration "${timeout}")
        # A suite that needs a concrete backend behind its server's interface names it here; the
        # adapters themselves never link one.
        set(extra_physics cy::physics-reference)
        set(extra_bodies cy::physics-reference)
        set(extra_character cy::physics-reference)
        set(extra_camera_collision cy::physics-reference)
        # THE INPUT ADAPTER'S SUITE BY NAME, so `tools/roadmap/requirements-coverage.toml` can name
        # it: the pointer's motion in a frame is answered there, and the map reads literal names.
        cy_add_test(
            NAME game_backend_input
            KIND integration
            SOURCES "${tests_dir}/test_input_backend.cpp"
            DEPENDENCIES cy::game-backend)
        foreach(service IN ITEMS camera physics navigation combat audio spawn graph bodies character
                                 scene camera_collision menu)
            if(EXISTS "${tests_dir}/test_${service}_backend.cpp")
                cy_add_test(
                    NAME game_backend_${service}
                    KIND integration
                    SOURCES "${tests_dir}/test_${service}_backend.cpp"
                    DEPENDENCIES cy::game-backend ${extra_${service}})
            else()
                message(STATUS "game_backend: no suite for '${service}' yet "
                               "(tests/test_${service}_backend.cpp)")
            endif()
        endforeach()
        # ABI 1.21: a system and a behaviour reading one contact, over the real physics bridge.
        cy_add_test(
            NAME game_backend_collisions
            KIND integration
            SOURCES "${tests_dir}/test_collision_dispatch.cpp"
            DEPENDENCIES cy::game-backend cy::physics-bridge cy::physics-reference)
        # Issue #87: ABI 1.17's streamed tracks over a real stream player. Declared by name rather
        # than through the loop above, so the requirements map can find the suite it cites.
        cy_add_test(
            NAME game_backend_audio_streams
            KIND integration
            SOURCES "${tests_dir}/test_audio_streams.cpp"
            DEPENDENCIES cy::game-backend)
        # The interface adapter is behind CY_UI with CyberUI itself.
        if(TARGET cy_game_backend_ui)
            cy_add_test(
                NAME game_backend_ui
                KIND integration
                SOURCES "${tests_dir}/test_ui_backend.cpp" "${tests_dir}/test_ui_toolkit_backend.cpp"
                DEPENDENCIES cy::game-backend-ui)
        endif()
        # The gameplay graph suite reads the graph the editor writes for #29's acceptance scenario
        # from the one place both sides compare against.
        # The Play debugger and hot reload (#84) are cases of the same suite, over the same scene.
        if(TARGET cy_test_integration_game_backend_graph)
            target_sources(cy_test_integration_game_backend_graph PRIVATE
                "${tests_dir}/test_graph_debugger.cpp")
            target_compile_definitions(cy_test_integration_game_backend_graph PRIVATE
                "CY_SCRIPT_FIXTURE_DIR=\"${CMAKE_SOURCE_DIR}/src/editor_backend/tests/data\"")
        endif()
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_game_backend_declare_tests)
endif()
