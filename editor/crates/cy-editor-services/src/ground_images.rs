// SPDX-License-Identifier: MIT
//! The images terrain grounds are drawn with, read on a thread of their own.
//!
//! The terrain panel wants a preview and an average colour of each shipped ground, the same of a
//! project image a layer names, and to know which files are missing. Reading and decoding those is
//! asset work, which `editor-rust-application` keeps off the interface thread. So a panel asks for a
//! material by its reference and is answered from memory: nothing yet, or the last [`GroundLook`].
//! The first request starts the reading; no frame ever goes to the disk or waits for it.
//!
//! What was read is checked again on the events that re-check [`crate::project_files`], through
//! [`GroundImages::recheck`], and on the same thread. Until that is done the last answer stands.

use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::mpsc::{self, Receiver, Sender};
use std::sync::{Arc, Mutex, MutexGuard, OnceLock, PoisonError};
use std::time::SystemTime;

use crate::ground_materials::GroundMaterials;

/// The longest edge of a preview, in pixels.
const PREVIEW_PIXELS: u32 = 64;

/// One image, as an interface shows it.
#[derive(Clone, PartialEq, Eq, Debug)]
pub struct GroundPicture {
    /// The preview's width and height in pixels.
    pub size: [usize; 2],
    /// The preview's pixels, sRGB, three bytes each, row by row.
    pub preview: Vec<u8>,
    /// What the whole image averages to, sRGB.
    pub colour: [u8; 3],
    /// Different for every reading, so a texture made from another one is known to be old.
    pub version: u64,
}

/// What is known of the image a material names.
#[derive(Clone, PartialEq, Eq, Debug, Default)]
pub struct GroundLook {
    /// The image. None when it cannot be read, or the material is not an image.
    pub picture: Option<Arc<GroundPicture>>,
    /// What is wrong with the material's files: one that is missing or cannot be read.
    pub problem: Option<String>,
}

enum Request {
    Read(String),
    Recheck,
}

#[derive(Default)]
struct State {
    /// By reference; none while the first reading is on its way.
    looks: BTreeMap<String, Option<GroundLook>>,
    /// Requests the thread has not finished.
    waiting: usize,
    recheck_asked: bool,
}

/// The pictures of the grounds that were asked for.
pub struct GroundImages {
    materials: Arc<GroundMaterials>,
    project: PathBuf,
    state: Arc<Mutex<State>>,
    /// The thread's end of the work, started by the first request. Dropping it ends the thread.
    requests: OnceLock<Sender<Request>>,
}

impl GroundImages {
    /// The grounds this installation ships and the images of the project at `project`.
    #[must_use]
    pub fn new(project: impl Into<PathBuf>) -> Self {
        Self::with_materials(GroundMaterials::installed().clone(), project)
    }

    /// As [`GroundImages::new`], with another installation's grounds.
    #[must_use]
    pub fn with_materials(materials: GroundMaterials, project: impl Into<PathBuf>) -> Self {
        Self {
            materials: Arc::new(materials),
            project: project.into(),
            state: Arc::default(),
            requests: OnceLock::new(),
        }
    }

    /// The grounds the installation ships.
    #[must_use]
    pub fn materials(&self) -> &GroundMaterials {
        &self.materials
    }

    /// What is known of a material's image. None until the first reading is done, which the first
    /// call asks for.
    #[must_use]
    pub fn look(&self, material: &str) -> Option<GroundLook> {
        let mut state = locked(&self.state);
        if let Some(known) = state.looks.get(material) {
            return known.clone();
        }
        state.looks.insert(material.to_string(), None);
        state.waiting += 1;
        drop(state);
        self.send(Request::Read(material.to_string()));
        None
    }

    /// Check every file read so far again, and read the ones that changed. Called on events, never on
    /// frames.
    pub fn recheck(&self) {
        let mut state = locked(&self.state);
        if state.looks.is_empty() || state.recheck_asked {
            return;
        }
        state.recheck_asked = true;
        state.waiting += 1;
        drop(state);
        self.send(Request::Recheck);
    }

