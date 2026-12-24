// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_THREAD_TIME_H
#define CY_SAMPLE_THIRD_PERSON_THREAD_TIME_H
// thread_time.h — what the calling thread did with its time, beside what the clock says. A slow
// frame whose thread ran no longer than usual was the machine's, not the game's.

#include <cy/core/base/types.h>

namespace sample::tps {

struct ThreadTime {
    /// Milliseconds this thread has run on a core.
    cy::f64 ran_ms = 0.0;
    /// Milliseconds it was ready to run and other threads had the cores. Zero off Linux.
    cy::f64 queued_ms = 0.0;
};

[[nodiscard]] ThreadTime thread_time() noexcept;

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_THREAD_TIME_H
