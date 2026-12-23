// SPDX-License-Identifier: MIT
//! What a terrain is painted with, in the terrain panel: the shipped ground materials to pick from,
//! the unpainted ground, the colours the panel's surface is drawn in, and the images that are missing.

use std::collections::BTreeMap;
use std::path::{Path, PathBuf};

use cy_editor_commands::Arguments;
use cy_editor_core::ids::NodeId;
use cy_editor_core::value::Value;
use cy_editor_services::ground_materials::{GroundMaterial, GroundMaterials};
use cy_editor_services::terrain::TerrainStack;

use super::Intent;

/// Pixels along a preview's edge, and points it is drawn at.
const PREVIEW_PIXELS: u32 = 64;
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

/// The picker's unsent choices and the images read so far.
pub struct GroundInputs {
    /// The unpainted ground the next terrain is created with.
    new_ground: String,
    /// A layer just asked for, selected for painting when the document has it.
    wanted_layer: Option<String>,
    /// Images by file. One that is not there is not kept, so putting it back is noticed.
    swatches: BTreeMap<PathBuf, std::result::Result<Swatch, String>>,
    /// What is wrong with the edited terrain's images, one line each.
    pub(super) problems: Vec<String>,
}

impl Default for GroundInputs {
    fn default() -> Self {
        let grass = GroundMaterials::installed().named(FIRST_GROUND);
        Self {
            new_ground: grass.map(GroundMaterial::reference).unwrap_or_default(),
            wanted_layer: None,
            swatches: BTreeMap::new(),
            problems: Vec::new(),
        }
    }
}

/// One image, as the panel shows it.
struct Swatch {
    preview: egui::ColorImage,
    /// Loaded when the preview is first drawn.
    texture: Option<egui::TextureHandle>,
    colour: [u8; 3],
}

impl Swatch {
    /// Read an image, moved to average `wanted` where the ground it is drawn on is.
    fn read(path: &Path, wanted: Option<[f32; 3]>) -> std::result::Result<Self, String> {
        let bytes = std::fs::read(path).map_err(|error| error.to_string())?;
        let mut decoded = image::load_from_memory(&bytes)
            .map_err(|error| error.to_string())?
            .to_rgb8();
        if let Some(wanted) = wanted {
            recolour(&mut decoded, wanted);
        }
        let small = image::imageops::thumbnail(&decoded, PREVIEW_PIXELS, PREVIEW_PIXELS);
        let size = [small.width() as usize, small.height() as usize];
        Ok(Self {
            preview: egui::ColorImage::from_rgb(size, small.as_raw()),
            texture: None,
            colour: average(decoded.as_raw()),
        })
    }
}

/// Scale each channel's light so that the image averages `wanted`.
fn recolour(image: &mut [u8], wanted: [f32; 3]) {
    let mean = average(image).map(egui::ecolor::linear_f32_from_gamma_u8);
    let tables: [Vec<u8>; 3] = std::array::from_fn(|channel| {
        let scale = wanted[channel] / mean[channel].max(1.0e-4);
        (0_u8..=255)
            .map(|value| {
                let light = egui::ecolor::linear_f32_from_gamma_u8(value) * scale;
                egui::ecolor::gamma_u8_from_linear_f32(light)
            })
            .collect()
    });
    for pixel in image.chunks_exact_mut(3) {
        for (value, table) in pixel.iter_mut().zip(&tables) {
            *value = table[usize::from(*value)];
        }
    }
}

