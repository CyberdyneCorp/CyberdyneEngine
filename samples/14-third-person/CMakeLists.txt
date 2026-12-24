# samples/14-third-person — a third-person game written in Swift, drawn by the engine's frame.
#
# The same three parts as samples/13-rts-api: a Swift game module built by SwiftPM, a C++ host that
# loads it over the C ABI and binds the adapters the game calls, and tests that run the host as a
# separate process. The level is a cooked package: content/third-person/hillside.cymap, cooked by
# the RTS test map's cook (`cy_rts_map_cook`, samples/13-rts-api/map/) into the build tree beside
# the sample, and read back through the asset system. See README.md.
#
# NOT DECLARED without what it is made of: a Swift toolchain (the game IS a Swift module), the
# animation runtime (the hero's blend space and feet), Jolt (the terrain is a triangle mesh and the
# ramp a turned box, which the reference backend collides as their bounds), and the map's cook.

if(NOT CY_ANIMATION OR NOT CY_PHYSICS)
    message(STATUS "samples/14-third-person: CY_ANIMATION and CY_PHYSICS are both needed (the "
                   "hero's animation, the Jolt world it walks on); the sample is not declared.")
    return()
endif()
if(NOT TARGET cy_rts_map_cook OR NOT TARGET cy_sample_rts_map)
    message(STATUS "samples/14-third-person: the map cook (samples/13-rts-api/map) is not built; "
                   "the sample is not declared.")
    return()
endif()

find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
    message(STATUS "samples/14-third-person: no Python 3 interpreter; the sample is not built")
    return()
endif()

set(CY_THIRD_PERSON_DRIVER "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CY_THIRD_PERSON_DRIVER}" --probe
                RESULT_VARIABLE third_person_swift_result
                OUTPUT_VARIABLE third_person_swift_output
                ERROR_QUIET
                OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT third_person_swift_result EQUAL 0)
    message(STATUS "samples/14-third-person: no Swift toolchain, so the sample is not built. Its "
                   "game IS a Swift module. `just env-doctor` diagnoses this.")
    return()
endif()
message(STATUS "samples/14-third-person: ${third_person_swift_output}")

