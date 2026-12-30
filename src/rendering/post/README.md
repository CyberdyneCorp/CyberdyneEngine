# `src/rendering/post/` — layer 4

The post-process chain, in its defined order, with the colour space each stage operates in.

**Governed by**: `rendering-post-processing`, at **Working** for M7. Task 8.4.

## The files

| File | What it holds |
|---|---|
| `chain.h` | `PostStage` — the order, as data — the colour space of each stage, and `build_post_chain()` |
| `exposure.h` | manual, camera and automatic exposure; the histogram percentile; adaptation with two speeds |
| `tonemap.h` | the six operators, AgX by default, and the output transfer functions |
| `grading.h` | every grading control, the log encoding, and the bake into one 3D LUT |
| `lut.h` | the `.cube` parser, the display-referred log encoding the runtime table is indexed in, and the bake of a grade and a `.cube` into that table |
| `look.h` | the `.cygrade` look: the parametric controls, a `.cube` and the table size, as content |
| `effects.h` | the derivations: AO, froxel fog, circle of confusion, motion blur, bloom — the soft knee, the Karis weight, the level weights and the redistributing composite |
| `volumes.h` | the post-process volume stack, blended **per parameter** by normalised weight |
| `quality.h` | five levels per stage, each with a declared cost, and the fit against a frame budget |
| `temporal_binding.h` | the seam: the chain's temporal stage asks `TemporalFramework` for its history and never allocates one |

## The order is data, not a sequence of `if` statements

`PostStage`'s enumerator values **are** the specification's order, and `build_post_chain()` walks the
enumeration once appending what is enabled. A chain therefore cannot come out in a different order
than the specification lists, and moving a stage is a diff a reviewer sees rather than a behaviour
somebody notices later.

The alternative is how a bloom that runs after tonemapping gets into a renderer and stays there: by
the time anyone notices, the threshold has been re-tuned around the wrongness and fixing it changes
every scene.

A disabled stage is **absent**, not skipped. With nothing switched on, the chain is exactly three
stages — exposure, tonemap, output encoding — because those are what a frame cannot do without.

### Reconciling M7's task list with the specification

Task 8.4 names the chain as "AO, fog, exposure, DOF, bloom, tonemap, grading, AA, temporal
upscaling". The specification's fifteen steps are the normative order and are what is implemented,
and the two agree once two things are said:

* **"exposure" is the metering**, which is step 6 and therefore before depth of field. The exposure
  *multiply* is step 10, immediately before tonemapping. `tests/test_chain.cpp` asserts both.
* **Temporal upscaling is step 5, not last.** It and TAA are alternatives at the same step, before
  exposure, because they reconstruct scene-referred colour — a neighbourhood clamp over
  display-referred values clamps against a curve rather than against radiance. The AA that comes
  after grading is FXAA/SMAA, step 14. Both stages exist here and both are asserted in their places.

## Five things worth knowing before changing anything here

**The colour-space boundary is tonemapping, and it is asserted as a sweep.** Every stage before it is
scene-referred and every stage after it is display-referred, checked over the whole enumeration — so
a new stage cannot be added on the wrong side without failing the test. Bloom lands on the
scene-referred side, which is what makes its threshold meaningful in physical units; film grain lands
on the other, which is what makes its strength perceptually uniform.

**Auto-exposure meters a percentile, not a mean.** An average luminance is dragged by a window, a
bulb or a specular highlight, and the symptom is an interior that darkens as the camera turns toward
a window. `tests/test_exposure.cpp` measures both halves: a small bright window moves the exposure by
less than a third of a stop, and a window big enough to *be* the scene still moves it by two.

**The circle of confusion is signed.** Negative in front of the focus plane, positive behind it. The
near/far split reads that sign, and a magnitude-only CoC cannot express which side a sample is on —
which is exactly what near-field bleeding needs to know.

**The grading bake has to agree with the reference.** `apply_grading()` is what an artist sees and
`bake_grading_lut()` is what ships; a bake that drifts is a grade that looks different in the editor
and in the build. `tests/test_bake.cpp` compares them over the log-encoded range and holds the worst
relative difference under 6 %.

