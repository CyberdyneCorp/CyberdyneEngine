// SPDX-License-Identifier: MIT
//! What the engine evaluated for the edited terrain, and how a reply changes it.
//!
//! A region of 1024 m is eleven megabytes, and one dab of a brush changes a tile or four of its 256.
//! The engine is told which generation the editor holds and answers with the tiles that changed
//! since, which are written over the ones held. What is drawn from the lattice is kept the same
//! way: [`TerrainEvaluation::changed_since`] names the tiles to draw again.
//!
//! The payload formats are the engine's, stated once in `src/editor_backend/include/cy/editor/
//! terrain_service.h`.

use cy_editor_core::codec::Reader;
use cy_editor_core::problem::{Problem, Result};

/// The format of a reply that carries the whole region.
pub const TERRAIN_REPLY_FORMAT: u32 = 1;
/// The format of one that carries the tiles that changed.
pub const TERRAIN_TILES_REPLY_FORMAT: u32 = 2;
/// Quads along a tile's edge.
pub const TILE_QUADS: usize = 64;

/// One region of the terrain whose navigation the engine flagged stale, in metres.
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct StaleRegion {
    /// Minimum corner along x.
    pub min_x: f32,
    /// Minimum corner along z.
    pub min_z: f32,
    /// Maximum corner along x.
    pub max_x: f32,
    /// Maximum corner along z.
    pub max_z: f32,
}

/// What the engine evaluated for the edited terrain.
#[derive(Clone, PartialEq, Debug)]
pub struct TerrainEvaluation {
    /// Increments with every evaluation the engine session made.
    pub generation: u64,
    /// Samples along each edge.
    pub edge: u32,
    /// Metres along each edge.
    pub extent: f32,
    /// The range stored heights are quantised over.
    pub height_min: f32,
    /// See `height_min`.
    pub height_max: f32,
    /// Triangles the engine's meshing emitted for rendering.
    pub rendered_triangles: u32,
    /// Quads rendering left open because they are holes.
    pub rendered_hole_quads: u32,
    /// Collision samples the engine marked as holes.
    pub collision_holes: u32,
    /// Regions whose navigation is stale until it is rebaked.
    pub stale: Vec<StaleRegion>,
    /// `edge * edge` stored heights, rows along x.
    pub heights: Vec<u16>,
    /// `(edge - 1)^2` texels: four layers then four weights.
    pub texels: Vec<[u8; 8]>,
    /// `(edge - 1)^2` flags: one where the surface is cut away.
    pub holes: Vec<u8>,
    /// The editor's own count of the answers it took, which unlike `generation` never starts again.
    pub revision: u64,
    /// The `revision` that last changed each tile, rows along x.
    pub tile_revisions: Vec<u64>,
}

/// The fields every reply has between its generation and its lattice.
struct Summary {
    edge: u32,
    extent: f32,
    height_min: f32,
    height_max: f32,
    rendered_triangles: u32,
    rendered_hole_quads: u32,
    collision_holes: u32,
    stale: Vec<StaleRegion>,
}

/// A square of quads with the samples around it, as a reply carries one.
struct Window<'a> {
    heights: &'a [u8],
    texels: &'a [u8],
    holes: &'a [u8],
}

fn refuse(detail: impl Into<String>) -> Problem {
    Problem::new("read the engine's terrain", detail.into())
}

impl Summary {
    fn read(reader: &mut Reader<'_>) -> Result<Self> {
        let edge = reader.u32()?;
        if !(2..=1025).contains(&edge) {
            return Err(refuse(format!(
                "an edge of {edge} samples is outside what the engine evaluates"
            )));
        }
        let mut summary = Self {
            edge,
            extent: reader.f32()?,
            height_min: reader.f32()?,
            height_max: reader.f32()?,
            rendered_triangles: reader.u32()?,
            rendered_hole_quads: reader.u32()?,
            collision_holes: reader.u32()?,
            stale: Vec::new(),
        };
        let stale = reader.u32()?;
        if stale > 4096 {
            return Err(refuse("the stale navigation list is unbounded"));
        }
        for _ in 0..stale {
            summary.stale.push(StaleRegion {
                min_x: reader.f32()?,
                min_z: reader.f32()?,
                max_x: reader.f32()?,
                max_z: reader.f32()?,
            });
        }
        Ok(summary)
    }
}

