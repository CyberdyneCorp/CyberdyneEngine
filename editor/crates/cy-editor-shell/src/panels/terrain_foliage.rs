// SPDX-License-Identifier: MIT
//! The foliage brush's controls in the terrain panel.
//!
//! While foliage is chosen, a drag on the ground paints or erases a species instead of sculpting. The
//! gesture, its ring, its radius and its falloff are the terrain brush's ([`super::terrain_viewport`]);
//! what is its own is here: the species, the density and where it may grow.

use cy_editor_commands::Arguments;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_interface::shell::Shell;
use cy_editor_interface::specialised::painting::PaintingSurface;
use cy_editor_services::Editor;
use cy_editor_services::foliage::{
    FoliageLimits, FoliageOp, FoliageStack, FoliageStroke, FoliageTool, HEIGHT_END,
};
use cy_editor_services::foliage_engine::FoliageEvaluation;
use cy_editor_services::foliage_plants::{EVERY_PLANT, Plants};
use cy_editor_visual::colour::Semantic;

use super::terrain::brush_row;
use super::{Inputs, Intent, heading, secondary, status};

/// What the foliage brush is set to, and what the engine last answered for it.
pub struct FoliageInputs {
    /// Whether foliage is chosen, rather than a terrain brush or the road tool.
    pub active: bool,
    /// Paint or erase.
    pub op: FoliageOp,
    /// The species chosen. An erase of every plant keeps it for the next paint.
    pub plant: String,
    /// Whether an erase takes every species.
    pub erase_every: bool,
    /// The share of a species' places painted, or of its plants erased, from 0 to 1.
    pub density: f32,
    /// The slopes painted on, in degrees, when they are limited.
    pub slope: Option<[f32; 2]>,
    /// The heights painted on, in metres, when they are limited.
    pub height: Option<[f32; 2]>,
    strokes: Vec<FoliageStroke>,
    grown: Option<FoliageEvaluation>,
    pub(super) problem: Option<String>,
}

impl Default for FoliageInputs {
    fn default() -> Self {
        let first = Plants::installed().all().first();
        Self {
            active: false,
            op: FoliageOp::Paint,
            plant: first.map(|plant| plant.key.clone()).unwrap_or_default(),
            erase_every: false,
            density: 1.0,
            slope: None,
            height: None,
            strokes: Vec::new(),
            grown: None,
            problem: None,
        }
    }
}

impl FoliageInputs {
    /// What a gesture begun now does.
    pub(super) fn tool(&self) -> FoliageTool {
        let any = FoliageLimits::default();
        let erase = self.op == FoliageOp::Erase;
        FoliageTool {
            op: self.op,
            plant: if erase && self.erase_every {
                EVERY_PLANT.into()
            } else {
                self.plant.clone()
            },
            // An erase takes what is there, wherever it grew.
            limits: if erase {
                any
            } else {
                FoliageLimits {
                    slope: self.slope.unwrap_or(any.slope),
                    height: self.height.unwrap_or(any.height),
                }
            },
        }
    }

    /// Take the document's strokes and the engine's answer for this frame.
    pub(super) fn follow(&mut self, editor: &Editor, terrain: NodeId) {
        let document = editor
            .workspace
            .active()
            .and_then(|document| editor.documents.get(document));
        self.strokes = document.map_or_else(Vec::new, |document| {
            FoliageStack::read(document, terrain).strokes
        });
        self.grown = editor.foliage.grown(terrain).cloned();
        self.problem = editor.foliage.problem().map(str::to_owned);
    }
}

/// The brush's settings, what has grown, and the strokes.
pub(super) fn controls(
    inputs: &mut Inputs,
    shell: &Shell,
    ui: &mut egui::Ui,
    surface: &mut PaintingSurface,
    intents: &mut Vec<Intent>,
) {
    let plants = Plants::installed();
    let foliage = &mut inputs.terrain_foliage;
    ui.horizontal(|ui| {
        ui.selectable_value(&mut foliage.op, FoliageOp::Paint, "Paint plants");
        ui.selectable_value(&mut foliage.op, FoliageOp::Erase, "Erase plants");
    });
    species(foliage, plants, ui);

    let mut brush = surface.brush();
    brush_row(ui, "Radius", &mut brush.radius, 0.1..=10_000.0);
    brush_row(ui, "Falloff", &mut brush.falloff, 0.0..=1.0);
    if brush != surface.brush()
        && let Err(problem) = surface.set_brush(brush)
    {
        inputs.terrain_problem = Some(problem.to_string());
    }
    brush_row(ui, "Density", &mut foliage.density, 0.0..=1.0);
    if foliage.op == FoliageOp::Paint {
        limit(
            ui,
            "Limit slope",
            "degrees",
            &mut foliage.slope,
            ([0.0, 35.0], 0.0..=90.0),
        );
        let heights = -HEIGHT_END..=HEIGHT_END;
        limit(
            ui,
            "Limit height",
            "metres",
            &mut foliage.height,
            ([0.0, 100.0], heights),
        );
    }

    heading(ui, shell, "Painted foliage");
    let (summary, role) = summary(foliage, plants);
    status(ui, shell, role, &summary);
    if foliage.strokes.is_empty() {
        ui.label(secondary(
            shell,
            "Turn the brush on in the viewport and drag on the ground.",
        ));
    }
    for stroke in &foliage.strokes {
        let mut enabled = stroke.enabled;
        if ui.checkbox(&mut enabled, &stroke.name).changed() {
            intents.push(Intent::Invoke(
                "foliage.stroke.set-enabled".into(),
                Arguments::new()
                    .with("stroke", Value::Text(stroke.id.to_string()))
                    .with("enabled", Value::Bool(enabled)),
            ));
        }
    }
}

