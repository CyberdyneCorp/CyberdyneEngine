// SPDX-License-Identifier: MIT
// The calling thread's CPU clock. A file of its own because Windows needs its system header.

#include <cy/core/jobs/types.h>

#if defined(_WIN32)
#    define NOMINMAX
#    define WIN32_LEAN_AND_MEAN
#    include <windows.h>
#else
#    include <ctime>
#endif

namespace cy::jobs {

#if defined(_WIN32)

namespace {

/// Nanoseconds in one of `QueryThreadCycleTime`'s cycles, or 0 when it cannot be measured.
/// `GetThreadTimes` would need no conversion but moves in steps of about 16 ms.
///
/// The smallest of several short spins: being descheduled during a spin makes a cycle look longer,
/// never shorter.
f64 measure_ns_per_cycle() noexcept {
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
        return 0.0;
    }
    f64 best = 0.0;
    for (int attempt = 0; attempt < 5; ++attempt) {
        LARGE_INTEGER from{};
        LARGE_INTEGER to{};
        ULONG64 first = 0;
        ULONG64 last = 0;
        if (!QueryPerformanceCounter(&from) || !QueryThreadCycleTime(GetCurrentThread(), &first)) {
            return 0.0;
        }
        do {
            QueryPerformanceCounter(&to);
        } while ((to.QuadPart - from.QuadPart) * 500 < frequency.QuadPart);  // 2 ms
        if (!QueryThreadCycleTime(GetCurrentThread(), &last) || last <= first) {
            return 0.0;
        }
        const f64 ns = static_cast<f64>(to.QuadPart - from.QuadPart) * 1e9 /
                       static_cast<f64>(frequency.QuadPart);
        const f64 ratio = ns / static_cast<f64>(last - first);
        best = best == 0.0 || ratio < best ? ratio : best;
    }
    return best;
}

}  // namespace

i64 thread_cpu_now_ns() noexcept {
    static const f64 ns_per_cycle = measure_ns_per_cycle();
    ULONG64 cycles = 0;
    if (ns_per_cycle <= 0.0 || !QueryThreadCycleTime(GetCurrentThread(), &cycles)) {
        return monotonic_now_ns();
    }
    return static_cast<i64>(static_cast<f64>(cycles) * ns_per_cycle);
}

#else

i64 thread_cpu_now_ns() noexcept {
#    if defined(CLOCK_THREAD_CPUTIME_ID)
    timespec now{};
    if (::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now) == 0) {
        return (static_cast<i64>(now.tv_sec) * 1'000'000'000) + static_cast<i64>(now.tv_nsec);
    }
#    endif
    return monotonic_now_ns();
}

#endif

}  // namespace cy::jobs
