# tests/harness/ — the framework seam and the fixtures, linked by every test binary.
#
# This is the one place doctest is named. cy::dep::doctest carries
# DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS (cmake/dependencies.cmake), which is what makes
# the framework usable under -fno-exceptions, and it is a PUBLIC dependency here because
# cy/test/test.h includes doctest's header: a test binary compiles against it.

cy_add_module(
    NAME  cy_test_harness
    LAYER tools
    ALIAS cy::test-harness
    SOURCES
        src/budget.cpp
        src/fixtures.cpp
        src/host_blocking.cpp
        src/image_warmup.cpp
        src/main.cpp
        src/quiet_host_marker.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::dep::doctest)

# WHICH `cy_quiet_host` A MARKER MUST NAME (M11.d task 9.7). The harness trusts `CY_QUIET_HOST` only
# when the ancestor it names runs THIS build's wrapper — the same device and inode as this path —
# rather than any executable called `cy_quiet_host`. tools/ is configured before tests/, so the
# target exists here when the tree has one; without it no marker is trusted, which errs towards
# reporting a stall rather than failing a case on a host nobody checked.
if(TARGET cy_quiet_host)
    set_property(SOURCE src/quiet_host_marker.cpp APPEND PROPERTY COMPILE_DEFINITIONS
                 "CY_QUIET_HOST_WRAPPER=\"$<TARGET_FILE:cy_quiet_host>\"")
endif()

# ================================================================================================
# THE HARNESS'S PREMISE, UNDER A HOST MADE BUSY ON PURPOSE
# ================================================================================================
#
# M11.c's seventh close. The stall ceiling in src/budget.cpp assumes a quiet host and excuses no
# uninterruptible wait; the ledger criteria that run timing-sensitive suites state that premise and
# run through `cy_quiet_host` (tools/quiet-host/), which fails with "host too busy:" when the host
# is not quiet before or during the run. `quiet_host_test.py` runs the wrapper around trivial
# commands with four niced spinners it starts on purpose and kills by PID, and requires the wrapper
# to fail with that reason; removing either check turns its leg red. The legs that need a quiet
# host to begin with exit 3 (NOT EVALUATED, CTest's skip) on a busy one and say why, each a separate
# entry so that skip never hides another leg's verdict:
#
#   * `smoke.quiet_host_before`  loads the host BEFORE the command; the command must not run.
#   * `smoke.quiet_host_across`  loads the host once the command has STARTED; the run must fail.
#   * `smoke.quiet_host_own`     the command itself burns four cores; its own load is subtracted,
#                                so a quiet host lets it run and its exit status is the wrapper's.
#   * `smoke.quiet_host_nested`  the same, with each worker in a session of its own — the wrapper
#                                inside a suite it wraps, which `just test-all` is; a census by
#                                session id alone counted them against the host.
#   * `smoke.quiet_host_io`      a bounded fsync writer loads the DISK before the command; the
#                                command must not run, "host too busy: io" must be the reason in at
#                                least one second of the wait,
#                                and with the writer killed the same run must pass. The eighth
#                                close's writeback burst was judged quiet by a CPU-only check.
#   * `smoke.quiet_host_marker`  the harness's side of the premise (M11.c's ninth close, option
#                                B): the stall probe (tests/integration/stall_probe.cpp) FAILS as
#                                `stalled:` inside the wrapper, passes with "not enforced: not on
#                                a quiet host" outside it and under every forged `CY_QUIET_HOST`
#                                — since M11.d task 9.7 including one set by a copy of `sh`
#                                RENAMED `cy_quiet_host`, which the name check trusted —
#                                and its spin fails its CPU budget in both.
#
# Declared here rather than beside the wrapper because tools/ is configured before tests/ and the
# taxonomy's timeouts live in tests/CMakeLists.txt. RUN_SERIAL because they load four cores on
# purpose and no other suite should share the machine. The wrapper is Linux-only and built with the
# tools; without it there is nothing to test and the entries are not declared.
if(TARGET cy_quiet_host)
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        # The probe is declared in tests/integration/, configured after this directory; a
        # generator expression resolves it at generate time, wherever it is declared.
        foreach(leg IN ITEMS before across own nested io marker)
            add_test(NAME smoke.quiet_host_${leg}
                     COMMAND "${Python3_EXECUTABLE}"
                             "${CMAKE_SOURCE_DIR}/tools/quiet-host/quiet_host_test.py"
                             --wrapper "$<TARGET_FILE:cy_quiet_host>" --leg ${leg}
                             --probe "$<TARGET_FILE:cy_test_stall_probe>"
                     WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
            set_tests_properties(smoke.quiet_host_${leg} PROPERTIES
                                 LABELS "smoke" TIMEOUT "${CY_TEST_TIMEOUT_smoke}" RUN_SERIAL TRUE)
        endforeach()
        set_tests_properties(smoke.quiet_host_across smoke.quiet_host_own smoke.quiet_host_nested
                             smoke.quiet_host_io smoke.quiet_host_marker
                             PROPERTIES SKIP_RETURN_CODE 3)
    else()
        message(STATUS "tests/harness: smoke.quiet_host_* need python3, so they are not declared.")
    endif()
endif()

# ================================================================================================
# THE HARNESS UNDER EVERY CLANG ON THE HOST
# ================================================================================================
#
# The macros in cy/test/test.h expand into every test, so a warning they raise fails every test
# binary. Clang 18 and clang 22 each found one that GCC does not report, and no CI leg builds with
# clang on Linux. `integration.harness_under_clang` compiles probe/clang_warnings_probe.cpp with
# each clang++ on PATH under the project's own warning options and -Werror, and skips (exit 3) on a
# host with none.
if(NOT MSVC)
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME integration.harness_under_clang
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_CURRENT_SOURCE_DIR}/clang_warnings_test.py"
                         --probe "${CMAKE_CURRENT_SOURCE_DIR}/probe/clang_warnings_probe.cpp"
                         --include "${CMAKE_CURRENT_SOURCE_DIR}/include"
                         "--system-include=$<JOIN:$<TARGET_PROPERTY:${CY_DEP_doctest_cmake_target},INTERFACE_INCLUDE_DIRECTORIES>,;--system-include=>"
                         --define DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS
                         --
                         "$<TARGET_PROPERTY:cy_compile_options,INTERFACE_COMPILE_OPTIONS>"
                 COMMAND_EXPAND_LISTS)
        set_tests_properties(integration.harness_under_clang PROPERTIES
                             LABELS "integration" TIMEOUT "${CY_TEST_TIMEOUT_integration}"
                             SKIP_RETURN_CODE 3)
    endif()
endif()
