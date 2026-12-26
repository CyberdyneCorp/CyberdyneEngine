// SPDX-License-Identifier: MIT
#pragma once
// A compiled system as a packaged game carries it.
//
// What the CPU simulation runs and nothing else: each emitter's attribute layout and its kernels'
// flat programs, the parameters and the event channels. The authored graph, the expressions it was
// lowered through and the generated Slang stay behind, so a game that reads one compiles nothing.
// A system read back simulates exactly as the one written.

#include <cy/vfx/compile.h>

namespace cy::vfx {

/// Bumped when the layout of the bytes, or what a kernel's step means, changes.
inline constexpr u32 kStoredSystemVersion = 1;

/// Equal systems give equal bytes.
[[nodiscard]] Status write_stored_system(const CompiledSystem& system, Array<u8>& out) noexcept;

/// What `write_stored_system` wrote. Refuses bytes that are damaged, of another version, or that
/// describe a program the simulation could not run in bounds.
[[nodiscard]] Expected<CompiledSystem, Error> read_stored_system(Span<const u8> bytes,
                                                                 Allocator& allocator) noexcept;

}  // namespace cy::vfx
