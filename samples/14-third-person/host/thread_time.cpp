// SPDX-License-Identifier: MIT
// thread_time.cpp — see thread_time.h.

#include "thread_time.h"

#if defined(__linux__)
#    include <charconv>
#    include <cstdio>
#    include <system_error>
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
    const char* const end = text + read;
    cy::u64 ran = 0;
    cy::u64 queued = 0;
    const auto first = std::from_chars(text, end, ran);
    if (first.ec != std::errc{} || first.ptr == end) {
        return out;
    }
    if (std::from_chars(first.ptr + 1, end, queued).ec == std::errc{}) {
        out.ran_ms = static_cast<cy::f64>(ran) * 1e-6;
        out.queued_ms = static_cast<cy::f64>(queued) * 1e-6;
    }
#endif
    return out;
}

}  // namespace sample::tps
