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

## What changes

- `FrameHistory` (`samples/05b-editor-window/runtime/frame_history.h`) decides once a frame, after
  everything is signed, whether the frame drops its history. Signing after that is a fault.
- The preview's row is added before the objects are compared.
- `AuthoredFrame::look_through` names the camera. The history is dropped when the name changes, or the
  camera turns by more than 45 degrees or goes more than 4 metres in one frame.
- A behaviour's camera is named by its rig and not by its count of cuts. A behaviour that follows a
  character sets its target every frame without a blend, and each of those counts as a cut.
- `AuthoredFrame::history_dropped` says what the last frame did, for the tests.

## Impact

- `editor-viewport-and-gizmos`: a still view holds still.
- The editor's viewport and the packaged authored world. No renderer, shader, format or ABI change.
