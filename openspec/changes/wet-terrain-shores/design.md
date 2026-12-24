# Design

## Why not the wetness field

`cy/terrain_shade.slang` already darkens ground by the `wetness` and `water-distance` environment fields,
which `cy::weather` and `cy::water` produce. Neither the RTS nor the editor's viewport runs the environment
substrate, and a field's cell is metres wide where this band is tens of centimetres. So the band comes from
the ground's height above the water, which every caller knows. It uses that shader's three darkening
coefficients, so ground wet by rain and ground wet by a lake look the same.

## The edge

`above * strays`, where `strays` is one plus noise and the layer's own height. At the water the product is
zero whatever the noise, so ground at the water is always fully wet; going up, the edge wanders and stones
dry before what lies between them. Nothing past three reaches is evaluated, so ground away from water costs
one comparison.

## Water that hides the ground

The RTS lake is an opaque mesh. Making it translucent would add a blended pass over the ground and a sort.
Instead it is drawn 0.22 m lower than it lies, and the ground between the two heights turns into the
lake's colour, roughness and flatness by depth. Seen from above that is a shallow. Nothing is drawn twice.
The game's water level, which decides where units walk, is not touched.

An authored ocean refracts the ground and tints it by depth itself, so its shallows are zero.

## The height travels with the frame

The rest of a shore's numbers are in the layer table, which changes with the device idle. An ocean's level
can be dragged, so it is in the per-frame place beside the eye.
