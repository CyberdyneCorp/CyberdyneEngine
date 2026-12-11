// SPDX-License-Identifier: MIT
// Must NOT compile: the dependency macro expanded bare warns at this line, system header or not.
#include <fixture_dependency.h>

int fixture_entry(int zone) {
    {
        FIXTURE_DEPENDENCY_ZONE(zone);
    }
    return zone;
}
