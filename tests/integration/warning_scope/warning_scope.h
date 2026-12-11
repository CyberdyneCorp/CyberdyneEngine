// SPDX-License-Identifier: MIT
// The engine side of the suppression mechanism, in the shape cy/test/test.h uses for doctest's
// `__COUNTER__` under clang 22: a BEGIN/END pair that brackets exactly one dependency macro's
// expansion, defined only for compilers that know the warning, and empty everywhere else.
#pragma once

#include <fixture_dependency.h>

#if defined(__clang__)
#    if defined(__has_warning)
#        if __has_warning("-Wshadow")
#            define FIXTURE_ZONE_BEGIN \
                _Pragma("clang diagnostic push") _Pragma("clang diagnostic ignored \"-Wshadow\"")
#            define FIXTURE_ZONE_END _Pragma("clang diagnostic pop")
#        endif
#    endif
#elif defined(__GNUC__)
#    define FIXTURE_ZONE_BEGIN \
        _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Wshadow\"")
#    define FIXTURE_ZONE_END _Pragma("GCC diagnostic pop")
#elif defined(_MSC_VER)
#    define FIXTURE_ZONE_BEGIN __pragma(warning(push)) __pragma(warning(disable : 4456 4457))
#    define FIXTURE_ZONE_END __pragma(warning(pop))
#endif
#ifndef FIXTURE_ZONE_BEGIN
#    define FIXTURE_ZONE_BEGIN
#    define FIXTURE_ZONE_END
#endif

// The caller's own `;` after FIXTURE_ZONE(...) is an empty statement after the bracket closes.
#define FIXTURE_ZONE(name)                            \
    FIXTURE_ZONE_BEGIN FIXTURE_DEPENDENCY_ZONE(name); \
    FIXTURE_ZONE_END
