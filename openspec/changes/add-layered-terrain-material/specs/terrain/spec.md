## ADDED Requirements

### Requirement: Terrain layers are evaluated with a bounded cost where virtual texturing is unavailable
Where terrain is shaded from conventional tiled textures, the surface at a pixel SHALL be composed
from at most four layers however many its region declares, and only those layers' textures SHALL be
sampled. The composition SHALL be continuous where the set of layers changes. It SHALL return a
surface for the frame to light and SHALL NOT itself read a light.

#### Scenario: A region with many layers
- **WHEN** a region declares twelve layers and another declares four
- **THEN** a pixel of either SHALL sample no more layer textures than a pixel of the other

#### Scenario: The set of layers changes
- **WHEN** a layer's weight rises past another's across a surface and replaces it in the set
- **THEN** neither layer's contribution SHALL step at the point where it does

#### Scenario: The device and the reference agree
- **WHEN** the same layer table, textures and points are evaluated by the shader and by the
  processor's reference
- **THEN** their colours, roughness, occlusion and normals SHALL agree to within 0.0001

### Requirement: Terrain layers carry relief
A terrain layer SHALL be able to carry a normal, roughness, occlusion and height beside its colour.
Where layers meet, height SHALL decide which shows, in proportion to a declared sharpness, and a
layer of no weight SHALL NOT show. Steep ground SHALL be textured from its side, and the repeat of a
layer's texture SHALL be broken up unless the layer declares a pattern that must be kept.

A layer textured from a photograph SHALL keep the mean colour the layer declares and the photograph's
variation in hue about it.

#### Scenario: Photographed grass
- **WHEN** a layer is given photographed colour, normal, roughness, occlusion and height
- **THEN** its mean colour SHALL be the layer's own, its texels SHALL differ in hue and not only in
  brightness, and its normals SHALL lean away from ground its height says is rising

#### Scenario: Gravel meets grass
- **WHEN** two layers have equal weight and one stands higher at a point
- **THEN** the higher SHALL cover the lower there

#### Scenario: A cliff
- **WHEN** a near-vertical face is shaded
- **THEN** its texture SHALL vary up the face rather than being stretched along it

#### Scenario: A field of furrows
- **WHEN** a layer declares that its pattern is kept
- **THEN** its texture SHALL repeat unshifted, and other layers' SHALL NOT

### Requirement: Cooked terrain carries its layers beside its baked colour
A cook that bakes a terrain's layers into one image SHALL also be able to emit the layers themselves
— a map of each texel's four strongest layers and their weights, and each layer's textures — from the
same evaluation of the painting, so that both describe the same ground. Where more than four layers
blend at a texel, the cook SHALL report how many texels are affected and the heaviest loss with its
layer and location.

#### Scenario: The two agree
- **WHEN** a map is cooked
- **THEN** the mean colour of the ground each layer leads on SHALL be the same from the layers as from
  the bake, to within 0.03 in linear light

#### Scenario: Five layers at a point
- **WHEN** an author paints five layers at one texel
- **THEN** the cook SHALL name the layer it dropped, its weight and where it was

### Requirement: Layered terrain is drawn at a tier, with the bake as the fallback
A renderer that shades terrain from its layers SHALL offer tiers that lower its cost, and SHALL draw
the baked colour where the device or the frame cannot hold the layers. It SHALL report the tier it
drew and, when that is not the one asked for, why. The tier SHALL NOT change the simulation.

#### Scenario: No room for the layers
- **WHEN** the frame's texture table has fewer free slots than the layers need
- **THEN** the ground SHALL be drawn from the bake, and the reason SHALL be reported

#### Scenario: The game under every tier
- **WHEN** the same session is run at each tier and with no picture
- **THEN** its gameplay report and its digest SHALL be the same

#### Scenario: Frames overlap
- **WHEN** a frame is prepared while the device still draws the one before
- **THEN** the earlier frame's place on the ground SHALL be unchanged

### Requirement: The editor's viewport draws the painted layers
The editor's 3D viewport SHALL draw a terrain from the layers its engine evaluation returned, with the
surface function the game draws layered terrain with. Layers SHALL be numbered by the document's order.
A layer whose material cannot be read SHALL be drawn in the colour the terrain panel gives it. Where
the layers cannot be drawn, the viewport SHALL draw the terrain without them and report why.

#### Scenario: Painting a layer
- **WHEN** an author paints a layer and the engine evaluates the stack
- **THEN** the next frame SHALL show that layer where the stroke went and nowhere else

#### Scenario: Undoing it
- **WHEN** the stroke is undone
- **THEN** the viewport SHALL draw the picture it drew before the stroke

#### Scenario: A stroke across tiles
- **WHEN** a stroke covers the point where four tiles meet
- **THEN** the layer SHALL show unbroken along both joins

#### Scenario: A rotated terrain
- **WHEN** the terrain's root is rotated or scaled
- **THEN** the terrain SHALL be drawn without its layers, and the reason SHALL be reported
