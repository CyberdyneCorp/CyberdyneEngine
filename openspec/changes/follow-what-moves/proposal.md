## Why

Motion blur, upscaling and temporal smoothing ask where a surface was a frame ago. In a battle the answer was wrong just when
most of it was looked at:

- When a unit fell, everyone after it in the frame's list took another's place in it, and was drawn for a frame as if standing
  still. The same when one arrived, when an arrow landed, and when somebody walked into view.
- When more characters arrived than there was room for, all of them lost their last pose, and with it their motion.
- When the camera turned by more than half a degree in a frame, everything lost its own motion, and the hero that the camera
  turned about was blurred with the ground.
- Something put elsewhere, as a soldier who is taken from a reserve, left a streak across the picture.
- Smoke has no motion vectors. Under temporal smoothing a pixel of it was nine tenths what the ground behind had shown there.

## What Changes

- A frame's instance finds its last placement by who it is, and not by where it is in the list.
- A skinned scene that is made again is told the last poses, and skins them too in the one frame that needs them.
- A fast turn drops the picture's history and keeps the instances'.
- An instance that went more than four metres in a frame has no motion in it: it was put there.
- What a see-through sprite covers is added to the picture's alpha. The resolve takes that much less from its history. The
  upscaler had its own mask for this already, and a test says so now.

## Impact

- Affected capability: temporal-rendering.
- Affected code: `src/rendering/pipeline` (`instance_history`, `frame_recorder`), `src/rendering/skinning`,
  `src/rendering/particles`, `cy/fullscreen.slang` and the header generated from it, `samples/05b-editor-window/runtime`
  (`skinned_characters`).
- A world whose instances keep their places, whose camera turns slowly and that has no sprites draws the bytes it drew.
- No ABI change. Packaged worlds have to be packaged again: a package records which shader sources its materials were
  compiled beside, and `cy/fullscreen.slang` is one of them.
- One committed picture changes, `render.upscale_off`'s `off_still_taa.png`: where fire stands before the edge of a box, the edge
  is that of the frame and no longer smoothed over frames. Nothing outside the particles differs.
