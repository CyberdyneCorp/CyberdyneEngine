// SPDX-License-Identifier: MIT
//! What a terrain is painted with, in the terrain panel: the shipped ground materials to pick from,
//! the unpainted ground, the colours the panel's surface is drawn in, and the images that are missing.

use std::collections::BTreeMap;

use cy_editor_commands::Arguments;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_services::ground_images::GroundImages;
use cy_editor_services::ground_materials::GroundMaterial;
use cy_editor_services::terrain::TerrainStack;

use super::Intent;

/// Points along a preview's edge.
const PREVIEW_POINTS: f32 = 28.0;

/// The ground a new terrain starts with, when this installation ships it.
const FIRST_GROUND: &str = "engine:ground/grass";

/// Layer tints for a layer with no image, by layer order. Muted and distinct from the selection
/// gold; the viewport draws the same ones.
const LAYER_TINTS: [[u8; 3]; 4] = [
    [58, 157, 143],
    [139, 127, 209],
    [192, 105, 78],
    [127, 163, 90],
];

/// The picker's unsent choices and the previews on the GPU.
#[derive(Default)]
pub struct GroundInputs {
    /// The unpainted ground chosen for the next terrain; [`FIRST_GROUND`] until one is.
    new_ground: Option<String>,
    /// A layer just asked for, selected for painting when the document has it.
    wanted_layer: Option<String>,
    /// Previews by reference, with the version of the picture each shows. None is the placeholder.
    textures: BTreeMap<String, (Option<u64>, egui::TextureHandle)>,
    /// What is wrong with the edited terrain's images, one line each.
    pub(super) problems: Vec<String>,
}

/// The colour the list gives a material, which its image averages to.
fn listed(material: &GroundMaterial) -> egui::Color32 {
    let [r, g, b] = material.colour;
    egui::Rgba::from_rgb(r, g, b).into()
}

/// One ground's colour in the panel's surface.
#[derive(Clone, Copy, PartialEq, Debug)]
pub(super) struct GroundColour {
    /// The colour of flat ground.
    pub(super) colour: [f32; 3],
    /// How much of it full paint shows. A tint lets some of the ground under it through.
    pub(super) cover: f32,
}

/// The colours of the unpainted ground and of each layer, in the stack's order.
#[derive(Clone, PartialEq, Debug, Default)]
pub(super) struct Palette {
    pub(super) base: Option<[f32; 3]>,
    pub(super) layers: Vec<GroundColour>,
}

impl Palette {
    /// The colour of the layer the engine calls `layer`, which counts from one.
    pub(super) fn layer(&self, layer: u8) -> GroundColour {
        let at = usize::from(layer).saturating_sub(1);
        self.layers.get(at).copied().unwrap_or_else(|| tint(at))
    }
}

/// A tint is drawn a little brighter than it is written, as the panel always has.
fn tint(at: usize) -> GroundColour {
    GroundColour {
        colour: LAYER_TINTS[at % LAYER_TINTS.len()].map(|channel| f32::from(channel) * 1.04),
        cover: 0.7,
    }
}

impl GroundInputs {
    /// The layer to paint with, once the one asked for has arrived.
    pub(super) fn take_wanted(&mut self, stack: &TerrainStack) -> Option<NodeId> {
        let wanted = self.wanted_layer.as_ref()?;
        let layer = stack
            .layers
            .iter()
            .find(|layer| layer.material == *wanted)?;
        self.wanted_layer = None;
        Some(layer.id)
    }

    /// The colours `stack` is drawn in, noting what is wrong with its images. An image still being
    /// read is not a problem: its ground has the listed colour, or a tint, until it arrives.
    pub(super) fn palette(&mut self, stack: &TerrainStack, images: &GroundImages) -> Palette {
        self.problems.clear();
        let base = self.colour_of("Unpainted ground", &stack.ground, images);
        let layers = stack
            .layers
            .iter()
            .enumerate()
            .map(|(at, layer)| {
                let user = format!("Layer {}", layer.name);
                self.colour_of(&user, &layer.material, images)
                    .map_or_else(|| tint(at), |colour| GroundColour { colour, cover: 1.0 })
            })
            .collect();
        Palette { base, layers }
    }

    fn colour_of(&mut self, user: &str, material: &str, images: &GroundImages) -> Option<[f32; 3]> {
        let Some(look) = images.look(material) else {
            let [r, g, b, _] = listed(images.materials().named(material)?).to_array();
            return Some([r, g, b].map(f32::from));
        };
        if let Some(problem) = look.problem {
            self.problems.push(format!("{user}: {problem}"));
        }
        look.picture.map(|picture| picture.colour.map(f32::from))
    }

