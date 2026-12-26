# cmake/profiles.cmake — the four build profiles, and what each one means in every toolchain.
#
# Task 0.1 / design.md §7. This is the milestone's named risk: four profile names that must mean the
# same thing in CMake, Cargo, the shader toolchain and the engine's own tools. Only CMake exists at
# M0, so the other columns are written down here, complete and unused, rather than being invented at
# M3 and M5 against whatever the CMake column happened to become.
#
# | Profile   | CMake config  | Assertions | Editor | Cargo (M5)                   | Slang (M3) |
# |-----------|---------------|------------|--------|------------------------------|------------|
# | `debug`   | `Debug`       | on         | on     | `dev`                        | `-O0 -g`   |
# | `dev`     | `Development` | on         | on     | `dev` + opt-level 2          | `-O1 -g`   |
# | `profile` | `Profile`     | off        | off    | `release` + debug            | `-O2 -g`   |
# | `release` | `Shipping`    | off        | off    | `release` + LTO              | `-O3`      |
#
# The CMake column is authoritative *here and nowhere else*. `just` passes the profile name and this
# file derives the configuration; when a caller supplies both, they are cross-checked, so the table
# in the `justfile` cannot drift away from this one without a configure error.

set(CY_PROFILES debug dev profile release
    CACHE INTERNAL "The named build profiles, in increasing order of optimisation")

# --- The CMake column ---------------------------------------------------------------------------

set(CY_PROFILE_debug_CONFIG   Debug)
set(CY_PROFILE_dev_CONFIG     Development)
set(CY_PROFILE_profile_CONFIG Profile)
set(CY_PROFILE_release_CONFIG Shipping)

set(CY_BUILD_CONFIGURATIONS Debug Development Profile Shipping
    CACHE INTERNAL "The build configurations, one per profile")

# CY_UNOPTIMISED IS DEFINED IN Debug AND NOWHERE ELSE, and it exists for one narrow purpose: a test
# that asserts an ABSOLUTE performance figure is asserting something about a build the optimiser has
# been through. Nothing before M8.b needed it, because `tests/harness/` normalises its per-case
# budgets against a reference workload measured in the same process — but that workload is scalar
# integer arithmetic, which `-O0` slows by about a fifth while it slows container- and
# abstraction-heavy engine code by two to three times. M8.b's closing gate measured the gap:
# `integration.navigation_crowd`'s solver costs 5.07 us/agent/tick in Development and 12.35 in
# Debug, against a threshold of 8 that the calibration moved to 9.6. A budget stated in microseconds
# is a claim about a shipped game; this macro is how a case says so instead of failing in a
# configuration the claim was never about. It is NOT a licence to skip a test — the structural
# assertions beside such a figure hold in every configuration, because they are counts rather than
# times.
#
# Configurations in which CY_DEVELOPMENT is defined: assertions, diagnostics, hot reload and debug
# visualisation are gated on it, and it is absent from Profile and Shipping binaries.
set(CY_DEVELOPMENT_CONFIGURATIONS Debug Development
    CACHE INTERNAL "Configurations that define CY_DEVELOPMENT")

# --- The reserved columns -----------------------------------------------------------------------
#
# Neither toolchain is present at M0. These are recorded so that adding them is a lookup rather than
# a decision, and so that the claim "the profiles survive contact with Cargo and Slang" is checkable
# rather than hopeful.
#
# Cargo: four named workspace profiles, so each engine profile selects exactly one and Cargo's own
# `target/<profile>/` keeps their artefacts apart. `dev` and `release` are Cargo's built-ins; the
# other two are custom profiles declared with `inherits`, stable since Rust 1.57.
#
#   [profile.dev]          opt-level = 0, debug = true,  debug-assertions = true
#   [profile.development]  inherits = "dev",     opt-level = 2
#   [profile.profiling]    inherits = "release", debug = true, debug-assertions = false
#   [profile.shipping]     inherits = "release", lto = "fat", codegen-units = 1, strip = "debuginfo"

