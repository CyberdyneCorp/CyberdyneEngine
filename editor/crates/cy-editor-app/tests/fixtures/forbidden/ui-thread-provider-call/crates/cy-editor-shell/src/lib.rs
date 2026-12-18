// SPDX-License-Identifier: MIT
//! A Source Control panel that asks the provider for status while it draws.
#![forbid(unsafe_code)]

use cy_editor_services::source_control::SourceControlProvider;

pub fn draw_status(provider: &dyn SourceControlProvider, paths: &[std::path::PathBuf]) -> usize {
    provider.status(paths).map_or(0, |statuses| statuses.len())
}
