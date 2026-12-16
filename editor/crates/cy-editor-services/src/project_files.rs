// SPDX-License-Identifier: MIT
//! The project's files as the interface sees them: read once, kept, and re-checked on events.
//!
//! `editor-rust-application` forbids "blocking the interface thread on engine, build, asset, or
//! network work" and "polling engine or document state every interface frame". Panels draw every
//! frame, and several of them used to read their document's source from disk each time they drew:
//! the UI layout panel walked the whole project twice and decoded a `.cyui` per frame, the mixer
//! re-read `audio/mixer.cymix`, the graph panels asked whether their file existed. None of it was
//! slow on a small sample, and all of it grows with the project.
//!
//! This is the shape that replaces it. A panel asks for a file; the first request reads it, and every
//! later request is answered from memory. Nothing here ever runs because a frame happened: the
//! snapshot is re-checked when something that can change a file has happened — a command ran, a
//! runtime request finished, an operation settled, the window regained focus, or a person pressed
//! Refresh — and a re-check costs one metadata query per file a panel has asked for, re-reading only
//! the ones that changed.
//!
//! The commands that write keep using [`crate::ProjectService::read_source`]: they act once per
//! request, and a write that compared against a remembered copy would miss a change made outside
//! the editor.

use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::time::SystemTime;

use cy_editor_core::observe::Revision;

/// What a file looked like when it was read, so a re-check can tell whether to read it again.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
struct Stamp {
    modified: Option<SystemTime>,
    length: u64,
}

/// One remembered file. `None` contents is a remembered absence, which is as much an answer as a
/// presence: a panel that asks every frame whether its graph exists yet must not touch the disk
/// to hear "no" again.
#[derive(Clone, Debug)]
struct Entry {
    contents: Option<Arc<str>>,
    stamp: Option<Stamp>,
}

#[derive(Debug, Default)]
struct State {
    entries: BTreeMap<String, Entry>,
    listing: Option<Arc<[String]>>,
    revision: u64,
    disk_touches: u64,
}

/// A snapshot of project files, filled on demand and re-checked only when asked.
#[derive(Debug)]
pub struct ProjectFiles {
    root: PathBuf,
    state: Mutex<State>,
}

impl ProjectFiles {
    /// An empty snapshot of the project at `root`.
    #[must_use]
    pub fn new(root: impl Into<PathBuf>) -> Self {
        Self {
            root: root.into(),
            state: Mutex::new(State::default()),
        }
    }

    /// The contents of a project-relative file, or `None` if there is no such file or it is not
    /// text. `path` must already be validated as staying inside the project.
    #[must_use]
    pub fn source(&self, path: &str) -> Option<Arc<str>> {
        let mut state = self.locked();
        if let Some(entry) = state.entries.get(path) {
            return entry.contents.clone();
        }
        let entry = read_entry(&self.root.join(path));
        state.disk_touches += 1;
        let contents = entry.contents.clone();
        state.entries.insert(path.to_string(), entry);
        contents
    }

    /// Every project file ending in `extension`, project-relative and in path order. Hidden
    /// directories are skipped. The listing is walked once and kept until the next re-check.
    #[must_use]
    pub fn paths_with_extension(&self, extension: &str) -> Vec<String> {
        let listing = {
            let mut state = self.locked();
            if let Some(listing) = &state.listing {
                Arc::clone(listing)
            } else {
                let walked: Arc<[String]> = walk(&self.root).into();
                state.disk_touches += 1;
                state.listing = Some(Arc::clone(&walked));
                walked
            }
        };
        listing
            .iter()
            .filter(|path| path.ends_with(extension))
            .cloned()
            .collect()
    }

    /// Re-check every remembered file against the disk, re-reading the ones that changed, and drop
    /// the directory listing so the next request walks it again. Returns whether anything changed.
    ///
    /// Called on events, never on frames. See the module note for which events.
    pub fn revalidate(&self) -> bool {
        let mut state = self.locked();
        let mut changed = state.listing.take().is_some();
        let mut touches = 0;
        let root = self.root.clone();
        for (path, entry) in &mut state.entries {
            let full = root.join(path);
            touches += 1;
            if stamp_of(&full) == entry.stamp {
                continue;
            }
            *entry = read_entry(&full);
            touches += 1;
            changed = true;
        }
        state.disk_touches += touches;
        if changed {
            state.revision += 1;
        }
        changed
    }

    /// Record a write the editor itself just made, so the snapshot never shows the file as it was
    /// before a write it watched happen.
    pub fn wrote(&self, path: &str, contents: Option<&str>) {
        let stamp = stamp_of(&self.root.join(path));
        let mut state = self.locked();
        state.entries.insert(
            path.to_string(),
            Entry {
                contents: contents.map(Arc::from),
                stamp,
            },
        );
        state.listing = None;
        state.revision += 1;
    }

    /// Forget everything; the next request of each file reads it again.
    pub fn forget(&self) {
        let mut state = self.locked();
        state.entries.clear();
        state.listing = None;
        state.revision += 1;
    }

    /// Moves when a re-check or a write changed what the snapshot answers.
    #[must_use]
    pub fn revision(&self) -> Revision {
        Revision::from_u64(self.locked().revision)
    }

    /// How many times the snapshot has gone to the disk: reads, metadata queries and walks. A
    /// test reads it to show that a panel drawn a hundred times went to the disk once.
    #[must_use]
    pub fn disk_touches(&self) -> u64 {
        self.locked().disk_touches
    }

