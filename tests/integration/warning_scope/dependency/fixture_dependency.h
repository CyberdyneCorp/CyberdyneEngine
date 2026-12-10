// SPDX-License-Identifier: MIT
// A third-party header written under looser rules than the engine's. It is reached through the
// system include path, as cmake/dependencies.cmake makes every fetched dependency.
#pragma once

// A warning INSIDE the header: the inner local shadows the outer one. The system include path
// silences it.
inline int fixture_dependency_twice(int value) {
    int doubled = value * 2;
    {
        int doubled = value + value;  // shadows, inside the dependency
        return doubled;
    }
}

// A warning at the EXPANSION SITE: like a profiler's named-zone macro, it declares a local the
// caller names, and a caller that already has one by that name gets a shadowing warning. The system
// include path does not reach it, because the name is the caller's token and is compiled as the
// caller's code.
#define FIXTURE_DEPENDENCY_ZONE(name) \
    int name = 0;                     \
    (void)name
