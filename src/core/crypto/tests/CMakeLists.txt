# src/core/crypto/tests/ — `core/crypto` against published known-answer vectors.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines after src/ is read, so the
# declaration is deferred exactly as src/core/config/tests/ and src/core/assets/tests/ defer theirs.
# Sources are absolute, because the deferred call runs in the top-level directory's scope.

set_property(GLOBAL PROPERTY CY_CRYPTO_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_crypto_declare_tests)
    get_property(cy_crypto_tests_dir GLOBAL PROPERTY CY_CRYPTO_TESTS_DIR)

    # The taxonomy is read back from the directory that declares it rather than restated here: a
    # budget copied into a second file is a budget that drifts.
    foreach(kind IN ITEMS unit)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "src/core/crypto/tests: the '${kind}' entry of the test taxonomy could not be read "
                "from tests/CMakeLists.txt.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME crypto
        KIND unit
        SOURCES "${cy_crypto_tests_dir}/test_crypto.cpp"
        DEPENDENCIES cy::core-crypto)
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_crypto_declare_tests)
