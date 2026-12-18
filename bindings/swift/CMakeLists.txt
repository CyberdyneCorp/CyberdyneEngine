# bindings/swift/ — the CyberdyneKit Swift package's place in the engine's build. Section 3.
#
# --- WHAT THIS FILE DOES AND, MORE IMPORTANTLY, WHAT IT DOES NOT ---------------------------------
#
# It does NOT build the Swift package. The Swift package manager owns that, and the top-level
# CMakeLists.txt says so in as many words: "Cargo owns the first and the Swift package manager the
# second, and the C++ build does not reimplement either." Reimplementing it would also break
# `swift-scripting`'s "Standard Swift tooling" scenario — `swift build`, `swift test`, Xcode and
# SourceKit-LSP have to work on the package as it stands, with no custom toolchain.
#
# What it does is REGISTER THE CHECKS, so that they run under `just test-all` rather than only when
# somebody remembers a second command. `testing-and-quality`'s position throughout this tree is that
# a check nobody runs has silently stopped firing, and four of the five here are exactly the kind
# that would:
#
#   integration.swift_overlay        the committed overlay is what regeneration produces
#   integration.swift_overlay_gen    the generator's own selftest
#   integration.swift_package        `swift test` — the package's own cases
#   integration.swift_no_runtime     task 3.9: the engine core links no Swift runtime
#   integration.swift_reload         a real Swift module, hot-reloaded by the engine's loader
#   integration.swift_module_depends the SwiftPM edge names every file SwiftPM compiles (task 9.8)
#   integration.swift_sourcekit_lsp  SourceKit-LSP resolves a game's CyberdyneKit symbol to its source
#   integration.swift_xcodebuild     (macOS) Xcode's build system builds a game package
#
# --- WHY THE SUITES ARE ABSENT RATHER THAN SKIPPING WITHOUT A TOOLCHAIN ---------------------------
#
# The same arrangement tests/render/ uses for a machine with no GPU, and for the same reason. A
# suite that is registered and skips is a suite whose green means nothing; a suite that is not
# registered is visible as absent at configure time, where the message says why. `just env-doctor`
# is the place that reports a missing Swift toolchain as a problem, and it already knows how to
# diagnose the `~/.profile` case specifically.

find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
    message(STATUS "Swift bindings: no Python 3 interpreter; the overlay checks are not registered")
    return()
endif()

set(CY_SWIFT_DRIVER "${CMAKE_CURRENT_SOURCE_DIR}/tools/cy_swift_module.py")
set(CY_SWIFT_PACKAGE "${CMAKE_CURRENT_SOURCE_DIR}")

# --- The two checks that need no Swift toolchain --------------------------------------------------
#
# The overlay is COMMITTED, which is what `swift-scripting` requires — "Generated code SHALL be
# committed to the repository so consumers do not need the generator" — so its currency check is a
# diff over the source tree and runs everywhere, including on a machine that cannot build Swift at
# all. That is the point: a stale overlay is caught by whoever builds the engine, not only by
# whoever builds Swift.