set(CY_PROFILE_debug_CARGO   dev)
set(CY_PROFILE_dev_CARGO     development)
set(CY_PROFILE_profile_CARGO profiling)
set(CY_PROFILE_release_CARGO shipping)

# Slang: `slangc` optimisation and debug-information levels, passed verbatim.
set(CY_PROFILE_debug_SLANG   "-O0 -g")
set(CY_PROFILE_dev_SLANG     "-O1 -g")
set(CY_PROFILE_profile_SLANG "-O2 -g")
set(CY_PROFILE_release_SLANG "-O3")

# --- Phase one: called before project() ----------------------------------------------------------
#
# A macro, not a function: it sets CMAKE_BUILD_TYPE and CMAKE_CONFIGURATION_TYPES in the caller's
# scope, and both must be established before project() so that the generator sees them.

macro(cy_declare_build_configurations)
    set(CMAKE_CONFIGURATION_TYPES "${CY_BUILD_CONFIGURATIONS}" CACHE STRING
        "The build configurations available to multi-configuration generators" FORCE)

    if(DEFINED CY_PROFILE)
        if(NOT "${CY_PROFILE}" IN_LIST CY_PROFILES)
            message(FATAL_ERROR
                "CY_PROFILE is '${CY_PROFILE}', which is not a build profile.\n"
                "  Profiles: ${CY_PROFILES}\n"
                "  Run `just` to see the recipes that select one.")
        endif()
        cy_check_profile_agrees_with_configuration()
        set(CMAKE_BUILD_TYPE "${CY_PROFILE_${CY_PROFILE}_CONFIG}" CACHE STRING
            "The build configuration, derived from CY_PROFILE=${CY_PROFILE}" FORCE)
    elseif(NOT CMAKE_BUILD_TYPE)
        # Development is the day-to-day configuration, so it is what an unqualified build produces.
        # A multi-configuration generator ignores this; it chooses per build invocation.
        set(CMAKE_BUILD_TYPE "Development" CACHE STRING "The build configuration" FORCE)
    endif()

    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS ${CY_BUILD_CONFIGURATIONS})

    if(CMAKE_BUILD_TYPE AND NOT "${CMAKE_BUILD_TYPE}" IN_LIST CY_BUILD_CONFIGURATIONS)
        message(FATAL_ERROR
            "CMAKE_BUILD_TYPE is '${CMAKE_BUILD_TYPE}', which is not a build configuration.\n"
            "  Configurations: ${CY_BUILD_CONFIGURATIONS}")
    endif()

    # Imported targets from dependencies rarely define the engine's own configurations; map each one
    # onto the nearest configuration a dependency is likely to have built.
    set(CMAKE_MAP_IMPORTED_CONFIG_DEVELOPMENT Development Release RelWithDebInfo "")
    set(CMAKE_MAP_IMPORTED_CONFIG_PROFILE     Profile     Release RelWithDebInfo "")
    set(CMAKE_MAP_IMPORTED_CONFIG_SHIPPING    Shipping    Release RelWithDebInfo "")
endmacro()

# A profile and an explicit configuration may both be supplied — `just` supplies both precisely so
# that its own copy of the table is checked against this one. They must agree.
macro(cy_check_profile_agrees_with_configuration)
    if(CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE STREQUAL "${CY_PROFILE_${CY_PROFILE}_CONFIG}")
        message(FATAL_ERROR
            "Profile '${CY_PROFILE}' maps to configuration '${CY_PROFILE_${CY_PROFILE}_CONFIG}', "
            "but CMAKE_BUILD_TYPE was set to '${CMAKE_BUILD_TYPE}'.\n"
            "  One of the two tables is stale: cmake/profiles.cmake, or the profile table in the "
            "justfile.")
    endif()
endmacro()

# --- Phase two: called after project() ------------------------------------------------------------
#
# The compiler is known only once project() has run, so the per-configuration flags are set here.
# They are set as the ordinary CMAKE_<LANG>_FLAGS_<CONFIG> cache entries rather than as directory
# properties, because that is where every generator, every dependency added by FetchContent, and
# anyone reading `cmake -LA` expects to find them. They are FORCEd: the table above is the definition
# of what a configuration means, and a stale cache entry silently redefining one is the failure this
# whole file exists to prevent. Per-invocation additions go in CMAKE_<LANG>_FLAGS, not here.

