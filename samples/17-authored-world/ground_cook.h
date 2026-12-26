// SPDX-License-Identifier: MIT
#pragma once
// A ground layer's images as the record a game reads, made once for the same files.
//
// Compressing an image set takes seconds of processor time, and a world is packaged many times with
// the same ground. The record is kept under the digest of the bytes it was made from, so a changed
// image is another record and nothing is ever out of date.

#include <cy/core/base/expected.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/array.h>

#include <string>

#include "ground_images.h"

namespace sample::authored {

/// `record` becomes `write_ground_images` of `request`'s images. `kept` is the directory made
/// records are kept in; empty makes it anew and keeps nothing.
[[nodiscard]] cy::Status cook_ground(cy::jobs::JobSystem& workers,
                                     const cy::sample::editor_window::GroundRequest& request,
                                     const std::string& kept, cy::Array<cy::u8>& record) noexcept;

}  // namespace sample::authored
