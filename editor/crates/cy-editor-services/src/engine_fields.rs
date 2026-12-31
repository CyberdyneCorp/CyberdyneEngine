// SPDX-License-Identifier: MIT
//! What the engine takes in the fields it reads by name from a world.
//!
//! A world's own type section says a field's kind and no more. The Inspector shows and holds these
//! ranges, and `scene.set-field` refuses what is outside them, so a person and an agent are told
//! the same thing. The engine holds a world written by hand to the same ranges when it reads it.

use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;

/// A number the engine reads: whose it is, what it may be, and what it does.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct EngineField {
    /// The component's name.
    pub component: &'static str,
    /// The field's name.
    pub field: &'static str,
    /// The smallest value the engine takes.
    pub minimum: f32,
    /// The largest.
    pub maximum: f32,
    /// What it does, in a sentence.
    pub tooltip: &'static str,
}

/// The fields with a range. `authored_bloom.h`, `authored_wind.h`, `authored_lakes.h` and
/// `authored_rivers.h` of `samples/05b-editor-window/runtime` read these.
pub const ENGINE_FIELDS: [EngineField; 17] = [
    EngineField {
        component: "Bloom",
        field: "intensity",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the light above the threshold is spread around it.",
    },
    EngineField {
        component: "Bloom",
        field: "threshold_stops",
        minimum: -8.0,
        maximum: 8.0,
        tooltip: "How bright something must be to glow: stops above the picture's white, or below \
                  it when negative. A faint glow starts a stop below that.",
    },
    EngineField {
        component: "Bloom",
        field: "scatter",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How far the glow reaches: 0 is a tight one, 1 the widest.",
    },
    EngineField {
        component: "Wind",
        field: "direction_degrees",
        minimum: 0.0,
        maximum: 360.0,
        tooltip: "Where the wind blows to: 0 is along +x and 90 along +z, as an Ocean has it.",
    },
    EngineField {
        component: "Wind",
        field: "speed_mps",
        minimum: 0.0,
        maximum: 50.0,
        tooltip: "Metres a second: 0 is still air, 3 a light breeze, 10 a fresh one, 20 a gale. \
                  It is the ocean's too, in place of the Ocean's own.",
    },
    EngineField {
        component: "Wind",
        field: "gustiness",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the speed comes and goes: 0 blows evenly.",
    },
    EngineField {
        component: "Lake",
        field: "depth_metres",
        minimum: 0.0,
        maximum: 10000.0,
        tooltip: "How far down from its level it is water: a camera that is in it is under water.",
    },
    EngineField {
        component: "Lake",
        field: "clarity_metres",
        minimum: 0.2,
        maximum: 100.0,
        tooltip: "How far one sees through it: 0.5 is a pond, 8 a clean lake, 30 a spring.",
    },
    EngineField {
        component: "Lake",
        field: "silt",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "What colours it: 0 is clear and blue, 1 milky and green.",
    },
    EngineField {
        component: "Lake",
        field: "ripples",
        minimum: 0.0,
        maximum: 2.0,
        tooltip: "How much of the ripples that the world's wind raises: 0 is a mirror.",
    },
    EngineField {
        component: "Lake",
        field: "foam",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much foam there is along its shore.",
    },
    EngineField {
        component: "Lake",
        field: "caustic_strength",
        minimum: 0.0,
        maximum: 2.0,
        tooltip: "How bright the net of sunlight on its bed is: 1 is what its ripples make.",
    },
    EngineField {
        component: "River",
        field: "clarity_metres",
        minimum: 0.2,
        maximum: 100.0,
        tooltip: "How far one sees through it: 0.5 is a river in flood, 5 a clean one.",
    },
    EngineField {
        component: "River",
        field: "silt",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "What colours it: 0 is clear and blue, 1 milky and green.",
    },
    EngineField {
        component: "River",
        field: "ripples",
        minimum: 0.0,
        maximum: 2.0,
        tooltip: "How rough the current makes it: 0 is glass.",
    },
    EngineField {
        component: "River",
        field: "foam",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much foam there is where it is fast and along its banks.",
    },
    EngineField {
        component: "River",
        field: "caustic_strength",
        minimum: 0.0,
        maximum: 2.0,
        tooltip: "How bright the net of sunlight on its bed is: 1 is what its ripples make.",
    },
];

/// Refuse a number the engine does not take in this field. A field it says nothing of takes any.
pub fn check(component: &str, field: &str, value: &Value) -> Result<()> {
    let Some(known) = ENGINE_FIELDS
        .iter()
        .find(|known| known.component == component && known.field == field)
    else {
        return Ok(());
    };
    let Value::Float(number) = value else {
        return Ok(());
    };
    if (known.minimum..=known.maximum).contains(number) {
        return Ok(());
    }
    Err(Problem::new(
        format!("set {component}.{field} to {number}"),
        format!("the engine takes {} to {}", known.minimum, known.maximum),
    )
    .with_remedy(format!(
        "give a number from {} to {}",
        known.minimum, known.maximum
    )))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_number_outside_a_field_s_range_is_refused_with_the_range() {
        let refused = check("Bloom", "intensity", &Value::Float(1.5)).unwrap_err();
        assert!(refused.to_string().contains("0 to 1"), "{refused}");
        for bad in [-0.1, f32::NAN, f32::INFINITY] {
            assert!(check("Bloom", "scatter", &Value::Float(bad)).is_err());
        }
        for good in [0.0, 0.5, 1.0] {
            check("Bloom", "intensity", &Value::Float(good)).unwrap();
        }
        check("Bloom", "threshold_stops", &Value::Float(-3.0)).unwrap();
        check("Exposure", "ev100", &Value::Float(1.0e9)).unwrap();
    }
}
