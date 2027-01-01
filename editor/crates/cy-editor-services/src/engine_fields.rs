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

/// The fields with a range. `samples/effects` and `authored_bloom.h`, `authored_wind.h`,
/// `authored_lakes.h` and `authored_rivers.h` of `samples/05b-editor-window/runtime` read these.
pub const ENGINE_FIELDS: &[EngineField] = &[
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
        component: "AmbientOcclusion",
        field: "radius",
        minimum: 0.05,
        maximum: 10.0,
        tooltip: "How far a surface looks for what hides the sky from it, in metres. Where the world \
                  has global illumination it looks no farther than that cannot see.",
    },
    EngineField {
        component: "AmbientOcclusion",
        field: "strength",
        minimum: 0.0,
        maximum: 4.0,
        tooltip: "How dark the corners are: 1 is what the geometry gives, more is darker.",
    },
    EngineField {
        component: "ContactShadows",
        field: "length",
        minimum: 0.01,
        maximum: 2.0,
        tooltip: "How far towards the sun a surface looks for what stands on it, in metres.",
    },
    EngineField {
        component: "ContactShadows",
        field: "strength",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the sunlight a contact shadow takes away.",
    },
    EngineField {
        component: "ColourGrading",
        field: "warmth",
        minimum: -1.0,
        maximum: 1.0,
        tooltip: "Above zero is warmer, below zero is colder.",
    },
    EngineField {
        component: "ColourGrading",
        field: "tint",
        minimum: -1.0,
        maximum: 1.0,
        tooltip: "Above zero is greener, below zero is more magenta.",
    },
    EngineField {
        component: "ColourGrading",
        field: "contrast",
        minimum: 0.0,
        maximum: 2.0,
        tooltip: "How far apart the dark and the bright tones are: 1 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "saturation",
        minimum: 0.0,
        maximum: 2.0,
        tooltip: "How strong the colours are: 1 is as they were, 0 is grey.",
    },
    EngineField {
        component: "ColourGrading",
        field: "lift.r",
        minimum: -0.5,
        maximum: 0.5,
        tooltip: "What is added to the red of the dark tones: 0 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "lift.g",
        minimum: -0.5,
        maximum: 0.5,
        tooltip: "What is added to the green of the dark tones: 0 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "lift.b",
        minimum: -0.5,
        maximum: 0.5,
        tooltip: "What is added to the blue of the dark tones: 0 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "gamma.r",
        minimum: 0.2,
        maximum: 5.0,
        tooltip: "How bright the red of the middle tones is: 1 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "gamma.g",
        minimum: 0.2,
        maximum: 5.0,
        tooltip: "How bright the green of the middle tones is: 1 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "gamma.b",
        minimum: 0.2,
        maximum: 5.0,
        tooltip: "How bright the blue of the middle tones is: 1 is as they were.",
    },
    EngineField {
        component: "ColourGrading",
        field: "gain.r",
        minimum: 0.0,
        maximum: 4.0,
        tooltip: "What the red is multiplied by, seen most in the bright tones: 1 is as it was.",
    },
    EngineField {
        component: "ColourGrading",
        field: "gain.g",
        minimum: 0.0,
        maximum: 4.0,
        tooltip: "What the green is multiplied by, seen most in the bright tones: 1 is as it was.",
    },
    EngineField {
        component: "ColourGrading",
        field: "gain.b",
        minimum: 0.0,
        maximum: 4.0,
        tooltip: "What the blue is multiplied by, seen most in the bright tones: 1 is as it was.",
    },
    EngineField {
        component: "ColourGrading",
        field: "vignette",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much darker the corners of the picture are.",
    },
    EngineField {
        component: "ColourGrading",
        field: "vignette_softness",
        minimum: 0.05,
        maximum: 1.0,
        tooltip: "How far from the corners the darkening begins: 1 is in the middle of the picture.",
    },
    EngineField {
        component: "ColourGrading",
        field: "grain",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How strong the film's noise is.",
    },
    EngineField {
        component: "Upscaling",
        field: "scale",
        minimum: 0.5,
        maximum: 1.0,
        tooltip: "How much of each side of the picture is drawn: 1 is all of it, and no upscaling.",
    },
    EngineField {
        component: "Upscaling",
        field: "sharpness",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much the rebuilt picture is sharpened.",
    },
    EngineField {
        component: "DepthOfField",
        field: "focus_distance",
        minimum: 0.1,
        maximum: 10_000.0,
        tooltip: "How far from the camera things are sharp, in metres.",
    },
    EngineField {
        component: "DepthOfField",
        field: "blur",
        minimum: 0.0,
        maximum: 3.0,
        tooltip: "How blurred the farthest things are: a radius in percent of the picture's height.",
    },
    EngineField {
        component: "MotionBlur",
        field: "amount",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the time between two pictures the shutter is open. 0.5 is a film camera's.",
    },
    EngineField {
        component: "MotionBlur",
        field: "camera",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the camera's own motion is blurred: 0 blurs only the objects that move.",
    },
    EngineField {
        component: "Decal",
        field: "colour.r",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the image's red is painted.",
    },
    EngineField {
        component: "Decal",
        field: "colour.g",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the image's green is painted.",
    },
    EngineField {
        component: "Decal",
        field: "colour.b",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the image's blue is painted.",
    },
    EngineField {
        component: "Decal",
        field: "roughness",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How rough the painted surface is: 0 is a mirror, 1 is matt.",
    },
    EngineField {
        component: "Decal",
        field: "opacity",
        minimum: 0.0,
        maximum: 1.0,
        tooltip: "How much of the surface the decal covers; the image's alpha is on top of it.",
    },
    EngineField {
        component: "Decal",
        field: "fade_angle",
        minimum: 1.0,
        maximum: 89.0,
        tooltip: "How far a surface may be turned from the way the decal is painted before it takes none, in degrees.",
    },
    EngineField {
        component: "Decal",
        field: "distance_metres",
        minimum: 1.0,
        maximum: 10_000.0,
        tooltip: "The distance from the camera at which the decal is gone, in metres. It fades over the last quarter.",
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