    /// Whether something asked for is still on its way.
    #[must_use]
    pub fn is_reading(&self) -> bool {
        locked(&self.state).waiting > 0
    }

    fn send(&self, request: Request) {
        let requests = self.requests.get_or_init(|| {
            let (sender, receiver) = mpsc::channel();
            let reader = Reader {
                materials: Arc::clone(&self.materials),
                project: self.project.clone(),
                files: BTreeMap::new(),
            };
            let state = Arc::clone(&self.state);
            std::thread::Builder::new()
                .name("cy-editor-ground-images".into())
                .spawn(move || serve(reader, &receiver, &state))
                .expect("spawning the ground image reader");
            sender
        });
        // The thread ends only when this sender is dropped.
        let _ = requests.send(request);
    }
}

fn locked(state: &Mutex<State>) -> MutexGuard<'_, State> {
    // A panic while the lock was held left plain values, each consistent on its own.
    state.lock().unwrap_or_else(PoisonError::into_inner)
}

fn serve(mut reader: Reader, requests: &Receiver<Request>, state: &Mutex<State>) {
    while let Ok(request) = requests.recv() {
        let materials = match request {
            Request::Read(material) => vec![material],
            Request::Recheck => {
                let mut state = locked(state);
                // A change after this point is another event's to notice.
                state.recheck_asked = false;
                state.looks.keys().cloned().collect()
            }
        };
        for material in materials {
            let look = reader.look(&material);
            locked(state).looks.insert(material, Some(look));
        }
        locked(state).waiting -= 1;
    }
}

/// What a file looked like when it was read.
#[derive(Clone, Copy, PartialEq, Eq)]
struct Stamp {
    modified: Option<SystemTime>,
    length: u64,
}

type Reading = std::result::Result<Arc<GroundPicture>, String>;

/// The thread's own state: the files it has read.
struct Reader {
    materials: Arc<GroundMaterials>,
    project: PathBuf,
    files: BTreeMap<PathBuf, (Stamp, Reading)>,
}

impl Reader {
    fn look(&mut self, material: &str) -> GroundLook {
        if let Err(problem) = self.materials.check(material) {
            return GroundLook {
                picture: None,
                problem: Some(problem.to_string()),
            };
        }
        let materials = Arc::clone(&self.materials);
        let shipped = materials.named(material);
        let path = match shipped {
            Some(ground) => materials.albedo(ground),
            None if is_image(material) => self.project.join(material),
            None => return GroundLook::default(),
        };
        match self.picture(&path, shipped.map(|ground| ground.colour)) {
            Ok(picture) => GroundLook {
                picture: Some(picture),
                // Without its normals or its data a ground still has its colour.
                problem: shipped
                    .and_then(|ground| materials.missing_image(ground))
                    .map(|path| missing(&path)),
            },
            Err(problem) => GroundLook {
                picture: None,
                problem: Some(problem),
            },
        }
    }

    fn picture(&mut self, path: &Path, wanted: Option<[f32; 3]>) -> Reading {
        let Some(stamp) = stamp_of(path) else {
            self.files.remove(path);
            return Err(missing(path));
        };
        if let Some((_, reading)) = self.files.get(path).filter(|(known, _)| *known == stamp) {
            return reading.clone();
        }
        let reading = read(path, wanted)
            .map(Arc::new)
            .map_err(|problem| format!("{}: {problem}", path.display()));
        self.files
            .insert(path.to_path_buf(), (stamp, reading.clone()));
        reading
    }
}

fn is_image(material: &str) -> bool {
    Path::new(material)
        .extension()
        .is_some_and(|extension| extension == "png")
}

fn missing(path: &Path) -> String {
    format!("{} is missing", path.display())
}

fn stamp_of(path: &Path) -> Option<Stamp> {
    let metadata = std::fs::metadata(path).ok()?;
    metadata.is_file().then(|| Stamp {
        modified: metadata.modified().ok(),
        length: metadata.len(),
    })
}