/// The colour an sRGB image is from far away: the mean of the light, not of the stored bytes.
#[expect(
    clippy::cast_precision_loss,
    reason = "a pixel count, of which a mean needs a few digits"
)]
fn average(rgb: &[u8]) -> [u8; 3] {
    let mut counts = [[0_u32; 256]; 3];
    for pixel in rgb.chunks_exact(3) {
        for (channel, value) in pixel.iter().enumerate() {
            counts[channel][usize::from(*value)] += 1;
        }
    }
    let pixels = (rgb.len() / 3).max(1) as f32;
    counts.map(|channel| {
        let light: f32 = (0_u8..=255)
            .zip(channel)
            .map(|(value, count)| egui::ecolor::linear_f32_from_gamma_u8(value) * count as f32)
            .sum();
        egui::ecolor::gamma_u8_from_linear_f32(light / pixels)
    })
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

    /// Read the colours `stack` is drawn in, and note every image of it that is missing.
    pub(super) fn palette(&mut self, stack: &TerrainStack, project: &Path) -> Palette {
        self.palette_from(stack, project, GroundMaterials::installed())
    }

    fn palette_from(
        &mut self,
        stack: &TerrainStack,
        project: &Path,
        shipped: &GroundMaterials,
    ) -> Palette {
        self.problems.clear();
        let base = self.colour_of("Unpainted ground", &stack.ground, shipped, project);
        let layers = stack
            .layers
            .iter()
            .enumerate()
            .map(|(at, layer)| {
                let user = format!("Layer {}", layer.name);
                self.colour_of(&user, &layer.material, shipped, project)
                    .map_or_else(|| tint(at), |colour| GroundColour { colour, cover: 1.0 })
            })
            .collect();
        Palette { base, layers }
    }

    fn colour_of(
        &mut self,
        user: &str,
        material: &str,
        shipped: &GroundMaterials,
        project: &Path,
    ) -> Option<[f32; 3]> {
        let found = self.find(material, shipped, project);
        // Without its normals or its data a ground still has its colour, here and in the viewport.
        let problem = match &found {
            Err(problem) => Some(problem.clone()),
            Ok(_) => shipped
                .named(material)
                .and_then(|ground| shipped.missing_image(ground))
                .map(|path| format!("{} is missing", path.display())),
        };
        if let Some(problem) = problem {
            self.problems.push(format!("{user}: {problem}"));
        }
        found.ok()?.map(|colour| colour.map(f32::from))
    }

    /// The average colour of a material's image; none for a material that is not an image.
    fn find(
        &mut self,
        material: &str,
        shipped: &GroundMaterials,
        project: &Path,
    ) -> std::result::Result<Option<[u8; 3]>, String> {
        shipped
            .check(material)
            .map_err(|problem| problem.to_string())?;
        let shipped_ground = shipped.named(material);
        let path = if let Some(ground) = shipped_ground {
            shipped.albedo(ground)
        } else if Path::new(material)
            .extension()
            .is_some_and(|extension| extension == "png")
        {
            project.join(material)
        } else {
            return Ok(None);
        };
        if !path.is_file() {
            self.swatches.remove(&path);
            return Err(format!("{} is missing", path.display()));
        }
        match self.swatch(&path, shipped_ground.map(|ground| ground.colour)) {
            Ok(swatch) => Ok(Some(swatch.colour)),
            Err(problem) => Err(format!("{}: {problem}", path.display())),
        }
    }

    fn swatch(
        &mut self,
        path: &Path,
        wanted: Option<[f32; 3]>,
    ) -> &mut std::result::Result<Swatch, String> {
        self.swatches
            .entry(path.to_path_buf())
            .or_insert_with(|| Swatch::read(path, wanted))
    }

    /// The preview of a shipped material, when its image can be read.
    fn preview(
        &mut self,
        ctx: &egui::Context,
        material: &GroundMaterial,
    ) -> Option<egui::TextureHandle> {
        let path = GroundMaterials::installed().albedo(material);
        let swatch = self.swatch(&path, Some(material.colour)).as_mut().ok()?;
        let texture = swatch.texture.get_or_insert_with(|| {
            ctx.load_texture(
                path.display().to_string(),
                swatch.preview.clone(),
                egui::TextureOptions::LINEAR,
            )
        });
        Some(texture.clone())
    }

    /// The arguments of `terrain.create` with the ground chosen beside its button.
    pub(super) fn create_arguments(&self) -> Arguments {
        if self.new_ground.is_empty() {
            return Arguments::new();
        }
        Arguments::new().with("ground", Value::Text(self.new_ground.clone()))
    }

    /// What the ground of the next terrain is.
    pub(super) fn choose_new_ground(&mut self, ui: &mut egui::Ui) {
        let mut chosen = self.new_ground.clone();
        self.ground_picker(ui, "New terrain's ground", &mut chosen);
        self.new_ground = chosen;
    }

    /// What the edited terrain shows where nothing is painted.
    pub(super) fn choose_ground(
        &mut self,
        ui: &mut egui::Ui,
        terrain: NodeId,
        recorded: &str,
        intents: &mut Vec<Intent>,
    ) {
        let mut chosen = recorded.to_string();
        self.ground_picker(ui, "Unpainted ground", &mut chosen);
        if chosen != recorded {
            intents.push(Intent::Invoke(
                "terrain.ground.set".into(),
                Arguments::new()
                    .with("terrain", Value::Text(terrain.to_string()))
                    .with("ground", Value::Text(chosen)),
            ));
        }
    }

    fn ground_picker(&mut self, ui: &mut egui::Ui, label: &str, chosen: &mut String) {
        let shipped = GroundMaterials::installed();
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
                        if let Some(texture) = self.preview(ui.ctx(), material) {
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
        terrain: NodeId,
        stack: &TerrainStack,
        intents: &mut Vec<Intent>,
    ) -> Option<NodeId> {
        let shipped = GroundMaterials::installed();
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
                let button = match self.preview(ui.ctx(), material) {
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

    #[test]
    fn an_average_is_of_light_and_not_of_bytes() {
        // Half black and half white is half the light, which is stored as 188 and not 127.
        assert_eq!(average(&[0, 0, 0, 255, 255, 255]), [188, 188, 188]);
        assert_eq!(average(&[90, 120, 40, 90, 120, 40]), [90, 120, 40]);
    }

    #[test]
    fn shipped_layers_have_their_images_colours_and_others_keep_the_tints() {
        let mut inputs = GroundInputs::default();
        let palette = inputs.palette(
            &stack(&[
                "engine:ground/grass",
                "materials/a.cymat",
                "engine:ground/sand",
            ]),
            Path::new("/nowhere"),
        );
        assert_eq!(inputs.problems, Vec::<String>::new());
        let [grass, plain, sand] = palette.layers[..] else {
            panic!("{palette:?}")
        };
        assert!(
            sand.colour[0] > sand.colour[2] && sand.colour[0] > grass.colour[0],
            "{sand:?}"
        );
        assert!((grass.cover, sand.cover) == (1.0, 1.0));
        // The list's linear 0.30 0.42 0.17, as the viewport draws it.
        for (shown, wanted) in grass.colour.into_iter().zip([149.0, 173.0, 115.0]) {
            assert!((shown - wanted).abs() <= 3.0, "{grass:?}");
        }
        assert_eq!(plain, tint(1));
        assert_eq!(palette.base, None);
    }

    #[test]
    fn a_missing_image_is_reported_by_layer_and_noticed_when_it_is_put_back() {
        let project = std::env::temp_dir().join(format!("cy-swatch-{}", std::process::id()));
        std::fs::create_dir_all(&project).unwrap();
        let mut inputs = GroundInputs::default();
        let mine = stack(&["mud.png", "engine:ground/lava"]);
        let palette = inputs.palette(&mine, &project);
        assert_eq!(palette.layers, [tint(0), tint(1)]);
        assert_eq!(inputs.problems.len(), 2, "{:?}", inputs.problems);
        assert!(inputs.problems[0].starts_with("Layer L1: "));
        assert!(inputs.problems[0].ends_with("mud.png is missing"));
        assert!(inputs.problems[1].contains("engine:ground/lava"));

        let shipped = GroundMaterials::installed();
        let grass = shipped.named(FIRST_GROUND).unwrap();
        std::fs::copy(shipped.albedo(grass), project.join("mud.png")).unwrap();
        let found = inputs.palette(&mine, &project);
        std::fs::remove_dir_all(&project).unwrap();
        assert_eq!(inputs.problems.len(), 1, "{:?}", inputs.problems);
        assert_ne!(found.layers[0], tint(0));
    }

    #[test]
    fn a_ground_without_its_normals_is_reported_and_keeps_its_colour() {
        let package = std::env::temp_dir().join(format!("cy-package-{}", std::process::id()));
        let folder = package.join("content/terrain/textures");
        std::fs::create_dir_all(&folder).unwrap();
        let shipped = GroundMaterials::installed();
        let whole = shipped.albedo(shipped.named(FIRST_GROUND).unwrap());
        for file in ["materials.txt", "grass_albedo.png", "grass_data.png"] {
            std::fs::copy(whole.with_file_name(file), folder.join(file)).unwrap();
        }
        let lacking = GroundMaterials::above(&package).unwrap();
        let mut inputs = GroundInputs::default();
        let palette = inputs.palette_from(&stack(&[FIRST_GROUND]), &package, &lacking);
        std::fs::remove_dir_all(&package).unwrap();
        assert_eq!(inputs.problems.len(), 1, "{:?}", inputs.problems);
        assert!(inputs.problems[0].ends_with("grass_normal.png is missing"));
        assert!(palette.layers[0].colour[1] > palette.layers[0].colour[2]);
        assert_ne!(palette.layers[0], tint(0));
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
