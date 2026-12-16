// SPDX-License-Identifier: MIT
use crate::hierarchy::HierarchyViewModel;

pub struct InspectorViewModel {
    title: String,
}

impl InspectorViewModel {
    pub fn rebuild(&mut self, hierarchy: &HierarchyViewModel) {
        self.title = hierarchy.selected_row().unwrap_or_default().to_string();
    }
}
