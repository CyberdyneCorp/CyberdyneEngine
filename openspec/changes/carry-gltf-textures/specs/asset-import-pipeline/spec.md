## ADDED Requirements

### Requirement: Textures of a glTF model
The glTF importer SHALL cook every image a material's base colour, normal, metallic-roughness, occlusion or
emissive slot names, as a texture sub-asset of the model, and SHALL link the cooked material to it. An image
SHALL be read from a file beside the source, from a data URI or from a buffer view, as PNG or baseline JPEG.

Base colour and emissive SHALL be cooked as sRGB and the others as linear data. Occlusion and
metallic-roughness SHALL be packed in one texture: occlusion in red, roughness in green, metallic in blue. A
normal map SHALL keep glTF's orientation, which is the engine's. Factors, normal scale, occlusion strength,
`KHR_materials_emissive_strength`, wrap modes, the alpha cutoff and the two-sided flag SHALL be carried, and a texture transform that the maps of
a material share SHALL be applied to the coordinates of the primitives it is on.

An image used in the same way by several materials SHALL be cooked once.

#### Scenario: Several materials in one model
- **WHEN** a model has materials that name different images
- **THEN** each cooked material SHALL name its own textures, and no other's

#### Scenario: The three places an image is kept
- **WHEN** the same model holds its images beside it, in data URIs, or in the buffer of a `.glb`
- **THEN** the cooked textures SHALL be the same bytes

#### Scenario: A model without textures
- **WHEN** a glTF whose materials name no texture is imported
- **THEN** its cooked meshes and materials SHALL be the bytes they were before textures were carried

#### Scenario: What is not carried
- **WHEN** a material names a UV set above the first, a transform that differs from its other maps', the blend
  alpha mode, an image format that is neither PNG nor JPEG, or another material extension
- **THEN** the import report SHALL name it, and the rest of the material SHALL be imported

#### Scenario: A primitive without a material
- **WHEN** a primitive names no material in a file that has some
- **THEN** the import report SHALL name its mesh, which is drawn in the first of them

### Requirement: Images a glTF model may not have
An image reference SHALL be resolved inside the project only. One that is absolute, has a scheme, or leaves the
project through `..` or a link SHALL be refused by name and never opened. An image that is missing, damaged,
truncated, or larger than 16384 texels a side SHALL be reported by name, and the model SHALL still be imported.
This holds for every importer that names other files.
A base colour that could not be read SHALL be drawn as a magenta checker; any other map SHALL be left out.

#### Scenario: A path that leaves the project
- **WHEN** a glTF names an image `../../secret.png` above the project
- **THEN** the report SHALL name the path, and the file SHALL NOT be read

#### Scenario: A texture is added later
- **WHEN** a model was imported while its image was missing, and the image is then put there
- **THEN** the next import SHALL cook it, without being forced

#### Scenario: A texture changed
- **WHEN** an image beside a glTF changes and the model is imported again
- **THEN** the cook cache SHALL miss, naming the image, and the texture SHALL keep its identity

### Requirement: Staging a glTF from outside the project
Importing a `.gltf` or `.glb` from outside the project SHALL copy the buffers and images it names by relative
paths, keeping those paths. A path that leaves the source's folder SHALL NOT be copied.

#### Scenario: A model with its images in a folder
- **WHEN** `crate.gltf` names `textures/wood.png` and is imported from outside
- **THEN** the project SHALL hold `textures/wood.png` beside the copied model, and the model SHALL be textured
