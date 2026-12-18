// SPDX-License-Identifier: MIT
//! Every forbidden editor application pattern, checked — and each check shown to fail.
//!
//! `editor-rust-application`, "Forbidden editor application patterns": ten things "SHALL NOT
//! appear, and each SHALL be checkable". `safety.rs`, `layering.rs` and `containment.rs` already
//! settle the dependency-shaped ones. This file is the rest, and the proof that all ten bite:
//!
//! * [`audit`] reads a workspace's manifests and sources and reports every occurrence of every
//!   pattern, each under the rule that names it.
//! * `the_editor_workspace_has_none_of_the_forbidden_patterns` runs it over `crates/`. This is the
//!   permanent gate: `just build-editor-check` runs it on every change.
//! * `each_forbidden_pattern_fails_the_editor_gate` runs the SAME function over
//!   `tests/fixtures/forbidden/*`, a miniature workspace per pattern that commits exactly that
//!   pattern and nothing else, and requires the audit to report it under its rule. A rule that its
//!   fixture does not trip is a rule that cannot fail.
//! * `every_specified_pattern_has_a_rule_and_a_fixture` reads the ten bullets out of the
//!   specification, so a pattern added there and not here is a red test rather than a gap.
//!
//! --- WHAT A SOURCE SCAN CAN SETTLE, AND WHERE THE LINE IS DRAWN ---------------------------------------
//!
//! "Blocking the interface thread" and "polling every frame" are properties of a running program.
//! What makes them checkable here is that the editor's interface thread runs exactly one crate's
//! code — the crate that names the interface toolkit, derived rather than named — and that crate
//! reaches state only through services. So the checks are on that crate: it may not touch the file
//! system, the network or a process, sleep, wait on a thread or a channel, call a provider, or read
//! project files except through `ProjectService`'s `cached_*` snapshot, which goes to the disk on
//! events rather than frames (`cy_editor_services::project_files`). The same shape bounds the
//! others: a view model may not own or borrow authoritative state, and a view may not call the
//! document write path or construct a service.
//!
//! Test code (`#[cfg(test)]` items) is exempt: a test that builds a sandbox on disk is not the
//! interface thread.

use std::collections::{BTreeMap, BTreeSet};
use std::path::{Path, PathBuf};

/// Crates permitted interoperation: the same three `safety.rs` audits, for the same reasons.
const AUDITED: [&str; 3] = [
    "cy-editor-sdk",
    "cy-editor-testhost",
    "cy-editor-viewport-transport",
];

/// Naming any of these makes a crate the view: the one crate whose code runs on the interface
/// thread.
const TOOLKIT: [&str; 7] = [
    "egui",
    "eframe",
    "egui_dock",
    "egui-wgpu",
    "egui-winit",
    "winit",
    "accesskit",
];

/// One rule per bullet of the specification, in its order.
const RULES: [(&str, &str); 10] = [
    (
        "engine-internals",
        "Editor code depending on C++ implementation types, standard-library containers, or engine internals",
    ),
    (
        "raw-pointer-identity",
        "Raw pointers used as editor-side identity",
    ),
    (
        "unsafe-outside-audited",
        "`unsafe` code outside audited interoperation and platform modules",
    ),
    (
        "view-model-authority",
        "A view model holding authoritative document or runtime state",
    ),
    (
        "peer-view-model",
        "A view model depending on another panel's view model",
    ),
    (
        "view-mutation",
        "A view mutating documents, services, or engine state directly",
    ),
    (
        "interface-thread-blocking",
        "Blocking the interface thread on engine, build, asset, or network work",
    ),
    (
        "per-frame-polling",
        "Polling engine or document state every interface frame",
    ),
    (
        "toolkit-in-interfaces",
        "The interface toolkit's types appearing in plugin or protocol interfaces",
    ),
    (
        "rust-abi-plugin",
        "Rust's native binary interface treated as a stable plugin contract",
    ),
];

