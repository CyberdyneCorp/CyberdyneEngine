# samples/ — the milestone artefacts. Each is a small, complete program that exercises the engine
# through its public surface, and each milestone's closing artefact is one of them.
#
# `just run-sample <name>` finds a sample's binary as samples/*/cy_sample_<name>, so a new sample is
# a directory, a cy_add_module(NAME cy_sample_<name> ...) and one line here — there is no manifest
# to keep in step.
#
# UIKit owns the iOS entry point and frame loop. Desktop samples carry `main()`, process drivers,
# or host loops that do not belong in the mobile application graph. The ship sample declares the
# dedicated iOS bundle and returns before those targets are considered. 00-empty/ios is the empty
# project as a bundle, which is what M11.e's spike packages from a hosted runner.
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    add_subdirectory(00-empty/ios)
    add_subdirectory(11-ship)
    return()
endif()

# harness/ is not an artefact. It is what every artefact below reports THROUGH, and it is first
# because both of the rules it carries were broken at M6 by artefacts that were otherwise careful:
# a run that recorded a gap returned 0, and a run led with an extreme-value statistic that four
# re-runs contradicted. `artefact.Report.exit_code` is derived from the gaps and
# `artefact.Report.headline` refuses a maximum, so neither can happen again without deleting the
# module. M7 tasks 5b.5 and 5b.5b.
# A SHIPPED GAME CARRIES ITS SWIFT RUNTIME INSIDE ITS MODULE (issue #87). In the Shipping
# configuration on Linux, the games' Swift modules are built with `--static-stdlib`
# (bindings/swift/tools/cy_swift_module.py says why that is for shipping only), so `just package`
# copies no libswiftCore.so beside them. Elsewhere this is empty: Darwin's Swift runtime is the
# operating system's, and a development module stays dynamic for hot reload.
set(CY_SWIFT_MODULE_SHIPPING_ARGUMENTS "")
if(CMAKE_BUILD_TYPE STREQUAL "Shipping" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CY_SWIFT_MODULE_SHIPPING_ARGUMENTS --static-stdlib)
endif()

add_subdirectory(harness)
add_subdirectory(00-empty)
add_subdirectory(01-headless-host)
add_subdirectory(02-headless-sim)
# M3's artefact declares TWO targets: cy::sample-first-light, the scene and the renderer, and the
# host around it. tests/render/ links the first so that the golden images photograph the sample
# rather than a copy of it — see 03-first-light/CMakeLists.txt for why that is worth the split.
add_subdirectory(03-first-light)
# M4's artefact is a THIRD shape again: one executable, and a game module that is not C++ at all.
# samples/04-character/game/ is five Swift files built into a shared library by SwiftPM and loaded at
# run time over the C ABI; host/ is the engine's side and decides nothing. The directory declares its
# own smoke test and its own "no C++ gameplay" check, because on a machine with no Swift toolchain the
# target does not exist and tests/ has already been added by the time this line runs.
add_subdirectory(04-character)
# M5's artefact is a FOURTH shape, and the only one that declares no C++ target at all: the session
# is three processes in two languages — the importer, the editor, and a hosted runtime on the other
# side of a Unix domain socket — and what is being demonstrated is what happens when one of them is
# killed. samples/05-editor-session/session.py is the artefact and `just run-editor-session` is the
# recipe; this directory contributes the two CTest entries that run it, which is also where task
# 6.3's headless editor tests are declared. Its CMakeLists.txt says why it is shaped that way.
# The editor the next four directories drive, built once as a CTest fixture rather than inside each
# timed session. editor_fixture.cmake says why the difference cost three CI jobs.
include("${CMAKE_CURRENT_SOURCE_DIR}/editor_fixture.cmake")
add_subdirectory(05-editor-session)
# M5.5's artefacts are TWO, and the split is the point rather than a convenience: a person operating
# a window and an agent authoring through the same editor cannot be demonstrated by one program, and
# pretending otherwise would repeat the mistake M5.5 exists to correct (design.md §5).
#
# Shared by the game sample and the native editor's authored frame.
cy_add_module(
    NAME cy_sample_water_surface
    ALIAS cy::sample-water-surface
    LAYER tools
    SOURCES 10-world/water_surface.cpp
    PUBLIC_DEPENDENCIES cy::water cy::rendering-graph cy::rhi)

