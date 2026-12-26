# Tasks

- [x] Decide a frame's history in one place, after everything it shades with is signed (`frame_history.h`).
- [x] Add the animation preview's row before the objects are compared with the last frame's.
- [x] Drop the history when the camera is another one, or jumps; name a behaviour's camera by its rig.
- [x] Cover the decision without a device: `test_frame_history.cpp` in `unit.editor_window_runtime`, and "authored frame drops its history when the picture changes and only then" in `smoke.editor_authored_frame_vulkan` on the null device.
- [x] Cover the picture on a device: a still view, a still animation preview, and a block that moved, in `smoke.editor_authored_frame_vulkan`; the terrain and global illumination cases check that an edit drops the history once.
- [x] Draw water without history, and cover it over a pier and running: `smoke.editor_ocean`.
- [x] Match the rows of painted plants by identity, and cover plants coming within reach: `smoke.editor_foliage`.
- [x] Drop the history while the camera turns fast, measured with real mouse turns in the Game view.
- [x] Measure the editor before and after (`evidence/measurements.txt`) and put each fault back once (`evidence/falsification.txt`).
- [x] Describe it in `samples/05b-editor-window/README.md`.
