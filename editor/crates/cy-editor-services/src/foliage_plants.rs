// SPDX-License-Identifier: MIT
//! The species the foliage brush paints: `content/vegetation/plants.txt`.
//!
//! The list is content of the engine and is found as the ground materials' is
//! ([`crate::ground_materials`]). Its order is the order a `foliage.evaluate` request names species in.

use std::path::Path;
use std::sync::OnceLock;

use cy_editor_core::problem::{Problem, Result};

const LIST: &str = "content/vegetation/plants.txt";
/// The key an erase stroke records when it erases every species.
pub const EVERY_PLANT: &str = "*";

/// One species that can be painted.
#[derive(Clone, PartialEq, Debug)]
pub struct Plant {
    /// Its name in a stroke, and in its model's file name.
    pub key: String,
    /// Its name in the interface.
    pub label: String,
    /// Whether it is drawn as blades over an area. The numbers below are then not used.
    pub grass: bool,
    /// Metres between two of it.
    pub spacing: f32,
    /// The least and greatest size, as a share of the model's own.
    pub scale: [f32; 2],
    /// The most one leans, in degrees.
    pub lean: f32,
}

/// The listed species.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct Plants {
    plants: Vec<Plant>,
}

impl Plants {
    /// This installation's: `CY_ENGINE_CONTENT_ROOT` when it is set, else the nearest above the
    /// editor, else above the current directory.
    pub fn installed() -> &'static Self {
        static FOUND: OnceLock<Plants> = OnceLock::new();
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

    /// The ones in the nearest directory at or above `start` that has a list.
    #[must_use]
    pub fn above(start: &Path) -> Option<Self> {
        start.ancestors().find_map(|directory| {
            let list = std::fs::read_to_string(directory.join(LIST)).ok()?;
            Some(Self {
                plants: list.lines().filter_map(parse).collect(),
            })
        })
    }

    /// Every species, in the list's order.
    #[must_use]
    pub fn all(&self) -> &[Plant] {
        &self.plants
    }

    /// Where a species is in the list.
    #[must_use]
    pub fn position(&self, key: &str) -> Option<usize> {
        self.plants.iter().position(|plant| plant.key == key)
    }

    /// What the interface calls a stroke's plant.
    #[must_use]
    pub fn label<'a>(&'a self, key: &'a str) -> &'a str {
        if key == EVERY_PLANT {
            return "Every plant";
        }
        self.position(key).map_or(key, |at| &self.plants[at].label)
    }

    /// Refuse a species that is not listed.
    pub fn check(&self, key: &str) -> Result<()> {
        if self.position(key).is_some() {
            return Ok(());
        }
        let problem = Problem::new("paint foliage", format!("there is no plant {key:?}"));
        Err(if self.plants.is_empty() {
            problem.with_remedy(format!("this installation has no {LIST}"))
        } else {
            let known: Vec<&str> = self.plants.iter().map(|plant| plant.key.as_str()).collect();
            problem.with_remedy(format!("use one of {}", known.join(", ")))
        })
    }
}

/// One row of the list. Comments and broken rows are nothing.
fn parse(line: &str) -> Option<Plant> {
    if line.starts_with('#') {
        return None;
    }
    let mut words = line.split_whitespace();
    let key = words.next()?.to_string();
    let grass = match words.next()? {
        "plant" => false,
        "grass" => true,
        _ => return None,
    };
    let mut number = || words.next()?.parse::<f32>().ok();
    let (spacing, scale, lean) = (number()?, [number()?, number()?], number()?);
    let label = words.collect::<Vec<_>>().join(" ");
    let usable = grass || (spacing > 0.0 && scale[0] > 0.0 && scale[0] <= scale[1]);
    (usable && !label.is_empty()).then_some(Plant {
        key,
        label,
        grass,
        spacing,
        scale,
        lean,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_listed_plant_has_its_model() {
        let repository = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../..");
        let plants = Plants::above(&repository).expect("the list is in the repository");
        let keys: Vec<&str> = plants
            .all()
            .iter()
            .map(|plant| plant.key.as_str())
            .collect();
        assert_eq!(keys, ["fir", "broadleaf", "shrub", "fern", "grass"]);
        for plant in plants.all().iter().filter(|plant| !plant.grass) {
            let model = repository.join(format!("content/vegetation/{}.plant", plant.key));
            assert!(model.is_file(), "{}", model.display());
        }
        assert_eq!(plants.label("broadleaf"), "Broadleaf tree");
        assert_eq!(plants.label(EVERY_PLANT), "Every plant");
    }

    #[test]
    fn a_broken_row_is_skipped_and_an_unknown_plant_names_the_known_ones() {
        let rows = "# note\nfir plant 4 1 1 0 Fir\nbad plant 0 1 1 0 Bad\nodd tree 1 1 1 0 Odd\n\
                    bare plant 1 1 1 0\nturf grass 0 0 0 0 Turf\n";
        let plants = Plants {
            plants: rows.lines().filter_map(parse).collect(),
        };
        assert_eq!(plants.all().len(), 2, "{:?}", plants.all());
        assert!(plants.check("turf").is_ok());
        let refusal = plants.check("palm").unwrap_err().to_string();
        assert!(
            refusal.contains("palm") && refusal.contains("fir, turf"),
            "{refusal}"
        );
        let none = Plants::default().check("fir").unwrap_err().to_string();
        assert!(none.contains(LIST), "{none}");
    }
}
