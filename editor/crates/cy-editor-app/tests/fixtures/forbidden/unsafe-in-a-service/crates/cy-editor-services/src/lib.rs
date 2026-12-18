// SPDX-License-Identifier: MIT
//! A service that reads a value through a pointer it was handed.

pub fn first(values: &[u32]) -> u32 {
    unsafe { *values.get_unchecked(0) }
}