# samples/05b-editor-window opens the editor's window on a project and operates it with SYNTHESISED
# X11 INPUT — real key presses and pointer drags through XTEST, delivered to the server rather than
# to the application, so the editor has no idea it is not a hand on a keyboard. It therefore needs a
# display, XTEST, a graphics device and two Python modules, and its directory declares nothing at all
# where any of those is missing. It is the FIRST artefact in this tree that cannot run on a hosted
# runner, which is why there is a second one.
#
# samples/05b-agent-authoring is that second one: an agent on the other end of `cyberdyne-editor
# --mcp`, over the Model Context Protocol on standard input. No window, no device, and therefore the
# half of the milestone that runs in continuous integration. Each directory's CMakeLists.txt argues
# its own shape.
# content/vegetation, cooked: the editor viewport, the third-person sample and the RTS map draw the
# same plants.
add_subdirectory(plants)

# The engine's effects, as a world made in the editor asks for them.
add_subdirectory(effects)

add_subdirectory(05b-editor-window)
add_subdirectory(05b-agent-authoring)
# M6's artefact is a FIFTH shape: one C++ target and one driver, and it is the first sample that
# links a TOOL as well as the engine. samples/06-open-world/cy_sample_open-world reads its world out
# of an installation `cy_build` produced — by logical name, through the manifest in force — so the
# game cannot tell whether the bytes arrived in the original build or in a patch, which is the only
# way to show that a patch ships content rather than that a file was overwritten. openworld.py puts
# the five acts around it in order: cook, package and install; play, quit and save; resume; change
# one line of content and rebuild, watching which nodes hit the cache; ship the difference as a
# patch and play the patched world. Its CMakeLists.txt argues the shape, and declares nothing at all
# where the build tools are switched off.
add_subdirectory(06-open-world)
# M7's artefact is a SIXTH shape: one C++ target and one driver, like M6's, but what the two
# processes divide is not content and game — it is the frame and the report. cy_sample_fidelity
# generates a film-detail interior and exterior, cooks every shell through virtual geometry's real
# builder with the crack-free check the cook is required to run, puts the result on the device
# through the cluster traversal and the visibility buffer, lights it with the illumination system,
# and drives the budget arbiter under a scripted load spike with the frame time it just measured.
# fidelity.py checks every claim the program printed and reports through harness/artefact.py, which
# is what makes a recorded gap a non-zero exit. Its CMakeLists.txt argues the shape and declares
# nothing where python3 is absent.
add_subdirectory(07-fidelity)
# M8.a's artefact is a SEVENTH shape, and the split is the milestone's own claim: the editor has to
# do it, and somebody has to measure what happened. `authoring.py` drives a real editor and a real
# engine runtime over the editor's control socket — create a box and a sphere, place one above the
# other, add a body to each, press play, stop, undo back to empty — and `cy_sample_authoring` plays
# the SAME authored world headlessly and says how far the sphere fell, whether it came to rest where
# the two colliders say it should, and whether stopping put the file back byte for byte. The runtime
# counts sessions and ticks; it does not count metres, which is why there are two programs and not
# one. Its CMakeLists.txt argues the shape and declares nothing where python3, cargo or just is
# absent.
add_subdirectory(08a-authoring)
# M8.b's artefact is an EIGHTH shape, and it is the shape of the milestone: one program that is a
# GAME. samples/08-vertical-slice/cy_sample_vertical-slice builds a level, spawns characters that
# animate and think, gives them abilities with effects, puts a heads-up interface and a 2D menu over
# them, scores the sound, and assembles the frame out of the renderer's own parts — every one of
# those the engine's real module, in one tick, in one order. slice.py runs it in four acts, checks
# every claim it printed, and draws the picture from the frame's own draw list.
#
# It is also the line that answers M7's closing gate. Eight rendering modules were "linked by
# nothing but their own test binaries"; M8.b's section 11 gave them one assembly, and this directory
# is the first thing outside a test binary that links it. The same is true of cy::animation,
# cy::ai, cy::navigation, cy::ui, cy::audio-acoustics, cy::camera and cy::rendering-2d.
add_subdirectory(08-vertical-slice)
# M9's artefact is a NINTH shape, and it is the shape of the milestone: one program that is FIVE
# machines. samples/09-multiplayer/cy_sample_multiplayer runs four clients and a host on one seeded,
# lossy datagram substrate — the clients predict, the host substitutes for inputs that never arrived,
# and the clients roll back when they learn they were wrong — then reads the host's one command log
# three more ways: replayed bit-exactly into a fresh world, diverged on purpose and narrowed to a
# field, and flushed out of the crash replay buffer into an artefact that re-simulates to its own
# hash. multiplayer.py judges every claim and paints the two pictures from the program's own trace.
#
# It declares nothing at all with `-D CY_NETWORKING=OFF`, for the reason samples/08-vertical-slice
# declares nothing without CY_ANIMATION: an option that removes a subsystem must not turn into a
# configure error naming the artefact. Its CMakeLists.txt argues the shape.
add_subdirectory(09-multiplayer)
# M8.d's artefact is a TENTH shape, and it is the first thing in this repository ever to draw an
# IMPORTED mesh. samples/09b-animated-character/cy_sample_animated-character reads four Mixamo FBX
# exports through the importer's steps 7 and 8, retargets three of the four clips onto the rig that
# came with the mesh, compiles a four-state locomotion machine over them, evaluates a pose per fixed
# timestep, publishes it into the GPU pose world, and skins the character with the compute dispatch
# that reads it — then writes one PNG per frame. `just capture-animated-character` turns the
# sequence into the video and the still this milestone commits.
#
# It is also the line that answers M8.d's own gate. tools/import's steps 7 and 8, the retarget
# correspondence, the locomotion compiler and the skinning pass each landed reachable only from
# their own suites; this is the first target that names all four.
add_subdirectory(09b-animated-character)
# M10's artefact is an ELEVENTH shape, and it is the first thing in this repository ever to draw a
# WORLD. samples/10-world/cy_sample_world generates a 1 536 m island with `cy::pcg`, cooks it into
# `cy::terrain` tiles, floats a `cy::water` ocean on it, runs a `cy::weather` climate over it,
# places `cy::foliage` on the ground those two produced, and shades the whole of it with the light
# `cy::rendering::sky` composes — every one of them writing into or reading out of `cy::environment`,
# the substrate M10 built first and alone. `just capture-world` turns the sequence into the video and
# the still this milestone commits.
#
# It is also the line that answers M10's own gate: seven modules landed this milestone, each reached
# only from its own suite, and this is the first target that names all seven.
add_subdirectory(10-world)

