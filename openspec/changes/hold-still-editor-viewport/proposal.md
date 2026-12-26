# Hold a still editor viewport still

## Why

The editor's viewport shook by a fraction of a pixel on every frame, in the edit view and in the Game
view, and so did the packaged authored world. It showed most in a full scene, where every edge and
every blade of grass flickered.

Temporal anti-aliasing moves the camera by part of a pixel each frame and averages the frames. That
average is dropped when the picture really changes. `AuthoredFrame` dropped it on every frame, so the
camera's movement was all that was left to see:

- **The shading signature was compared before it was complete.** `render()` compared it with the last
  frame's, then `bind_scene_textures()` signed the state of the global illumination and compared it
  again. The last frame's held both, so the first comparison never matched.
- **The animation preview was compared with a list that did not have it yet.** The objects drawn were
  compared before the preview's row was added, and the last frame's list had it, so the history was
  dropped for as long as a preview was shown.

A changed scene was never seen to keep an old picture, because nothing ever did. With the history
working, a change of camera has to drop it: from the edit view to the game's, or a camera that jumps.

It had hidden three more things that show once the history is kept:

- **Water had no motion of its own.** It took that of the seabed, or over open water the value the motion
  is cleared to, so its history came from 31 pixels away of 1280 x 720 even in a still view.
- **Painted plants were matched with the last frame by their row.** A plant that came within reach moved
  every later one's row, and each took the motion of another plant.
- **A quick turn left ghosts.** What comes out from behind a near object has that object's colour for a
  history, which uneven ground lets through the resolve.

## What changes

- `FrameHistory` (`samples/05b-editor-window/runtime/frame_history.h`) decides once a frame, after
  everything is signed, whether the frame drops its history. Signing after that is a fault.
- The preview's row is added before the objects are compared.
- `AuthoredFrame::look_through` names the camera. The history is dropped when the name changes, or the
  camera turns by more than half a degree or goes more than 4 metres in one frame. A quicker turn moves
  the picture by 7 of 720 rows or more, which hides the jitter.
- Water is marked as having no history, by a motion from outside the picture. Following the camera is not
  enough: averaged over frames, running foam and ripples blur.
- `AuthoredFrame` gives the frame each row's identity, so that a row another plant has taken is a new one.
- A behaviour's camera is named by its rig and not by its count of cuts. A behaviour that follows a
  character sets its target every frame without a blend, and each of those counts as a cut.
- `AuthoredFrame::history_dropped` says what the last frame did, for the tests.

## Impact

- `editor-viewport-and-gizmos`: a still view holds still.
- The editor's viewport and the packaged authored world. One pass and one fragment shader more where there
  is an ocean, in the sample's own water. No change under `src/`, and none of format or ABI.
