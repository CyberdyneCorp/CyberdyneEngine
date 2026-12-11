// SPDX-License-Identifier: MIT
// Must compile: the same expansion, bracketed by the engine's scoped suppression.
#include "warning_scope.h"

int fixture_entry(int zone) {
    {
        FIXTURE_ZONE(zone);
    }
    return zone;
}
