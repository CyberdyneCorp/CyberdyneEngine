// SPDX-License-Identifier: MIT
// cy/editor/animation_rig.h — a graph baked into the rig a game loads. Issue #112's gaps (#29).
//
// THE AUTHORED EVENTS REACH THE GAME HERE. The animation panel places a clip's events on its
// `pose.clip` node; the preview gives them to the clip it plays, and nothing a game loads carried
// them. `animation.bake` cooks a graph for a project character into the records the runtime loads
// (`cy/animation/cooked.h`, through `AnimationLibrary`):
//
//   program.cyasset      the compiled program, so the game links no compiler;
//   clips/<n>.cyasset    every clip the program names, decoded from the character's cooked clip,
//                        renamed to the name the graph gives it, looping or holding as its node
//                        says, with the graph's authored events IN PLACE of the clip's own;
//   rig.cyrig            this manifest: the rig's name, the character's cooked skeleton and mesh
//                        by asset id, the program and each clip by name and file.
//
// Each record is a cooked asset (`assets::write_cooked_asset`, kind animation), written under
// `<project>/.cy/cooked/animation/<rig>/` by the editor. A host loads the rig through
// `AnimationLibrary` and registers it under `rig` — the editor window's Play does, so a Swift
// behaviour's `Animator.attach(to:rig:)` plays it and `Animation.events(for:)` delivers the
// authored events at the times they were placed.
//
// The manifest's format is `cy/animation/rig_manifest.h`'s, which a game reads it with.

#pragma once

#include <cy/animation/rig_manifest.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/editor/animation_character.h>
#include <cy/editor/animation_service.h>

namespace cy::editor {

/// The names the bake gives what the runtime reads.
using AnimationRigClip = animation::RigClip;
/// What the bake writes beside the records.
using AnimationRigManifest = animation::RigManifest;
using animation::read_rig_manifest;
using animation::write_rig_manifest;

/// `animation.bake`'s cook over a project's cooked assets. See the file comment.
class AnimationRigBaker final : public AnimationBakeRuntime {
public:
    AnimationRigBaker(Allocator& allocator, AnimationAssetSource& source) noexcept
        : allocator_(&allocator), source_(&source) {}

    [[nodiscard]] Status bake(const AnimationBakeRequest& request,
                              AnimationBakeResult& out) noexcept override;

private:
    Allocator* allocator_;
    AnimationAssetSource* source_;
};

}  // namespace cy::editor
