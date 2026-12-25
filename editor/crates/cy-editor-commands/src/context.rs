//! What a command handler is given, expressed as a trait so that this crate stays below services.
//!
//! A command needs documents, selection, the acting actor and a way to notify — all of which are
//! *services*, and services are layer 3. Depending on them from layer 2 would be the upward
//! dependency `editor-rust-application` requires to be a build error, so the dependency is inverted:
//! this crate declares the interface a handler needs, and `cy-editor-services` implements it.
//!
//! The second payoff is testability. A test double implementing [`CommandContext`] is thirty lines
//! and needs no engine, no window and no service graph, which is how this crate's own tests invoke
//! commands — and how `editor-rust-application`'s "Services, models, view models, and commands SHALL
//! be testable **headlessly**" is satisfied by construction rather than by effort.

use std::collections::BTreeMap;

use cy_editor_core::Actor;
use cy_editor_core::ids::{DocumentId, NodeId};
use cy_editor_core::problem::Result;
use cy_editor_core::value::Value;
use cy_editor_documents::Document;
use cy_editor_documents::selection::Selection;

/// What a command invocation produced.
///
/// `summary` is for a person and a log; `values` is for a machine. Both, because the same invocation
/// serves a menu item and an agent, and an agent that has to parse a sentence to learn which entity
/// was created is an agent that will get it wrong.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct Outcome {
    /// One line a person reads: "Created 3 entities".
    pub summary: String,
    /// Structured results, keyed by name.
    pub values: BTreeMap<String, Value>,
}

impl Outcome {
    /// An outcome with a summary and no values.
    pub fn new(summary: impl Into<String>) -> Self {
        Self {
            summary: summary.into(),
            values: BTreeMap::new(),
        }
    }

    /// Attach a structured result.
    #[must_use]
    pub fn with(mut self, name: impl Into<String>, value: Value) -> Self {
        self.values.insert(name.into(), value);
        self
    }
}

/// What a command handler may reach.
///
/// Deliberately small. Everything a command does to persistent state goes through a document, and a
/// document's only write path is a transaction — so a handler cannot mutate project state any other
/// way however much it would like to, and this trait is where that stays true.
pub trait CommandContext {
    /// The document a command with no explicit target acts on.
    fn active_document(&self) -> Option<DocumentId>;

    /// A document, for reading.
    fn document(&self, id: DocumentId) -> Option<&Document>;

    /// A document, for writing — which still means through its transaction system.
    fn document_mut(&mut self, id: DocumentId) -> Option<&mut Document>;

    /// Who is acting. Attribution, not authorisation; see the crate note.
    fn actor(&self) -> Actor;

    /// What is selected.
    fn selection(&self) -> &Selection;

    /// Replace the selection.
    fn set_selection(&mut self, selection: Selection);

    /// Report something to the user. A notification, not a log line.
    fn notify(&mut self, message: &str);

    /// The viewport's own controls, when this context has a viewport.
    ///
    /// **Why this is here and why it is stringly typed.** A command that switches the transform mode
    /// changes no document, so it has nothing to reach through the six methods above — and yet it has
    /// to be a *command*, because `editor-rust-application` requires one action to have one
    /// implementation reachable from the menu, the palette, a key, a script and an agent alike. A
    /// viewport control that the window handled privately would be one an agent cannot use.
    ///
    /// It cannot name a viewport type: `cy-editor-viewport` is layer 2, the same layer as this
    /// crate, and a dependency between two crates at the same level is a layering failure. So the
    /// interface is named controls and named values, and the crate that knows what they mean —
    /// `cy-editor-services` — implements it. The set of names is small, closed and listed by
    /// [`ViewportControls::controls`], so a caller that cannot see the interface can still discover
    /// it.
    ///
    /// The default is `None`, so a test double and a headless host stay thirty lines.
    fn viewport(&mut self) -> Option<&mut dyn ViewportControls> {
        None
    }

    /// What the engine last evaluated for the terrain being edited: digests of its heights and
    /// weights, what rendering and collision left open, and where navigation is stale. The terrain
    /// module is the engine's, so a context with no runtime answers that nothing was evaluated.
    fn terrain_status(&self) -> Outcome {
        Outcome::new("No terrain has been evaluated by the engine")
            .with("evaluated", Value::Bool(false))
    }

    /// What the engine last grew from the foliage painted on that terrain, for each species.
    fn foliage_status(&self) -> Outcome {
        Outcome::new("No foliage has been placed by the engine")
            .with("evaluated", Value::Bool(false))
    }

