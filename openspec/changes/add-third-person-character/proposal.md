# Give the third-person demo a real character and a real sky

## Why

The third-person demo's hero was boxes skinned one joint a vertex, moved by clips written in code, under
a dome of flat bands and on a ground of one baked albedo. Nothing in the repository had taken a
character and motions made by someone else through the importer, the humanoid profile and the
retargeter to a game, and doing so found four places where the engine could not.

## What changes

- **The hero** is a textured, smoothly skinned soldier (3392 triangles, 63 joints) playing a motion
  library's idle, walk, jog, jump and landing. Both are CC0 (`content/third-person/hero/`). A build-time
  cook (`cy_hero_cook`) imports them, retargets the motions and packs the engine's cooked animation
  records; the game loads those by id. The Swift game's contract is unchanged.
- **The forward path shades with a material's normal, occlusion-roughness-metalness and emission
  maps**, which it had parameters for and never sampled.
- **Retargeting carries the root's translation through model space**, so a source whose root joint
  turns a Z-up rig upright no longer sends the hips sideways.
- **A synchronised blend space two states share is advanced once a tick**, not once a state.
- **An animation cook takes one clip by name** from a file of many, and the importer knows Rigify's
  joint names.
- **The level** is drawn with the photographed layers of `cy::rendering-layered-surface`, and its walls
  and paving with photographed masonry. `.cymap` textures may carry normals and data.
- **The sky** is the engine's volumetric clouds over a clear day (`samples/14-third-person/host/clouds.h`).
- **The sky's integrals hold while the eye climbs a few metres.** They were rebuilt on one thread, 9 ms,
  each time a camera rose half a metre, in every game that draws the engine's sky.
- **The GI holds a turned box turned.** The hero no longer goes black at the ramp's foot.
- **Grass beside the eye is held under it**, so a camera brought down on the hill sees the hero and
  not three blades.
- **`--frame-log` covers the scripted run**, with the device's time and the thread's running and queued
  time beside each frame's.

## Impact

- Specs: `atmosphere-sky-and-clouds`, `animation-and-skinning`, `foliage`, `asset-import-pipeline`, `rendering-materials-and-shading`.
- Code: `src/foliage/`, `src/rendering/sky/`, `src/rendering/assembly/`, `src/animation/`, `tools/import/`, `src/rendering/shaders/cy/frame.slang` and its embedded
  headers, `samples/13-rts-api/map/`, `samples/14-third-person/`.
- The map format's version goes from 1 to 2: a package cooked before is cooked again by the build.
- `third_person_0880.png` and the demo's digest change, because the hero, its motions and the scene do.
- The repository gains 11.7 MB of images and models.