# THE LEVEL: the hillside cooked by the RTS map's cook, a pure function of its source and the
# content images it names.
set(CY_THIRD_PERSON_SOURCE "${CMAKE_SOURCE_DIR}/content/third-person/hillside.cymap")
set(CY_THIRD_PERSON_PACKAGE "${CMAKE_CURRENT_BINARY_DIR}/hillside.cypak")
file(GLOB CY_THIRD_PERSON_TEXTURES CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/content/terrain/textures/*.png")
add_custom_command(
    OUTPUT "${CY_THIRD_PERSON_PACKAGE}"
    COMMAND cy_rts_map_cook --source "${CY_THIRD_PERSON_SOURCE}"
            --content-root "${CMAKE_SOURCE_DIR}" --out "${CY_THIRD_PERSON_PACKAGE}"
    DEPENDS cy_rts_map_cook "${CY_THIRD_PERSON_SOURCE}"
            "${CMAKE_SOURCE_DIR}/content/beauty/textures/copper_albedo.png"
            ${CY_THIRD_PERSON_TEXTURES}
    COMMENT "Cooking the third-person level (content/third-person/hillside.cymap)"
    VERBATIM)
add_custom_target(cy_third_person_package ALL DEPENDS "${CY_THIRD_PERSON_PACKAGE}")

# THE PLANTS: content/vegetation's trees, bushes and ferns with every texture's mips built.
set(CY_THIRD_PERSON_PLANT_SPECIES fir broadleaf shrub fern)
set(CY_THIRD_PERSON_PLANT_SOURCE "${CMAKE_SOURCE_DIR}/content/vegetation")
set(CY_THIRD_PERSON_PLANTS "${CMAKE_CURRENT_BINARY_DIR}/hillside.cyplants")
file(GLOB CY_THIRD_PERSON_PLANT_FILES CONFIGURE_DEPENDS
     "${CY_THIRD_PERSON_PLANT_SOURCE}/*.plant" "${CY_THIRD_PERSON_PLANT_SOURCE}/*.png")
cy_add_module(
    NAME cy_sample_plants
    LAYER tools
    SOURCES plants/plant_set.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/plants"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::rendering-foliage-surface)
cy_add_module(
    NAME cy_plant_cook
    LAYER tools
    TYPE EXECUTABLE
    SOURCES plants/cook_plants.cpp
    PRIVATE_DEPENDENCIES cy_sample_plants cy::import)
add_custom_command(
    OUTPUT "${CY_THIRD_PERSON_PLANTS}"
    COMMAND cy_plant_cook --source "${CY_THIRD_PERSON_PLANT_SOURCE}"
            --out "${CY_THIRD_PERSON_PLANTS}" ${CY_THIRD_PERSON_PLANT_SPECIES}
    DEPENDS cy_plant_cook ${CY_THIRD_PERSON_PLANT_FILES}
    COMMENT "Cooking the third-person plants (content/vegetation)"
    VERBATIM)
add_custom_target(cy_third_person_plants ALL DEPENDS "${CY_THIRD_PERSON_PLANTS}")

# THE HERO: content/third-person/hero's character and motions, imported, retargeted and packed by the
# engine's own importer and animation cook. The runtime links neither.
set(CY_THIRD_PERSON_HERO_SOURCE "${CMAKE_SOURCE_DIR}/content/third-person/hero")
set(CY_THIRD_PERSON_HERO "${CMAKE_CURRENT_BINARY_DIR}/hero.cypak")
cy_add_module(
    NAME cy_sample_hero
    LAYER tools
    SOURCES hero/hero_set.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/hero"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-math cy::core-values cy_sample_rts_map)
cy_add_module(
    NAME cy_sample_hero_motion
    LAYER tools
    SOURCES hero/hero_motion.cpp
    PUBLIC_DEPENDENCIES cy::animation cy::graph cy_sample_hero)
cy_add_module(
    NAME cy_hero_cook
    LAYER tools
    TYPE EXECUTABLE
    SOURCES hero/cook_hero.cpp
    PRIVATE_DEPENDENCIES cy_sample_hero_motion cy::animation-assets cy::core-assets cy::import)
add_custom_command(
    OUTPUT "${CY_THIRD_PERSON_HERO}"
    COMMAND cy_hero_cook --source "${CY_THIRD_PERSON_HERO_SOURCE}" --out "${CY_THIRD_PERSON_HERO}"
    DEPENDS cy_hero_cook
            "${CY_THIRD_PERSON_HERO_SOURCE}/soldier.glb"
            "${CY_THIRD_PERSON_HERO_SOURCE}/motions.glb"
            "${CY_THIRD_PERSON_HERO_SOURCE}/soldier_albedo.png"
            "${CY_THIRD_PERSON_HERO_SOURCE}/soldier_normal.png"
            "${CY_THIRD_PERSON_HERO_SOURCE}/soldier_orm.png"
            "${CY_THIRD_PERSON_HERO_SOURCE}/soldier_emission.png"
    COMMENT "Cooking the third-person hero (content/third-person/hero)"
    VERBATIM)
add_custom_target(cy_third_person_hero ALL DEPENDS "${CY_THIRD_PERSON_HERO}")

# ISSUE #87: the hillside's wind, streamed. content/audio/ambience/hillside_wind.ogg is cooked by
# cy_audio_cook into a bare cooked track the host streams from disk — its Vorbis bitstream kept, its
# loop comments carried, and a playback gain to -20 LUFS written beside them. Only with the
# miniaudio backend's decoders (CY_AUDIO); without them the game plays its in-memory wind loop.
set(cy_third_person_ambience_definitions "")
set(cy_third_person_ambience_dependencies "")
if(TARGET cy_audio_cook AND TARGET cy::backends-audio-miniaudio)
    set(CY_THIRD_PERSON_AMBIENCE_SOURCE "${CMAKE_SOURCE_DIR}/content/audio/ambience/hillside_wind.ogg")
    set(CY_THIRD_PERSON_AMBIENCE "${CMAKE_CURRENT_BINARY_DIR}/hillside_wind.cyaudio")
    add_custom_command(
        OUTPUT "${CY_THIRD_PERSON_AMBIENCE}"
        COMMAND cy_audio_cook --source "${CY_THIRD_PERSON_AMBIENCE_SOURCE}"
                --out "${CY_THIRD_PERSON_AMBIENCE}" --option mode=streamed
                --option normalise=loudness --option target-lufs=-20
        DEPENDS cy_audio_cook "${CY_THIRD_PERSON_AMBIENCE_SOURCE}"
        COMMENT "Cooking the third-person ambience (content/audio/ambience/hillside_wind.ogg)"
        VERBATIM)
    add_custom_target(cy_third_person_ambience ALL DEPENDS "${CY_THIRD_PERSON_AMBIENCE}")
    set(cy_third_person_ambience_definitions
        "CY_THIRD_PERSON_AMBIENCE=\"${CY_THIRD_PERSON_AMBIENCE}\"" CY_THIRD_PERSON_STREAM_CODECS=1)
    set(cy_third_person_ambience_dependencies cy::backends-audio-miniaudio)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Profile" OR CMAKE_BUILD_TYPE STREQUAL "Shipping")
    set(CY_THIRD_PERSON_SWIFT_CONFIGURATION release)
else()
    set(CY_THIRD_PERSON_SWIFT_CONFIGURATION debug)
endif()

set(CY_THIRD_PERSON_MODULE_DIR "${CMAKE_CURRENT_BINARY_DIR}/module")
set(CY_THIRD_PERSON_MODULE_WORK "${CMAKE_CURRENT_BINARY_DIR}/module-build")
set(CY_THIRD_PERSON_MODULE_LIBRARY "${CY_THIRD_PERSON_MODULE_DIR}/libCyGame_g0.so")
set(CY_THIRD_PERSON_MODULE_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/module.toml")

# A glob over the DEPENDS of a custom command, not over a target's sources: SwiftPM decides what it
# compiles. samples/04-character/CMakeLists.txt argues the exception at length.
file(GLOB CY_THIRD_PERSON_GAME_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game/*.swift")
file(GLOB_RECURSE CY_THIRD_PERSON_KIT_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/bindings/swift/Sources/*")

add_custom_command(
    OUTPUT "${CY_THIRD_PERSON_MODULE_LIBRARY}"
    COMMAND "${Python3_EXECUTABLE}" "${CY_THIRD_PERSON_DRIVER}"
            --work "${CY_THIRD_PERSON_MODULE_WORK}" --out "${CY_THIRD_PERSON_MODULE_DIR}"
            --configuration "${CY_THIRD_PERSON_SWIFT_CONFIGURATION}"
            ${CY_SWIFT_MODULE_SHIPPING_ARGUMENTS}
            --generation "0=${CMAKE_CURRENT_SOURCE_DIR}/game"
    DEPENDS "${CY_THIRD_PERSON_DRIVER}" "${CMAKE_SOURCE_DIR}/bindings/swift/Package.swift"
            ${CY_THIRD_PERSON_GAME_SOURCES} ${CY_THIRD_PERSON_KIT_SOURCES}
    COMMENT "Building the 14-third-person game module (Swift)"
    VERBATIM)
add_custom_target(cy_sample_third-person_game ALL DEPENDS "${CY_THIRD_PERSON_MODULE_LIBRARY}")

# The host. `just run-sample third-person` finds it as samples/*/cy_sample_third-person.
cy_add_module(
    NAME cy_sample_third-person
    LAYER tools
    TYPE EXECUTABLE
    SOURCES
        host/main.cpp
        host/tps_host.cpp
        host/level.cpp
        host/script.cpp
        host/hero_rig.cpp
        host/sounds.cpp
        host/illumination.cpp
    PRIVATE_DEFINITIONS
        "CY_THIRD_PERSON_MODULE_LIBRARY=\"${CY_THIRD_PERSON_MODULE_LIBRARY}\""
        "CY_THIRD_PERSON_MODULE_MANIFEST=\"${CY_THIRD_PERSON_MODULE_MANIFEST}\""
        "CY_THIRD_PERSON_PACKAGE=\"${CY_THIRD_PERSON_PACKAGE}\""
        "CY_THIRD_PERSON_PLANTS=\"${CY_THIRD_PERSON_PLANTS}\""
        "CY_THIRD_PERSON_HERO=\"${CY_THIRD_PERSON_HERO}\""
    PRIVATE_DEPENDENCIES
        cy::abi
        cy::animation
        cy::animation-assets
        cy::animation-ground
        cy::animation-system
        cy::core-assets
        cy::core-jobs
        cy::game-backend
        cy::game-backend-animation
        cy::graph
        cy::physics-jolt
        cy::rendering-gi
        cy::scene
        cy::servers-audio
        cy::servers-camera
        cy::servers-input
        cy::servers-physics
        cy::audio-streaming
        cy_sample_hero
        cy_sample_rts_map
        # The launch: a packaged game's installation verified before it starts (tools/ship/).
        cy::ship
        ${cy_third_person_ambience_dependencies})
add_dependencies(cy_sample_third-person cy_sample_third-person_game cy_third_person_package
                 cy_third_person_plants cy_third_person_hero)
# The played game's pad bindings (samples/play/play_bindings.h), header-only.
target_include_directories(cy_sample_third-person PRIVATE "${CMAKE_SOURCE_DIR}/samples/play")
if(cy_third_person_ambience_definitions)
    target_compile_definitions(cy_sample_third-person PRIVATE ${cy_third_person_ambience_definitions})
    add_dependencies(cy_sample_third-person cy_third_person_ambience)
endif()

# `--render <dir>`: the run drawn by the engine's frame (host/render.h). Only with the Vulkan
# renderer; without it the host is the headless one and refuses `--render` by name.
if(CY_RENDERER_VULKAN)
    target_sources(cy_sample_third-person PRIVATE
                   host/clouds.cpp
                   host/grass.cpp
                   host/render.cpp
                   host/thread_time.cpp
                   "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp")
    target_link_libraries(cy_sample_third-person PRIVATE
                          cy_sample_plants cy::rendering-foliage-surface
                          cy::foliage cy::foliage-grass
                          cy::rendering-gi-gpu cy::rendering-layered-ground
                          cy::rendering-pipeline cy::rendering-skinning
                          cy::rendering-occlusion cy::rendering-lighting cy::rendering-material
                          cy::rendering-sky-gpu cy::rendering-upscale cy::rhi cy::rhi-null cy::rhi-vulkan)
    target_include_directories(cy_sample_third-person PRIVATE "${CMAKE_SOURCE_DIR}/tests/render"
                               "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(cy_sample_third-person PRIVATE CY_THIRD_PERSON_RENDER=1)
endif()

# The tests run the host as a separate process, so each run loads the module into a fresh image.
# Declared here rather than in tests/ for 04-character's reason: tests/ is added before samples/,
# and this target does not exist on a machine with no Swift toolchain.
# `--play`: the hillside in a window, played with a mouse, a keyboard or a pad, through the desktop
# play host (samples/play) — drawn when the build has the Vulkan renderer, driven with no picture
# (`--no-draw`) when it has not.
if(TARGET cy::sample-play)
    target_link_libraries(cy_sample_third-person PRIVATE cy::sample-play)
    target_compile_definitions(cy_sample_third-person PRIVATE CY_THIRD_PERSON_PLAY=1)
endif()

if(CY_BUILD_TESTS)
    get_directory_property(third_person_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(third_person_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${third_person_budget}")
    set(CY_TEST_TIMEOUT_integration "${third_person_timeout}")
    cy_add_test(
        NAME third_person_sample
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_sample.cpp"
        DEFINITIONS CY_SAMPLE_THIRD_PERSON="$<TARGET_FILE:cy_sample_third-person>")
    target_include_directories(cy_test_integration_third_person_sample
                               PRIVATE "${CMAKE_SOURCE_DIR}/tests/smoke")
    add_dependencies(cy_test_integration_third_person_sample cy_sample_third-person)

    # integration.third_person_plants: the cooked plants, read back.
    cy_add_test(
        NAME third_person_plants
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_plants.cpp"
        DEPENDENCIES cy_sample_plants cy::rendering-foliage-surface cy::foliage
        DEFINITIONS CY_THIRD_PERSON_PLANTS="${CY_THIRD_PERSON_PLANTS}")
    target_include_directories(cy_test_integration_third_person_plants
                               PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/host")
    add_dependencies(cy_test_integration_third_person_plants cy_third_person_plants)

    # integration.third_person_hero: the cooked hero, loaded the way the host loads it — the mesh and
    # its bounds, footfalls, and each pose the game asks for, its planted feet held to the ground.
    cy_add_test(
        NAME third_person_hero
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_hero.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/host/hero_rig.cpp"
        DEPENDENCIES cy::animation cy::animation-assets cy::core-assets cy::core-jobs
                     cy_sample_hero_motion
        DEFINITIONS CY_THIRD_PERSON_HERO="${CY_THIRD_PERSON_HERO}")
    target_include_directories(cy_test_integration_third_person_hero
                               PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/host")
    add_dependencies(cy_test_integration_third_person_hero cy_third_person_hero)

    # integration.third_person_light: the courtyard's pieces as the GI's distance field holds them.
    cy_add_test(
        NAME third_person_light
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_light.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/host/illumination.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/host/level.cpp"
        DEPENDENCIES cy::core-jobs cy::core-memory cy::rendering-gi cy::servers-input)
    target_include_directories(cy_test_integration_third_person_light
                               PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/host"
                                       "${CMAKE_SOURCE_DIR}/samples/play")

    # integration.third_person_level: the level's package, its stone's images and its paved layer.
    cy_add_test(
        NAME third_person_level
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_level.cpp"
        DEPENDENCIES cy_sample_rts_map
        DEFINITIONS CY_THIRD_PERSON_PACKAGE="${CY_THIRD_PERSON_PACKAGE}")
    add_dependencies(cy_test_integration_third_person_level cy_third_person_package)

    # integration.third_person_play: the game PLAYED under the desktop play host, headless — SDL's
    # dummy video driver, no device — its hands scripts pushed through the platform (play/).
    if(TARGET cy::sample-play)
        cy_add_test(
            NAME third_person_play
            KIND integration
            SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_play.cpp"
            DEFINITIONS
                CY_SAMPLE_THIRD_PERSON="$<TARGET_FILE:cy_sample_third-person>"
                CY_THIRD_PERSON_PLAY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/play")
        target_include_directories(cy_test_integration_third_person_play
                                   PRIVATE "${CMAKE_SOURCE_DIR}/tests/smoke"
                                           "${CMAKE_SOURCE_DIR}/samples/play/tests")
        add_dependencies(cy_test_integration_third_person_play cy_sample_third-person)
    endif()

    # smoke.third_person_render: the run drawn — gameplay held to the headless run's, a golden
    # still, and the frame's cost at 1080p. A smoke suite, because it draws 1200 frames twice;
    # RUN_SERIAL, because the last run is timed and nothing should share the device with it.
    if(CY_RENDERER_VULKAN)
        get_directory_property(third_person_smoke_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_smoke)
        get_directory_property(third_person_smoke_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_smoke)
        set(CY_TEST_BUDGET_smoke "${third_person_smoke_budget}")
        set(CY_TEST_TIMEOUT_smoke "${third_person_smoke_timeout}")
        cy_add_test(
            NAME third_person_render
            KIND smoke
            SOURCES
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_render.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES cy::core-base cy::core-memory
            DEFINITIONS
                CY_SAMPLE_THIRD_PERSON="$<TARGET_FILE:cy_sample_third-person>"
                CY_THIRD_PERSON_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests"
                CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
        target_include_directories(cy_test_smoke_third_person_render
                                   PRIVATE "${CMAKE_SOURCE_DIR}/tests/smoke"
                                           "${CMAKE_SOURCE_DIR}/tests/render")
        add_dependencies(cy_test_smoke_third_person_render cy_sample_third-person)
        set_tests_properties(smoke.third_person_render PROPERTIES
                             SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine"
                             RUN_SERIAL TRUE)

        # smoke.third_person_play: PLAYED and drawn — a window, the device, the running script —
        # every frame presented without a validation error, the game the headless play run's, and
        # every frame's work at 1080p — its 99th percentile and its worst, and the device's time
        # for it from the run's frame log — under 16.7 ms. Skipped where there is no display or no
        # device.
        if(TARGET cy::sample-play)
            cy_add_test(
                NAME third_person_play
                KIND smoke
                SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_third_person_play_render.cpp"
                DEFINITIONS
                    CY_SAMPLE_THIRD_PERSON="$<TARGET_FILE:cy_sample_third-person>"
                    CY_THIRD_PERSON_PLAY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/play"
                    CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
            target_include_directories(cy_test_smoke_third_person_play
                                       PRIVATE "${CMAKE_SOURCE_DIR}/tests/smoke"
                                               "${CMAKE_SOURCE_DIR}/samples/play/tests")
            add_dependencies(cy_test_smoke_third_person_play cy_sample_third-person)
            set_tests_properties(smoke.third_person_play PROPERTIES
                                 SKIP_REGULAR_EXPRESSION "--play: skipped:"
                                 RUN_SERIAL TRUE)
        endif()
    endif()
endif()