    /// The project around the documents: its source tree, its build, and the runtime that runs it.
    ///
    /// **Why this is separate from a document.** A `.swift` file is not a node graph, so nothing in
    /// [`Document`] can hold it; a build is not state at all; and the runtime belongs to the editor
    /// rather than to the project. Those are the three things a command needs that a document cannot
    /// give it, and they arrive together because they are one loop — write a script, build it,
    /// reload it, play it — rather than three unrelated capabilities.
    ///
    /// A source *edit* is still a transaction. See [`ProjectHost::write_source`]: the host performs
    /// the write and reports what it replaced, and the command records that as an operation in the
    /// document that stands for the file, so undo, the journal, attribution and replay all work
    /// without a second mechanism.
    ///
    /// `None` for a host with no project — a test double, or the editor before a project is open —
    /// so a command refuses with a remedy rather than panicking.
    fn project(&mut self) -> Option<&mut dyn ProjectHost> {
        None
    }

    /// The project's importers, for a command that has to cook a source asset. M8.a task 3.1.
    ///
    /// **Why this is not on [`ProjectHost`].** Importing is not a source edit and not a build: it
    /// reads a file the project already holds, runs an importer over it, and writes cooked bytes and
    /// two sidecars — none of which is a transaction and none of which `ProjectHost`'s five source
    /// methods can express. Bolting it on would give that trait a second subject, and a test double
    /// for a source edit would then have to implement an importer to compile.
    ///
    /// `None` for a host with no importer — a test double, or an editor with no project — so a
    /// command refuses with a remedy rather than panicking.
    fn assets(&mut self) -> Option<&mut dyn crate::assets::AssetHost> {
        None
    }

    /// Queue a native source path for project staging and asynchronous import.
    fn start_external_asset_import(&mut self, source: &str, destination: &str) -> Result<u64> {
        let _ = (source, destination);
        Err(cy_editor_core::problem::Problem::new(
            "import an external asset",
            "this host has no asynchronous import service",
        ))
    }

    /// Start baking a level's lightmaps from its project-relative `.cylightmap` description into
    /// `output` (project-relative; empty for the default), returning the operation's stable request
    /// identity.
    fn start_lightmap_bake(&mut self, description: &str, output: &str) -> Result<u64> {
        let _ = (description, output);
        Err(cy_editor_core::problem::Problem::new(
            "bake lightmaps",
            "this host has no lightmap bake service",
        ))
    }

    /// Write a level's generated `.cylightmap` description at `path` (project-relative), leaving a
    /// file that already holds exactly `text` untouched; true when it was written.
    fn write_lightmap_description(&mut self, path: &str, text: &str) -> Result<bool> {
        let _ = (path, text);
        Err(cy_editor_core::problem::Problem::new(
            "write the lightmap description",
            "this host has no lightmap bake service",
        ))
    }

    /// Ask a running lightmap bake to stop — `request`, or the one most recently started — and
    /// return the request it asked.
    fn cancel_lightmap_bake(&mut self, request: Option<u64>) -> Result<u64> {
        let _ = request;
        Err(cy_editor_core::problem::Problem::new(
            "cancel a lightmap bake",
            "this host has no lightmap bake service",
        ))
    }

    /// Project settings and per-user preferences, when this host exposes them.
    fn settings(&mut self) -> Option<&mut dyn SettingsHost> {
        None
    }

    /// Provider-neutral source-control operations, when configured.
    fn source_control(&mut self) -> Option<&mut dyn SourceControlHost> {
        None
    }

    /// Prepare a semantic three-way merge from two provider revision identifiers.
    fn start_semantic_merge(&mut self, base: &str, incoming: &str) -> Result<String> {
        let _ = (base, incoming);
        Err(cy_editor_core::problem::Problem::new(
            "start a semantic merge",
            "this host has no semantic merge service",
        ))
    }

    /// Resolve one pending conflict and commit when every conflict has a decision.
    fn resolve_semantic_merge(
        &mut self,
        index: usize,
        choice: &str,
        replacement: Option<Value>,
    ) -> Result<String> {
        let _ = (index, choice, replacement);
        Err(cy_editor_core::problem::Problem::new(
            "resolve a semantic merge",
            "this host has no semantic merge service",
        ))
    }

    /// Open the document that stands for an asset, returning the one already open when there is
    /// one.
    ///
    /// A source file's transaction needs a document to live in, and a command cannot make one:
    /// documents belong to a service at layer 3. The default refuses with a remedy rather than
    /// panicking, so a test double stays thirty lines.
    ///
    /// # Errors
    ///
    /// When this host cannot open documents, or the asset cannot be opened.
    fn open_document(&mut self, asset: &str) -> Result<DocumentId> {
        Err(cy_editor_core::problem::Problem::new(
            format!("open {asset}"),
            "this host cannot open documents",
        )
        .with_remedy("invoke this through the editor rather than a test double"))
    }

    /// Where the runtime is — `editing`, `playing` or `paused` — for a command that has to know
    /// before it runs.
    ///
    /// Separate from [`ProjectHost::play_state`] because an availability predicate is handed
    /// `&dyn CommandContext` and cannot reach a `&mut` accessor. `None` for a host with no runtime.
    fn play_state(&self) -> Option<String> {
        None
    }