# M11.d's artefact is a TWELFTH shape, and it is the first PACKAGED PROJECT in this tree.
# samples/11-ship/cy_sample_ship does not read its content off a path: `cy_build` imports, cooks and
# packages the card under project/, installs it, and the program opens that INSTALLATION, verifies
# every chunk against the manifest in force, reads its own provenance back out of it, and reads the
# card by logical name — then opens a window and PRESENTS it on a swapchain. `just run-ship` is the
# recipe, and it is one recipe for all five acts, which is the whole of task 8.1.
#
# It is also the first thing in this repository that ever presented a frame to a window. Eleven
# milestones of rendering drew into an offscreen image and read it back; `Device::create_swapchain`
# and `GraphExecutor`'s `wait_acquire`/`signal_present` have existed since M3 with no caller at all.
# A packaging rung's artefact draws for that reason: presenting is the one thing a platform backend
# does that a headless test cannot fake.
#
# IT IS NOT A GAME and must not be read as one. `m11b:the-game-exists` is red, `ls -d samples/*game*`
# matches nothing, and a packaging proof does not close it — samples/11-ship/README.md says so on its
# first screen and the card says so on the screen it draws.
add_subdirectory(11-ship)

# BEAUTY. samples/12-beauty/cy_sample_beauty photographs a committed scene through the engine's own
# assembled frame, with three materials authored on the editor's node-graph canvas, compiled by the
# material compiler at capture time, and bound as BC7 and BC5 blocks at the set and binding
# `cy/material.slang` declares. It is M11.c's closing artefact and the first frame this engine has
# drawn in which a material decided a pixel — every published capture before it shades from constants
# or from a debug channel, which is the defect M11.c's ledger opens with.
#
# `just capture-beauty-shot` is the recipe. Like every other capture in this tree it needs a graphics
# device and writes nothing without one, so it has no CTest entry; what is gated automatically is
# everything underneath it.
add_subdirectory(12-beauty)

