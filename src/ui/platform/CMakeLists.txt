# src/ui/platform/ — the interface and the window system: the desktop's clipboard for text fields,
# a file chooser that is the desktop's where there is one and the toolkit's own where there is not,
# and the scale a window's screen asks for. `core-platform-abstraction`, "Clipboard, dialogs, and
# system integration" and "DisplayServer".
#
# ITS OWN TARGET for the reason input/ is: the toolkit links no display server, and a suite drives
# it without one.
#
# LAYER. `scene` (4), over `cy::core-platform` (0). It names no window system: a DisplayServer.
cy_add_module(
    NAME cy_ui_platform
    LAYER scene
    ALIAS cy::ui-platform
    TYPE STATIC
    SOURCES
        src/file_chooser.cpp
        src/window_interface.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PUBLIC_DEPENDENCIES cy::ui-toolkit cy::core-platform
    PRIVATE_DEPENDENCIES cy::core-assets)

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
