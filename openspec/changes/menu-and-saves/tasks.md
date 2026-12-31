# Tasks

- [x] 1.1 A world that starts over takes its interface and its input contexts with it; `integration.game_backend_ui`, `integration.game_backend_input`, `smoke.rts_saves`
- [x] 1.2 Starting over from the pause, and the player's settings in a game's own menu; `samples/play/tests/test_play_again.cpp`
- [x] 1.3 A packaged world's player's files, their first bytes from Swift, and writing without waiting for the disk; `integration.game_backend_menu`, `integration.assets_io`
- [x] 2.1 Navigation, combat and the fog of war as bytes; a mesh given its obstacles back is the same mesh
- [x] 2.2 ABI 1.28, `play_state_save` and `play_state_restore`, and `Play.state()` and `Play.goOn(from:)`; `unit.abi`, `integration.play_navigation`
- [x] 3.1 The title, the pause, the settings and the question before a match is lost; `smoke.rts_menu`
- [x] 3.2 What each behaviour keeps, the file of a match and what is refused; `smoke.rts_saves`
- [x] 3.3 Four slots, the autosave now and then and on leaving, and Continue; `smoke.rts_saves`
- [x] 3.4 `CY_RTS_START=match`, with which the other smokes of the match begin
- [x] 3.5 The match is saved when the window is closed; `CY_TIME_CLOSING`; `integration.play_host_without_vulkan`, `smoke.rts_saves`
- [x] 3.6 A map without a menu; `smoke.rts_menu`
- [x] 3.7 What cannot be put back is refused when saving, and the log has an end; `integration.play_navigation`
- [x] 4.1 Pictures of every screen at 1280x720 and in a window of 1000x900
- [x] 4.2 Cost of a frame beside the main branch's, and of saving and loading with 200 units (`evidence/cost.txt`)
- [x] 4.3 README, its controls and pictures, the guides and the ABI's record
