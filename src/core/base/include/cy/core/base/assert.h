// The assertion macros. Task 3.1.2.
//
// Four levels, and `diagnostics-profiling-and-crash` requires what each one does in each build
// configuration to be declared rather than discovered. `kAssertionBehaviour` below is that
// declaration, as data; `integration.diagnostics_assertions` fails a macro of each level in a real
// process and compares what happened with the row for the configuration it was built in.
//
//   checked   CY_ASSERT, CY_ASSERT_MSG   a programmer error. Debug and Development report it and
//                                        abort; Profile and Shipping do not evaluate it.
//   verified  CY_VERIFY                  the same check over an expression with an effect, so the
//                                        expression is evaluated in every configuration.
//   ensured   CY_ENSURE, CY_ENSURE_MSG   a condition the caller can recover from. Evaluated and
//                                        reported in every configuration; never aborts. Yields the
//                                        condition: `if (!CY_ENSURE(slot != nullptr)) return;`
//   fatal     CY_FATAL_ASSERT            continuing would corrupt or mislead. Evaluated, reported
//                                        and aborted on in every configuration, Shipping included.
//
// A failure is routed through an installed handler rather than printed here. That handler is what
// `diagnostics-profiling-and-crash` installs at task 3.5.x: it belongs to src/core/diagnostics/,
// which is a different module written by a different author, and layer 0 has no way to call upward
// into it. This header declares the seam; until something installs a handler, the default one
// writes to stderr and aborts, so an assertion never passes silently.

#pragma once

#include <cy/core/base/types.h>

#include <atomic>

namespace cy {

enum class AssertionLevel : u8 {
    Checked = 0,
    Verified = 1,
    Ensured = 2,
    Fatal = 3,
};

inline constexpr u32 kAssertionLevelCount = 4;

/// What one level does when its condition is false.
struct AssertionBehaviour {
    bool evaluated;  // the expression runs, so its side effects happen
    bool reported;   // the installed handler is told
    bool aborts;     // the process ends
};

/// One build configuration's row, indexed by AssertionLevel.
struct AssertionBehaviourRow {
    const char* configuration;  // the CMake configuration, cmake/profiles.cmake
    AssertionBehaviour levels[kAssertionLevelCount];
};

inline constexpr AssertionBehaviourRow kAssertionBehaviour[] = {
    //                checked                verified               ensured               fatal
    {"Debug", {{true, true, true}, {true, true, true}, {true, true, false}, {true, true, true}}},
    {"Development",
     {{true, true, true}, {true, true, true}, {true, true, false}, {true, true, true}}},
    {"Profile",
     {{false, false, false}, {true, false, false}, {true, true, false}, {true, true, true}}},
    {"Shipping",
     {{false, false, false}, {true, false, false}, {true, true, false}, {true, true, true}}},
};

struct AssertionFailure {
    const char* expression;  // the text of the condition that was false
    const char* message;     // "" when the assertion carried none
    const char* file;
    const char* function;
    u32 line;
    AssertionLevel level = AssertionLevel::Checked;
};

// Called on a failed assertion. It may return: the process then aborts, unless the level is
// Ensured, in which case the caller continues.
using AssertionHandler = void (*)(const AssertionFailure& failure, void* user);

// Installs the handler and returns the previous one, so that a test can restore it. Passing nullptr
// restores the default. `user` is passed back to the handler untouched.
AssertionHandler set_assertion_handler(AssertionHandler handler, void* user) noexcept;

// Reports through the installed handler, then aborts. Never returns: the condition is a programmer
// error, and there is no Expected for it to become.
[[noreturn]] void report_assertion_failure(const AssertionFailure& failure) noexcept;

// One CY_ENSURE site. A condition that fails every frame reports once and is counted after that, so
// a shipped game that recovers from it is not slowed by saying so.
struct EnsureSite {
    std::atomic<u32> failures{0};
};

// Reports the site's first failure through the installed handler. Returns false, which is the value
// the failed CY_ENSURE yields.
bool report_ensure_failure(EnsureSite& site, const AssertionFailure& failure) noexcept;

}  // namespace cy

#define CY_ASSERTION_FAILURE_(text, message, level)                                    \
    ::cy::AssertionFailure {                                                           \
        text, (message), __FILE__, __func__, static_cast<::cy::u32>(__LINE__), (level) \
    }

#if defined(CY_DEVELOPMENT)

#    define CY_ASSERT_MSG(expression, message) \
        (static_cast<bool>(expression)         \
             ? void(0)                         \
             : ::cy::report_assertion_failure( \
                   CY_ASSERTION_FAILURE_(#expression, message, ::cy::AssertionLevel::Checked)))

#    define CY_VERIFY(expression)                                                              \
        (static_cast<bool>(expression) ? void(0)                                               \
                                       : ::cy::report_assertion_failure(CY_ASSERTION_FAILURE_( \
                                             #expression, "", ::cy::AssertionLevel::Verified)))

#else

// The expression is not evaluated, but it is still parsed and its names are still used, so a
// variable that exists only to be asserted about does not become an unused-variable warning in
// Shipping. sizeof() is unevaluated, which is exactly that property.
#    define CY_ASSERT_MSG(expression, message) \
        ((void)sizeof(static_cast<bool>(expression)), (void)sizeof(message), (void)0)

// CY_VERIFY always evaluates: its expression is allowed to have an effect.
#    define CY_VERIFY(expression) ((void)(expression))

#endif  // CY_DEVELOPMENT

#define CY_ASSERT(expression) CY_ASSERT_MSG(expression, "")

#define CY_FATAL_ASSERT(expression, message)                                               \
    (static_cast<bool>(expression) ? void(0)                                               \
                                   : ::cy::report_assertion_failure(CY_ASSERTION_FAILURE_( \
                                         #expression, message, ::cy::AssertionLevel::Fatal)))

// The site's counter lives in a captureless lambda so that the macro stays an expression.
#define CY_ENSURE_MSG(expression, message)    \
    (static_cast<bool>(expression) ||         \
     ::cy::report_ensure_failure(             \
         []() noexcept -> ::cy::EnsureSite& { \
             static ::cy::EnsureSite site;    \
             return site;                     \
         }(),                                 \
         CY_ASSERTION_FAILURE_(#expression, message, ::cy::AssertionLevel::Ensured)))

#define CY_ENSURE(expression) CY_ENSURE_MSG(expression, "")
