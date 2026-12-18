// SPDX-License-Identifier: MIT
//! A protocol message that carries the toolkit's colour type across the wire.
#![forbid(unsafe_code)]

pub struct Highlight {
    pub entity: u64,
    pub colour: egui::Color32,
}
