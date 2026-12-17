// SPDX-License-Identifier: MIT
#pragma once

#include <cy/build/producer.h>

namespace cy::build {

/// The `package` producer. See `cy/build/content_package.h` and the head of package_producer.cpp.
[[nodiscard]] Status produce_package(NodeContext& context) noexcept;

}  // namespace cy::build