impl<'a> Window<'a> {
    fn read(reader: &mut Reader<'a>, quads: usize) -> Result<Self> {
        Ok(Self {
            heights: reader.raw((quads + 1) * (quads + 1) * 2)?,
            texels: reader.raw(quads * quads * 8)?,
            holes: reader.raw(quads * quads)?,
        })
    }

    fn heights(bytes: &[u8]) -> impl Iterator<Item = u16> {
        bytes.as_chunks().0.iter().copied().map(u16::from_le_bytes)
    }
}

fn finished(reader: &Reader<'_>) -> Result<()> {
    if reader.is_empty() {
        return Ok(());
    }
    Err(refuse(format!(
        "{} trailing bytes remain",
        reader.remaining()
    )))
}

impl TerrainEvaluation {
    /// Decode a reply that carries the whole region, refusing a truncated or inconsistent one.
    pub fn decode(bytes: &[u8]) -> Result<Self> {
        Self::take(None, bytes, 1)?
            .ok_or_else(|| refuse("it changes an evaluation the editor does not hold"))
    }

    /// Read a reply as the editor's answer number `revision`: a whole evaluation is returned, and
    /// changed tiles are written over `held`. A reply that is refused changes nothing.
    pub fn take(held: Option<&mut Self>, bytes: &[u8], revision: u64) -> Result<Option<Self>> {
        let mut reader = Reader::new(bytes);
        match reader.u32()? {
            TERRAIN_REPLY_FORMAT => Self::whole(reader, revision).map(Some),
            TERRAIN_TILES_REPLY_FORMAT => held
                .ok_or_else(|| refuse("it changes an evaluation the editor does not hold"))?
                .change(reader, revision)
                .map(|()| None),
            format => Err(refuse(format!("reply format {format} is unsupported"))),
        }
    }

    fn whole(mut reader: Reader<'_>, revision: u64) -> Result<Self> {
        let generation = reader.u64()?;
        let summary = Summary::read(&mut reader)?;
        let quads = (summary.edge - 1) as usize;
        let window = Window::read(&mut reader, quads)?;
        finished(&reader)?;
        let mut evaluation = Self {
            generation,
            edge: summary.edge,
            extent: summary.extent,
            height_min: summary.height_min,
            height_max: summary.height_max,
            rendered_triangles: 0,
            rendered_hole_quads: 0,
            collision_holes: 0,
            stale: Vec::new(),
            heights: Window::heights(window.heights).collect(),
            texels: window.texels.as_chunks().0.to_vec(),
            holes: window.holes.to_vec(),
            revision,
            tile_revisions: vec![revision; quads.div_ceil(TILE_QUADS).pow(2)],
        };
        evaluation.summarise(summary);
        Ok(evaluation)
    }

    fn summarise(&mut self, summary: Summary) {
        self.rendered_triangles = summary.rendered_triangles;
        self.rendered_hole_quads = summary.rendered_hole_quads;
        self.collision_holes = summary.collision_holes;
        self.stale = summary.stale;
    }

    fn change(&mut self, mut reader: Reader<'_>, revision: u64) -> Result<()> {
        let generation = reader.u64()?;
        let base = reader.u64()?;
        let summary = Summary::read(&mut reader)?;
        let same = base == self.generation
            && summary.edge == self.edge
            && summary.extent.to_bits() == self.extent.to_bits();
        if !same {
            return Err(refuse(format!(
                "it changes generation {base}, and the editor holds {}",
                self.generation
            )));
        }
        // Everything is read before anything is written.
        let count = reader.u32()? as usize;
        if count > self.tile_revisions.len() {
            return Err(refuse(format!("{count} tiles are more than there are")));
        }
        let mut tiles = Vec::with_capacity(count);
        for _ in 0..count {
            let tile = reader.u32()? as usize;
            if tile >= self.tile_revisions.len() || !self.quads().is_multiple_of(TILE_QUADS) {
                return Err(refuse(format!("there is no tile {tile}")));
            }
            tiles.push((tile, Window::read(&mut reader, TILE_QUADS)?));
        }
        finished(&reader)?;
        for (tile, window) in &tiles {
            self.write(*tile, window);
            self.tile_revisions[*tile] = revision;
        }
        self.generation = generation;
        self.revision = revision;
        self.summarise(summary);
        Ok(())
    }

