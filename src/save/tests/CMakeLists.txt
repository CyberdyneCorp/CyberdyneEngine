# src/save/tests/ — the save module's suites. Section 6 of the M6 tasks.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines — and the top-level CMakeLists.txt
# adds tests/ *after* src/, so that function does not exist while this file is read. The declaration
# is therefore deferred to the end of the top-level directory's processing, by which time the
# taxonomy has been declared; the taxonomy itself is read back out of tests/ rather than restated,
# because a budget copied into a second file is a budget that drifts. src/core/serialize/tests/ and
# every other module with its own suites do the same, for the same reason.
#
# THREE SUITES, AND THE SPLIT IS THE TAXONOMY'S — ABOUT COST, NOT ABOUT SUBJECT.
#
#   save            the model: traits, the overlay, the container, migration, local/remote conflict
#                   resolution, and the diagnostics of a malformed save. A case here is a handful of
#                   records and a few hundred bytes.
#   save_fuzz       the two exhaustive sweeps: a chunk truncated at every length and corrupted at
#                   every byte. A few hundred decodes each, which is three times the unit budget in
#                   the debug profile — so it is here rather than shrunk, because the claim is
#                   "at every truncation" and "at every byte". KIND determinism since M10 task 6.4;
#                   it runs as `determinism.save_fuzz`.
#   save_archive    generations, retention, the journal, compaction and the transactional case that
#                   fails a write at every step. Each case commits several generations and hashes
#                   every chunk in them, which is over the unit budget by design rather than by
#                   accident.
#   save_kill_nine  the exit criterion: a child process SIGKILLed at each phase of a real commit to
#                   a real directory. It forks, so it is not a unit case by construction — and
#                   it is separate from save_archive so that a failure names the criterion.
#                   KIND determinism since M10 task 6.4; it runs as `determinism.save_kill_nine`.
#   save_service    the background writer, and teardown while a write is in flight. It starts a job
#                   system and an async service, forty times over in one case.
#   save_fixture    save-as-fixture: the frozen save in data/play-campaign/, written by an older
#                   build against an older schema, loaded, migrated and played for 600 ticks with
#                   autosaves, compactions and reloads. Over the unit budget by what it is.

set_property(GLOBAL PROPERTY CY_SAVE_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_save_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_SAVE_TESTS_DIR)

    # cy_add_test() reads the taxonomy from variables that tests/CMakeLists.txt sets in its own
    # directory scope, and this function runs in the top-level scope, which is not a child of it.
    foreach(kind IN ITEMS unit integration determinism)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/save/tests: the '${kind}' entry of the test taxonomy could not be read from "
                "tests/CMakeLists.txt. If the budget variables were renamed, this lookup and the "
                "deferral around it should go away — declare the suites from tests/unit/ instead.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME save
        KIND unit
        SOURCES
            "${tests_dir}/test_checkpoint.cpp"
            "${tests_dir}/test_conflict.cpp"
            "${tests_dir}/test_container.cpp"
            "${tests_dir}/test_forbidden.cpp"
            "${tests_dir}/test_inspect.cpp"
            "${tests_dir}/test_overlay.cpp"
            "${tests_dir}/test_traits.cpp"
        # The committed fixture save the inspector cases read: data/inspect-campaign/, written by
        # inspect_fixture.h and held byte-identical to it by a save_archive case.
        DEFINITIONS "CY_SAVE_FIXTURE_DIR=\"${tests_dir}/data\""
        DEPENDENCIES cy::save)

    # KIND determinism, NOT integration, since M10 task 6.4 — and the source stays here, with the
    # module it tests, because that is how every module's suites are declared in this tree.
    # `testing-and-quality` lists "replay and save fuzzing" in the `tests/determinism/` row, and the
    # kind did not exist when this suite was written at M6. The budget goes from 1 s to 10 s with it,
    # which is room these two exhaustive sweeps can use rather than a target to grow into.
    cy_add_test(
        NAME save_fuzz
        KIND determinism
        SOURCES "${tests_dir}/test_fuzz.cpp"
        DEPENDENCIES cy::save)

    cy_add_test(
        NAME save_archive
        KIND integration
        SOURCES "${tests_dir}/test_archive.cpp" "${tests_dir}/test_confidentiality.cpp"
        # Where "the committed inspector fixture is what its generator writes" finds it.
        DEFINITIONS "CY_SAVE_FIXTURE_DIR=\"${tests_dir}/data\""
        DEPENDENCIES cy::save)

    # KIND determinism, NOT integration, since M10 task 6.4. `testing-and-quality`'s row for that
    # suite names "transactional save tests: failure injected after each write phase, with the
    # previous save still valid", and this file is that criterion in its strongest form — a real
    # child process SIGKILLed at each phase of a real commit. The in-process half of the same claim
    # stays in test_archive.cpp beside the archive model it is a property of.
    #
    # The suite uses `fork` + `SIGKILL` + `waitpid` to spawn the child and terminate it precisely
    # at each write phase. Those APIs are POSIX-only; Windows has no `fork` and its `TerminateProcess`
    # does not carry the same phase-guaranteed semantics. The archive-model half in test_archive.cpp
    # still runs on Windows, covering the in-process interruption path.
    if(NOT WIN32)
        cy_add_test(
            NAME save_kill_nine
            KIND determinism
            SOURCES "${tests_dir}/test_kill_nine.cpp"
            DEPENDENCIES cy::save)
    endif()

    cy_add_test(
        NAME save_fixture
        KIND integration
        SOURCES "${tests_dir}/test_save_fixture.cpp"
        # data/play-campaign/: frozen, read and never compared against a generator.
        DEFINITIONS "CY_SAVE_FIXTURE_DIR=\"${tests_dir}/data\""
        DEPENDENCIES cy::save)

    # cy::core-diagnostics is here for one case: "a save leaves a breadcrumb on the thread that
    # writes it" reads the breadcrumb ring back. `cy::save` links it privately, so the headers are
    # not on this target's include path without saying so.
    cy_add_test(
        NAME save_service
        KIND integration
        SOURCES "${tests_dir}/test_service.cpp"
        DEPENDENCIES cy::save cy::core-diagnostics)
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_save_declare_tests)

# The ten forbidden save patterns, static half (`tools/save/check_forbidden.py --static-only`), and
# the checker's own selftest, which plants each pattern in a copy of the tree. Before these ran on
# every build only M11.a's ledger criterion ran them, nightly, and a file split out of the overlay
# (snapshot.cpp, copying the residency flag) left the static check red on main for a night. The
# check reads files and compiles nothing, so `unit`; the selftest copies the save sources once per
# plant, which is seconds rather than milliseconds, so `integration`.
find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME unit.save_forbidden_patterns
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/save/check_forbidden.py"
                     --static-only)
    add_test(NAME integration.save_forbidden_patterns_selftest
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_SOURCE_DIR}/tools/save/check_forbidden_test.py")
    set_tests_properties(unit.save_forbidden_patterns PROPERTIES LABELS "unit" TIMEOUT 60)
    set_tests_properties(integration.save_forbidden_patterns_selftest
                         PROPERTIES LABELS "integration" TIMEOUT 120)
endif()
