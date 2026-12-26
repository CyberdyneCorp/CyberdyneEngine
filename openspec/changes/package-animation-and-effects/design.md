# Design

## What is shared, and where it lives

| Part | Before | Now |
|---|---|---|
| Reading `rig.cyrig` | `cy::editor-backend` | `cy::animation-assets`, `rig_manifest.h`, which a game may link |
| Loading and playing baked rigs | the viewport's `PlayAnimation` | `cy::game-backend-animation`, `AuthoredAnimation`; `PlayAnimation` binds it to a Play session |
| Drawing posed characters | the panel's preview only | `AuthoredFrame::set_animated_nodes`, any number of them, through `SkinnedCharacters` |
| Simulating effects | `SceneVfxRuntime`, which compiled | the same, given a function that says where a compiled system comes from |

`compile_effect_system` compiles a `.cyvfxdoc` and is linked by the viewport and the cook.
`stored_effect_system` reads what the cook stored and is linked by the game. A function pointer rather than two
definitions of one symbol, because `SceneVfxRuntime` is in a static library that both kinds of program link.

## The order of a tick

Behaviours, animation, physics and everything else the session runs, then the effects, where the tick left their
nodes. The behaviours' frame comes after, with the animation events of every tick since the last. A frame of a
game may run several ticks, or none, and the backend kept only the last tick's events: they now collect until a
frame takes them.

## Determinism

An animator's state and pose are a function of the ticks and of what behaviours set, so they are in the state
that Play mode and the package are compared by: the state it is in and goes to, the weight, the time, and a
digest of the pose's matrices. An effect changes nothing in the world and is stepped by the same fixed steps; it
is not in the digest.

## What is stored for an effect

`.cy/cooked/effects/<asset>.cyeffect`: a magic, a version, a hash of the body, then the compiled system as the
simulation reads it. Not the expression graph or the shader sources, which only compiling needs. Every count and
index is checked against the file before it is used.

## What the cook checks

It plays every baked rig as the game will, so a rig whose records do not fit together is found when packaging. It
carries all of the project's rigs when the world has behaviours: a behaviour names its rig in Swift, which the
cook does not read. It loads the effects as the viewport does, which also checks each object's overrides.

## The frame's history

The frame decides once, in `FrameHistory::settle`, whether it keeps the history of the frames before it. A pose is
like a place: it moves the picture, and the skinned draws' motion vectors follow it, so it is not signed. Whether
an object is posed at all is signed: one that starts or stops takes another shape at once, and the skinning pass
has no last output to make a motion vector of. A character's row is its node's, so it has the node's identity in `FrameUpload::instance_ids`.

## Rigs for a level authored by a script

`animation.bake` runs in the editor's engine, and the editor that runs `author.cyscript` has none.
`cy_world_rig_bake` bakes a graph from the command line with the panel's own `AnimationRigBaker`.

## Limits

- The skinned pipelines draw an imported material or a graph of one colour. A graph with its own shader is
  reported in the viewport on an animated character. Packaging refuses it on any object with a rig's mesh, because
  the cook does not know which of them Swift will animate.
- A rig is what was baked. Nothing notices that its graph was edited since; bake again.
- Only sprites are drawn, as in the viewport, and characters are skinned on Vulkan only.