    fn write(&mut self, tile: usize, window: &Window<'_>) {
        let (x, z) = self.tile_corner(tile);
        let (edge, quads) = (self.edge as usize, self.quads());
        let samples = TILE_QUADS + 1;
        for (row, bytes) in window.heights.chunks_exact(samples * 2).enumerate() {
            let start = (z + row) * edge + x;
            for (held, height) in self.heights[start..start + samples]
                .iter_mut()
                .zip(Window::heights(bytes))
            {
                *held = height;
            }
        }
        let texels = window.texels.as_chunks().0.chunks_exact(TILE_QUADS);
        let holes = window.holes.chunks_exact(TILE_QUADS);
        for (row, (texels, holes)) in texels.zip(holes).enumerate() {
            let start = (z + row) * quads + x;
            self.texels[start..start + TILE_QUADS].copy_from_slice(texels);
            self.holes[start..start + TILE_QUADS].copy_from_slice(holes);
        }
    }

    /// Quads along the region's edge.
    #[must_use]
    pub const fn quads(&self) -> usize {
        (self.edge - 1) as usize
    }

    /// The first quad of a tile, along x and along z.
    #[must_use]
    pub const fn tile_corner(&self, tile: usize) -> (usize, usize) {
        let across = self.quads().div_ceil(TILE_QUADS);
        ((tile % across) * TILE_QUADS, (tile / across) * TILE_QUADS)
    }

    /// The tiles changed by an answer later than `revision`.
    pub fn changed_since(&self, revision: u64) -> impl Iterator<Item = usize> {
        self.tile_revisions
            .iter()
            .enumerate()
            .filter(move |(_, changed)| **changed > revision)
            .map(|(tile, _)| tile)
    }

    /// The height at a sample, in metres.
    #[must_use]
    pub fn height(&self, x: u32, z: u32) -> f32 {
        let stored = self.heights[(z as usize) * (self.edge as usize) + x as usize];
        self.height_min + (f32::from(stored) / 65535.0) * (self.height_max - self.height_min)
    }

    /// FNV-1a over the stored heights: equal digests are byte-identical heights for any agent
    /// that compares two evaluations without receiving the lattice.
    #[must_use]
    pub fn heights_digest(&self) -> u64 {
        fnv(self.heights.iter().flat_map(|height| height.to_le_bytes()))
    }

    /// FNV-1a over the texels and holes.
    #[must_use]
    pub fn weights_digest(&self) -> u64 {
        fnv(self
            .texels
            .iter()
            .flat_map(|texel| texel.iter().copied())
            .chain(self.holes.iter().copied()))
    }

    /// Quads cut away.
    #[must_use]
    pub fn hole_count(&self) -> usize {
        self.holes.iter().filter(|hole| **hole != 0).count()
    }
}

