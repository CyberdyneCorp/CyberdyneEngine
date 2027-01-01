# `src/rendering/temporal/` — layer 4

CyberTemporal: the single framework that owns everything accumulating across frames.

**Governed by**: `temporal-rendering`, at **Working** for M7. Task 8.3 — and the word "one" in that
task is the requirement.

## The files

| File | What it holds |
|---|---|
| `jitter.h` | the Halton sequence, the current and previous offsets, the NDC conversion, and pinned mode — which fixes where the sequence STARTS and then steps, because a pin that held one sample made every pinned capture an unjittered one |
| `motion.h` | `derive_surface_motion()` and the one motion-vector convention, written down once |
| `reprojection.h` | the four history states and the classification every consumer reads instead of deriving |
| `history.h` | history declarations, their provenance, and what each costs |
| `framework.h` | `TemporalFramework` — consumer registration, invalidation detection and broadcast, the single jitter application, and the diagnostics |

## Why "one" is a requirement and not an aspiration

Temporal antialiasing, temporal upscaling, screen-space reflections, screen-space GI, ambient
occlusion, volumetric integration and shadow caching all need the same six things. Specified per
effect they get implemented per effect, disagree about conventions, and each carry their own
history-invalidation bug. M7 `design.md` §5 lists it first among the things that must not be
retrofitted: **five reprojections that disagree about history invalidation is the defect that cannot
be found from a screenshot.**

Three properties of the interface make the single framework the path of least resistance rather than
a rule somebody has to remember:

1. **A consumer cannot get history without registering.** `declare_history()` takes a `ConsumerId`
   that only `register_consumer()` mints, and it refuses an invalid one — so the memory report and
   the invalidation broadcast cannot have a member the framework does not know about.
2. **A consumer cannot apply jitter.** `jitter()` is read-only, `jittered_view_projection()` is the
   one place the offset reaches a matrix, and `needs_jitter` is declared at registration — which is
   what makes "no consumer, no jitter" a computed answer rather than a flag to clear.
3. **Invalidation is broadcast, never polled.** `begin_frame()` invalidates every history in the
   same frame, and it reaches a consumer *as a classification* (`Unrepresentable`) rather than as a
   second flag beside the state. There is no per-consumer notification to miss.

Every test in `tests/test_framework.cpp` registers **two** consumers, because a suite with one would
pass just as well against five separate frameworks.

## The two conventions, and why they are asserted rather than commented

**A motion vector takes a pixel to where its surface was last frame, in normalised screen space,
with jitter removed.** So `history_uv = current_uv + motion`, and a static surface under a static
camera has a motion vector of exactly zero however the projection was jittered.

The direction points at the past because every consumer of a motion vector is reading history;
storing the forward vector means every consumer negates and the one that forgets produces a trail
that points the wrong way. The jitter is removed here and not per consumer because leaving it in
makes a static scene's motion vectors a sub-pixel dither, which reads as camera shake to a
neighbourhood clamp and is the classic source of "TAA is soft and I cannot find why".

Both are sign errors that are invisible in a still frame, so `tests/test_motion.cpp` asserts them
against a case whose two answers differ visibly.

## `view` and `projection` are separate fields on purpose

"The projection changed" and "the camera moved" are different invalidation causes, and a
pre-multiplied view-projection matrix cannot tell them apart. A field-of-view change mid-shot must
invalidate history; walking must not. `TemporalView::view_projection()` composes them where a
consumer needs the product.

## What is here and what is not

**A volume's history has its own extent.** The volumetric fog declares its froxels, W by H·D, with `fixed_width` and
`fixed_height`: a resize still invalidates it and leaves its extent. `release_history` ends one its owner no longer writes.
`volume_jitter` is a volume's sixteen places, in three dimensions and centred on the cell; it moves no projection, so its
consumer registers without `needs_jitter`.

**A history can be of the world and not of the picture** (`HistoryDeclaration::of_the_world`). A host that cuts because the
anti-aliasing would leave ghosts of near surfaces says `TemporalInvalidation::Surfaces`, which such a history outlives. Every
other cause ends all of them, and a host that gives both causes in a frame has given the stronger.

**The jitter is a fraction of a RENDERED pixel.** `TemporalView::render_width`/`render_height` are
the extent the scene is drawn at when a temporal upscaler reconstructs a larger output, and
`jittered_view_projection()` divides the offset by them; zero is the view's own extent. The view,
the histories and the invalidation causes stay at the output extent, so moving the render extent —
dynamic resolution — is not a resolution change and invalidates nothing. `HistoryFormat::Rg32F` is
the upscaler's state history.


The framework itself owns no device. It decides what the jitter **is**, what a motion vector
**means**, **when** history becomes invalid and what each pixel's history state **is**. The pipeline
layer realizes that declaration as two persistent RGBA16F images and executes a fullscreen resolve
in `FramePassKind::Temporal`; `FrameAssembly` imports, marks and swaps them only after successful
execution. `HistoryResource::bytes()` remains the accounting figure for diagnostics.

The per-pixel motion vector pass remains in the forward frame, and since `add-motion-blur` it
derives PER-OBJECT motion as well as the camera's: `pipeline::FrameBindings` keeps the instance rows
it uploaded last frame (`pipeline/instance_history.h`), rebases them by the camera displacement this
framework reports, and writes each row's previous placement after the current rows; the depth
prepass pushes every vertex through its previous placement and its previous position — the same
stream for a rigid mesh, the other half of a double-buffered output for a deformed one — and writes
the velocity attachment the temporal resolve and the motion blur stage read. A row with no history
(first seen, a recycled slot, or a cut this framework reported) carries camera motion alone. With no
previous rows the arithmetic is the camera-only prepass's, byte for byte; `render.motion_blur` pins
that and measures the moving case against the geometry.

**What is seen through has no motion vector.** A sprite adds what it covers to the target's alpha,
which an opaque surface leaves at one or less, and `temporalResolve` takes that much less from its
history. An upscaled frame has the upscaler's own mask (`AssemblyDescription::reactive_mask`).
