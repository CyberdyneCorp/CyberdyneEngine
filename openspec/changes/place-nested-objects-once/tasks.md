# Tasks

- [x] Reproduce it without a device, for each kind of object, while editing, in Play and in a package.
- [x] One composed placement in `cy::scene-serialization`, equal to the scene tree's to the bit: `unit.scene_serialization`.
- [x] Store a played node's own place, whatever a behaviour did to its parents: `test_nested_play.cpp` in `integration.gameplay_play`.
- [x] Use the composed placement in every reader that wants a place in the world: `integration.editor_scene_vfx`, `integration.editor_backend_audio`, `integration.authored_play`, `integration.editor_window_physics_overlay`, `integration.editor_window_navigation`, `integration.editor_play`.
- [x] Draw meshes, lights, cameras and pivots in one place while editing and in Play, and keep the temporal history when Play starts: `smoke.editor_authored_frame_vulkan`, on the null device.
- [x] Play an effect below another object from a package: `integration.packaged_play`.
- [x] Compose the lightmap description and the editor's own placements the same way: `lightmap_description.rs`.
- [x] Measure the cost of a tick (`evidence/measurements.txt`) and put each fault back once (`evidence/falsification.txt`).
