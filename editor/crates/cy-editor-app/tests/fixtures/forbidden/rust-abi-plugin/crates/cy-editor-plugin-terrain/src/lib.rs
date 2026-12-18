// SPDX-License-Identifier: MIT
//! A plugin loaded as a Rust dynamic library, with Rust types across the boundary.
#![forbid(unsafe_code)]

pub trait Plugin {
    fn name(&self) -> String;
}

#[no_mangle]
pub fn plugin_entry() -> Box<dyn Plugin> {
    unimplemented!()
}
