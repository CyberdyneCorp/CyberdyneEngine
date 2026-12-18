// SPDX-License-Identifier: MIT
//! A view model that remembers what is selected by its address.
#![forbid(unsafe_code)]

pub struct OutlinerViewModel {
    selected: Option<*const u8>,
}
