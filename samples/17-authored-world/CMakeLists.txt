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

cy_add_module(
    NAME cy_sample_authored_world
    LAYER tools
    SOURCES world_package.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy::core-assets cy::foliage cy::terrain cy::scene cy::scene-serialization)

cy_add_module(
    NAME cy_world_cook
    LAYER tools
    TYPE EXECUTABLE
    SOURCES cook_main.cpp world_cook.cpp
    PRIVATE_DEPENDENCIES cy_sample_authored_world cy_sample_plants cy::editor-backend cy::import)
target_include_directories(cy_world_cook PRIVATE "${authored_viewport}")

get_target_property(authored_plants cy_cooked_plants CY_COOKED_PLANTS_FILE)

if(CY_BUILD_TESTS)
    get_directory_property(authored_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(authored_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${authored_budget}")
    set(CY_TEST_TIMEOUT_integration "${authored_timeout}")
    # integration.authored_world: a project's painted world cooked, loaded and compared; the refusals.
    cy_add_test(
        NAME authored_world
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_authored_world.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/world_cook.cpp"
        DEPENDENCIES cy_sample_authored_world cy_sample_plants cy::editor-backend cy::import
        DEFINITIONS CY_TEST_ENGINE_ROOT="${CMAKE_SOURCE_DIR}"
                    CY_TEST_PLANTS="${authored_plants}"
                    CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(cy_test_integration_authored_world PRIVATE "${authored_viewport}")
    add_dependencies(cy_test_integration_authored_world cy_cooked_plants)
endif()

if(NOT TARGET cy::sample-play OR NOT TARGET cy::ship)
    message(STATUS "samples/17-authored-world: the game needs the play host; only its "
                   "cook is built")
    return()
endif()

cy_add_module(
    NAME cy_sample_authored-world
    LAYER tools
    TYPE EXECUTABLE
    ALIAS cy::sample-authored-world
    SOURCES
        main.cpp
        world_game.cpp
        world_view.cpp
        "${authored_viewport}/authored_components.cpp"
        "${authored_viewport}/authored_frame.cpp"
        "${authored_viewport}/ground_materials.cpp"
        "${authored_viewport}/ocean_preview.cpp"
        "${authored_viewport}/painted_plants.cpp"
        "${authored_viewport}/scene_materials_shipped.cpp"
        "${authored_viewport}/terrain_detail.cpp"
        "${authored_viewport}/terrain_ground.cpp"
        "${authored_viewport}/wind_field_preview.cpp"
        "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
    PRIVATE_DEPENDENCIES
        cy_sample_authored_world
        cy_sample_plants
        cy::foliage-grass
        cy::graph-material
        cy::import
        cy::rendering-foliage-surface
        cy::rendering-gi-gpu
        cy::rendering-layered-ground
        cy::rendering-layered-surface
        cy::rendering-lightmaps
        cy::rendering-pipeline
        cy::rendering-skinning
        cy::rendering-sky-gpu
        cy::rhi-vulkan
        cy::sample-first-light
        cy::sample-play
        cy::sample-water-surface
        cy::shader
        cy::ship
        cy::weather)
target_include_directories(cy_sample_authored-world
                           PRIVATE "${authored_viewport}" "${CMAKE_SOURCE_DIR}/tests/render")
# A game is told where its content is, so the viewport's own search has nowhere to look.
target_compile_definitions(cy_sample_authored-world PRIVATE CY_COOKED_PLANTS="" CY_EDITOR_ENGINE_ROOT="")

# smoke.packaged_world: the sample painted by a staged editor, packaged, unpacked and run, and the
# plants it holds compared with the ones the editor placed. tools/ship/test_packaged_world.py.
find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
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
