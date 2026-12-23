// SPDX-License-Identifier: MIT
//! Every character the interface draws is one its fonts have.
//!
//! REGRESSION: the terrain panel's stack buttons were labelled with U+2191 and U+2193, which the
//! fonts egui ships lack, so both drew the box that stands for a missing glyph.

use std::collections::BTreeMap;
use std::path::{Path, PathBuf};

fn sources(directory: &Path, found: &mut Vec<PathBuf>) {
    for entry in std::fs::read_dir(directory).expect("the shell's sources") {
        let path = entry.expect("an entry").path();
        if path.is_dir() {
            sources(&path, found);
        } else if path.extension().is_some_and(|extension| extension == "rs") {
            found.push(path);
        }
    }
}

/// The text between quotes on a line of code, comments left out.
fn quoted(line: &str) -> impl Iterator<Item = &str> {
    let code = if line.trim_start().starts_with("//") {
        ""
    } else {
        line
    };
    code.split('"').skip(1).step_by(2)
}

#[test]
fn every_character_in_the_shells_text_has_a_glyph() {
    let mut files = Vec::new();
    sources(
        &Path::new(env!("CARGO_MANIFEST_DIR")).join("src"),
        &mut files,
    );
    let mut drawn: BTreeMap<char, String> = BTreeMap::new();
    for file in &files {
        let text = std::fs::read_to_string(file).expect("a source file");
        // A file's own tests say things no window draws.
        let shipped = text.split("#[cfg(test)]").next().unwrap_or_default();
        for (at, line) in shipped.lines().enumerate() {
            for character in quoted(line).flat_map(str::chars).filter(|c| !c.is_ascii()) {
                drawn
                    .entry(character)
                    .or_insert_with(|| format!("{}:{}", file.display(), at + 1));
            }
        }
    }
    assert!(drawn.contains_key(&'·'), "the scan reads the shell's text");

    let ctx = egui::Context::default();
    let mut output = ctx.run_ui(egui::RawInput::default(), |_| {});
    output.textures_delta.clear();
    // `Fonts::has_glyph` answers no for everything in the font that holds the replacement box, so
    // what each character draws is compared with what a character no font can have draws.
    let image = |character: char| {
        let font = egui::FontId::proportional(14.0);
        let galley = ctx.fonts_mut(|fonts| {
            fonts.layout_no_wrap(character.to_string(), font, egui::Color32::WHITE)
        });
        galley.rows[0].glyphs[0].uv_rect
    };
    let nothing = image('\u{10FFFE}');
    assert_eq!(image('\u{2191}'), nothing, "the arrow this guards against");
    let missing: Vec<String> = drawn
        .iter()
        .filter(|(character, _)| image(**character) == nothing)
        .map(|(character, place)| {
            format!("{character:?} U+{:04X} at {place}", u32::from(*character))
        })
        .collect();
    assert!(missing.is_empty(), "no glyph for: {missing:#?}");
}