    /// The preview of a shipped material: a square of its colour until its image has been read, and
    /// none when it cannot be.
    fn preview(
        &mut self,
        ctx: &egui::Context,
        images: &GroundImages,
        material: &GroundMaterial,
    ) -> Option<egui::TextureHandle> {
        let reference = material.reference();
        let picture = match images.look(&reference) {
            Some(look) => Some(look.picture?),
            None => None,
        };
        let version = picture.as_ref().map(|picture| picture.version);
        if let Some((_, texture)) = self
            .textures
            .get(&reference)
            .filter(|(shown, _)| *shown == version)
        {
            return Some(texture.clone());
        }
        let pixels = picture.map_or_else(
            || egui::ColorImage::filled([1, 1], listed(material)),
            |picture| egui::ColorImage::from_rgb(picture.size, &picture.preview),
        );
        let texture = ctx.load_texture(&reference, pixels, egui::TextureOptions::LINEAR);
        self.textures.insert(reference, (version, texture.clone()));
        Some(texture)
    }

    /// The ground of the next terrain.
    fn next_ground(&self, images: &GroundImages) -> String {
        self.new_ground.clone().unwrap_or_else(|| {
            let first = images.materials().named(FIRST_GROUND);
            first.map(GroundMaterial::reference).unwrap_or_default()
        })
    }

    /// The arguments of `terrain.create` with the ground chosen beside its button.
    pub(super) fn create_arguments(&self, images: &GroundImages) -> Arguments {
        let ground = self.next_ground(images);
        if ground.is_empty() {
            return Arguments::new();
        }
        Arguments::new().with("ground", Value::Text(ground))
    }

    /// Choose the ground of the next terrain.
    pub(super) fn choose_new_ground(&mut self, ui: &mut egui::Ui, images: &GroundImages) {
        let mut chosen = self.next_ground(images);
        self.ground_picker(ui, images, "New terrain's ground", &mut chosen);
        self.new_ground = Some(chosen);
    }

    /// What the edited terrain shows where nothing is painted.
    pub(super) fn choose_ground(
        &mut self,
        ui: &mut egui::Ui,
        images: &GroundImages,
        terrain: NodeId,
        recorded: &str,
        intents: &mut Vec<Intent>,
    ) {
        let mut chosen = recorded.to_string();
        self.ground_picker(ui, images, "Unpainted ground", &mut chosen);
        if chosen != recorded {
            intents.push(Intent::Invoke(
                "terrain.ground.set".into(),
                Arguments::new()
                    .with("terrain", Value::Text(terrain.to_string()))
                    .with("ground", Value::Text(chosen)),
            ));
        }
    }

    fn ground_picker(
        &mut self,
        ui: &mut egui::Ui,
        images: &GroundImages,
        label: &str,
        chosen: &mut String,
    ) {
        let shipped = images.materials();
        let shown = match shipped.named(chosen) {
            Some(material) => material.label.clone(),
            None if chosen.is_empty() => "Plain grey".into(),
            None => chosen.clone(),
        };
        ui.label(label);
        egui::ComboBox::from_id_salt(label)
            .selected_text(shown)
            .show_ui(ui, |ui| {
                ui.selectable_value(chosen, String::new(), "Plain grey");
                for material in shipped.materials() {
                    ui.horizontal(|ui| {
                        if let Some(texture) = self.preview(ui.ctx(), images, material) {
                            ui.add(sized(&texture));
                        }
                        ui.selectable_value(chosen, material.reference(), &material.label);
                    });
                }
            })
            .response
            .widget_info(|| {
                egui::WidgetInfo::labeled(egui::WidgetType::ComboBox, true, label.to_string())
            });
    }

    /// A button for each shipped ground: it adds a layer painted with it, or selects the one the
    /// terrain already has. The layer it selected, when it did.
    pub(super) fn material_buttons(
        &mut self,
        ui: &mut egui::Ui,
        images: &GroundImages,
        terrain: NodeId,
        stack: &TerrainStack,
        intents: &mut Vec<Intent>,
    ) -> Option<NodeId> {
        let shipped = images.materials();
        let mut selected = None;
        ui.horizontal_wrapped(|ui| {
            for material in shipped.materials() {
                let reference = material.reference();
                let existing = stack
                    .layers
                    .iter()
                    .find(|layer| layer.material == reference);
                let hint = match existing {
                    Some(layer) => format!("Paint with the layer {}", layer.name),
                    None => format!(
                        "Add a {} layer. It repeats every {} m.",
                        material.label.to_lowercase(),
                        material.metres
                    ),
                };
                let button = match self.preview(ui.ctx(), images, material) {
                    Some(texture) => egui::Button::image_and_text(sized(&texture), &material.label),
                    None => egui::Button::new(&material.label),
                };
                if !ui.add(button).on_hover_text(hint).clicked() {
                    continue;
                }
                if let Some(layer) = existing {
                    selected = Some(layer.id);
                    continue;
                }
                intents.push(Intent::Invoke(
                    "terrain.layer.add".into(),
                    Arguments::new()
                        .with("terrain", Value::Text(terrain.to_string()))
                        .with("name", Value::Text(material.label.clone()))
                        .with("material", Value::Text(reference.clone())),
                ));
                self.wanted_layer = Some(reference);
            }
        });
        selected
    }
}