    /// The directories this invocation may touch, and the name of the scope that says so.
    ///
    /// `None` means unrestricted, which is what a human at the interface is and what a test double
    /// should be. `Some` carries the connection's grant — see `crate::scope::Scope::directories` —
    /// and a command that touches a path checks it, because the registry cannot: only the command
    /// knows which of its arguments is a path.
    fn permitted_paths(&self) -> Option<(String, Vec<String>)> {
        None
    }

    /// Translate, rotate or scale the selection through the editor's own manipulation path.
    ///
    /// **Why a hook rather than a command doing the work.** `editor-agent-interface` requires that a
    /// translate "execute through the same manipulation implementation a gizmo drag uses", with the
    /// same start-state capture, the same one transaction, and the same treatment of pivot, space,
    /// snapping and constraints. That implementation lives in the viewport model, which is at this
    /// crate's own layer and so cannot be named here; and the settings it needs — which pivot, which
    /// space, which increments — live in a service above. So the request is plain data, and the
    /// crate that owns both ends performs it.
    ///
    /// It is not an agent path. A numeric field, a nudge key and a script all reach the same place.
    ///
    /// # Errors
    ///
    /// When there is nothing selected that carries a transform, when no document is active, or when
    /// this host has no viewport to manipulate through.
    fn manipulate(&mut self, request: &Manipulation) -> Result<String> {
        let _ = request;
        Err(cy_editor_core::problem::Problem::new(
            "manipulate the selection",
            "this host has no viewport to manipulate through",
        )
        .with_remedy("invoke this through the editor rather than a test double"))
    }

    /// The engine's navigation service, for baking and navigation queries. Issue #28.
    ///
    /// `None` for a host with no runtime connection to ask, so a test double stays thirty lines
    /// and a navigation command refuses with a remedy rather than panicking.
    fn navmesh(&mut self) -> Option<&mut dyn NavmeshHost> {
        None
    }
}

/// What a navigation command asks of the engine's `navigation.*` service. Issue #28.
///
/// The engine bakes, fingerprints, searches and picks; a command only encodes a request and reads
/// back what the service last answered. A bake's result becomes a document transaction in the
/// host when it arrives, which is why [`NavmeshHost::bake`] names the node to record it on.
pub trait NavmeshHost {
    /// Send `navigation.bake` for the `NavigationWorld` on `node` of `document`, and return the
    /// request identity. On COMPLETED the host records one transaction on that node; on FAILED it
    /// records nothing and keeps the diagnostics.
    ///
    /// # Errors
    ///
    /// When no runtime is attached or another navigation request is pending.
    fn bake(&mut self, document: DocumentId, node: NodeId, payload: Vec<u8>) -> Result<u64>;

    /// Send one read request (`navigation.status`, `navigation.path.query`,
    /// `navigation.flowfield.query` or `navigation.point.pick`) and return its request identity.
    ///
    /// # Errors
    ///
    /// When the operation is not a navigation read, no runtime is attached, or another navigation
    /// request is pending.
    fn query(&mut self, operation: &str, payload: Vec<u8>) -> Result<u64>;

    /// What the service knows: the pending request and its progress, the last bake report or
    /// failure, and the last answer to each query.
    fn status(&self) -> Outcome;
}

/// The mutation surface used by registered settings commands.
pub trait SettingsHost {
    /// Store a typed value in project, platform, or user scope.
    fn set(&mut self, key: &str, platform: Option<&str>, user: bool, value: Value) -> Result<()>;

    /// Remove an explicit value so the declaration's fallback is effective.
    fn reset(&mut self, key: &str, platform: Option<&str>) -> Result<()>;
}

/// The operation surface used by registered source-control commands.
pub trait SourceControlHost {
    /// Start a background status refresh.
    fn refresh(&mut self) -> Result<String>;
    /// Format provider history for one project-relative path.
    fn history(&mut self, path: &str) -> Result<String>;
    /// Perform a provider-neutral mutation.
    fn operate(&mut self, operation: &str, path: &str, description: &str) -> Result<String>;
}

/// A manipulation stated rather than dragged.
///
/// Plain data on purpose: it names no viewport type, so it can live at this layer, and it says the
/// same things a person's hands say — which quantity, how much, along which axes, relative or
/// absolute, and whether the increments apply.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct Manipulation {
    /// `translate`, `rotate` or `scale`.
    pub kind: ManipulationKind,
    /// How much, per axis. Metres, degrees, or a factor — the units a person types, not the
    /// engine's.
    pub amount: [f32; 3],
    /// Whether `amount` is the value to end at rather than the change to make.
    pub absolute: bool,
    /// Whether the viewport's snapping increments apply.
    pub snap: bool,
}

/// Which quantity a manipulation changes.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum ManipulationKind {
    /// Where it is.
    Translate,
    /// Which way it faces.
    Rotate,
    /// How big it is.
    Scale,
}

