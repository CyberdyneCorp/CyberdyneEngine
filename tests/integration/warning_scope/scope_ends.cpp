// SPDX-License-Identifier: MIT
// Must NOT compile: the suppression ends with the expansion, so the engine's own shadowing local a
// line later still fails the build under the project's flags.
#include "warning_scope.h"

int fixture_entry(int zone) {
    if (zone < 0) {
        return zone;
    }
    {
        FIXTURE_ZONE(zone);
        {
            int zone = 2;
            return zone;
        }
    }
}
