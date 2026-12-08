# src/game_backend/net_lockstep/ — the RTS's lockstep session played online, and the adapter behind
# ABI 1.19's `net_match_*`. Issue #82, online lockstep.
#
# A MODULE OF ITS OWN because it links cy::networking, which `-D CY_NETWORKING=OFF` removes: a host
# that plays offline links the lockstep adapter alone, and the ABI's 1.19 entries answer
# UNAVAILABLE in it, which is what offline means.
cy_add_module(
    NAME cy_game_backend_net_lockstep
    LAYER abi
    ALIAS cy::game-backend-net-lockstep
    TYPE STATIC
    SOURCES src/online_lockstep.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::abi cy::game-backend-lockstep cy::networking)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cy_game_backend_net_lockstep PRIVATE -ffp-contract=off)
elseif(MSVC)
    target_compile_options(cy_game_backend_net_lockstep PRIVATE /fp:precise)
endif()

if(CY_BUILD_TOOLS)
    # The measurement: bandwidth per peer and turn latency of an online battle on the simulated
    # network, as CSV — over the same harness and battle the suite asserts on.
    cy_add_module(
        NAME cy_net_lockstep_bench
        LAYER tools
        TYPE EXECUTABLE
        SOURCES tools/net_lockstep_bench.cpp tools/online_battle.cpp
        PRIVATE_DEPENDENCIES cy::game-backend-net-lockstep cy::navigation)
    target_include_directories(cy_net_lockstep_bench
                               PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tools"
                                       "${CMAKE_SOURCE_DIR}/src/networking/tools")
endif()

if(CY_BUILD_TESTS)
    set_property(GLOBAL PROPERTY CY_GAME_BACKEND_NET_LOCKSTEP_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    function(cy_game_backend_net_lockstep_declare_tests)
        get_property(dir GLOBAL PROPERTY CY_GAME_BACKEND_NET_LOCKSTEP_DIR)
        foreach(kind integration determinism)
            get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                                   DEFINITION CY_TEST_BUDGET_${kind})
            get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                                   DEFINITION CY_TEST_TIMEOUT_${kind})
            set(CY_TEST_BUDGET_${kind} "${budget}")
            set(CY_TEST_TIMEOUT_${kind} "${timeout}")
        endforeach()
        # integration: the wire, the dealing, the descent, the AI seat and the ABI, over short runs.
        # determinism: battles as long as battles are — a minute on two and four peers, a drop and
        # a replay — whose cost is the battle's length, which is that tier's definition.
        cy_add_test(
            NAME game_backend_net_lockstep
            KIND integration
            SOURCES "${dir}/tests/test_online_lockstep.cpp" "${dir}/tools/online_battle.cpp"
            DEPENDENCIES cy::game-backend-net-lockstep cy::navigation)
        cy_add_test(
            NAME game_backend_net_lockstep
            KIND determinism
            SOURCES "${dir}/tests/test_online_battle.cpp" "${dir}/tools/online_battle.cpp"
            DEPENDENCIES cy::game-backend-net-lockstep cy::navigation)
        foreach(kind integration determinism)
            target_include_directories(cy_test_${kind}_game_backend_net_lockstep
                                       PRIVATE "${dir}/tools" "${CMAKE_SOURCE_DIR}/src/networking/tools")
        endforeach()
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL
                   cy_game_backend_net_lockstep_declare_tests)
endif()
