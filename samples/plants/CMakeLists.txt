# samples/plants/ — content/vegetation's trees, bushes and ferns for the sample games: the cooked
# set and its reader, the cook, and what draws them in a game's forward frame. samples/13-rts-api
# and samples/14-third-person both draw their maps' plants with it. See README.md.
if(NOT TARGET cy::rendering-foliage-surface)
    return()
endif()

cy_add_module(
    NAME cy_sample_plants
    LAYER tools
    SOURCES plant_set.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::rendering-foliage-surface)
if(TARGET cy::foliage)
    cy_add_module(
        NAME cy_sample_plant_draw
        LAYER tools
        SOURCES plant_draw.cpp
        PUBLIC_DEPENDENCIES cy_sample_plants cy::foliage cy::rendering-culling
                            cy::rendering-material cy::rendering-pipeline)
endif()

if(NOT TARGET cy::import)
    return()
endif()
cy_add_module(
    NAME cy_plant_cook
    LAYER tools
    TYPE EXECUTABLE
    SOURCES cook_plants.cpp
    PRIVATE_DEPENDENCIES cy_sample_plants cy::import)

# cy_cook_plants(<target> <output> <species>...): the named species with every texture's mips built.
file(GLOB CY_PLANT_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/content/vegetation/*.plant" "${CMAKE_SOURCE_DIR}/content/vegetation/*.png")
set(CY_PLANT_SOURCES "${CY_PLANT_SOURCES}" CACHE INTERNAL "content/vegetation's files")
function(cy_cook_plants target output)
    add_custom_command(
        OUTPUT "${output}"
        COMMAND cy_plant_cook --source "${CMAKE_SOURCE_DIR}/content/vegetation"
                --out "${output}" ${ARGN}
        DEPENDS cy_plant_cook ${CY_PLANT_SOURCES}
        COMMENT "Cooking plants (content/vegetation): ${ARGN}"
        VERBATIM)
    add_custom_target(${target} ALL DEPENDS "${output}")
endfunction()