/// Each fixture under `tests/fixtures/forbidden/`, and the rule it must trip.
const FIXTURES: [(&str, &str); 12] = [
    ("ad-hoc-engine-ffi", "engine-internals"),
    ("raw-pointer-identity", "raw-pointer-identity"),
    ("unsafe-in-a-service", "unsafe-outside-audited"),
    ("view-model-authority", "view-model-authority"),
    ("inspector-calls-the-hierarchy", "peer-view-model"),
    ("view-writes-a-document", "view-mutation"),
    ("shell-owned-service", "view-mutation"),
    ("ui-thread-provider-call", "interface-thread-blocking"),
    ("ui-thread-file-read", "interface-thread-blocking"),
    ("panel-reads-the-disk-every-frame", "per-frame-polling"),
    ("toolkit-in-the-protocol", "toolkit-in-interfaces"),
    ("rust-abi-plugin", "rust-abi-plugin"),
];

// --- The patterns ------------------------------------------------------------------------------------

/// Foreign-function and engine-internal spellings, outside the audited crates.
const ENGINE_INTERNALS: [&str; 9] = [
    "extern \"C\"",
    "#[link(",
    "generated::ffi",
    "cy_editor_sdk::generated",
    "std::ffi::c_",
    "core::ffi::c_",
    "std::os::raw::",
    "libc::",
    "cxx::",
];

/// Dependencies that are interoperation by definition.
const INTEROP_DEPENDENCIES: [&str; 4] = ["libc", "cxx", "bindgen", "libloading"];

/// An address taken or held, outside the audited crates.
const RAW_POINTERS: [&str; 6] = [
    "*const ", "*mut ", "as_ptr()", "addr_of!", "ptr::eq(", "ptr_eq(",
];

/// Types that ARE authoritative state. A view model may hold none of them, owned or borrowed.
const AUTHORITATIVE: [&str; 12] = [
    "Editor",
    "Document",
    "DocumentContent",
    "DocumentService",
    "Selection",
    "SelectionService",
    "RuntimeSession",
    "ProjectService",
    "History",
    "WorkspaceService",
    "OperationService",
    "Session",
];

/// The document write path. A view hands an intent to a command; it does not call these.
const DOCUMENT_WRITES: [&str; 11] = [
    ".with_transaction(",
    ".begin_transaction(",
    ".commit_transaction(",
    ".create_node(",
    ".delete_node(",
    ".add_component(",
    ".remove_component(",
    ".set_field(",
    ".set_name(",
    ".reparent_node(",
    ".record(",
];

/// Work that blocks the calling thread.
const BLOCKING: [&str; 16] = [
    "std::fs::",
    "fs::read",
    "fs::write",
    "File::open",
    "File::create",
    "read_to_string(",
    "std::net::",
    "TcpStream",
    "UnixStream",
    "process::Command",
    "thread::sleep",
    ".join()",
    ".recv()",
    "block_on(",
    ".wait()",
    "Command::new(\"",
];

/// Providers whose methods do engine, build, asset or source-control work synchronously. The view
/// reaches them through a service's operation, never by name.
const PROVIDERS: [&str; 5] = [
    "SourceControlProvider",
    "CommandRunner",
    "ModuleBuilder",
    "ImportRunner",
    "LightmapBaker",
];

/// Project reads that go to the disk. The view reads the `cached_*` snapshot instead.
const DISK_READS: [&str; 6] = [
    ".read_source(",
    ".source_exists(",
    ".paths_with_extension(",
    ".source_paths(",
    ".source_is_restorable(",
    ".service_request(",
];

// --- The workspace model -----------------------------------------------------------------------------

/// One member, read from its manifest and sources.
struct Member {
    name: String,
    path: PathBuf,
    dependencies: BTreeSet<String>,
    crate_types: Vec<String>,
    sources: Vec<Source>,
}

/// One source file with its test items removed and its comments blanked.
struct Source {
    path: PathBuf,
    module: String,
    root: bool,
    lines: Vec<String>,
}

/// One reported occurrence.
#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
struct Finding {
    rule: &'static str,
    location: String,
    found: String,
}

