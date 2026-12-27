/* SPDX-License-Identifier: MIT */
/* The library the platform suites load. */
#if defined(_WIN32)
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
int cy_platform_test_answer(int half);

int cy_platform_test_answer(int half) {
    return (half * 2) + 2;
}
