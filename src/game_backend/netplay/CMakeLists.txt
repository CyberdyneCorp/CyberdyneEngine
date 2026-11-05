# src/game_backend/netplay/ — online play for an action game, and the adapter behind ABI 1.19's
# `net_*` entries. Issue #82.
#
# A MODULE OF ITS OWN because it links CyberNet, which `-D CY_NETWORKING=OFF` removes: a build
# without networking has no session to bind, and every `net_*` entry answers UNAVAILABLE. The
# session moves character controllers on the physics server, so the module also names
# cy::servers-physics through cy::game-backend's character adapter; nothing below it names it back.
cy_add_module(
    NAME cy_game_backend_netplay
    LAYER abi
    ALIAS cy::game-backend-netplay
    TYPE STATIC
    SOURCES
        src/netplay_avatar.cpp
        src/netplay_session.cpp
        src/netplay_server.cpp
        src/netplay_client.cpp
        src/netplay_backend.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::abi cy::game-backend cy::networking cy::servers-physics)

# The character step is the prediction: the client replays exactly what the server applied, so the
# arithmetic must not contract differently between the two ends' builds.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cy_game_backend_netplay PRIVATE -ffp-contract=off)
elseif(MSVC)
    target_compile_options(cy_game_backend_netplay PRIVATE /fp:precise)
endif()

if(CY_BUILD_TESTS)
    set_property(GLOBAL PROPERTY CY_GAME_BACKEND_NETPLAY_TESTS_DIR
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    function(cy_game_backend_netplay_declare_tests)
        # The suite plays on Jolt, as the samples do; a build without physics has no suite.
        if(NOT TARGET cy::physics-jolt)
            return()
        endif()
        get_property(tests_dir GLOBAL PROPERTY CY_GAME_BACKEND_NETPLAY_TESTS_DIR)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_integration)
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_integration)
        set(CY_TEST_BUDGET_integration "${budget}")
        set(CY_TEST_TIMEOUT_integration "${timeout}")
        cy_add_test(
            NAME game_backend_netplay
            KIND integration
            SOURCES "${tests_dir}/test_netplay_session.cpp" "${tests_dir}/test_netplay_wire.cpp"
                    "${tests_dir}/test_netplay_backend.cpp"
            DEPENDENCIES cy::game-backend-netplay cy::physics-jolt)
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_game_backend_netplay_declare_tests)
endif()
