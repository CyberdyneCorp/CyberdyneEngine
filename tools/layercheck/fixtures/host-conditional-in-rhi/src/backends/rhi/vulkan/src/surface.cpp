// SPDX-License-Identifier: MIT
// A backend that asks which window system it is on, twice. `__linux__` in a comment is allowed.

#if defined(__linux__)
int surface = 1;
#elif defined(VK_USE_PLATFORM_WIN32_KHR)
int surface = 2;
#endif
