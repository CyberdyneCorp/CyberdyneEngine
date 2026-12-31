//! The editor's services: authoritative state, and the one place it lives. Tasks 2.4 and 2.6.
//!
//! `editor-rust-application` splits the editor into three layers and gives each exactly one thing to
//! own:
//!
//! | Layer | Owns |
//! |---|---|
//! | **Models and services** | Authoritative state: documents, project, workspace, runtime sessions, selection, transactions, assets, builds |
//! | View models | Presentation state and user intents |
//! | Views | Rendering a view model and emitting intents |
//!
//! This crate is the first row, and the rule that makes the other two work is stated as a
//! prohibition because it is violated by accident: **a view model is never a second source of
//! truth**. Here that is a dependency edge — `cy-editor-viewmodels` depends on this crate, and this
//! crate has never heard of it — plus a mechanism: every service exposes a
//! [`cy_editor_core::observe::Revision`], and a view model holds a
//! [`cy_editor_core::observe::Watch`] rather than a copy.
//!
//! --- WHAT IS DELIBERATELY NOT HERE ---------------------------------------------------------------------
//!
//! No panels, no toolkit, no window, no graphics device. Everything in this crate is exercised by
//! `cargo test` with none of those present, which is `editor-rust-application`'s "Services, models,
//! view models, and commands SHALL be testable **headlessly**" as a property of what the crate can
//! name rather than as an aspiration.

#![forbid(unsafe_code)]

pub mod animation_character;
pub mod animation_commands;
pub mod animation_graph;
pub mod animation_requests;
pub mod asset_catalogue;
pub mod assets;
pub mod audio;
pub mod audio_commands;
pub mod audio_requests;
pub mod audio_status;
pub mod authoring;
pub mod backend;
pub mod behaviour_exports;
pub mod bodies;
pub mod builtin;
pub mod camera_effects;
pub mod components;
pub mod documents;
pub mod duplicate;
pub mod editor;
pub mod engine_fields;
pub mod foliage;
pub mod foliage_engine;
pub mod foliage_plants;
pub mod gizmo;
mod gltf_companions;
pub mod ground_images;
pub mod ground_materials;
pub mod illumination;
pub mod illumination_requests;
pub mod input_commands;
pub mod input_map;
pub mod joints;
pub mod lighting;
pub mod lightmap_description;
pub mod lightmaps;
pub mod manipulate;
pub mod material_commands;
pub mod material_graph;
pub mod material_parameters;
pub mod merge_commands;
pub mod mirror;
pub mod nav_bake;
pub mod navmesh;
pub mod navmesh_service;
pub mod notifications;
pub mod operations;
pub mod picking;
pub mod play_input;
pub mod primitives;
pub mod project;
pub mod project_files;
pub mod project_identity;
pub mod river_line;
pub mod runtime;
pub mod scene_actors;
pub mod scene_bloom;
pub mod scene_decals;
pub mod scene_effects;
pub mod scene_exposure;
pub mod scene_fog;
pub mod scene_light_size;
pub mod scene_river;
pub mod scene_water;
pub mod scene_wind;
pub mod script_commands;
pub mod script_debug;
pub mod script_debug_commands;
pub mod script_graph;
pub mod script_requests;
pub mod selection;
pub mod semantic_merge;
pub mod settings;
pub mod source_control;
pub mod source_language;
pub mod source_workspace;
pub mod terrain;
pub mod terrain_engine;
pub mod terrain_evaluation;
pub mod terrain_generators;
pub mod terrain_heightmap;
pub mod terrain_road;
pub mod terrain_surface;
pub mod ui_document;
pub mod ui_layout;
pub mod ui_layout_commands;
pub mod ui_layout_requests;
pub mod vfx_capabilities;
pub mod vfx_commands;
pub mod vfx_compile;
pub mod vfx_document;
pub mod vfx_module;
pub mod vfx_preview;
pub mod viewports;
pub mod workspace;
pub mod workspace_store;
pub mod world_export;
pub mod worldfile;

// Re-exported so that a view model can say which mode the engine is in without naming the SDK. A
// view model that depended on `cy-editor-sdk` would be a presentation crate holding the one crate
// in the workspace that may say `unsafe`, which is exactly the reach-through
// `editor-rust-application` forbids.
pub use asset_catalogue::{AssetCatalogueService, AssetEntry, AssetMove};
pub use assets::{AssetImportService, ExternalImportCompletion};
pub use backend::{
    BackendServices, MaterialCatalogueState, MaterialDiagnostic, MaterialDiagnosticLocation,
    MaterialDiagnosticSeverity, MaterialOperation, MaterialParameterValue, MaterialPreviewState,
    MaterialPreviewTarget, MaterialRequestState,
};
pub use cy_editor_sdk::HostingMode;
pub use documents::{CloseDecision, CloseOutcome, DocumentService};
pub use editor::{Editor, ReloadReport};
pub use lightmaps::{LightmapBakeCompletion, LightmapBakeService};
pub use mirror::{RuntimeMirror, engine_identity};
pub use notifications::{Notification, NotificationService, Severity};
pub use operations::OperationService;
pub use project::{BuildState, ModuleBuilder, ProjectService};
pub use runtime::RuntimeSession;
pub use selection::SelectionService;
pub use semantic_merge::{MergeDecision, MergeSession, SemanticMergeService};
pub use settings::{Catalogue, SettingValue, SettingsService, Template};
pub use source_control::SourceControlService;
pub use source_language::{LanguageDiagnostic, LanguageServiceState, SourceLanguageService};
pub use source_workspace::{
    SourceFile, SourceFingerprint, SourceSave, SourceSnapshot, SourceWorkspaceService,
};
pub use viewports::ViewportService;
pub use workspace::{ViewState, Workspace};
pub use workspace_store::{RestoreReport, WorkspaceStore};
pub use worldfile::{LoadReport, write_world};
