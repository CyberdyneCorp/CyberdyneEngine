// SPDX-License-Identifier: MIT
//! A material panel that opens the graph by reading it on the interface thread.
#![forbid(unsafe_code)]

pub fn open_clicked(root: &std::path::Path, reference: &str) -> Option<String> {
    std::fs::read_to_string(root.join(reference)).ok()
}
