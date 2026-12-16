// SPDX-License-Identifier: MIT
pub struct HierarchyViewModel {
    rows: Vec<String>,
}

impl HierarchyViewModel {
    pub fn selected_row(&self) -> Option<&str> {
        self.rows.first().map(String::as_str)
    }
}
