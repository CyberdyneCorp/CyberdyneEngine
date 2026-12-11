// SPDX-License-Identifier: MIT
// Must compile: the dependency's own warning is inside a system header.
#include <fixture_dependency.h>

int fixture_entry(int value) {
    return fixture_dependency_twice(value);
}
