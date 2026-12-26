// SPDX-License-Identifier: MIT
//! What a project calls its game: the settings `project.name`, `project.version` and `project.icon`.
//!
//! They are kept in the project's manifest, `project.json`, because that is what says what a project
//! is, and `just package world` reads them there (`tools/ship/identity.py`). Setting one writes the
//! file at once and changes nothing else in it.
//!
//! A name or a version is refused here for the reasons the packager would refuse it: both are held to
//! `tools/ship/identity_cases.json`. An icon is decoded when it is set; the packager decodes it again,
//! because the file can change afterwards.

use cy_editor_core::problem::{Problem, Result};
use cy_editor_json::{Json, parse, with_text_member};

use crate::ProjectService;
use crate::settings::{Declaration, Scope, SettingValue, SettingsService};

/// Longer than any title, and short enough that a name, a version and a target fit a file name.
const LONGEST: usize = 64;
/// What some system the project may be opened on cannot have in a file name.
const FORBIDDEN: &str = "/\\:*?\"<>|";
/// The sizes desktops look an icon up by.
const ICON_SIZES: [u32; 4] = [64, 128, 256, 512];

/// The settings kept in the manifest, and the member each one is.
const MEMBERS: [(&str, &str); 3] = [
    ("project.name", "name"),
    ("project.version", "version"),
    ("project.icon", "icon"),
];

/// The settings themselves, for the catalogue.
pub(crate) fn declarations() -> [Declaration; 3] {
    let declare = |key: &str, summary: &str, fallback: &str| Declaration {
        key: key.to_owned(),
        summary: summary.to_owned(),
        scope: Scope::Project,
        default: SettingValue::Text(fallback.to_owned()),
        per_platform: false,
    };
    [
        declare(
            "project.name",
            "what this project and its packaged game are called: the window, the program, and the \
             folder a player's files are in",
            "untitled",
        ),
        declare(
            "project.version",
            "the packaged game's version, such as 1.2.0; empty packages it under the engine's",
            "",
        ),
        declare(
            "project.icon",
            "the packaged game's icon: a square PNG of the project, 64, 128, 256 or 512 pixels \
             across, named from the project's folder",
            "",
        ),
    ]
}

/// The manifest's member a setting is, for the ones that live there.
#[must_use]
pub fn member_of(key: &str) -> Option<&'static str> {
    MEMBERS
        .iter()
        .find(|(setting, _)| *setting == key)
        .map(|(_, member)| *member)
}

/// Why a game cannot be called `name`, which is also its folder's and its files' name.
#[must_use]
pub fn name_problem(name: &str) -> Option<String> {
    if name.len() > LONGEST {
        return Some(format!("it is longer than {LONGEST} bytes"));
    }
    if let Some(held) = name
        .chars()
        .find(|character| FORBIDDEN.contains(*character))
    {
        return Some(format!("a file name cannot hold '{held}'"));
    }
    if name.chars().any(char::is_control) {
        return Some(
            "a file name cannot hold a line break or another control character".to_string(),
        );
    }
    if name.starts_with([' ', '.', '-']) || name.ends_with([' ', '.']) {
        return Some(
            "a file name cannot start with a space, a dot or a dash, or end with a space or a dot"
                .to_string(),
        );
    }
    if is_device(name) {
        return Some("Windows keeps that name for a device".to_string());
    }
    if !name.chars().any(char::is_alphanumeric) {
        return Some("it has no letter or digit to name the program by".to_string());
    }
    None
}

/// Windows gives these names to devices, whatever follows the first dot.
fn is_device(name: &str) -> bool {
    let stem = name.split('.').next().unwrap_or_default().to_lowercase();
    let numbered = ["com", "lpt"].iter().any(|port| {
        stem.strip_prefix(port)
            .is_some_and(|rest| rest.len() == 1 && rest.bytes().all(|byte| byte.is_ascii_digit()))
    });
    numbered || ["con", "prn", "aux", "nul"].contains(&stem.as_str())
}

