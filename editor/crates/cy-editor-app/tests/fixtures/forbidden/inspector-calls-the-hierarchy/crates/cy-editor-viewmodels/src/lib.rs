// SPDX-License-Identifier: MIT
//! The specification's own scenario: the inspector calls the hierarchy panel's view model.
#![forbid(unsafe_code)]

pub mod hierarchy;
pub mod inspector;

pub use hierarchy::HierarchyViewModel;
pub use inspector::InspectorViewModel;
