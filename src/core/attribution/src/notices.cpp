// SPDX-License-Identifier: MIT
#include <cy/core/attribution/notices.h>

namespace cy::attribution {
namespace {

// Constant-initialised, so the generated source may set it before this file's own initialisers run.
constinit Span<const Notice> g_notices;

}  // namespace

Span<const Notice> notices() noexcept {
    return g_notices;
}

void install(Span<const Notice> notices) noexcept {
    g_notices = notices;
}

}  // namespace cy::attribution