/// Why `version` is not one: `tools/release/release.py`'s rule, which the packager applies.
#[must_use]
pub fn version_problem(version: &str) -> Option<String> {
    let (numbers, suffix) = version.find(['-', '+']).map_or((version, None), |at| {
        (&version[..at], Some(&version[at + 1..]))
    });
    let parts: Vec<&str> = numbers.split('.').collect();
    let whole = parts.len() == 3
        && parts.iter().all(|part| {
            !part.is_empty()
                && part.bytes().all(|byte| byte.is_ascii_digit())
                && (part.len() == 1 || !part.starts_with('0'))
        });
    let named = suffix.is_none_or(|suffix| {
        !suffix.is_empty()
            && suffix
                .bytes()
                .all(|byte| byte.is_ascii_alphanumeric() || b".-".contains(&byte))
    });
    (!whole || !named || version.len() > LONGEST)
        .then(|| "a version is three numbers, such as 1.2.0, with an optional -suffix".to_string())
}

/// Why the project's file `icon` cannot be the game's icon.
fn icon_problem(project: &ProjectService, icon: &str) -> Option<String> {
    let path = match project.resolve(icon) {
        Ok(path) if !icon.contains(['\\', ':']) => path,
        _ => return Some("an icon is a file of the project, named from its folder".to_string()),
    };
    let Ok(bytes) = std::fs::read(path) else {
        return Some("the project has no such file".to_string());
    };
    let image = match image::load_from_memory_with_format(&bytes, image::ImageFormat::Png) {
        Ok(image) => image,
        Err(error) => return Some(format!("it does not read as a PNG image: {error}")),
    };
    let (width, height) = (image.width(), image.height());
    (width != height || !ICON_SIZES.contains(&width)).then(|| {
        format!("it is {width}x{height}, and an icon is square, 64, 128, 256 or 512 pixels across")
    })
}

/// Where the manifest keeps the three: at its top in the editor's shape, and under `project` in the
/// shape `tools/project/schema.py` validates.
fn section(document: &Json) -> (&Json, &'static [&'static str]) {
    match document.get("project") {
        inner @ Json::Object(_) => (inner, &["project"]),
        _ => (document, &[]),
    }
}

/// Write one member of the project's manifest, or take it out.
fn write(project: &mut ProjectService, member: &str, value: Option<&str>) -> Result<()> {
    let text = project.read_source(ProjectService::MANIFEST)?;
    let document = parse(&text)?;
    let edited = with_text_member(&text, section(&document).1, member, value)?;
    project.put_source(ProjectService::MANIFEST, Some(&edited))
}

fn check(project: &ProjectService, key: &str, value: &str) -> Result<()> {
    let why = match key {
        "project.name" => name_problem(value),
        "project.version" => version_problem(value),
        _ => icon_problem(project, value),
    };
    why.map_or(Ok(()), |why| {
        Err(Problem::new(format!("set {key} to {value:?}"), why)
            .with_remedy("choose another; a packaged game carries it"))
    })
}

impl SettingsService {
    /// Show what the manifest of the project just opened declares. A manifest that does not read, or a
    /// member that is not text, declares nothing here, and the packager says what is wrong with it.
    pub(crate) fn take_identity(&mut self, project: &ProjectService) {
        let document = project
            .read_source(ProjectService::MANIFEST)
            .and_then(|text| parse(&text))
            .unwrap_or_default();
        for (key, member) in MEMBERS {
            let _ = match section(&document).0.get(member).as_text() {
                Some(value) if !value.is_empty() => {
                    self.set_project(key, SettingValue::Text(value.to_string()))
                }
                _ => self.reset(key),
            };
        }
    }

    /// Set a project setting, in the manifest too when it is one of those kept there. Empty text
    /// takes it out of the manifest.
    pub(crate) fn declare_project(
        &mut self,
        project: &mut ProjectService,
        key: &str,
        value: SettingValue,
    ) -> Result<()> {
        let (Some(member), SettingValue::Text(text)) = (member_of(key), &value) else {
            return self.set_project(key, value);
        };
        if text.is_empty() {
            return self.withdraw_project(project, key);
        }
        check(project, key, text)?;
        write(project, member, Some(text))?;
        self.set_project(key, value)
    }

    /// Return a project setting to its default, and take it out of the manifest when it is there.
    pub(crate) fn withdraw_project(
        &mut self,
        project: &mut ProjectService,
        key: &str,
    ) -> Result<()> {
        if let Some(member) = member_of(key)
            && project.source_exists(ProjectService::MANIFEST)
        {
            write(project, member, None)?;
        }
        self.reset(key)
    }
}

#[cfg(test)]
#[path = "project_identity/tests.rs"]
mod tests;