impl std::fmt::Display for Finding {
    fn fmt(&self, formatter: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(
            formatter,
            "[{}] {}: {}",
            self.rule, self.location, self.found
        )
    }
}

fn members(crates: &Path) -> Vec<Member> {
    let mut members = Vec::new();
    for entry in std::fs::read_dir(crates).expect("a crates directory") {
        let path = entry.expect("a readable directory entry").path();
        let manifest = path.join("Cargo.toml");
        if manifest.is_file() {
            members.push(member(&path, &std::fs::read_to_string(manifest).unwrap()));
        }
    }
    members.sort_by(|left, right| left.name.cmp(&right.name));
    members
}

fn member(path: &Path, manifest: &str) -> Member {
    let mut name = String::new();
    let mut dependencies = BTreeSet::new();
    let mut crate_types = Vec::new();
    let mut section = String::new();
    for line in manifest.lines().map(str::trim) {
        if line.starts_with('[') && line.ends_with(']') {
            section = line.trim_matches(['[', ']']).to_string();
            continue;
        }
        let Some((key, value)) = line.split_once('=') else {
            continue;
        };
        let (key, value) = (key.trim(), value.trim());
        if section == "package" && key == "name" {
            name = value.trim_matches('"').to_string();
        } else if section == "lib" && key == "crate-type" {
            crate_types = quoted(value);
        } else if section.ends_with("dependencies") && !section.starts_with("dev-") {
            dependencies.insert(key.to_string());
        }
    }
    Member {
        name,
        path: path.to_path_buf(),
        dependencies,
        crate_types,
        sources: sources(&path.join("src")),
    }
}

fn quoted(value: &str) -> Vec<String> {
    value
        .split('"')
        .skip(1)
        .step_by(2)
        .map(ToString::to_string)
        .collect()
}

fn sources(directory: &Path) -> Vec<Source> {
    let mut found = Vec::new();
    let mut stack = vec![directory.to_path_buf()];
    while let Some(next) = stack.pop() {
        let Ok(entries) = std::fs::read_dir(&next) else {
            continue;
        };
        for entry in entries.flatten() {
            let path = entry.path();
            if path.is_dir() {
                stack.push(path);
            } else if path.extension().is_some_and(|extension| extension == "rs") {
                let text = std::fs::read_to_string(&path).expect("a readable source");
                found.push(Source {
                    module: module_of(directory, &path),
                    root: path == directory.join("lib.rs") || path == directory.join("main.rs"),
                    lines: without_tests(&text),
                    path,
                });
            }
        }
    }
    found.sort_by(|left, right| left.path.cmp(&right.path));
    found
}

/// The top-level module a file belongs to: `src/inspector.rs` and `src/inspector/rows.rs` are both
/// `inspector`.
fn module_of(directory: &Path, path: &Path) -> String {
    let relative = path.strip_prefix(directory).unwrap_or(path);
    let first = relative
        .components()
        .next()
        .map(|component| component.as_os_str().to_string_lossy().into_owned())
        .unwrap_or_default();
    first.trim_end_matches(".rs").to_string()
}

/// The file's code with comments blanked and every `#[cfg(test)]` item removed. Line numbers are
/// kept: a removed line is an empty one.
fn without_tests(text: &str) -> Vec<String> {
    let mut lines: Vec<String> = text.lines().map(code_of).collect();
    let mut index = 0;
    while index < lines.len() {
        if lines[index].trim() == "#[cfg(test)]" {
            let end = item_end(&lines, index + 1).min(lines.len() - 1);
            for line in &mut lines[index..=end] {
                line.clear();
            }
            index = end;
        }
        index += 1;
    }
    lines
}

