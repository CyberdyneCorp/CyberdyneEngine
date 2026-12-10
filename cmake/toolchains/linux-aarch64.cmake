# SPDX-License-Identifier: MIT
# Cross-compile CyberdyneEngine for 64-bit ARM Linux from an x86-64 Linux host.
#
# Usage: just build-cross linux-aarch64   (or: cmake --preset linux-aarch64)
#
# Needs the GNU cross compiler and the target's development libraries on the host. On Ubuntu 24.04:
#   sudo apt-get install g++-aarch64-linux-gnu
#   sudo dpkg --add-architecture arm64      # then add an arm64 source (ports.ubuntu.com) and:
#   sudo apt-get install libx11-dev:arm64 libxext-dev:arm64 libxrandr-dev:arm64 libxcursor-dev:arm64 \
#        libxi-dev:arm64 libxfixes-dev:arm64 libxkbcommon-dev:arm64 libwayland-dev:arm64
# cmake/toolchains/README.md has the whole procedure and what each variable below is for.
#
# CY_CROSS_PREFIX selects another triple's compilers (default aarch64-linux-gnu-), CY_CROSS_SYSROOT
# a sysroot for a toolchain that is not installed multiarch. When qemu-aarch64 is on PATH it becomes
# the emulator, so ctest can run what this builds.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT DEFINED CY_CROSS_PREFIX)
    set(CY_CROSS_PREFIX "$ENV{CY_CROSS_PREFIX}")
endif()
if(CY_CROSS_PREFIX STREQUAL "")
    set(CY_CROSS_PREFIX aarch64-linux-gnu-)
endif()
set(CY_CROSS_PREFIX "${CY_CROSS_PREFIX}" CACHE STRING "Prefix of the cross compilers' names")

set(CMAKE_C_COMPILER "${CY_CROSS_PREFIX}gcc")
set(CMAKE_CXX_COMPILER "${CY_CROSS_PREFIX}g++")

# A multiarch host keeps the target's libraries under /usr/lib/aarch64-linux-gnu and its headers in
# /usr/include, so the host root is searched too; a sysroot toolchain names its own root instead.
if(DEFINED ENV{CY_CROSS_SYSROOT} AND NOT DEFINED CY_CROSS_SYSROOT)
    set(CY_CROSS_SYSROOT "$ENV{CY_CROSS_SYSROOT}")
endif()
if(CY_CROSS_SYSROOT)
    set(CMAKE_SYSROOT "${CY_CROSS_SYSROOT}")
    set(CMAKE_FIND_ROOT_PATH "${CY_CROSS_SYSROOT}")
    set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CY_CROSS_SYSROOT}")
    set(ENV{PKG_CONFIG_LIBDIR}
        "${CY_CROSS_SYSROOT}/usr/lib/aarch64-linux-gnu/pkgconfig:${CY_CROSS_SYSROOT}/usr/share/pkgconfig")
else()
    set(CMAKE_FIND_ROOT_PATH /usr/aarch64-linux-gnu /)
    set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
    set(ENV{PKG_CONFIG_LIBDIR} "/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig")
endif()

# Programs run on the host; libraries, headers and packages come from the target.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# The Swift game modules are built by SwiftPM for the host. bindings/swift/tools/cy_swift_module.py
# --probe reads this and declines, so no x86-64 module lands beside ARM64 engine binaries.
set(ENV{CY_SWIFT_UNAVAILABLE} "Swift game modules are not cross-compiled for ARM64 Linux")

find_program(CY_CROSS_EMULATOR NAMES qemu-aarch64-static qemu-aarch64)
if(CY_CROSS_EMULATOR)
    if(CY_CROSS_SYSROOT)
        set(CMAKE_CROSSCOMPILING_EMULATOR "${CY_CROSS_EMULATOR};-L;${CY_CROSS_SYSROOT}")
    else()
        set(CMAKE_CROSSCOMPILING_EMULATOR "${CY_CROSS_EMULATOR};-L;/usr/aarch64-linux-gnu")
    endif()
endif()