fn sized(texture: &egui::TextureHandle) -> egui::Image<'static> {
    egui::Image::from_texture((texture.id(), egui::vec2(PREVIEW_POINTS, PREVIEW_POINTS)))
}

#[cfg(test)]
mod tests {
    use super::*;
    use cy_editor_services::terrain::TerrainLayer;

    fn stack(materials: &[&str]) -> TerrainStack {
        TerrainStack {
            ground: String::new(),
            layers: (1..)
                .zip(materials)
                .map(|(id, material)| TerrainLayer {
                    id: NodeId::from_u128(id),
                    name: format!("L{id}"),
                    material: (*material).to_string(),
                })
                .collect(),
            ..TerrainStack::default()
        }
    }

    fn settle(images: &GroundImages) {
        let start = std::time::Instant::now();
        while images.is_reading() {
            assert!(start.elapsed().as_secs() < 30, "still reading");
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
    }

    #[test]
    fn shipped_layers_have_their_images_colours_and_others_keep_the_tints() {
        let images = GroundImages::new("/nowhere");
        let mut inputs = GroundInputs::default();
        let mine = stack(&[
            "engine:ground/grass",
            "materials/a.cymat",
            "engine:ground/sand",
        ]);
        let waiting = inputs.palette(&mine, &images);
        settle(&images);
        // The list's linear 0.30 0.42 0.17, as the viewport draws it, before the image and after.
        for palette in [waiting, inputs.palette(&mine, &images)] {
            assert_eq!(inputs.problems, Vec::<String>::new());
            let [grass, plain, sand] = palette.layers[..] else {
                panic!("{palette:?}")
            };
            assert!(
                sand.colour[0] > sand.colour[2] && sand.colour[0] > grass.colour[0],
                "{sand:?}"
            );
            assert!((grass.cover, sand.cover) == (1.0, 1.0));
            for (shown, wanted) in grass.colour.into_iter().zip([149.0, 173.0, 115.0]) {
                assert!((shown - wanted).abs() <= 3.0, "{grass:?}");
            }
            assert_eq!(plain, tint(1));
            assert_eq!(palette.base, None);
        }
    }

    #[test]
    fn an_image_is_missing_only_once_it_was_looked_for() {
        let images = GroundImages::new("/nowhere");
        let mut inputs = GroundInputs::default();
        let mine = stack(&["mud.png", "engine:ground/lava"]);
        assert_eq!(inputs.palette(&mine, &images).layers, [tint(0), tint(1)]);
        assert_eq!(inputs.problems, Vec::<String>::new());
        settle(&images);
        assert_eq!(inputs.palette(&mine, &images).layers, [tint(0), tint(1)]);
        assert_eq!(inputs.problems.len(), 2, "{:?}", inputs.problems);
        assert!(inputs.problems[0].starts_with("Layer L1: "));
        assert!(inputs.problems[0].ends_with("mud.png is missing"));
        assert!(inputs.problems[1].contains("engine:ground/lava"));
    }

    #[test]
    fn a_preview_is_a_square_of_the_colour_until_the_image_arrives() {
        let images = GroundImages::new("/nowhere");
        let ctx = egui::Context::default();
        let mut inputs = GroundInputs::default();
        let grass = images.materials().named(FIRST_GROUND).unwrap();
        let placeholder = inputs.preview(&ctx, &images, grass).unwrap();
        assert_eq!(placeholder.size(), [1, 1]);
        settle(&images);
        let read = inputs.preview(&ctx, &images, grass).unwrap();
        assert_eq!(read.size(), [64, 64]);
        let kept = inputs.preview(&ctx, &images, grass).unwrap();
        assert_eq!(kept.id(), read.id(), "uploaded once");
    }

    #[test]
    fn a_layer_asked_for_is_selected_once_it_exists() {
        let mut inputs = GroundInputs {
            wanted_layer: Some("engine:ground/sand".into()),
            ..GroundInputs::default()
        };
        assert_eq!(inputs.take_wanted(&stack(&["engine:ground/grass"])), None);
        let both = stack(&["engine:ground/grass", "engine:ground/sand"]);
        assert_eq!(inputs.take_wanted(&both), Some(NodeId::from_u128(2)));
        assert_eq!(inputs.take_wanted(&both), None);
    }
}