impl ManipulationKind {
    /// The name a caller uses.
    #[must_use]
    pub const fn name(self) -> &'static str {
        match self {
            ManipulationKind::Translate => "translate",
            ManipulationKind::Rotate => "rotate",
            ManipulationKind::Scale => "scale",
        }
    }

    /// The unit `amount` is in, for a description and a report.
    #[must_use]
    pub const fn unit(self) -> &'static str {
        match self {
            ManipulationKind::Translate => "metres",
            ManipulationKind::Rotate => "degrees",
            ManipulationKind::Scale => "a factor",
        }
    }

    /// What `amount` means when nothing is stated for an axis.
    ///
    /// Zero for a translation and a rotation, one for a scale: a scale is multiplicative and "no
    /// change" is a factor of one, which is the arithmetic that gets forgotten.
    #[must_use]
    pub const fn identity(self) -> f32 {
        match self {
            ManipulationKind::Translate | ManipulationKind::Rotate => 0.0,
            ManipulationKind::Scale => 1.0,
        }
    }
}

/// The project's source tree, its build, and the runtime that runs it.
///
/// Named operations over named things, in the manner of [`ViewportControls`] and for the same
/// layering reason: this crate is layer 2 and cannot see the services that hold a project. What it
/// can do is declare what a command needs.
///
/// **Nothing here writes history.** The host performs the file operation and reports what it
/// replaced; the *command* records that in a document as a transaction. Keeping the two apart is
/// what stops a second write path appearing beside the transaction system — see
/// `cy_editor_services::project` for the whole argument.
pub trait ProjectHost {
    /// Where the project is, for a message a person reads.
    fn project_root(&self) -> String;

    /// Every source file the project holds, project-relative, in path order.
    fn source_paths(&self) -> Vec<String>;

    /// Whether the project holds this file.
    fn source_exists(&self, path: &str) -> bool;

    /// One source file's contents.
    ///
    /// # Errors
    ///
    /// When there is no such file, or the editor cannot read it as text.
    fn read_source(&self, path: &str) -> Result<String>;

    /// Stable fingerprint of the bytes currently at a path, or `missing`.
    ///
    /// A caller carries this from read to save so an external editor or agent cannot be silently
    /// overwritten between those two actions.
    fn source_fingerprint(&self, path: &str) -> Result<String>;

    /// Whether the editor could capture this file's prior contents, and so reverse a write to it.
    ///
    /// True for a file that does not exist yet — creating one undoes to deleting it — and for one
    /// the editor can read back as text. False for a file that exists and cannot be read, which is
    /// the case `design.md` §4 calls "overwriting a file the editor never read".
    fn source_is_restorable(&self, path: &str) -> bool;

    /// Put a source file into a stated state: `Some` writes it, `None` removes it.
    ///
    /// One operation rather than a write and a delete, because undo needs exactly this — "the file
    /// was in this state, put it back" — and two would leave a caller to decide which, which is
    /// where the "it did not exist" case gets forgotten.
    ///
    /// # Errors
    ///
    /// When the path leaves the project, or the write or the delete fails.
    fn put_source(&mut self, path: &str, contents: Option<&str>) -> Result<()>;

    /// Compare the current fingerprint and write only when it still equals `expected`.
    ///
    /// # Errors
    ///
    /// When the fingerprint is malformed, the path leaves the project, or file I/O fails. A moved
    /// disk state is a [`SourceWrite::Conflict`], not an I/O failure.
    fn put_source_if_unchanged(
        &mut self,
        path: &str,
        contents: &str,
        expected: &str,
    ) -> Result<SourceWrite>;

    /// Fingerprint an asset together with its identity and import metadata sidecars.
    fn asset_fingerprint(&self, path: &str) -> Result<String>;

    /// Move an asset bundle only while it still matches `expected`.
    fn move_asset_if_unchanged(
        &mut self,
        from: &str,
        to: &str,
        expected: &str,
    ) -> Result<AssetMove>;

    /// Start a build of the project's script module, returning what a caller should watch.
    ///
    /// **Does not block.** A build takes tens of seconds and the editor stays usable while an agent
    /// works, so this queues the work and returns; progress is read where every other long
    /// operation's is.
    ///
    /// # Errors
    ///
    /// When there is nothing to build, or no toolchain to build it with.
    fn build(&mut self) -> Result<String>;

    /// What the last build did, and what is running now.
    fn build_state(&self) -> String;

    /// Ask the attached runtime to load the newest built generation of a module.
    ///
    /// An empty name means the project's own module.
    ///
    /// # Errors
    ///
    /// When no runtime is attached, or nothing has been built.
    fn reload(&mut self, module: &str) -> Result<String>;

