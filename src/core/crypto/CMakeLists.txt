# src/core/crypto/ — layer 0: `core/crypto`. SHA-256, HMAC, HKDF, AES-256-GCM and a CSPRNG.
#
# Governed by `core-assets-and-io` ("Compression and cryptography"). BLAKE3 is the fifth primitive
# that requirement lists, and it stays where content addressing needs it, in src/core/assets/.
#
# THE DEPENDENCIES, AND WHY EACH IS WHERE IT IS.
#   cy::core-base      public   Expected, Status, the fixed-width types.
#   cy::core-memory    public   Span appears in every signature.
#   cy::dep::mbedtls   private  included by src/crypto.cpp and by nothing else in the engine, so the
#                               library is replaced by rewriting that one file.
cy_add_module(
    NAME cy_core_crypto
    LAYER core
    ALIAS cy::core-crypto
    TYPE STATIC
    SOURCES
        src/crypto.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-memory
    PRIVATE_DEPENDENCIES cy::dep::mbedtls)

if(CY_BUILD_TESTS)
    add_subdirectory(tests)
endif()
