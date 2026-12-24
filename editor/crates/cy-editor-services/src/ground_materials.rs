// SPDX-License-Identifier: MIT
//! The ground materials the engine ships, as a terrain names them: `engine:ground/<name>`.
//!
//! They are `content/terrain/textures/materials.txt` and the images beside it. That is content of
//! the engine and not of the project being edited, so it is looked for above the editor first, where
//! a packaged editor has it, and then above the current directory. The hosted runtime finds the same
//! list by the same rule: `samples/05b-editor-window/runtime/ground_materials.cpp`.

use std::path::{Path, PathBuf};
use std::sync::OnceLock;

use cy_editor_core::problem::{Problem, Result};

const SCHEME: &str = "engine:ground/";
const FOLDER: &str = "content/terrain/textures";
const LIST: &str = "materials.txt";
/// The images of one material, after its name.
const IMAGES: [&str; 3] = ["_albedo.png", "_normal.png", "_data.png"];

/// One shipped material.
#[derive(Clone, PartialEq, Debug)]
pub struct GroundMaterial {
    /// Its name in a reference and in its files' names.
    pub name: String,
    /// Its name in the interface.
    pub label: String,
    /// What it averages to, linear. Its image is the variation about that.
    pub colour: [f32; 3],
    /// Metres one repeat of its textures covers.
    pub metres: f32,
}

impl GroundMaterial {
    /// What a terrain or a layer records to use it.
    #[must_use]
    pub fn reference(&self) -> String {
        format!("{SCHEME}{}", self.name)
    }
}

/// The shipped materials and the directory they are in.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct GroundMaterials {
    folder: PathBuf,
    materials: Vec<GroundMaterial>,
}

impl GroundMaterials {
    /// This installation's: `CY_ENGINE_CONTENT_ROOT` when it is set, else as the module comment says.
    pub fn installed() -> &'static Self {
        static FOUND: OnceLock<GroundMaterials> = OnceLock::new();
        FOUND.get_or_init(|| {
            if let Some(named) = std::env::var_os("CY_ENGINE_CONTENT_ROOT") {
                return Self::above(Path::new(&named)).unwrap_or_default();
            }
            [std::env::current_exe(), std::env::current_dir()]
                .into_iter()
                .flatten()
                .find_map(|start| Self::above(&start))
                .unwrap_or_default()
        })
    }

    /// The ones in the nearest directory at or above `start` that has them.
    #[must_use]
    pub fn above(start: &Path) -> Option<Self> {
        start.ancestors().find_map(|directory| {
            let folder = directory.join(FOLDER);
            let list = std::fs::read_to_string(folder.join(LIST)).ok()?;
            Some(Self {
                folder,
                materials: list.lines().filter_map(parse).collect(),
            })
        })
    }

    /// Every material, in the order the interface lists them.
    #[must_use]
    pub fn materials(&self) -> &[GroundMaterial] {
        &self.materials
    }

    /// The material a reference names.
    #[must_use]
    pub fn named(&self, reference: &str) -> Option<&GroundMaterial> {
        let name = reference.strip_prefix(SCHEME)?;
        self.materials.iter().find(|material| material.name == name)
    }

    /// Where a material's colour is.
    #[must_use]
    pub fn albedo(&self, material: &GroundMaterial) -> PathBuf {
        self.folder.join(format!("{}{}", material.name, IMAGES[0]))
    }

    /// The first of a material's images that is not there.
    #[must_use]
    pub fn missing_image(&self, material: &GroundMaterial) -> Option<PathBuf> {
        IMAGES
            .iter()
            .map(|suffix| self.folder.join(format!("{}{suffix}", material.name)))
            .find(|path| !path.is_file())
    }

    /// Refuse a reference to a shipped material that does not exist. Any other reference passes.
    pub fn check(&self, reference: &str) -> Result<()> {
        if !is_shipped(reference) || self.named(reference).is_some() {
            return Ok(());
        }
        let problem = Problem::new(
            "use a shipped ground material",
            format!("there is no {reference}"),
        );
        Err(if self.materials.is_empty() {
            problem.with_remedy(format!("this installation has no {FOLDER}/{LIST}"))
        } else {
            let known: Vec<String> = self
                .materials
                .iter()
                .map(GroundMaterial::reference)
                .collect();
            problem.with_remedy(format!("use one of {}", known.join(", ")))
        })
    }
}