fn fnv(bytes: impl Iterator<Item = u8>) -> u64 {
    bytes.fold(0xCBF2_9CE4_8422_2325_u64, |hash, byte| {
        (hash ^ u64::from(byte)).wrapping_mul(0x0000_0100_0000_01B3)
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::terrain_engine::tests::reply;
    use cy_editor_core::codec::Writer;

    /// Two tiles along each edge.
    const EDGE: u32 = 129;

    /// A reply that changes generation `base`: `tiles` with every height, layer and hole at the
    /// tile's value.
    fn changes(base: u64, tiles: &[(u32, u8)]) -> Vec<u8> {
        let mut writer = Writer::new();
        writer.u32(TERRAIN_TILES_REPLY_FORMAT);
        writer.u64(base + 1);
        writer.u64(base);
        writer.u32(EDGE);
        for value in [128.0, -512.0, 1536.0] {
            writer.f32(value);
        }
        for value in [90, 8, 9, 0, u32::try_from(tiles.len()).unwrap()] {
            writer.u32(value);
        }
        for (tile, value) in tiles {
            writer.u32(*tile);
            for _ in 0..65 * 65 * 2 + 64 * 64 * 9 {
                writer.u8(*value);
            }
        }
        writer.finish()
    }

    #[test]
    fn an_engine_reply_decodes_to_its_lattice_holes_and_stale_regions() {
        let evaluation =
            TerrainEvaluation::decode(&reply(3, &[[1.0, 2.0, 3.0, 4.0]], 16384, &[1])).unwrap();
        assert_eq!(evaluation.generation, 3);
        assert_eq!(evaluation.edge, 3);
        assert_eq!(evaluation.heights.len(), 9);
        assert_eq!(evaluation.texels.len(), 4);
        assert_eq!(evaluation.hole_count(), 1);
        assert_eq!(evaluation.collision_holes, 7);
        assert_eq!(
            evaluation.stale,
            [StaleRegion {
                min_x: 1.0,
                min_z: 2.0,
                max_x: 3.0,
                max_z: 4.0
            }]
        );
        assert!((evaluation.height(0, 0) - (-512.0 + 2048.0 * 16384.0 / 65535.0)).abs() < 1e-3);
    }

    #[test]
    fn a_truncated_or_padded_reply_is_refused() {
        let bytes = reply(3, &[], 0, &[]);
        assert!(TerrainEvaluation::decode(&bytes[..bytes.len() - 1]).is_err());
        let mut padded = bytes;
        padded.push(0);
        assert!(TerrainEvaluation::decode(&padded).is_err());
    }

    #[test]
    fn digests_distinguish_heights_and_weights_separately() {
        let base = TerrainEvaluation::decode(&reply(3, &[], 100, &[])).unwrap();
        let raised = TerrainEvaluation::decode(&reply(3, &[], 101, &[])).unwrap();
        let holed = TerrainEvaluation::decode(&reply(3, &[], 100, &[2])).unwrap();
        assert_ne!(base.heights_digest(), raised.heights_digest());
        assert_eq!(base.weights_digest(), raised.weights_digest());
        assert_eq!(base.heights_digest(), holed.heights_digest());
        assert_ne!(base.weights_digest(), holed.weights_digest());
    }

    #[test]
    fn changed_tiles_are_written_over_the_evaluation_held_and_nothing_else_is() {
        let mut held = TerrainEvaluation::decode(&reply(EDGE, &[[0.0; 4]], 0, &[])).unwrap();
        let before = held.clone();
        let whole = TerrainEvaluation::take(Some(&mut held), &changes(3, &[(1, 5)]), 2).unwrap();
        assert!(whole.is_none(), "it changed the one held");
        assert_eq!((held.generation, held.revision), (4, 2));
        assert_eq!((held.rendered_triangles, held.rendered_hole_quads), (90, 8));
        assert!(held.stale.is_empty());
        // The second tile along x: samples 64 to 128 of the first 65 rows, and its 64 x 64 quads.
        for z in 0..EDGE as usize {
            for x in 0..EDGE as usize {
                let at = z * EDGE as usize + x;
                let inside = x >= 64 && z <= 64;
                let expected = if inside { 0x0505 } else { before.heights[at] };
                assert_eq!(held.heights[at], expected, "the sample at {x} {z}");
            }
        }
        for z in 0..128 {
            for x in 0..128 {
                let (at, inside) = (z * 128 + x, x >= 64 && z < 64);
                assert_eq!(held.holes[at] == 5, inside, "the hole at {x} {z}");
                assert_eq!(held.texels[at] == [5; 8], inside, "the texel at {x} {z}");
            }
        }
    }

    #[test]
    fn the_tiles_changed_since_an_answer_are_named_until_they_are_drawn() {
        let mut held = TerrainEvaluation::decode(&reply(EDGE, &[], 0, &[])).unwrap();
        assert_eq!(held.changed_since(0).count(), 4);
        assert_eq!(held.changed_since(held.revision).count(), 0);
        TerrainEvaluation::take(Some(&mut held), &changes(3, &[(1, 5)]), 2).unwrap();
        TerrainEvaluation::take(Some(&mut held), &changes(4, &[(2, 6)]), 3).unwrap();
        assert_eq!(held.changed_since(1).collect::<Vec<_>>(), [1, 2]);
        assert_eq!(held.changed_since(2).collect::<Vec<_>>(), [2]);
        assert_eq!(held.tile_corner(2), (0, 64));
    }

    #[test]
    fn a_change_that_does_not_fit_what_is_held_is_refused_and_changes_nothing() {
        let mut held = TerrainEvaluation::decode(&reply(EDGE, &[], 0, &[])).unwrap();
        let before = held.clone();
        let whole = changes(3, &[(1, 5)]);
        let mut padded = whole.clone();
        padded.push(0);
        for (bytes, why) in [
            (changes(9, &[(1, 5)]), "holds 3"),
            (changes(3, &[(1, 5), (4, 5)]), "no tile 4"),
            (changes(3, &[(0, 1); 5]), "more than there are"),
            (whole[..whole.len() - 1].to_vec(), "more bytes"),
            (padded, "trailing"),
        ] {
            let problem = TerrainEvaluation::take(Some(&mut held), &bytes, 2).unwrap_err();
            assert!(problem.to_string().contains(why), "{problem}");
            assert_eq!(held, before);
        }
        assert!(
            TerrainEvaluation::decode(&whole).is_err(),
            "nothing is held"
        );
    }
}
