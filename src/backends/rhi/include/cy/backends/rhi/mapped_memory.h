// SPDX-License-Identifier: MIT
#ifndef CY_BACKENDS_RHI_MAPPED_MEMORY_H
#define CY_BACKENDS_RHI_MAPPED_MEMORY_H

#include <cy/core/base/types.h>

namespace cy::rhi {

/// Set `bytes` at `mapped`, from `Device::buffer_mapped_pointer`, to `value`.
///
/// Use this and not `std::memset` for a mapped buffer. A mapped buffer in the device's own memory
/// is not cached by the processor, and the C library clears anything large with an instruction
/// that is fast in cached memory and writes uncached memory a byte or a word at a time. This
/// copies short blocks out of cached memory, which the processor sends in whole lines.
void fill_mapped(void* mapped, u8 value, usize bytes) noexcept;

}  // namespace cy::rhi

#endif  // CY_BACKENDS_RHI_MAPPED_MEMORY_H