    /// Enter, pause or leave play. The values are `playing`, `paused` and `editing`.
    ///
    /// `mode` says WHERE the runtime is to run it — `in-editor`, `separate-process` or
    /// `remote-device`, the three `editor-architecture` and `live-editing` both name. M11.b task
    /// 3.1.
    ///
    /// # Errors
    ///
    /// When the state is not one of the three, or when `mode` is a word this build does not know.
    /// **A mode it does not know is refused by name rather than replaced with the default**: a
    /// request for remote play that quietly ran in-editor would be a green result over a feature
    /// that does not exist, which `specs/live-editing/` forbids in so many words.
    fn set_play(&mut self, state: &str, mode: &str) -> Result<String>;

    /// Where the runtime is: `editing`, `playing` or `paused`.
    fn play_state(&self) -> String;

    /// Which mode it is in: `in-editor`, `separate-process` or `remote-device`.
    fn play_mode(&self) -> String;

    /// Read the editable canvas text for a project material graph.
    fn material_graph_read(&self, reference: &str) -> Result<String>;

    /// Apply unsaved canvas text to the hosted scene and return the request identity.
    fn material_graph_preview(&mut self, reference: &str, source: &str) -> Result<u64>;

    /// Ask the engine to author a graph and save its canonical result when it arrives.
    fn material_graph_save(&mut self, reference: &str, source: &str) -> Result<u64>;

    /// Report the latest engine material request and transient preview state.
    fn material_graph_status(&self) -> String;

    /// Journal editable material canvas text without authoring a canonical graph yet.
    fn material_canvas_draft_save(&mut self, reference: &str, source: &str) -> Result<()>;

    /// Whether this material path already has a canonical engine-authored graph.
    fn material_graph_authored(&self, reference: &str) -> bool;

    /// Current engine-owned material node catalogue for graph edit commands.
    fn material_catalogue(&self) -> Option<Vec<u8>> {
        None
    }

    /// Read a project VFX authoring document, without compiling or changing it.
    fn vfx_document_read(&self, reference: &str) -> Result<String>;

    /// Whether a VFX system source already exists at this project path.
    fn vfx_document_exists(&self, reference: &str) -> bool;

    /// Save a versioned VFX authoring document in one undoable project transaction.
    fn vfx_document_save(&mut self, reference: &str, source: &str) -> Result<()>;

    /// Current engine-owned VFX node catalogue, when the runtime has supplied it.
    /// Graph-edit commands use this rather than keeping another node table.
    fn vfx_catalogue(&self) -> Option<Vec<u8>> {
        None
    }

    /// Read a separately saved reusable VFX module.
    fn vfx_module_read(&self, reference: &str) -> Result<String>;

    /// Whether a reusable VFX module source already occupies this project path.
    fn vfx_module_exists(&self, reference: &str) -> bool {
        let _ = reference;
        false
    }

    /// Save a reusable VFX module in one undoable project transaction.
    fn vfx_module_save(&mut self, reference: &str, source: &str) -> Result<()>;

    /// Load a draft into the engine's transient VFX preview.
    fn vfx_preview_load(&mut self, source: &str) -> Result<u64> {
        let _ = source;
        Err(cy_editor_core::problem::Problem::new(
            "load VFX preview",
            "this host has no VFX preview service",
        ))
    }

    /// Play, pause, restart, scrub, or change the engine preview's time scale.
    fn vfx_preview_control(&mut self, action: &str, value: f32) -> Result<u64> {
        let _ = (action, value);
        Err(cy_editor_core::problem::Problem::new(
            "control VFX preview",
            "this host has no VFX preview service",
        ))
    }

    /// Advance the engine preview by one bounded interval.
    fn vfx_preview_step(&mut self, seconds: f32) -> Result<u64> {
        let _ = seconds;
        Err(cy_editor_core::problem::Problem::new(
            "step VFX preview",
            "this host has no VFX preview service",
        ))
    }

    /// Set one exposed parameter without recompiling the preview.
    fn vfx_preview_parameter(&mut self, name: &str, values: &[f32]) -> Result<u64> {
        let _ = (name, values);
        Err(cy_editor_core::problem::Problem::new(
            "set VFX preview parameter",
            "this host has no VFX preview service",
        ))
    }

    /// Return the latest engine snapshot and pending or error state.
    fn vfx_preview_status(&self) -> Outcome {
        Outcome::new("VFX preview unavailable")
    }

