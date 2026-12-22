# src/servers/input/tests/ — CyberInput's suites. Section 4.1.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines — and the top-level CMakeLists.txt
# adds tests/ *after* src/, so that function does not exist while this file is read. The declaration
# is deferred to the end of the top-level directory's processing and the taxonomy is read back out
# of tests/ rather than restated, exactly as src/servers/render/tests/ does it, because a budget
# copied into a second file is a budget that drifts.
#
#   input_actions   every case at unit cost. There is no window, no display server, no ECS world and
#                   no GPU in any of them — the input server is layer 2 and cannot reach one, which
#                   is what makes `input-and-actions`' "Input SHALL function with no devices
#                   present" a property of the build rather than of a mock. The devices these cases
#                   drive are ones the test invented.
#
#   The one file to read first is test_fixed_tick.cpp. It is design.md §5's requirement and it was
#   written before the resolution it tests; its last case is the negative control that keeps the
#   rest of the file meaningful.
set_property(GLOBAL PROPERTY CY_INPUT_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_input_declare_tests)
    get_property(cy_input_tests_dir GLOBAL PROPERTY CY_INPUT_TESTS_DIR)

    get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_unit)
    get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_unit)
    if(NOT budget OR NOT timeout)
        message(FATAL_ERROR
            "src/servers/input/tests: the 'unit' entry of the test taxonomy could not be read from "
            "tests/CMakeLists.txt. If the budget variables were renamed, this lookup and the "
            "deferral around it should go away — declare the suites from tests/unit/ instead.")
    endif()
    set(CY_TEST_BUDGET_unit "${budget}")
    set(CY_TEST_TIMEOUT_unit "${timeout}")

    cy_add_test(
        NAME input_actions
        KIND unit
        SOURCES
            "${cy_input_tests_dir}/test_bindings.cpp"
            "${cy_input_tests_dir}/test_devices.cpp"
            "${cy_input_tests_dir}/test_diagnostics.cpp"
            "${cy_input_tests_dir}/test_fixed_tick.cpp"
            "${cy_input_tests_dir}/test_pipeline.cpp"
            "${cy_input_tests_dir}/test_schemes.cpp"
        DEPENDENCIES cy::servers-input)

    # `input_scale`: the population `input-and-actions`' "Input performance" names — eight users,
    # sixty-four devices, a thousand actions, hundreds of bindings each — resolved for hundreds of
    # ticks under an allocation counter and a clock. Integration rather than unit for its cost, and
    # its own binary because it replaces the global `operator new` to count the heap.
    get_directory_property(integration_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(integration_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${integration_budget}")
    set(CY_TEST_TIMEOUT_integration "${integration_timeout}")
    # `input_resting`: the end-of-tick pass skips resting bindings, checked by driving a skipping
    # server and a full-pass reference in lockstep for over a thousand ticks and comparing every
    # action record. Integration for its cost: two servers resolved for that long are a few
    # milliseconds, past a unit case's budget.
    cy_add_test(
        NAME input_resting
        KIND integration
        SOURCES "${cy_input_tests_dir}/test_resting_bindings.cpp"
        DEPENDENCIES cy::servers-input)

    cy_add_test(
        NAME input_scale
        KIND integration
        SOURCES "${cy_input_tests_dir}/test_scale.cpp"
        DEPENDENCIES cy::servers-input cy::core-memory)
    # RUN_SERIAL, because its median is timed against a frame budget and a suite sharing the cores
    # measures the neighbour rather than the input server.
    set_tests_properties(integration.input_scale PROPERTIES RUN_SERIAL TRUE)
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_input_declare_tests)