# The desktop play host 14 and 15 are played under with `--play`, and the player's settings and
# output device the RTS's `--play` shares with them: before all three, so its targets exist.
add_subdirectory(play)


# ABI 1.3's proof. samples/13-rts-api is an RTS whose every decision is Swift calling the engine
# through the game-service entries `add-swift-game-api` appended: a camera panned by keys and the
# screen edge, a unit picked under the pointer with a camera ray and a physics raycast, sent to a
# clicked ground point by navigation, heard arriving, and built from a prefab. Its host binds six
# adapters and carries nothing across; its test drives it with synthetic input and a negative
# control. Declares nothing without Swift, like 04-character.
add_subdirectory(13-rts-api)

# Not a milestone artefact: the picture a strategy game's selection makes — a squad selected by a drag
# box, an enemy hovered, a unit behind a building — marked from gameplay as components and outlined
# by the engine's `SelectionOutlines` stage. Like every capture here it needs a graphics device and
# has no CTest entry; `render.selection_outlines` is the suite.
add_subdirectory(13-rts-selection)

# A rendered third-person game: samples/14-third-person's hero, written in Swift, runs, jumps, climbs
# stairs and slopes on a cooked hillside — locomotion through a synchronised blend space, its feet
# placed on the ground the physics world reports, a camera that a collision node keeps in front of
# walls — and the engine draws it with shadows, ambient occlusion, the device GI and the temporal
# upscaler. Declares nothing without Swift, the animation runtime or Jolt.
add_subdirectory(14-third-person)

# A first-person shooter written in Swift against ABI 1.15: a character that walks, sprints, jumps and
# crouches, a first-person camera with a weapon view, hitscan shots by physics raycast, props pushed
# by impulses, targets driven by the engine's AI, and what a shot leaves — a flash, bursts, sparks
# and scorch marks — drawn with the GI and the upscaler. Declares nothing without Swift, CY_AI or
# CY_VFX, like 13-rts-api.
add_subdirectory(15-first-person)

# A game's menus, in Swift, over documents made in the UI layout editor (#29, #91): a main menu, a
# settings screen that applies the display, GI and audio settings to the engine and rebinds the
# game's actions through the input system, a pause menu and an inventory with drag and drop — all
# driven by a keyboard and a gamepad. Declares nothing without Swift or CyberUI, like 13-rts-api.
add_subdirectory(16-menus)

# A world authored in the editor, as a game: samples/17-authored-world cooks the terrain, the plants
# and the objects an author placed and draws them with the viewport's frame, without the editor.
add_subdirectory(17-authored-world)

# The strategy game: an editor project that 17-authored-world's program plays, and nothing else. Only
# its test is declared here, after the program and the module fixture it uses.
add_subdirectory(12-rts)

# THE FIXTURE'S SHAPE, CHECKED AGAINST THE CONFIGURED TREE. Every entry that drives the editor must
# require `cy_editor` and pass no `--build`, or the editor's cold build is back inside a session's
# smoke budget — which is how `agent` and `authorable` timed out. Declared here, after every sample
# directory, because it reads the whole tree's test list; and only where the fixture was declared,
# since without cargo and just no editor entry exists to check. editor_fixture.cmake has the story.
get_property(CY_EDITOR_FIXTURE_DECLARED GLOBAL PROPERTY CY_EDITOR_FIXTURE_PROFILE)
find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(CY_BUILD_TESTS AND CY_EDITOR_FIXTURE_DECLARED AND Python3_Interpreter_FOUND)
    get_directory_property(CY_EDITOR_FIXTURE_TIMEOUT DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_integration)
    add_test(NAME integration.editor_fixture
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/ci/editor_fixture.py"
                     --build-dir "${CMAKE_BINARY_DIR}" --ctest "${CMAKE_CTEST_COMMAND}"
             WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    set_tests_properties(integration.editor_fixture PROPERTIES
                         LABELS "integration" TIMEOUT "${CY_EDITOR_FIXTURE_TIMEOUT}")
endif()
