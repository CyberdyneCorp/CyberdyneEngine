# samples/17-authored-world — a world authored in the editor, cooked and run as a game: its sculpted
# terrain, its painted layers, its objects and its painted plants (`just package world`). README.md.
#
# cy_world_cook links the editor's evaluation services. The game links neither them nor the shader
# compiler: it reads what the cook stored, and draws it with the editor viewport's own frame.

if(NOT TARGET cy::editor-backend OR NOT TARGET cy_cooked_plants)
    message(STATUS "samples/17-authored-world: the editor's services or the cooked plants are not "
                   "built; the sample is not declared")
    return()
endif()
# The viewport's frame is built for Linux and macOS, and draws plants and layered ground on Vulkan.
if(NOT (LINUX AND CY_RENDERER_VULKAN))
    message(STATUS "samples/17-authored-world: the editor viewport's frame draws painted ground and "
                   "plants on Linux with Vulkan only; the sample is not declared")
    return()
endif()

set(authored_viewport "${CMAKE_SOURCE_DIR}/samples/05b-editor-window/runtime")

# What a graph is compiled with, as one digest in the cook and in the game. Run when a file it reads
# changes.
find_package(Python3 3.9 COMPONENTS Interpreter REQUIRED)
set(authored_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(authored_digest "${CMAKE_SOURCE_DIR}/tools/shaders/source_digest.py")
add_custom_command(
    OUTPUT "${authored_generated}/scene_shader_sources.h"
    COMMAND "${Python3_EXECUTABLE}" "${authored_digest}"
            --header "${authored_generated}/scene_shader_sources.h"
            --depfile "${authored_generated}/scene_shader_sources.d"
    DEPENDS "${authored_digest}"
    DEPFILE "${authored_generated}/scene_shader_sources.d"
    COMMENT "Digesting the shader sources a stored material depends on"
    VERBATIM)

cy_add_module(
    NAME cy_sample_authored_world
    LAYER tools
    SOURCES sound_cook.cpp world_materials.cpp world_package.cpp world_play.cpp world_presence.cpp
            world_sound.cpp
            "${authored_viewport}/graph_surface.cpp" "${authored_viewport}/stored_program.cpp"
            "${authored_generated}/scene_shader_sources.h"
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy::core-assets cy::foliage cy::game-backend-play
                        cy::game-backend-sound cy::gameplay-play cy::terrain cy::scene
                        cy::scene-serialization
    PRIVATE_DEPENDENCIES cy::graph-material cy::import-content cy::physics-reference cy::rendering-material
                         cy::shader cy_sample_plant_trunks)
target_include_directories(cy_sample_authored_world PUBLIC "${authored_viewport}"
                                                    PRIVATE "${authored_generated}")
if(CY_PHYSICS)
    target_link_libraries(cy_sample_authored_world PRIVATE cy::physics-jolt)
    target_compile_definitions(cy_sample_authored_world PRIVATE CY_PHYSICS=1)
endif()
if(CY_ANIMATION)
    target_sources(cy_sample_authored_world PRIVATE "${authored_viewport}/play_animation.cpp")
    target_link_libraries(cy_sample_authored_world PUBLIC cy::game-backend-animation)
    target_compile_definitions(cy_sample_authored_world PUBLIC CY_WORLD_HAS_ANIMATION=1)
endif()
# The effects a world's nodes name, simulated from what the cook compiled. Their compiler is in
# cy_world_material_cook, and never here.
if(CY_VFX)
    target_sources(cy_sample_authored_world PRIVATE "${authored_viewport}/scene_effect_stored.cpp"
                                                    "${authored_viewport}/scene_vfx_parameters.cpp"
                                                    "${authored_viewport}/scene_vfx_runtime.cpp")
    target_link_libraries(cy_sample_authored_world PUBLIC cy::vfx cy::rendering-particles)
    target_compile_definitions(cy_sample_authored_world PUBLIC CY_EDITOR_WINDOW_HAS_VFX=1)
endif()

# A world's material graphs and effects compiled as the viewport compiles them, and its rigs checked. In
# the cook and never in the game.
cy_add_module(
    NAME cy_world_material_cook
    LAYER tools
    SOURCES ground_cook.cpp look_cook.cpp material_cook.cpp presence_cook.cpp "${authored_viewport}/authored_components.cpp"
            "${authored_viewport}/material_runtime.cpp"
            # material_runtime.cpp also holds the Mac preview, which these two are for.
            "${authored_viewport}/wind_field_preview.cpp" "${authored_viewport}/world_view.cpp"
            "${authored_viewport}/scene_program.cpp"
            # The ground's images from their PNGs, compressed: what a game's own reader cannot do.
            "${authored_viewport}/ground_images.cpp" "${authored_viewport}/ground_images_source.cpp"
    PUBLIC_DEPENDENCIES cy_sample_authored_world
    PRIVATE_DEPENDENCIES cy::editor-backend cy::graph-material cy::import cy::rendering-grading
                         cy::rendering-material cy::rendering-material-slang
                         cy::sample-authored-effects cy::sample-first-light cy::shader cy::weather)
target_include_directories(cy_world_material_cook PRIVATE "${authored_viewport}")
target_compile_definitions(cy_world_material_cook PRIVATE
                           CY_SHADER_STAGE_PARENT="${CMAKE_SOURCE_DIR}/src/rendering")
if(CY_ANIMATION)
    target_link_libraries(cy_world_material_cook PRIVATE cy::animation-assets)
endif()
if(CY_VFX)
    target_sources(cy_world_material_cook PRIVATE "${authored_viewport}/scene_effect_compile.cpp")
endif()
if(CY_SHADER_SLANG)
    target_link_libraries(cy_world_material_cook PRIVATE cy::shader-slang)
    target_compile_definitions(cy_world_material_cook PRIVATE CY_SHADER_SLANG=1)
endif()

cy_add_module(
    NAME cy_world_cook
    LAYER tools
    TYPE EXECUTABLE
    SOURCES cook_main.cpp game_icon.cpp world_cook.cpp world_navigation.cpp
            "${authored_viewport}/authored_components.cpp" "${authored_viewport}/nav_author.cpp"
                "${authored_viewport}/nav_sources.cpp"
    PRIVATE_DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                         cy_sample_plants cy::editor-backend cy::game-backend-play cy::import)
target_include_directories(cy_world_cook PRIVATE "${authored_viewport}")

# A level authored by a script bakes its characters' rigs with this: `just author-playable-world`.
if(CY_ANIMATION)
    cy_add_module(
        NAME cy_world_rig_bake
        LAYER tools
        TYPE EXECUTABLE
        SOURCES bake_main.cpp rig_bake.cpp "${authored_viewport}/animation_assets.cpp"
        PRIVATE_DEPENDENCIES cy::animation-assets cy::core-assets cy::editor-backend cy::import)
    target_include_directories(cy_world_rig_bake PRIVATE "${authored_viewport}")
endif()

get_target_property(authored_plants cy_cooked_plants CY_COOKED_PLANTS_FILE)

# integration.authored_trunks: painted trees stop a character, over a real solver.
# DEFERRED, because its game module is integration.authored_play's, itself declared last.
set_property(GLOBAL PROPERTY CY_AUTHORED_TRUNKS_TEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_authored_trunks_declare_test)
    get_property(sample_dir GLOBAL PROPERTY CY_AUTHORED_TRUNKS_TEST_DIR)
    if(TARGET cy_authored_play_players)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_integration)
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_integration)
        set(CY_TEST_BUDGET_integration "${budget}")
        set(CY_TEST_TIMEOUT_integration "${timeout}")
        cy_add_test(
            NAME authored_trunks
            KIND integration
            SOURCES "${sample_dir}/tests/test_authored_trunks.cpp"
            DEPENDENCIES cy_sample_authored_world cy_sample_plant_trunks cy_sample_plants
                         cy::game-backend-play cy::navigation-recast
            DEFINITIONS "CY_PLAYERS_MODULE=\"$<TARGET_FILE:cy_authored_play_players>\""
                        CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
        add_dependencies(cy_test_integration_authored_trunks cy_authored_play_players)
    endif()
endfunction()
if(CY_BUILD_TESTS)
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_authored_trunks_declare_test)
endif()

