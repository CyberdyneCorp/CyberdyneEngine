// SPDX-License-Identifier: MIT
// cy/animation/rig_manifest.h — what a baked rig is made of, as the text beside its records.
//
// The animation panel bakes a graph into a directory (`cy/editor/animation_rig.h`); whatever plays
// the rig reads this first to know its skeleton, its program and its clips.
//
// THE MANIFEST, `cyrig 1`, one entry per line, every value a double-quoted string with no quote
// or line break inside it:
//
//     cyrig 1
//     rig "hero"
//     model "characters/hero.fbx"
//     skeleton "<32 hex digits>"
//     mesh "<32 hex digits, or empty>"
//     program "program.cyasset"
//     clip "Walking" "clips/0.cyasset"

#pragma once

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/core/values/asset_id.h>
#include <cy/core/values/name.h>

#include <string_view>

namespace cy::animation {

/// The manifest's file name inside a rig's directory.
inline constexpr std::string_view kRigManifestFile = "rig.cyrig";
/// Where the editor writes a project's baked rigs, project-relative; each is a directory.
inline constexpr std::string_view kRigDirectory = ".cy/cooked/animation";

/// One clip of a baked rig: the name the program binds it by, and its file in the rig directory.
struct RigClip {
    Name name;
    Name path;
};

/// A `cyrig 1` manifest.
struct RigManifest {
    explicit RigManifest(Allocator& allocator) noexcept : clips(allocator) {}

    Name rig;
    Name model;
    AssetId skeleton;
    /// Nil when the character has no skinned mesh.
    AssetId mesh;
    Name program;
    Array<RigClip> clips;
};

/// Write `manifest` as `cyrig 1` text into `out`.
[[nodiscard]] Status write_rig_manifest(const RigManifest& manifest, Array<char>& out) noexcept;
/// Read `cyrig 1` text into `out`, replacing all it held. Refused for any other text, and for a
/// manifest that names no rig, skeleton or program.
[[nodiscard]] Status read_rig_manifest(std::string_view text, RigManifest& out) noexcept;

}  // namespace cy::animation