/// Whether a reference is for a shipped material rather than a file of the project.
#[must_use]
pub fn is_shipped(reference: &str) -> bool {
    reference.starts_with(SCHEME)
}

/// One row of the list: name, colour, metres, pattern, then the label. Comments and broken rows are nothing.
fn parse(line: &str) -> Option<GroundMaterial> {
    if line.starts_with('#') {
        return None;
    }
    let mut words = line.split_whitespace();
    let name = words.next()?.to_string();
    let mut number = || words.next()?.parse::<f32>().ok();
    let colour = [number()?, number()?, number()?];
    let metres = number()?;
    let _pattern = words.next()?;
    let label = words.collect::<Vec<_>>().join(" ");
    (metres > 0.0 && !label.is_empty()).then_some(GroundMaterial {
        name,
        label,
        colour,
        metres,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn repository() -> PathBuf {
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../..")
    }

    #[test]
    fn the_repository_ships_the_seven_grounds_with_every_image() {
        let shipped = GroundMaterials::above(&repository()).expect("the list is in the repository");
        let names: Vec<&str> = shipped
            .materials()
            .iter()
            .map(|material| material.name.as_str())
            .collect();
        assert_eq!(
            names,
            ["grass", "dirt", "rock", "sand", "gravel", "meadow", "field"]
        );
        for material in shipped.materials() {
            assert_eq!(shipped.missing_image(material), None, "{material:?}");
            assert_eq!(shipped.named(&material.reference()), Some(material));
        }
        assert_eq!(shipped.materials()[6].label, "Ploughed field");
    }

    /// A packaged editor: a directory of its own with the content beside the program's, and nothing of
    /// the repository above it.
    #[test]
    fn a_packaged_editor_finds_its_own_copy_and_names_the_image_it_lacks() {
        let package = std::env::temp_dir().join(format!("cy-ground-{}", std::process::id()));
        let folder = package.join(FOLDER);
        std::fs::create_dir_all(&folder).unwrap();
        std::fs::create_dir_all(package.join("bin")).unwrap();
        std::fs::write(
            folder.join(LIST),
            "# a comment\nclay 0.5 0.2 0.1 2.5 free Red clay\nbroken\nflat 1 1 1 0 free Flat\n",
        )
        .unwrap();
        for suffix in ["_albedo.png", "_normal.png"] {
            std::fs::write(folder.join(format!("clay{suffix}")), []).unwrap();
        }
        let found = GroundMaterials::above(&package.join("bin/cyberdyne-editor"));
        let lacks = found
            .as_ref()
            .and_then(|found| found.missing_image(found.materials().first()?));
        std::fs::remove_dir_all(&package).unwrap();
        let found = found.expect("the package has a list");
        assert_eq!(found.materials().len(), 1, "{:?}", found.materials());
        assert_eq!(found.materials()[0].label, "Red clay");
        assert_eq!(lacks, Some(folder.join("clay_data.png")));
    }

    #[test]
    fn an_unknown_shipped_ground_is_refused_with_the_ones_there_are() {
        let shipped = GroundMaterials::above(&repository()).unwrap();
        assert!(shipped.check("engine:ground/grass").is_ok());
        assert!(shipped.check("materials/lava.cymat").is_ok());
        let refusal = shipped.check("engine:ground/lava").unwrap_err().to_string();
        assert!(refusal.contains("engine:ground/lava"), "{refusal}");
        assert!(refusal.contains("engine:ground/gravel"), "{refusal}");
        let none = GroundMaterials::default()
            .check("engine:ground/grass")
            .unwrap_err()
            .to_string();
        assert!(none.contains(LIST), "{none}");
    }
}
