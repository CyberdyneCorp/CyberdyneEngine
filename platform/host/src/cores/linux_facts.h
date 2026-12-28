// SPDX-License-Identifier: MIT
// The Linux facts from given roots, so that a test can hand over a machine it does not run on.

#pragma once

#include <cy/core/platform/core_classes.h>

namespace cy::cores {

/// `CoreFacts::present`, `ranking`, `rank` and `core` from a sysfs mounted at `sys`: the
/// performance cores the kernel names (`devices/cpu_core/cpus`), else every processor's capacity,
/// else every processor's highest frequency.
void read_machine(const char* sys, CoreFacts& out) noexcept;

/// Whether the control groups in `membership` (a /proc/<pid>/cgroup) give the process a processor
/// quota, theirs or one above them, in the hierarchy mounted at `mount`.
[[nodiscard]] bool has_quota(const char* membership, const char* mount) noexcept;

}  // namespace cy::cores