/// Read an image, moved to average `wanted` where the ground it is drawn on is.
fn read(path: &Path, wanted: Option<[f32; 3]>) -> std::result::Result<GroundPicture, String> {
    static READINGS: AtomicU64 = AtomicU64::new(1);
    let bytes = std::fs::read(path).map_err(|error| error.to_string())?;
    let mut decoded = image::load_from_memory(&bytes)
        .map_err(|error| error.to_string())?
        .to_rgb8();
    if let Some(wanted) = wanted {
        recolour(&mut decoded, wanted);
    }
    let small = image::imageops::thumbnail(&decoded, PREVIEW_PIXELS, PREVIEW_PIXELS);
    Ok(GroundPicture {
        size: [small.width() as usize, small.height() as usize],
        colour: average(decoded.as_raw()),
        preview: small.into_raw(),
        version: READINGS.fetch_add(1, Ordering::Relaxed),
    })
}

/// The light an sRGB byte stands for.
fn to_light(byte: u8) -> f32 {
    let encoded = f32::from(byte) / 255.0;
    if encoded <= 0.04045 {
        encoded / 12.92
    } else {
        ((encoded + 0.055) / 1.055).powf(2.4)
    }
}

/// The sRGB byte nearest to a light, which may be brighter than a byte can say.
#[expect(
    clippy::cast_possible_truncation,
    clippy::cast_sign_loss,
    reason = "clamped to 0..=255 and rounded"
)]
fn to_byte(light: f32) -> u8 {
    let light = light.clamp(0.0, 1.0);
    let encoded = if light <= 0.003_130_8 {
        light * 12.92
    } else {
        1.055 * light.powf(1.0 / 2.4) - 0.055
    };
    (encoded * 255.0).round() as u8
}

