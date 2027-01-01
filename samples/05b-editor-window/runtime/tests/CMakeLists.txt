# samples/05b-editor-window/runtime/tests/ — the runtime's decisions, without a device.
#
# The association, the transaction decoding and the overlay's rasteriser are the parts of this
# runtime that can be wrong quietly: an identity that moves between objects, a transaction half
# applied, a handle drawn in the wrong colour or in the wrong place. None of them needs Vulkan, so
# none of them waits for `smoke.editor_window` — which needs a display and is not in the permanent
# gate set.
set_property(GLOBAL PROPERTY CY_EDITOR_WINDOW_RUNTIME_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_editor_window_runtime_declare_tests)
    get_target_property(cooked_plants cy_cooked_plants CY_COOKED_PLANTS_FILE)
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    get_property(tests_dir GLOBAL PROPERTY CY_EDITOR_WINDOW_RUNTIME_TESTS_DIR)
    foreach(kind IN ITEMS unit integration smoke)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "samples/05b-editor-window/runtime/tests: the '${kind}' entry of the test taxonomy "
                "could not be read from tests/CMakeLists.txt.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME editor_window_runtime
        KIND unit
        SOURCES
            "${tests_dir}/test_runtime.cpp"
            "${tests_dir}/test_frame_history.cpp"
            "${tests_dir}/../actor_marks.cpp"
            "${tests_dir}/../overlay.cpp"
            "${tests_dir}/../pick_wire.cpp"
            "${tests_dir}/../service_queue.cpp"
        DEPENDENCIES cy::servers-camera cy::servers-render cy::abi)

    # What a world says of its fog. The pictures are smoke.editor_volumetric_fog's.
    cy_add_test(
        NAME editor_fog_settings
        KIND unit
        SOURCES
            "${tests_dir}/test_authored_fog.cpp"
            "${tests_dir}/../authored_fog.cpp"
            "${tests_dir}/../authored_wind.cpp"
        DEPENDENCIES cy::rendering-assembly cy::rendering-fog cy::rendering-gi cy::scene
                     cy::scene-serialization
        DEFINITIONS "CY_FOG_WORLD=\"${tests_dir}/data/fog_objects.cyworld\"")
    target_include_directories(cy_test_unit_editor_fog_settings PRIVATE "${tests_dir}/..")

    # What a world says of its exposure. The pictures are smoke.editor_exposure's.
    cy_add_test(
        NAME editor_exposure_settings
        KIND unit
        SOURCES
            "${tests_dir}/test_authored_exposure.cpp"
            "${tests_dir}/../authored_exposure.cpp"
        DEPENDENCIES cy::rendering-grading cy::rendering-post cy::sample-authored-effects
                     cy::scene cy::scene-serialization
        DEFINITIONS "CY_EXPOSURE_WORLD=\"${tests_dir}/data/exposure_object.cyworld\"")
    target_include_directories(cy_test_unit_editor_exposure_settings PRIVATE "${tests_dir}/..")

    # What a world says of its bloom. The pictures are smoke.editor_bloom's.
    cy_add_test(
        NAME editor_bloom_settings
        KIND unit
        SOURCES
            "${tests_dir}/test_authored_bloom.cpp"
            "${tests_dir}/../authored_bloom.cpp"
        DEPENDENCIES cy::rendering-pipeline cy::rendering-post cy::scene cy::scene-serialization
        DEFINITIONS "CY_BLOOM_WORLD=\"${tests_dir}/data/bloom_object.cyworld\"")
    target_include_directories(cy_test_unit_editor_bloom_settings PRIVATE "${tests_dir}/..")

    # What a world says of its other effects (samples/effects). The pictures are smoke.editor_effects'.
    cy_add_test(
        NAME editor_effect_settings
        KIND unit
        SOURCES "${tests_dir}/test_authored_effects.cpp"
        DEPENDENCIES cy_sample_authored_effects cy::scene cy::scene-serialization
        DEFINITIONS "CY_EFFECTS_WORLD=\"${tests_dir}/data/world_effects.cyworld\"")

    # What a world says of its wind, and the wind from frame to frame. The pictures are
    # smoke.editor_foliage's and smoke.editor_ocean's.
    cy_add_test(
        NAME editor_wind_settings
        KIND unit
        SOURCES
            "${tests_dir}/test_authored_wind.cpp"
            "${tests_dir}/../authored_wind.cpp"
            "${tests_dir}/../sea_change.cpp"
        DEPENDENCIES cy::sample-water-surface cy::scene cy::scene-serialization cy::water
                     cy::weather
        DEFINITIONS "CY_WIND_WORLD=\"${tests_dir}/data/wind_object.cyworld\"")
    target_include_directories(cy_test_unit_editor_wind_settings PRIVATE "${tests_dir}/..")

    # WHAT A WORLD SAYS ABOUT ITS LAKES AND RIVERS, and the water each is drawn with. The drawing itself is
    # smoke.editor_ocean's.
    cy_add_test(
        NAME editor_water_settings
        KIND unit
        SOURCES
            "${tests_dir}/test_authored_lakes.cpp"
            "${tests_dir}/test_authored_rivers.cpp"
            "${tests_dir}/test_under_water.cpp"
            "${tests_dir}/../authored_lakes.cpp"
            "${tests_dir}/../authored_rivers.cpp"
            "${tests_dir}/../authored_wind.cpp"
            "${tests_dir}/../sea_change.cpp"
            "${tests_dir}/../under_water.cpp"
            "${tests_dir}/../water_body.cpp"
        DEPENDENCIES cy::sample-water-surface cy::rendering-fog cy::scene cy::scene-serialization
                     cy::water
        DEFINITIONS "CY_LAKE_WORLD=\"${tests_dir}/data/lake_object.cyworld\""
                    "CY_RIVER_WORLD=\"${tests_dir}/data/river_object.cyworld\"")
    target_include_directories(cy_test_unit_editor_water_settings PRIVATE "${tests_dir}/..")

    # The physics debug layers and the joint gizmo, rasterised into a frame from the reference
    # solver's own debug output and an authored world. No device, like the gizmo's case above.
    # INTEGRATION, NOT UNIT: each case builds a reference physics server and rasterises 320x180
    # frames, which costs 2 to 6 ms of CPU at -O0 against the unit tier's 4 ms Debug budget. It
    # failed `four-profiles`' Debug row and about one run in ten alone; tests/harness's rule for a
    # case within a factor of two of its budget is to move it up a tier, as M7 did for the overlay
    # clipping case.
    cy_add_test(
        NAME editor_window_physics_overlay
        KIND integration
        SOURCES
            "${tests_dir}/test_physics_overlay.cpp"
            "${tests_dir}/../overlay.cpp"
            "${tests_dir}/../physics_overlay.cpp"
        DEPENDENCIES cy::servers-render cy::physics-reference cy::gameplay-play
                     cy::scene-serialization)

    cy_add_test(
        NAME editor_wind_field_preview
        KIND integration
        SOURCES
            "${tests_dir}/test_wind_field_preview.cpp"
            "${tests_dir}/../wind_field_preview.cpp"
        DEPENDENCIES cy::weather cy::environment)

    if(CY_VFX)
        cy_add_test(
            NAME editor_scene_vfx
            KIND integration
            SOURCES
                "${tests_dir}/test_scene_vfx_runtime.cpp"
                "${tests_dir}/../scene_effect_compile.cpp"
                "${tests_dir}/../scene_effect_stored.cpp"
                "${tests_dir}/../scene_vfx_runtime.cpp"
            DEPENDENCIES cy::vfx cy::scene cy::scene-serialization
            DEFINITIONS
                CY_EDITOR_WINDOW_HAS_VFX=1
                "CY_SAMPLE_PROJECT=\"${CMAKE_SOURCE_DIR}/samples/05b-editor-window/project\"")
        target_include_directories(cy_test_integration_editor_scene_vfx PRIVATE "${tests_dir}/..")
    endif()

    # The cloud preview uses checked-in Metal and SPIR-V and does not require a shader compiler.
    if((APPLE AND CY_RENDERER_METAL) OR (LINUX AND CY_RENDERER_VULKAN))
        if(APPLE)
            set(cloud_test_backend cy::rhi-metal)
        else()
            set(cloud_test_backend cy::rhi-vulkan)
        endif()
        cy_add_test(
            NAME editor_volumetric_clouds
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_clouds.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play cy::weather
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_volumetric_clouds PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_volumetric_clouds PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")

        # The world's fog objects, in the frame the viewport, Play and a packaged game draw. The march is
        # checked in too.
        cy_add_test(
            NAME editor_volumetric_fog
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_fog.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play cy::weather
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_volumetric_fog PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_volumetric_fog PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")

        # The light that a world's surfaces throw back, in its fog.
        cy_add_test(
            NAME editor_fog_bounce
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_fog_bounce.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play cy::weather
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_GI_TEST_DATA=\"${tests_dir}/data\""
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_fog_bounce PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_fog_bounce PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")

        # Every effect of samples/effects in that frame, a file of cases for each.
        cy_add_test(
            NAME editor_effects
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_shade.cpp"
                "${tests_dir}/test_editor_decals.cpp"
                "${tests_dir}/test_editor_grade.cpp"
                "${tests_dir}/test_editor_upscale.cpp"
                "${tests_dir}/test_editor_lens.cpp"
                "${tests_dir}/test_editor_motion.cpp"
                "${tests_dir}/test_editor_war_light.cpp"
                "${tests_dir}/../actor_marks.cpp"
                "${tests_dir}/../pick_wire.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${tests_dir}/../selection_overlay.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::rendering-selection
                cy::game-backend-illumination cy::gameplay-play cy::weather
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\""
                "CY_GI_TEST_DATA=\"${tests_dir}/data\""
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        if(NOT APPLE)
            target_sources(cy_test_smoke_editor_effects PRIVATE "${tests_dir}/test_editor_ground.cpp")
        endif()
        target_include_directories(cy_test_smoke_editor_effects PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_effects PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")

        # See-through models are drawn on Vulkan alone, as every imported material is.
        set(glass_tests)
        if(NOT CY_RENDERER_METAL)
            set(glass_tests "${tests_dir}/test_editor_glass.cpp")
        endif()
        # What spot shadow maps do to surfaces: measured in the same frame.
        cy_add_test(
            NAME editor_spot_shadows
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_spot_shadows.cpp"
                "${tests_dir}/test_editor_lamp_shadows.cpp"
                "${tests_dir}/test_editor_lamp_casters.cpp"
                "${tests_dir}/test_editor_soft_shadows.cpp"
                ${glass_tests}
                "${tests_dir}/../selection_overlay.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../war_fog.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-model-surface
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play cy::weather cy::rendering-selection
                cy::rendering-fog-of-war cy::gameplay-fog
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_spot_shadows PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_spot_shadows PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")
        # A wood that throws a lamp's shadow.
        if(TARGET cy_cooked_plants)
            add_dependencies(cy_test_smoke_editor_spot_shadows cy_cooked_plants)
        endif()

        # The sun's shadow maps in a small world and a large one, in the same frame.
        cy_add_test(
            NAME editor_sun_shadows
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_sun_shadows.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-model-surface
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play cy::weather
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_sun_shadows PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_sun_shadows PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")
        if(CY_SHADER_SLANG)
            target_link_libraries(cy_test_smoke_editor_sun_shadows PRIVATE cy::shader-slang)
            target_compile_definitions(cy_test_smoke_editor_sun_shadows PRIVATE CY_SHADER_SLANG=1)
        endif()

        # The exposure of a world, in the same frame.
        cy_add_test(
            NAME editor_exposure
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_exposure.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-model-surface
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play cy::weather
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_exposure PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_exposure PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")

        # The bloom of a world, in the same frame.
        cy_add_test(
            NAME editor_bloom
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_bloom.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../selection_overlay.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-model-surface
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning
                cy::import cy::core-assets cy::graph-material cy::sample-first-light
                cy::scene-serialization cy::scene cy::editor-backend cy::rendering-material-slang
                cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu cy::rendering-selection
                cy::game-backend-illumination cy::gameplay-play cy::weather cy::physics-reference
                cy::rhi-null ${cloud_test_backend}
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        if(CY_UI)
            target_link_libraries(cy_test_smoke_editor_bloom PRIVATE cy::ui cy::ui-render)
        endif()
        target_include_directories(cy_test_smoke_editor_bloom PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_bloom PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")
    endif()

    # THE AUTHORED FRAME ON LINUX'S DEVICE TOO. Since PR #14 the hosted runtime draws every opened
    # world through `AuthoredFrame`, so the pixel assertions that prove it on Metal are the ones
    # that prove the Linux viewport. Issue #18: nothing ran them on Vulkan.
    if(LINUX AND CY_RENDERER_VULKAN)
        cy_add_test(
            NAME editor_authored_frame_vulkan
            KIND smoke
            SOURCES
                "${tests_dir}/test_authored_frame.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../war_fog.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning cy::import cy::core-assets cy::graph-material
                cy::sample-first-light cy::scene-serialization cy::scene cy::editor-backend
                cy::rendering-material-slang cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::rendering-fog-of-war cy::gameplay-fog
                cy::game-backend-illumination cy::gameplay-play
                cy::weather cy::physics-reference
                cy::rhi-vulkan cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                # material_runtime.cpp mounts the staged shader tree whether or not Slang is built,
                # as cy_editor_window_runtime does.
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        # The PNG encoder, for the terrain case's opt-in viewport photograph.
        target_sources(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                       "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp")
        target_compile_definitions(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                                   CY_EDITOR_WINDOW_HAS_GOLDEN=1)
        # #112's gaps: a project's imported character drawn skinned, read from its cooked
        # directory through the hosted runtime's own reader.
        if(CY_ANIMATION)
            target_sources(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                           "${tests_dir}/../animation_assets.cpp")
            target_include_directories(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                                       "${CMAKE_SOURCE_DIR}/src/editor_backend/tests")
            target_compile_definitions(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                CY_EDITOR_WINDOW_TEST_PROJECT_CHARACTER=1
                "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")
        endif()
        if(CY_SHADER_SLANG)
            target_link_libraries(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                                  cy::shader-slang)
            target_compile_definitions(cy_test_smoke_editor_authored_frame_vulkan PRIVATE
                                       CY_SHADER_SLANG=1)
        endif()
    endif()

    # THE EDITOR'S TERRAIN DRAWN FROM ITS PAINTED LAYERS. A suite of its own because it renders
    # without temporal accumulation, so a pixel is what one evaluation drew. Vulkan only, as the
    # layered ground is.
    if(LINUX AND CY_RENDERER_VULKAN)
        cy_add_test(
            NAME editor_terrain_layers
            KIND smoke
            SOURCES
                "${tests_dir}/test_terrain_layers.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning cy::import
                cy::core-assets cy::graph-material cy::sample-first-light cy::scene-serialization
                cy::scene cy::editor-backend cy::rendering-material-slang cy::shader
                cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu cy::game-backend-illumination
                cy::gameplay-play cy::weather cy::rhi-vulkan cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_terrain_layers PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_terrain_layers PROPERTIES
            SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
        cy_add_test(
            NAME editor_terrain_detail
            KIND smoke
            SOURCES
                "${tests_dir}/test_terrain_detail.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning cy::import
                cy::core-assets cy::graph-material cy::sample-first-light cy::scene-serialization
                cy::scene cy::editor-backend cy::rendering-material-slang cy::shader
                cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu cy::game-backend-illumination
                cy::gameplay-play cy::weather cy::rhi-vulkan cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_terrain_detail PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_terrain_detail PROPERTIES
            SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
        cy_add_test(
            NAME editor_foliage
            KIND smoke
            SOURCES
                "${tests_dir}/test_foliage.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning cy::import
                cy::core-assets cy::graph-material cy::sample-first-light cy::scene-serialization
                cy::scene cy::editor-backend cy::rendering-material-slang cy::shader
                cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu cy::game-backend-illumination
                cy::gameplay-play cy::weather cy::rhi-vulkan cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_foliage PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_foliage PROPERTIES
            SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
    endif()

    # A PROJECT'S MATERIAL GRAPHS IN THE SCENE, each compared with the imported material that says the
    # same. Vulkan only: what the Metal viewport makes of a graph is the Metal suites'.
    if(LINUX AND CY_RENDERER_VULKAN)
        cy_add_test(
            NAME editor_surface_materials
            KIND smoke
            SOURCES
                "${tests_dir}/test_surface_materials.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning cy::import
                cy::core-assets cy::graph-material cy::sample-first-light cy::scene-serialization
                cy::scene cy::editor-backend cy::rendering-material-slang cy::shader
                cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu cy::game-backend-illumination
                cy::gameplay-play cy::weather cy::rhi-vulkan cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_surface_materials PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        set_tests_properties(smoke.editor_surface_materials PROPERTIES
            SKIP_REGULAR_EXPRESSION "no Vulkan device on this machine")
        if(CY_SHADER_SLANG)
            target_link_libraries(cy_test_smoke_editor_surface_materials PRIVATE cy::shader-slang)
            target_compile_definitions(cy_test_smoke_editor_surface_materials PRIVATE
                                       CY_SHADER_SLANG=1)
        endif()
    endif()

    if(APPLE AND CY_RENDERER_METAL AND CY_SHADER_SLANG)
        cy_add_test(
            NAME editor_authored_frame_metal
            KIND smoke
            SOURCES
                "${tests_dir}/test_authored_frame.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../war_fog.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-sky-gpu cy::rendering-skinning cy::import cy::core-assets cy::graph-material
                cy::sample-first-light cy::scene-serialization cy::scene cy::editor-backend
                cy::rendering-material-slang cy::shader cy::shader-slang cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::rendering-fog-of-war cy::gameplay-fog
                cy::game-backend-illumination cy::gameplay-play
                cy::weather cy::physics-reference
                cy::rhi-metal cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\""
                CY_SHADER_SLANG=1)
        target_include_directories(cy_test_smoke_editor_authored_frame_metal PRIVATE
                                   "${tests_dir}/..")
        if(CY_VFX)
            target_sources(cy_test_smoke_editor_authored_frame_metal PRIVATE
                           "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp")
            target_include_directories(cy_test_smoke_editor_authored_frame_metal PRIVATE
                                       "${CMAKE_SOURCE_DIR}/tests/render")
            target_link_libraries(cy_test_smoke_editor_authored_frame_metal PRIVATE
                                  cy::vfx cy::rendering-particles cy::editor-backend)
            target_compile_definitions(cy_test_smoke_editor_authored_frame_metal PRIVATE
                                       CY_EDITOR_WINDOW_HAS_VFX=1 CY_EDITOR_WINDOW_HAS_GOLDEN=1)
        endif()

        cy_add_test(
            NAME editor_material_metal
            KIND smoke
            SOURCES
                "${tests_dir}/test_material_metal.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
            DEPENDENCIES
                cy::sample-first-light cy::scene-serialization cy::scene cy::editor-backend
                cy::rendering-material-slang cy::shader cy::shader-slang cy::rhi-metal
                cy::rhi-null cy::weather
            DEFINITIONS
                "CY_SAMPLE_PROJECT=\"${tests_dir}/../../project\""
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\""
                CY_SHADER_SLANG=1)
        target_include_directories(cy_test_smoke_editor_material_metal PRIVATE "${tests_dir}/..")
    endif()

    if(TARGET cy_editor_window_runtime)
        if(APPLE)
            set(ocean_backend cy::rhi-metal)
        else()
            set(ocean_backend cy::rhi-vulkan)
        endif()
        cy_add_test(
            NAME editor_ocean
            KIND smoke
            SOURCES
                "${tests_dir}/test_editor_ocean.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../authored_exposure.cpp"
                "${tests_dir}/../authored_fog.cpp"
                "${tests_dir}/../authored_wind.cpp"
                "${tests_dir}/../authored_frame.cpp"
                "${tests_dir}/../authored_lamp_shadows.cpp"
                "${tests_dir}/../authored_glass.cpp"
                "${tests_dir}/../model_materials.cpp"
                "${tests_dir}/../skinned_characters.cpp"
                "${tests_dir}/../graph_surface.cpp"
                "${tests_dir}/../surface_programs.cpp"
                "${tests_dir}/../ground_materials.cpp"
                "${tests_dir}/../painted_plants.cpp"
                "${tests_dir}/../terrain_detail.cpp"
                "${tests_dir}/../ground_images.cpp"
                "${tests_dir}/../ground_images_source.cpp"
                "${tests_dir}/../terrain_ground.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../material_runtime.cpp"
                "${tests_dir}/../scene_program.cpp"
                "${tests_dir}/../wind_field_preview.cpp"
                "${tests_dir}/../world_view.cpp"
                "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
            DEPENDENCIES
                cy::rendering-layered-ground cy::rendering-layered-surface cy::terrain
                cy::foliage cy::foliage-grass cy::rendering-foliage-surface cy_sample_plants
                cy::rendering-model-surface
                cy::rendering-pipeline cy::rendering-skinning cy::import cy::core-assets cy::graph-material
                cy::sample-first-light cy::scene-serialization cy::scene cy::editor-backend
                cy::rendering-material-slang cy::shader cy::rendering-lightmaps cy::rendering-fog cy_sample_authored_effects cy::rendering-grading cy::rendering-gi-gpu
                cy::game-backend-illumination cy::gameplay-play
                cy::weather
                ${ocean_backend} cy::rhi-null
            DEFINITIONS
                "CY_TEST_PROJECT=\"${CMAKE_SOURCE_DIR}\""
                "CY_COOKED_PLANTS=\"${cooked_plants}\""
                "CY_EDITOR_ENGINE_ROOT=\"${CMAKE_SOURCE_DIR}\""
                # material_runtime.cpp mounts the staged shader tree whether or not Slang is built,
                # as cy_editor_window_runtime does.
                "CY_SHADER_STAGE_PARENT=\"${CMAKE_SOURCE_DIR}/src/rendering\"")
        target_include_directories(cy_test_smoke_editor_ocean PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/tests/render")
        if(TARGET cy::rendering-sky-gpu)
            target_link_libraries(cy_test_smoke_editor_ocean PRIVATE cy::rendering-sky-gpu)
        endif()
        # Particles seen through the water.
        if(CY_VFX)
            target_sources(cy_test_smoke_editor_ocean PRIVATE
                           "${tests_dir}/../scene_effect_compile.cpp"
                           "${tests_dir}/../scene_vfx_runtime.cpp")
            target_link_libraries(cy_test_smoke_editor_ocean PRIVATE cy::vfx cy::rendering-particles)
            target_compile_definitions(cy_test_smoke_editor_ocean PRIVATE CY_EDITOR_WINDOW_HAS_VFX=1)
        endif()
        set_tests_properties(smoke.editor_ocean PROPERTIES
            SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")
    endif()

    # ONE WORLD, END TO END WITHOUT A DEVICE. M8.a tasks 1.1 and 1.4: open the world the editor
    # opened, apply the transactions the editor sends, and resolve a pick against the records the
    # frame produced. It is `integration` rather than `unit` because it builds a scene with 64 box
    # slots and reads a file, which is more than a millisecond of an idle machine's CPU — the same
    # reason `editor_window_overlay` is, and its note says the rest.
    cy_add_test(
        NAME editor_window_one_world
        KIND integration
        SOURCES
            "${tests_dir}/test_one_world.cpp"
            "${tests_dir}/../world_view.cpp"
        DEPENDENCIES cy::servers-render cy::scene-serialization cy::scene cy::sample-first-light
        DEFINITIONS
            "CY_SAMPLE_PROJECT=\"${tests_dir}/../../project\"")

    # The one case in this directory that does not fit a millisecond, and the file says why it
    # cannot be made to. M7's closing gate measured it at 0.81 to 0.98 ms of CPU in the Debug
    # configuration against a 1.00 ms unit budget, and at 1.94 ms on a machine that was building.
    cy_add_test(
        NAME editor_window_overlay
        KIND integration
        SOURCES
            "${tests_dir}/test_overlay_clipping.cpp"
            "${tests_dir}/../overlay.cpp"
        DEPENDENCIES cy::servers-render)

    # NAVIGATION AUTHORING, WITHOUT A DEVICE. Issue #28, tasks 3.1 to 3.6: the seam over a
    # `.cyworld` map through the composite binding the runtime installs, the incremental updates and
    # sidecar reloads a document sync triggers, navmesh picking against a recorded frame view, and
    # the overlay's image test on the CPU canvas. INTEGRATION because every case voxelises a bake.
    cy_add_test(
        NAME editor_window_navigation
        KIND integration
        SOURCES
            "${tests_dir}/test_nav_overlay.cpp"
            "${tests_dir}/test_nav_runtime.cpp"
            "${tests_dir}/../authored_components.cpp"
            "${tests_dir}/../nav_overlay.cpp"
            "${tests_dir}/../nav_runtime.cpp"
            "${tests_dir}/../nav_author.cpp"
            "${tests_dir}/../nav_sources.cpp"
        DEPENDENCIES cy_sample_plant_trunks cy::editor-backend cy::game-backend-play cy::navigation-recast
                     cy::import cy::core-assets cy::scene-serialization cy::scene cy::servers-render
        DEFINITIONS
            "CY_NAV_TEST_DATA=\"${tests_dir}/data\"")
    # #35: THE GI SEAM OVER A `.cyworld` — the authored GI settings, volumes, classes and emitter
    # rules read into the engine's `IlluminationPreview`, `illumination.report` over the composite
    # binding, the viewport's GI views and the volumes' boxes. No device: the frame's view is
    # recorded directly.
    cy_add_test(
        NAME editor_window_illumination
        KIND integration
        SOURCES
            "${tests_dir}/test_gi_runtime.cpp"
            "${tests_dir}/../authored_components.cpp"
            "${tests_dir}/../gi_runtime.cpp"
            "${tests_dir}/../authored_gi_world.cpp"
            "${tests_dir}/../overlay.cpp"
        DEPENDENCIES cy::editor-backend cy::import cy::core-assets cy::scene-serialization
                     cy::scene cy::servers-render cy::game-backend-illumination cy::gameplay-play
                     cy::rendering-gi-gpu
        DEFINITIONS
            "CY_GI_TEST_DATA=\"${tests_dir}/data\"")
    target_include_directories(cy_test_integration_editor_window_illumination PRIVATE
                               "${tests_dir}/..")

    # #35, #127's gaps: in Play the simulated bodies move their GI objects, and an author's edit —
    # applied in place or rebuilding the GI — keeps the volumes the game placed. The game is the
    # test calling ABI 1.9's adapter directly, so no Swift toolchain is needed.
    cy_add_test(
        NAME editor_window_play_gi
        KIND integration
        SOURCES
            "${tests_dir}/test_play_gi_bodies.cpp"
            "${tests_dir}/../authored_components.cpp"
            "${tests_dir}/../gi_runtime.cpp"
            "${tests_dir}/../authored_gi_world.cpp"
            "${tests_dir}/../overlay.cpp"
        DEPENDENCIES cy::editor-backend cy::import cy::core-assets cy::scene-serialization
                     cy::scene cy::servers-render cy::game-backend-illumination cy::rendering-gi-gpu
                     cy::gameplay-play cy::physics-reference cy::abi
        DEFINITIONS
            "CY_GI_TEST_DATA=\"${tests_dir}/data\"")
    target_include_directories(cy_test_integration_editor_window_play_gi PRIVATE
                               "${tests_dir}/..")

    # #35, the live half: a project's Swift game in Play tunes the GI the viewport is lit by —
    # ABI 1.9 bound over the preview's system — and Stop gives the document's GI back. It runs
    # bindings/swift's illumination fixture, so it is declared only where that module is built.
    get_property(play_gi_module GLOBAL PROPERTY CY_SWIFT_ILLUMINATION_MODULE)
    if(play_gi_module AND TARGET cy_swift_illumination_fixture)
        cy_add_test(
            NAME editor_window_play_illumination
            KIND integration
            SOURCES
                "${tests_dir}/test_play_illumination.cpp"
                "${tests_dir}/../authored_bloom.cpp"
                "${tests_dir}/../authored_components.cpp"
                "${tests_dir}/../gi_runtime.cpp"
                "${tests_dir}/../authored_gi_world.cpp"
                "${tests_dir}/../overlay.cpp"
                "${tests_dir}/../script_runtime.cpp"
            DEPENDENCIES cy::editor-backend cy::import cy::core-assets cy::scene-serialization
                         cy::scene cy::servers-render cy::game-backend-illumination cy::rendering-gi-gpu
                         cy::gameplay-play cy::physics-reference cy::abi cy::game-backend cy::game-backend-play
            DEFINITIONS
                "CY_GI_TEST_DATA=\"${tests_dir}/data\""
                "CY_SWIFT_ILLUMINATION_MODULE=\"${play_gi_module}\"")
        target_include_directories(cy_test_integration_editor_window_play_illumination PRIVATE
                                   "${tests_dir}/..")
        add_dependencies(cy_test_integration_editor_window_play_illumination
                         cy_swift_illumination_fixture)
    endif()

    # ABI 1.22 in the hosted editor: the inspector lists a Swift behaviour's exports, and an
    # override authored on one node survives a world save and load into that node's instance in
    # Play. It runs bindings/swift's exports fixture, so it is declared where that is built.
    get_property(exports_module GLOBAL PROPERTY CY_SWIFT_EXPORTS_MODULE)
    if(exports_module AND TARGET cy_swift_exports_fixture)
        cy_add_test(
            NAME editor_window_behaviour_exports
            KIND integration
            SOURCES
                "${tests_dir}/test_behaviour_exports.cpp"
                "${tests_dir}/../script_runtime.cpp"
            DEPENDENCIES cy::editor-backend cy::import cy::abi cy::gameplay-play cy::physics-reference
                         cy::scene-serialization cy::scene cy::game-backend cy::game-backend-play
            DEFINITIONS "CY_SWIFT_EXPORTS_MODULE=\"${exports_module}\"")
        target_include_directories(cy_test_integration_editor_window_behaviour_exports PRIVATE
                                   "${tests_dir}/..")
        add_dependencies(cy_test_integration_editor_window_behaviour_exports
                         cy_swift_exports_fixture)
    endif()

    target_include_directories(cy_test_integration_editor_window_navigation PRIVATE
                               "${tests_dir}/.."
                               "${CMAKE_SOURCE_DIR}/src/editor_backend/tests"
                               "${CMAKE_SOURCE_DIR}/src/navigation/tests")

    # #84 and #29: THE PLAY DEBUGGER AND HOT RELOAD THROUGH THE HOSTED RUNTIME'S GLUE, without a
    # device or a Swift toolchain. A graph breakpoint must pause the whole `PlaySession`, and the
    # debugged run must be the undebugged one placement for placement. Integration because each
    # case runs a reference physics server through a few hundred ticks.
    cy_add_test(
        NAME editor_window_graph_debugger
        KIND integration
        SOURCES "${tests_dir}/test_graph_debugger_runtime.cpp"
                "${tests_dir}/../graph_runtime.cpp"
        DEPENDENCIES cy::abi cy::gameplay-play cy::physics-reference cy::scene-serialization
                     cy::scene cy::game-backend cy::editor-backend
        DEFINITIONS
            "CY_SCRIPT_FIXTURE_DIR=\"${CMAKE_SOURCE_DIR}/src/editor_backend/tests/data\"")
    target_include_directories(cy_test_integration_editor_window_graph_debugger PRIVATE
                               "${tests_dir}/..")

    # A key pressed in the editor's Game view, from its socket to the behaviour it moves. The module
    # is integration.authored_play's, which is C, so this needs no Swift toolchain.
    if(TARGET cy_authored_play_players)
        if(NOT WIN32)
            cy_add_test(
                NAME editor_window_play_input
                KIND integration
                SOURCES "${tests_dir}/test_play_input.cpp"
                        "${tests_dir}/../script_runtime.cpp"
                DEPENDENCIES cy::runtime-editor-bridge cy::editor-backend cy::abi cy::gameplay-play
                             cy::physics-jolt cy::scene-serialization cy::scene cy::game-backend
                             cy::game-backend-play cy::import
                DEFINITIONS
                    "CY_PLAYERS_MODULE=\"$<TARGET_FILE:cy_authored_play_players>\""
                    "CY_DEFAULT_INPUT=\"${CMAKE_SOURCE_DIR}/editor/crates/cy-editor-services/src/input_map/default\""
                    "CY_GAME_INPUT_WIRE=\"${CMAKE_SOURCE_DIR}/src/game_backend/play/tests/data/game_input_v1.wire\"")
            target_include_directories(cy_test_integration_editor_window_play_input PRIVATE
                                       "${tests_dir}/..")
            add_dependencies(cy_test_integration_editor_window_play_input cy_authored_play_players)
        endif()
    endif()

    # THE `--layout` FILE, and the per-frame rewrites that wedged the runtime on a busy disk. See
    # `layout_file.h`. `integration` because it writes a file, which is not a millisecond on a disk
    # that is busy — which is the very condition it was found under.
    cy_add_test(
        NAME editor_window_layout_file
        KIND integration
        SOURCES
            "${tests_dir}/test_layout_file.cpp"
            "${tests_dir}/../layout_file.cpp"
        DEPENDENCIES cy::servers-render
        DEFINITIONS
            "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")

    if(APPLE AND CY_SCRIPTING AND Python3_Interpreter_FOUND)
        execute_process(
            COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py" --probe
            RESULT_VARIABLE spin_swift_result OUTPUT_QUIET ERROR_QUIET)
        if(spin_swift_result EQUAL 0)
            set(spin_module_dir "${CMAKE_CURRENT_BINARY_DIR}/spin-module")
            set(spin_module "${spin_module_dir}/out/libCyGame_g1.so")
            file(GLOB_RECURSE spin_package_sources CONFIGURE_DEPENDS
                 "${CMAKE_SOURCE_DIR}/bindings/swift/Sources/*")
            add_custom_command(
                OUTPUT "${spin_module}"
                COMMAND "${Python3_EXECUTABLE}"
                        "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py"
                        --work "${spin_module_dir}" --out "${spin_module_dir}/out"
                        --generation "1=${tests_dir}/../../project/game"
                DEPENDS "${tests_dir}/../../project/game/SpinCube.swift"
                        "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py"
                        ${spin_package_sources}
                VERBATIM)
            add_custom_target(cy_editor_spin_module DEPENDS "${spin_module}")
            cy_add_test(
                NAME editor_script_runtime
                KIND smoke
                SOURCES "${tests_dir}/test_script_runtime.cpp"
                        "${tests_dir}/../script_runtime.cpp"
                DEPENDENCIES cy::abi cy::gameplay-play cy::physics-reference
                             cy::scene-serialization cy::scene cy::game-backend cy::game-backend-play cy::editor-backend cy::import
                DEFINITIONS "CY_SPIN_MODULE=\"${spin_module}\"")
            if(CY_VFX)
                target_sources(cy_test_smoke_editor_script_runtime PRIVATE
                               "${tests_dir}/../scene_effect_compile.cpp"
                               "${tests_dir}/../scene_vfx_parameters.cpp"
                               "${tests_dir}/../scene_vfx_runtime.cpp")
                target_link_libraries(cy_test_smoke_editor_script_runtime PRIVATE cy::vfx)
                target_compile_definitions(
                    cy_test_smoke_editor_script_runtime PRIVATE
                    CY_EDITOR_WINDOW_HAS_VFX=1
                    "CY_VFX_SAMPLE_PROJECT=\"${tests_dir}/../../project\"")
            endif()
            add_dependencies(cy_test_smoke_editor_script_runtime cy_editor_spin_module)
            target_include_directories(cy_test_smoke_editor_script_runtime PRIVATE
                                       "${tests_dir}/..")
        endif()
    endif()

    # #112's gaps: a graph baked for an imported character and played by Play's animation, the
    # events placed on the Animation panel's timeline arriving on their ticks. INTEGRATION because
    # it imports an FBX, writes a project and runs a Play session. With the animation runtime and
    # the importer only.
    if(CY_ANIMATION AND TARGET cy::import)
        cy_add_test(
            NAME editor_window_play_animation
            KIND integration
            SOURCES
                "${tests_dir}/test_play_animation.cpp"
                "${tests_dir}/../animation_assets.cpp"
                "${tests_dir}/../play_animation.cpp"
            DEPENDENCIES cy::editor-backend cy::import cy::core-assets cy::animation-assets
                         cy::game-backend-animation cy::gameplay-play cy::physics-reference
                         cy::scene-serialization cy::scene cy::abi
            DEFINITIONS
                "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")
        target_include_directories(cy_test_integration_editor_window_play_animation PRIVATE
                                   "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/src/editor_backend/tests")
    endif()

    # #29, VISUAL SCRIPTING: the editor's unit-command graph against its Swift twin. Declared
    # wherever a Swift toolchain is, not only on macOS, because the claim is about the engine's
    # compiled program and the C ABI, neither of which is Apple's. Smoke because it builds and loads
    # a Swift module.
    if(CY_SCRIPTING AND Python3_Interpreter_FOUND)
        execute_process(
            COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py" --probe
            RESULT_VARIABLE twin_swift_result OUTPUT_QUIET ERROR_QUIET)
        if(twin_swift_result EQUAL 0)
            set(twin_module_dir "${CMAKE_CURRENT_BINARY_DIR}/twin-module")
            set(twin_module "${twin_module_dir}/out/libCyGame_g1.so")
            file(GLOB twin_game_sources CONFIGURE_DEPENDS "${tests_dir}/../../project/game/*.swift")
            file(GLOB_RECURSE twin_package_sources CONFIGURE_DEPENDS
                 "${CMAKE_SOURCE_DIR}/bindings/swift/Sources/*")
            add_custom_command(
                OUTPUT "${twin_module}"
                COMMAND "${Python3_EXECUTABLE}"
                        "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py"
                        --work "${twin_module_dir}" --out "${twin_module_dir}/out"
                        --generation "1=${tests_dir}/../../project/game"
                DEPENDS ${twin_game_sources}
                        "${CMAKE_SOURCE_DIR}/bindings/swift/tools/cy_swift_module.py"
                        ${twin_package_sources}
                VERBATIM)
            add_custom_target(cy_editor_twin_module DEPENDS "${twin_module}")
            cy_add_test(
                NAME editor_graph_equivalence
                KIND smoke
                SOURCES "${tests_dir}/test_graph_equivalence.cpp"
                        "${tests_dir}/../script_runtime.cpp"
                        "${tests_dir}/../graph_runtime.cpp"
                DEPENDENCIES cy::abi cy::gameplay-play cy::physics-reference
                             cy::scene-serialization cy::scene cy::game-backend cy::game-backend-play
                             cy::editor-backend cy::import
                DEFINITIONS "CY_TWIN_MODULE=\"${twin_module}\""
                            "CY_SCRIPT_FIXTURE_DIR=\"${CMAKE_SOURCE_DIR}/src/editor_backend/tests/data\""
                            "CY_EDITOR_PROJECT_DIR=\"${tests_dir}/../../project\"")
            add_dependencies(cy_test_smoke_editor_graph_equivalence cy_editor_twin_module)
            target_include_directories(cy_test_smoke_editor_graph_equivalence PRIVATE
                                       "${tests_dir}/..")
            # #112's gaps: the timeline's events reaching the project's `AnimatedHero` behaviour
            # in onUpdate, through the same twin module, which builds every project behaviour.
            if(CY_ANIMATION AND TARGET cy::import)
                cy_add_test(
                    NAME editor_animation_events
                    KIND smoke
                    SOURCES "${tests_dir}/test_animation_events.cpp"
                            "${tests_dir}/../script_runtime.cpp"
                            "${tests_dir}/../animation_assets.cpp"
                            "${tests_dir}/../play_animation.cpp"
                    DEPENDENCIES cy::abi cy::gameplay-play cy::physics-reference
                                 cy::scene-serialization cy::scene cy::game-backend cy::game-backend-play
                                 cy::editor-backend cy::import cy::core-assets
                                 cy::animation-assets cy::game-backend-animation
                    DEFINITIONS "CY_TWIN_MODULE=\"${twin_module}\""
                                "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")
                add_dependencies(cy_test_smoke_editor_animation_events cy_editor_twin_module)
                target_include_directories(cy_test_smoke_editor_animation_events PRIVATE
                    "${tests_dir}/.." "${CMAKE_SOURCE_DIR}/src/editor_backend/tests")
            endif()
        endif()
    endif()

    # Keep every device test using AuthoredFrame on the same surface pipeline as the host.
    foreach(target cy_test_smoke_editor_ocean cy_test_smoke_editor_terrain_layers
                   cy_test_smoke_editor_terrain_detail cy_test_smoke_editor_foliage
                   cy_test_smoke_editor_surface_materials
                   cy_test_smoke_editor_volumetric_clouds
                   cy_test_smoke_editor_volumetric_fog cy_test_smoke_editor_fog_bounce
                   cy_test_smoke_editor_effects
                   cy_test_smoke_editor_spot_shadows
                   cy_test_smoke_editor_sun_shadows
                   cy_test_smoke_editor_exposure cy_test_smoke_editor_bloom
                   cy_test_smoke_editor_authored_frame_metal
                   cy_test_smoke_editor_authored_frame_vulkan)
        if(TARGET ${target})
            target_sources(${target} PRIVATE "${tests_dir}/../ocean_preview.cpp"
                           "${tests_dir}/../sea_change.cpp"
                           "${tests_dir}/../authored_lakes.cpp"
                           "${tests_dir}/../authored_rivers.cpp"
                           "${tests_dir}/../authored_water.cpp"
                           "${tests_dir}/../water_bodies.cpp"
                           "${tests_dir}/../water_passes.cpp"
                           "${tests_dir}/../under_water.cpp"
                           "${tests_dir}/../under_water_pass.cpp"
                           "${tests_dir}/../water_body.cpp")
            target_link_libraries(${target} PRIVATE cy::sample-water-surface)
        endif()
    endforeach()

    foreach(target cy_test_unit_editor_window_runtime
                   cy_test_integration_editor_window_physics_overlay
                   cy_test_integration_editor_window_overlay
                   cy_test_integration_editor_window_one_world
                   cy_test_integration_editor_window_layout_file)
        target_include_directories(${target} PRIVATE "${tests_dir}/..")
    endforeach()
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_editor_window_runtime_declare_tests)