    /// Save an audio asset (`.cymixer`, `.cycue`) in one undoable project transaction. A saved
    /// mixer is also sent to the engine, so the graph it mixes is the one on disk.
    fn audio_asset_save(&mut self, reference: &str, source: &str) -> Result<()> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "save an audio asset",
            "this host has no project to save it in",
        ))
    }

    /// Save the project's input map and its identity manifest in one undoable project transaction:
    /// each path with the text it holds now, or `None` where it is removed.
    fn input_files_save(&mut self, files: &[(String, Option<String>)]) -> Result<()> {
        let _ = files;
        Err(cy_editor_core::problem::Problem::new(
            "save the project's input actions",
            "this host has no project to save them in",
        ))
    }

    /// Send one `audio.*` operation to the engine. The request's identity, or `0` when it was
    /// queued behind one still in flight.
    fn audio_request(&mut self, operation: &str, payload: Vec<u8>) -> Result<u64> {
        let _ = (operation, payload);
        Err(cy_editor_core::problem::Problem::new(
            "use the engine's audio",
            "this host has no engine audio service",
        ))
    }

    /// The engine's last audio state, what is pending, and the last refusal.
    fn audio_status(&self) -> Outcome {
        Outcome::new("Engine audio unavailable")
    }

    /// Send `illumination.report` to the engine (issue #35). The request's identity, or `0` when
    /// it was queued behind one still in flight.
    fn illumination_request(&mut self, payload: Vec<u8>) -> Result<u64> {
        let _ = payload;
        Err(cy_editor_core::problem::Problem::new(
            "ask the engine for its GI report",
            "this host has no engine GI service",
        ))
    }

    /// The engine's last GI report, what is pending, and the last refusal.
    fn illumination_status(&self) -> Outcome {
        Outcome::new("Engine GI unavailable")
    }

    /// Where a spatial preview is heard from: the focused viewport's camera position and forward.
    fn audio_listener(&self) -> ([f32; 3], [f32; 3]) {
        ([0.0; 3], [0.0, 0.0, -1.0])
    }

    /// Save a gameplay graph's `.cyscript` in one undoable project transaction. Issue #29.
    fn script_graph_save(&mut self, reference: &str, source: &str) -> Result<()> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "save a gameplay graph",
            "this host has no project to save it in",
        ))
    }

    /// The engine's gameplay graph vocabulary once it has answered. Asking is what makes the
    /// editor request it, so the first call on a fresh connection answers `None`.
    fn script_catalogue(&mut self) -> Option<Vec<u8>> {
        None
    }

    /// Send a gameplay graph to the engine's compiler. The request's identity, or `0` when it was
    /// queued behind one still in flight.
    fn script_compile(&mut self, reference: &str, source: &str) -> Result<u64> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "compile a gameplay graph",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Raise an event on an entity's gameplay graphs during Play: a `script.event.raise` payload.
    fn script_raise(&mut self, payload: Vec<u8>) -> Result<u64> {
        let _ = payload;
        Err(cy_editor_core::problem::Problem::new(
            "raise a gameplay event",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Ask the engine for Play's gameplay graphs.
    fn script_refresh(&mut self) -> Result<u64> {
        Err(cy_editor_core::problem::Problem::new(
            "read Play's gameplay graphs",
            "this host has no engine gameplay graph service",
        ))
    }

    /// The engine's last compile of `reference` and Play's gameplay graphs.
    fn script_status(&self, reference: &str) -> Outcome {
        let _ = reference;
        Outcome::new("Engine gameplay graphs unavailable")
    }

    /// Want, or stop wanting, a Play debugger breakpoint on `graph`'s `node` for the entity of
    /// engine identity `entity` (zero: every instance). Kept by the editor and sent while Play
    /// runs. The request's identity, or `0` when it was only recorded or queued. Issue #84.
    fn script_breakpoint(
        &mut self,
        graph: &str,
        node: u64,
        entity: u64,
        enabled: bool,
    ) -> Result<u64> {
        let _ = (graph, node, entity, enabled);
        Err(cy_editor_core::problem::Problem::new(
            "set a gameplay graph breakpoint",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Pause, continue or step Play's graphs: `pause`, `continue`, `into` or `over`.
    fn script_debug_control(&mut self, action: &str) -> Result<u64> {
        let _ = action;
        Err(cy_editor_core::problem::Problem::new(
            "control the gameplay graph debugger",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Watch (or stop watching) `node`'s `pin` of `graph`; with `entity`, inspect that entity's
    /// instance rather than the paused one.
    fn script_watch(
        &mut self,
        graph: &str,
        entity: Option<u64>,
        node: u64,
        pin: &str,
        enabled: bool,
    ) -> Result<()> {
        let _ = (graph, entity, node, pin, enabled);
        Err(cy_editor_core::problem::Problem::new(
            "watch a gameplay graph pin",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Inspect `entity`'s instance of `graph` (engine identity; zero: the paused one).
    fn script_inspect(&mut self, graph: &str, entity: u64) -> Result<()> {
        let _ = (graph, entity);
        Err(cy_editor_core::problem::Problem::new(
            "inspect a gameplay graph entity",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Ask the engine for the debugger's state now.
    fn script_debug_refresh(&mut self) -> Result<u64> {
        Err(cy_editor_core::problem::Problem::new(
            "read the gameplay graph debugger",
            "this host has no engine gameplay graph service",
        ))
    }

    /// Recompile a saved graph in the running Play and swap it in at the next tick.
    fn script_reload(&mut self, reference: &str, source: &str) -> Result<u64> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "reload a gameplay graph",
            "this host has no engine gameplay graph service",
        ))
    }

    /// A gameplay graph's saved text changed — an edit, an undo or a redo. While Play runs, the
    /// host reloads it there, so the running program follows the file. Ignored by default.
    fn script_graph_changed(&mut self, reference: &str, source: Option<&str>) {
        let _ = (reference, source);
    }

    /// The debugger's last state: where Play is paused, the breakpoints, the recent trace, and the
    /// inspected instance's variables and watched pins; and the last reload of `reference`.
    fn script_debug_status(&self, reference: &str) -> Outcome {
        let _ = reference;
        Outcome::new("Gameplay graph debugger unavailable")
    }

    /// Save an animation graph's `.cyanimgraph` in one undoable project transaction. Issue #29.
    fn animation_graph_save(&mut self, reference: &str, source: &str) -> Result<()> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "save an animation graph",
            "this host has no project to save it in",
        ))
    }

    /// The engine's pose vocabulary once it has answered. Asking is what makes the editor request
    /// it, so the first call on a fresh connection answers `None`.
    fn animation_catalogue(&mut self) -> Option<Vec<u8>> {
        None
    }

    /// Send an animation graph to the engine's compiler. The request's identity, or `0` when it
    /// was queued behind one still in flight.
    fn animation_compile(&mut self, reference: &str, source: &str) -> Result<u64> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "compile an animation graph",
            "this host has no engine animation service",
        ))
    }

    /// Change what the engine's animation preview shows and send it, with the graph's current
    /// text. What `change` leaves `None` keeps what the preview last showed.
    fn animation_preview(&mut self, change: &AnimationPreviewChange) -> Result<u64> {
        let _ = change;
        Err(cy_editor_core::problem::Problem::new(
            "preview an animation",
            "this host has no engine animation service",
        ))
    }

    /// Stop the engine's animation preview.
    fn animation_preview_stop(&mut self) -> Result<u64> {
        Err(cy_editor_core::problem::Problem::new(
            "stop the animation preview",
            "this host has no engine animation service",
        ))
    }

    /// The engine's last compile of `reference` and its preview's state.
    fn animation_status(&self, reference: &str) -> Outcome {
        let _ = reference;
        Outcome::new("Engine animation unavailable")
    }

    /// An animation graph's saved text changed — an edit, an undo or a redo. A host previewing it
    /// sends the preview the new text, so the character follows the file. Ignored by default.
    fn animation_graph_changed(&mut self, reference: &str, source: Option<&str>) {
        let _ = (reference, source);
    }

    /// The project's characters: every imported model whose import cooked a skeleton, and every
    /// clip the project's imports cooked. #29, #112.
    fn animation_characters(&mut self) -> Result<AnimationCharacters> {
        Err(cy_editor_core::problem::Problem::new(
            "list the project's characters",
            "this host has no project",
        ))
    }

    /// The model `reference` plays on, or `None` for the built-in mannequin.
    fn animation_character_of(&self, reference: &str) -> Result<Option<String>> {
        let _ = reference;
        Ok(None)
    }

    /// Play `reference` on the character imported from `model`, or on the mannequin with `None`:
    /// written beside the graph as one undoable transaction, and sent to the engine when it
    /// previews the graph.
    fn animation_character_set(&mut self, reference: &str, model: Option<&str>) -> Result<()> {
        let _ = (reference, model);
        Err(cy_editor_core::problem::Problem::new(
            "choose an animation graph's character",
            "this host has no project",
        ))
    }

    /// Ask the engine to bake `reference` for its character into the rig a game loads, which the
    /// host writes under `.cy/cooked/animation/<rig>/` when it answers. The request's identity,
    /// or `0` when it was queued behind one in flight.
    fn animation_bake(&mut self, reference: &str) -> Result<u64> {
        let _ = reference;
        Err(cy_editor_core::problem::Problem::new(
            "bake an animation graph",
            "this host has no engine animation service",
        ))
    }

    /// Save a UI document (`.cyui`) or a style sheet or theme (`.cyss`) in one undoable project
    /// transaction. Issue #29, "UI layout". A document or sheet the canvas shows is drawn again.
    fn ui_asset_save(&mut self, reference: &str, source: &str) -> Result<()> {
        let _ = (reference, source);
        Err(cy_editor_core::problem::Problem::new(
            "save a UI document",
            "this host has no project to save it in",
        ))
    }

    /// The widget kinds the engine's toolkit makes, once it has answered. Asking is what makes the
    /// editor request them, so the first call on a fresh connection answers `None`.
    fn ui_kinds(&mut self) -> Option<Vec<String>> {
        None
    }

    /// Change how the canvas previews and ask the engine to draw `reference` from its saved text.
    /// The request's identity, or `0` when it waits behind one in flight.
    fn ui_preview(&mut self, reference: &str, change: &UiPreviewChange) -> Result<u64> {
        let _ = (reference, change);
        Err(cy_editor_core::problem::Problem::new(
            "preview a UI document",
            "this host has no engine UI service",
        ))
    }

    /// The engine's last preview: every widget's rectangle, what it named, what it cost.
    fn ui_status(&self, reference: &str) -> Outcome {
        let _ = reference;
        Outcome::new("Engine UI preview unavailable")
    }

    /// A UI document's or sheet's saved text changed — an edit, an undo or a redo. A host whose
    /// canvas shows it draws it again. Ignored by default.
    fn ui_asset_changed(&mut self, reference: &str) {
        let _ = reference;
    }
}

/// A change to how the UI layout editor's canvas previews. Issue #29, "UI layout".
///
/// Plain data, so a command at this layer can say it. `None` keeps a field as it was.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct UiPreviewChange {
    /// The target's size in pixels.
    pub size: Option<(u32, u32)>,
    /// The platform's DPI scale.
    pub dpi: Option<f32>,
    /// `fixed`, `width`, `height`, `smaller` or `larger`.
    pub scale_mode: Option<String>,
    /// The reference resolution the document is designed at.
    pub reference: Option<(f32, f32)>,
    /// A project `.cyss` theme, or empty for the built-in theme.
    pub theme: Option<String>,
    /// The widget, by index, put into `state`; `Some(None)` clears it.
    pub state_widget: Option<Option<usize>>,
    /// `none`, `hover`, `pressed`, `focused`, `disabled` or `open`.
    pub state: Option<String>,
}

/// A project's characters and clips, as `animation.character.list` reports them. #112.
#[derive(Clone, PartialEq, Eq, Debug, Default)]
pub struct AnimationCharacters {
    /// `(model, skeleton id, mesh id)` of every imported model with a skeleton; the mesh id is
    /// empty when the model has no mesh.
    pub characters: Vec<(String, String, String)>,
    /// `(name, source)` of every cooked clip, by the name a graph gives it.
    pub clips: Vec<(String, String)>,
}

/// A change to what the engine's animation preview shows. Issue #29.
///
/// Plain data, so a command at this layer can say it: the host that holds the preview merges it
/// into what the preview last showed. `None` keeps a field as it was.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct AnimationPreviewChange {
    /// The project-relative `.cyanimgraph` to preview.
    pub reference: Option<String>,
    /// The `pose.clip` node to preview alone, or zero for the state machine.
    pub focus: Option<u64>,
    /// The time to show, in seconds.
    pub time: Option<f32>,
    /// Whether the engine plays it on.
    pub playing: Option<bool>,
    /// One author parameter to set: its name and value.
    pub parameter: Option<(String, f32)>,
}

/// Result of a fingerprint-guarded source write.
#[derive(Clone, PartialEq, Eq, Debug)]
pub enum SourceWrite {
    /// The file was written and now has `fingerprint`.
    Written {
        /// New disk fingerprint.
        fingerprint: String,
    },
    /// Disk no longer matches the caller's base.
    Conflict {
        /// Fingerprint of the current disk state.
        actual: String,
        /// Current UTF-8 disk text, or `None` when externally removed.
        disk: Option<String>,
    },
}

/// Result of a fingerprint-guarded asset move.
#[derive(Clone, PartialEq, Eq, Debug)]
pub enum AssetMove {
    /// Source and metadata moved together.
    Moved {
        /// Fingerprint of the bundle at its new path.
        fingerprint: String,
    },
    /// The source or one of its sidecars changed after presentation.
    Conflict {
        /// Current fingerprint of the source bundle.
        actual: String,
    },
}

/// A viewport's own controls, addressed by name.
///
/// Everything here changes what the *editor* is showing and nothing in the project, which is why no
/// method returns a `Result` that could mean "the document refused": the only failure is a name this
/// implementation does not have, and that is a caller's mistake rather than a document's state.
pub trait ViewportControls {
    /// Set a control to a value, and describe what happened for the invocation's outcome.
    ///
    /// # Errors
    ///
    /// When the control or the value is not one this viewport has, with the list of what it does
    /// have — an agent that guessed "move" for a mode called "translate" gets told the difference
    /// rather than a silent no-op.
    fn set(&mut self, control: &str, value: &str) -> Result<String>;

    /// What a control currently holds, or `None` when there is no such control.
    fn get(&self, control: &str) -> Option<String>;

    /// Perform a control that takes no value — focusing the selection, cycling the view.
    ///
    /// # Errors
    ///
    /// When the action is not one this viewport has.
    fn perform(&mut self, action: &str) -> Result<String>;

    /// Point the camera at a sphere, which is what framing a selection comes to.
    ///
    /// Typed rather than named, because the caller that knows *where* the selection is has to read a
    /// document, and a control addressed by name has no way to carry three numbers honestly.
    fn focus(&mut self, centre: [f32; 3], radius: f32);

    /// Every control name and what it accepts, for a description a caller can read.
    fn controls(&self) -> Vec<(&'static str, Vec<String>)>;
}