**Every stage declares a cost.** `rendering-post-processing` asks for it, and M7 `design.md` §2.10
says why it is load-bearing: an arbiter allocating milliseconds over a ladder it cannot price is
choosing blind. The declared numbers are the engine's defaults at a stated reference resolution of
1920 × 1080 — **they are declarations, not measurements of this machine**, because there is no device
in this module. A project that measures its own replaces the table.

## Bloom, from the setting to the pixel

Bloom is the first stage of this chain with a device pass behind it. The arithmetic stays here and
the passes live beside the frame's own, so the split is the same as for every other stage:

| Where | What |
|---|---|
| `PostChainConfig::bloom`, `AssemblyDescription::bloom` | the setting and its `BloomSettings`; off by default |
| `effects.h` | `bloom_prefilter` (the soft knee), `karis_weight`, `bloom_level_weight`, `bloom_composite`, `bloom_threshold_for_exposure` |
| `src/rendering/forward/…/bloom_chain.h` | the graph passes: prefilter, an optional steadying, downsamples, upsamples, composite — `FramePassKind::Bloom`, between the temporal stage and the post-process |
| `src/rendering/shaders/cy/bloom.slang` | the five fragment entry points; all but the steadying are the device twin of a function in `effects.h` |
| `src/rendering/pipeline/…/bloom_renderer.h` | the recorder: pipelines, the pass set, one push block per step; `FrameRecorder::set_bloom` attaches it |

**It moves energy; it does not add it.** The composite is `scene + intensity × (bloom −
prefilter(scene))`: each texel gives up `intensity` of its above-threshold part and receives
`intensity` of the blurred one. The upsample blends each level over the one above it by `scatter`,
so the level weights are `(1 − s)·sᵏ` and sum to one — the chain is a normalised blur of what the
threshold took. A frame with nothing above the knee is returned bit for bit, and so is any frame at
an intensity of zero, which is how `render.bloom` proves that turning bloom on at zero costs the
picture nothing. The optional lens dirt is the one term that adds light, and it is zero by default.

**The threshold is physical because the stage is before exposure.** A caller that thinks in display
terms uses `bloom_threshold_for_exposure(stops, stops_above_white)`, which converts a camera setting
into scene units; the beauty shot writes its threshold that way so the grade survives an exposure
change.

**The Karis weight is taken in thresholds.** The shader weights each of the 13-tap filter's five
boxes by `1 / (1 + luma / threshold)` on the first downsample. Divided by the threshold, the same
outlier is suppressed in a sun-lit scene measured in thousands as in a dim one measured in ones.

**A small light's glow is steadied, for a caller that asks.** `BloomRenderer::keep_history` keeps the chain's first level from one
frame to the next, moved along the motion vectors and held to a few times what is there now. Without it the glow of a lamp a few
texels across changes by half of itself as the camera moves. Where the light about a texel is more than twice what was kept, less is
kept, and at four times nothing: a lamp that is switched on or uncovered glows at once. Authored worlds ask for it; every other caller
has the passes it had.

**What the format cannot hold is taken as the most it can,** in the shader and in `bloom_prefilter`. An infinite texel would otherwise be infinity over infinity in the
prefilter, and the chain would spread that over the whole picture.

**What D3D12 needs.** The five fragment entry points compile to HLSL and to DXIL
(`slangc -target dxil -profile sm_6_0`, run by hand; nothing embeds the result yet). The vertex
stage is the frame's own `fullscreenVertex`, which DXC refuses
(`m11c:every-shader-reaches-every-target`, M11.d). A D3D12 bloom needs that vertex fix, embedded DXIL
beside the SPIR-V and MSL, and set 2 mapped to its register space.

## Depth of field, from the setting to the pixel

The second stage of this chain with a device pass behind it. The lens stays here; the gather lives
in its own module and reaches the frame through the stage seam:

| Where | What |
|---|---|
| `PostChainConfig::depth_of_field` | the setting; off by default |
| `effects.h` | `circle_of_confusion` — the thin-lens diameter, signed, as a fraction of the sensor height — and `track_focus` |
| `src/rendering/forward/…/frame.h` | `FramePassKind::DepthOfField`, between the temporal stage and bloom, and the target every later stage reads |
| `src/rendering/depth_of_field/` | the five dispatches: a half-resolution layer, the near field's tiles, the far and near gathers and the composite; `focus.h` twins every shader expression |

