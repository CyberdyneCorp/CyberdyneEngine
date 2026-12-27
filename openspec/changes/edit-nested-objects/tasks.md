# Tasks

- [x] Reproduce each fault with a failing test before fixing it, or put it back after (`evidence/falsification.txt`).
- [x] Compute a drag in the world and write it under each parent, a selected parent's children once: `objects_below_others.rs` in `cy-editor-viewport`.
- [x] Draw the handles on the selection's pivot and along the axes a drag uses: `unit.render_server`, `smoke.editor_authored_frame_vulkan`.
- [x] Move an object below a turned one along the arrow the engine drew, in the editor's window, in both spaces: act 4 of `smoke.editor_window_mcp`.
- [x] `cy::relative_to`, used by `Node::set_world_transform`, the physics bridge and Play: `unit.math`, `integration.scene_scale`, `integration.physics_bridge`.
- [x] `SceneTree.pose(of:)`, its guide section, and the sample game's use of it: `integration.swift_package`, `integration.authored_play`.
- [x] Keep the turns a behaviour gives a character or an agent below another object: `integration.authored_play`, `integration.play_navigation`.
- [x] Play a level through with its actors below a turned object: `smoke.playable_world`.
- [x] Keep what is below an object that Play builds again: `test_nested_play.cpp` in `integration.gameplay_play`.
