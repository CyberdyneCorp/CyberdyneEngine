# src/vfx/tests/ — CyberVFX's suites. M8.c section 2.
#
# THREE SUITES, AND THE SPLIT IS THE TAXONOMY'S.
#
#   vfx_values      KIND unit. Precision selection, the storage conversions, the budget controller's
#                   arithmetic and the event channels' two bounds. Pure value work: no world, no
#                   device, no graph, no particle system — the four things `testing-and-quality`
#                   names as what does NOT fit a millisecond, and which this milestone's brief names
#                   again. Nothing in this suite allocates a pool.
#
#   vfx_compiler    KIND integration. Every case authors several stage graphs, compiles them through
#                   the shared expression core to a fixed point and emits their Slang.
#                   `src/graph/tests/` records that exactly this shape does not fit the unit tier in
#                   a Debug configuration, and the subject IS the repeated compilation.
#
#   vfx             KIND integration. A simulation world, a shared pool, four hundred instances and
#                   a synthetic overload, plus the six renderer kinds' publications (M10 task 5.3) —
#                   which need a world and a cooked effect for the same reason and so are the same
#                   suite rather than a fourth one. M11.c adds the device-free half of
#                   `m11c:vfx-in-the-shot`: the artefact's own effect, simulated and PROJECTED
#                   through the artefact's camera, which is arithmetic and needs no GPU.
#
# TWO SUITES COMPILE `samples/12-beauty/embers.cpp`, which is the beauty shot's effect. That is the
# same arrangement as `samples/12-beauty` compiling `tests/render/golden.cpp`, in reverse, and for
# the same reason: a suite that re-declared the artefact's effect would be a suite asserting its own
# copy of it, and the picture it compared would be a picture of something nobody ships.
#
# THE DEVICE SUITE IS DECLARED SEPARATELY, and only when CY_RENDERER_VULKAN is on — for the reason
# tests/render/ gives: a suite that always skips is a suite whose failure nobody would notice. With
# the backend compiled in and no GPU it SKIPS LOUDLY. It compiles tests/render/golden.cpp so that
# the pictures it writes go through the same PNG encoder the golden suite already uses; a second
# encoder in the tree is a second thing to be wrong about what the engine writes.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines — and the top-level CMakeLists.txt
# adds tests/ *after* src/, so that function does not exist while this file is read. The declaration
# is deferred to the end of the top-level directory's processing, exactly as src/graph/tests/ and
# src/rendering/pipeline/tests/ do it.
set_property(GLOBAL PROPERTY CY_VFX_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_vfx_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_VFX_TESTS_DIR)

    foreach(kind IN ITEMS unit integration render)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/vfx/tests: the '${kind}' entry of the test taxonomy could not be read from "
                "tests/CMakeLists.txt. If the budget variables were renamed, this lookup and the "
                "deferral around it should go away — declare the suites from tests/unit/ instead.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME vfx_values
        KIND unit
        SOURCES "${tests_dir}/test_vfx_unit.cpp"
        DEPENDENCIES cy::vfx)

    cy_add_test(
        NAME vfx_compiler
        KIND integration
        SOURCES
            "${tests_dir}/effects.cpp"
            "${tests_dir}/collision_effects.cpp"
            "${tests_dir}/test_vfx_compiler.cpp"
            "${tests_dir}/test_vfx_collision_compiler.cpp"
            "${tests_dir}/test_vfx_modules.cpp"
        DEPENDENCIES cy::vfx)
    target_include_directories(cy_test_integration_vfx_compiler PRIVATE "${tests_dir}")
    # Diagnostic dumps go where the run owns. A bare filename lands in the caller's working
    # directory — it left .slang files in the repository root and blocked a proof, because
    # `falsify --mutate-the-tree` refuses a tree it cannot tell its own mutation from.
    target_compile_definitions(cy_test_integration_vfx_compiler PRIVATE
                               CY_TEST_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")

    cy_add_test(
        NAME vfx
        KIND integration
        SOURCES
            "${tests_dir}/effects.cpp"
            "${tests_dir}/collision_effects.cpp"
            "${tests_dir}/collision_scene.cpp"
            "${tests_dir}/test_vfx_collision.cpp"
            "${tests_dir}/test_vfx_runtime.cpp"
            "${tests_dir}/test_vfx_stored.cpp"
            "${tests_dir}/test_vfx_renderers.cpp"
            "${tests_dir}/test_vfx_in_shot.cpp"
            "${CMAKE_SOURCE_DIR}/samples/12-beauty/embers.cpp"
        DEPENDENCIES cy::vfx cy::scene)
    target_include_directories(cy_test_integration_vfx
                               PRIVATE "${tests_dir}" "${CMAKE_SOURCE_DIR}/samples/12-beauty")
    target_compile_definitions(cy_test_integration_vfx PRIVATE CY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

    if(NOT CY_RENDERER_VULKAN)
        return()
    endif()
    cy_add_test(
        NAME vfx
        KIND render
        SOURCES
            "${tests_dir}/effects.cpp"
            "${tests_dir}/vfx_scene.cpp"
            "${tests_dir}/test_vfx_device.cpp"
            "${tests_dir}/test_shot_air.cpp"
            "${CMAKE_SOURCE_DIR}/samples/12-beauty/embers.cpp"
            "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
        DEPENDENCIES cy::vfx cy::rendering-assembly cy::rendering-graph cy::rhi-null cy::rhi-vulkan
        DEFINITIONS CY_RENDER_TEST_DIR="${CMAKE_SOURCE_DIR}/tests/render"
                    CY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_include_directories(cy_test_render_vfx
                               PRIVATE "${tests_dir}" "${CMAKE_SOURCE_DIR}/tests/render"
                                       "${CMAKE_SOURCE_DIR}/samples/12-beauty")

    # COLLISION, PHOTOGRAPHED: sparks down a flight of stairs and debris settling on it, in the
    # pipeline suites' own frame (src/rendering/pipeline/tests/frame_scene.cpp — the one scene),
    # with the stairs as five of its boxes. `just capture-vfx-collision` copies the pictures into
    # docs/design/images and films the sparks.
    set(pipeline_tests "${CMAKE_SOURCE_DIR}/src/rendering/pipeline/tests")
    cy_add_test(
        NAME vfx_collision
        KIND render
        SOURCES
            "${tests_dir}/effects.cpp"
            "${tests_dir}/collision_effects.cpp"
            "${tests_dir}/collision_scene.cpp"
            "${tests_dir}/test_vfx_collision_pictures.cpp"
            "${pipeline_tests}/frame_scene.cpp"
            "${CMAKE_SOURCE_DIR}/tests/render/golden.cpp"
        DEPENDENCIES cy::vfx cy::rendering-pipeline cy::rendering-particles cy::rendering-assembly
                     cy::rendering-graph cy::rhi-null cy::rhi-vulkan)
    target_include_directories(cy_test_render_vfx_collision
                               PRIVATE "${tests_dir}" "${pipeline_tests}"
                                       "${CMAKE_SOURCE_DIR}/tests/render")
    set_tests_properties(render.vfx_collision PROPERTIES
                         SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_vfx_declare_tests)