**The pixels come from the lens.** The gather's radius is half `circle_of_confusion` times the
image height, and `unit.render_dof` holds the device's expression to this module's function at every
distance it samples. Scene-referred and before bloom: a defocused highlight is a disc of the light
it carried, and bloom glows around the disc.

## What is here and what is not

No device and no shader. What is here is the arithmetic that decides what each effect *does*, which
is the part that is wrong when an effect looks wrong: the lens equation, the froxel depth
distribution and its inverse, the metering percentile, the tone curves, the grade and its bake, the
soft bloom threshold, the volume blend, the declared costs. Every one of them is checkable without a
GPU.

The gathers, the blurs, the histogram compute pass and the froxel volume itself are shaders, and
they belong with the frame's passes. Bloom's downsample and upsample chain is the first of them to
exist — see the section above — the metering histogram is the second, in
`src/rendering/grading/`, the depth of field gather the third, in `src/rendering/depth_of_field/`,
and the froxel volume the fourth, in `src/rendering/fog/`; the others do not yet.

Two stages of this chain are consumers of `src/rendering/temporal/` rather than implementations:
`rendering-post-processing` says TAA "SHALL consume the temporal framework… It SHALL NOT implement
its own". `temporal_binding.h` is where that is written down — the temporal stage gets its history by
asking, through a `ConsumerId` only the framework can mint — and **nothing in this module allocates a
history buffer or owns a jitter sequence**, which is the property that sentence is about.
`build_post_chain()` refuses — or asks for — motion vectors for the same reason rather than assuming
them.

The internal resolution an upscaler renders at arrives as a parameter and is never decided here:
`rendering-post-processing` says it "SHALL be a budget allocation held by the renderer budget
arbiter… not an independent controller measuring frame time".

## Exposure and grading on the device

`src/rendering/grading/` runs this module's exposure and grading arithmetic on a frame: three
compute dispatches meter the scene-referred colour into a 256-bin histogram and adapt an EV100
(`luminance_histogram_bin`, `metered_ev100`, `adapt_ev100`, statement for statement), and a graded
resolve applies the exposure, the tone curve and one lookup into a table `bake_display_lut` baked.

| Where | What |
|---|---|
| `exposure.h` | `exposure_stops_for_ev100` — a physical EV100 as the stops the frame's globals carry, `-EV100 - log2(1.2)`; the histogram binning; `adaptation_seconds`, the stated adaptation time |
| `lut.h` | `display_log_encode`: `log2(1 + 4096 x) / log2(4097)`, exact at 0 and 1, for step 12's [0, 1] range; the table stores encoded outputs, so interpolation is exact for anything linear in the encoding |
| `look.h` | the `.cygrade` file a look is committed as; `content/beauty/looks/` holds two |

**Two encodings, two places in the chain.** `log_encode` spans eighteen stops of scene light and is
what a pre-tonemap table would want; `display_log_encode` spans the display range and is what the
runtime's step-12 table uses. `bake_grading_lut` and `bake_display_lut` are the two bakes, and each
has its own agreement test in `integration.render_post_bake`.

## Volumetric fog on the device

The fog stage's pass is in `src/rendering/fog/`, not here, and it calls this module's arithmetic
rather than re-deriving it: the volume's slices are `froxel_slice_depth`, the medium's phase is
`henyey_greenstein`, and every sub-step of the march is `integrate_froxel` — the same step
`forward scattering brightens fog toward a light, and the integral conserves energy` pins here, now
held to the single-scattering equation on a device by `render.volumetric_fog`.
`PostChainConfig::volumetric_fog` switches the frame's `FramePassKind::VolumetricFog` stage on.

## Ambient occlusion on the device

The ambient occlusion stage's passes are in `src/rendering/occlusion/`, not here: it reads
`AmbientOcclusionSettings`' radius and power, and `occlusion::write_occlusion_control` carries
`apply_to_direct` and `direct_strength` into the frame's `FrameViewData::occlusion_control`.
`apply_ambient_occlusion` and `specular_occlusion` in `effects.h` remain the host arithmetic.
