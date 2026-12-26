// SPDX-License-Identifier: MIT
// The process services every desktop has, by SDL's Platform: a library loaded and a function in it
// called, the locale, and the processor. One suite for Linux, macOS and Windows.

#include <cy/platform/sdl3_platform.h>
#include <cy/test/test.h>

#include <array>
#include <cstring>
#include <string_view>

namespace {

struct Process {
    Process() { CY_REQUIRE(platform.initialise(0, nullptr).has_value()); }
    ~Process() { platform.shutdown(); }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    cy::Sdl3Platform platform;
};

}  // namespace

CY_TEST_CASE("sdl3 platform: a library is loaded, its function called, and a missing one named") {
    Process process;
    const auto library = process.platform.load_library(CY_TEST_LIBRARY);
    CY_REQUIRE_MESSAGE(library.has_value(), (library ? "" : library.error().message));
    const auto symbol = process.platform.library_symbol(*library, "cy_platform_test_answer");
    CY_REQUIRE(symbol.has_value());
    const auto answer = reinterpret_cast<int (*)(int)>(*symbol);
    CY_CHECK_EQ(answer(20), 42);

    CY_CHECK_FALSE(process.platform.library_symbol(*library, "cy_no_such_function").has_value());
    process.platform.unload_library(*library);
    const auto absent = process.platform.load_library("cy_no_such_library_anywhere");
    CY_REQUIRE_FALSE(absent.has_value());
    CY_CHECK_FALSE(std::string_view(absent.error().message).empty());
}

CY_TEST_CASE("sdl3 platform: the locale is a language, and the processor has what it must") {
    Process process;
#if defined(__linux__)
    // A container has no locale of its own, and here it is the environment's to say.
    CY_REQUIRE(process.platform.set_environment_variable("LANGUAGE", "").has_value());
    CY_REQUIRE(process.platform.set_environment_variable("LANG", "pt_BR.UTF-8").has_value());
#endif
    std::array<char, 64> locale{};
    const auto length = process.platform.locale(locale.data(), locale.size());
    CY_REQUIRE(length.has_value());
    const std::string_view tag(locale.data(), *length);
#if defined(__linux__)
    CY_CHECK_EQ(tag, "pt-BR");
#endif
    // A language of two letters or three, with or without a country.
    CY_REQUIRE(tag.size() >= 2U);
    CY_CHECK((tag[0] >= 'a' && tag[0] <= 'z'));
    CY_CHECK((tag.size() <= 3U || tag[2] == '-' || tag[3] == '-'));
    std::array<char, 1> none{};
    const auto refused = process.platform.locale(none.data(), none.size());
    CY_REQUIRE_FALSE(refused.has_value());
    CY_CHECK_EQ(refused.error().code, cy::ErrorCode::BufferTooSmall);

    const cy::CpuFeatures features = process.platform.cpu_features();
#if defined(__x86_64__) || defined(_M_X64)
    // Every x86-64 processor made since 2011.
    CY_CHECK(features.sse42);
    CY_CHECK_FALSE(features.neon);
#elif defined(__aarch64__) || defined(_M_ARM64)
    CY_CHECK(features.neon);
    CY_CHECK_FALSE(features.sse42);
#endif
    // The wider sets hold the narrower.
    CY_CHECK((!features.avx2 || features.avx));
    CY_CHECK((!features.avx || features.sse42));
    CY_CHECK(process.platform.cpu_count() >= 1U);
}
