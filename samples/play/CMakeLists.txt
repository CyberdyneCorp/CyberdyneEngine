# samples/play/ — the desktop play host: a window, the platform's input through the game's action
# maps, a real-time loop with fixed-step simulation and interpolated presentation, a pause, the
# interface a game builds through the ABI, and the swapchain the game's picture is presented to.
# samples/15-first-person and samples/14-third-person are played under it with `--play`, and a
# future game implements `cy::play::PlayGame` and gets all of it. See README.md.
#
# A static library at the top of the layer stack, beside the samples that use it: it names the SDL3
# platform, the renderer's graph and the ABI's interface adapter together, which no engine layer
# below `tools` may.
#
# NOT DECLARED without CyberUI: the pause menu and the HUD are the interface, and a played game with
# no way to quit from its menu is not one. The presenter is the Vulkan renderer's; without it the
# presenter is presenter_unavailable.cpp's, which refuses to start, and the host still runs a game
# in a window with no picture (`--no-draw`), which is how the play loop is tested on a machine with
# no device.
# The player's side every played game shares, the RTS's `--play` too, with no window and no
# interface in it: the settings file (player_settings.h) and the output device with its buses
# (play_audio.h). Declared before the interface's check below, because a build without CyberUI still
# plays the RTS headless and still keeps a player's settings.
cy_add_module(
    NAME cy_sample_play_settings
    LAYER tools
    ALIAS cy::sample-play-settings
    TYPE STATIC
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/player_settings.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/play_audio.cpp"
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES
        cy::core-base
        cy::core-memory
        cy::game-backend
        cy::servers-audio
        cy::servers-input
        cy::ship)
# The platform's device through miniaudio (CY_AUDIO); without it the null backend is all there is.
if(TARGET cy::backends-audio-miniaudio)
    target_link_libraries(cy_sample_play_settings PRIVATE cy::backends-audio-miniaudio)
    target_compile_definitions(cy_sample_play_settings PRIVATE CY_PLAY_DEVICE_AUDIO=1)
endif()

