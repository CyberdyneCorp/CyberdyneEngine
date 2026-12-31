# src/rendering/lighting/tests/ — the lighting suite. Section 4.4 of the M3 tasks.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines — and the top-level CMakeLists.txt
# adds tests/ *after* src/, so that function does not exist while this file is read. The declaration
# is deferred to the end of the top-level directory's processing, and the taxonomy is read back out
# of tests/ rather than restated, because a budget copied into a second file is a budget that drifts.
#
#   render_lighting            every case at unit cost, and none of them needs a device. The cascade
#                              cases are the ones worth knowing about: "shadows do not swim as the
#                              camera rotates" is a property of two matrices, so it is asserted
#                              numerically rather than photographed much later and much less
#                              precisely.
#   render_soft_shadows        integration: the PCSS filter's penumbra measured on the host.
#   render_lighting_reference  integration, and it is the M7 pair that measures rather than asserts:
#                              the LTC table against a Monte Carlo integration of the same GGX BRDF
#                              (`area.h` says the fit here is the moment-matched initialisation and
#                              NOT the published L-BFGS one, and a claim like that is worth nothing
#                              without the number beside it), and the reservoir estimator against a
#                              sum over every light. Neither fits a 1 ms unit budget and neither is
#                              a reference once it is shortened to.
set_property(GLOBAL PROPERTY CY_RENDER_LIGHTING_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_render_lighting_declare_tests)
    get_property(cy_lighting_tests_dir GLOBAL PROPERTY CY_RENDER_LIGHTING_TESTS_DIR)

    foreach(kind unit integration)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/rendering/lighting/tests: the '${kind}' entry of the test taxonomy could not "
                "be read from tests/CMakeLists.txt. If the budget variables were renamed, this "
                "lookup and the deferral around it should go away — declare the suites from "
                "tests/unit/ instead.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME render_lighting
        KIND unit
        SOURCES
            "${cy_lighting_tests_dir}/test_area.cpp"
            "${cy_lighting_tests_dir}/test_area_lights.cpp"
            "${cy_lighting_tests_dir}/test_transient_lights.cpp"
            "${cy_lighting_tests_dir}/test_decals.cpp"
            "${cy_lighting_tests_dir}/test_many_light.cpp"
            "${cy_lighting_tests_dir}/test_shadows.cpp"
            "${cy_lighting_tests_dir}/test_sun_shadows.cpp"
            "${cy_lighting_tests_dir}/test_units.cpp"
        DEPENDENCIES cy::rendering-lighting)

    # The lighting cases that do not fit a millisecond. `test_reference.cpp`'s own header says why
    # every case needing an `LtcTable` is here; `test_cookie_scroll.cpp` joined it at M7's closing
    # gate for the same kind of reason, measured rather than argued — its 20,000-frame scroll loop
    # left five per cent of margin against the unit budget in the Debug configuration and none at
    # all on a busy machine.
    cy_add_test(
        NAME render_lighting_reference
        KIND integration
        SOURCES
            "${cy_lighting_tests_dir}/test_reference.cpp"
            "${cy_lighting_tests_dir}/test_cookie_scroll.cpp"
        DEPENDENCIES cy::rendering-lighting)

    # AN AREA LIGHT OF THE FRAME AGAINST ITS OWN SURFACE. `shade_area_light` — the C++ twin of
    # what the forward pass adds for a rect, disc, sphere or tube light — against the direct term
    # integrated over the emitter's true surface, diffuse and specular, and the far field of a light
    # given in lumens against its flux. Integration: the table is built once and each reference is
    # tens of thousands of BRDF evaluations.
    cy_add_test(
        NAME render_area_lights
        KIND integration
        SOURCES "${cy_lighting_tests_dir}/test_area_shading.cpp"
        DEPENDENCIES cy::rendering-lighting)

    # PERCENTAGE-CLOSER SOFT SHADOWS, measured. `cy/shadow.slang`'s three steps over an analytic
    # half-plane blocker: the penumbra's width against the blocker's height and the light's angular
    # radius, an open plane lit exactly and an umbra dark exactly. Integration rather than a case in
    # `render_lighting`: each width is a 320-texel profile averaged over 48 rows of rotated discs,
    # which is tens of milliseconds and does not fit a unit budget.
    cy_add_test(
        NAME render_soft_shadows
        KIND integration
        SOURCES "${cy_lighting_tests_dir}/test_soft_shadows.cpp"
        DEPENDENCIES cy::rendering-lighting)

    # ILLUMINATION READING THE CLOUD SHADOW FIELD. M11.c task 5.2, and its own suite rather than a
    # case in `render_lighting` for two reasons: it drives a real `CloudWeatherMap` and a real
    # `FieldStore` and does not fit a millisecond, and `m11a:sky-field-consumed-outside-the-sky`
    # names a suite it runs — a criterion pointed at a suite carrying thirty unrelated cases goes
    # red for any of them, which is how a check stops meaning what it says.
    cy_add_test(
        NAME render_illumination_clouds
        KIND integration
        SOURCES "${cy_lighting_tests_dir}/test_cloud_shadow_illumination.cpp"
        DEPENDENCIES cy::rendering-lighting cy::environment cy::rendering-sky)
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_render_lighting_declare_tests)
