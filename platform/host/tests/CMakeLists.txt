# platform/host/tests/ — which cores are the fast ones, and what is done with them.
#
# Deferred to the end of the top-level directory's processing, as platform/desktop-sdl3/tests/ is and
# for its reason: the taxonomy is declared by tests/, which is added after this directory.
#
#   core_classes       `unit`: the kernel's lists and the choice, over machines written out by hand.
#   crowd_watch        `unit`: when crowded fast cores are left, and when the thread comes back.
#   thread_placement   `integration`: Linux's facts from a sysfs made of files, and a real thread
#                      placed. The placement cases need a hybrid processor and SKIP, saying so,
#                      without one.

set_property(GLOBAL PROPERTY CY_HOST_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set_property(GLOBAL PROPERTY CY_HOST_TESTS_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")

function(cy_host_declare_tests)
    get_property(directory GLOBAL PROPERTY CY_HOST_TESTS_DIR)
    get_property(scratch GLOBAL PROPERTY CY_HOST_TESTS_BINARY_DIR)
    foreach(kind IN ITEMS unit integration)
        foreach(limit IN ITEMS BUDGET TIMEOUT)
            get_directory_property(CY_TEST_${limit}_${kind} DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                                   DEFINITION CY_TEST_${limit}_${kind})
        endforeach()
    endforeach()

    cy_add_test(
        NAME core_classes
        KIND unit
        SOURCES "${directory}/test_core_classes.cpp"
        DEPENDENCIES cy::core-platform)

    cy_add_test(
        NAME crowd_watch
        KIND unit
        SOURCES "${directory}/test_crowd_watch.cpp"
        DEPENDENCIES cy::core-base)
    target_include_directories(cy_test_unit_crowd_watch PRIVATE "${directory}/../src")

    set(placement_sources "${directory}/test_thread_placement.cpp")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND placement_sources "${directory}/test_linux_facts.cpp"
                                      "${directory}/test_linux_threads.cpp")
    endif()
    cy_add_test(
        NAME thread_placement
        KIND integration
        SOURCES ${placement_sources}
        DEPENDENCIES cy::platform-host cy::core-jobs
        DEFINITIONS "CY_TEST_SCRATCH=\"${scratch}\"")
    # The Linux reader takes its roots, which is not something the module offers.
    target_include_directories(cy_test_integration_thread_placement
                               PRIVATE "${directory}/../src/cores")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_host_declare_tests)
