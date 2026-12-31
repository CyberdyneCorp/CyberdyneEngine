## Shipped content

**M11.c task 6.2.** `thirdparty-dependencies`' governance applies to content the project ships as
much as to code it links, and M11.c is the rung that first made the project ship any.

Everything under `content/` is **the project's own**, licensed as the rest of this repository is
([`LICENSE`](LICENSE)), **except the ground textures in `content/terrain/textures/`, the plants in
`content/vegetation/`, the rocks in `content/rocks/` and the third-person hero in
`content/third-person/hero/`**, which are third-party work, or derived from it, under CC0 1.0.

| what | where | provenance |
|---|---|---|
| Nine PNG textures | `content/beauty/textures/` | generated from seed `0x5EEDB107` by `tools/content/make_beauty_textures.py` — [the record](content/beauty/textures/PROVENANCE.md) |
| Three material graphs | `content/beauty/materials/` | authored on the editor's own node-graph canvas by `cy-author-material`; the `.cygraph` is written by the engine |
| Six primitive sources | `content/beauty/meshes/` | six-line `.cyprim` files; the geometry is `cy::import::build_primitive_mesh`'s |
| One scene | `content/beauty/shot.cyshot` | the camera, the sun, the grade and thirty-one placements |
| Twenty-seven PNG ground and stone textures | `content/terrain/textures/` | **third-party, CC0 1.0**: nine [Poly Haven](https://polyhaven.com) texture sets, resized and packed by `tools/content/make_ground_textures.py` from originals pinned by digest — [the record](content/terrain/textures/PROVENANCE.md) |
| The RTS test map's source | `content/rts/frontier.cymap` | written by hand in this repository; cooked by `cy_rts_map_cook` into a package whose terrain, painting and forest the engine computes from it, whose meshes `samples/13-rts-api/map/map_meshes.cpp` builds from primitives and the rocks below, and whose textures are the three `content/beauty` albedo images, the ground textures above, the rocks' atlas and a baked terrain albedo — [the record](content/rts/PROVENANCE.md) |
| Four plants, their atlases and bark | `content/vegetation/` | **third-party, CC0 1.0**: four [Poly Haven](https://polyhaven.com) models, reduced to three levels and photographed onto cards by `tools/content/make_plants.py` from originals pinned by digest — [the record](content/vegetation/PROVENANCE.md) |
| Five rocks and their atlas | `content/rocks/` | **third-party, CC0 1.0**: five [Poly Haven](https://polyhaven.com) scans, reduced to two levels and baked into one atlas by `tools/content/make_rocks.py` from originals pinned by digest — [the record](content/rocks/PROVENANCE.md) |
| The abbey world's models and stone | `samples/17-authored-world/project/models/`, `textures/` | made in this repository by `tools/content/make_abbey_kit.py`; the boulder is one of the rocks above, and the stone's image is the rock of `content/terrain/textures`, both **CC0 1.0** |
| The third-person demo's level | `content/third-person/hillside.cymap` | written by hand in this repository; cooked by `cy_rts_map_cook` like the RTS test map, its meshes the same kit's, its textures the ground and stone textures above, one `content/beauty` image and a baked terrain albedo; the demo's sounds are built at run time by `samples/14-third-person` from a fixed sequence — [the record](content/third-person/PROVENANCE.md) |
| The third-person demo's hero: a character, its four maps and six motions | `content/third-person/hero/` | **third-party, CC0 1.0**: [Sci-fi soldier](https://opengameart.org/content/sci-fi-soldier) by Irondust and [Universal Animation Library](https://opengameart.org/content/universal-animation-library) by Quaternius, reduced and converted by `tools/content/make_hero_assets.py` from archives pinned by digest — [the record](content/third-person/hero/PROVENANCE.md) |
| Audio fixtures, a music loop and an ambience bed | `content/audio/` | synthesised from integer arithmetic and fixed seeds by `tools/content/make_audio.py` and encoded with ffmpeg: three encodings of the audio suites' reference signal (FLAC, Ogg Vorbis, MP3), the RTS theme and the third-person demo's streamed wind (issue #87) — [the record](content/audio/PROVENANCE.md) |
| The strategy game's sounds | `samples/12-rts/project/game/audio/` | **third-party, CC0 1.0**: pieces of nine recordings from [OpenGameArt](https://opengameart.org) by StarNinjas, artisticdude, rubberduck, thebardofblasphemy, jordan4ibanez, kheetor, StumpyStrust and Kenney, cut and levelled by `tools/content/make_rts_sounds.py` from originals pinned by digest; the music is the project's own — [the record](samples/12-rts/project/game/audio/PROVENANCE.md) |
| The strategy game's soldiers, workers and buildings | `samples/12-rts/project/characters/`, `models/` | **third-party, CC0 1.0**: characters by System G6, houses and a gatehouse by Daniel Andersson, a shield by Lucian Pavel and a bow by djonvincent, from [OpenGameArt](https://opengameart.org), cut, joined, dyed and animated by `tools/content/make_rts_models.py` from archives pinned by digest; the gold, the timber and the scaffolds are the project's own — [the record](samples/12-rts/project/models/PROVENANCE.md) |

**The rule this establishes, for whoever adds the next asset**: a file under `content/` carries a
`PROVENANCE.md` beside it naming its licence and either the generator and seed that produce it or the
source it came from and the terms it came under. A file that carries neither does not get committed.

### Data compiled into the engine

One third-party work is compiled into the engine as data rather than linked as code:

| what | where | provenance |
|---|---|---|
| The built-in interface font: printable ASCII from the X Window System's `misc-fixed` 6x13 bitmap font | `src/ui/text/src/builtin_font_data.h` | **public domain** — the font's own `COPYRIGHT` property reads "Public domain font. Share and enjoy." Generated by `src/ui/text/tools/make_builtin_font.py` from `src/ui/text/tools/6x13-ascii.bdf`, whose glyphs came from the `xfonts-base` package's `6x13.pcf.gz` |

It was a stand-in until the engine could draw real fonts (`text-and-fonts`, issue #86). It stays as
the interface's fallback face, and as the whole of its text in a build with `CY_TEXT` off.

### Fonts

Issue #86. Fonts the project carries in [`deps/fonts/`](fonts/PROVENANCE.md), every one produced by
`tools/content/make_fonts.py` from a pinned upstream file:

| what | where | provenance |
|---|---|---|
| CyberUI's interface font: Noto Sans, Latin and Latin-1, its weight axis kept, compiled into `cy::ui-text` with `CY_TEXT` | `deps/fonts/NotoSans-Latin-VF.ttf` | **SIL Open Font License 1.1** ([`deps/fonts/OFL.txt`](fonts/OFL.txt)), no Reserved Font Name. Copyright 2022 The Noto Project Authors. Subset from google/fonts at `5e8a3ba8` |
| Test faces: Noto Sans Arabic, Devanagari, Thai and Hebrew, subset and instanced at Regular; the Hebrew subset as WOFF; the Thai and Hebrew subsets as a collection | `deps/fonts/NotoSans*-Subset.*`, `deps/fonts/NotoSansThaiHebrew.ttc` | **SIL Open Font License 1.1**, as above. Read by the tests; not compiled into anything |
| `CyberColourTest.ttf`: one COLRv0 glyph | `deps/fonts/` | the project's own, licensed as this repository is; built from nothing by the same script |
