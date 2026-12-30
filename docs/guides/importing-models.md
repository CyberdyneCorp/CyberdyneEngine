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
| `doubleSided` | drawn from both sides, the normal towards the viewer |
| `wrapS`, `wrapT` | repeat, clamp and mirror |
| `KHR_texture_transform` | in the coordinates, when a material's maps share one |

Images are PNG or baseline JPEG, in files beside the model, in `data:` URIs or in the buffer of a `.glb`.
Each material keeps its own. An image used twice is cooked once, and two images of the same bytes are one
texture on the device and in the package.

An emissive factor of 1 is one candela per square metre, as glTF says, which nobody sees in daylight: a white
wall in the sun is about 15000. Give the material an emissive strength.

## What the import report says is not

A UV set above the first, a transform that differs between a material's maps, occlusion wrapped otherwise than
metallic-roughness, KTX2, WebP and progressive JPEG images, and every other material extension.
`alphaMode: BLEND` is drawn opaque. A part of a mesh that names no material is drawn in the file's first one.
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
* Cut-outs, two sides, clamp and mirror are drawn with Vulkan. With Metal such a model is solid, one-sided and
  repeats. A single-sided sheet casts no shadow on the side the light is on, as every mesh here.

`smoke.gltf_textures` draws the wall that `tools/content/make_textured_model.py` writes in the viewport and in the
packaged game, and compares every swatch with one made without a texture. `smoke.gltf_editor` has the editor's
command import and place it, and compares the game with the viewport and with Play.
