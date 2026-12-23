// SPDX-License-Identifier: MIT
// The sky run's push modes (`sky_run.h`): `unit.world_sky_run`.
#include <cy/test/test.h>

#include "../sky_run.h"

using cy::sample::world::is_background_run;
using cy::sample::world::kRunCloudSky;
using cy::sample::world::kRunEmissive;
using cy::sample::world::kRunLinearCloudSky;
using cy::sample::world::kRunLit;
using cy::sample::world::marches_clouds;
using cy::sample::world::sky_run_mode;

CY_TEST_CASE("sky run: the cloud sky is background like the plain dome") {
    // The regression: detailed ocean views projected only the plain dome to the clear plane, so
    // with --gpu-clouds the cloud dome kept its depth, hid the sea beyond its radius and was
    // clipped from the reflection.
    CY_CHECK(is_background_run(sky_run_mode(false, false)));
    CY_CHECK(is_background_run(sky_run_mode(true, false)));
    CY_CHECK(is_background_run(sky_run_mode(true, true)));
    CY_CHECK(is_background_run(kRunEmissive));
    CY_CHECK(!is_background_run(kRunLit));
}

CY_TEST_CASE("sky run: the showcase's linear sky has its own mode") {
    // The linear choice travels in the mode, not in ambient[3], which the dive owns.
    CY_CHECK(sky_run_mode(false, true) == kRunEmissive);
    CY_CHECK(sky_run_mode(true, false) == kRunCloudSky);
    CY_CHECK(sky_run_mode(true, true) == kRunLinearCloudSky);
    // The shader's thresholds: > 1.5 marches clouds, > 2.5 skips the display curve.
    CY_CHECK(kRunCloudSky > 1.5F);
    CY_CHECK(kRunCloudSky < 2.5F);
    CY_CHECK(kRunLinearCloudSky > 2.5F);
    CY_CHECK(kRunEmissive > 0.5F);
    CY_CHECK(kRunEmissive < 1.5F);
    CY_CHECK(marches_clouds(kRunCloudSky));
    CY_CHECK(marches_clouds(kRunLinearCloudSky));
    CY_CHECK(!marches_clouds(kRunEmissive));
    CY_CHECK(!marches_clouds(kRunLit));
}