/// Scale each channel's light so that the image averages `wanted`.
fn recolour(image: &mut [u8], wanted: [f32; 3]) {
    let mean = average(image).map(to_light);
    let tables: [Vec<u8>; 3] = std::array::from_fn(|channel| {
        let scale = wanted[channel] / mean[channel].max(1.0e-4);
        (0_u8..=255)
            .map(|value| to_byte(to_light(value) * scale))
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
            .map(|(value, count)| to_light(value) * count as f32)
            .sum();
        to_byte(light / pixels)
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::{Duration, Instant};

    const GRASS: &str = "engine:ground/grass";

    struct Sandbox(PathBuf);

    impl Sandbox {
        fn new(name: &str) -> Self {
            let path = std::env::temp_dir()
                .join(format!("cy-ground-images-{name}-{}", std::process::id()));
            let _ = std::fs::remove_dir_all(&path);
            std::fs::create_dir_all(&path).unwrap();
            Self(path)
        }
    }

    impl Drop for Sandbox {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.0);
        }
    }

    fn settle(images: &GroundImages) {
        let start = Instant::now();
        while images.is_reading() {
            assert!(start.elapsed() < Duration::from_secs(30), "still reading");
            std::thread::sleep(Duration::from_millis(1));
        }
    }

    fn settled(images: &GroundImages, material: &str) -> GroundLook {
        let _ = images.look(material);
        settle(images);
        images.look(material).expect("read once asked for")
    }

    fn shipped_file(name: &str) -> PathBuf {
        let shipped = GroundMaterials::installed();
        shipped
            .albedo(shipped.named(GRASS).unwrap())
            .with_file_name(name)
    }

    #[test]
    fn an_average_is_of_light_and_not_of_bytes() {
        // Half black and half white is half the light, which is stored as 188 and not 127.
        assert_eq!(average(&[0, 0, 0, 255, 255, 255]), [188, 188, 188]);
        assert_eq!(average(&[90, 120, 40, 90, 120, 40]), [90, 120, 40]);
        for byte in 0..=255 {
            assert_eq!(to_byte(to_light(byte)), byte);
        }
    }

    #[test]
    fn a_shipped_ground_is_answered_later_in_the_colour_the_list_gives_it() {
        let images = GroundImages::new("/nowhere");
        assert_eq!(images.look(GRASS), None, "a frame does not wait for a file");
        let look = settled(&images, GRASS);
        assert_eq!(look.problem, None);
        let picture = look.picture.unwrap();
        assert_eq!(picture.preview.len(), picture.size[0] * picture.size[1] * 3);
        // The list's linear 0.30 0.42 0.17. The photograph itself averages to tan.
        for (shown, wanted) in picture.colour.into_iter().zip([149_u8, 173, 115]) {
            assert!(shown.abs_diff(wanted) <= 3, "{:?}", picture.colour);
        }
        assert_eq!(settled(&images, "materials/a.cymat"), GroundLook::default());
    }

    #[test]
    fn a_missing_image_is_named_and_noticed_when_it_is_put_back() {
        let project = Sandbox::new("back");
        let images = GroundImages::new(&project.0);
        let look = settled(&images, "mud.png");
        assert_eq!(look.picture, None);
        assert!(look.problem.unwrap().ends_with("mud.png is missing"));

        std::fs::copy(shipped_file("dirt_albedo.png"), project.0.join("mud.png")).unwrap();
        assert!(settled(&images, "mud.png").picture.is_none(), "no event");
        images.recheck();
        let found = settled(&images, "mud.png");
        assert_eq!(found.problem, None);
        let first = found.picture.unwrap();

        // Nothing changed, so nothing is read; then another image, which is.
        images.recheck();
        let same = settled(&images, "mud.png").picture.unwrap();
        assert_eq!(same.version, first.version);
        std::fs::copy(shipped_file("sand_albedo.png"), project.0.join("mud.png")).unwrap();
        images.recheck();
        let other = settled(&images, "mud.png").picture.unwrap();
        assert_ne!(other.version, first.version);
        assert_ne!(other.colour, first.colour);

        std::fs::write(project.0.join("mud.png"), b"not an image").unwrap();
        images.recheck();
        let broken = settled(&images, "mud.png");
        assert_eq!(broken.picture, None);
        assert!(broken.problem.unwrap().contains("mud.png: "));
    }

    /// The panel never asks for a check: a command that ran is the event that brings one.
    #[test]
    fn a_command_has_the_grounds_checked_again() {
        let project = Sandbox::new("command");
        let mut editor = crate::Editor::default();
        editor.ground_images = GroundImages::new(&project.0);
        assert!(settled(&editor.ground_images, "mud.png").problem.is_some());
        std::fs::copy(shipped_file("dirt_albedo.png"), project.0.join("mud.png")).unwrap();

        let mut registry = cy_editor_commands::Registry::new();
        crate::builtin::register(&mut registry).unwrap();
        let _ = editor.invoke(
            &registry,
            "edit.undo",
            &cy_editor_commands::Scope::unrestricted(),
            &cy_editor_commands::Arguments::new(),
        );
        assert_eq!(settled(&editor.ground_images, "mud.png").problem, None);
    }

    #[test]
    fn a_ground_without_its_normals_is_reported_and_keeps_its_picture() {
        let package = Sandbox::new("package");
        let folder = package.0.join("content/terrain/textures");
        std::fs::create_dir_all(&folder).unwrap();
        for file in ["materials.txt", "grass_albedo.png", "grass_data.png"] {
            std::fs::copy(shipped_file(file), folder.join(file)).unwrap();
        }
        let lacking = GroundMaterials::above(&package.0).unwrap();
        let look = settled(&GroundImages::with_materials(lacking, &package.0), GRASS);
        assert!(look.picture.is_some());
        assert!(
            look.problem
                .unwrap()
                .ends_with("grass_normal.png is missing")
        );
    }

    #[test]
    fn a_ground_that_is_not_shipped_says_which_are() {
        let look = settled(&GroundImages::new("/nowhere"), "engine:ground/lava");
        assert_eq!(look.picture, None);
        assert!(look.problem.unwrap().contains("engine:ground/rock"));
    }
}
