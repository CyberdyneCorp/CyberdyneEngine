# samples/05b-editor-window/runtime/ — the ENGINE on the far end of the editor's viewport.
# M7 task 5b.1.
#
# --- WHY THE M5.5 DIRECTORY GREW A C++ TARGET -----------------------------------------------------
#
# Its own CMakeLists.txt said, at M5.5: "A C++ driver would link no engine code and prove nothing
# about the engine." That was true of the DRIVER and it is still true — `window.py` is still the
# artefact. What was missing was the other process: the thing the driver points the editor at.
#
# Until M7 that was `cy-viewport-publisher`, a fixture in the editor's Cargo workspace that clears
# an image to a colour and moves a white bar. This target replaces it with the engine: M3's scene
# and renderer, through the render graph, on a real device, published over the transport the editor
# already speaks, with the gizmo geometry `cy::render::build_gizmo_layout` produced.
#
# --- WHAT IT LINKS, AND WHY EACH ------------------------------------------------------------------
#
#   cy::sample-first-light      the scene and the renderer. Reused rather than reimplemented: a
#                               second renderer would drift from the one `render.golden` photographs.
#   cy::backends-viewport       the dma-buf ring, the timeline semaphores and the socket.
#   cy::servers-render          the gizmo geometry, `project_to_pixel`, and M6's control half of
#                               the viewport transport — which until this artefact was reachable
#                               from its own tests and from nothing else.
#   cy::runtime-editor-bridge   the editor's control socket.
#   cy::gameplay-play           M8.a's play session: the authored world simulated and restored
#                               exactly. `cy::physics-reference` is linked beside it because a
#                               session needs a solver and the reference backend is the one that
#                               exists in every configuration; Jolt joins it behind CY_PHYSICS,
#                               which is the same arrangement samples/04-character uses and for the
#                               same reason — `physics` requires that swapping the backend change no
#                               gameplay, so a runtime that could only run against one of them
#                               would be evidence of nothing.
#   cy::rhi-vulkan              the device. Named rather than defaulted — see main.cpp for why a
#                               fall-back to the null backend would be worse than a refusal.
#   cy::rendering-gi-gpu        the device GI the viewport's Lit view and its GI views are drawn
#                               with (`GpuGiFrame`), and cy::game-backend-illumination, the ABI 1.9
#                               adapter a project's Swift game reaches the same GI through in Play.
#
# --- WHERE IT IS NOT DECLARED ---------------------------------------------------------------------
#
# Everything above needs a Vulkan device that can export a dma-buf, which is Linux with
# CY_RENDERER_VULKAN. The parent directory has already returned on a machine with no display; this
# adds the two conditions that are about the device rather than about the window.

if(NOT (LINUX AND CY_RENDERER_VULKAN) AND NOT (APPLE AND CY_RENDERER_METAL))
    message(STATUS "samples/05b-editor-window/runtime: no native shared-texture renderer is "
                   "enabled; the target is not declared")
    return()
endif()

set(CY_EDITOR_WINDOW_RHI cy::rhi-vulkan)
if(APPLE)
    set(CY_EDITOR_WINDOW_RHI cy::rhi-metal)
endif()

cy_add_module(
    NAME cy_editor_window_runtime
    LAYER tools
    TYPE EXECUTABLE
    SOURCES
        authored_bloom.cpp
        authored_components.cpp
        authored_exposure.cpp
        authored_fog.cpp
        authored_lakes.cpp
        authored_rivers.cpp
        authored_water.cpp
        authored_wind.cpp
        war_fog.cpp
        authored_frame.cpp
        authored_lamp_shadows.cpp
        skinned_characters.cpp
        graph_surface.cpp
        surface_programs.cpp
        ocean_preview.cpp
        sea_change.cpp
        water_bodies.cpp
        water_passes.cpp
        under_water.cpp
        under_water_pass.cpp
        water_body.cpp
        authored_gi_world.cpp
        gi_runtime.cpp
        graph_runtime.cpp
        layout_file.cpp
        main.cpp
        actor_marks.cpp
        material_runtime.cpp
        authored_glass.cpp
        model_materials.cpp
        scene_program.cpp
        nav_overlay.cpp
        nav_runtime.cpp
        nav_author.cpp
        nav_sources.cpp
        overlay.cpp
        physics_overlay.cpp
        pick_wire.cpp
        ../../play/pipeline_store.cpp
        scene_audio.cpp
        selection_overlay.cpp
        script_runtime.cpp
        service_queue.cpp
        ground_images.cpp
        ground_images_source.cpp
        ground_materials.cpp
        painted_plants.cpp
        terrain_detail.cpp
        terrain_ground.cpp
        wind_field_preview.cpp
        world_view.cpp
    PRIVATE_DEPENDENCIES
        cy::rendering-pipeline
        cy::rendering-selection
        cy::rendering-sky-gpu
        cy::rendering-skinning
        cy::weather
        cy::import
        cy::core-assets
        cy::core-jobs
        cy::sample-first-light
        cy::sample-water-surface
        cy::scene-serialization
        cy::scene
        cy::backends-viewport
        cy::servers-render
        cy::runtime-editor-bridge
        cy::editor-backend
        cy::rendering-lightmaps
        cy::rendering-fog
        cy_sample_authored_effects
        cy::rendering-grading
        cy::rendering-fog-of-war
        cy::rendering-gi-gpu
        cy::game-backend-illumination
        cy::navigation
        cy::terrain
        cy::foliage
        cy::foliage-grass
        cy::rendering-foliage-surface
        cy::rendering-model-surface
        cy_sample_plants
        cy_sample_plant_trunks
        cy::rendering-layered-ground
        cy::rendering-layered-surface
        cy::game-backend
        cy::game-backend-play
        cy::rendering-material-slang
        cy::shader
        cy::gameplay-play
        cy::abi
        cy::physics-reference
        cy::rhi
        cy::rhi-null
        ${CY_EDITOR_WINDOW_RHI})