function(cy_apply_build_configurations)
    if(MSVC)
        cy_set_configuration_flags(Debug       "/Od /Zi /DCY_DEVELOPMENT /DCY_UNOPTIMISED" "/DEBUG /INCREMENTAL:NO")
        cy_set_configuration_flags(Development "/O2 /Zi /DCY_DEVELOPMENT" "/DEBUG /INCREMENTAL:NO")
        cy_set_configuration_flags(Profile     "/O2 /Zi /DNDEBUG"         "/DEBUG /INCREMENTAL:NO")
        cy_set_configuration_flags(Shipping    "/O2 /Zi /DNDEBUG"         "/DEBUG /OPT:REF /OPT:ICF")
        # Select the runtime library explicitly: the engine's configurations are not the ones CMake's
        # default expression knows about, so Development, Profile and Shipping would otherwise pick
        # the debug runtime by omission.
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" PARENT_SCOPE)
    else()
        # THE PROGRAMS' DEBUG INFORMATION IS COMPRESSED WHERE THE LINKER CAN. A development tree links
        # some six hundred programs, and nearly all of their bytes are debug information: 9.4 GB
        # as linked, 4.5 GB compressed. The nightly's first ledger shard unpacks five trees on one
        # hosted runner and ran out of disk (run 51719211718). gdb, addr2line and objcopy read it as
        # it is. Shipping is left alone: packaging splits its symbols into an archive of their own.
        #
        # A SANITIZED TREE USES ZLIB. The reader inside GCC 13's sanitizers fails on a large program's
        # zstd sections and says nothing: its stacks lose their lines and every inlined function, and
        # a suppression that names one stops matching (nightly run 51892194565).
        set(compress "")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            include(CheckLinkerFlag)
            if(CY_SANITIZE)
                set(CY_DEBUG_COMPRESSION zlib)
            else()
                set(CY_DEBUG_COMPRESSION zstd)
            endif()
            set(CY_DEBUG_COMPRESSION "${CY_DEBUG_COMPRESSION}" PARENT_SCOPE)
            set(flag "-Wl,--compress-debug-sections=${CY_DEBUG_COMPRESSION}")
            check_linker_flag(CXX "${flag}" CY_LINKER_COMPRESSES_DEBUG_${CY_DEBUG_COMPRESSION})
            if(CY_LINKER_COMPRESSES_DEBUG_${CY_DEBUG_COMPRESSION})
                set(compress "${flag}")
            endif()
        endif()
        cy_set_configuration_flags(Debug       "-O0 -g -DCY_DEVELOPMENT -DCY_UNOPTIMISED" "${compress}")
        cy_set_configuration_flags(Development "-O2 -g -DCY_DEVELOPMENT" "${compress}")
        cy_set_configuration_flags(Profile     "-O2 -g -DNDEBUG"         "${compress}")
        cy_set_configuration_flags(Shipping    "-O3 -g -DNDEBUG"         "")
    endif()

    # Shipping is the only configuration that pays for link-time optimisation. Symbols are stripped
    # to a separate artefact at packaging time, not here; that is `build-and-packaging`, and
    # `tools/build/symbols.py` is where it happens.
    #
    # WHICH IS WHY SHIPPING COMPILES WITH `-g` (and `/Zi` + `/DEBUG`). Until M11.d it did not, while
    # this comment already said symbols were split at packaging time — so there were none to split,
    # and a crash in a shipped build could never be placed on a source line. Debug information does
    # not change the generated code on GCC, Clang or MSVC; it changes what the linker writes beside
    # it, and the packaging step removes it from what ships. `/DEBUG` turns MSVC's `/OPT:REF` and
    # `/OPT:ICF` off by default, so both are restored. `unit.build_symbols` checks the configured
    # Shipping flags and fails on a configuration that drops the debug information again.
    include(CheckIPOSupported)
    check_ipo_supported(RESULT ipo_supported OUTPUT ipo_reason)
    if(ipo_supported)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_SHIPPING TRUE PARENT_SCOPE)
        cy_fix_lto_parallelism()
    else()
        message(STATUS "Shipping link-time optimisation unavailable: ${ipo_reason}")
    endif()