/// The species to paint. One may be erased, or every one.
fn species(foliage: &mut FoliageInputs, plants: &Plants, ui: &mut egui::Ui) {
    let erasing = foliage.op == FoliageOp::Erase;
    ui.horizontal_wrapped(|ui| {
        if erasing
            && ui
                .selectable_label(foliage.erase_every, plants.label(EVERY_PLANT))
                .clicked()
        {
            foliage.erase_every = true;
        }
        for plant in plants.all() {
            let chosen = foliage.plant == plant.key && !(erasing && foliage.erase_every);
            if ui.selectable_label(chosen, &plant.label).clicked() {
                foliage.plant.clone_from(&plant.key);
                foliage.erase_every = false;
            }
        }
    });
}

/// A limit that is off until it is ticked, with its least and greatest side by side.
fn limit(
    ui: &mut egui::Ui,
    label: &str,
    unit: &str,
    limits: &mut Option<[f32; 2]>,
    (usual, range): ([f32; 2], std::ops::RangeInclusive<f32>),
) {
    ui.horizontal(|ui| {
        let mut on = limits.is_some();
        if ui.checkbox(&mut on, label).changed() {
            *limits = on.then_some(usual);
        }
        if let Some([least, most]) = limits {
            // Each end stops at the other, so the pair never crosses.
            ui.add(
                egui::DragValue::new(least)
                    .range(*range.start()..=*most)
                    .speed(0.2),
            );
            ui.label("to");
            ui.add(
                egui::DragValue::new(most)
                    .range(*least..=*range.end())
                    .speed(0.2),
            );
            ui.label(unit);
        }
    });
}

/// One line: what grew, and what refused the rest.
fn summary(foliage: &FoliageInputs, plants: &Plants) -> (String, Semantic) {
    let Some(evaluation) = &foliage.grown else {
        let line = if foliage.strokes.is_empty() {
            "Nothing is painted on this terrain."
        } else {
            "Strokes are recorded. The engine grows them when it connects."
        };
        return (line.into(), Semantic::SecondaryText);
    };
    let grown: Vec<String> = plants
        .all()
        .iter()
        .zip(&evaluation.species)
        .filter(|(_, counts)| counts.grown > 0)
        .map(|(plant, counts)| {
            let unit = if plant.grass { " m²" } else { "" };
            format!("{} {}{unit}", plant.label, counts.grown)
        })
        .collect();
    let total = |count: fn(&cy_editor_services::foliage_engine::Grown) -> u32| {
        evaluation.species.iter().map(count).sum::<u32>()
    };
    let refused: Vec<String> = [
        ("slope", total(|counts| counts.refused_by_slope)),
        ("height", total(|counts| counts.refused_by_height)),
        ("missing ground", total(|counts| counts.refused_by_ground)),
    ]
    .iter()
    .filter(|(_, count)| *count > 0)
    .map(|(why, count)| format!("{count} by {why}"))
    .collect();
    let mut line = if grown.is_empty() {
        "Nothing grows here".to_owned()
    } else {
        grown.join(", ")
    };
    if !refused.is_empty() {
        line = format!("{line}. Refused: {}", refused.join(", "));
    }
    let nothing_grew = grown.is_empty() && !refused.is_empty();
    let role = if nothing_grew {
        Semantic::Warning
    } else {
        Semantic::Live
    };
    (line, role)
}

#[cfg(test)]
mod tests {
    use super::*;
    use cy_editor_services::foliage_engine::Grown;

    #[test]
    fn an_erase_takes_no_limits_and_may_take_every_plant() {
        let mut foliage = FoliageInputs {
            slope: Some([0.0, 20.0]),
            plant: "shrub".into(),
            erase_every: true,
            ..FoliageInputs::default()
        };
        let limits = FoliageLimits {
            slope: [0.0, 20.0],
            ..FoliageLimits::default()
        };
        let paint = foliage.tool();
        assert_eq!((paint.plant.as_str(), paint.limits), ("shrub", limits));
        foliage.op = FoliageOp::Erase;
        let erase = foliage.tool();
        assert_eq!(erase.plant, EVERY_PLANT);
        assert_eq!(erase.limits, FoliageLimits::default());
        foliage.erase_every = false;
        assert_eq!(foliage.tool().plant, "shrub");
    }

    #[test]
    fn the_status_says_what_grew_and_why_the_rest_did_not() {
        let plants = Plants::installed();
        let mut foliage = FoliageInputs::default();
        assert!(summary(&foliage, plants).0.contains("Nothing is painted"));
        let mut species = vec![Grown::default(); plants.all().len()];
        species[0].refused_by_slope = 12;
        let evaluation = |species| {
            Some(FoliageEvaluation {
                generation: 1,
                rebuilt_clusters: 1,
                species,
            })
        };
        foliage.grown = evaluation(species.clone());
        assert_eq!(
            summary(&foliage, plants),
            (
                "Nothing grows here. Refused: 12 by slope".into(),
                Semantic::Warning
            )
        );
        species[0].grown = 40;
        species[4].grown = 900;
        foliage.grown = evaluation(species);
        assert_eq!(
            summary(&foliage, plants),
            (
                "Fir 40, Grass 900 m². Refused: 12 by slope".into(),
                Semantic::Live
            )
        );
    }
}