if(CY_BUILD_TESTS)
    foreach(kind IN ITEMS integration smoke)
        foreach(limit IN ITEMS BUDGET TIMEOUT)
            get_directory_property(CY_TEST_${limit}_${kind} DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                                   DEFINITION CY_TEST_${limit}_${kind})
        endforeach()
    endforeach()
    # integration.authored_world: a project's painted world cooked, loaded and compared; the refusals.
    cy_add_test(
        NAME authored_world
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_authored_world.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_ground_images.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_cook.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_navigation.cpp"
                "${authored_viewport}/authored_components.cpp"
                "${authored_viewport}/nav_author.cpp"
                "${authored_viewport}/nav_sources.cpp"
        DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                     cy_sample_plants cy::editor-backend cy::game-backend-play cy::import
        DEFINITIONS CY_TEST_ENGINE_ROOT="${CMAKE_SOURCE_DIR}"
                    CY_TEST_PLANTS="${authored_plants}"
                    CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(cy_test_integration_authored_world PRIVATE "${authored_viewport}")
    # integration.world_sound: a world with sounds cooked, loaded and heard; the refusals.
    cy_add_test(
        NAME world_sound
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_world_sound.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_cook.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_navigation.cpp"
                "${authored_viewport}/authored_components.cpp" "${authored_viewport}/nav_author.cpp"
                "${authored_viewport}/nav_sources.cpp"
        DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                     cy_sample_plants cy::editor-backend cy::import
        DEFINITIONS CY_TEST_ENGINE_ROOT="${CMAKE_SOURCE_DIR}"
                    CY_TEST_PLANTS="${authored_plants}"
                    CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(cy_test_integration_world_sound PRIVATE "${authored_viewport}")
    add_dependencies(cy_test_integration_world_sound cy_cooked_plants)
    add_dependencies(cy_test_integration_authored_world cy_cooked_plants)
    # integration.packaged_presence: the playable level's rig and effect carried and loaded; the refusals.
    if(CY_ANIMATION AND CY_VFX)
        cy_add_test(
            NAME packaged_presence
            KIND integration
            SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_packaged_presence.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/world_cook.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/world_navigation.cpp"
                    "${authored_viewport}/nav_author.cpp"
                    "${authored_viewport}/nav_sources.cpp"
            DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                         cy_sample_plants cy::editor-backend cy::game-backend-play cy::import
                         cy::vfx
            DEFINITIONS CY_TEST_ENGINE_ROOT="${CMAKE_SOURCE_DIR}"
                        CY_TEST_PLANTS="${authored_plants}"
                        CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
        target_include_directories(cy_test_integration_packaged_presence
                                   PRIVATE "${authored_viewport}")
        add_dependencies(cy_test_integration_packaged_presence cy_cooked_plants)
        # integration.packaged_play: the cooked level played with no device, by a guard written in C:
        # its animation's events, and the embers it stokes.
        cy_add_module(
            NAME cy_packaged_play_guard
            LAYER tools
            TYPE SHARED
            SOURCES tests/module/guard.c
            PRIVATE_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/src/abi/include")
        cy_add_test(
            NAME packaged_play
            KIND integration
            SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_packaged_play.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/rig_bake.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/world_cook.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/world_navigation.cpp"
                    "${authored_viewport}/authored_wind.cpp"
                    "${authored_viewport}/animation_assets.cpp"
                    "${authored_viewport}/nav_author.cpp"
                    "${authored_viewport}/nav_sources.cpp"
            DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                         cy_sample_plants cy::animation-assets cy::editor-backend
                         cy::game-backend-play cy::import cy::vfx
            DEFINITIONS CY_TEST_ENGINE_ROOT="${CMAKE_SOURCE_DIR}"
                        CY_TEST_PLANTS="${authored_plants}"
                        CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
                        CY_GUARD_MODULE="$<TARGET_FILE:cy_packaged_play_guard>")
        target_include_directories(cy_test_integration_packaged_play
                                   PRIVATE "${authored_viewport}")
        add_dependencies(cy_test_integration_packaged_play cy_cooked_plants cy_packaged_play_guard)
    endif()
    # smoke.packaged_material_cook: the playable level's graphs compiled, stored and loaded, with no
    # device; and every refusal. Smoke, because each cook runs the shader compiler.
    cy_add_test(
        NAME packaged_material_cook
        KIND smoke
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_packaged_materials.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_cook.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_navigation.cpp"
                "${authored_viewport}/authored_components.cpp"
                "${authored_viewport}/nav_author.cpp"
                "${authored_viewport}/nav_sources.cpp"
        DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                     cy_sample_plants cy::editor-backend cy::game-backend-play cy::import
                     cy::rendering-material cy::shader
        DEFINITIONS CY_TEST_ENGINE_ROOT="${CMAKE_SOURCE_DIR}"
                    CY_TEST_PLANTS="${authored_plants}"
                    CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(cy_test_smoke_packaged_material_cook PRIVATE "${authored_viewport}")
    add_dependencies(cy_test_smoke_packaged_material_cook cy_cooked_plants)
    if(CY_SHADER_SLANG)
        target_compile_definitions(cy_test_smoke_packaged_material_cook PRIVATE CY_SHADER_SLANG=1)
    endif()
endif()

if(NOT TARGET cy::sample-play OR NOT TARGET cy::ship)
    message(STATUS "samples/17-authored-world: the game needs the play host; only its "
                   "cook is built")
    return()
endif()

# The viewport's frame, without what decides where a graph's shaders come from.
set(authored_frame_sources
    "${authored_viewport}/authored_components.cpp"
    "${authored_viewport}/authored_bloom.cpp"
    "${authored_viewport}/authored_exposure.cpp"
    "${authored_viewport}/authored_fog.cpp"
    "${authored_viewport}/authored_lakes.cpp"
    "${authored_viewport}/authored_rivers.cpp"
    "${authored_viewport}/authored_water.cpp"
    "${authored_viewport}/authored_wind.cpp"
    "${authored_viewport}/authored_frame.cpp"
    "${authored_viewport}/authored_lamp_shadows.cpp"
    "${authored_viewport}/authored_gi_world.cpp"
    "${authored_viewport}/ground_materials.cpp"
    "${authored_viewport}/authored_glass.cpp"
    "${authored_viewport}/model_materials.cpp"
    "${authored_viewport}/ocean_preview.cpp"
    "${authored_viewport}/sea_change.cpp"
    "${authored_viewport}/water_bodies.cpp"
    "${authored_viewport}/water_passes.cpp"
    "${authored_viewport}/under_water.cpp"
    "${authored_viewport}/under_water_pass.cpp"
    "${authored_viewport}/water_body.cpp"
    "${authored_viewport}/painted_plants.cpp"
    "${authored_viewport}/selection_overlay.cpp"
    "${authored_viewport}/skinned_characters.cpp"
    "${authored_viewport}/surface_programs.cpp"
    "${authored_viewport}/terrain_detail.cpp"
    "${authored_viewport}/ground_images.cpp"
    "${authored_viewport}/terrain_ground.cpp"
    "${authored_viewport}/war_fog.cpp"
    "${authored_viewport}/wind_field_preview.cpp"
    "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp")
set(authored_frame_dependencies
    cy_sample_authored_world
    cy_sample_plants
    cy::foliage-grass
    cy::graph-material
    cy::import-content
    cy::rendering-fog
    cy_sample_authored_effects
    cy::rendering-gi-world
    cy::rendering-grading
    cy::rendering-fog-of-war
    cy::rendering-foliage-surface
    cy::rendering-gi-gpu
    cy::rendering-layered-ground
    cy::rendering-layered-surface
    cy::rendering-lightmaps
    cy::rendering-model-surface
    cy::rendering-pipeline
    cy::rendering-selection
    cy::rendering-skinning
    cy::rendering-sky-gpu
    cy::rhi-vulkan
    cy::sample-first-light
    cy::sample-water-surface
    cy::shader
    cy::weather)

cy_add_module(
    NAME cy_sample_authored-world
    LAYER tools
    TYPE EXECUTABLE
    ALIAS cy::sample-authored-world
    SOURCES
        main.cpp
        film.cpp
        game_icon.cpp
        world_game.cpp
        world_view.cpp
        "${authored_viewport}/ground_images_cooked.cpp"
        "${authored_viewport}/scene_materials_shipped.cpp"
        ${authored_frame_sources}
    PRIVATE_DEPENDENCIES
        ${authored_frame_dependencies}
        cy::sample-play
        cy::ship)
cy_ships(cy_sample_authored-world)
target_include_directories(cy_sample_authored-world
                           PRIVATE "${authored_viewport}" "${CMAKE_SOURCE_DIR}/tests/render")
# A game is told where its content is, so the viewport's own search has nowhere to look.
target_compile_definitions(cy_sample_authored-world PRIVATE CY_COOKED_PLANTS="" CY_EDITOR_ENGINE_ROOT="")

# The same frame with the compiler, reading a project, for smoke.packaged_materials to compare the game
# with.
if(CY_BUILD_TESTS AND CY_SHADER_SLANG)
    cy_add_module(
        NAME cy_world_viewport_picture
        LAYER tools
        TYPE EXECUTABLE
        SOURCES tests/viewport_picture.cpp world_view.cpp ${authored_frame_sources}
        PRIVATE_DEPENDENCIES ${authored_frame_dependencies} cy_world_material_cook cy::gameplay-play
                             cy::physics-reference)
    target_include_directories(cy_world_viewport_picture
                               PRIVATE "${authored_viewport}" "${CMAKE_SOURCE_DIR}/tests/render")
    target_compile_definitions(cy_world_viewport_picture PRIVATE
                               CY_COOKED_PLANTS="" CY_EDITOR_ENGINE_ROOT=""
                               CY_ENGINE_ROOT="${CMAKE_SOURCE_DIR}")
endif()

# The editor's Play mode over an exported world, for smoke.playable_world to compare the game with.
if(CY_BUILD_TESTS AND TARGET cy::physics-jolt)
    cy_add_module(
        NAME cy_world_play_reference
        LAYER tools
        TYPE EXECUTABLE
        SOURCES tests/play_reference.cpp world_cook.cpp world_navigation.cpp
                "${authored_viewport}/authored_components.cpp"
                "${authored_viewport}/nav_author.cpp"
                "${authored_viewport}/nav_sources.cpp" "${authored_viewport}/script_runtime.cpp"
                "${authored_viewport}/viewport_interface.cpp"
        PRIVATE_DEPENDENCIES cy_sample_authored_world cy_world_material_cook cy_sample_plant_trunks
                             cy_sample_plants cy::editor-backend cy::import cy::game-backend-play
                             cy::physics-jolt cy::sample-play)
    target_include_directories(cy_world_play_reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
                                                               "${authored_viewport}")
endif()

# smoke.packaged_materials: the playable level's graph materials cooked, drawn by the game and by the
# viewport, and refused. smoke.packaged_light: the same with GI, and of the abbey, which are the slowest
# to draw. smoke.packaged_waters: the same with a wind and waters. tools/ship/test_packaged_materials.py.
# smoke.gltf_textures: a glTF's textures imported, and drawn by both. tools/ship/test_gltf_textures.py.
find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(TARGET cy_world_viewport_picture AND Python3_Interpreter_FOUND)
    get_directory_property(authored_smoke_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_smoke)
    foreach(authored_smoke IN ITEMS packaged_materials gltf_textures)
        add_test(NAME smoke.${authored_smoke}
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_SOURCE_DIR}/tools/ship/test_${authored_smoke}.py"
                         --build-dir "${CMAKE_BINARY_DIR}"
                 WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
        set_tests_properties(smoke.${authored_smoke} PROPERTIES
                             LABELS "smoke" TIMEOUT "${authored_smoke_timeout}")
    endforeach()
    foreach(authored_part IN ITEMS light waters)
        add_test(NAME smoke.packaged_${authored_part}
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_SOURCE_DIR}/tools/ship/test_packaged_materials.py"
                         --build-dir "${CMAKE_BINARY_DIR}" --${authored_part}
                 WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
        set_tests_properties(smoke.packaged_${authored_part} PROPERTIES
                             LABELS "smoke" TIMEOUT "${authored_smoke_timeout}")
    endforeach()
endif()

# smoke.packaged_world: the sample painted by a staged editor, packaged, unpacked and run, and the
# plants it holds compared with the ones the editor placed. tools/ship/test_packaged_world.py.
if(NOT CY_BUILD_TESTS OR NOT Python3_Interpreter_FOUND OR NOT TARGET cy_ship_tool)
    return()
endif()
cy_find_editor_tool(authored_cargo cargo)
cy_find_editor_tool(authored_just just)
set(authored_profile "")
foreach(candidate IN LISTS CY_PROFILES)
    if(CY_PROFILE_${candidate}_CONFIG STREQUAL CMAKE_BUILD_TYPE)
        set(authored_profile "${candidate}")
    endif()
endforeach()
get_directory_property(authored_smoke_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                       DEFINITION CY_TEST_TIMEOUT_smoke)
if(NOT authored_profile OR NOT authored_smoke_timeout OR NOT authored_cargo OR NOT authored_just)
    message(STATUS "samples/17-authored-world: smoke.packaged_world needs the editor's toolchain "
                   "(cargo and just); it is not registered")
    return()
endif()
add_test(NAME smoke.packaged_world
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_packaged_world.py"
                 --build-dir "${CMAKE_BINARY_DIR}" --profile "${authored_profile}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(smoke.packaged_world PROPERTIES
                     LABELS "smoke" TIMEOUT "${authored_smoke_timeout}")
cy_sample_requires_editor("${authored_profile}" smoke.packaged_world)

# smoke.gltf_editor: a textured glTF imported and placed by the editor's command, in the viewport, in Play
# and in the packaged game. tools/ship/test_gltf_editor.py.
if(TARGET cy_world_viewport_picture)
    add_test(NAME smoke.gltf_editor
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_gltf_editor.py"
                     --build-dir "${CMAKE_BINARY_DIR}" --profile "${authored_profile}"
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set_tests_properties(smoke.gltf_editor PROPERTIES
                         LABELS "smoke" TIMEOUT "${authored_smoke_timeout}")
    cy_sample_requires_editor("${authored_profile}" smoke.gltf_editor)
endif()

# smoke.playable_world: a level with behaviours, packaged, played with a recorded input and compared
# with the editor's Play mode. tools/ship/test_playable_world.py.
if(NOT TARGET cy_world_play_reference OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
set(authored_driver "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${authored_driver}" --probe
                RESULT_VARIABLE authored_swift_result
                OUTPUT_QUIET ERROR_QUIET)
if(NOT authored_swift_result EQUAL 0)
    message(STATUS "samples/17-authored-world: no Swift toolchain; smoke.playable_world is not registered")
    return()
endif()
# The module the packager compiles, compiled first and as a fixture, as the editor is
# (samples/editor_fixture.cmake): a cold build of CyberdyneKit and its macros takes minutes, which is
# not a test's time to spend. A build step would not do: CI's test jobs unpack the tree from a tar,
# which keeps whole seconds, and SwiftPM builds everything again when a file's time differs at all.
# tools/ship/package.py's compile_behaviours builds in the same directory with the same arguments.
set(authored_module "${CMAKE_BINARY_DIR}/world-module")
add_test(NAME smoke.world_module_build
         COMMAND "${Python3_EXECUTABLE}" "${authored_driver}" --work "${authored_module}"
                 --out "${authored_module}/out"
                 --generation "0=${CMAKE_CURRENT_SOURCE_DIR}/playable/game"
                 --configuration release --static-stdlib
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(smoke.world_module_build PROPERTIES
                     LABELS "smoke" TIMEOUT "${CY_EDITOR_BUILD_TIMEOUT}"
                     FIXTURES_SETUP cy_world_module RESOURCE_LOCK cy_world_module)
# Two entries, each inside the smoke tier's time on a hosted runner. All three compile into
# world-module, so they take turns.
add_test(NAME smoke.playable_world
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_playable_world.py"
                 --build-dir "${CMAKE_BINARY_DIR}" --profile "${authored_profile}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_test(NAME smoke.playable_world_faults
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ship/test_playable_world.py"
                 --faults --build-dir "${CMAKE_BINARY_DIR}" --profile "${authored_profile}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(smoke.playable_world smoke.playable_world_faults PROPERTIES
                     LABELS "smoke" TIMEOUT "${authored_smoke_timeout}"
                     RESOURCE_LOCK cy_world_module)
cy_sample_requires_editor("${authored_profile}" smoke.playable_world smoke.playable_world_faults)
# Another project played by the same program asks what these two did (samples/12-rts).
set_property(GLOBAL PROPERTY CY_PLAYABLE_WORLD_PROFILE "${authored_profile}")
set_property(TEST smoke.playable_world smoke.playable_world_faults
             APPEND PROPERTY FIXTURES_REQUIRED cy_world_module)
# The same level in the editor a person opens, where a painted terrain is drawn while it plays.
if(TARGET cy_editor_window_runtime)
    add_test(NAME smoke.editor_window_play
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/samples/05b-editor-window/play_window.py"
                     --profile "${authored_profile}"
                     --runtime "$<TARGET_FILE:cy_editor_window_runtime>"
                     --modules "${authored_module}"
                     --work "${CMAKE_CURRENT_BINARY_DIR}/play-window"
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    # And played by hand: the keyboard and mouse a person gives the Game view.
    add_test(NAME smoke.editor_window_play_input
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/samples/05b-editor-window/play_input_window.py"
                     --profile "${authored_profile}"
                     --runtime "$<TARGET_FILE:cy_editor_window_runtime>"
                     --modules "${authored_module}"
                     --work "${CMAKE_CURRENT_BINARY_DIR}/play-input-window"
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set(authored_windows smoke.editor_window_play smoke.editor_window_play_input)
    set_tests_properties(${authored_windows} PROPERTIES
                         LABELS "smoke" TIMEOUT "${authored_smoke_timeout}"
                         SKIP_RETURN_CODE 3
                         RUN_SERIAL TRUE)
    cy_sample_requires_editor("${authored_profile}" ${authored_windows})
    set_property(TEST ${authored_windows} APPEND PROPERTY FIXTURES_REQUIRED cy_world_module)
endif()