/// The last line of the item that starts at or after `start`, by brace depth.
fn item_end(lines: &[String], start: usize) -> usize {
    let mut depth = 0_i64;
    let mut opened = false;
    for (offset, line) in lines.iter().enumerate().skip(start) {
        for character in line.chars() {
            match character {
                '{' => {
                    depth += 1;
                    opened = true;
                }
                '}' => depth -= 1,
                _ => {}
            }
        }
        let item_without_body = !opened && line.trim_end().ends_with(';');
        if (opened && depth <= 0) || item_without_body {
            return offset;
        }
    }
    lines.len().saturating_sub(1)
}

/// A line without its comment. Strings are kept, so a forbidden spelling inside a string literal is
/// still reported: a string is where `Command::new("git")` keeps its provider.
fn code_of(line: &str) -> String {
    let mut in_string = false;
    let mut previous = '\0';
    for (offset, character) in line.char_indices() {
        if character == '"' && previous != '\\' {
            in_string = !in_string;
        }
        if !in_string && character == '/' && previous == '/' {
            return line[..offset - 1].to_string();
        }
        previous = character;
    }
    line.to_string()
}

// --- The audit ---------------------------------------------------------------------------------------

/// Every forbidden pattern in the workspace whose members live in `crates`.
fn audit(crates: &Path) -> Vec<Finding> {
    let members = members(crates);
    let mut findings = Vec::new();
    for member in &members {
        let audited = AUDITED.contains(&member.name.as_str());
        let view = member
            .dependencies
            .iter()
            .any(|dependency| TOOLKIT.contains(&dependency.as_str()));
        if !audited {
            interoperation(member, &mut findings);
        }
        if view {
            interface_thread(member, &mut findings);
        } else {
            toolkit_outside_the_view(member, &mut findings);
        }
        if member.name.ends_with("-viewmodels") {
            view_models(member, &mut findings);
        }
        plugin_contract(member, audited, &mut findings);
    }
    findings.sort();
    findings
}

fn interoperation(member: &Member, findings: &mut Vec<Finding>) {
    for dependency in &member.dependencies {
        if INTEROP_DEPENDENCIES.contains(&dependency.as_str()) {
            findings.push(Finding {
                rule: "engine-internals",
                location: format!("{}/Cargo.toml", member.path.display()),
                found: format!("depends on {dependency}"),
            });
        }
    }
    scan(member, "engine-internals", &ENGINE_INTERNALS, findings);
    scan(member, "raw-pointer-identity", &RAW_POINTERS, findings);
    scan(member, "unsafe-outside-audited", &["unsafe "], findings);
    for source in member.sources.iter().filter(|source| source.root) {
        if !source
            .lines
            .iter()
            .any(|line| line.contains("#![forbid(unsafe_code)]"))
        {
            findings.push(Finding {
                rule: "unsafe-outside-audited",
                location: source.path.display().to_string(),
                found: "the crate root does not forbid unsafe code".into(),
            });
        }
    }
}

fn interface_thread(member: &Member, findings: &mut Vec<Finding>) {
    scan(member, "view-mutation", &DOCUMENT_WRITES, findings);
    scan(member, "interface-thread-blocking", &BLOCKING, findings);
    scan(member, "interface-thread-blocking", &PROVIDERS, findings);
    scan(member, "per-frame-polling", &DISK_READS, findings);
    each_line(member, findings, |line| {
        constructs_a_service(line).map(|found| ("view-mutation", found))
    });
}

/// `XService::new(`, `XService::default(`, `XService {`, `Editor::new(` or `struct XService`: a
/// view that makes or defines a service owns state the services are the only home for.
fn constructs_a_service(line: &str) -> Option<String> {
    for word in identifiers(line) {
        let is_service = word.ends_with("Service") && word.len() > "Service".len();
        if !(is_service || word == "Editor") {
            continue;
        }
        let after = line
            .split(word.as_str())
            .nth(1)
            .unwrap_or_default()
            .trim_start();
        let constructed = after.starts_with("::new(") || after.starts_with("::default(");
        let defined = is_service && line.contains(&format!("struct {word}"));
        if constructed || defined {
            return Some(line.trim().to_string());
        }
    }
    None
}

