// SPDX-License-Identifier: MIT
// unit.crowd_watch — when a thread leaves crowded fast cores, and when it comes back.

#include <cy/test/test.h>

#include "crowd_watch.h"

using cy::Nanoseconds;
using cy::cores::CrowdMove;
using cy::cores::CrowdWatch;

namespace {

constexpr Nanoseconds kQuarter = CrowdWatch::kBetweenLooks;
constexpr Nanoseconds kSecond = CrowdWatch::kSecond;

/// A watch and the thread it watches, which waits for `part` hundredths of the time.
struct Watched {
    CrowdWatch watch;
    Nanoseconds now = 0;
    Nanoseconds waited = 0;

    CrowdMove after(Nanoseconds passed, Nanoseconds part) {
        now += passed;
        waited += passed * part / 100;
        CY_CHECK(watch.due(now));
        return watch.look(now, waited);
    }
};

}  // namespace

CY_TEST_CASE("a thread that hardly waits stays") {
    Watched thread;
    for (int look = 0; look < 40; ++look) {
        CY_CHECK(thread.after(kQuarter, 9) == CrowdMove::Stay);
        CY_CHECK_FALSE(thread.watch.due(thread.now + kQuarter - 1));
    }
}

CY_TEST_CASE("what a thread waited before it was watched is not a crowd") {
    CrowdWatch watch;
    CY_CHECK(watch.look(kSecond, 50 * kSecond) == CrowdMove::Stay);
    CY_CHECK(watch.look(kSecond + kQuarter, 50 * kSecond) == CrowdMove::Stay);
}

CY_TEST_CASE("where waiting is not known the thread stays") {
    CrowdWatch watch;
    CY_CHECK(watch.look(0, -1) == CrowdMove::Stay);
    CY_CHECK(watch.look(kQuarter, -1) == CrowdMove::Stay);
}

CY_TEST_CASE("a crowd is left, and for longer each time it is still there") {
    Watched thread;
    CY_CHECK(thread.after(0, 0) == CrowdMove::Stay);
    for (const Nanoseconds away : {10, 20, 40, 80, 160, 160}) {
        CY_CHECK(thread.after(kQuarter, 44) == CrowdMove::StepAside);
        CY_CHECK_FALSE(thread.watch.due(thread.now + (away * kSecond) - 1));
        CY_CHECK(thread.after(away * kSecond, 44) == CrowdMove::StepBack);
    }
}

CY_TEST_CASE("after a long quiet stay the next crowd is as the first") {
    Watched thread;
    CY_CHECK(thread.after(0, 0) == CrowdMove::Stay);
    CY_CHECK(thread.after(kQuarter, 44) == CrowdMove::StepAside);
    CY_CHECK(thread.after(10 * kSecond, 0) == CrowdMove::StepBack);
    for (int look = 0; look < 240; ++look) {
        CY_CHECK(thread.after(kQuarter, 0) == CrowdMove::Stay);
    }
    CY_CHECK(thread.after(kQuarter, 44) == CrowdMove::StepAside);
    CY_CHECK(thread.after(10 * kSecond, 0) == CrowdMove::StepBack);
}
