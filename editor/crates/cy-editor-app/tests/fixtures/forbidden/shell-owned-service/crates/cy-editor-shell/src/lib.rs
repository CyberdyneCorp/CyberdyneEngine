// SPDX-License-Identifier: MIT
//! A window that keeps a selection of its own beside the editor's.
#![forbid(unsafe_code)]

pub struct OutlinerWindow {
    selection: cy_editor_services::SelectionService,
}

impl OutlinerWindow {
    pub fn new() -> Self {
        Self {
            selection: cy_editor_services::SelectionService::new(),
        }
    }
}
