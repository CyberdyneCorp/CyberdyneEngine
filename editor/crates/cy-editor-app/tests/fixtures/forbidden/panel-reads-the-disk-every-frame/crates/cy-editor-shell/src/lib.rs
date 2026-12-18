// SPDX-License-Identifier: MIT
//! A mixer panel that reads the mixer from the project each time it draws.
#![forbid(unsafe_code)]

pub fn show(panels: &mut Panels<'_>) -> Option<String> {
    panels.editor.project.read_source("audio/mixer.cymix").ok()
}
