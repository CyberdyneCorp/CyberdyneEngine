# src/gameplay/tests/ — CyberGameplay's suites. Section 4.4.
#
# Declared with cy_add_test(), deferred to the end of the top-level directory's processing and
# reading the taxonomy back out of tests/, exactly as src/servers/render/tests/ does — a budget
# copied into a second file is a budget that drifts.
#
#   gameplay_core   every case at unit cost. No world, no renderer, no audio device, no input
#                   server, and no GPU. `gameplay-framework`'s "Headless operation" is a
#                   requirement rather than a build configuration, and these suites are what
#                   keeping it looks like: they cannot reach a device because this module links
#                   nothing that has one.
#
# THE FILE TO READ FIRST IS test_bypass.cpp. It is task 4.4.6 and design.md §3's teeth: three tests
# at three depths — the include path cannot see an input header, the context exposes no input, and a
# simulation that reads around the stream replays *wrong* while looking perfectly correct as it
# runs. The `DEPENDENCIES` line below is load-bearing for the first of those: adding
# cy::servers-input here would put the input headers on this suite's include path and turn the
# `__has_include` check red. That is intended. Do not "fix" it by deleting the check.
set_property(GLOBAL PROPERTY CY_GAMEPLAY_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_gameplay_declare_tests)
    get_property(cy_gameplay_tests_dir GLOBAL PROPERTY CY_GAMEPLAY_TESTS_DIR)

    foreach(kind unit integration)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/gameplay/tests: the '${kind}' entry of the test taxonomy could not be read "
                "from tests/CMakeLists.txt. If the budget variables were renamed, this lookup and "
                "the deferral around it should go away — declare the suites from tests/unit/ "
                "instead.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME gameplay_core
        KIND unit
        SOURCES
            "${cy_gameplay_tests_dir}/test_bypass.cpp"
            "${cy_gameplay_tests_dir}/test_commands.cpp"
            "${cy_gameplay_tests_dir}/test_context.cpp"
            "${cy_gameplay_tests_dir}/test_control.cpp"
            "${cy_gameplay_tests_dir}/test_framework_core.cpp"
            "${cy_gameplay_tests_dir}/test_framework_queries.cpp"
            "${cy_gameplay_tests_dir}/test_framework_runtime.cpp"
            "${cy_gameplay_tests_dir}/test_framework_structure.cpp"
            "${cy_gameplay_tests_dir}/test_log_seam.cpp"
            "${cy_gameplay_tests_dir}/test_random.cpp"
            "${cy_gameplay_tests_dir}/test_validation.cpp"
        DEPENDENCIES cy::gameplay)

    # gameplay_firewall is the determinism firewall's own suite, M8.c task 1.4. `integration`
    # because every case builds a world and three of them run two hundred ticks and hash the result
    # — the unit tier's millisecond is not what a world costs. It links cy::runtime for
    # `hash_world`: the criterion is that a re-simulation reaches the IDENTICAL state digest, and
    # the only honest way to say that is with the digest the engine itself computes rather than a
    # number this suite invented. That link is why it is a separate target from gameplay_core,
    # whose test_bypass.cpp asserts on what is NOT on its include path.
    cy_add_test(
        NAME gameplay_firewall
        KIND integration
        SOURCES
            "${cy_gameplay_tests_dir}/test_firewall.cpp"
            "${cy_gameplay_tests_dir}/test_firewall_arming.cpp"
        DEPENDENCIES cy::gameplay cy::ecs cy::runtime cy::core-determinism cy::core-reflect
                     cy::core-diagnostics)

    # gameplay_scale is `integration` and not `unit` for the reason its own header states: both
    # cases build a large structure — fifty thousand timers, a hundred thousand indexed entities —
    # and a millisecond budget would be met by trimming the population until the property stopped
    # being about scale. The remedy is the one M8.a's gate applied to batch spawning.
    cy_add_test(
        NAME gameplay_scale
        KIND integration
        SOURCES "${cy_gameplay_tests_dir}/test_framework_scale.cpp"
        DEPENDENCIES cy::gameplay)

    # gameplay_world is gameplay against cooked cells and a committed save: streaming is not death,
    # and a gameplay reference resolves not resident, destroyed and the same object after a load.
    # `integration` because every case cooks and publishes cells and one commits a save generation,
    # and because cy::save is a dependency gameplay_core must not carry.
    cy_add_test(
        NAME gameplay_world
        KIND integration
        SOURCES "${cy_gameplay_tests_dir}/test_framework_world.cpp"
        DEPENDENCIES cy::gameplay cy::world cy::world-persistence cy::save cy::ecs
                     cy::core-reflect)
endfunction()

# The headers offer no game-object hierarchy: no Actor/Pawn/Character name, no virtual per-object
# tick, nothing polymorphic left open to derive from but the declared host seams. A Python check over
# src/gameplay/'s headers (`gameplay-framework`, "Gameplay concepts are data and services"), run with
# its own selftest so a checker that stopped firing fails too. `unit` because it reads files and
# compiles nothing.
find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    set(cy_gameplay_hierarchy_check "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_no_hierarchy.py")
    add_test(NAME unit.gameplay_no_hierarchy
             COMMAND "${Python3_EXECUTABLE}" "${cy_gameplay_hierarchy_check}")
    add_test(NAME unit.gameplay_no_hierarchy_selftest
             COMMAND "${Python3_EXECUTABLE}" "${cy_gameplay_hierarchy_check}" --selftest)
    set_tests_properties(unit.gameplay_no_hierarchy unit.gameplay_no_hierarchy_selftest
                         PROPERTIES LABELS "unit" TIMEOUT 60)
endif()

# A game without abilities pays nothing (`gameplay-framework`, "Scope and extension"). One source,
# two executables: gameplay alone, and gameplay with the ability module. The check reads both symbol
# tables and requires none of `cy::gameplay::abilities` in the first and some in the second — the
# second is the control that proves the reader can see one. MSVC writes a linker map beside each,
# which is where the symbols are read on Windows.
foreach(cy_probe IN ITEMS cy_gameplay_only_probe cy_gameplay_abilities_probe)
    cy_add_module(
        NAME ${cy_probe}
        LAYER scene
        TYPE EXECUTABLE
        SOURCES probe_gameplay_only.cpp
        PRIVATE_DEPENDENCIES cy::gameplay cy::core-memory)
    if(MSVC)
        target_link_options(${cy_probe} PRIVATE "/MAP:$<TARGET_FILE_DIR:${cy_probe}>/${cy_probe}.map")
    endif()
endforeach()
target_link_libraries(cy_gameplay_abilities_probe PRIVATE cy::gameplay-abilities)
target_compile_definitions(cy_gameplay_abilities_probe PRIVATE CY_PROBE_WITH_ABILITIES=1)

if(Python3_Interpreter_FOUND)
    add_test(NAME unit.gameplay_without_abilities
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_no_abilities.py"
                     --without $<TARGET_FILE:cy_gameplay_only_probe>
                     --with $<TARGET_FILE:cy_gameplay_abilities_probe>)
    set_tests_properties(unit.gameplay_without_abilities PROPERTIES LABELS "unit" TIMEOUT 60)
endif()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_gameplay_declare_tests)
