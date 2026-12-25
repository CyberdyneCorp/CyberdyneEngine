# Design

## The frame's shading, the graph's surface

The generated fragment evaluates the graph's closures, projects them on the frame's surface with
`cyResolveSurface`, and calls `cyShadeForward`: the lights, shadows, GI, fog and exposure of every other
surface. The suite holds it to that by drawing each graph beside an imported material that says the same
and comparing the pictures.

- A graph with no specular closure has no roughness of its own. It takes the standard material's default,
  0.5; the projection's own floor would make plain diffuse a mirror.
- The instance's tint multiplies the albedo, as it does the standard material's.

## Which stages are compiled

A graph that moves no vertex and reads no object position keeps the frame's vertex stages: one stage is
compiled instead of four, and its depth and shadow are the standard ones by construction. Any other graph
compiles its forward, depth and shadow vertices from one vertex program.

## The material block

Parameters first, then one index per image into the frame's texture table. The offsets are the uniform
layout's, which differs by target: under SPIR-V an array element takes sixteen bytes and a three-component
value may be followed by a scalar in its last four; under Metal a `float3` takes sixteen and an index four.

SPIR-V stages are compiled without the Metal macros. Slang counts a macro defined as 0 as defined, so
passing them as 0 selected the Metal texture table.

## Compiling beside the frame

`SurfacePrograms` holds one program per distinct source text. In the editor on Linux a worker thread runs
the compiler and the frame creates the pipelines, on its own thread, when the text is ready. The world a
session opens with is compiled before the first frame, so nothing is seen half made. On macOS a compile
stays on the frame: a thread's default stack there is too small for Slang.

## What is refused, and why

**Cut-out** needs a fragment stage in the depth and shadow passes, the interpolants to feed it, and a
second set of Metal bindings that cannot be checked here. It is refused rather than drawn solid.
**See-through** needs a sorted pass the scene does not have.

A refused or broken material is recorded with its object and drawn from a reserved row of the material
table. The reason reaches the runtime's log. The editor's protocol does not carry it yet.

## Limits

- The material table has 128 rows, and an object with a graph takes one. Past them, an object is reported
  as undrawable; before, the world was refused.
- Reflections of a compiled surface in the ocean use its plain colour, or grey.
- Metal shares the code and was not run. The suite checks that Slang's Metal text still takes the
  viewport's binding edits, and nothing more.
