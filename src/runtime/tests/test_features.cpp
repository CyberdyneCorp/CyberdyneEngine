// Build-time feature slicing, as data. Task 4.1.4.
//
// The test that matters here is the one that would be circular if it were written the obvious way:
// asserting `feature_enabled("CY_UI") == false` by writing `#if defined(CY_UI)` in the test tests
// the preprocessor against itself. So the assertions below are about the *table* — that it has an
// entry for every declared feature, that its entries agree with the macros in the one translation
// unit that is allowed to read them, and that an unknown name is distinguishable from a disabled
// one.

#include <cy/runtime/features.h>
#include <cy/test/test.h>

#include <cy_features.h>

#include <string_view>

namespace {

using namespace cy;
using namespace cy::runtime;

}  // namespace

CY_TEST_CASE("the feature table has an entry for every declared feature") {
    CY_REQUIRE_EQ(features().size(), usize{CY_FEATURE_COUNT});
    for (const FeatureState& feature : features()) {
        CY_REQUIRE(feature.name != nullptr);
        CY_CHECK(std::string_view(feature.name).substr(0, 3) == "CY_");
    }
}

CY_TEST_CASE("the table agrees with the build that produced it") {
    // This suite only exists when CY_BUILD_TESTS is on, so it is the one feature whose state the
    // test can assert without consulting the preprocessor: if the table said otherwise, the table
    // would be describing a different build from the one running.
    bool found = false;
    CY_CHECK(feature_enabled("CY_BUILD_TESTS", &found));
    CY_CHECK(found);

    // A feature deferred by decision: declared, and off. It was CY_RENDERER_VULKAN until M3 made
    // that one buildable, then CY_RENDERER_METAL until M11 delivered it on Apple. CY_XR has no
    // platform-default that can silently turn it on beneath this assertion.
    found = false;
    CY_CHECK_FALSE(feature_enabled("CY_XR", &found));
    CY_CHECK(found);
}

CY_TEST_CASE("an unknown feature is distinguishable from a disabled one") {
    // A caller asking about `CY_TYPO` should learn that it asked the wrong question, not that the
    // answer is no. Without `found` the two are the same `false`.
    bool found = true;
    CY_CHECK_FALSE(feature_enabled("CY_NOT_A_FEATURE", &found));
    CY_CHECK_FALSE(found);

    CY_CHECK_FALSE(feature_enabled(nullptr));
}

CY_TEST_CASE("the development-build report matches the profile this ran in") {
    // CY_DEVELOPMENT is defined in `debug` and `dev` and not in `profile` and `release`, so this
    // case asserts an equality rather than a value — the M0 lesson: a test written against
    // assertion behaviour without checking the profile passes in two configurations by testing
    // nothing.
#if defined(CY_DEVELOPMENT)
    CY_CHECK(development_build());
#else
    CY_CHECK_FALSE(development_build());
#endif

    // Nothing in the tree sets CY_DEDICATED_SERVER yet; the accessor reports the macro and is not
    // evidence that anything was excluded from the link. The check that gives it teeth is the
    // top-level cy_check_dedicated_server_link(), still an M0 stub until the renderer lands.
    CY_CHECK_FALSE(dedicated_server());
}

// `engine-architecture`, "C++20 as the implementation language": the engine is compiled with
// exceptions and RTTI off. The flags are one directory property of the top-level CMakeLists.txt,
// which every target under src/ inherits, so this translation unit is compiled exactly as the
// engine's are and a build that dropped either flag stops here rather than passing. The only
// targets that turn them back on are the third-party scopes cmake/dependencies.cmake names.
#if defined(__cpp_exceptions) || (defined(_CPPUNWIND) && _CPPUNWIND)
#    error "the engine is being compiled with C++ exceptions; the -fno-exceptions contract is lost"
#endif
#if defined(__cpp_rtti) || (defined(_CPPRTTI) && _CPPRTTI)
#    error "the engine is being compiled with RTTI; the -fno-rtti contract is lost"
#endif
#if defined(_MSVC_LANG)
#    define CY_TEST_LANGUAGE_LEVEL _MSVC_LANG
#else
#    define CY_TEST_LANGUAGE_LEVEL __cplusplus
#endif

CY_TEST_CASE("the engine is compiled without exceptions or RTTI, in C++20") {
    // The preprocessor checks above are the assertion; this case is what names it in a report.
    // A fallible operation answers with `cy::Expected`, which is the only spelling left to it.
    static_assert(CY_TEST_LANGUAGE_LEVEL >= 202002L, "the engine targets C++20");
    const Expected<int, Error> refused = fail(ErrorCode::NotFound, "a fallible call");
    CY_CHECK_FALSE(refused.has_value());
    CY_CHECK_EQ(refused.error().code, ErrorCode::NotFound);
}