add_test(NAME integration.swift_overlay
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/gen/swift/overlay_gen.py"
                 --check --package "${CY_SWIFT_PACKAGE}"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(integration.swift_overlay PROPERTIES LABELS "integration" TIMEOUT 300)

add_test(NAME integration.swift_overlay_gen
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/gen/swift/tests/run_tests.py"
         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(integration.swift_overlay_gen PROPERTIES LABELS "integration" TIMEOUT 300)

# --- Task 3.9: the engine core links no Swift runtime ----------------------------------------------
#
# Registered unconditionally, and deliberately so. It is a statement about the ENGINE's binaries, so
# it must hold on a machine with no Swift toolchain — indeed it is most interesting there, because
# that is the configuration in which nobody would notice a Swift dependency until a user did.
# One executable is exempt by name besides the game modules: integration.swift_static IS a shipping
# game — a Swift game's static archive linked into the executable that runs it, which is where the
# runtime belongs in that configuration. The engine libraries it links are inspected as ever.
add_test(NAME integration.swift_no_runtime
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_no_swift_runtime.py"
                 --build-dir "${CMAKE_BINARY_DIR}" --allow "cy_test_integration_swift_static")
set_tests_properties(integration.swift_no_runtime PROPERTIES LABELS "integration" TIMEOUT 300)

# --- Everything past here needs the Swift toolchain -------------------------------------------------

# `--probe-package` answers whether `swift test` can run here; `--probe`, further down, whether game
# modules can be built. They differ on Windows, where the package's tests run and no game module is
# built (cy_swift_module.py says why). Both compare the toolchain with the justfile's pin, and exit
# code 3 is a toolchain other than the pinned one while CY_SWIFT_PIN_ENFORCE=1 — which the CI
# workflow sets for every job, so a leg that builds Swift with any other version fails here, at
# configure, rather than building with it on a green run.
function(cy_swift_probe mode out_result out_output)
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${CY_SWIFT_DRIVER}" ${mode}
                    RESULT_VARIABLE result
                    OUTPUT_VARIABLE output
                    ERROR_VARIABLE error
                    OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(result EQUAL 3)
        message(FATAL_ERROR "Swift bindings: ${error}")
    endif()
    set(${out_result} "${result}" PARENT_SCOPE)
    set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

cy_swift_probe(--probe-package swift_package_probe_result swift_package_probe_output)
if(NOT swift_package_probe_result EQUAL 0)
    message(STATUS
        "Swift bindings: no Swift toolchain, so integration.swift_package and "
        "integration.swift_reload are not registered.\n"
        "   `just env-doctor` diagnoses this, including the case where swiftly wrote its "
        "environment line to ~/.profile and a non-login shell never reads it.")
    return()
endif()

message(STATUS "Swift bindings: ${swift_package_probe_output}")

# SwiftPM owns the package test environment, including XCTest discovery. A raw `swiftc` import is
# not an equivalent probe: on macOS it can fail outside SwiftPM even when `swift test` has the SDK
# paths it needs. Register the real command whenever a Swift toolchain exists so an unavailable test
# SDK is a visible failed gate rather than an omitted suite.
#
# An `add_test` rather than a `cy_add_test`, because there is no C++ translation unit here to compile
# a per-case budget into: the Swift test runner carries the integration label/timeout.
add_test(NAME integration.swift_package
         COMMAND "${Python3_EXECUTABLE}" "${CY_SWIFT_DRIVER}" --test
         WORKING_DIRECTORY "${CY_SWIFT_PACKAGE}")
set_tests_properties(integration.swift_package PROPERTIES LABELS "integration" TIMEOUT 900)

cy_swift_probe(--probe swift_probe_result swift_probe_output)
if(NOT swift_probe_result EQUAL 0)
    message(STATUS "Swift bindings: this host builds no Swift game module, so the fixtures and "
                   "the suites that load them are not registered")
    return()
endif()

# --- The reload fixture: three generations of one Swift module -------------------------------------
#
# Built at BUILD time rather than inside the test, for the reason the taxonomy gives: an integration
# case has a one-second CPU budget and compiling Swift does not fit in it. src/abi/tests/ builds its
# C modules the same way and for the same reason.
#
# Three generations from two source directories: 0 and 2 are the same source (schema 1), so that
# reloading 1 -> 2 is a DOWNGRADE and exercises the schema check from the Swift side. Each gets its
# own file AND its own Swift `-module-name`, which the spike measured to be necessary and which the
# loader cannot check for itself.
# The Swift configuration follows the engine's, so that `just test-all --profile release` exercises
# `swiftc -O` and not only `-Onone`. M4's hot-reload spike ran its whole matrix at both and diffed
# the verdicts — they were identical — and the only way that stays true is if both are still built.
if(CMAKE_BUILD_TYPE STREQUAL "Profile" OR CMAKE_BUILD_TYPE STREQUAL "Shipping")
    set(CY_SWIFT_CONFIGURATION release)
else()
    set(CY_SWIFT_CONFIGURATION debug)
endif()

set(CY_SWIFT_MODULE_DIR "${CMAKE_CURRENT_BINARY_DIR}/modules")
set(CY_SWIFT_MODULE_WORK "${CMAKE_CURRENT_BINARY_DIR}/module-build")
set(CY_SWIFT_MODULE_G0 "${CY_SWIFT_MODULE_DIR}/libCyGame_g0.so")
set(CY_SWIFT_MODULE_G1 "${CY_SWIFT_MODULE_DIR}/libCyGame_g1.so")
set(CY_SWIFT_MODULE_G2 "${CY_SWIFT_MODULE_DIR}/libCyGame_g2.so")

# A GLOB, AND THE ONE PLACE THE RULE AGAINST THEM DOES NOT APPLY. `build-system-and-platforms`
# forbids globbed *target sources*, because a file that silently joins or leaves a compilation is a
# build nobody can read. This is not a target's source list: SwiftPM decides what to compile, and
# these two lists are only the DEPENDS of the custom command that invokes it — a change to any file
# SwiftPM compiles must re-run the driver, and a list written by hand would go stale the first time
# somebody added a file to CyberdyneKit and wondered why the fixture was still last week's.
# src/core/reflect/ globs the reflection generator's own sources for exactly this reason and says
# so.
#
# EVERY FILE UNDER Sources/, NOT ONLY THE SWIFT ONES. SwiftPM also compiles the CyberdyneABI C
# target — shim.c, include/module.modulemap and the cy_abi.h copy — and a glob of `*.swift` left
# them out, so `#error` appended to shim.c rebuilt nothing here while a fresh build failed (M11.d
# task 9.8). The driver copies only a generation's `*.swift`, so the fixture globs stay as they are.
# tools/roadmap/incremental.toml declares this edge under `[[edge]]`, pinned by a digest of this
# file: change what it reads and re-read that entry.
file(GLOB CY_SWIFT_FIXTURE_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/reload/v1/*.swift"
     "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/reload/v2/*.swift")
file(GLOB_RECURSE CY_SWIFT_PACKAGE_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/Sources/*")

add_custom_command(
    OUTPUT "${CY_SWIFT_MODULE_G0}" "${CY_SWIFT_MODULE_G1}" "${CY_SWIFT_MODULE_G2}"
    COMMAND "${Python3_EXECUTABLE}" "${CY_SWIFT_DRIVER}"
            --work "${CY_SWIFT_MODULE_WORK}" --out "${CY_SWIFT_MODULE_DIR}"
            --configuration "${CY_SWIFT_CONFIGURATION}" --index-store
            --generation "0=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/reload/v1"
            --generation "1=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/reload/v2"
            --generation "2=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/reload/v1"
    DEPENDS "${CY_SWIFT_DRIVER}" "${CMAKE_CURRENT_SOURCE_DIR}/Package.swift"
            ${CY_SWIFT_FIXTURE_SOURCES} ${CY_SWIFT_PACKAGE_SOURCES}
    COMMENT "Building three generations of the Swift reload fixture"
    VERBATIM)

add_custom_target(cy_swift_reload_fixture ALL
                  DEPENDS "${CY_SWIFT_MODULE_G0}" "${CY_SWIFT_MODULE_G1}" "${CY_SWIFT_MODULE_G2}")

# Standard tooling over a real game package (`swift-scripting`, "CyberdyneKit package"): the reload
# fixture's generated package is a game that depends on CyberdyneKit by path, and the build above
# has compiled it with SwiftPM. SourceKit-LSP — what VS Code's Swift extension speaks — must resolve
# the `Behaviour` its class inherits to CyberdyneKit's source; and on macOS Xcode's own build system
# must build the same package. The generation the manifest names last is generation 2. The fixture
# is built with `--index-store`, because SwiftPM writes no index for a release build otherwise and
# a 6.0 server navigates from that index (the `profile` and `release` profiles build it release).
add_test(NAME integration.swift_sourcekit_lsp
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_sourcekit_lsp.py"
                 --package "${CY_SWIFT_MODULE_WORK}" --kit "${CMAKE_CURRENT_SOURCE_DIR}"
                 --configuration "${CY_SWIFT_CONFIGURATION}")
set_tests_properties(integration.swift_sourcekit_lsp PROPERTIES LABELS "integration" TIMEOUT 600)
if(APPLE)
    find_program(CY_XCODEBUILD xcodebuild)
    if(NOT CY_XCODEBUILD)
        message(FATAL_ERROR "Swift bindings: a macOS host with a Swift toolchain has no xcodebuild")
    endif()
    add_test(NAME integration.swift_xcodebuild
             COMMAND "${CY_XCODEBUILD}" -scheme CyGame_g2 -destination "generic/platform=macOS"
                     -derivedDataPath "${CMAKE_CURRENT_BINARY_DIR}/xcodebuild"
                     -skipMacroValidation -skipPackagePluginValidation
                     CODE_SIGNING_ALLOWED=NO build
             WORKING_DIRECTORY "${CY_SWIFT_MODULE_WORK}")
    set_tests_properties(integration.swift_xcodebuild PROPERTIES LABELS "integration" TIMEOUT 1500)
endif()

# The DEPENDS above, read back out of the graph Ninja really has: every file under Sources/ must be
# an input of the module, or a change to it rebuilds nothing. Ninja only, because `-t inputs` is
# Ninja's.
if(CMAKE_GENERATOR STREQUAL "Ninja")
    add_test(NAME integration.swift_module_depends
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_module_depends.py"
                     --ninja "${CMAKE_MAKE_PROGRAM}" --build-dir "${CMAKE_BINARY_DIR}"
                     --output "${CY_SWIFT_MODULE_G0}" --package "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(integration.swift_module_depends
                         PROPERTIES LABELS "integration" TIMEOUT 300)
endif()

if(CY_BUILD_TESTS)
    # The taxonomy's budget and timeout live in tests/CMakeLists.txt and are read back out of it
    # rather than restated here — the same thing src/abi/tests/ does, for the same reason: a budget
    # copied into a second file drifts. This directory is added after tests/, so the values are
    # already there and no deferral is needed.
    get_directory_property(cy_swift_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(cy_swift_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    if(NOT cy_swift_budget OR NOT cy_swift_timeout)
        message(FATAL_ERROR
            "bindings/swift: the 'integration' entry of the test taxonomy could not be read from "
            "tests/CMakeLists.txt. If the budget variables were renamed, declare this suite from "
            "tests/integration/ instead.")
    endif()
    set(CY_TEST_BUDGET_integration "${cy_swift_budget}")
    set(CY_TEST_TIMEOUT_integration "${cy_swift_timeout}")

    cy_add_test(
        NAME swift_reload
        KIND integration
        SOURCES tests/test_swift_reload.cpp
        DEPENDENCIES cy::abi
        DEFINITIONS
            "CY_SWIFT_MODULE_G0=\"${CY_SWIFT_MODULE_G0}\""
            "CY_SWIFT_MODULE_G1=\"${CY_SWIFT_MODULE_G1}\""
            "CY_SWIFT_MODULE_G2=\"${CY_SWIFT_MODULE_G2}\"")
    add_dependencies(cy_test_integration_swift_reload cy_swift_reload_fixture)

    # ISSUE #35: A SWIFT GAME DRIVES THE ENGINE'S GLOBAL ILLUMINATION, through CyberdyneKit alone, over
    # a real `IlluminationSystem` behind the ABI 1.9 adapter. One generation, built at build time
    # for the reason the reload fixture is.
    set(CY_SWIFT_ILLUMINATION_DIR "${CMAKE_CURRENT_BINARY_DIR}/illumination")
    set(CY_SWIFT_ILLUMINATION_MODULE "${CY_SWIFT_ILLUMINATION_DIR}/libCyGame_g0.so")
    file(GLOB CY_SWIFT_ILLUMINATION_SOURCES CONFIGURE_DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/illumination/*.swift")
    add_custom_command(
        OUTPUT "${CY_SWIFT_ILLUMINATION_MODULE}"
        COMMAND "${Python3_EXECUTABLE}" "${CY_SWIFT_DRIVER}"
                --work "${CMAKE_CURRENT_BINARY_DIR}/illumination-build"
                --out "${CY_SWIFT_ILLUMINATION_DIR}"
                --configuration "${CY_SWIFT_CONFIGURATION}"
                --generation "0=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/illumination"
        DEPENDS "${CY_SWIFT_DRIVER}" "${CMAKE_CURRENT_SOURCE_DIR}/Package.swift"
                ${CY_SWIFT_ILLUMINATION_SOURCES} ${CY_SWIFT_PACKAGE_SOURCES}
        COMMENT "Building the Swift illumination fixture"
        VERBATIM)
    add_custom_target(cy_swift_illumination_fixture ALL
                      DEPENDS "${CY_SWIFT_ILLUMINATION_MODULE}")
    cy_add_test(
        NAME swift_illumination
        KIND integration
        SOURCES tests/test_swift_illumination.cpp
        DEPENDENCIES cy::abi cy::game-backend-illumination cy::ecs
        DEFINITIONS "CY_SWIFT_ILLUMINATION_MODULE=\"${CY_SWIFT_ILLUMINATION_MODULE}\"")
    target_include_directories(cy_test_integration_swift_illumination
                               PRIVATE "${CMAKE_SOURCE_DIR}/src/rendering/gi/tests")
    add_dependencies(cy_test_integration_swift_illumination cy_swift_illumination_fixture)
    # The editor-hosted runtime's Play binds ABI 1.9 over the GI its viewport is lit by;
    # `integration.editor_window_play_illumination` runs this same module there.
    set_property(GLOBAL PROPERTY CY_SWIFT_ILLUMINATION_MODULE "${CY_SWIFT_ILLUMINATION_MODULE}")

    # ABI 1.22, ONE GAME TWO WAYS. fixtures/exports/ built as the shared library the editor's Play
    # loads (integration.editor_window_behaviour_exports lists its exports and applies an authored
    # override), and as the STATIC ARCHIVE a shipping game links: integration.swift_static links
    # `libCyGame.a` into its executable through the driver's response file and brings the module up
    # with `BehaviourRuntime::load_static` — no library opened. Linux and macOS, where the driver
    # builds modules at all.
    set(CY_SWIFT_EXPORTS_DIR "${CMAKE_CURRENT_BINARY_DIR}/exports")
    set(CY_SWIFT_EXPORTS_MODULE "${CY_SWIFT_EXPORTS_DIR}/libCyGame_g0.so")
    set(CY_SWIFT_EXPORTS_ARCHIVE "${CY_SWIFT_EXPORTS_DIR}/static/libCyGame.a")
    set(CY_SWIFT_EXPORTS_LINK "${CY_SWIFT_EXPORTS_DIR}/static/libCyGame.link")
    file(GLOB CY_SWIFT_EXPORTS_SOURCES CONFIGURE_DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/exports/*.swift")
    add_custom_command(
        OUTPUT "${CY_SWIFT_EXPORTS_MODULE}"
        COMMAND "${Python3_EXECUTABLE}" "${CY_SWIFT_DRIVER}"
                --work "${CMAKE_CURRENT_BINARY_DIR}/exports-build"
                --out "${CY_SWIFT_EXPORTS_DIR}"
                --configuration "${CY_SWIFT_CONFIGURATION}"
                --generation "0=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/exports"
        DEPENDS "${CY_SWIFT_DRIVER}" "${CMAKE_CURRENT_SOURCE_DIR}/Package.swift"
                ${CY_SWIFT_EXPORTS_SOURCES} ${CY_SWIFT_PACKAGE_SOURCES}
        COMMENT "Building the Swift exports fixture"
        VERBATIM)
    add_custom_target(cy_swift_exports_fixture ALL DEPENDS "${CY_SWIFT_EXPORTS_MODULE}")
    set_property(GLOBAL PROPERTY CY_SWIFT_EXPORTS_MODULE "${CY_SWIFT_EXPORTS_MODULE}")

    add_custom_command(
        OUTPUT "${CY_SWIFT_EXPORTS_ARCHIVE}" "${CY_SWIFT_EXPORTS_LINK}"
        COMMAND "${Python3_EXECUTABLE}" "${CY_SWIFT_DRIVER}"
                --work "${CMAKE_CURRENT_BINARY_DIR}/exports-static-build"
                --out "${CY_SWIFT_EXPORTS_DIR}/static"
                --configuration "${CY_SWIFT_CONFIGURATION}"
                --static-archive "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/exports"
        DEPENDS "${CY_SWIFT_DRIVER}" "${CMAKE_CURRENT_SOURCE_DIR}/Package.swift"
                ${CY_SWIFT_EXPORTS_SOURCES} ${CY_SWIFT_PACKAGE_SOURCES}
        COMMENT "Building the Swift exports fixture as a static archive"
        VERBATIM)
    add_custom_target(cy_swift_exports_archive ALL
                      DEPENDS "${CY_SWIFT_EXPORTS_ARCHIVE}" "${CY_SWIFT_EXPORTS_LINK}")
    cy_add_test(
        NAME swift_static
        KIND integration
        SOURCES tests/test_swift_static.cpp
        DEPENDENCIES cy::abi cy::ecs)
    add_dependencies(cy_test_integration_swift_static cy_swift_exports_archive)
    # The response file names the archive and every runtime input the link needs (see
    # `link_flags` in tools/cy_swift_module.py); LINK_DEPENDS relinks when either changes.
    target_link_options(cy_test_integration_swift_static PRIVATE "@${CY_SWIFT_EXPORTS_LINK}")
    set_property(TARGET cy_test_integration_swift_static APPEND PROPERTY
                 LINK_DEPENDS "${CY_SWIFT_EXPORTS_ARCHIVE}" "${CY_SWIFT_EXPORTS_LINK}")
endif()