endfunction()

# A SHIPPING LINK RUNS ITS LINK-TIME OPTIMISATION AT A FIXED PARALLELISM, `-flto=${CY_LTO_JOBS}`,
# in place of the `-flto=auto` CMake's IPO support chooses for GCC. `auto` means one LTRANS job per
# core of the machine, or a GNU make jobserver when the link finds one — and GCC 13.3's `lto1 -fwpa`
# deadlocks on a jobserver whose tokens run out before its partitions do, which is what M11.c's
# seventh close hit inside the machine-wide job pool. The pool's link launcher (cmake/jobpool.cmake,
# tools/workflow/job_slot.py --link) hands a link no jobserver, reads this number from the link
# line, and waits for that many of the pool's slots before the link starts, so the machine-wide cap
# holds through every link and no link ever waits on a token.
#
# WHY FOUR. On the largest link in the release matrix row (`cy_test_unit_memory`, 8 LTRANS
# partitions, measured 2026-09-24 on the 24-core workstation): serial 3.68 s, `-flto=2` 1.99 s,
# `-flto=4` 1.17 s, `-flto=8` 0.80 s, `-flto=auto` on an idle machine 0.79 s. Four buys 3.1 of the
# 4.6 times available while holding four of the pool's 22 slots, so five Shipping links run side by
# side with two slots left for compiles; eight would hold the pool for two links at a time and gain
# 0.37 s per link. The WPA stage is serial whatever the number, and most of the row's 376 links
# have fewer partitions than this. Override with `-D CY_LTO_JOBS=<N>`.
#
# Only the LINK options change: the objects are still compiled with CMake's own `-flto=auto
# -fno-fat-lto-objects`, so ccache's hashes of every Shipping compile are what they were. The last
# `-flto=` word on a GCC command line wins, and the link line carries this one after the compile
# flags. Clang's IPO (`-flto=thin`) parallelises inside the linker and is left as CMake sets it.
#
# A macro, so that PARENT_SCOPE below is cy_apply_build_configurations()'s parent — the directory
# every target is declared under — and not that function's own scope.
macro(cy_fix_lto_parallelism)
    set(CY_LTO_JOBS 4 CACHE STRING
        "Parallel LTRANS jobs of one Shipping link (GCC -flto=N); the job pool holds this many slots")
    if(NOT CY_LTO_JOBS MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "CY_LTO_JOBS must be a positive integer, not '${CY_LTO_JOBS}'")
    endif()
    foreach(lang C CXX)
        if(CMAKE_${lang}_COMPILER_ID STREQUAL "GNU")
            set(CMAKE_${lang}_LINK_OPTIONS_IPO "-flto=${CY_LTO_JOBS}" PARENT_SCOPE)
        endif()
    endforeach()
endmacro()

function(cy_set_configuration_flags config compile_flags link_flags)
    string(TOUPPER "${config}" upper)
    foreach(lang C CXX)
        set(CMAKE_${lang}_FLAGS_${upper} "${compile_flags}" CACHE STRING
            "${lang} flags for the ${config} configuration" FORCE)
    endforeach()
    foreach(kind EXE SHARED MODULE)
        set(CMAKE_${kind}_LINKER_FLAGS_${upper} "${link_flags}" CACHE STRING
            "${kind} linker flags for the ${config} configuration" FORCE)
    endforeach()
endfunction()

# The profile a configuration came from, for anything that has only the configuration in hand.
function(cy_profile_for_configuration config out_var)
    foreach(profile IN LISTS CY_PROFILES)
        if(CY_PROFILE_${profile}_CONFIG STREQUAL config)
            set(${out_var} "${profile}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${out_var} "" PARENT_SCOPE)
endfunction()
