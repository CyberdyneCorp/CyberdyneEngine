# src/core/attribution/ — layer 0: the third-party licences of the running program.
#
# Governed by `thirdparty-dependencies` ("Attribution"). The library is a list and a reader; what is
# in the list is generated per executable by cy_ships() (cmake/shipping.cmake). Its suite is
# tools/ship/tests/, where there are executables that ship.
cy_add_module(
    NAME cy_core_attribution
    LAYER core
    ALIAS cy::core-attribution
    TYPE STATIC
    SOURCES
        src/notices.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::core-base cy::core-memory)
