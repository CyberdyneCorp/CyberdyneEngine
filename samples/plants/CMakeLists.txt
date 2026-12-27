# samples/plants — content/vegetation's trees, bushes and ferns as a renderer loads them.
#
# Shared by samples/14-third-person, whose hillside they grow on, by samples/13-rts-api's map, and by
# the editor's viewport, where they are painted. `cy_plant_cook` packs every species with its
# textures' mips into one file, and `cy_sample_plants` reads it back and says how each is drawn.
# `cy_sample_plant_draw` draws a map's species as them in a game's own frame, and
# `cy_sample_plant_trunks` makes their trunks solid.
#
# NOT DECLARED without the importer, which decodes the images.

if(NOT TARGET cy::import)
    message(STATUS "samples/plants: cy::import is not built; the cooked plants are not declared")
    return()
endif()

cy_add_module(
    NAME cy_sample_plants
    LAYER tools
    SOURCES plant_images.cpp plant_look.cpp plant_set.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::rendering-foliage-surface cy::rhi
                        cy::servers-render
    PRIVATE_DEPENDENCIES cy::core-memory cy::import-content)
cy_add_module(
    NAME cy_sample_plant_draw
    LAYER tools
    SOURCES plant_draw.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy_sample_plants cy::foliage cy::rendering-foliage-surface
                        cy::rendering-pipeline)
cy_add_module(
    NAME cy_sample_plant_trunks
    LAYER tools
    SOURCES plant_trunks.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy::foliage cy::game-backend-play cy_sample_plants)
cy_add_module(
    NAME cy_plant_cook
    LAYER tools
    TYPE EXECUTABLE
    SOURCES cook_plants.cpp plant_compress.cpp
    PRIVATE_DEPENDENCIES cy_sample_plants cy::import)

set(CY_PLANT_SOURCE "${CMAKE_SOURCE_DIR}/content/vegetation")
set(CY_COOKED_PLANTS "${CMAKE_CURRENT_BINARY_DIR}/vegetation.cyplants")
file(GLOB CY_PLANT_FILES CONFIGURE_DEPENDS "${CY_PLANT_SOURCE}/*.plant" "${CY_PLANT_SOURCE}/*.png")
add_custom_command(
    OUTPUT "${CY_COOKED_PLANTS}"
    COMMAND cy_plant_cook --source "${CY_PLANT_SOURCE}" --out "${CY_COOKED_PLANTS}"
            fir broadleaf shrub fern
    DEPENDS cy_plant_cook ${CY_PLANT_FILES}
    COMMENT "Cooking the plants (content/vegetation)"
    VERBATIM)
add_custom_target(cy_cooked_plants ALL DEPENDS "${CY_COOKED_PLANTS}")
# Where a target that loads them finds them.
set_target_properties(cy_cooked_plants PROPERTIES CY_COOKED_PLANTS_FILE "${CY_COOKED_PLANTS}")

# integration.plant_trunks: the declared trunks against the models, and against a solver.
if(CY_BUILD_TESTS AND TARGET cy::physics-jolt)
    get_directory_property(plant_trunks_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(plant_trunks_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${plant_trunks_budget}")
    set(CY_TEST_TIMEOUT_integration "${plant_trunks_timeout}")
    cy_add_test(
        NAME plant_trunks
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_plant_trunks.cpp"
        DEPENDENCIES cy_sample_plant_trunks cy::physics-jolt
        DEFINITIONS CY_PLANT_SOURCE="${CY_PLANT_SOURCE}")
endif()