if(CY_BUILD_TESTS)
    get_directory_property(play_settings_unit_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_unit)
    get_directory_property(play_settings_unit_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_unit)
    set(CY_TEST_BUDGET_unit "${play_settings_unit_budget}")
    set(CY_TEST_TIMEOUT_unit "${play_settings_unit_timeout}")
    # The output device's fallback and recovery over a device that can be unplugged; the buses.
    cy_add_test(
        NAME play_audio
        KIND unit
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_audio.cpp"
        DEPENDENCIES cy::sample-play-settings)

    get_directory_property(play_settings_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(play_settings_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${play_settings_budget}")
    set(CY_TEST_TIMEOUT_integration "${play_settings_timeout}")
    # The settings file on the disk: its round trip, its corrupt, older and newer files, a save cut
    # short, an unreadable file set aside, and a rebinding carried into a fresh input server.
    cy_add_test(
        NAME play_settings
        KIND integration
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_player_settings.cpp"
        DEPENDENCIES cy::sample-play-settings)

    # A device's own thread pulling a game's mix: miniaudio's null device, on every host.
    if(TARGET cy::backends-audio-miniaudio)
        cy_add_test(
            NAME play_audio_device
            KIND integration
            SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_audio_device.cpp"
            DEPENDENCIES cy::sample-play-settings)
    endif()
endif()

if(NOT TARGET cy::game-backend-ui OR NOT TARGET cy::ui-toolkit)
    message(STATUS "samples/play: CY_UI is off, and a played game's menu is the interface; the "
                   "play host is not declared.")
    return()
endif()

# Everything but the presenter, which is one of two files below. Named once, because
# integration.play_host_without_vulkan builds the same host against the other one.
set(play_host_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/bindings_file.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/frame_log.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/input_script.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/loss_message.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/pause.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/play_arguments.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/play_clock.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/play_host.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/play_ui.cpp")
set(play_host_dependencies
    cy::core-base
    cy::core-diagnostics
    cy::core-memory
    cy::game-backend-ui
    cy::platform-desktop-sdl3
    cy::platform-host
    cy::rhi
    cy::sample-play-settings
    cy::servers-input
    cy::servers-text
    cy::ui
    cy::ui-input
    cy::ui-platform
    cy::ui-render
    cy::ui-text
    cy::ui-toolkit)

cy_add_module(
    NAME cy_sample_play
    LAYER tools
    ALIAS cy::sample-play
    TYPE STATIC
    SOURCES ${play_host_sources}
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    PUBLIC_DEPENDENCIES ${play_host_dependencies})

# The picture: a device, the window's swapchain, the present pass (shaders/present.slang, its SPIR-V
# and MSL checked in as present_spirv.h and present_msl.h) and the interface over it. The host owns
# a Presenter in every build, so without the renderer the class is still defined: by the one that
# refuses to start.
if(CY_RENDERER_VULKAN)
    target_sources(cy_sample_play PRIVATE pipeline_store.cpp presenter.cpp)
    target_link_libraries(cy_sample_play PUBLIC cy::rendering-graph cy::rhi-null cy::rhi-vulkan)
else()
    target_sources(cy_sample_play PRIVATE presenter_unavailable.cpp)
endif()
# The interface font, a distance field, where the build has the complete text backend.
if(CY_TEXT AND TARGET cy::text-complete)
    target_link_libraries(cy_sample_play PRIVATE cy::text-complete)
endif()

if(CY_BUILD_TESTS)
    get_directory_property(play_unit_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_unit)
    get_directory_property(play_unit_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_unit)
    set(CY_TEST_BUDGET_unit "${play_unit_budget}")
    set(CY_TEST_TIMEOUT_unit "${play_unit_timeout}")
    # The play host's arithmetic and parsing: the clock, the pause, the rebinding file, the input
    # script and the frame log. No window, no device.
    cy_add_test(
        NAME play_host
        KIND unit
        SOURCES
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_clock.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_frame_log.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_input.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_loss_message.cpp"
        DEPENDENCIES cy::sample-play)

    # The host as a build WITHOUT the Vulkan renderer links it, in every build: the same sources
    # against presenter_unavailable.cpp. A use of the presenter that only presenter.cpp defines
    # stops this link — which is how CY_RENDERER_VULKAN=OFF failed to link samples/14 and 15 — on
    # the pull request, not in the nightly off-vulkan build. It runs headless, on SDL's dummy driver.
    get_directory_property(play_integration_budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_integration)
    get_directory_property(play_integration_timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    set(CY_TEST_BUDGET_integration "${play_integration_budget}")
    set(CY_TEST_TIMEOUT_integration "${play_integration_timeout}")
    # The compiled pipelines kept between sessions (pipeline_store.h), on the null device.
    cy_add_test(
        NAME play_pipeline_store
        KIND integration
        SOURCES
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_pipeline_store.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/pipeline_store.cpp"
        DEPENDENCIES cy::rhi cy::rhi-null
        DEFINITIONS "CY_TEST_BINARY_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")
    target_include_directories(cy_test_integration_play_pipeline_store
                               PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    cy_add_test(
        NAME play_host_without_vulkan
        KIND integration
        SOURCES
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_without_vulkan.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_text.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_again.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_play_script_alone.cpp"
            ${play_host_sources}
            "${CMAKE_CURRENT_SOURCE_DIR}/presenter_unavailable.cpp"
        DEPENDENCIES ${play_host_dependencies})
    target_include_directories(cy_test_integration_play_host_without_vulkan
                               PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    if(CY_TEXT AND TARGET cy::text-complete)
        target_link_libraries(cy_test_integration_play_host_without_vulkan
                              PRIVATE cy::text-complete)
    endif()
endif()
