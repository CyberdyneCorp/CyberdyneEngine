cy_add_module(
    NAME cy_editor_backend
    LAYER abi
    ALIAS cy::editor-backend
    TYPE STATIC
    SOURCES
        src/animation_service.cpp
        src/audio_authoring.cpp
        src/audio_service.cpp
        src/behaviour_service.cpp
        src/composite_service.cpp
        src/foliage_service.cpp
        src/illumination_preview.cpp
        src/illumination_service.cpp
        src/material_service.cpp
        src/navigation_service.cpp
        src/script_service.cpp
        src/terrain_service.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    # cy::navigation is layer 4 (scene) under this layer-6 service: the navigation service runs
    # the bake and the queries, and its header names the navigation types it exchanges.
    PUBLIC_DEPENDENCIES
        cy::abi
        cy::core-assets
        cy::foliage
        cy::graph-material
        cy::navigation
        cy::servers-audio
        cy::game-backend
        cy::game-backend-sound
        cy::scene-serialization
        cy::terrain
        # The editor's global illumination (#35): the authored world lit by CyberGI, and the
        # triangle tracer its debug views and its picked point are traced through.
        cy::rendering-gi
        cy::rendering-gi-world
        cy::rendering-lightmap-bake
    # The editor bakes a project's navigation, so it holds the voxeliser a game does not.
    PRIVATE_DEPENDENCIES cy::navigation-recast)

if(CY_VFX)
    target_link_libraries(cy_editor_backend PRIVATE cy::vfx)
    target_compile_definitions(cy_editor_backend PRIVATE CY_EDITOR_HAS_VFX=1)
endif()

# THE ANIMATION PANEL'S PREVIEW CHARACTER (#29). `animation.catalogue.get` and `animation.compile`
# need only cy::graph's pose compiler, which every build has; the character that previews a program
# evaluates it with the animation runtime, which `-D CY_ANIMATION=OFF` removes. PUBLIC, because a
# host that draws the preview names `AnimationPreview` and its skeleton.
if(CY_ANIMATION)
    target_sources(cy_editor_backend PRIVATE src/animation_character.cpp
                                             src/animation_preview.cpp src/animation_rig.cpp)
    target_link_libraries(cy_editor_backend PUBLIC cy::animation cy::animation-assets)
    target_compile_definitions(cy_editor_backend PUBLIC CY_EDITOR_HAS_ANIMATION=1)
endif()

# THE UI LAYOUT EDITOR'S CANVAS (#29, "UI layout"). `ui.*` makes a `.cyui` document into the
# toolkit's widgets and draws it with the interface renderer's host path, so it needs CyberUI; with
# `-D CY_UI=OFF` the service is not built and the editor's UI layout editor refuses, naming
# `ui-system`. The interface font comes with the complete text backend; without it the preview
# draws in the built-in font, as a game does.
if(CY_UI)
    target_sources(cy_editor_backend PRIVATE src/ui_layout_service.cpp)
    target_link_libraries(cy_editor_backend PUBLIC cy::ui-toolkit cy::ui-text
                                            PRIVATE cy::ui-render)
    target_compile_definitions(cy_editor_backend PUBLIC CY_EDITOR_HAS_UI_LAYOUT=1)
    if(CY_TEXT)
        target_link_libraries(cy_editor_backend PRIVATE cy::text-complete)
        # PUBLIC: a host or a suite that compares with the preview starts the same font.
        target_compile_definitions(cy_editor_backend PUBLIC CY_EDITOR_HAS_UI_FONT=1)
    endif()
endif()

