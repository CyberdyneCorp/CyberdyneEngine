# src/abi/ — layer 6: the stable flat C ABI. Section 2 of the M4 tasks.
#
# `native-abi`. This is the boundary at which C++ types stop: everything below is C++20 with
# -fno-exceptions and -fno-rtti, and everything above — the Swift overlay, a native game module, an
# editor plugin, the Rust SDK at M5 — sees only `cy/abi/cy_abi.h`.
#
# WHY IT IS BUILT UNCONDITIONALLY, AND NOT BEHIND CY_SCRIPTING. M3's gate found the shape of the
# mistake to avoid: `CY_RENDERER_VULKAN` defaulted off, so the *real* backend was the one nothing
# tested and the sample rendered black while exiting zero. An ABI has the same property and worse
# consequences — the compatibility obligation starts with the first exported symbol, and a table
# that is compiled only in some configurations is a table whose gate runs only in some
# configurations. So there is no CY_ABI option: this module is in every build, in every profile, and
# `just quality-abi` therefore has something to check on every machine.
#
# WHAT BELONGS HERE. The C header itself; the exported table and `cy_get_interface`; the
# `cy::Expected` to `CyResult` mapping and the thread-local last error; `CyVar` marshalling; the
# objects behind the opaque handles; the module manifest, the image loader, and the reload sequence.
#
# WHAT DOES NOT. Anything that assumes the caller is C++, any function that can throw, and any
# subsystem the table merely *exposes* — the entries below the marker in `CyInterface` are added by
# the module that owns the subsystem, appended and never inserted.
#
# LAYER 6 IS ABOVE EVERYTHING BUT tools/. That is deliberate and it is why the dependency list can be
# short: the ABI is the last thing in the stack, so it may name the ECS and the core, and nothing in
# the engine may name it back. A module that wants to be reachable from Swift does not link this one;
# it appends an entry to the table, which is the inversion `engine-architecture` asks for.
cy_add_module(
    NAME cy_abi
    LAYER abi
    ALIAS cy::abi
    TYPE STATIC
    SOURCES
        src/errors.cpp
        src/exports.cpp
        src/host.cpp
        src/interface.cpp
        src/live_reload.cpp
        src/manifest.cpp
        src/module.cpp
        src/var.cpp
        # ABI 1.3's game services (`add-swift-game-api`): one thunk file per group, so the change's
        # implementers edit disjoint files. None of them names a server; see cy/abi/game/services.h.
        src/game/services.cpp
        src/game/time_thunks.cpp
        src/game/input_thunks.cpp
        src/game/camera_thunks.cpp
        src/game/physics_thunks.cpp
        src/game/navigation_thunks.cpp
        src/game/combat_thunks.cpp
        src/game/play_request_thunk.cpp
        src/game/play_state_thunks.cpp
        src/game/audio_thunks.cpp
        src/game/spawn_thunks.cpp
        # ABI 1.5 (`add-swift-m12-gaps`): scheduled systems, node paths, bodies and characters.
        src/game/system_thunks.cpp
        src/game/scene_thunks.cpp
        src/game/body_thunks.cpp
        src/game/character_thunks.cpp
        # ABI 1.6: the runtime interface, over a backend cy::game-backend-ui binds.
        src/game/ui_thunks.cpp
        # ABI 1.7: animation, over a backend cy::game-backend-animation binds.
        src/game/animation_thunks.cpp
        # ABI 1.8: deterministic math, and the lockstep path over a backend
        # cy::game-backend-lockstep binds.
        src/game/detmath_thunks.cpp
        src/game/lockstep_thunks.cpp
        src/game/network_thunks.cpp
        src/game/net_match_thunks.cpp
        # ABI 1.9: global illumination, over a backend cy::game-backend-illumination binds.
        src/game/illumination_thunks.cpp
        # ABI 1.10: fog of war, over a backend cy::game-backend-fog binds.
        src/game/fog_thunks.cpp
        # ABI 1.11: lights a game makes, over a backend cy::game-backend-lights binds.
        src/game/light_thunks.cpp
        # ABI 1.13: the first-person camera and the weapon view, over a backend
        # cy::game-backend-first-person binds.
        src/game/first_person_thunks.cpp
        # ABI 1.17: rebinding, display settings, player files and tooltips, for a game's menus.
        src/game/menu_thunks.cpp
        # ABI 1.12: the widget toolkit, over the 1.6 interface's backend.
        src/game/toolkit_thunks.cpp
        # ABI 1.15: effects and decals, over backends cy::game-backend-effects and
        # cy::game-backend-decals bind.
        src/game/effect_thunks.cpp
        src/game/decal_thunks.cpp
        src/systems.cpp
    PUBLIC_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
    # cy::core-assets is the directory listing cy/abi/live_reload.h scans for the next generation
    # (M5 task 1.1). PRIVATE would be wrong only if the header exposed it, and it does not: the
    # watcher's interface is three `const char*` and a report, so nothing that includes
    # cy/abi/live_reload.h needs the filesystem on its include path.
    PUBLIC_DEPENDENCIES cy::core-base cy::core-memory cy::core-determinism cy::ecs
    # The dynamic loader. `${CMAKE_DL_LIBS}` is empty on the platforms whose libc already has
    # dlopen, and is `dl` on the ones that keep it separate — which is why it is spelled with the
    # variable rather than with the name.
    # ABI 1.8's `detmath_*` entries call the deterministic math kernel. PRIVATE, so the module's
    # `CY_DETERMINISM_MATH` definition does not reach every consumer of the ABI: the table carries
    # the functions, and claiming deterministic math stays the business of what links cy::movement.
    PRIVATE_DEPENDENCIES cy::core-assets cy::core-detmath ${CMAKE_DL_LIBS})

if(CY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
