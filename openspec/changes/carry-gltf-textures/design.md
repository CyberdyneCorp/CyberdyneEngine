# Design

## One record, written as before where nothing is new

`StandardMaterial` gains three ids (normal, packed occlusion-roughness-metallic, emissive) and four wrap modes.
`write_cooked_material` writes version 2 unless one of them is set, and version 3 then. A colour-only glTF and
every FBX keep their bytes; a game built before this change refuses version 3 by name.

## Baked at import, not in a shader

- **Occlusion strength** and the two images behind occlusion and metallic-roughness become one packed image. The
  frame's shader reads exactly that, and a channel glTF leaves undefined (red, without occlusion) is written as 1.
- **Normal scale** is applied to the texels, so a scale costs a texture of its own and no parameter.
- **A texture transform** goes into the coordinates of the primitives, when the maps agree on it. They do in what
  exporters write.

The images are cooked by the texture importer's own code, so mips, block compression and the payload are one
implementation.

## Normals in BC7

The frame samples `xyz` and the runtime's decoder reads BC7 and RGBA8. BC5 would need the shader to rebuild `z`,
and with it every shader header generated from `frame.slang`, in the middle of three open changes. A linear BC7
keeps the shader as it is. The measured difference is in `evidence/measurements.txt`.

## Pipelines for what the frame's cannot draw

Mask, two sides and a wrap other than repeat need another fragment or cull mode. `src/rendering/model_surface`
holds them, in the manner of `foliage_surface`: depth, shadow and opaque, one side or two, rigid or skinned. One
storage buffer has a row per material slot (cutoff, wrap bits), so a draw adds a pipeline and no descriptor.

The frame has one sampler, which repeats. Clamp and mirror fold the coordinate and hold it half a texel of the
level being read away from the edge, with the derivatives of the coordinate before it was folded.

SPIR-V only, as `foliage_surface` is. The authored frame draws this family of pipelines on Vulkan alone.

A sheet with two sides is both what casts and what is lit. The frame's shadow pass culls the lit faces and has
hardly a bias, so those pipelines write a sheet three texels of its slope further from the light.

## One texture for the same bytes

Each model cooks its own textures, so thirteen models that hold the same four images make forty-six. The frame
keeps one texture for each distinct content, and the package gets one file, named by the first, and the materials
that name it. The identities in the project stay each model's own. A package reads each material and texture once,
however many objects show it.

## Taking up an import

The viewport asks twice a second whether a cooked file it read has another time or size, then waits for the device
and reads those again. A material keeps its slot. A game never asks.

One pass takes up everything that changed, whatever fails in it. The replaced textures are gone before the first
material is written, so a pass that stopped early would leave a material with another's image. A material that
cannot be written is the error material, named every frame, and the next import tries it again. A mesh that
cannot be read stays as it was.

## Paths

The importer decodes the percent escapes of a URI, then resolves it as a virtual path from the model's folder.
What `VirtualPath` refuses is refused before any file is opened. The file resolver also refuses a file whose real
place is outside both the project and the model's own folder, which a link can lead to. That resolver is every
importer's, so an FBX's or OBJ's texture, library or buffer behind such a link is refused too, and said to be
outside rather than missing.

A missing image is recorded as a dependency that is not there. The cache then misses until it is, which costs
an import of a broken model each time and nothing for a whole one.

## A primitive without a material

glTF draws it white. The importer has always given it the file's first material, and cooked meshes depend on that.
It is now reported, because the first material may have an image that was not meant for it.

## Rejected

- **Referencing textures imported on their own.** The usage of an image is the material's to say: the same file
  can be a colour here and data there, and a data URI has no asset. FBX already makes sub-assets.
- **One sampler per wrap in the global table.** It changes the frame's descriptor layout for every backend.
- **Blending.** The authored frame has no sorted transparent pass for models. A blended material is drawn opaque
  and reported.
