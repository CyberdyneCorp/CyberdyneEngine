# Design

## What is stored

`<project>/.cy/cooked/surfaces/<hash of the graph's text>.cysurface`: a magic, a version, a hash of the body,
then the graph's hash, the parameter and image layout, and a `cy::shader::ShaderLibrary` with the SPIR-V.
The library is the engine's own format for shipped shaders, so nothing new describes a stage. A graph that
moves no vertex stores its fragment stage; the frame supplies the others, as it does in the viewport.

The graph's file is carried too. The game reads its text to find the shaders, and to take the plain colour
of a graph that needs none or that a terrain layer uses. An edited graph therefore has no shaders, and is
refused rather than drawn with old ones.

`scene_program.cpp` and `scene_materials_shipped.cpp` both define `compile_scene_program`. The viewport links
the first, which compiles; the game links the second, which loads. `AuthoredFrame` does not know which.

## Compiled before anything is written

The cook compiles every graph before it evaluates the ground, so a world that cannot be packaged costs
nothing and leaves nothing behind.

## A cook without a compiler

`CY_SHADER_SLANG` is off in the release profile. Its cook exits with 3 when a graph has to be compiled. The
packager then asks the cooks of the other build trees, newest first, `cy_world_cook --compiler`, and takes
one that has Slang and was built from the release's shader sources. A world with no graph, or with graphs of
one colour, never needs one.

## Opening a level with graphs

The editor compiles a world's graphs before its first frame, so the example level now takes some seconds to
appear. Until its terrain is drawn Play is refused, and the window tests ask again when the engine says so.

A tree without a compiler cannot package the example level by itself, and CI's release and profile trees
have no other beside them. They are also the only ones that play a packaged level optimised, so
`smoke.playable_world` runs there too: it checks that the level is refused, and plays a copy whose graphs
are all of one colour. The copy is the test's; the cook never leaves a material out.

## A cook that is out of date

The compile reads the engine's `.slang` modules from the tree when it runs, and the Slang around them is
written by C++ inside the cook. A borrowed cook can be older than either. `tools/shaders/source_digest.py`
therefore digests both, with the pinned Slang version, when a build runs. The digest is built into the cook
and into the game, and written into each stored file:

- a borrowed cook must have the digest of the game's own build, or packaging says what to rebuild;
- the tree must still have the digest the build had, or its modules were edited since;
- a game refuses stored shaders with another digest.

The tree had hashes of single modules (`SourceUnit::hash`) and of one compile (`material/compiler.h`'s cook
key), and none of the whole set, which a build with no compiler has to know as well. Whole files are
digested, so a comment asks for a rebuild. That is cheap, and the other mistake is a wrong picture.

## Limits

- The digest covers sources, not binaries. It leaves out the core libraries under the graph and material
  compilers, the C++ compiler and its flags, and a Slang built from anything but the pinned commit.
- It does not cover how the game's C++ binds a frame. That changes with `frame.slang`, or the game's own
  shaders would be wrong as well.
- Cut-out and see-through graphs are refused, as in the viewport.
