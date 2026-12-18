// SPDX-License-Identifier: MIT
//! A service that reaches the engine on its own instead of through the SDK.
#![forbid(unsafe_code)]

extern "C" {
    fn cy_get_interface(major: u32, minor: u32) -> usize;
}