fn toolkit_outside_the_view(member: &Member, findings: &mut Vec<Finding>) {
    let spellings: Vec<String> = TOOLKIT
        .iter()
        .map(|name| format!("{}::", name.replace('-', "_")))
        .collect();
    let spellings: Vec<&str> = spellings.iter().map(String::as_str).collect();
    scan(member, "toolkit-in-interfaces", &spellings, findings);
}

fn view_models(member: &Member, findings: &mut Vec<Finding>) {
    // Which module defines which view model, so a reference can be told from a definition.
    let mut defined: BTreeMap<String, String> = BTreeMap::new();
    for source in &member.sources {
        for line in &source.lines {
            if let Some(name) = defined_view_model(line) {
                defined.insert(name, source.module.clone());
            }
        }
    }
    for source in &member.sources {
        let mut in_struct = false;
        for (number, line) in source.lines.iter().enumerate() {
            let location = format!("{}:{}", source.path.display(), number + 1);
            for word in identifiers(line) {
                // The crate root re-exports every view model; that is the crate's surface, not one
                // panel naming another.
                let peer = defined
                    .get(&word)
                    .is_some_and(|home| *home != source.module);
                if peer && !source.root {
                    findings.push(Finding {
                        rule: "peer-view-model",
                        location: location.clone(),
                        found: format!("{} names {word}", source.module),
                    });
                }
            }
            if line.contains("struct ") && line.trim_end().ends_with('{') {
                in_struct = true;
            } else if line.trim() == "}" {
                in_struct = false;
            } else if in_struct && let Some(found) = authoritative_field(line) {
                findings.push(Finding {
                    rule: "view-model-authority",
                    location,
                    found,
                });
            }
        }
    }
}

fn defined_view_model(line: &str) -> Option<String> {
    let after = line.split("struct ").nth(1)?;
    let name: String = after
        .chars()
        .take_while(|character| character.is_alphanumeric() || *character == '_')
        .collect();
    name.ends_with("ViewModel").then_some(name)
}

/// A field whose type names authoritative state, owned or borrowed.
fn authoritative_field(line: &str) -> Option<String> {
    let (_, kind) = line.split_once(':')?;
    identifiers(kind)
        .into_iter()
        .find(|word| AUTHORITATIVE.contains(&word.as_str()))
        .map(|word| format!("a field holds {word}: {}", line.trim()))
}

fn plugin_contract(member: &Member, audited: bool, findings: &mut Vec<Finding>) {
    for crate_type in &member.crate_types {
        let rust_abi = crate_type == "dylib";
        let foreign = crate_type == "cdylib" && !audited;
        if rust_abi || foreign {
            findings.push(Finding {
                rule: "rust-abi-plugin",
                location: format!("{}/Cargo.toml", member.path.display()),
                found: format!("crate-type {crate_type}"),
            });
        }
    }
    if !audited {
        scan(
            member,
            "rust-abi-plugin",
            &["#[no_mangle]", "#[unsafe(no_mangle)]", "extern \"Rust\""],
            findings,
        );
    }
}

fn scan(member: &Member, rule: &'static str, patterns: &[&str], findings: &mut Vec<Finding>) {
    each_line(member, findings, |line| {
        patterns
            .iter()
            .find(|pattern| line.contains(**pattern))
            .map(|pattern| (rule, (*pattern).to_string()))
    });
}

fn each_line(
    member: &Member,
    findings: &mut Vec<Finding>,
    mut check: impl FnMut(&str) -> Option<(&'static str, String)>,
) {
    for source in &member.sources {
        for (number, line) in source.lines.iter().enumerate() {
            if let Some((rule, found)) = check(line) {
                findings.push(Finding {
                    rule,
                    location: format!("{}:{}", source.path.display(), number + 1),
                    found,
                });
            }
        }
    }
}

fn identifiers(text: &str) -> Vec<String> {
    text.split(|character: char| !(character.is_alphanumeric() || character == '_'))
        .filter(|word| !word.is_empty())
        .map(ToString::to_string)
        .collect()
}

// --- The tests ---------------------------------------------------------------------------------------

fn here() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
}

