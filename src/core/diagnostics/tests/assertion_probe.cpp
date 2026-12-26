// SPDX-License-Identifier: MIT
// Fails one assertion of the level named on the command line and says what happened.
//
// A program of its own because three of the four levels end the process in some configuration, and
// a suite cannot survive what it is asserting about. test_assertions.cpp runs it and compares what
// it printed with `cy::kAssertionBehaviour`.

#include <cy/core/base/assert.h>

#include <cstdio>
#include <cstring>

namespace {

void on_failure(const cy::AssertionFailure& failure, void* /*user*/) {
    std::printf("reported level=%u\n", static_cast<unsigned>(failure.level));
    (void)std::fflush(stdout);
}

/// A false condition with an effect that can be seen.
bool condition() {
    std::printf("evaluated\n");
    (void)std::fflush(stdout);
    return false;
}

/// The same ensure site, failing more than once.
void ensure_repeatedly() {
    for (int pass = 0; pass < 3; ++pass) {
        if (!CY_ENSURE_MSG(condition(), "three failures, one report")) {
            std::printf("recovered\n");
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    const char* level = (argc > 1) ? argv[1] : "";
    (void)cy::set_assertion_handler(&on_failure, nullptr);
    if (std::strcmp(level, "checked") == 0) {
        CY_ASSERT(condition());
    } else if (std::strcmp(level, "verified") == 0) {
        CY_VERIFY(condition());
    } else if (std::strcmp(level, "ensured") == 0) {
        ensure_repeatedly();
    } else if (std::strcmp(level, "fatal") == 0) {
        CY_FATAL_ASSERT(condition(), "nothing sensible can follow this");
    } else {
        return 2;
    }
    std::printf("survived\n");
    return 0;
}
