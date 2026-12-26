# Design

## A game's notices come from its link closure

A list kept by hand is wrong by the second dependency, and the manifest alone lists what the engine
*can* use. The one place that knows what a game links is the build graph, once every target is
declared. `cy_ships` walks it in a deferred call, takes each `cy_dep_<id>` it reaches, and generates a
source file with the licence texts. Third-party data compiled into a target, the interface font, adds
its own with `cy_carries_notice`.

A library on the link line that the linker then drops is still listed. That errs towards one notice
too many, never one too few.

## Two checks of the footprint

The closure check names the route, which is what a person needs to fix it, but sees only targets. A
`.cpp` of the encoder listed in a game's own sources belongs to no target. The symbol scan of the
linked binary sees that, but cannot say how it came. Both run. The scan does not run under MSVC,
where the symbols are in the .pdb, and says so.

## Navigation: a registered generator

`build_tile` had Recast behind an `#if`. It is now a pointer that `use_recast()` sets, so a program
that never calls it has no reference for the linker to follow. Without it `recast_available()` is
false and the engine's own voxel path runs, as it did in a build without Recast.

## Raw streams beside `DeviceEvent`

`DeviceEvent` is one control taking one value, forty bytes, and is what a replay records. Modifiers,
tilt or a finger's id in it would cost every event and every recording. The precedent is `TextEvent`,
a stream of its own; keys, contacts and pinches follow it. Actions never read them.

## Dialogs are polled

SDL answers a file dialog on a callback that may come from another thread, after the display server
is gone. The answer is held in shared state, and a caller asks for it each frame, as it asks for
everything else. Message dialogs block, which is what the platforms offer.

## A surface with no display is asked for

`VK_EXT_headless_surface` lets the surface path be tested with no window. The loader offers it when any
installed driver has it, and NVIDIA's has not and crashes on such a surface. So a device is created
without it unless `DeviceDescription::request_headless_surface` says otherwise, and the test picks
Mesa's software driver.

## Two dependencies nobody had evaluated

The policy check asks each entry for the change that evaluated it. Two had none.

**pix_events** (MIT, Microsoft). Labels render-graph passes for PIX.

1. Not differentiating: the event blob's format is PIX's own.
2. Mature: published by Microsoft with PIX.
3. Permissive: MIT.
4. Isolated: used in `src/backends/rhi-d3d12/` alone.
5. Bounded: headers only, in a D3D12 build only.

Kept.

**eigen** (MPL-2.0). ONNX Runtime's linear algebra; the engine names no Eigen type.

1. Not differentiating: it arrives with ONNX Runtime, whose kernels are written against it.
2. Mature: in use since 2006.
3. **Not in the permissive set.** MPL-2.0 is copyleft by file: it asks for the source of changed Eigen
   files and nothing of the program that links them. The engine changes none, and ONNX Runtime
   compiles it with `EIGEN_MPL2_ONLY`, which leaves out its LGPL parts.
4. Isolated: behind `src/ml/`'s ONNX Runtime backend.
5. Bounded: only with `CY_ML_ONNXRUNTIME`, off by default.

Kept as it was, with the exception written in the manifest where the check requires it. Whether 1.0
accepts an MPL-2.0 component in an optional feature is the project owner's to confirm.