#[test]
fn the_editor_workspace_has_none_of_the_forbidden_patterns() {
    // `CY_EDITOR_AUDIT_CRATES` audits another tree's `crates/` with the same rules, which is how
    // the audit is shown red on a revision that still had the patterns.
    let crates = std::env::var_os("CY_EDITOR_AUDIT_CRATES").map_or_else(
        || here().parent().expect("crates/").to_path_buf(),
        PathBuf::from,
    );
    assert!(
        members(&crates).len() >= 8,
        "the audit found too few members to be reading the workspace"
    );
    let findings = audit(&crates);
    assert!(
        findings.is_empty(),
        "editor-rust-application forbids these patterns, and the workspace has them:\n  {}\n\nEach \
         rule's fixture under tests/fixtures/forbidden/ shows the shape that trips it and the \
         module note of tests/forbidden_patterns.rs says what to do instead.",
        findings
            .iter()
            .map(ToString::to_string)
            .collect::<Vec<_>>()
            .join("\n  ")
    );
}

#[test]
fn each_forbidden_pattern_fails_the_editor_gate() {
    let root = here().join("tests/fixtures/forbidden");
    let mut wrong = Vec::new();
    for (fixture, rule) in FIXTURES {
        let crates = root.join(fixture).join("crates");
        assert!(crates.is_dir(), "the fixture {fixture} is missing");
        let rules: BTreeSet<&str> = audit(&crates).iter().map(|finding| finding.rule).collect();
        if rules != BTreeSet::from([rule]) {
            wrong.push(format!(
                "{fixture}: expected exactly [{rule}], got {rules:?}"
            ));
        }
    }
    assert!(
        wrong.is_empty(),
        "a fixture did not trip exactly its rule:\n  {}",
        wrong.join("\n  ")
    );
}

#[test]
fn every_specified_pattern_has_a_rule_and_a_fixture() {
    let specification = here().join("../../../openspec/specs/editor-rust-application/spec.md");
    let text = std::fs::read_to_string(&specification).expect("the specification is readable");
    let section = text
        .split("### Requirement: Forbidden editor application patterns")
        .nth(1)
        .and_then(|rest| rest.split("####").next())
        .expect("the requirement is in the specification");
    let bullets: Vec<&str> = section
        .lines()
        .filter_map(|line| line.strip_prefix("- "))
        .map(str::trim)
        .collect();
    let described: Vec<&str> = RULES.iter().map(|(_, bullet)| *bullet).collect();
    assert_eq!(
        bullets, described,
        "the specification's forbidden patterns and this file's rules have drifted apart"
    );
    for (rule, _) in RULES {
        assert!(
            FIXTURES.iter().any(|(_, tripped)| *tripped == rule),
            "{rule} has no fixture, so nothing shows it can fail"
        );
    }
}

#[test]
fn the_spec_scenario_flags_the_inspector_calling_the_hierarchy() {
    // "WHEN a change would have the inspector panel call the hierarchy panel's view model THEN it
    // SHALL be flagged against this requirement."
    let crates = here().join("tests/fixtures/forbidden/inspector-calls-the-hierarchy/crates");
    let findings = audit(&crates);
    assert!(
        findings
            .iter()
            .any(|finding| finding.rule == "peer-view-model"
                && finding.location.contains("inspector.rs")
                && finding.found.contains("HierarchyViewModel")),
        "{findings:?}"
    );
}

#[test]
fn test_code_and_comments_are_not_the_interface_thread() {
    let lines = without_tests(
        "fn draw() {}\n// std::fs::read in a comment\n#[cfg(test)]\nmod tests {\n    fn sandbox() { \
         std::fs::write(\"x\", \"y\").unwrap(); }\n}\nfn after() {}\n",
    );
    assert!(
        lines.iter().all(|line| !line.contains("std::fs")),
        "{lines:?}"
    );
    assert!(lines.iter().any(|line| line.contains("fn after")));
}