if(CY_BUILD_TESTS)
    set_property(GLOBAL PROPERTY CY_EDITOR_BACKEND_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    function(cy_editor_backend_declare_tests)
        set(editor_backend_test_dependencies cy::editor-backend)
        if(CY_VFX)
            list(APPEND editor_backend_test_dependencies cy::vfx)
        endif()
        get_property(tests_dir GLOBAL PROPERTY CY_EDITOR_BACKEND_TESTS_DIR)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_unit)
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_unit)
        get_directory_property(integration_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_integration)
        get_directory_property(integration_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_integration)
        set(CY_TEST_BUDGET_unit "${budget}")
        set(CY_TEST_TIMEOUT_unit "${timeout}")
        set(CY_TEST_BUDGET_integration "${integration_budget}")
        set(CY_TEST_TIMEOUT_integration "${integration_timeout}")
        cy_add_test(
            NAME editor_backend
            KIND unit
            SOURCES "${tests_dir}/test_material_service.cpp"
            DEPENDENCIES ${editor_backend_test_dependencies})
        if(CY_VFX)
            target_compile_definitions(cy_test_unit_editor_backend PRIVATE
                CY_EDITOR_HAS_VFX=1 CY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
        endif()
        # THE AUDIO TOOLS, ENGINE SIDE (#29). `integration` because every case mixes real blocks
        # through the null backend and one reads a WAV file.
        cy_add_test(
            NAME editor_backend_audio
            KIND integration
            SOURCES "${tests_dir}/test_audio_service.cpp"
            DEPENDENCIES cy::editor-backend cy::scene-serialization cy::scene
            DEFINITIONS
                "CY_AUDIO_WIRE_DIR=\"${tests_dir}/data\""
                "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")
        # THE GAMEPLAY GRAPH EDITOR, ENGINE SIDE (#29, visual scripting). `integration` because
        # it reads the committed wire and runs a graph on a scene for four hundred ticks.
        cy_add_test(
            NAME editor_backend_script
            KIND integration
            SOURCES "${tests_dir}/test_script_service.cpp"
            DEPENDENCIES cy::editor-backend cy::game-backend cy::graph cy::scene
            DEFINITIONS "CY_SCRIPT_WIRE_DIR=\"${tests_dir}/data\"")
        # THE ANIMATION PANEL, ENGINE SIDE (#29, animation). `integration` because it reads the
        # committed wire and evaluates the preview character's program against the runtime.
        cy_add_test(
            NAME editor_backend_animation
            KIND integration
            SOURCES "${tests_dir}/test_animation_service.cpp"
            DEPENDENCIES cy::editor-backend cy::graph
            DEFINITIONS "CY_ANIMATION_WIRE_DIR=\"${tests_dir}/data\"")
        # A project's own character arrives through the real FBX importer, as it does in a
        # project: `animation_character_fixture.h` builds the document and imports it. The cases
        # are compiled wherever the importer is (`CY_BUILD_TOOLS`).
        if(TARGET cy::import)
            target_link_libraries(cy_test_integration_editor_backend_animation PRIVATE
                                  cy::import cy::core-assets)
            target_compile_definitions(cy_test_integration_editor_backend_animation PRIVATE
                                       CY_EDITOR_TEST_HAS_IMPORT=1)
        endif()
        cy_add_test(
            NAME editor_backend_terrain
            KIND integration
            SOURCES "${tests_dir}/test_terrain_service.cpp"
            DEPENDENCIES cy::editor-backend cy::terrain)
        target_compile_definitions(cy_test_integration_editor_backend_terrain PRIVATE
            CY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
        # An imported heightmap is held to the real importer's output wherever that is built.
        if(TARGET cy::import)
            target_link_libraries(cy_test_integration_editor_backend_terrain PRIVATE cy::import)
            target_compile_definitions(cy_test_integration_editor_backend_terrain PRIVATE
                                       CY_EDITOR_TEST_HAS_IMPORT=1)
        endif()
        cy_add_test(
            NAME editor_backend_foliage
            KIND integration
            SOURCES "${tests_dir}/test_foliage_service.cpp"
            DEPENDENCIES cy::editor-backend cy::foliage cy::terrain
            DEFINITIONS "CY_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
        cy_add_test(
            NAME editor_backend_compile
            KIND integration
            SOURCES "${tests_dir}/test_material_compile_service.cpp"
            DEPENDENCIES cy::editor-backend)
        target_compile_definitions(cy_test_integration_editor_backend_compile PRIVATE
            CY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
        if(CY_VFX)
            target_sources(cy_test_integration_editor_backend_compile PRIVATE
                "${tests_dir}/test_vfx_preview_service.cpp")
            target_link_libraries(cy_test_integration_editor_backend_compile PRIVATE cy::vfx)
            # The three kinds of world the editor keeps apart (`editor-documents-and-transactions`,
            # "Authoring, preview, and runtime worlds are distinct"), alive at once: the authored
            # world edited by the editor's transaction bytes, the VFX preview a C ABI service
            # session owns, and the play session compiled from the authored world. INTEGRATION
            # because it simulates physics and particles.
            cy_add_test(
                NAME editor_worlds
                KIND integration
                SOURCES "${tests_dir}/test_editor_worlds.cpp"
                DEPENDENCIES cy::editor-backend cy::vfx cy::gameplay-play cy::physics-reference
                DEFINITIONS "CY_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
        endif()
        # Issue #28: the navigation service over a fixture seam, and the composite that routes
        # material.* and navigation.* through one binding. INTEGRATION because the bakes voxelise.
        cy_add_test(
            NAME editor_backend_navigation
            KIND integration
            SOURCES "${tests_dir}/test_navigation_service.cpp"
                    "${tests_dir}/test_composite_service.cpp"
            DEPENDENCIES cy::editor-backend cy::navigation)
        target_include_directories(cy_test_integration_editor_backend_navigation PRIVATE
            "${CMAKE_SOURCE_DIR}/src/navigation/tests")
        # Issue #35: the editor's global illumination — the authored world lit by CyberGI, its
        # debug views and its report — and `illumination.report`. INTEGRATION because a world is
        # carded, its distance grids built and its GI converged.
        cy_add_test(
            NAME editor_backend_illumination
            KIND integration
            SOURCES "${tests_dir}/test_illumination_preview.cpp"
            DEPENDENCIES cy::editor-backend
            DEFINITIONS "CY_ILLUMINATION_WIRE_DIR=\"${tests_dir}/data\"")
        # THE UI LAYOUT EDITOR, ENGINE SIDE (#29). `integration` because every case makes a
        # document into widgets and draws it on the host with the interface renderer's shader.
        if(CY_UI)
            cy_add_test(
                NAME editor_backend_ui_layout
                KIND integration
                SOURCES "${tests_dir}/test_ui_layout_service.cpp"
                DEPENDENCIES cy::editor-backend cy::ui-toolkit
                DEFINITIONS "CY_UI_LAYOUT_WIRE_DIR=\"${tests_dir}/data\""
                            "CY_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
            if(CY_TEXT)
                target_link_libraries(cy_test_integration_editor_backend_ui_layout
                                      PRIVATE cy::text-complete)
            endif()
        endif()
        # What the editor's GI costs on the host, measured over the same world: a rebuild and two
        # views at 320x180 take more than an integration case's second on a slow runner.
        # The smoke taxonomy is tests/CMakeLists.txt's, which this deferred call does not see.
        get_directory_property(smoke_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_smoke)
        get_directory_property(smoke_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_smoke)
        set(CY_TEST_BUDGET_smoke "${smoke_budget}")
        set(CY_TEST_TIMEOUT_smoke "${smoke_timeout}")
        cy_add_test(
            NAME editor_gi_cost
            KIND smoke
            SOURCES "${tests_dir}/test_illumination_cost.cpp"
            DEPENDENCIES cy::editor-backend)
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_editor_backend_declare_tests)
endif()
