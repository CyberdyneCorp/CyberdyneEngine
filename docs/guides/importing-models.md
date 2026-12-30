# Importing a glTF model

Drop a `.gltf` or a `.glb` into the editor window, or run the command. The model is in the world with its
textures, in the viewport, in Play and in the packaged game. No material graph is needed.

```
asset.import path=models/jar.gltf place=true at="50 0 82"
```

![A copper jar on a stone pillar in the wood of samples/17-authored-world, both with a colour, a normal and an occlusion-roughness-metallic image](../design/images/gltf-textures.png)

The jar is `tools/content/make_jar_model.py`'s, whose images are the engine's own, from
[content/beauty](../../content/beauty/textures/PROVENANCE.md).

A file from outside the project is copied into it first, with the buffers and images it names below its own
folder. Without the editor, `cy_import_cli --project . --out .cy/cooked models/jar.gltf` cooks the same.

## What is carried

| glTF | Here |
|---|---|
| `baseColorTexture`, `baseColorFactor` | sRGB colour, times the factor |
| `metallicRoughnessTexture` and its factors | linear, green and blue as glTF has them |
| `occlusionTexture`, `strength` | linear, in the red of the same cooked texture, with the strength in its texels |
| `normalTexture`, `scale` | linear, tangent space, +Y up, with the scale in its texels |
| `emissiveTexture`, `emissiveFactor`, `KHR_materials_emissive_strength` | sRGB colour, times the factor and the strength, in cd/m² |
| `alphaMode: MASK`, `alphaCutoff` | cut out of the picture and of the shadow |
| `alphaMode: BLEND`, the alpha of `baseColorFactor` and its texture | see-through: covers what is behind it by its alpha |
| `KHR_materials_transmission`, its texture | glass: what is behind it in its colour, with the sun, the lamps and the sky on it |
| `doubleSided` | drawn from both sides, the normal towards the viewer |
| `wrapS`, `wrapT` | repeat, clamp and mirror |
| `KHR_texture_transform` | in the coordinates, when a material's maps share one |

Images are PNG or baseline JPEG, in files beside the model, in `data:` URIs or in the buffer of a `.glb`.
Each material keeps its own. An image used twice is cooked once, and two images of the same bytes are one
texture on the device and in the package.

An emissive factor of 1 is one candela per square metre, as glTF says, which nobody sees in daylight: a white
wall in the sun is about 15000. Give the material an emissive strength.

## Windows, bottles and leaves

![A glasshouse in the sun with plants inside, behind panes of green, amber, blue, red, frosted and milky glass: as it was, left, and see-through, right](../design/images/see-through-models.png)

- **For a window or a bottle use transmission**, Blender's "Transmission" at 1 with a low roughness. `BLEND` is how much
  surface there is: a pane with an alpha of 0.2 has a fifth of its reflections too. It is for nets, leaves and labels.
- **Glass is thin.** It tints and reflects, and bends nothing: `KHR_materials_ior` and `KHR_materials_volume` are named in
  the report and left out. Rough glass is milky; what is behind it is not blurred. It reflects the sky and the lights, not
  the room.
- **Shadows.** Glass throws none, and the sun shines through it untinted. A blended material throws the shadow of what is at
  least half opaque.
- **Order.** The farthest object first. In one object the back faces go first, if it has two sides. Make what stands inside
  a bottle an object of its own, and split a large pane that others cross.
- **FBX and OBJ** carry an opacity between 0 and 1 (`d` in an `.mtl`) as an alpha. An FBX says it only in the materials of a
  renderer, as 3ds Max's Physical Material; Blender's and Maya's plain ones do not, so use glTF for those.
- **A pane over the whole picture costs about 0.5 ms** at 1920 x 1080 on an RTX 5060, and each one behind it as much again.
  A glasshouse seen from outside is 0.3 ms, a world with no such material nothing.

**A model imported before this stays solid until it is imported again**, and then only its see-through materials change.
A graph made in the editor cannot be see-through.

## What the import report says is not

A UV set above the first, a transform that differs between a material's maps, occlusion wrapped otherwise than
metallic-roughness, KTX2, WebP and progressive JPEG images, and every other material extension.
A part of a mesh that names no material is drawn in the file's first one.
Vertex colours and a sampler's nearest filter are noted and left out.

An image that is missing, damaged, larger than 16384 texels a side, or outside the project is named in the report
and never read outside it. A base colour that could not be read is a magenta checker, so that it is seen; any
other map is left out. A link that leads out of the project is refused in the same way, for FBX and OBJ too: put
the file in the project, or the whole model behind the link.

## Changing a model

Import it again. The cook cache knows which images a model was made of, and cooks what changed under the
identities it had. An open viewport shows it within a second; a skinned mesh's new geometry waits until the
world is opened again. What cannot be drawn any more is magenta and named, and a mesh that cannot be read stays
as it was.

## Limits

* A scene holds about 120 different material textures. Objects beyond are magenta and named.
* Bounced light, baked lightmaps and the ocean's reflection see a material's factors and not its textures.
* Normals are compressed as BC7, a little coarser than BC5 on a rough map.
* Cut-outs, see-through materials, two sides, clamp and mirror are drawn with Vulkan. With Metal such a model is
  solid, one-sided and repeats. A single-sided sheet casts no shadow on the side the light is on, as every mesh here.

`smoke.gltf_textures` draws the wall that `tools/content/make_textured_model.py` writes in the viewport and in the
packaged game, and compares every swatch with one made without a texture. `smoke.gltf_editor` has the editor's
command import and place it, and compares the game with the viewport and with Play.
