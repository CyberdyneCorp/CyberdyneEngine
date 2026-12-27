# tools/build/tests/ — the derivation graph's suites. M6 section 7.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines — and the top-level CMakeLists.txt
# adds tests/ *after* tools/, so that function does not exist while this file is read. The
# declaration is therefore deferred to the end of the top-level directory's processing, and the
# taxonomy is read back out of tests/ rather than restated. tools/cook/tests/ and
# tools/import/tests/ do the same, for the same reason.
#
# TWO KINDS, AND THE SPLIT IS NOT ARBITRARY. `unit.build_graph` is the part that touches no
# filesystem: topology, keys, the text formats. Everything else writes real files and destroys
# services under load, which is what the properties are about — a cache that answers the second run,
# a patch interrupted by a process that is killed — and shrinking those to fit a millisecond would
# be testing something smaller than the build.

set_property(GLOBAL PROPERTY CY_BUILD_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_build_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_BUILD_TESTS_DIR)

    foreach(kind IN ITEMS unit integration)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "tools/build/tests: the '${kind}' entry of the test taxonomy could not be read from "
                "tests/CMakeLists.txt. If the budget variables were renamed, this lookup and the "
                "deferral around it should go away — declare the suite from tests/integration/ "
                "instead.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME build_graph
        KIND unit
        SOURCES "${tests_dir}/test_build_graph.cpp"
        DEPENDENCIES cy::build-graph)

    cy_add_test(
        NAME build_service
        KIND integration
        SOURCES "${tests_dir}/test_build_service.cpp"
        DEPENDENCIES cy::build-graph)

    # `build_content` is the real cooks as nodes (M7 task 1.4): it links cy::build-content, which is
    # where the importer and the cook join the graph. Integration for the same reason
    # `build_service` is — it writes a project, imports a glTF and rebuilds it. M11.e adds the
    # lightmap bake as a node over an import node's bundle; issue #28 adds the navmesh producer over a
    # saved navigation bake; the `package` producer (M11.e) packages a cook per level and trims it.
    cy_add_test(
        NAME build_content
        KIND integration
        SOURCES "${tests_dir}/test_build_content.cpp" "${tests_dir}/test_build_lightmap.cpp"
                "${tests_dir}/test_navmesh_producer.cpp" "${tests_dir}/test_package_producer.cpp"
        DEPENDENCIES cy::build-graph cy::build-content cy::rendering-lightmap-bake cy::navigation-recast
                     cy::shader cy::core-jobs)
    # The lightmap cases read a description through the producer's own parser and bake it outside
    # the graph, as `cy_build lightmap` does: `lightmap_producer.h` is private to src/.
    target_include_directories(cy_test_integration_build_content PRIVATE "${tests_dir}/../src")
    # `data/editor_level/` is a level as the editor writes it: the Rust side compares its own output
    # against the same files (`the_bake_is_of_the_authored_world.rs`).
    target_compile_definitions(cy_test_integration_build_content
                               PRIVATE CY_BUILD_TEST_DATA="${tests_dir}/data")

    # `build_animation` is the `animation` producer (issue #76): four FBX imports and one character
    # node over their bundles. Only with CY_ANIMATION, where the producer is registered. The FBX
    # documents are the importer's own clip-suite builders, shared rather than copied.
    if(CY_ANIMATION)
        cy_add_test(
            NAME build_animation
            KIND integration
            SOURCES "${tests_dir}/test_animation_producer.cpp"
            DEPENDENCIES cy::build-graph cy::build-content cy::animation-assets cy::import)
        target_include_directories(cy_test_integration_build_animation
                                   PRIVATE "${CMAKE_SOURCE_DIR}/tools/import/tests")
    endif()

    # `build_patch` exercises the hard-interrupt property of `Installation::apply` by forking a
    # child process and killing it at each patch stage. `fork` with no `exec` is POSIX-only: the
    # child inherits the fixture exactly as the parent has it, which is what makes this an
    # interruption of THIS application rather than of a similar one. Windows has no `fork`, so the
    # suite is registered only on POSIX hosts. The rollback path is still covered on every host by
    # the soft-interrupt case in `Installation::apply` itself, which returns at each stage rather
    # than crashing — the loss is coverage of the "no destructor runs" property, not of rollback.
    # `unit.build_symbols` — M11.d task 7.5. `tools/build/symbols.py` splits a shipping binary's
    # symbols into an archive keyed by build identity, and this is every refusal it makes, each on a
    # probe built to deserve it. The configured SHIPPING flags are handed in, because a shipping
    # configuration compiled without debug information has nothing to archive — which is what
    # cmake/profiles.cmake's Shipping row did until this test existed.
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        # And one of this tree's own programs, whose debug information is compressed when the linker
        # can, and in the format its readers know (cmake/profiles.cmake).
        set(symbols_compressed "")
        if(CY_LINKER_COMPRESSES_DEBUG_${CY_DEBUG_COMPRESSION}
           AND NOT CMAKE_BUILD_TYPE STREQUAL "Shipping" AND TARGET cy_build)
            # Several sanitizers are one value with commas in it, which $<BOOL:> takes for arguments.
            set(symbols_format zstd)
            if(CY_SANITIZE)
                set(symbols_format zlib)
            endif()
            set(symbols_compressed --compressed "$<TARGET_FILE:cy_build>" --format
                                   ${symbols_format})
        endif()
        add_test(NAME unit.build_symbols
                 COMMAND "${Python3_EXECUTABLE}" "${tests_dir}/../test_symbols.py"
                         --flags "${CMAKE_CXX_FLAGS_SHIPPING}"
                         --compiler-id "${CMAKE_CXX_COMPILER_ID}" ${symbols_compressed})
        set_tests_properties(unit.build_symbols PROPERTIES LABELS "unit"
                             TIMEOUT "${CY_TEST_TIMEOUT_unit}")
        # `integration.build_lightmap_cli` — `cy_build lightmap`, the editor's bake command, over a
        # quad the real `cy_import_cli` cooked into a project: progress lines in stage order, the
        # cooked lightmap written, and a `cancel` on stdin stopping the bake with nothing written.
        if(TARGET cy_import_cli AND TARGET cy_build)
            add_test(NAME integration.build_lightmap_cli
                     COMMAND "${Python3_EXECUTABLE}" "${tests_dir}/test_lightmap_cli.py"
                             --cy-build $<TARGET_FILE:cy_build>
                             --cy-import $<TARGET_FILE:cy_import_cli>)
            set_tests_properties(integration.build_lightmap_cli PROPERTIES LABELS "integration"
                                 TIMEOUT "${CY_TEST_TIMEOUT_integration}")
        endif()
    endif()

    if(NOT WIN32)
        cy_add_test(
            NAME build_patch
            KIND integration
            SOURCES "${tests_dir}/test_build_patch.cpp"
            DEPENDENCIES cy::build-graph)
    endif()
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_build_declare_tests)