    fn locked(&self) -> MutexGuard<'_, State> {
        // A panic while the lock was held left a map of plain values, each consistent on its own.
        self.state.lock().unwrap_or_else(PoisonError::into_inner)
    }
}

fn stamp_of(full: &Path) -> Option<Stamp> {
    let metadata = std::fs::metadata(full).ok()?;
    metadata.is_file().then(|| Stamp {
        modified: metadata.modified().ok(),
        length: metadata.len(),
    })
}

fn read_entry(full: &Path) -> Entry {
    let stamp = stamp_of(full);
    let contents = stamp
        .and_then(|_| std::fs::read_to_string(full).ok())
        .map(Arc::from);
    Entry { contents, stamp }
}

fn walk(root: &Path) -> Vec<String> {
    let mut found = Vec::new();
    let mut stack = vec![root.to_path_buf()];
    while let Some(next) = stack.pop() {
        let Ok(entries) = std::fs::read_dir(&next) else {
            continue;
        };
        for entry in entries.flatten() {
            let path = entry.path();
            let hidden = entry.file_name().to_string_lossy().starts_with('.');
            if path.is_dir() {
                if !hidden {
                    stack.push(path);
                }
            } else if let Ok(relative) = path.strip_prefix(root) {
                found.push(relative.to_string_lossy().replace('\\', "/"));
            }
        }
    }
    found.sort_unstable();
    found
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Sandbox(PathBuf);

    impl Sandbox {
        fn new(name: &str) -> Self {
            let unique = SystemTime::now()
                .duration_since(SystemTime::UNIX_EPOCH)
                .map_or(0, |elapsed| elapsed.as_nanos());
            let path = std::env::temp_dir().join(format!(
                "cy-project-files-{name}-{}-{unique}",
                std::process::id()
            ));
            std::fs::create_dir_all(path.join("ui")).unwrap();
            Self(path)
        }
    }

    impl Drop for Sandbox {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn a_file_asked_for_every_frame_is_read_once() {
        let sandbox = Sandbox::new("once");
        std::fs::write(sandbox.0.join("ui/hud.cyui"), "cyui 1\n").unwrap();
        let files = ProjectFiles::new(&sandbox.0);
        for _ in 0..100 {
            assert_eq!(files.source("ui/hud.cyui").as_deref(), Some("cyui 1\n"));
            assert_eq!(files.paths_with_extension(".cyui"), vec!["ui/hud.cyui"]);
        }
        assert_eq!(
            files.disk_touches(),
            2,
            "one read and one walk, however many frames asked"
        );
    }

    #[test]
    fn an_absence_is_remembered_as_well_as_a_presence() {
        let sandbox = Sandbox::new("absent");
        let files = ProjectFiles::new(&sandbox.0);
        for _ in 0..50 {
            assert!(files.source("audio/mixer.cymix").is_none());
        }
        assert_eq!(files.disk_touches(), 1);
    }

    #[test]
    fn a_change_on_disk_is_seen_at_the_next_revalidation_and_not_before() {
        let sandbox = Sandbox::new("change");
        let path = sandbox.0.join("ui/hud.cyui");
        std::fs::write(&path, "cyui 1\n").unwrap();
        let files = ProjectFiles::new(&sandbox.0);
        assert_eq!(files.source("ui/hud.cyui").as_deref(), Some("cyui 1\n"));
        let before = files.revision();

        std::fs::write(&path, "cyui 1\nwidget 1 panel\n").unwrap();
        std::fs::write(sandbox.0.join("ui/menu.cyui"), "cyui 1\n").unwrap();
        assert_eq!(
            files.source("ui/hud.cyui").as_deref(),
            Some("cyui 1\n"),
            "a frame does not go to the disk"
        );

        assert!(files.revalidate());
        assert_eq!(
            files.source("ui/hud.cyui").as_deref(),
            Some("cyui 1\nwidget 1 panel\n")
        );
        assert_eq!(
            files.paths_with_extension(".cyui"),
            vec!["ui/hud.cyui", "ui/menu.cyui"]
        );
        assert_ne!(files.revision(), before);
    }

    #[test]
    fn a_revalidation_with_nothing_changed_reads_nothing_again() {
        let sandbox = Sandbox::new("unchanged");
        std::fs::write(sandbox.0.join("ui/hud.cyui"), "cyui 1\n").unwrap();
        let files = ProjectFiles::new(&sandbox.0);
        let _ = files.source("ui/hud.cyui");
        let revision = files.revision();
        let touches = files.disk_touches();
        assert!(!files.revalidate());
        assert_eq!(
            files.disk_touches(),
            touches + 1,
            "one metadata query, no read"
        );
        assert_eq!(files.revision(), revision);
    }

    #[test]
    fn a_write_the_editor_made_is_answered_without_a_revalidation() {
        let sandbox = Sandbox::new("wrote");
        let files = ProjectFiles::new(&sandbox.0);
        assert!(files.source("audio/mixer.cymix").is_none());
        std::fs::create_dir_all(sandbox.0.join("audio")).unwrap();
        std::fs::write(sandbox.0.join("audio/mixer.cymix"), "cymix 1\n").unwrap();
        files.wrote("audio/mixer.cymix", Some("cymix 1\n"));
        assert_eq!(
            files.source("audio/mixer.cymix").as_deref(),
            Some("cymix 1\n")
        );
    }
}