# A project's own animated characters (#112's gaps): the panel's preview reads their cooked records,
# the bake cooks a graph into a rig, and Play animates the baked rigs for the Swift behaviours. With
# the animation runtime only, as cy::editor-backend's preview is.
if(CY_ANIMATION)
    target_sources(cy_editor_window_runtime PRIVATE animation_assets.cpp play_animation.cpp)
    target_link_libraries(cy_editor_window_runtime PRIVATE cy::animation-assets
                                                           cy::game-backend-animation)
endif()

# The output device the editor's audio tools are heard through (#29). Without CY_AUDIO the runtime
# still mixes, on the null backend, and says so.
if(CY_AUDIO)
    target_link_libraries(cy_editor_window_runtime PRIVATE cy::backends-audio-miniaudio)
    target_compile_definitions(cy_editor_window_runtime PRIVATE
                               CY_EDITOR_WINDOW_HAS_DEVICE_AUDIO=1)
endif()

# The interface a game played here draws with, which is the one its window gives it (samples/play).
if(CY_UI)
    target_sources(cy_editor_window_runtime PRIVATE viewport_interface.cpp)
    target_link_libraries(cy_editor_window_runtime PRIVATE cy::sample-play)
    target_compile_definitions(cy_editor_window_runtime PRIVATE CY_EDITOR_WINDOW_HAS_INTERFACE=1)
endif()

if(CY_VFX)
    target_sources(cy_editor_window_runtime PRIVATE scene_effect_compile.cpp scene_vfx_parameters.cpp
                                                   scene_vfx_runtime.cpp)
    target_link_libraries(cy_editor_window_runtime PRIVATE cy::vfx cy::rendering-particles)
    target_compile_definitions(cy_editor_window_runtime PRIVATE CY_EDITOR_WINDOW_HAS_VFX=1)
endif()

# The painted plants, cooked beside samples/plants.
get_target_property(cooked_plants cy_cooked_plants CY_COOKED_PLANTS_FILE)
add_dependencies(cy_editor_window_runtime cy_cooked_plants)

target_compile_definitions(
    cy_editor_window_runtime PRIVATE
    CY_SHADER_STAGE_PARENT="${CMAKE_SOURCE_DIR}/src/rendering"
    CY_COOKED_PLANTS="${cooked_plants}"
    CY_EDITOR_ENGINE_ROOT="${CMAKE_SOURCE_DIR}")
# The compiler an authored world's material graphs need. Without it the viewport draws a graph of one
# constant colour, and any other in the error material, saying why.
if(CY_SHADER_SLANG)
    target_link_libraries(cy_editor_window_runtime PRIVATE cy::shader-slang)
    target_compile_definitions(cy_editor_window_runtime PRIVATE CY_SHADER_SLANG=1)
    if(APPLE)
        # The Metal preview of a graph on the first-light mesh.
        target_compile_definitions(cy_editor_window_runtime PRIVATE CY_EDITOR_MATERIAL_RUNTIME=1)
    endif()
endif()

# Jolt, and the macro that tells main.cpp it is there. The two lines go together: `CY_PHYSICS` is a
# CMake option and not a compile definition, so linking the backend without defining the macro would
# give a runtime that HAS Jolt and whose `#if` cannot see it. samples/04-character does the same.
if(CY_PHYSICS)
    target_link_libraries(cy_editor_window_runtime PRIVATE cy::physics-jolt)
    target_compile_definitions(cy_editor_window_runtime PRIVATE CY_PHYSICS=1)
endif()

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
