# platform/host/ — layer 3: the desktop host's frame loop, and where its main thread runs.
#
# Task 3.4.3, design.md §3. The runtime exposes tick(); the `while (running)` is here, so a platform
# that drives frames itself is a different host and not a different runtime.
#
# This target does not depend on cy::runtime and cannot: layer 3 never links layer 5. run_host_loop()
# takes any callable, and the caller — the sample, or a future platform shell — is what binds it to
# Runtime::tick(). Nothing SDL is used, so the loop is the same on a headless run as on a windowed
# one.

#
# The main thread's placement on a hybrid processor's fast cores (thread_placement.h) is one file per
# operating system under src/cores/, as the platform backends' host files are.
set(cy_host_cores "")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND cy_host_cores src/cores/host_cores_linux.cpp src/cores/linux_facts.cpp)
elseif(APPLE)
    list(APPEND cy_host_cores src/cores/host_cores_apple.cpp)
elseif(WIN32)
    list(APPEND cy_host_cores src/cores/host_cores_windows.cpp)
else()
    message(FATAL_ERROR
        "platform/host places threads on Linux, macOS and Windows; this host is "
        "'${CMAKE_SYSTEM_NAME}'. A new one adds a file under src/cores/ and a branch here.")
endif()

cy_add_module(
    NAME cy_platform_host
    LAYER platform
    ALIAS cy::platform-host
    SOURCES src/host_loop.cpp src/thread_placement.cpp ${cy_host_cores}
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-platform)

if(CY_BUILD_TESTS)
    add_subdirectory(tests)
endif()
