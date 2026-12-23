// SPDX-License-Identifier: MIT
// thread_time.cpp — see thread_time.h.

#include "thread_time.h"

#if defined(__linux__)
#    include <cstdio>
#endif

namespace sample::tps {

ThreadTime thread_time() noexcept {
    ThreadTime out;
#if defined(__linux__)
    // "<nanoseconds run> <nanoseconds queued> <times scheduled>".
    std::FILE* file = std::fopen("/proc/thread-self/schedstat", "rb");
    if (file == nullptr) {
        return out;
    }
    char text[96] = {};
    const cy::usize read = std::fread(text, 1, sizeof(text) - 1U, file);
    (void)std::fclose(file);
    unsigned long long ran = 0;
    unsigned long long queued = 0;
    // NOLINTNEXTLINE(cert-err34-c): two of the kernel's own counters, and the count is checked
    if (read > 0 && std::sscanf(text, "%llu %llu", &ran, &queued) == 2) {
        out.ran_ms = static_cast<cy::f64>(ran) * 1e-6;
        out.queued_ms = static_cast<cy::f64>(queued) * 1e-6;
    }
#endif
    return out;
}

}  // namespace sample::tps
